#ifndef C_SERVER_CONFIG_H
#define C_SERVER_CONFIG_H

#define CONFIG_PATH_MAX 512

typedef struct {
    int port;
    int backlog;
    int cache_max_entries;
    char document_root[CONFIG_PATH_MAX];
    char error_root[CONFIG_PATH_MAX];
    char log_file[CONFIG_PATH_MAX]; /* empty string means log to stdout */
} Config;

/*
 * Populates cfg with built-in defaults, then overlays values found in the
 * first config file that exists, searched in order:
 *   1. ./c_server.conf         (cwd, for running straight from the repo)
 *   2. /etc/c_server/c_server.conf (installed location)
 * If neither file exists, cfg is left at the built-in defaults.
 */
void config_load(Config *cfg);

#endif /* C_SERVER_CONFIG_H */
