#ifndef TINKEREDIT_EDITOR_URL_H
#define TINKEREDIT_EDITOR_URL_H

#include <stddef.h>

/* Returns an allocated http(s) or mailto URL when offset lies on a bare URL
   or anywhere within an inline Markdown link that targets one. */
char *editor_url_at(const char *text, size_t length, size_t offset);

#endif
