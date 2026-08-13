#include "cache.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "http_request.h"
#include "http_response.h"
#include "log.h"

typedef struct CacheEntry {
    char path[HTTP_PATH_MAX];
    char *data;
    long size;
    char content_type[64];
} CacheEntry;

typedef struct CacheNode {
    struct CacheNode *next;
    struct CacheNode *prev;
    CacheEntry *entry;
} CacheNode;

struct Cache {
    CacheNode *top;    /* most recently used */
    CacheNode *bottom; /* least recently used */
    int count;
    int max_entries;
    pthread_mutex_t mutex;
};

Cache *cache_create(int max_entries) {
    Cache *cache = malloc(sizeof(Cache));
    if (cache == NULL)
        return NULL;

    cache->top = NULL;
    cache->bottom = NULL;
    cache->count = 0;
    cache->max_entries = max_entries > 0 ? max_entries : 1;
    pthread_mutex_init(&cache->mutex, NULL);

    return cache;
}

static void free_entry(CacheEntry *entry) {
    free(entry->data);
    free(entry);
}

void cache_destroy(Cache *cache) {
    if (cache == NULL)
        return;

    CacheNode *node = cache->top;
    while (node != NULL) {
        CacheNode *next = node->next;
        free_entry(node->entry);
        free(node);
        node = next;
    }

    pthread_mutex_destroy(&cache->mutex);
    free(cache);
}

/* The following helpers all require the caller to hold cache->mutex. */

static CacheNode *find_node(Cache *cache, const char *path) {
    for (CacheNode *node = cache->top; node != NULL; node = node->next) {
        if (strcmp(node->entry->path, path) == 0)
            return node;
    }
    return NULL;
}

static void unlink_node(Cache *cache, CacheNode *node) {
    if (node->prev != NULL)
        node->prev->next = node->next;
    else
        cache->top = node->next;

    if (node->next != NULL)
        node->next->prev = node->prev;
    else
        cache->bottom = node->prev;

    node->prev = NULL;
    node->next = NULL;
}

static void push_top(Cache *cache, CacheNode *node) {
    node->prev = NULL;
    node->next = cache->top;

    if (cache->top != NULL)
        cache->top->prev = node;
    cache->top = node;

    if (cache->bottom == NULL)
        cache->bottom = node;
}

static void move_to_top(Cache *cache, CacheNode *node) {
    if (cache->top == node)
        return;

    unlink_node(cache, node);
    push_top(cache, node);
}

static void evict_lru(Cache *cache) {
    if (cache->bottom == NULL)
        return;

    CacheNode *victim = cache->bottom;
    unlink_node(cache, victim);
    free_entry(victim->entry);
    free(victim);
    cache->count--;
}

static CacheEntry *load_entry(const char *path, const char *content_type) {
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return NULL;

    struct stat st;
    if (fstat(fd, &st) < 0) {
        close(fd);
        return NULL;
    }

    char *data = malloc(st.st_size);
    if (data == NULL) {
        close(fd);
        return NULL;
    }

    ssize_t bytes_read = read(fd, data, st.st_size);
    close(fd);
    if (bytes_read != st.st_size) {
        free(data);
        return NULL;
    }

    CacheEntry *entry = malloc(sizeof(CacheEntry));
    if (entry == NULL) {
        free(data);
        return NULL;
    }

    strncpy(entry->path, path, sizeof(entry->path) - 1);
    entry->path[sizeof(entry->path) - 1] = '\0';
    entry->data = data;
    entry->size = st.st_size;
    strncpy(entry->content_type, content_type, sizeof(entry->content_type) - 1);
    entry->content_type[sizeof(entry->content_type) - 1] = '\0';

    return entry;
}

static int send_entry(int sockfd, const CacheEntry *entry) {
    http_response_write_header(sockfd, 200, "OK", entry->content_type, entry->size);

    long offset = 0;
    while (offset < entry->size) {
        ssize_t sent = send(sockfd, entry->data + offset, entry->size - offset, 0);
        if (sent <= 0) {
            log_error("cache: send failed for %s", entry->path);
            return -1;
        }
        offset += sent;
    }

    return 0;
}

int cache_serve(Cache *cache, int sockfd, const char *path, const char *content_type) {
    pthread_mutex_lock(&cache->mutex);

    CacheNode *node = find_node(cache, path);

    if (node == NULL) {
        CacheEntry *entry = load_entry(path, content_type);
        if (entry == NULL) {
            pthread_mutex_unlock(&cache->mutex);
            return -1;
        }

        node = malloc(sizeof(CacheNode));
        if (node == NULL) {
            free_entry(entry);
            pthread_mutex_unlock(&cache->mutex);
            return -1;
        }
        node->entry = entry;
        node->prev = NULL;
        node->next = NULL;

        if (cache->count >= cache->max_entries)
            evict_lru(cache);
        else
            cache->count++;

        push_top(cache, node);
    } else {
        move_to_top(cache, node);
    }

    int result = send_entry(sockfd, node->entry);

    pthread_mutex_unlock(&cache->mutex);
    return result;
}
