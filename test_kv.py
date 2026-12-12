import socket
import time


def send(sock, text):
    sock.sendall(text.encode())
    time.sleep(0.1)
    return sock.recv(1024).decode()


def main():
    s = socket.create_connection(("127.0.0.1", 6380))
    assert send(s, "SET name Alice\n") == "OK\n"
    assert send(s, "GET name\n") == "Alice\n"
    assert send(s, "GET missing\n") == "(nil)\n"
    assert send(s, "DEL name\n") == "1\n"
    assert send(s, "GET name\n") == "(nil)\n"
    s.close()
    print("All tests passed")


if __name__ == "__main__":
    main()