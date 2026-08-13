#ifndef C_SERVER_SERVER_H
#define C_SERVER_SERVER_H

#include "cache.h"
#include "config.h"

typedef struct {
    int listen_fd;
    const Config *config;
    Cache *cache;
} Server;

/* Creates, binds, and listens on config->port. Returns 0 on success, -1 on
 * failure (with a message already printed via perror). */
int server_init(Server *server, const Config *config, Cache *cache);

/*
 * Installs SIGINT/SIGTERM handlers that trigger a graceful shutdown: the
 * listening socket is closed (async-signal-safe), which unblocks the
 * accept() call in server_run so its loop can notice and exit cleanly.
 * Must be called after server_init.
 */
void server_install_signal_handlers(Server *server);

/*
 * Runs the accept loop, dispatching each connection to a detached worker
 * thread, until a shutdown signal is received. Blocks the calling thread.
 */
void server_run(Server *server);

#endif /* C_SERVER_SERVER_H */
