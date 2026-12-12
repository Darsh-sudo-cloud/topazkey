import socket


def send(sock, text):
    sock.sendall(text.encode())
    return sock.recv(1024).decode()


def main():
    s = socket.create_connection(("127.0.0.1", 6380))
    n = 1000
    for i in range(n):
        assert send(s, f"SET key{i} value{i}\n") == "OK\n", i
    for i in range(n):
        reply = send(s, f"GET key{i}\n")
        assert reply == f"value{i}\n", (i, reply)
    s.close()
    print(f"{n} keys stored and read back correctly")


if __name__ == "__main__":
    main()
