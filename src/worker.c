#include "worker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "http_response.h"
#include "log.h"
#include "mime.h"

static void respond_error(ConnectionArgs *args, int status_code) {
    const char *filename;
    switch (status_code) {
        case 400:
            filename = "400.html";
            break;
        case 404:
            filename = "404.html";
            break;
        case 405:
            filename = "405.html";
            break;
        case 415:
            filename = "415.html";
            break;
        default:
            filename = "500.html";
            status_code = 500;
            break;
    }

    char error_path[CONFIG_PATH_MAX + 16];
    snprintf(error_path, sizeof(error_path), "%s/%s", args->config->error_root, filename);

    http_response_send_error(args->sockfd, error_path, status_code);
    log_access(args->client_ip, args->request.valid ? args->request.method : "-",
               args->request.valid ? args->request.path : "-", status_code);
}

static void build_file_path(char *out, size_t out_len, const ConnectionArgs *args, char *ext_out,
                             size_t ext_out_len) {
    const char *path = args->request.path;

    if (args->request.ext[0] == '\0') {
        /* no extension in the request -> serve index.html under that path */
        strncpy(ext_out, ".html", ext_out_len - 1);
        ext_out[ext_out_len - 1] = '\0';

        size_t path_len = strlen(path);
        if (path_len > 0 && path[path_len - 1] == '/')
            snprintf(out, out_len, "%s%sindex.html", args->config->document_root, path);
        else
            snprintf(out, out_len, "%s%s/index.html", args->config->document_root, path);
    } else {
        strncpy(ext_out, args->request.ext, ext_out_len - 1);
        ext_out[ext_out_len - 1] = '\0';
        snprintf(out, out_len, "%s%s", args->config->document_root, path);
    }
}

void *worker_handle_connection(void *arg) {
    ConnectionArgs *args = (ConnectionArgs *)arg;

    if (!args->request.valid) {
        respond_error(args, 400);
        goto done;
    }

    if (strcmp(args->request.method, "GET") != 0) {
        respond_error(args, 405);
        goto done;
    }

    char ext[HTTP_EXT_MAX];
    char file_path[HTTP_PATH_MAX + CONFIG_PATH_MAX];
    build_file_path(file_path, sizeof(file_path), args, ext, sizeof(ext));

    const char *content_type = mime_lookup(ext);
    if (content_type == NULL) {
        respond_error(args, 415);
        goto done;
    }

    if (access(file_path, F_OK) != 0) {
        respond_error(args, 404);
        goto done;
    }

    if (cache_serve(args->cache, args->sockfd, file_path, content_type) == 0) {
        log_access(args->client_ip, args->request.method, args->request.path, 200);
    } else {
        /* A response may already be partially sent (e.g. a mid-stream
         * send() failure), so we don't attempt a second header here --
         * just log and close, same as if the client had dropped early. */
        log_error("failed to serve %s to %s", file_path, args->client_ip);
    }

done:
    close(args->sockfd);
    free(args);
    return NULL;
}
