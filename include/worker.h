#ifndef C_SERVER_WORKER_H
#define C_SERVER_WORKER_H

#include "cache.h"
#include "config.h"
#include "http_request.h"

#define WORKER_CLIENT_IP_MAX 16 /* server only binds AF_INET, so dotted-quad is enough */

/*
 * Per-connection state. One of these is heap-allocated per accepted
 * connection (never a stack variable reused across loop iterations, which
 * was the original design's race condition) and owned by the worker thread
 * that receives it: worker_handle_connection frees it before returning.
 */
typedef struct {
    int sockfd;
    char client_ip[WORKER_CLIENT_IP_MAX];
    HttpRequest request;
    const Config *config; /* read-only after startup, safe to share across threads */
    Cache *cache;          /* internally thread-safe */
} ConnectionArgs;

/*
 * pthread_create-compatible thread entry point. Takes ownership of the
 * heap-allocated ConnectionArgs passed in `arg`: closes the connection
 * socket and frees `arg` before returning, on every code path.
 */
void *worker_handle_connection(void *arg);

#endif /* C_SERVER_WORKER_H */
