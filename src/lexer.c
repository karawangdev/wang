#include "wangc.h"

static void tok_push(TokenVec *v, Token t) {
    if (v->len == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 128;
        v->data = xrealloc(v->data, v->cap * sizeof(Token));
    }
    v->data[v->len++] = t;
}

static bool is_hex(char c) {
    return isdigit((unsigned char)c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static TokenKind keyword_kind(const char *s, size_t n) {
    if (n == 2 && strncmp(s, "fn", 2) == 0) return TOK_FN;
    if (n == 6 && strncmp(s, "struct", 6) == 0) return TOK_STRUCT;
    if (n == 4 && strncmp(s, "enum", 4) == 0) return TOK_ENUM;
    if (n == 4 && strncmp(s, "impl", 4) == 0) return TOK_IMPL;
    if (n == 5 && strncmp(s, "match", 5) == 0) return TOK_MATCH;
    if (n == 6 && strncmp(s, "import", 6) == 0) return TOK_IMPORT;
    if (n == 3 && strncmp(s, "let", 3) == 0) return TOK_LET;
    if (n == 3 && strncmp(s, "var", 3) == 0) return TOK_VAR;
    if (n == 2 && strncmp(s, "if", 2) == 0) return TOK_IF;
    if (n == 4 && strncmp(s, "else", 4) == 0) return TOK_ELSE;
    if (n == 5 && strncmp(s, "while", 5) == 0) return TOK_WHILE;
    if (n == 3 && strncmp(s, "for", 3) == 0) return TOK_FOR;
    if (n == 2 && strncmp(s, "in", 2) == 0) return TOK_IN;
    if (n == 6 && strncmp(s, "return", 6) == 0) return TOK_RETURN;
    if (n == 5 && strncmp(s, "defer", 5) == 0) return TOK_DEFER;
    if (n == 5 && strncmp(s, "break", 5) == 0) return TOK_BREAK;
    if (n == 8 && strncmp(s, "continue", 8) == 0) return TOK_CONTINUE;
    if (n == 4 && strncmp(s, "true", 4) == 0) return TOK_TRUE;
    if (n == 5 && strncmp(s, "false", 5) == 0) return TOK_FALSE;
    return TOK_IDENT;
}

bool lex_source(const char *src, const char *path, TokenVec *out) {
    memset(out, 0, sizeof(*out));
    size_t i = 0;
    int line = 1, col = 1;

    while (src[i]) {
        char c = src[i];
        if (c == ' ' || c == '\t' || c == '\r') { i++; col++; continue; }
        if (c == '\n') { i++; line++; col = 1; continue; }
        if (c == '/' && src[i + 1] == '/') {
            while (src[i] && src[i] != '\n') { i++; col++; }
            continue;
        }
        if (c == '/' && src[i + 1] == '*') {
            i += 2; col += 2;
            while (src[i] && !(src[i] == '*' && src[i + 1] == '/')) {
                if (src[i] == '\n') { line++; col = 1; } else { col++; }
                i++;
            }
            if (!src[i]) {
                diag_emit("W0103", path, line, col, "unterminated block comment");
                return false;
            }
            i += 2; col += 2;
            continue;
        }

        int sl = line, sc = col;

        if (c == '"' || (c == 'f' && src[i + 1] == '"')) {
            bool is_fstr = (c == 'f');
            size_t start = i;
            if (is_fstr) { i++; col++; }
            i++; col++;
            bool closed = false;
            int brace_depth = 0;
            while (src[i]) {
                if (brace_depth == 0 && src[i] == '"') {
                    i++; col++;
                    closed = true;
                    break;
                }
                if (src[i] == '\n') {
                    diag_emit("W0102", path, sl, sc, "unterminated string literal before newline");
                    return false;
                }
                if (is_fstr && src[i] == '{') {
                    if (brace_depth == 0 && src[i + 1] == '{') { i += 2; col += 2; continue; }
                    brace_depth++;
                    i++; col++;
                    continue;
                }
                if (is_fstr && src[i] == '}') {
                    if (brace_depth == 0 && src[i + 1] == '}') { i += 2; col += 2; continue; }
                    if (brace_depth > 0) brace_depth--;
                    i++; col++;
                    continue;
                }
                if (src[i] == '\\' && brace_depth == 0) {
                    char nx = src[i + 1];
                    if (nx == 'x') {
                        if (!is_hex(src[i + 2]) || !is_hex(src[i + 3])) {
                            diag_emit("W0102", path, line, col, "invalid hex escape (expected \\xNN)");
                            return false;
                        }
                        i += 4; col += 4;
                    } else if (nx == '"' || nx == '\\' || nx == 'n' || nx == 't' || nx == 'r' || nx == '0') {
                        i += 2; col += 2;
                    } else {
                        char msg[64];
                        snprintf(msg, sizeof(msg), "unknown escape '\\%c'", nx ? nx : '?');
                        diag_emit("W0102", path, line, col, msg);
                        return false;
                    }
                } else {
                    i++; col++;
                }
            }
            if (!closed) {
                diag_emit("W0102", path, sl, sc, "unterminated string literal");
                return false;
            }
            tok_push(out, (Token){ is_fstr ? TOK_FSTR : TOK_STR, xstrndup(src + start, i - start), sl, sc });
            continue;
        }

        if (isdigit((unsigned char)c)) {
            size_t start = i;
            bool is_float = false;
            while (isdigit((unsigned char)src[i])) { i++; col++; }
            if (src[i] == '.' && isdigit((unsigned char)src[i + 1])) {
                is_float = true;
                i++; col++;
                while (isdigit((unsigned char)src[i])) { i++; col++; }
            }
            tok_push(out, (Token){ is_float ? TOK_FLOAT : TOK_INT, xstrndup(src + start, i - start), sl, sc });
            continue;
        }

        if (isalpha((unsigned char)c) || c == '_') {
            size_t start = i;
            while (isalnum((unsigned char)src[i]) || src[i] == '_') { i++; col++; }
            size_t n = i - start;
            tok_push(out, (Token){ keyword_kind(src + start, n), xstrndup(src + start, n), sl, sc });
            continue;
        }

        char nx = src[i + 1];
        if (c == ':' && nx == ':') { tok_push(out, (Token){ TOK_DCOLON, xstrdup("::"), sl, sc }); i += 2; col += 2; continue; }
        if (c == '=' && nx == '>') { tok_push(out, (Token){ TOK_FAT_ARROW, xstrdup("=>"), sl, sc }); i += 2; col += 2; continue; }
        if (c == '.' && nx == '.') { tok_push(out, (Token){ TOK_DOTDOT, xstrdup(".."), sl, sc }); i += 2; col += 2; continue; }
        if (c == '-' && nx == '>') { tok_push(out, (Token){ TOK_ARROW, xstrdup("->"), sl, sc }); i += 2; col += 2; continue; }
        if (c == '=' && nx == '=') { tok_push(out, (Token){ TOK_EQ, xstrdup("=="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '!' && nx == '=') { tok_push(out, (Token){ TOK_NE, xstrdup("!="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '<' && nx == '=') { tok_push(out, (Token){ TOK_LE, xstrdup("<="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '>' && nx == '=') { tok_push(out, (Token){ TOK_GE, xstrdup(">="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '&' && nx == '&') { tok_push(out, (Token){ TOK_AND, xstrdup("&&"), sl, sc }); i += 2; col += 2; continue; }
        if (c == '|' && nx == '|') { tok_push(out, (Token){ TOK_OR, xstrdup("||"), sl, sc }); i += 2; col += 2; continue; }
        if (c == '|' && nx == '>') { tok_push(out, (Token){ TOK_PIPE, xstrdup("|>"), sl, sc }); i += 2; col += 2; continue; }
        if (c == '+' && nx == '=') { tok_push(out, (Token){ TOK_PLUS_EQ, xstrdup("+="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '-' && nx == '=') { tok_push(out, (Token){ TOK_MINUS_EQ, xstrdup("-="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '*' && nx == '=') { tok_push(out, (Token){ TOK_STAR_EQ, xstrdup("*="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '/' && nx == '=') { tok_push(out, (Token){ TOK_SLASH_EQ, xstrdup("/="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '%' && nx == '=') { tok_push(out, (Token){ TOK_PERCENT_EQ, xstrdup("%="), sl, sc }); i += 2; col += 2; continue; }

        TokenKind sk = TOK_EOF;
        switch (c) {
            case '(': sk = TOK_LPAREN; break;
            case ')': sk = TOK_RPAREN; break;
            case '{': sk = TOK_LBRACE; break;
            case '}': sk = TOK_RBRACE; break;
            case '[': sk = TOK_LBRACKET; break;
            case ']': sk = TOK_RBRACKET; break;
            case ',': sk = TOK_COMMA; break;
            case ':': sk = TOK_COLON; break;
            case '.': sk = TOK_DOT; break;
            case ';': sk = TOK_SEMI; break;
            case '=': sk = TOK_ASSIGN; break;
            case '+': sk = TOK_PLUS; break;
            case '-': sk = TOK_MINUS; break;
            case '*': sk = TOK_STAR; break;
            case '/': sk = TOK_SLASH; break;
            case '%': sk = TOK_PERCENT; break;
            case '<': sk = TOK_LT; break;
            case '>': sk = TOK_GT; break;
            case '!': sk = TOK_BANG; break;
            case '?': sk = TOK_QUESTION; break;
            default: {
                char msg[64];
                snprintf(msg, sizeof(msg), "unexpected character '%c'", c);
                diag_emit("W0103", path, sl, sc, msg);
                return false;
            }
        }
        tok_push(out, (Token){ sk, xstrndup(src + i, 1), sl, sc });
        i++; col++;
    }

    tok_push(out, (Token){ TOK_EOF, xstrdup(""), line, col });
    return true;
}

void tokvec_free(TokenVec *v) {
    for (size_t i = 0; i < v->len; i++) free(v->data[i].text);
    free(v->data);
    v->data = NULL;
    v->len = v->cap = 0;
}

