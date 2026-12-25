#include "tree_sitter/alloc.h"
#include "tree_sitter/parser.h"

#include <stdint.h>
#include <string.h>
#include <wctype.h>

enum TokenType {
    STRING_START,
    STRING_CONTENT,
    STRING_END,
    KEYWORD_NAME,
};

enum {
    SINGLE_QUOTE = 1 << 0,
    DOUBLE_QUOTE = 1 << 1,
    TRIPLE = 1 << 2,
};

// GoogleSQL string literals do not nest, so the open delimiter is the whole state. ~keep
typedef struct {
    uint8_t delimiter;
} Scanner;

static inline void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

static bool finish(Scanner *scanner, TSLexer *lexer) {
    scanner->delimiter = 0;
    lexer->result_symbol = STRING_END;
    return true;
}

// Returns one token of an open string: a run of content, or the closing delimiter. ~keep
static bool scan_in_string(Scanner *scanner, TSLexer *lexer) {
    int32_t quote = (scanner->delimiter & SINGLE_QUOTE) ? '\'' : '"';
    bool triple = scanner->delimiter & TRIPLE;
    bool has_content = false;

    lexer->result_symbol = STRING_CONTENT;
    while (!lexer->eof(lexer)) {
        if (lexer->lookahead == quote) {
            lexer->mark_end(lexer);
            advance(lexer);
            if (!triple) {
                if (has_content) {
                    return true;
                }
                lexer->mark_end(lexer);
                return finish(scanner, lexer);
            }
            if (lexer->lookahead == quote) {
                advance(lexer);
                if (lexer->lookahead == quote) {
                    if (has_content) {
                        return true;
                    }
                    advance(lexer);
                    lexer->mark_end(lexer);
                    return finish(scanner, lexer);
                }
            }
            // One or two quotes inside a triple-quoted string are content. ~keep
            lexer->mark_end(lexer);
            return true;
        }
        if (lexer->lookahead == '\\') {
            // A backslash keeps the next character from closing the string, raw strings included. ~keep
            advance(lexer);
            has_content = true;
            if (triple && lexer->lookahead == '\r') {
                advance(lexer);
            }
        }
        if (lexer->eof(lexer) || (!triple && (lexer->lookahead == '\n' || lexer->lookahead == '\r'))) {
            break;
        }
        advance(lexer);
        has_content = true;
    }
    // An unterminated string is one token: rescanning it from each position is quadratic. ~keep
    return has_content;
}

// What may follow a statement keyword where it starts no statement. ~keep
enum {
    // `delete FROM t` is a statement, so `FROM` proves nothing after `delete`.
    BEFORE_FROM = 1 << 0,
    // A keyword whose statement needs more after it, so the end of a statement or of the input proves a name.
    BEFORE_END = 1 << 1,
    // A keyword whose statement cannot go on with an operator or a word that continues an expression.
    BEFORE_OPERATOR = 1 << 2,
};

typedef struct {
    const char *word;
    uint8_t followers;
} StatementKeyword;

#define OPERAND (BEFORE_END | BEFORE_OPERATOR | BEFORE_FROM)

static const StatementKeyword STATEMENT_KEYWORDS[] = {
    {"alter", OPERAND},
    // A block or a loop may open with a query that starts at `FROM`.
    {"begin", BEFORE_END | BEFORE_OPERATOR},
    {"break", 0},
    {"call", OPERAND},
    {"continue", 0},
    {"declare", OPERAND},
    {"delete", BEFORE_END | BEFORE_OPERATOR},
    {"drop", OPERAND},
    {"execute", OPERAND},
    {"export", OPERAND},
    {"grant", OPERAND},
    {"insert", OPERAND},
    {"iterate", 0},
    {"leave", 0},
    {"load", OPERAND},
    {"loop", BEFORE_END | BEFORE_OPERATOR},
    {"raise", 0},
    {"repeat", BEFORE_END | BEFORE_OPERATOR},
    {"return", 0},
    {"revoke", OPERAND},
    {"truncate", OPERAND},
    {"update", OPERAND},
    // The condition of `WHILE` is an expression, which may start with `NOT`, so no operator word proves a name.
    {"while", BEFORE_END | BEFORE_FROM},
};

// Reserved words that no statement continues with and none starts with. ~keep
static const char *const CLAUSE_WORDS[] = {
    "as", "except", "group", "having", "intersect", "limit", "order", "qualify", "union", "where", "window",
};

// Words that continue an expression, a join or a list. ~keep
static const char *const EXPRESSION_WORDS[] = {
    "and",  "asc",  "between", "cross", "desc", "else", "end",   "full", "in",    "inner", "is",
    "join", "left", "like",    "not",   "on",   "or",   "right", "then", "using", "when",
};

#define LONGEST_WORD 9
#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

static bool is_word_character(int32_t c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// Reads a word in lower case. A word longer than any keyword comes back empty. ~keep
static unsigned read_word(TSLexer *lexer, char *word) {
    unsigned length = 0;
    while (is_word_character(lexer->lookahead)) {
        if (length <= LONGEST_WORD) {
            int32_t c = lexer->lookahead;
            word[length++] = (char)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
        }
        advance(lexer);
    }
    word[length > LONGEST_WORD ? 0 : length] = '\0';
    return length;
}

static bool is_listed(const char *word, const char *const *list, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (strcmp(word, list[i]) == 0) {
            return true;
        }
    }
    return false;
}

