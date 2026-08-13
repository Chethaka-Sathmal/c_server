#include "http_response.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/sendfile.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "log.h"

#define SENDFILE_CHUNK 4096

const char *http_response_status_message(int code) {
    switch (code) {
        case 200:
            return "OK";
        case 400:
            return "Bad Request";
        case 404:
            return "Not Found";
        case 405:
            return "Method Not Allowed";
        case 415:
            return "Unsupported Media Type";
        case 500:
            return "Internal Server Error";
        default:
            return "Unknown";
    }
}

void http_response_write_header(int sockfd, int status, const char *status_msg, const char *content_type,
                                 long content_length) {
    char header[256];
    snprintf(header, sizeof(header),
             "HTTP/1.1 %d %s\r\n"
             "Content-Type: %s\r\n"
             "Content-Length: %ld\r\n"
             "Connection: close\r\n"
             "\r\n",
             status, status_msg, content_type, content_length);

    send(sockfd, header, strlen(header), 0);
}

static void send_fallback_body(int sockfd, int status_code) {
    static const char body[] = "<html><body><h1>Error</h1></body></html>";
    http_response_write_header(sockfd, status_code, http_response_status_message(status_code), "text/html",
                                (long)(sizeof(body) - 1));
    send(sockfd, body, sizeof(body) - 1, 0);
}

void http_response_send_error(int sockfd, const char *error_page_path, int status_code) {
    int fd = open(error_page_path, O_RDONLY);
    if (fd < 0) {
        log_error("could not open error page %s, sending fallback body", error_page_path);
        send_fallback_body(sockfd, status_code);
        return;
    }

    struct stat st;
    if (fstat(fd, &st) < 0) {
        close(fd);
        send_fallback_body(sockfd, status_code);
        return;
    }

    http_response_write_header(sockfd, status_code, http_response_status_message(status_code), "text/html",
                                st.st_size);

    off_t offset = 0;
    while (offset < st.st_size) {
        ssize_t sent = sendfile(sockfd, fd, &offset, SENDFILE_CHUNK);
        if (sent <= 0) {
            log_error("sendfile failed for error page %s", error_page_path);
            break;
        }
    }

    close(fd);
}
