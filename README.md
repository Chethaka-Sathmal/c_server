# C Server

A simple multi-threaded static file HTTP server written in C.  
Serves files from the `./public` directory and supports basic caching for up to 64 files.

## Features

- Serves static files (HTML, CSS, JS, images, videos)
- Basic LRU cache for faster file serving
- Multi-threaded request handling
- Custom error pages for common HTTP errors

## Usage

### Build

```sh
gcc -pthread -o c_server main.c
```

### Run

```sh
./c_server
```

The server listens on port `6969` by default.

## Directory Structure

- `main.c` - Main server source code
- `public/` - Place your static files here (e.g., `index.html`)
- `err/` - Custom error pages (e.g., `404.html`, `400.html`, etc.)

## Notes

- Only `GET` requests are supported.
- Supported file types: `.html`, `.css`, `.js`, `.png`, `.jpeg`, `.jpg`, `.mp4`, `.webm`, `.ogg`, `.avi`, `.mpeg`
- Error pages should be placed in the `err/` directory.
