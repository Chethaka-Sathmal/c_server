#ifndef C_SERVER_HTTP_RESPONSE_H
#define C_SERVER_HTTP_RESPONSE_H

/* Returns the standard reason phrase for a status code (e.g. "Not Found"). */
const char *http_response_status_message(int code);

/*
 * Writes (sends) just the HTTP response header line + headers for the given
 * status/content type/length. Shared by the cache module (for cache hits and
 * fresh loads) and http_response_send_error below. Does not touch the
 * socket's lifetime — the caller is responsible for closing it.
 */
void http_response_write_header(int sockfd, int status, const char *status_msg, const char *content_type,
                                 long content_length);

/*
 * Sends the static error page at `error_page_path` (e.g.
 * "<error_root>/404.html") with the given status code. If the error page
 * itself can't be opened, falls back to a minimal inline HTML body so the
 * client still gets a well-formed response. Does not close sockfd.
 */
void http_response_send_error(int sockfd, const char *error_page_path, int status_code);

#endif /* C_SERVER_HTTP_RESPONSE_H */
