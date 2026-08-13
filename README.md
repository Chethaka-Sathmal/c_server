# c_server

A multi-threaded static-file HTTP server written in C: modular source tree,
a real Makefile, thread-safe in-memory caching, structured logging, graceful
shutdown, and a `make install` that deploys to standard Linux (FHS) paths.

## Features

- Thread-per-connection static file server (`GET` only)
- In-memory LRU cache for hot files, safe under concurrent access
- Config-file driven — no compile-time constants to edit and rebuild
- `make install` to real FHS locations (`/usr/local/bin`, `/etc`, `/srv`, `/var/log`)
- Structured access/error logging
- Graceful shutdown on `SIGINT`/`SIGTERM`
- Custom error pages for `400`/`404`/`405`/`415`/`500`

## Architecture

```
main.c            composition root: load config, init cache/log, run, clean up
  │
  ├── config      key=value config file parsing + defaults
  ├── log         thread-safe access/error logging
  └── server      socket lifecycle, accept loop, signal-driven shutdown
        └── worker         per-connection thread: parse -> route -> respond
              ├── http_request    parses method/path/extension into a plain struct
              ├── mime            extension -> Content-Type lookup
              ├── cache           mutex-protected LRU cache (serves on hit or fresh load)
              └── http_response   response headers + static error-page serving
```

| Module | Files | Responsibility |
|---|---|---|
| `config` | `src/config.c`, `include/config.h` | Loads `port`, `backlog`, `document_root`, `error_root`, `cache_max_entries`, `log_file` from a config file, with built-in defaults. |
| `log` | `src/log.c`, `include/log.h` | Thread-safe `log_access()` / `log_error()`, writing to a file or stdout. |
| `mime` | `src/mime.c`, `include/mime.h` | Extension → MIME type lookup table. |
| `http_request` | `src/http_request.c`, `include/http_request.h` | Parses a raw request line into a `HttpRequest` struct, by value. |
| `http_response` | `src/http_response.c`, `include/http_response.h` | Writes response headers; serves static error pages. |
| `cache` | `src/cache.c`, `include/cache.h` | Mutex-protected LRU cache of file contents, serves cache hits directly. |
| `worker` | `src/worker.c`, `include/worker.h` | Per-connection thread entry point: routing and dispatch. |
| `server` | `src/server.c`, `include/server.h` | Socket setup, accept loop, signal-driven graceful shutdown. |
| `main` | `src/main.c` | Wires the above together. |

## Build & run

```sh
make          # builds build/c_server
make run      # build + run from the repo root using ./c_server.conf
```

Then visit `http://localhost:6969/`. Running from the repo root works out of
the box — no install needed — because the server looks for `./c_server.conf`
first, which points at `./srv/www` and `./share/errors`.

## Install (FHS layout)

```sh
sudo make install                   # installs to real system paths
make install DESTDIR=/tmp/stage     # staged install for inspection, no root needed
```

| What | Repo source | Installed path | Why there |
|---|---|---|---|
| Binary | `build/c_server` | `/usr/local/bin/c_server` | Locally built, not distro-packaged. |
| Config | `etc/c_server.conf.example` | `/etc/c_server/c_server.conf` (only written if absent) | Host-specific config. |
| Site content | `srv/www/` | `/srv/c_server/www` | FHS `/srv`: data served by this system. |
| Error pages | `share/errors/` | `/usr/local/share/c_server/errors` | App-shipped, architecture-independent data. |
| Logs | — | `/var/log/c_server/` | FHS `/var/log`. |

`PREFIX`, `SYSCONFDIR`, `SHAREDIR`, `SRVDIR`, `LOGDIR`, and `DESTDIR` can all
be overridden, e.g. `make install PREFIX=/usr`. `make uninstall` removes the
binary and shipped content but leaves config and logs in place.

## Configuration

No command-line flags — everything is read from a config file at startup,
searched in order:

1. `./c_server.conf` (current directory — lets the binary run straight from
   the repo for local development)
2. `/etc/c_server/c_server.conf` (installed location)
3. built-in defaults, if neither file exists

Format is `key = value`, one per line, `#` for comments:

| Key | Meaning |
|---|---|
| `port` | TCP port to listen on |
| `backlog` | `listen()` backlog size |
| `document_root` | Directory static files are served from |
| `error_root` | Directory containing `400.html`/`404.html`/`405.html`/`415.html`/`500.html` |
| `cache_max_entries` | Max number of files held in the in-memory cache |
| `log_file` | Path to the log file; empty = log to stdout |

## Testing

```sh
make test
```

Runs `tests/smoke_test.sh`, which starts the server on a scratch port against
a temporary config and asserts `200`/`404`/`405`/`415`/`400` responses via
`curl` and `nc`.

## Design notes / known limitations

- **Coarse-grained cache locking.** `cache_serve()` holds a single mutex for
  the entire lookup-or-load + send sequence, so an entry can never be evicted
  and freed while another thread is still sending it. That correctness
  guarantee comes at the cost of serializing cache access across threads —
  the right tradeoff at this project's scale (a handful of demo static
  files); a busier server would want per-entry reference counting instead.
- **No keep-alive.** Every response sends `Connection: close`; one request
  per accepted connection.
- **`GET` only**, no request body handling.
- **Shutdown doesn't drain in-flight requests.** `SIGINT`/`SIGTERM` stop
  accepting new connections immediately; already-dispatched worker threads
  are detached and finish independently rather than being tracked and
  joined. A fully graceful drain would need a thread registry.

## History

This started as a single 500-line `main.c` with no build system. While
splitting it into modules, three real bugs turned up and were fixed along
the way rather than just relocated:

- `strtok` on a function-local stack buffer, with the resulting pointer
  handed back to the caller — a dangling pointer the moment the parsing
  function returned. Fixed by having `http_request_parse` copy values into
  its caller's own struct instead of returning pointers into dead stack
  memory.
- Per-connection data living in a single stack variable in the accept loop,
  reused every iteration and handed to a new thread by pointer — a race
  where the next connection could overwrite it before the previous thread
  read it. Fixed by heap-allocating `ConnectionArgs` per connection, owned
  and freed by the worker thread.
- The LRU cache's linked list was read and written by every connection
  thread with no locking, and could free an entry's data mid-send. Fixed by
  the single-mutex design described above.
