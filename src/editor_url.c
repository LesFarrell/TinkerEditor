#include "editor_url.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static int ascii_starts_with(const char *text, size_t length, const char *prefix) {
    size_t prefix_length = strlen(prefix);
    if (length < prefix_length) return 0;
    for (size_t i = 0; i < prefix_length; i++)
        if (tolower((unsigned char)text[i]) != (unsigned char)prefix[i]) return 0;
    return 1;
}

static int url_scheme_length(const char *text, size_t length) {
    if (ascii_starts_with(text, length, "https://")) return 8;
    if (ascii_starts_with(text, length, "http://")) return 7;
    if (ascii_starts_with(text, length, "mailto:")) return 7;
    return 0;
}

static char *copy_url(const char *start, const char *end) {
    size_t length = (size_t)(end - start);
    char *url = (char *)malloc(length + 1);
    if (!url) return NULL;
    memcpy(url, start, length);
    url[length] = 0;
    return url;
}

static const char *markdown_target_end(const char *start, const char *end) {
    int nesting = 0;
    for (const char *p = start; p < end; p++) {
        if (*p == '\\' && p + 1 < end) { p++; continue; }
        if (*p == '(') nesting++;
        else if (*p == ')') {
            if (!nesting) return p;
            nesting--;
        } else if (!nesting && isspace((unsigned char)*p)) return p;
    }
    return end;
}

static char *markdown_url_at(const char *text, size_t length, size_t offset) {
    const char *end = text + length;
    for (const char *open = text; open < end; open++) {
        if (*open != '[' || (open > text && open[-1] == '\\')) continue;
        const char *label_end = open + 1;
        while (label_end < end && (*label_end != ']' || label_end[-1] == '\\')) label_end++;
        if (label_end + 1 >= end || label_end[1] != '(') continue;

        const char *target = label_end + 2;
        while (target < end && isspace((unsigned char)*target)) target++;
        int angle_bracket = target < end && *target == '<';
        if (angle_bracket) target++;
        const char *target_end = angle_bracket ? target : markdown_target_end(target, end);
        if (angle_bracket) {
            while (target_end < end && *target_end != '>') target_end++;
            if (target_end == end) continue;
        }
        if (!url_scheme_length(target, (size_t)(target_end - target))) continue;

        const char *close = target_end + (angle_bracket ? 1 : 0);
        while (close < end && *close != ')') close++;
        size_t link_start = (size_t)(open - text);
        size_t link_end = close < end ? (size_t)(close - text) : (size_t)(target_end - text);
        if (offset >= link_start && offset <= link_end) return copy_url(target, target_end);
        open = close < end ? close : target_end;
    }
    return NULL;
}

static int url_boundary_before(const char *text, size_t position) {
    if (!position) return 1;
    unsigned char previous = (unsigned char)text[position - 1];
    return !isalnum(previous) && previous != '_' && previous != '+' &&
        previous != '-' && previous != '.';
}

static int trailing_url_punctuation(unsigned char c) {
    return c == '.' || c == ',' || c == ';' || c == ':' || c == '!' || c == '?';
}

static char *bare_url_at(const char *text, size_t length, size_t offset) {
    for (size_t start = 0; start < length; start++) {
        int scheme_length = url_scheme_length(text + start, length - start);
        if (!scheme_length || !url_boundary_before(text, start)) continue;

        size_t finish = start + (size_t)scheme_length;
        int parentheses = 0;
        while (finish < length) {
            unsigned char c = (unsigned char)text[finish];
            if (isspace(c) || c == '<' || c == '>' || c == '"' || c == '\'') break;
            if (c == '(') parentheses++;
            else if (c == ')') {
                if (!parentheses) break;
                parentheses--;
            } else if (c == ']' || c == '}') break;
            finish++;
        }
        while (finish > start + (size_t)scheme_length &&
               trailing_url_punctuation((unsigned char)text[finish - 1])) finish--;
        if (offset >= start && offset < finish) return copy_url(text + start, text + finish);
        start = finish ? finish - 1 : start;
    }
    return NULL;
}

char *editor_url_at(const char *text, size_t length, size_t offset) {
    if (!text || offset >= length) return NULL;
    char *url = markdown_url_at(text, length, offset);
    return url ? url : bare_url_at(text, length, offset);
}
