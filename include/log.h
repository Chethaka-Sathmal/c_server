#ifndef C_SERVER_LOG_H
#define C_SERVER_LOG_H

/*
 * Opens `path` for append and uses it as the log destination for the
 * lifetime of the process. If path is NULL/empty, or can't be opened,
 * logging falls back to stdout. Thread-safe writes are provided by
 * log_access/log_error, each serialized with an internal mutex.
 */
int log_init(const char *path);
void log_close(void);

void log_access(const char *client_ip, const char *method, const char *path, int status);
void log_error(const char *fmt, ...);

#endif /* C_SERVER_LOG_H */
