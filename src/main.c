#include <stdlib.h>

#include "cache.h"
#include "config.h"
#include "log.h"
#include "server.h"

int main(void) {
    Config config;
    config_load(&config);

    log_init(config.log_file);

    Cache *cache = cache_create(config.cache_max_entries);
    if (cache == NULL) {
        log_error("main: failed to create cache");
        log_close();
        return EXIT_FAILURE;
    }

    Server server;
    if (server_init(&server, &config, cache) != 0) {
        log_error("main: failed to initialize server");
        cache_destroy(cache);
        log_close();
        return EXIT_FAILURE;
    }

    server_install_signal_handlers(&server);
    server_run(&server);

    cache_destroy(cache);
    log_close();

    return EXIT_SUCCESS;
}
