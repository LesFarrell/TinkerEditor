#include "symbol_definition.h"

#include <ctype.h>
#include <string.h>

static int identifier_char(unsigned char c) {
    return isalnum(c) || c == '_' || c >= 0x80;
}

static int identifier_start(unsigned char c) {
    return isalpha(c) || c == '_' || c >= 0x80;
}

static int equal_char(unsigned char left, unsigned char right, int ignore_case) {
    if (ignore_case) return tolower(left) == tolower(right);
    return left == right;
}

static int equal_word(const char *left, size_t left_length,
                      const char *right, int ignore_case) {
    size_t right_length = strlen(right);
    if (left_length != right_length) return 0;
    for (size_t i = 0; i < left_length; i++)
        if (!equal_char((unsigned char)left[i], (unsigned char)right[i], ignore_case)) return 0;
    return 1;
}

static int equal_identifier(const char *left, const char *right,
                            size_t length, int ignore_case) {
    for (size_t i = 0; i < length; i++)
        if (!equal_char((unsigned char)left[i], (unsigned char)right[i], ignore_case)) return 0;
    return 1;
}

static const char *skip_space(const char *at, const char *end) {
    while (at < end && isspace((unsigned char)*at)) at++;
    return at;
}

static int starts_word(const char *at, const char *end, const char *word) {
    size_t length = strlen(word);
    return (size_t)(end - at) >= length && memcmp(at, word, length) == 0 &&
        (at + length == end || !identifier_char((unsigned char)at[length]));
}

static int line_is_comment(const char *line, const char *end) {
    line = skip_space(line, end);
    return line < end && ((line[0] == '/' && line + 1 < end && line[1] == '/') ||
        (line[0] == '/' && line + 1 < end && line[1] == '*') ||
        (line[0] == '-' && line + 1 < end && line[1] == '-') || line[0] == '*');
}

static int previous_word(const char *line, const char *at,
                         const char **word_start, const char **word_end) {
    const char *p = at;
    while (p > line && (isspace((unsigned char)p[-1]) || p[-1] == '*' || p[-1] == '&')) p--;
    *word_end = p;
    while (p > line && identifier_char((unsigned char)p[-1])) p--;
    *word_start = p;
    return *word_start < *word_end;
}

static int declaration_keyword(const char *word, size_t length, Language language) {
    static const char *const common[] = {
        "class", "const", "define", "enum", "function", "interface", "let",
        "local", "namespace", "record", "struct", "type", "typedef", "var"
    };
    for (size_t i = 0; i < sizeof(common) / sizeof(common[0]); i++)
        if (equal_word(word, length, common[i], 0)) return 1;
    if (language == LANG_PYTHON && (equal_word(word, length, "def", 0) ||
                                    equal_word(word, length, "async", 0))) return 1;
    if (language == LANG_CPP && (equal_word(word, length, "fn", 0) ||
                                 equal_word(word, length, "func", 0))) return 1;
    return language == LANG_POWERSHELL && equal_word(word, length, "function", 1);
}

static int non_type_keyword(const char *word, size_t length) {
    static const char *const words[] = {
        "break", "case", "continue", "do", "else", "for", "goto", "if",
        "new", "return", "sizeof", "switch", "throw", "while", "yield"
    };
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++)
        if (equal_word(word, length, words[i], 0)) return 1;
    return 0;
}

static int uppercase_identifier(const char *start, const char *end) {
    int letter = 0;
    for (const char *p = start; p < end; p++) {
        unsigned char c = (unsigned char)*p;
        if (islower(c)) return 0;
        if (isalpha(c)) letter = 1;
    }
    return letter;
}

static int followed_by_body(const char *at, const char *end) {
    int depth = 0;
    for (const char *p = at; p < end; p++) {
        if (*p == '(') depth++;
        else if (*p == ')' && depth > 0) depth--;
        else if (!depth && *p == '{') return 1;
    }
    return 0;
}

