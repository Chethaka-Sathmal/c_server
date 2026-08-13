#include "config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CONFIG_LINE_MAX 1024

static const char *DEV_CONFIG_PATH = "./c_server.conf";
static const char *INSTALLED_CONFIG_PATH = "/etc/c_server/c_server.conf";

static void set_defaults(Config *cfg) {
    cfg->port = 6969;
    cfg->backlog = 10;
    cfg->cache_max_entries = 64;
    strcpy(cfg->document_root, "./srv/www");
    strcpy(cfg->error_root, "./share/errors");
    cfg->log_file[0] = '\0';
}

static char *trim(char *s) {
    while (isspace((unsigned char)*s))
        s++;

    if (*s == '\0')
        return s;

    char *end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end))
        *end-- = '\0';

    return s;
}

static void apply_line(Config *cfg, char *line) {
    char *hash = strchr(line, '#');
    if (hash != NULL)
        *hash = '\0';

    char *eq = strchr(line, '=');
    if (eq == NULL)
        return;

    *eq = '\0';
    char *key = trim(line);
    char *value = trim(eq + 1);

    if (*key == '\0' || *value == '\0')
        return;

    if (strcmp(key, "port") == 0) {
        cfg->port = atoi(value);
    } else if (strcmp(key, "backlog") == 0) {
        cfg->backlog = atoi(value);
    } else if (strcmp(key, "cache_max_entries") == 0) {
        cfg->cache_max_entries = atoi(value);
    } else if (strcmp(key, "document_root") == 0) {
        strncpy(cfg->document_root, value, CONFIG_PATH_MAX - 1);
        cfg->document_root[CONFIG_PATH_MAX - 1] = '\0';
    } else if (strcmp(key, "error_root") == 0) {
        strncpy(cfg->error_root, value, CONFIG_PATH_MAX - 1);
        cfg->error_root[CONFIG_PATH_MAX - 1] = '\0';
    } else if (strcmp(key, "log_file") == 0) {
        strncpy(cfg->log_file, value, CONFIG_PATH_MAX - 1);
        cfg->log_file[CONFIG_PATH_MAX - 1] = '\0';
    }
    /* unknown keys are ignored so future config files stay forward-compatible */
}

static int load_file(Config *cfg, const char *path) {
    FILE *f = fopen(path, "r");
    if (f == NULL)
        return -1;

    char line[CONFIG_LINE_MAX];
    while (fgets(line, sizeof(line), f) != NULL)
        apply_line(cfg, line);

    fclose(f);
    return 0;
}

void config_load(Config *cfg) {
    set_defaults(cfg);

    if (load_file(cfg, DEV_CONFIG_PATH) == 0)
        return;

    load_file(cfg, INSTALLED_CONFIG_PATH);
}
