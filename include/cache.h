#ifndef C_SERVER_CACHE_H
#define C_SERVER_CACHE_H

typedef struct Cache Cache;

Cache *cache_create(int max_entries);
void cache_destroy(Cache *cache);

/*
 * Serves the file at `path` to `sockfd` using the cache: on a hit it sends
 * straight from cached memory (and marks the entry most-recently-used); on
 * a miss it reads the file from disk, stores it in the cache (evicting the
 * least-recently-used entry if the cache is full), then serves it.
 * content_type is used for the response header and, on a miss, stored
 * alongside the cached bytes.
 *
 * The cache's internal mutex is held for the entire lookup-or-load + send
 * sequence, so an entry can never be evicted and freed out from under a
 * send that's still in progress on another thread. This serializes cache
 * access across threads in exchange for that safety guarantee, which is a
 * reasonable tradeoff at the scale this server is built for; a busier
 * server would want per-entry reference counting instead.
 *
 * Returns 0 on success, -1 if the file couldn't be read from disk or the
 * send failed.
 */
int cache_serve(Cache *cache, int sockfd, const char *path, const char *content_type);

#endif /* C_SERVER_CACHE_H */