static int definition_score(const char *line, const char *line_end,
                            const char *name, const char *name_end,
                            Language language) {
    const char *trimmed = skip_space(line, line_end);
    if (line_is_comment(line, line_end)) return 0;

    if (trimmed < line_end && *trimmed == '#') {
        const char *directive = skip_space(trimmed + 1, line_end);
        if (!starts_word(directive, line_end, "define")) return 0;
        const char *defined = skip_space(directive + 6, line_end);
        return defined == name ? 120 : 0;
    }
    if (trimmed < line_end && *trimmed == '#' && language == LANG_PYTHON) return 0;

    const char *before_start = NULL, *before_end = NULL;
    int has_previous = previous_word(line, name, &before_start, &before_end);
    size_t before_length = has_previous ? (size_t)(before_end - before_start) : 0;
    const char *after = skip_space(name_end, line_end);

    if (has_previous && declaration_keyword(before_start, before_length, language)) return 110;
    if (name > line && name[-1] == '$' && language == LANG_POWERSHELL &&
        after < line_end && *after == '=') return 95;

    if (after < line_end && *after == '(') {
        if (has_previous && !non_type_keyword(before_start, before_length)) return 100;
        if (name == trimmed && followed_by_body(after, line_end)) return 100;
    }

    if (after < line_end && *after == '=' &&
        (after + 1 == line_end || (after[1] != '=' && after[1] != '>'))) return 80;

    if (has_previous && !non_type_keyword(before_start, before_length) &&
        after < line_end && (*after == ';' || *after == ',' || *after == '[')) return 90;

    if (after < line_end && *after == ',' && uppercase_identifier(name, name_end)) return 70;
    return 0;
}

static void line_bounds(const char *text, const char *end, const char *at,
                        const char **line, const char **line_end) {
    const char *start = at;
    while (start > text && start[-1] != '\r' && start[-1] != '\n') start--;
    const char *finish = at;
    while (finish < end && *finish != '\r' && *finish != '\n') finish++;
    *line = start;
    *line_end = finish;
}

int symbol_identifier_at(const char *text, size_t length, size_t position,
                         size_t *start, size_t *end) {
    if (!text || !start || !end || position >= length) return 0;
    if (!identifier_char((unsigned char)text[position]) && position > 0 &&
        identifier_char((unsigned char)text[position - 1])) position--;
    if (!identifier_char((unsigned char)text[position])) return 0;

    size_t word_start = position, word_end = position + 1;
    while (word_start > 0 && identifier_char((unsigned char)text[word_start - 1])) word_start--;
    while (word_end < length && identifier_char((unsigned char)text[word_end])) word_end++;
    if (!identifier_start((unsigned char)text[word_start])) return 0;
    *start = word_start;
    *end = word_end;
    return 1;
}

int symbol_definition_find_name(const char *text, size_t length,
                                const char *name, size_t name_length,
                                Language language, size_t *start, size_t *end) {
    if (!text || !name || !name_length || !start || !end ||
        !identifier_start((unsigned char)name[0])) return 0;
    int ignore_case = language == LANG_POWERSHELL || language == LANG_BATCH || language == LANG_SQL;
    int best_score = 0;
    size_t best_start = 0, best_distance = 0;
    const char *document_end = text + length;
    for (size_t candidate = 0; candidate + name_length <= length; candidate++) {
        if ((candidate && identifier_char((unsigned char)text[candidate - 1])) ||
            (candidate + name_length < length &&
             identifier_char((unsigned char)text[candidate + name_length]))) continue;
        if (!equal_identifier(text + candidate, name, name_length, ignore_case)) continue;

        const char *line = NULL, *line_end = NULL;
        line_bounds(text, document_end, text + candidate, &line, &line_end);
        int score = definition_score(line, line_end, text + candidate,
                                     text + candidate + name_length, language);
        size_t distance = candidate;
        if (score > best_score || (score == best_score && score && distance < best_distance)) {
            best_score = score;
            best_start = candidate;
            best_distance = distance;
        }
        candidate += name_length - 1;
    }
    if (!best_score) return 0;
    *start = best_start;
    *end = best_start + name_length;
    return 1;
}

int symbol_definition_find(const char *text, size_t length, size_t position,
                           Language language, size_t *start, size_t *end) {
    size_t word_start = 0, word_end = 0;
    if (!symbol_identifier_at(text, length, position, &word_start, &word_end)) return 0;
    return symbol_definition_find_name(text, length, text + word_start,
                                       word_end - word_start, language, start, end);
}
