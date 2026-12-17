#ifndef TINKEREDIT_SYMBOL_DEFINITION_H
#define TINKEREDIT_SYMBOL_DEFINITION_H

#include <stddef.h>

#include "editor_language.h"

/* Finds the most likely declaration of the identifier at position within a
   single document. Returns nonzero and fills the identifier byte range when
   a supported declaration shape is found. */
int symbol_definition_find(const char *text, size_t length, size_t position,
                           Language language, size_t *start, size_t *end);
int symbol_identifier_at(const char *text, size_t length, size_t position,
                         size_t *start, size_t *end);
int symbol_definition_find_name(const char *text, size_t length,
                                const char *name, size_t name_length,
                                Language language, size_t *start, size_t *end);

#endif
