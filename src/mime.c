#include "mime.h"

#include <string.h>

typedef struct {
    const char *ext;
    const char *content_type;
} MimeEntry;

static const MimeEntry MIME_TABLE[] = {
    {".html", "text/html"},
    {".css", "text/css"},
    {".js", "application/javascript"},
    {".png", "image/png"},
    {".jpeg", "image/jpeg"},
    {".jpg", "image/jpg"},
    {".mp4", "video/mp4"},
    {".webm", "video/webm"},
    {".ogg", "video/ogg"},
    {".avi", "video/x-msvideo"},
    {".mpeg", "video/mpeg"},
};

static const size_t MIME_TABLE_LEN = sizeof(MIME_TABLE) / sizeof(MIME_TABLE[0]);

const char *mime_lookup(const char *ext) {
    if (ext == NULL)
        return NULL;

    for (size_t i = 0; i < MIME_TABLE_LEN; i++) {
        if (strcmp(ext, MIME_TABLE[i].ext) == 0)
            return MIME_TABLE[i].content_type;
    }

    return NULL;
}
