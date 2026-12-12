CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g

kv_store: kv_store.c
	$(CC) $(CFLAGS) -o kv_store kv_store.c

clean:
	rm -f kv_store

test: kv_store
	python3 test_kv.py
