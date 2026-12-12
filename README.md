# kv_store

A small Redis-style key-value server written in C.

## Build and run

    make
    ./kv_store

## Commands

- `SET key value` stores a value and replies `OK`
- `GET key` returns the value, or `(nil)` if missing
- `DEL key` removes a key and replies `1` or `0`
- `QUIT` closes the connection

## Demo

    $ nc 127.0.0.1 6380
    SET color blue
    OK
    GET color
    blue

Data is saved to `data.aof` and reloaded on startup.

## Tests

Start the server, then run `make test`.
