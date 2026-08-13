#ifndef C_SERVER_MIME_H
#define C_SERVER_MIME_H

/*
 * Returns the MIME content type for a file extension (e.g. ".html"),
 * or NULL if the extension isn't in the supported whitelist.
 */
const char *mime_lookup(const char *ext);

#endif /* C_SERVER_MIME_H */