// Moves to the next character that is neither space nor part of a comment. Returns false after a lone `-` or `/`. ~keep
static bool skip_to_follower(TSLexer *lexer) {
    for (;;) {
        if (iswspace(lexer->lookahead) || lexer->lookahead == 0xFEFF) {
            advance(lexer);
            continue;
        }
        int32_t first = lexer->lookahead;
        if (first != '#' && first != '-' && first != '/') {
            return true;
        }
        advance(lexer);
        if (first == '/' && lexer->lookahead == '*') {
            advance(lexer);
            int32_t previous = 0;
            while (!lexer->eof(lexer) && !(previous == '*' && lexer->lookahead == '/')) {
                previous = lexer->lookahead;
                advance(lexer);
            }
            advance(lexer);
            continue;
        }
        if (first != '#' && !(first == '-' && lexer->lookahead == '-')) {
            return false;
        }
        while (!lexer->eof(lexer) && lexer->lookahead != '\n' && lexer->lookahead != '\r') {
            advance(lexer);
        }
    }
}

static bool scan_keyword_name(TSLexer *lexer, const char *word) {
    const StatementKeyword *keyword = NULL;
    for (size_t i = 0; i < COUNT(STATEMENT_KEYWORDS); i++) {
        if (strcmp(word, STATEMENT_KEYWORDS[i].word) == 0) {
            keyword = &STATEMENT_KEYWORDS[i];
        }
    }
    if (keyword == NULL) {
        return false;
    }
    lexer->mark_end(lexer);
    lexer->result_symbol = KEYWORD_NAME;
    if (!skip_to_follower(lexer)) {
        return false;
    }
    if (lexer->eof(lexer) || lexer->lookahead == ';') {
        return keyword->followers & BEFORE_END;
    }
    switch (lexer->lookahead) {
        case ',':
        case ')':
        case '=':
            return true;
        case '<':
        case '>':
        case '!':
        case '+':
        case '*':
        case '|':
        case '&':
        case '^':
            return keyword->followers & BEFORE_OPERATOR;
        default:
            break;
    }
    char follower[LONGEST_WORD + 2];
    read_word(lexer, follower);
    if (is_listed(follower, CLAUSE_WORDS, COUNT(CLAUSE_WORDS))) {
        return true;
    }
    if (strcmp(follower, "from") == 0) {
        return keyword->followers & BEFORE_FROM;
    }
    return (keyword->followers & BEFORE_OPERATOR) && is_listed(follower, EXPRESSION_WORDS, COUNT(EXPRESSION_WORDS));
}

// Scans a statement keyword used as a name, or the opening of a string: `r` and `b` start both. ~keep
static bool scan_word_or_string_start(Scanner *scanner, TSLexer *lexer, bool names, bool strings) {
    // Comments are left to the grammar, so that they stay in the tree. ~keep
    while (iswspace(lexer->lookahead) || lexer->lookahead == 0xFEFF) {
        lexer->advance(lexer, true);
    }

    char word[LONGEST_WORD + 2];
    unsigned length = read_word(lexer, word);
    int32_t quote = lexer->lookahead;
    if (quote != '\'' && quote != '"') {
        return names && scan_keyword_name(lexer, word);
    }
    // A literal takes at most one `r` and one `b`, in either order. ~keep
    bool prefixed = length == 0 || strcmp(word, "r") == 0 || strcmp(word, "b") == 0 || strcmp(word, "rb") == 0 ||
                    strcmp(word, "br") == 0;
    if (!strings || !prefixed) {
        return false;
    }
    uint8_t delimiter = quote == '\'' ? SINGLE_QUOTE : DOUBLE_QUOTE;
    advance(lexer);
    lexer->mark_end(lexer);
    if (lexer->lookahead == quote) {
        advance(lexer);
        if (lexer->lookahead == quote) {
            advance(lexer);
            lexer->mark_end(lexer);
            delimiter |= TRIPLE;
        }
    }

    scanner->delimiter = delimiter;
    lexer->result_symbol = STRING_START;
    return true;
}

bool tree_sitter_sql_bigquery_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    Scanner *scanner = (Scanner *)payload;

    if (scanner->delimiter != 0 && (valid_symbols[STRING_CONTENT] || valid_symbols[STRING_END])) {
        return scan_in_string(scanner, lexer);
    }
    // Error recovery, which accepts every token, gets no name from here. ~keep
    bool names = valid_symbols[KEYWORD_NAME] && !valid_symbols[STRING_CONTENT];
    if (names || valid_symbols[STRING_START]) {
        return scan_word_or_string_start(scanner, lexer, names, valid_symbols[STRING_START]);
    }
    return false;
}

unsigned tree_sitter_sql_bigquery_external_scanner_serialize(void *payload, char *buffer) {
    Scanner *scanner = (Scanner *)payload;
    buffer[0] = (char)scanner->delimiter;
    return 1;
}

void tree_sitter_sql_bigquery_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
    Scanner *scanner = (Scanner *)payload;
    scanner->delimiter = length > 0 ? (uint8_t)buffer[0] : 0;
}

void *tree_sitter_sql_bigquery_external_scanner_create() {
    Scanner *scanner = (Scanner *)ts_calloc(1, sizeof(Scanner));
    return scanner;
}

void tree_sitter_sql_bigquery_external_scanner_destroy(void *payload) { ts_free(payload); }
