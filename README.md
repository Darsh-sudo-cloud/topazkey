<p align="center"><img src="banner.png" alt="topazkey banner" width="100%"></p>
<p align="center">
  <h1 align="center">Topaz</h1>
  <p align="center">A tiny key-value store written in C, with a live web interface.</p>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/license-MIT-blue" alt="MIT license">
  <img src="https://img.shields.io/badge/open%20source-yes-brightgreen" alt="Open source">
  <img src="https://img.shields.io/badge/built%20with-C-orange" alt="Built with C">
  <img src="https://img.shields.io/badge/dependencies-none-lightgrey" alt="No dependencies">
</p>

---

## Overview

Topaz is a Redis-style key-value server built from scratch in C. It listens on a TCP port, stores strings in a hash table, and saves every write to a log file so data survives a restart. A small Python website connects to it, so you can use the store from your browser.

It was built as a learning project to show how sockets, hash tables, multiple clients, and file persistence fit together.

## Access it through

Run the server and the website on your own machine, then open:

    http://127.0.0.1:8080

See [Quick start](#quick-start) for the commands.

## Features

- **Key-value commands:** `SET`, `GET`, `DEL`, `EXISTS`
- **Listing:** `KEYS` shows every key, `DBSIZE` counts them
- **Counters:** `INCR` adds one to a number stored at a key
- **Persistence:** every write is logged to `data.aof` and reloaded on startup
- **Multiple clients:** up to 32 connections at once, using `select()`
- **Web interface:** a live key table with paging and delete buttons, command history with the up and down arrows, and a dark and bright theme
- **No dependencies:** the server uses only the C standard library and POSIX sockets. The website uses only Python's standard library.

## Quick start

### Requirements

- Linux or macOS, or Windows with WSL (Ubuntu recommended)
- `gcc` and `make`
- `python3`
- `netcat` (optional, for testing from the terminal)

On Ubuntu, install the tools with:

```bash
sudo apt update
sudo apt install build-essential netcat-openbsd
```

### Run it

```bash
git clone https://github.com/Darsh-sudo-cloud/topazkey.git
cd topazkey
make
```

Open two terminals:

```bash
# Terminal 1: the key-value server on port 6380
./kv_store
```

```bash
# Terminal 2: the website on port 8080
python3 web_server.py
```

Then open **http://127.0.0.1:8080** in your browser.

### Use it from the terminal

```bash
printf 'SET color blue\nGET color\nKEYS\n' | nc 127.0.0.1 6380
```

Expected output: `OK`, `blue`, and a list of your keys.

### Run the tests

With the server running:

```bash
make test
python3 stress_test.py
```

`make test` checks basic commands. `stress_test.py` stores and reads back 1000 keys.

## Commands

| Command | What it does | Example reply |
|---|---|---|
| `SET key value` | Stores a value (spaces allowed in the value) | `OK` |
| `GET key` | Returns the value | `blue` or `(nil)` |
| `DEL key` | Removes a key | `1` if removed, `0` if not found |
| `EXISTS key` | Checks whether a key is stored | `1` or `0` |
| `KEYS` | Lists every key | `color hits` or `(empty)` |
| `DBSIZE` | Counts stored keys | `2` |
| `INCR key` | Adds one to a number, starting from 0 if missing | `6` |
| `QUIT` | Closes the connection | (none) |

## File structure

```
topazkey/
├── kv_store.c          C server: storage, commands, networking
├── Makefile            build recipe (make, make test, make clean)
├── web_server.py       website bridge: serves web/ and forwards commands
├── web/
│   └── index.html      the web interface (HTML, CSS, JavaScript)
├── test_kv.py          automated test for the commands
├── stress_test.py      stores and reads back 1000 keys
├── .vscode/
│   └── tasks.json      VS Code build task (Ctrl+Shift+B)
├── LICENSE             MIT license
├── .gitignore          keeps compiled files and data out of Git
└── README.md           this file
```

Created when you run it, and not stored in Git:

- `kv_store`: the compiled server
- `data.aof`: the saved data log

## How it works

1. `kv_store` listens on `127.0.0.1:6380` and waits for clients with `select()`, so one loop serves every connection.
2. Each command is parsed and run against a hash table with 256 buckets.
3. Each write is appended to `data.aof`. On startup, the file is replayed to rebuild the table.
4. `web_server.py` listens on `127.0.0.1:8080`, serves the page, and forwards each command from the browser to the C server.

## Limitations

- **Local use only:** both servers listen on `127.0.0.1`, so only your own machine can connect. Do not expose them to the internet, because there is no password or authentication.
- **No authentication:** anyone who can reach the port can read and change data.
- **Strings only:** values are stored as text. `INCR` works only on values that are whole numbers.
- **Single-threaded:** requests are handled one at a time in a single loop. It is fine for learning and small tests, but it is not built for heavy traffic.
- **Fixed limits:** 32 simultaneous clients, 1024-byte buffers, and a 256-bucket hash table.
- **Long commands can break:** a command that arrives split across two network packets is not reassembled, so it may fail.
- **The log never shrinks:** `data.aof` grows with every write and is not compacted.
- **No expiry:** keys stay until you delete them. There is no `EXPIRE` or TTL yet.
- **Platform:** the C server uses POSIX sockets, so it runs on Linux and macOS, or on Windows through WSL. It does not build in plain Windows.

## Open source

Topaz is open source under the [MIT License](LICENSE). You can use, study, modify, and share it, including in commercial projects, as long as the copyright notice stays in place.

Contributions are welcome:

1. Open an issue to report a bug or suggest a feature.
2. Fork the repository, make your change on a branch, and open a pull request.
3. Run `make test` before you submit.

## Author

Made by **Darsh Vora**.
