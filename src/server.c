#include "server.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "http_request.h"
#include "log.h"
#include "worker.h"

#define REQUEST_BUFFER_SIZE 4096

/* A signal handler can't be handed a Server*, so the fd it needs to close
 * is tracked at file scope. Only server_init/server_run touch g_listen_fd
 * outside of the handler, and only before/after the accept loop runs, so
 * there's no data race with the handler's read of it. */
static volatile sig_atomic_t g_shutdown = 0;
static int g_listen_fd = -1;

static void handle_shutdown_signal(int sig) {
    (void)sig;
    g_shutdown = 1;
    if (g_listen_fd >= 0)
        close(g_listen_fd);
}

int server_init(Server *server, const Config *config, Cache *cache) {
    server->config = config;
    server->cache = cache;

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("server_init: socket");
        return -1;
    }

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons((uint16_t)config->port);
    address.sin_addr.s_addr = INADDR_ANY;

    if (bind(fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("server_init: bind");
        close(fd);
        return -1;
    }

    if (listen(fd, config->backlog) < 0) {
        perror("server_init: listen");
        close(fd);
        return -1;
    }

    server->listen_fd = fd;
    g_listen_fd = fd;

    return 0;
}

void server_install_signal_handlers(Server *server) {
    (void)server; /* the handler closes the module-level g_listen_fd */

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_shutdown_signal;
    sigemptyset(&sa.sa_mask);

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}

static void dispatch_connection(Server *server, int conn_fd, const struct sockaddr_in *peer,
                                 const char *request_buf) {
    ConnectionArgs *args = malloc(sizeof(ConnectionArgs));
    if (args == NULL) {
        log_error("dispatch_connection: out of memory, dropping connection");
        close(conn_fd);
        return;
    }

    args->sockfd = conn_fd;
    args->config = server->config;
    args->cache = server->cache;

    inet_ntop(AF_INET, &peer->sin_addr, args->client_ip, sizeof(args->client_ip));
    http_request_parse(request_buf, &args->request);

    pthread_t thread;
    if (pthread_create(&thread, NULL, worker_handle_connection, args) != 0) {
        log_error("dispatch_connection: pthread_create failed");
        close(conn_fd);
        free(args);
        return;
    }

    pthread_detach(thread);
}

void server_run(Server *server) {
    printf("c_server listening on port %d\n", server->config->port);

    while (!g_shutdown) {
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);

        int conn_fd = accept(server->listen_fd, (struct sockaddr *)&peer, &peer_len);
        if (conn_fd < 0) {
            if (g_shutdown)
                break;
            continue;
        }

        char request[REQUEST_BUFFER_SIZE] = {0};
        ssize_t received = recv(conn_fd, request, sizeof(request) - 1, 0);
        if (received <= 0) {
            close(conn_fd);
            continue;
        }

        dispatch_connection(server, conn_fd, &peer, request);
    }

    printf("c_server shutting down\n");
}
