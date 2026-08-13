#ifndef C_SERVER_HTTP_REQUEST_H
#define C_SERVER_HTTP_REQUEST_H

#define HTTP_METHOD_MAX 16
#define HTTP_PATH_MAX 512
#define HTTP_EXT_MAX 16

typedef struct {
    char method[HTTP_METHOD_MAX];
    char path[HTTP_PATH_MAX];
    char ext[HTTP_EXT_MAX]; /* empty string if the path has no extension */
    int valid;
} HttpRequest;

/*
 * Parses the request line of a raw HTTP request buffer into `out`, copying
 * method/path/extension into out's own fixed-size fields (never returning a
 * pointer into a temporary buffer). Sets out->valid on success; on malformed
 * input (missing method or path) out->valid is 0 and the rest of *out is
 * undefined.
 */
void http_request_parse(const char *raw, HttpRequest *out);

#endif /* C_SERVER_HTTP_REQUEST_H */
