/* kv_store.c - a tiny Redis-style key-value server
 * Commands: SET key value | GET key | DEL key | EXISTS key
 *           KEYS | DBSIZE | INCR key | QUIT
 * Writes are saved to data.aof so data survives a restart.
 */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT        6380
#define MAX_CLIENTS 32
#define TABLE_SIZE  256
#define BUF_SIZE    1024
#define AOF_FILE    "data.aof"

typedef struct Entry {
    char *key;
    char *value;
    struct Entry *next;
} Entry;

static Entry *table[TABLE_SIZE];

/* djb2 hash: turns a string into a bucket index */
static unsigned long hash(const char *s)
{
    unsigned long h = 5381;
    int c;
    while ((c = (unsigned char)*s++) != '\0')
        h = h * 33 + (unsigned long)c;
    return h % TABLE_SIZE;
}

static char *xstrdup(const char *s)
{
    char *p = malloc(strlen(s) + 1);
    if (p)
        strcpy(p, s);
    return p;
}

static void kv_set(const char *key, const char *value)
{
    unsigned long idx = hash(key);
    for (Entry *e = table[idx]; e; e = e->next) {
        if (strcmp(e->key, key) == 0) {
            char *v = xstrdup(value);
            if (v) {
                free(e->value);
                e->value = v;
            }
            return;
        }
    }
    Entry *e = malloc(sizeof *e);
    if (!e)
        return;
    e->key = xstrdup(key);
    e->value = xstrdup(value);
    if (!e->key || !e->value) {
        free(e->key);
        free(e->value);
        free(e);
        return;
    }
    e->next = table[idx];
    table[idx] = e;
}

static const char *kv_get(const char *key)
{
    for (Entry *e = table[hash(key)]; e; e = e->next)
        if (strcmp(e->key, key) == 0)
            return e->value;
    return NULL;
}

static int kv_del(const char *key)
{
    Entry **pp = &table[hash(key)];
    while (*pp) {
        Entry *e = *pp;
        if (strcmp(e->key, key) == 0) {
            *pp = e->next;
            free(e->key);
            free(e->value);
            free(e);
            return 1;
        }
        pp = &e->next;
    }
    return 0;
}

/* Counts every stored key. */
static int count_keys(void)
{
    int count = 0;
    for (int i = 0; i < TABLE_SIZE; i++)
        for (Entry *e = table[i]; e; e = e->next)
            count++;
    return count;
}

/* Writes every key into 'reply', separated by spaces, ending in a newline. */
static void list_keys(char *reply, size_t size)
{
    size_t used = 0;
    int first = 1;
    int full = 0;

    for (int i = 0; i < TABLE_SIZE && !full; i++) {
        for (Entry *e = table[i]; e && !full; e = e->next) {
            int n = snprintf(reply + used, size - used, "%s%s",
                             first ? "" : " ", e->key);
            if (n < 0 || (size_t)n + 2 > size - used) {
                full = 1;
                break;
            }
            used += (size_t)n;
            first = 0;
        }
    }

    if (first)
        snprintf(reply, size, "(empty)\n");
    else
        snprintf(reply + used, size - used, "\n");
}

/* Append one write to the log so it can be replayed on startup. */
static void aof_log(const char *op, const char *key, const char *value)
{
    FILE *f = fopen(AOF_FILE, "a");
    if (!f)
        return;
    fprintf(f, "%s %s %s\n", op, key, value ? value : "");
    fclose(f);
}

