#include "log.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <time.h>

static FILE *log_fp = NULL;
static pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

static void write_timestamp(FILE *fp) {
    time_t now = time(NULL);
    struct tm tm_utc;
    gmtime_r(&now, &tm_utc);

    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm_utc);
    fprintf(fp, "%s ", buf);
}

int log_init(const char *path) {
    if (path == NULL || path[0] == '\0') {
        log_fp = stdout;
        return 0;
    }

    log_fp = fopen(path, "a");
    if (log_fp == NULL) {
        fprintf(stderr, "log_init: could not open %s, falling back to stdout\n", path);
        log_fp = stdout;
        return -1;
    }

    return 0;
}

void log_close(void) {
    if (log_fp != NULL && log_fp != stdout)
        fclose(log_fp);
    log_fp = NULL;
}

void log_access(const char *client_ip, const char *method, const char *path, int status) {
    FILE *fp = log_fp != NULL ? log_fp : stdout;

    pthread_mutex_lock(&log_mutex);
    write_timestamp(fp);
    fprintf(fp, "ACCESS %s %s %s %d\n", client_ip, method, path, status);
    fflush(fp);
    pthread_mutex_unlock(&log_mutex);
}

void log_error(const char *fmt, ...) {
    FILE *fp = log_fp != NULL ? log_fp : stdout;

    pthread_mutex_lock(&log_mutex);
    write_timestamp(fp);
    fprintf(fp, "ERROR  ");

    va_list args;
    va_start(args, fmt);
    vfprintf(fp, fmt, args);
    va_end(args);

    fprintf(fp, "\n");
    fflush(fp);
    pthread_mutex_unlock(&log_mutex);
}
