#include "http_request.h"

#include <string.h>

#define REQUEST_LINE_MAX 4096

void http_request_parse(const char *raw, HttpRequest *out) {
    memset(out, 0, sizeof(*out));

    if (raw == NULL)
        return;

    /* Local copy: strtok_r is destructive and we only ever read out of it
     * before this function returns, so this buffer never escapes as a
     * dangling pointer the way the original per-field parsers did. */
    char copy[REQUEST_LINE_MAX];
    strncpy(copy, raw, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = '\0';

    char *saveptr = NULL;
    char *method = strtok_r(copy, " ", &saveptr);
    char *path = strtok_r(NULL, " ", &saveptr);

    if (method == NULL || path == NULL)
        return;

    strncpy(out->method, method, sizeof(out->method) - 1);
    strncpy(out->path, path, sizeof(out->path) - 1);

    /* Only treat a '.' as an extension if it appears in the final path
     * segment, so a dotted directory name (e.g. "/some.dir/file") doesn't
     * get misread as an extension. */
    char *dot = strrchr(out->path, '.');
    char *slash = strrchr(out->path, '/');
    if (dot != NULL && (slash == NULL || dot > slash))
        strncpy(out->ext, dot, sizeof(out->ext) - 1);

    out->valid = 1;
}
