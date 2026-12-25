#include "tree_sitter/alloc.h"
#include "tree_sitter/parser.h"

#include <stdint.h>
#include <wctype.h>

enum TokenType {
    STRING_START,
    STRING_CONTENT,
    STRING_END,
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

static bool scan_string_start(Scanner *scanner, TSLexer *lexer) {
    // Comments are left to the grammar, so that they stay in the tree. ~keep
    while (iswspace(lexer->lookahead) || lexer->lookahead == 0xFEFF) {
        lexer->advance(lexer, true);
    }

    // A literal takes at most one `r` and one `b`, in either order. ~keep
    bool raw = false;
    bool bytes = false;
    for (;;) {
        int32_t c = lexer->lookahead;
        if (!raw && (c == 'r' || c == 'R')) {
            raw = true;
        } else if (!bytes && (c == 'b' || c == 'B')) {
            bytes = true;
        } else {
            break;
        }
        advance(lexer);
    }

    int32_t quote = lexer->lookahead;
    if (quote != '\'' && quote != '"') {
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
    if (valid_symbols[STRING_START]) {
        return scan_string_start(scanner, lexer);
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