/* Run one command line and write the reply text into 'reply'. */
static void execute(char *line, char *reply, size_t size, int persist)
{
    char *cmd = strtok(line, " ");
    if (!cmd) {
        snprintf(reply, size, "ERR empty command\n");
        return;
    }

    if (strcmp(cmd, "SET") == 0) {
        char *key = strtok(NULL, " ");
        char *value = strtok(NULL, "\r\n");
        if (!key || !value) {
            snprintf(reply, size, "ERR usage: SET key value\n");
            return;
        }
        kv_set(key, value);
        if (persist)
            aof_log("SET", key, value);
        snprintf(reply, size, "OK\n");
    } else if (strcmp(cmd, "GET") == 0) {
        char *key = strtok(NULL, " \r\n");
        if (!key) {
            snprintf(reply, size, "ERR usage: GET key\n");
            return;
        }
        const char *value = kv_get(key);
        if (value)
            snprintf(reply, size, "%s\n", value);
        else
            snprintf(reply, size, "(nil)\n");
    } else if (strcmp(cmd, "DEL") == 0) {
        char *key = strtok(NULL, " \r\n");
        if (!key) {
            snprintf(reply, size, "ERR usage: DEL key\n");
            return;
        }
        int removed = kv_del(key);
        if (removed && persist)
            aof_log("DEL", key, NULL);
        snprintf(reply, size, "%d\n", removed);
    } else if (strcmp(cmd, "EXISTS") == 0) {
        char *key = strtok(NULL, " \r\n");
        if (!key) {
            snprintf(reply, size, "ERR usage: EXISTS key\n");
            return;
        }
        snprintf(reply, size, "%d\n", kv_get(key) ? 1 : 0);
    } else if (strcmp(cmd, "KEYS") == 0) {
        list_keys(reply, size);
    } else if (strcmp(cmd, "DBSIZE") == 0) {
        snprintf(reply, size, "%d\n", count_keys());
    } else if (strcmp(cmd, "INCR") == 0) {
        char *key = strtok(NULL, " \r\n");
        if (!key) {
            snprintf(reply, size, "ERR usage: INCR key\n");
            return;
        }
        const char *old = kv_get(key);
        long n = 0;
        if (old) {
            char *end;
            n = strtol(old, &end, 10);
            if (*end != '\0') {
                snprintf(reply, size, "ERR value is not an integer\n");
                return;
            }
        }
        char newval[32];
        snprintf(newval, sizeof newval, "%ld", n + 1);
        kv_set(key, newval);
        if (persist)
            aof_log("SET", key, newval);
        snprintf(reply, size, "%ld\n", n + 1);
    } else {
        snprintf(reply, size, "ERR unknown command '%s'\n", cmd);
    }
}

/* Replay saved writes at startup (persist = 0 so we don't re-log them). */
static void load_aof(void)
{
    FILE *f = fopen(AOF_FILE, "r");
    if (!f)
        return;
    char line[BUF_SIZE];
    char reply[BUF_SIZE];
    while (fgets(line, sizeof line, f))
        execute(line, reply, sizeof reply, 0);
    fclose(f);
    printf("Loaded data from %s\n", AOF_FILE);
}

/* Handle every complete line in buf. Returns 1 if the client sent QUIT. */
static int handle_input(int fd, char *buf)
{
    char *line = buf;
    char *nl;
    char reply[BUF_SIZE];

    while ((nl = strchr(line, '\n')) != NULL) {
        *nl = '\0';
        if (strcmp(line, "QUIT") == 0 || strcmp(line, "QUIT\r") == 0)
            return 1;
        execute(line, reply, sizeof reply, 1);
        send(fd, reply, strlen(reply), 0);
        line = nl + 1;
    }
    return 0;
}

int main(void)
{
    int listen_fd;
    int clients[MAX_CLIENTS];
    struct sockaddr_in addr;
    int opt = 1;

    load_aof();

    listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket");
        return 1;
    }
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof opt);

    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); /* this machine only */
    addr.sin_port = htons(PORT);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        perror("bind");
        return 1;
    }
    if (listen(listen_fd, 8) < 0) {
        perror("listen");
        return 1;
    }

    for (int i = 0; i < MAX_CLIENTS; i++)
        clients[i] = -1;
    printf("kv_store listening on 127.0.0.1:%d\n", PORT);

    for (;;) {
        fd_set readfds;
        int maxfd = listen_fd;

        FD_ZERO(&readfds);
        FD_SET(listen_fd, &readfds);
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (clients[i] >= 0) {
                FD_SET(clients[i], &readfds);
                if (clients[i] > maxfd)
                    maxfd = clients[i];
            }
        }

        if (select(maxfd + 1, &readfds, NULL, NULL, NULL) < 0) {
            perror("select");
            break;
        }

        if (FD_ISSET(listen_fd, &readfds)) {
            int fd = accept(listen_fd, NULL, NULL);
            if (fd >= 0) {
                int slot = -1;
                for (int i = 0; i < MAX_CLIENTS && slot < 0; i++)
                    if (clients[i] < 0)
                        slot = i;
                if (slot < 0) {
                    const char *msg = "ERR too many clients\n";
                    send(fd, msg, strlen(msg), 0);
                    close(fd);
                } else {
                    clients[slot] = fd;
                    printf("client connected (slot %d)\n", slot);
                }
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            char buf[BUF_SIZE];
            ssize_t n;

            if (clients[i] < 0 || !FD_ISSET(clients[i], &readfds))
                continue;

            n = recv(clients[i], buf, sizeof buf - 1, 0);
            if (n <= 0) {
                close(clients[i]);
                clients[i] = -1;
                continue;
            }
            buf[n] = '\0';
            if (handle_input(clients[i], buf)) {
                close(clients[i]);
                clients[i] = -1;
            }
        }
    }

    close(listen_fd);
    return 0;
}