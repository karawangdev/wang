#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define WANG_VERSION "0.7.0"

/* ============================================================
 * Memory Helpers
 * ============================================================ */

static void *xmalloc(size_t sz) {
    void *p = malloc(sz ? sz : 1);
    if (!p) { fprintf(stderr, "fatal: out of memory\n"); exit(1); }
    return p;
}

static void *xcalloc(size_t n, size_t sz) {
    void *p = calloc(n ? n : 1, sz ? sz : 1);
    if (!p) { fprintf(stderr, "fatal: out of memory\n"); exit(1); }
    return p;
}

static void *xrealloc(void *ptr, size_t sz) {
    void *p = realloc(ptr, sz ? sz : 1);
    if (!p) { fprintf(stderr, "fatal: out of memory\n"); exit(1); }
    return p;
}

static char *xstrndup(const char *s, size_t n) {
    char *p = xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static char *xstrdup(const char *s) {
    return xstrndup(s, strlen(s));
}

static char *read_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "error: cannot open '%s'\n", path);
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    fseek(f, 0, SEEK_SET);
    char *buf = xmalloc((size_t)sz + 1);
    size_t n = fread(buf, 1, (size_t)sz, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

/* ============================================================
 * Types
 * ============================================================ */

typedef enum {
    TY_VOID = 0,
    TY_I64,
    TY_F64,
    TY_BOOL,
    TY_STR,
    TY_UNKNOWN
} TypeKind;

static const char *type_name(TypeKind t) {
    switch (t) {
        case TY_VOID: return "void";
        case TY_I64: return "i64";
        case TY_F64: return "f64";
        case TY_BOOL: return "bool";
        case TY_STR: return "str";
        default: return "unknown";
    }
}

static const char *c_type_name(TypeKind t) {
    switch (t) {
        case TY_VOID: return "void";
        case TY_I64: return "long long";
        case TY_F64: return "double";
        case TY_BOOL: return "bool";
        case TY_STR: return "const char *";
        default: return "long long";
    }
}

static bool is_numeric(TypeKind t) {
    return t == TY_I64 || t == TY_F64;
}

/* ============================================================
 * Lexer
 * ============================================================ */

typedef enum {
    TOK_EOF = 0,
    TOK_IDENT,
    TOK_INT,
    TOK_FLOAT,
    TOK_STR,
    /* keywords */
    TOK_FN,
    TOK_LET,
    TOK_VAR,
    TOK_IF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_RETURN,
    TOK_BREAK,
    TOK_CONTINUE,
    TOK_TRUE,
    TOK_FALSE,
    /* punctuation */
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,
    TOK_COMMA,
    TOK_COLON,
    TOK_ARROW,
    TOK_SEMI,
    /* operators */
    TOK_ASSIGN,
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_PERCENT,
    TOK_EQ,
    TOK_NE,
    TOK_LT,
    TOK_LE,
    TOK_GT,
    TOK_GE,
    TOK_AND,
    TOK_OR,
    TOK_BANG
} TokenKind;

typedef struct {
    TokenKind kind;
    char *text;
    int line;
    int col;
} Token;

typedef struct {
    Token *data;
    size_t len;
    size_t cap;
} TokenVec;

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
    if (n == 3 && strncmp(s, "let", 3) == 0) return TOK_LET;
    if (n == 3 && strncmp(s, "var", 3) == 0) return TOK_VAR;
    if (n == 2 && strncmp(s, "if", 2) == 0) return TOK_IF;
    if (n == 4 && strncmp(s, "else", 4) == 0) return TOK_ELSE;
    if (n == 5 && strncmp(s, "while", 5) == 0) return TOK_WHILE;
    if (n == 6 && strncmp(s, "return", 6) == 0) return TOK_RETURN;
    if (n == 5 && strncmp(s, "break", 5) == 0) return TOK_BREAK;
    if (n == 8 && strncmp(s, "continue", 8) == 0) return TOK_CONTINUE;
    if (n == 4 && strncmp(s, "true", 4) == 0) return TOK_TRUE;
    if (n == 5 && strncmp(s, "false", 5) == 0) return TOK_FALSE;
    return TOK_IDENT;
}

static bool lex_source(const char *src, const char *path, TokenVec *out) {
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
                fprintf(stderr, "error[W0103] %s:%d:%d: unterminated block comment\n", path, line, col);
                return false;
            }
            i += 2; col += 2;
            continue;
        }

        int sl = line, sc = col;

        /* String literal with escape & \xNN validation */
        if (c == '"') {
            size_t start = i;
            i++; col++;
            bool closed = false;
            while (src[i]) {
                if (src[i] == '"') {
                    i++; col++;
                    closed = true;
                    break;
                }
                if (src[i] == '\n') {
                    fprintf(stderr, "error[W0102] %s:%d:%d: unterminated string literal before newline\n", path, sl, sc);
                    return false;
                }
                if (src[i] == '\\') {
                    char nx = src[i + 1];
                    if (nx == 'x') {
                        if (!is_hex(src[i + 2]) || !is_hex(src[i + 3])) {
                            fprintf(stderr, "error[W0102] %s:%d:%d: invalid hex escape (expected \\xNN)\n", path, line, col);
                            return false;
                        }
                        i += 4; col += 4;
                    } else if (nx == '"' || nx == '\\' || nx == 'n' || nx == 't' || nx == 'r' || nx == '0') {
                        i += 2; col += 2;
                    } else {
                        fprintf(stderr, "error[W0102] %s:%d:%d: unknown escape '\\%c'\n", path, line, col, nx ? nx : '?');
                        return false;
                    }
                } else {
                    i++; col++;
                }
            }
            if (!closed) {
                fprintf(stderr, "error[W0102] %s:%d:%d: unterminated string literal\n", path, sl, sc);
                return false;
            }
            tok_push(out, (Token){ TOK_STR, xstrndup(src + start, i - start), sl, sc });
            continue;
        }

        /* Numbers (i64 / f64) */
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

        /* Identifiers & keywords */
        if (isalpha((unsigned char)c) || c == '_') {
            size_t start = i;
            while (isalnum((unsigned char)src[i]) || src[i] == '_') { i++; col++; }
            size_t n = i - start;
            TokenKind kk = keyword_kind(src + start, n);
            tok_push(out, (Token){ kk, xstrndup(src + start, n), sl, sc });
            continue;
        }

        /* Two-char operators */
        char nx = src[i + 1];
        if (c == '-' && nx == '>') { tok_push(out, (Token){ TOK_ARROW, xstrdup("->"), sl, sc }); i += 2; col += 2; continue; }
        if (c == '=' && nx == '=') { tok_push(out, (Token){ TOK_EQ, xstrdup("=="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '!' && nx == '=') { tok_push(out, (Token){ TOK_NE, xstrdup("!="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '<' && nx == '=') { tok_push(out, (Token){ TOK_LE, xstrdup("<="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '>' && nx == '=') { tok_push(out, (Token){ TOK_GE, xstrdup(">="), sl, sc }); i += 2; col += 2; continue; }
        if (c == '&' && nx == '&') { tok_push(out, (Token){ TOK_AND, xstrdup("&&"), sl, sc }); i += 2; col += 2; continue; }
        if (c == '|' && nx == '|') { tok_push(out, (Token){ TOK_OR, xstrdup("||"), sl, sc }); i += 2; col += 2; continue; }

        /* Single-char tokens */
        TokenKind sk = TOK_EOF;
        switch (c) {
            case '(': sk = TOK_LPAREN; break;
            case ')': sk = TOK_RPAREN; break;
            case '{': sk = TOK_LBRACE; break;
            case '}': sk = TOK_RBRACE; break;
            case ',': sk = TOK_COMMA; break;
            case ':': sk = TOK_COLON; break;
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
            default:
                fprintf(stderr, "error[W0103] %s:%d:%d: unexpected character '%c'\n", path, sl, sc, c);
                return false;
        }
        tok_push(out, (Token){ sk, xstrndup(src + i, 1), sl, sc });
        i++; col++;
    }

    tok_push(out, (Token){ TOK_EOF, xstrdup(""), line, col });
    return true;
}

static void tokvec_free(TokenVec *v) {
    for (size_t i = 0; i < v->len; i++) free(v->data[i].text);
    free(v->data);
    v->data = NULL;
    v->len = v->cap = 0;
}

/* ============================================================
 * AST
 * ============================================================ */

typedef enum {
    EXPR_INT = 0,
    EXPR_FLOAT,
    EXPR_BOOL,
    EXPR_STR,
    EXPR_VAR,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_CALL
} ExprKind;

typedef struct Expr Expr;
struct Expr {
    ExprKind kind;
    TypeKind ty;
    int line, col;
    char *text;      /* literal raw text, var name, or callee name */
    TokenKind op;    /* unary / binary operator */
    Expr *left;      /* unary operand or binary lhs */
    Expr *right;     /* binary rhs */
    Expr **args;     /* call arguments */
    size_t argc;
};

typedef enum {
    STMT_LET = 0,
    STMT_VAR,
    STMT_ASSIGN,
    STMT_IF,
    STMT_WHILE,
    STMT_RETURN,
    STMT_BREAK,
    STMT_CONTINUE,
    STMT_EXPR
} StmtKind;

typedef struct Stmt Stmt;
typedef struct Block Block;

struct Block {
    Stmt **stmts;
    size_t len;
    size_t cap;
};

struct Stmt {
    StmtKind kind;
    int line, col;
    char *name;
    TypeKind decl_ty;   /* TY_UNKNOWN if inferred */
    bool has_decl_ty;
    Expr *expr;         /* init, rhs, cond, return value, or expr stmt */
    Block then_blk;
    Stmt *else_if;      /* optional else-if statement */
    Block else_blk;
    bool has_else;
};

typedef struct {
    char *name;
    TypeKind ty;
    bool has_ty;
} Param;

typedef struct {
    char *name;
    Param *params;
    size_t param_count;
    TypeKind ret_ty;
    bool has_ret_ty;
    Block body;
    int line, col;
} FnDecl;

typedef struct {
    FnDecl **fns;
    size_t len;
    size_t cap;
} Program;

static void block_push(Block *b, Stmt *s) {
    if (b->len == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 16;
        b->stmts = xrealloc(b->stmts, b->cap * sizeof(Stmt *));
    }
    b->stmts[b->len++] = s;
}

static void prog_push(Program *p, FnDecl *fn) {
    if (p->len == p->cap) {
        p->cap = p->cap ? p->cap * 2 : 8;
        p->fns = xrealloc(p->fns, p->cap * sizeof(FnDecl *));
    }
    p->fns[p->len++] = fn;
}

static Expr *new_expr(ExprKind k, int line, int col) {
    Expr *e = xcalloc(1, sizeof(Expr));
    e->kind = k;
    e->ty = TY_UNKNOWN;
    e->line = line;
    e->col = col;
    return e;
}

static Stmt *new_stmt(StmtKind k, int line, int col) {
    Stmt *s = xcalloc(1, sizeof(Stmt));
    s->kind = k;
    s->decl_ty = TY_UNKNOWN;
    s->line = line;
    s->col = col;
    return s;
}

/* ============================================================
 * Parser
 * ============================================================ */

typedef struct {
    const TokenVec *toks;
    const char *path;
    size_t pos;
    bool had_error;
} Parser;

static const Token *p_peek(const Parser *p) {
    if (p->pos >= p->toks->len) return &p->toks->data[p->toks->len - 1];
    return &p->toks->data[p->pos];
}

static const Token *p_next(Parser *p) {
    const Token *t = p_peek(p);
    if (p->pos + 1 < p->toks->len) p->pos++;
    return t;
}

static bool p_match(Parser *p, TokenKind k) {
    if (p_peek(p)->kind == k) { p_next(p); return true; }
    return false;
}

static void p_error(Parser *p, const Token *t, const char *msg) {
    if (!p->had_error) {
        fprintf(stderr, "error[W0201] %s:%d:%d: %s (found '%s')\n",
                p->path, t->line, t->col, msg, t->kind == TOK_EOF ? "EOF" : t->text);
        p->had_error = true;
    }
}

static bool p_expect(Parser *p, TokenKind k, const char *msg) {
    if (p_peek(p)->kind == k) { p_next(p); return true; }
    p_error(p, p_peek(p), msg);
    return false;
}

static TypeKind parse_type(Parser *p) {
    const Token *t = p_peek(p);
    if (t->kind != TOK_IDENT) {
        p_error(p, t, "expected type name (i64, f64, bool, str, void)");
        return TY_UNKNOWN;
    }
    p_next(p);
    if (strcmp(t->text, "i64") == 0 || strcmp(t->text, "int") == 0) return TY_I64;
    if (strcmp(t->text, "f64") == 0 || strcmp(t->text, "float") == 0) return TY_F64;
    if (strcmp(t->text, "bool") == 0) return TY_BOOL;
    if (strcmp(t->text, "str") == 0) return TY_STR;
    if (strcmp(t->text, "void") == 0) return TY_VOID;
    p_error(p, t, "unknown type name (supported: i64, f64, bool, str, void)");
    return TY_UNKNOWN;
}

static Expr *parse_expr(Parser *p, int min_prec);

static Expr *parse_primary(Parser *p) {
    const Token *t = p_peek(p);
    if (t->kind == TOK_INT) {
        p_next(p);
        Expr *e = new_expr(EXPR_INT, t->line, t->col);
        e->text = xstrdup(t->text);
        e->ty = TY_I64;
        return e;
    }
    if (t->kind == TOK_FLOAT) {
        p_next(p);
        Expr *e = new_expr(EXPR_FLOAT, t->line, t->col);
        e->text = xstrdup(t->text);
        e->ty = TY_F64;
        return e;
    }
    if (t->kind == TOK_TRUE || t->kind == TOK_FALSE) {
        p_next(p);
        Expr *e = new_expr(EXPR_BOOL, t->line, t->col);
        e->text = xstrdup(t->text);
        e->ty = TY_BOOL;
        return e;
    }
    if (t->kind == TOK_STR) {
        p_next(p);
        Expr *e = new_expr(EXPR_STR, t->line, t->col);
        e->text = xstrdup(t->text);
        e->ty = TY_STR;
        return e;
    }
    if (t->kind == TOK_MINUS || t->kind == TOK_BANG) {
        p_next(p);
        Expr *e = new_expr(EXPR_UNARY, t->line, t->col);
        e->op = t->kind;
        e->left = parse_primary(p);
        return e;
    }
    if (t->kind == TOK_LPAREN) {
        p_next(p);
        Expr *e = parse_expr(p, 0);
        p_expect(p, TOK_RPAREN, "expected ')'");
        return e;
    }
    if (t->kind == TOK_IDENT) {
        p_next(p);
        if (p_match(p, TOK_LPAREN)) {
            Expr *e = new_expr(EXPR_CALL, t->line, t->col);
            e->text = xstrdup(t->text);
            size_t cap = 0;
            if (p_peek(p)->kind != TOK_RPAREN) {
                for (;;) {
                    Expr *arg = parse_expr(p, 0);
                    if (e->argc == cap) {
                        cap = cap ? cap * 2 : 4;
                        e->args = xrealloc(e->args, cap * sizeof(Expr *));
                    }
                    e->args[e->argc++] = arg;
                    if (!p_match(p, TOK_COMMA)) break;
                }
            }
            p_expect(p, TOK_RPAREN, "expected ')' after arguments");
            return e;
        }
        Expr *e = new_expr(EXPR_VAR, t->line, t->col);
        e->text = xstrdup(t->text);
        return e;
    }
    p_error(p, t, "expected expression");
    return new_expr(EXPR_INT, t->line, t->col);
}

static int prec_of(TokenKind k) {
    switch (k) {
        case TOK_OR: return 1;
        case TOK_AND: return 2;
        case TOK_EQ:
        case TOK_NE: return 3;
        case TOK_LT:
        case TOK_LE:
        case TOK_GT:
        case TOK_GE: return 4;
        case TOK_PLUS:
        case TOK_MINUS: return 5;
        case TOK_STAR:
        case TOK_SLASH:
        case TOK_PERCENT: return 6;
        default: return -1;
    }
}

static Expr *parse_expr(Parser *p, int min_prec) {
    Expr *lhs = parse_primary(p);
    while (!p->had_error) {
        TokenKind op = p_peek(p)->kind;
        int prec = prec_of(op);
        if (prec < min_prec) break;
        const Token *opt = p_next(p);
        Expr *rhs = parse_expr(p, prec + 1);
        Expr *bin = new_expr(EXPR_BINARY, opt->line, opt->col);
        bin->op = op;
        bin->left = lhs;
        bin->right = rhs;
        lhs = bin;
    }
    return lhs;
}

static Block parse_block(Parser *p);

static Stmt *parse_if(Parser *p) {
    const Token *t = p_next(p); /* consumes 'if' */
    Stmt *s = new_stmt(STMT_IF, t->line, t->col);
    s->expr = parse_expr(p, 0);
    s->then_blk = parse_block(p);
    if (p_match(p, TOK_ELSE)) {
        s->has_else = true;
        if (p_peek(p)->kind == TOK_IF) {
            s->else_if = parse_if(p);
        } else {
            s->else_blk = parse_block(p);
        }
    }
    return s;
}

static Stmt *parse_stmt(Parser *p) {
    while (p_match(p, TOK_SEMI)) {}
    const Token *t = p_peek(p);

    if (t->kind == TOK_LET || t->kind == TOK_VAR) {
        bool is_var = (t->kind == TOK_VAR);
        p_next(p);
        const Token *name = p_peek(p);
        if (name->kind != TOK_IDENT) {
            p_error(p, name, "expected variable name");
            return new_stmt(STMT_BREAK, t->line, t->col);
        }
        p_next(p);
        Stmt *s = new_stmt(is_var ? STMT_VAR : STMT_LET, t->line, t->col);
        s->name = xstrdup(name->text);
        if (p_match(p, TOK_COLON)) {
            s->decl_ty = parse_type(p);
            s->has_decl_ty = true;
        }
        p_expect(p, TOK_ASSIGN, "expected '=' in variable declaration");
        s->expr = parse_expr(p, 0);
        p_match(p, TOK_SEMI);
        return s;
    }
    if (t->kind == TOK_IF) {
        return parse_if(p);
    }
    if (t->kind == TOK_WHILE) {
        p_next(p);
        Stmt *s = new_stmt(STMT_WHILE, t->line, t->col);
        s->expr = parse_expr(p, 0);
        s->then_blk = parse_block(p);
        return s;
    }
    if (t->kind == TOK_RETURN) {
        p_next(p);
        Stmt *s = new_stmt(STMT_RETURN, t->line, t->col);
        if (p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_SEMI && p_peek(p)->kind != TOK_EOF) {
            if (p_peek(p)->line == t->line) {
                s->expr = parse_expr(p, 0);
            }
        }
        p_match(p, TOK_SEMI);
        return s;
    }
    if (t->kind == TOK_BREAK) {
        p_next(p);
        p_match(p, TOK_SEMI);
        return new_stmt(STMT_BREAK, t->line, t->col);
    }
    if (t->kind == TOK_CONTINUE) {
        p_next(p);
        p_match(p, TOK_SEMI);
        return new_stmt(STMT_CONTINUE, t->line, t->col);
    }

    /* Assignment or expression statement */
    if (t->kind == TOK_IDENT && p->pos + 1 < p->toks->len && p->toks->data[p->pos + 1].kind == TOK_ASSIGN) {
        const Token *name = p_next(p);
        p_next(p); /* '=' */
        Stmt *s = new_stmt(STMT_ASSIGN, name->line, name->col);
        s->name = xstrdup(name->text);
        s->expr = parse_expr(p, 0);
        p_match(p, TOK_SEMI);
        return s;
    }

    Stmt *s = new_stmt(STMT_EXPR, t->line, t->col);
    s->expr = parse_expr(p, 0);
    p_match(p, TOK_SEMI);
    return s;
}

static Block parse_block(Parser *p) {
    Block b = {0};
    if (!p_expect(p, TOK_LBRACE, "expected '{'")) return b;
    while (!p->had_error && p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_EOF) {
        if (p_match(p, TOK_SEMI)) continue;
        block_push(&b, parse_stmt(p));
    }
    p_expect(p, TOK_RBRACE, "expected '}'");
    return b;
}

static FnDecl *parse_fn(Parser *p) {
    const Token *ft = p_next(p); /* consumes 'fn' */
    const Token *name = p_peek(p);
    if (name->kind != TOK_IDENT) {
        p_error(p, name, "expected function name");
        return NULL;
    }
    p_next(p);
    FnDecl *fn = xcalloc(1, sizeof(FnDecl));
    fn->name = xstrdup(name->text);
    fn->ret_ty = TY_VOID;
    fn->line = ft->line;
    fn->col = ft->col;

    if (!p_expect(p, TOK_LPAREN, "expected '(' after function name")) return fn;
    size_t pcap = 0;
    if (p_peek(p)->kind != TOK_RPAREN) {
        for (;;) {
            const Token *pn = p_peek(p);
            if (pn->kind != TOK_IDENT) {
                p_error(p, pn, "expected parameter name");
                return fn;
            }
            p_next(p);
            Param pr;
            pr.name = xstrdup(pn->text);
            pr.ty = TY_I64; /* default for untyped params (backward-compat with fib.wg) */
            pr.has_ty = false;
            if (p_match(p, TOK_COLON)) {
                pr.ty = parse_type(p);
                pr.has_ty = true;
            }
            if (fn->param_count == pcap) {
                pcap = pcap ? pcap * 2 : 4;
                fn->params = xrealloc(fn->params, pcap * sizeof(Param));
            }
            fn->params[fn->param_count++] = pr;
            if (!p_match(p, TOK_COMMA)) break;
        }
    }
    p_expect(p, TOK_RPAREN, "expected ')' after parameters");
    if (p_match(p, TOK_ARROW)) {
        fn->ret_ty = parse_type(p);
        fn->has_ret_ty = true;
    }
    fn->body = parse_block(p);
    return fn;
}

static bool parse_program(const TokenVec *toks, const char *path, Program *prog) {
    memset(prog, 0, sizeof(*prog));
    Parser p = { toks, path, 0, false };
    while (!p.had_error && p_peek(&p)->kind != TOK_EOF) {
        if (p_peek(&p)->kind != TOK_FN) {
            p_error(&p, p_peek(&p), "expected 'fn' declaration at top level");
            break;
        }
        FnDecl *fn = parse_fn(&p);
        if (fn) prog_push(prog, fn);
    }
    return !p.had_error;
}

/* ============================================================
 * Type Checker & Runtime Dependency Tracker
 * ============================================================ */

typedef struct {
    bool use_args;
    bool use_print_num;
    bool use_env;
    bool use_fs;
    bool use_fs_io;
    bool use_str_contains;
    bool use_str_len;
    bool use_count_lines;
    bool use_find_dir;
    bool use_grep;
    bool use_pthread;
} RuntimeNeeds;

typedef struct {
    const char *name;
    size_t argc;
    TypeKind args[4];
    TypeKind ret;
    bool is_print;
} BuiltinSig;

static const BuiltinSig g_builtins[] = {
    { "print",          1, { TY_UNKNOWN }, TY_VOID, true },
    { "print_num",      1, { TY_I64 }, TY_VOID, false },
    { "args_count",     0, { 0 }, TY_I64, false },
    { "arg",            1, { TY_I64 }, TY_STR, false },
    { "env_get",        1, { TY_STR }, TY_STR, false },
    { "fs_exists",      1, { TY_STR }, TY_BOOL, false },
    { "fs_is_dir",      1, { TY_STR }, TY_BOOL, false },
    { "fs_write",       2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "fs_append",      2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_contains",   2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_len",        1, { TY_STR }, TY_I64, false },
    { "fs_count_lines", 1, { TY_STR }, TY_I64, false },
    { "fs_find_dir",    1, { TY_STR }, TY_I64, false },
    { "wgrep_file",     2, { TY_STR, TY_STR }, TY_I64, false },
    { "wgrep_dir",      2, { TY_STR, TY_STR }, TY_I64, false },
    { "wgrep_auto",     2, { TY_STR, TY_STR }, TY_I64, false },
};
static const size_t g_builtin_count = sizeof(g_builtins) / sizeof(g_builtins[0]);

static const BuiltinSig *find_builtin(const char *name) {
    for (size_t i = 0; i < g_builtin_count; i++) {
        if (strcmp(g_builtins[i].name, name) == 0) return &g_builtins[i];
    }
    return NULL;
}

static void mark_builtin_need(RuntimeNeeds *n, const char *name) {
    if (strcmp(name, "args_count") == 0 || strcmp(name, "arg") == 0) n->use_args = true;
    else if (strcmp(name, "print_num") == 0) n->use_print_num = true;
    else if (strcmp(name, "env_get") == 0) n->use_env = true;
    else if (strcmp(name, "fs_exists") == 0 || strcmp(name, "fs_is_dir") == 0) n->use_fs = true;
    else if (strcmp(name, "fs_write") == 0 || strcmp(name, "fs_append") == 0) n->use_fs_io = true;
    else if (strcmp(name, "str_contains") == 0) n->use_str_contains = true;
    else if (strcmp(name, "str_len") == 0) n->use_str_len = true;
    else if (strcmp(name, "fs_count_lines") == 0) n->use_count_lines = true;
    else if (strcmp(name, "fs_find_dir") == 0) { n->use_find_dir = true; n->use_fs = true; }
    else if (strcmp(name, "wgrep_file") == 0) { n->use_grep = true; n->use_fs = true; }
    else if (strcmp(name, "wgrep_dir") == 0 || strcmp(name, "wgrep_auto") == 0) {
        n->use_grep = true;
        n->use_pthread = true;
        n->use_fs = true;
    }
}

typedef struct {
    const char *name;
    TypeKind ty;
    bool is_mut;
    int depth;
} Sym;

typedef struct {
    const char *path;
    const Program *prog;
    RuntimeNeeds *needs;
    Sym *syms;
    size_t sym_len;
    size_t sym_cap;
    int scope_depth;
    int loop_depth;
    FnDecl *cur_fn;
    bool had_error;
} Checker;

static void c_error(Checker *c, const char *code, int line, int col, const char *msg) {
    fprintf(stderr, "error[%s] %s:%d:%d: %s\n", code, c->path, line, col, msg);
    c->had_error = true;
}

static Sym *sym_lookup(Checker *c, const char *name) {
    for (size_t i = c->sym_len; i > 0; i--) {
        if (strcmp(c->syms[i - 1].name, name) == 0) return &c->syms[i - 1];
    }
    return NULL;
}

static void sym_push(Checker *c, const char *name, TypeKind ty, bool is_mut, int line, int col) {
    for (size_t i = c->sym_len; i > 0; i--) {
        if (c->syms[i - 1].depth < c->scope_depth) break;
        if (strcmp(c->syms[i - 1].name, name) == 0) {
            char msg[256];
            snprintf(msg, sizeof(msg), "duplicate variable '%s' in same scope", name);
            c_error(c, "W0303", line, col, msg);
            return;
        }
    }
    if (c->sym_len == c->sym_cap) {
        c->sym_cap = c->sym_cap ? c->sym_cap * 2 : 32;
        c->syms = xrealloc(c->syms, c->sym_cap * sizeof(Sym));
    }
    c->syms[c->sym_len++] = (Sym){ name, ty, is_mut, c->scope_depth };
}

static void scope_pop(Checker *c) {
    while (c->sym_len > 0 && c->syms[c->sym_len - 1].depth == c->scope_depth) {
        c->sym_len--;
    }
    c->scope_depth--;
}

static FnDecl *find_fn(const Program *prog, const char *name) {
    for (size_t i = 0; i < prog->len; i++) {
        if (strcmp(prog->fns[i]->name, name) == 0) return prog->fns[i];
    }
    return NULL;
}

static bool block_has_return_expr(const Block *b) {
    for (size_t i = 0; i < b->len; i++) {
        Stmt *s = b->stmts[i];
        if (s->kind == STMT_RETURN && s->expr) return true;
        if (s->kind == STMT_IF) {
            if (block_has_return_expr(&s->then_blk)) return true;
            if (s->else_if && s->else_if->kind == STMT_IF) {
                if (block_has_return_expr(&s->else_if->then_blk)) return true;
                if (s->else_if->has_else && !s->else_if->else_if && block_has_return_expr(&s->else_if->else_blk)) return true;
            }
            if (s->has_else && !s->else_if && block_has_return_expr(&s->else_blk)) return true;
        }
        if (s->kind == STMT_WHILE && block_has_return_expr(&s->then_blk)) return true;
    }
    return false;
}

static bool types_compat(TypeKind expected, TypeKind actual) {
    if (expected == TY_UNKNOWN || actual == TY_UNKNOWN) return true;
    if (expected == actual) return true;
    if (expected == TY_F64 && actual == TY_I64) return true;
    return false;
}

static TypeKind check_expr(Checker *c, Expr *e) {
    switch (e->kind) {
        case EXPR_INT:   return e->ty = TY_I64;
        case EXPR_FLOAT: return e->ty = TY_F64;
        case EXPR_BOOL:  return e->ty = TY_BOOL;
        case EXPR_STR:   return e->ty = TY_STR;
        case EXPR_VAR: {
            Sym *s = sym_lookup(c, e->text);
            if (!s) {
                char msg[256];
                snprintf(msg, sizeof(msg), "undefined variable '%s'", e->text);
                c_error(c, "W0302", e->line, e->col, msg);
                return e->ty = TY_UNKNOWN;
            }
            return e->ty = s->ty;
        }
        case EXPR_UNARY: {
            TypeKind inner = check_expr(c, e->left);
            if (e->op == TOK_MINUS) {
                if (!is_numeric(inner) && inner != TY_UNKNOWN) {
                    c_error(c, "W0301", e->line, e->col, "unary '-' requires i64 or f64");
                }
                return e->ty = inner;
            }
            if (e->op == TOK_BANG) {
                if (inner != TY_BOOL && inner != TY_UNKNOWN) {
                    c_error(c, "W0301", e->line, e->col, "unary '!' requires bool");
                }
                return e->ty = TY_BOOL;
            }
            return e->ty = TY_UNKNOWN;
        }
        case EXPR_BINARY: {
            TypeKind lt = check_expr(c, e->left);
            TypeKind rt = check_expr(c, e->right);
            if (e->op == TOK_AND || e->op == TOK_OR) {
                if ((lt != TY_BOOL && lt != TY_UNKNOWN) || (rt != TY_BOOL && rt != TY_UNKNOWN)) {
                    c_error(c, "W0301", e->line, e->col, "logical operators '&&'/'||' require bool operands");
                }
                return e->ty = TY_BOOL;
            }
            if (e->op == TOK_EQ || e->op == TOK_NE) {
                if (lt != rt && !(is_numeric(lt) && is_numeric(rt)) && lt != TY_UNKNOWN && rt != TY_UNKNOWN) {
                    c_error(c, "W0301", e->line, e->col, "cannot compare mismatched types");
                }
                return e->ty = TY_BOOL;
            }
            if (e->op == TOK_LT || e->op == TOK_LE || e->op == TOK_GT || e->op == TOK_GE) {
                if ((!is_numeric(lt) && lt != TY_UNKNOWN) || (!is_numeric(rt) && rt != TY_UNKNOWN)) {
                    c_error(c, "W0301", e->line, e->col, "ordering comparison requires numeric operands");
                }
                return e->ty = TY_BOOL;
            }
            /* arithmetic */
            if ((!is_numeric(lt) && lt != TY_UNKNOWN) || (!is_numeric(rt) && rt != TY_UNKNOWN)) {
                c_error(c, "W0301", e->line, e->col, "arithmetic operator requires numeric operands");
                return e->ty = TY_UNKNOWN;
            }
            if (e->op == TOK_PERCENT && (lt == TY_F64 || rt == TY_F64)) {
                c_error(c, "W0301", e->line, e->col, "'%' operator requires i64 operands");
                return e->ty = TY_I64;
            }
            return e->ty = (lt == TY_F64 || rt == TY_F64) ? TY_F64 : TY_I64;
        }
        case EXPR_CALL: {
            const BuiltinSig *b = find_builtin(e->text);
            if (b) {
                mark_builtin_need(c->needs, e->text);
                if (e->argc != b->argc) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "'%s' expects %zu argument(s), got %zu", b->name, b->argc, e->argc);
                    c_error(c, "W0303", e->line, e->col, msg);
                    return e->ty = b->ret;
                }
                for (size_t i = 0; i < e->argc; i++) {
                    TypeKind at = check_expr(c, e->args[i]);
                    if (b->is_print) {
                        if (at == TY_VOID) {
                            c_error(c, "W0301", e->args[i]->line, e->args[i]->col, "cannot print void expression");
                        }
                    } else if (!types_compat(b->args[i], at)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "argument %zu of '%s' expects %s, got %s",
                                 i + 1, b->name, type_name(b->args[i]), type_name(at));
                        c_error(c, "W0301", e->args[i]->line, e->args[i]->col, msg);
                    }
                }
                return e->ty = b->ret;
            }
            FnDecl *fn = find_fn(c->prog, e->text);
            if (!fn) {
                char msg[256];
                snprintf(msg, sizeof(msg), "undefined function '%s'", e->text);
                c_error(c, "W0302", e->line, e->col, msg);
                return e->ty = TY_UNKNOWN;
            }
            if (e->argc != fn->param_count) {
                char msg[256];
                snprintf(msg, sizeof(msg), "'%s' expects %zu argument(s), got %zu", fn->name, fn->param_count, e->argc);
                c_error(c, "W0303", e->line, e->col, msg);
                return e->ty = fn->ret_ty;
            }
            for (size_t i = 0; i < e->argc; i++) {
                TypeKind at = check_expr(c, e->args[i]);
                if (!types_compat(fn->params[i].ty, at)) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "argument %zu of '%s' expects %s, got %s",
                             i + 1, fn->name, type_name(fn->params[i].ty), type_name(at));
                    c_error(c, "W0301", e->args[i]->line, e->args[i]->col, msg);
                }
            }
            return e->ty = fn->ret_ty;
        }
    }
    return e->ty = TY_UNKNOWN;
}

static void check_block(Checker *c, Block *b);

static void check_stmt(Checker *c, Stmt *s) {
    switch (s->kind) {
        case STMT_LET:
        case STMT_VAR: {
            TypeKind init_ty = check_expr(c, s->expr);
            TypeKind final_ty = s->has_decl_ty ? s->decl_ty : init_ty;
            if (s->has_decl_ty && !types_compat(s->decl_ty, init_ty)) {
                char msg[256];
                snprintf(msg, sizeof(msg), "variable '%s' expects %s, got %s",
                         s->name, type_name(s->decl_ty), type_name(init_ty));
                c_error(c, "W0301", s->line, s->col, msg);
            }
            if (final_ty == TY_VOID) {
                char msg[256];
                snprintf(msg, sizeof(msg), "variable '%s' cannot have type void", s->name);
                c_error(c, "W0301", s->line, s->col, msg);
            }
            s->decl_ty = final_ty;
            sym_push(c, s->name, final_ty, s->kind == STMT_VAR, s->line, s->col);
            break;
        }
        case STMT_ASSIGN: {
            Sym *sym = sym_lookup(c, s->name);
            TypeKind rhs_ty = check_expr(c, s->expr);
            if (!sym) {
                char msg[256];
                snprintf(msg, sizeof(msg), "undefined variable '%s'", s->name);
                c_error(c, "W0302", s->line, s->col, msg);
                break;
            }
            if (!sym->is_mut) {
                char msg[256];
                snprintf(msg, sizeof(msg), "cannot reassign immutable variable '%s' (declare with 'var')", s->name);
                c_error(c, "W0304", s->line, s->col, msg);
            }
            if (!types_compat(sym->ty, rhs_ty)) {
                char msg[256];
                snprintf(msg, sizeof(msg), "cannot assign %s to '%s' of type %s",
                         type_name(rhs_ty), s->name, type_name(sym->ty));
                c_error(c, "W0301", s->line, s->col, msg);
            }
            break;
        }
        case STMT_IF: {
            TypeKind ct = check_expr(c, s->expr);
            if (ct != TY_BOOL && ct != TY_UNKNOWN) {
                c_error(c, "W0301", s->expr->line, s->expr->col, "'if' condition must be bool");
            }
            check_block(c, &s->then_blk);
            if (s->else_if) check_stmt(c, s->else_if);
            else if (s->has_else) check_block(c, &s->else_blk);
            break;
        }
        case STMT_WHILE: {
            TypeKind ct = check_expr(c, s->expr);
            if (ct != TY_BOOL && ct != TY_UNKNOWN) {
                c_error(c, "W0301", s->expr->line, s->expr->col, "'while' condition must be bool");
            }
            c->loop_depth++;
            check_block(c, &s->then_blk);
            c->loop_depth--;
            break;
        }
        case STMT_RETURN: {
            bool is_main = (strcmp(c->cur_fn->name, "main") == 0);
            if (s->expr) {
                TypeKind rt = check_expr(c, s->expr);
                if (is_main) {
                    if (rt != TY_I64 && rt != TY_UNKNOWN) {
                        c_error(c, "W0301", s->line, s->col, "'main' return value must be i64 exit code");
                    }
                } else if (!types_compat(c->cur_fn->ret_ty, rt)) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "function '%s' returns %s, got %s",
                             c->cur_fn->name, type_name(c->cur_fn->ret_ty), type_name(rt));
                    c_error(c, "W0301", s->line, s->col, msg);
                }
            } else if (!is_main && c->cur_fn->ret_ty != TY_VOID) {
                char msg[256];
                snprintf(msg, sizeof(msg), "function '%s' expects return value of type %s",
                         c->cur_fn->name, type_name(c->cur_fn->ret_ty));
                c_error(c, "W0301", s->line, s->col, msg);
            }
            break;
        }
        case STMT_BREAK:
        case STMT_CONTINUE:
            if (c->loop_depth == 0) {
                c_error(c, "W0304", s->line, s->col,
                        s->kind == STMT_BREAK ? "'break' used outside loop" : "'continue' used outside loop");
            }
            break;
        case STMT_EXPR:
            check_expr(c, s->expr);
            break;
    }
}

static void check_block(Checker *c, Block *b) {
    c->scope_depth++;
    for (size_t i = 0; i < b->len; i++) check_stmt(c, b->stmts[i]);
    scope_pop(c);
}

static bool check_program(const Program *prog, const char *path, RuntimeNeeds *needs) {
    memset(needs, 0, sizeof(*needs));
    Checker c = { 0 };
    c.path = path;
    c.prog = prog;
    c.needs = needs;

    /* Pre-pass: infer untyped return types & check duplicate fn names */
    bool has_main = false;
    for (size_t i = 0; i < prog->len; i++) {
        FnDecl *fn = prog->fns[i];
        if (strcmp(fn->name, "main") == 0) {
            has_main = true;
            fn->ret_ty = TY_I64;
        } else if (!fn->has_ret_ty) {
            fn->ret_ty = block_has_return_expr(&fn->body) ? TY_I64 : TY_VOID;
        }
        for (size_t j = 0; j < i; j++) {
            if (strcmp(prog->fns[j]->name, fn->name) == 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "duplicate function '%s'", fn->name);
                c_error(&c, "W0303", fn->line, fn->col, msg);
            }
        }
    }
    if (!has_main) {
        c_error(&c, "W0302", 1, 1, "missing required 'fn main()'");
    }

    for (size_t i = 0; i < prog->len; i++) {
        FnDecl *fn = prog->fns[i];
        c.cur_fn = fn;
        c.sym_len = 0;
        c.scope_depth = 1;
        c.loop_depth = 0;
        for (size_t p = 0; p < fn->param_count; p++) {
            sym_push(&c, fn->params[p].name, fn->params[p].ty, false, fn->line, fn->col);
        }
        check_block(&c, &fn->body);
    }

    free(c.syms);
    return !c.had_error;
}

/* ============================================================
 * C99 Runtime & AST Codegen
 * ============================================================ */

static void emit_runtime(FILE *out, const RuntimeNeeds *n) {
    fprintf(out, "/* Generated by wangc v%s (Wang -> C99) */\n", WANG_VERSION);
    fprintf(out, "#include <stdbool.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n");
    if (n->use_fs || n->use_count_lines) fprintf(out, "#include <sys/stat.h>\n");
    if (n->use_count_lines || n->use_grep) fprintf(out, "#include <fcntl.h>\n#include <sys/mman.h>\n#include <unistd.h>\n");
    if (n->use_find_dir || n->use_grep) fprintf(out, "#include <dirent.h>\n");
    if (n->use_pthread) fprintf(out, "#include <pthread.h>\n");
    fprintf(out, "\n");

    if (n->use_args) {
        fprintf(out, "static int wg_argc = 0;\nstatic char **wg_argv = NULL;\n");
        fprintf(out, "static long long args_count(void) { return (long long)wg_argc; }\n");
        fprintf(out, "static const char *arg(long long i) { return (i >= 0 && i < wg_argc) ? wg_argv[i] : \"\"; }\n");
    }
    if (n->use_print_num) {
        fprintf(out, "static void print_num(long long n) { printf(\"%%lld\\n\", n); }\n");
    }
    if (n->use_env) {
        fprintf(out, "static const char *env_get(const char *k) { const char *v = getenv(k); return v ? v : \"\"; }\n");
    }
    if (n->use_fs) {
        fprintf(out, "static bool fs_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }\n");
        fprintf(out, "static bool fs_is_dir(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode); }\n");
    }
    if (n->use_fs_io) {
        fprintf(out, "static bool fs_write(const char *p, const char *s) { FILE *f = fopen(p, \"w\"); if (!f) return false; fputs(s, f); fclose(f); return true; }\n");
        fprintf(out, "static bool fs_append(const char *p, const char *s) { FILE *f = fopen(p, \"a\"); if (!f) return false; fputs(s, f); fclose(f); return true; }\n");
    }
    if (n->use_str_contains) {
        fprintf(out, "static bool str_contains(const char *h, const char *nd) { return h && nd && strstr(h, nd) != NULL; }\n");
    }
    if (n->use_str_len) {
        fprintf(out, "static long long str_len(const char *s) { return s ? (long long)strlen(s) : 0; }\n");
    }
    if (n->use_count_lines) {
        fprintf(out, "static long long fs_count_lines(const char *path) {\n");
        fprintf(out, "    int fd = open(path, O_RDONLY); if (fd < 0) return -1;\n");
        fprintf(out, "    struct stat st; if (fstat(fd, &st) != 0 || st.st_size <= 0) { close(fd); return 0; }\n");
        fprintf(out, "    size_t sz = (size_t)st.st_size;\n");
        fprintf(out, "    unsigned char *d = mmap(NULL, sz, PROT_READ, MAP_PRIVATE, fd, 0);\n");
        fprintf(out, "    if (d == MAP_FAILED) { close(fd); return -1; }\n");
        fprintf(out, "    if (sz >= (1u << 20)) madvise(d, sz, MADV_SEQUENTIAL);\n");
        fprintf(out, "    long long cnt = 0; const unsigned char *p = d, *e = d + sz;\n");
        fprintf(out, "    while ((p = memchr(p, '\\n', (size_t)(e - p)))) { cnt++; p++; }\n");
        fprintf(out, "    munmap(d, sz); close(fd); printf(\"%%lld %%s\\n\", cnt, path); return cnt;\n}\n");
    }
    if (n->use_find_dir) {
        fprintf(out, "static long long fs_find_dir_rec(const char *dir) {\n");
        fprintf(out, "    DIR *d = opendir(dir); if (!d) return 0;\n");
        fprintf(out, "    struct dirent *ent; char path[4096]; long long total = 0;\n");
        fprintf(out, "    while ((ent = readdir(d))) {\n");
        fprintf(out, "        const char *nm = ent->d_name;\n");
        fprintf(out, "        if (nm[0] == '.' || strcmp(nm, \"node_modules\") == 0 || strcmp(nm, \"target\") == 0) continue;\n");
        fprintf(out, "        snprintf(path, sizeof(path), \"%%s/%%s\", dir, nm);\n");
        fprintf(out, "        bool is_d = (ent->d_type == DT_DIR);\n");
        fprintf(out, "        if (ent->d_type == DT_UNKNOWN) is_d = fs_is_dir(path);\n");
        fprintf(out, "        if (is_d) total += fs_find_dir_rec(path);\n");
        fprintf(out, "        else { puts(path); total++; }\n");
        fprintf(out, "    }\n    closedir(d); return total;\n}\n");
        fprintf(out, "static long long fs_find_dir(const char *dir) {\n");
        fprintf(out, "    static char outbuf[65536]; setvbuf(stdout, outbuf, _IOFBF, sizeof(outbuf));\n");
        fprintf(out, "    return fs_find_dir_rec(dir);\n}\n");
    }
    if (n->use_grep) {
        fprintf(out, "static bool wg_is_binary_ext(const char *nm) {\n");
        fprintf(out, "    const char *dot = strrchr(nm, '.'); if (!dot) return false;\n");
        fprintf(out, "    static const char *exts[] = {\".o\",\".a\",\".so\",\".dylib\",\".png\",\".jpg\",\".jpeg\",\".gif\",\".webp\",\".pdf\",\".zip\",\".tar\",\".gz\",\".xz\",\".wasm\",\".bin\",\".exe\",\".class\",\".pyc\",NULL};\n");
        fprintf(out, "    for (int i = 0; exts[i]; i++) if (strcmp(dot, exts[i]) == 0) return true;\n");
        fprintf(out, "    return false;\n}\n");
        fprintf(out, "typedef struct { char *data; size_t len, cap; } wg_buf_t;\n");
        fprintf(out, "static void wg_buf_append(wg_buf_t *b, const char *s, size_t len) {\n");
        fprintf(out, "    if (b->len + len > b->cap) {\n");
        fprintf(out, "        size_t nc = b->cap ? b->cap * 2 : 16384;\n");
        fprintf(out, "        while (nc < b->len + len) nc *= 2;\n");
        fprintf(out, "        b->data = realloc(b->data, nc); b->cap = nc;\n    }\n");
        fprintf(out, "    memcpy(b->data + b->len, s, len); b->len += len;\n}\n");
        fprintf(out, "static long long wgrep_file_ex(const char *path, const char *pat, size_t pl, bool tty, wg_buf_t *out) {\n");
        fprintf(out, "    if (pl == 0) return 0;\n");
        fprintf(out, "    int fd = open(path, O_RDONLY); if (fd < 0) return 0;\n");
        fprintf(out, "    struct stat st; if (fstat(fd, &st) != 0 || st.st_size <= 0) { close(fd); return 0; }\n");
        fprintf(out, "    size_t sz = (size_t)st.st_size;\n");
        fprintf(out, "    unsigned char *data = mmap(NULL, sz, PROT_READ, MAP_PRIVATE, fd, 0);\n");
        fprintf(out, "    if (data == MAP_FAILED) { close(fd); return 0; }\n");
        fprintf(out, "    if (sz >= (1u << 20)) madvise(data, sz, MADV_SEQUENTIAL);\n");
        fprintf(out, "    size_t probe = sz < 4096 ? sz : 4096;\n");
        fprintf(out, "    if (memchr(data, '\\0', probe)) { munmap(data, sz); close(fd); return 0; }\n");
        fprintf(out, "    if (!memmem(data, sz, pat, pl)) { munmap(data, sz); close(fd); return 0; }\n");
        fprintf(out, "    const unsigned char *p = data, *end = data + sz; long ln = 1; long long hits = 0;\n");
        fprintf(out, "    char hdr[4224];\n");
        fprintf(out, "    while (p < end) {\n");
        fprintf(out, "        const unsigned char *nl = memchr(p, '\\n', (size_t)(end - p));\n");
        fprintf(out, "        size_t ll = nl ? (size_t)(nl - p) : (size_t)(end - p);\n");
        fprintf(out, "        size_t print_ll = (ll > 0 && p[ll - 1] == '\\r') ? ll - 1 : ll;\n");
        fprintf(out, "        if (memmem(p, ll, pat, pl)) {\n");
        fprintf(out, "            int hl = tty ? snprintf(hdr, sizeof(hdr), \"\\x1b[35m%%s\\x1b[0m:\\x1b[32m%%ld\\x1b[0m: \", path, ln)\n");
        fprintf(out, "                         : snprintf(hdr, sizeof(hdr), \"%%s:%%ld: \", path, ln);\n");
        fprintf(out, "            if (hl > 0) {\n");
        fprintf(out, "                if (out) { wg_buf_append(out, hdr, (size_t)hl); wg_buf_append(out, (const char *)p, print_ll); wg_buf_append(out, \"\\n\", 1); }\n");
        fprintf(out, "                else { fwrite(hdr, 1, (size_t)hl, stdout); fwrite(p, 1, print_ll, stdout); fputc('\\n', stdout); }\n            }\n");
        fprintf(out, "            hits++;\n        }\n        p = nl ? nl + 1 : end; ln++;\n    }\n");
        fprintf(out, "    munmap(data, sz); close(fd); return hits;\n}\n");
        fprintf(out, "static long long wgrep_file(const char *path, const char *pat) {\n");
        fprintf(out, "    return wgrep_file_ex(path, pat, strlen(pat), isatty(STDOUT_FILENO), NULL);\n}\n");
    }
    if (n->use_pthread) {
        fprintf(out, "typedef struct { char **paths; size_t count, cap, next; const char *pat; size_t pl; bool tty; pthread_mutex_t mu, out_mu; } wg_q_t;\n");
        fprintf(out, "static void wg_q_push(wg_q_t *q, const char *p) {\n");
        fprintf(out, "    if (q->count == q->cap) { q->cap = q->cap ? q->cap * 2 : 256; q->paths = realloc(q->paths, q->cap * sizeof(char *)); }\n");
        fprintf(out, "    q->paths[q->count++] = strdup(p);\n}\n");
        fprintf(out, "static void wg_collect(wg_q_t *q, const char *dir) {\n");
        fprintf(out, "    DIR *d = opendir(dir); if (!d) return;\n");
        fprintf(out, "    struct dirent *ent; char path[4096];\n");
        fprintf(out, "    while ((ent = readdir(d))) {\n");
        fprintf(out, "        const char *nm = ent->d_name;\n");
        fprintf(out, "        if (nm[0] == '.' || strcmp(nm, \"node_modules\") == 0 || strcmp(nm, \"target\") == 0) continue;\n");
        fprintf(out, "        snprintf(path, sizeof(path), \"%%s/%%s\", dir, nm);\n");
        fprintf(out, "        bool is_d = (ent->d_type == DT_DIR);\n");
        fprintf(out, "        if (ent->d_type == DT_UNKNOWN) is_d = fs_is_dir(path);\n");
        fprintf(out, "        if (is_d) wg_collect(q, path);\n");
        fprintf(out, "        else if (!wg_is_binary_ext(nm)) wg_q_push(q, path);\n");
        fprintf(out, "    }\n    closedir(d);\n}\n");
        fprintf(out, "static void *wg_worker(void *arg) {\n");
        fprintf(out, "    wg_q_t *q = (wg_q_t *)arg; wg_buf_t buf = {0};\n");
        fprintf(out, "    for (;;) {\n");
        fprintf(out, "        pthread_mutex_lock(&q->mu);\n");
        fprintf(out, "        size_t start = q->next, end = start + 16; if (end > q->count) end = q->count; q->next = end;\n");
        fprintf(out, "        pthread_mutex_unlock(&q->mu);\n");
        fprintf(out, "        if (start >= end) break;\n");
        fprintf(out, "        for (size_t i = start; i < end; i++) wgrep_file_ex(q->paths[i], q->pat, q->pl, q->tty, &buf);\n");
        fprintf(out, "        if (buf.len >= 32768) {\n");
        fprintf(out, "            pthread_mutex_lock(&q->out_mu); fwrite(buf.data, 1, buf.len, stdout); pthread_mutex_unlock(&q->out_mu); buf.len = 0;\n        }\n    }\n");
        fprintf(out, "    if (buf.len > 0) { pthread_mutex_lock(&q->out_mu); fwrite(buf.data, 1, buf.len, stdout); pthread_mutex_unlock(&q->out_mu); }\n");
        fprintf(out, "    free(buf.data); return NULL;\n}\n");
        fprintf(out, "static long long wgrep_dir(const char *dir, const char *pat) {\n");
        fprintf(out, "    static char outbuf[65536]; setvbuf(stdout, outbuf, _IOFBF, sizeof(outbuf));\n");
        fprintf(out, "    wg_q_t q; memset(&q, 0, sizeof(q)); q.pat = pat; q.pl = strlen(pat); q.tty = isatty(STDOUT_FILENO);\n");
        fprintf(out, "    pthread_mutex_init(&q.mu, NULL); pthread_mutex_init(&q.out_mu, NULL);\n");
        fprintf(out, "    wg_collect(&q, dir);\n");
        fprintf(out, "    if (q.count > 16) {\n");
        fprintf(out, "        pthread_t th[8];\n");
        fprintf(out, "        for (int i = 0; i < 8; i++) pthread_create(&th[i], NULL, wg_worker, &q);\n");
        fprintf(out, "        for (int i = 0; i < 8; i++) pthread_join(th[i], NULL);\n");
        fprintf(out, "    } else {\n");
        fprintf(out, "        wg_buf_t buf = {0};\n");
        fprintf(out, "        for (size_t i = 0; i < q.count; i++) wgrep_file_ex(q.paths[i], q.pat, q.pl, q.tty, &buf);\n");
        fprintf(out, "        if (buf.len > 0) fwrite(buf.data, 1, buf.len, stdout);\n");
        fprintf(out, "        free(buf.data);\n    }\n");
        fprintf(out, "    fflush(stdout);\n");
        fprintf(out, "    for (size_t i = 0; i < q.count; i++) free(q.paths[i]);\n");
        fprintf(out, "    free(q.paths);\n    pthread_mutex_destroy(&q.mu); pthread_mutex_destroy(&q.out_mu);\n");
        fprintf(out, "    return (long long)q.count;\n}\n");
        fprintf(out, "static long long wgrep_auto(const char *path, const char *pat) {\n");
        fprintf(out, "    struct stat st; if (stat(path, &st) != 0) return -1;\n");
        fprintf(out, "    return S_ISDIR(st.st_mode) ? wgrep_dir(path, pat) : wgrep_file(path, pat);\n}\n");
    }
    fprintf(out, "\n");
}

static const char *op_str(TokenKind k) {
    switch (k) {
        case TOK_PLUS: return "+";
        case TOK_MINUS: return "-";
        case TOK_STAR: return "*";
        case TOK_SLASH: return "/";
        case TOK_PERCENT: return "%";
        case TOK_EQ: return "==";
        case TOK_NE: return "!=";
        case TOK_LT: return "<";
        case TOK_LE: return "<=";
        case TOK_GT: return ">";
        case TOK_GE: return ">=";
        case TOK_AND: return "&&";
        case TOK_OR: return "||";
        case TOK_BANG: return "!";
        default: return "";
    }
}

static void emit_indent(FILE *out, int indent) {
    for (int i = 0; i < indent; i++) fputs("    ", out);
}

static void emit_expr(FILE *out, const Expr *e) {
    switch (e->kind) {
        case EXPR_INT:
        case EXPR_FLOAT:
        case EXPR_BOOL:
        case EXPR_STR:
            fputs(e->text, out);
            break;
        case EXPR_VAR:
            fprintf(out, "wg_v_%s", e->text);
            break;
        case EXPR_UNARY:
            fprintf(out, "(%s(", op_str(e->op));
            emit_expr(out, e->left);
            fputs("))", out);
            break;
        case EXPR_BINARY:
            if ((e->op == TOK_EQ || e->op == TOK_NE) && e->left->ty == TY_STR && e->right->ty == TY_STR) {
                fprintf(out, "(strcmp(");
                emit_expr(out, e->left);
                fputs(", ", out);
                emit_expr(out, e->right);
                fprintf(out, ") %s 0)", e->op == TOK_EQ ? "==" : "!=");
            } else {
                fputc('(', out);
                emit_expr(out, e->left);
                fprintf(out, " %s ", op_str(e->op));
                emit_expr(out, e->right);
                fputc(')', out);
            }
            break;
        case EXPR_CALL:
            if (strcmp(e->text, "print") == 0) {
                TypeKind at = e->argc > 0 ? e->args[0]->ty : TY_STR;
                if (at == TY_I64) {
                    fputs("printf(\"%lld\\n\", (long long)(", out);
                    emit_expr(out, e->args[0]);
                    fputs("))", out);
                } else if (at == TY_F64) {
                    fputs("printf(\"%g\\n\", (double)(", out);
                    emit_expr(out, e->args[0]);
                    fputs("))", out);
                } else if (at == TY_BOOL) {
                    fputs("printf(\"%s\\n\", (", out);
                    emit_expr(out, e->args[0]);
                    fputs(") ? \"true\" : \"false\")", out);
                } else {
                    fputs("printf(\"%s\\n\", ", out);
                    emit_expr(out, e->args[0]);
                    fputc(')', out);
                }
                break;
            }
            if (find_builtin(e->text)) {
                fprintf(out, "%s(", e->text);
            } else {
                fprintf(out, "wg_fn_%s(", e->text);
            }
            for (size_t i = 0; i < e->argc; i++) {
                if (i > 0) fputs(", ", out);
                emit_expr(out, e->args[i]);
            }
            fputc(')', out);
            break;
    }
}

static void emit_block(FILE *out, const Block *b, int indent, bool is_main);

static void emit_stmt(FILE *out, const Stmt *s, int indent, bool is_main) {
    emit_indent(out, indent);
    switch (s->kind) {
        case STMT_LET:
            if (s->decl_ty == TY_STR) {
                fprintf(out, "const char *const wg_v_%s = ", s->name);
            } else {
                fprintf(out, "const %s wg_v_%s = ", c_type_name(s->decl_ty), s->name);
            }
            emit_expr(out, s->expr);
            fputs(";\n", out);
            break;
        case STMT_VAR:
            fprintf(out, "%s wg_v_%s = ", c_type_name(s->decl_ty), s->name);
            emit_expr(out, s->expr);
            fputs(";\n", out);
            break;
        case STMT_ASSIGN:
            fprintf(out, "wg_v_%s = ", s->name);
            emit_expr(out, s->expr);
            fputs(";\n", out);
            break;
        case STMT_IF:
            fputs("if (", out);
            emit_expr(out, s->expr);
            fputs(") {\n", out);
            emit_block(out, &s->then_blk, indent + 1, is_main);
            emit_indent(out, indent);
            if (s->else_if) {
                fputs("} else ", out);
                /* emit else-if without leading indent */
                const Stmt *ei = s->else_if;
                fputs("if (", out);
                emit_expr(out, ei->expr);
                fputs(") {\n", out);
                emit_block(out, &ei->then_blk, indent + 1, is_main);
                const Stmt *cur = ei;
                while (cur->else_if) {
                    cur = cur->else_if;
                    emit_indent(out, indent);
                    fputs("} else if (", out);
                    emit_expr(out, cur->expr);
                    fputs(") {\n", out);
                    emit_block(out, &cur->then_blk, indent + 1, is_main);
                }
                if (cur->has_else) {
                    emit_indent(out, indent);
                    fputs("} else {\n", out);
                    emit_block(out, &cur->else_blk, indent + 1, is_main);
                }
                emit_indent(out, indent);
                fputs("}\n", out);
            } else if (s->has_else) {
                fputs("} else {\n", out);
                emit_block(out, &s->else_blk, indent + 1, is_main);
                emit_indent(out, indent);
                fputs("}\n", out);
            } else {
                fputs("}\n", out);
            }
            break;
        case STMT_WHILE:
            fputs("while (", out);
            emit_expr(out, s->expr);
            fputs(") {\n", out);
            emit_block(out, &s->then_blk, indent + 1, is_main);
            emit_indent(out, indent);
            fputs("}\n", out);
            break;
        case STMT_RETURN:
            if (s->expr) {
                if (is_main) fputs("return (int)(", out);
                else fputs("return ", out);
                emit_expr(out, s->expr);
                if (is_main) fputs(");\n", out);
                else fputs(";\n", out);
            } else {
                fputs(is_main ? "return 0;\n" : "return;\n", out);
            }
            break;
        case STMT_BREAK:
            fputs("break;\n", out);
            break;
        case STMT_CONTINUE:
            fputs("continue;\n", out);
            break;
        case STMT_EXPR:
            emit_expr(out, s->expr);
            fputs(";\n", out);
            break;
    }
}

static void emit_block(FILE *out, const Block *b, int indent, bool is_main) {
    for (size_t i = 0; i < b->len; i++) emit_stmt(out, b->stmts[i], indent, is_main);
}

static void emit_program(const Program *prog, FILE *out, const RuntimeNeeds *needs) {
    emit_runtime(out, needs);

    /* Forward declarations for user functions (any call order allowed) */
    for (size_t i = 0; i < prog->len; i++) {
        const FnDecl *fn = prog->fns[i];
        if (strcmp(fn->name, "main") == 0) continue;
        fprintf(out, "static %s wg_fn_%s(", c_type_name(fn->ret_ty), fn->name);
        if (fn->param_count == 0) fputs("void", out);
        for (size_t p = 0; p < fn->param_count; p++) {
            if (p > 0) fputs(", ", out);
            fprintf(out, "%s wg_v_%s", c_type_name(fn->params[p].ty), fn->params[p].name);
        }
        fputs(");\n", out);
    }
    if (prog->len > 1) fputc('\n', out);

    /* Function definitions */
    for (size_t i = 0; i < prog->len; i++) {
        const FnDecl *fn = prog->fns[i];
        bool is_main = (strcmp(fn->name, "main") == 0);
        if (is_main) {
            fputs("int main(int argc, char **argv) {\n", out);
            if (needs->use_args) fputs("    wg_argc = argc; wg_argv = argv;\n", out);
            else fputs("    (void)argc; (void)argv;\n", out);
            emit_block(out, &fn->body, 1, true);
            fputs("    return 0;\n}\n\n", out);
        } else {
            fprintf(out, "static %s wg_fn_%s(", c_type_name(fn->ret_ty), fn->name);
            if (fn->param_count == 0) fputs("void", out);
            for (size_t p = 0; p < fn->param_count; p++) {
                if (p > 0) fputs(", ", out);
                fprintf(out, "%s wg_v_%s", c_type_name(fn->params[p].ty), fn->params[p].name);
            }
            fputs(") {\n", out);
            emit_block(out, &fn->body, 1, false);
            fputs("}\n\n", out);
        }
    }
}

/* ============================================================
 * Free AST
 * ============================================================ */

static void free_expr(Expr *e) {
    if (!e) return;
    free(e->text);
    free_expr(e->left);
    free_expr(e->right);
    for (size_t i = 0; i < e->argc; i++) free_expr(e->args[i]);
    free(e->args);
    free(e);
}

static void free_block(Block *b);

static void free_stmt(Stmt *s) {
    if (!s) return;
    free(s->name);
    free_expr(s->expr);
    free_block(&s->then_blk);
    free_stmt(s->else_if);
    free_block(&s->else_blk);
    free(s);
}

static void free_block(Block *b) {
    for (size_t i = 0; i < b->len; i++) free_stmt(b->stmts[i]);
    free(b->stmts);
}

static void free_program(Program *p) {
    for (size_t i = 0; i < p->len; i++) {
        FnDecl *fn = p->fns[i];
        free(fn->name);
        for (size_t j = 0; j < fn->param_count; j++) free(fn->params[j].name);
        free(fn->params);
        free_block(&fn->body);
        free(fn);
    }
    free(p->fns);
}

/* ============================================================
 * Process Runner & CLI
 * ============================================================ */

static int run_proc(char *const argv[]) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        execvp(argv[0], argv);
        perror(argv[0]);
        _exit(127);
    }
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return -1;
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return 1;
}

static bool tool_exists(const char *name) {
    const char *path = getenv("PATH");
    if (!path) return false;
    char *copy = xstrdup(path);
    char candidate[1024];
    bool found = false;
    char *save = NULL;
    for (char *dir = strtok_r(copy, ":", &save); dir; dir = strtok_r(NULL, ":", &save)) {
        snprintf(candidate, sizeof(candidate), "%s/%s", dir, name);
        if (access(candidate, X_OK) == 0) { found = true; break; }
    }
    free(copy);
    return found;
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        printf("wangc v%s - Wang (.wg) general-purpose -> C99 compiler\n\n", WANG_VERSION);
        printf("Usage:\n");
        printf("  wangc doctor                     Check local toolchain\n");
        printf("  wangc check <file.wg>            Lex, parse & type-check\n");
        printf("  wangc emit-c <file.wg>           Emit standalone C99\n");
        printf("  wangc build <file.wg> -o <out>   Compile to native binary\n");
        printf("  wangc run <file.wg> [args...]    Compile and run immediately\n");
        return argc < 2 ? 1 : 0;
    }

    const char *cmd = argv[1];
    if (strcmp(cmd, "-v") == 0 || strcmp(cmd, "--version") == 0) {
        printf("wangc %s\n", WANG_VERSION);
        return 0;
    }
    if (strcmp(cmd, "doctor") == 0) {
        printf("wangc doctor:\n");
        printf("  cc  : %s\n", tool_exists("cc") ? "OK" : "MISSING");
        printf("  git : %s\n", tool_exists("git") ? "OK" : "MISSING");
        return 0;
    }
    if (argc < 3) {
        fprintf(stderr, "error: missing input .wg file\n");
        return 1;
    }

    const char *input = argv[2];
    char *src = read_file(input);
    if (!src) return 1;

    TokenVec toks;
    if (!lex_source(src, input, &toks)) {
        tokvec_free(&toks);
        free(src);
        return 1;
    }
    free(src);

    Program prog;
    if (!parse_program(&toks, input, &prog)) {
        free_program(&prog);
        tokvec_free(&toks);
        return 1;
    }
    tokvec_free(&toks);

    RuntimeNeeds needs;
    if (!check_program(&prog, input, &needs)) {
        free_program(&prog);
        return 1;
    }

    if (strcmp(cmd, "check") == 0) {
        printf("OK: %s\n", input);
        free_program(&prog);
        return 0;
    }
    if (strcmp(cmd, "emit-c") == 0) {
        emit_program(&prog, stdout, &needs);
        free_program(&prog);
        return 0;
    }
    if (strcmp(cmd, "build") == 0 || strcmp(cmd, "run") == 0) {
        bool is_run = (strcmp(cmd, "run") == 0);
        char out_tmp[] = "/tmp/wang_bin_XXXXXX";
        const char *out_bin = "a.out";
        if (is_run) {
            int bfd = mkstemp(out_tmp);
            if (bfd < 0) { perror("mkstemp"); free_program(&prog); return 1; }
            close(bfd);
            out_bin = out_tmp;
        } else {
            for (int i = 3; i < argc - 1; i++) {
                if (strcmp(argv[i], "-o") == 0) out_bin = argv[i + 1];
            }
        }

        char tmp_c[] = "/tmp/wang_src_XXXXXX.c";
        int cfd = mkstemps(tmp_c, 2);
        if (cfd < 0) {
            perror("mkstemps");
            if (is_run) remove(out_tmp);
            free_program(&prog);
            return 1;
        }
        FILE *f = fdopen(cfd, "w");
        if (!f) {
            close(cfd);
            remove(tmp_c);
            if (is_run) remove(out_tmp);
            free_program(&prog);
            return 1;
        }
        emit_program(&prog, f, &needs);
        fclose(f);
        free_program(&prog);

        char *cc_argv[9];
        int ci = 0;
        cc_argv[ci++] = "cc";
        cc_argv[ci++] = "-O3";
        cc_argv[ci++] = "-march=native";
        if (needs.use_pthread) cc_argv[ci++] = "-pthread";
        cc_argv[ci++] = tmp_c;
        cc_argv[ci++] = "-o";
        cc_argv[ci++] = (char *)out_bin;
        cc_argv[ci] = NULL;

        int rc = run_proc(cc_argv);
        remove(tmp_c);
        if (rc != 0) {
            if (is_run) remove(out_tmp);
            return 1;
        }

        if (is_run) {
            int extra = argc - 3;
            char **r_argv = xmalloc((size_t)(extra + 2) * sizeof(char *));
            r_argv[0] = (char *)out_bin;
            for (int i = 0; i < extra; i++) r_argv[i + 1] = argv[3 + i];
            r_argv[extra + 1] = NULL;
            rc = run_proc(r_argv);
            free(r_argv);
            remove(out_tmp);
            return rc;
        }
        printf("Built native: %s\n", out_bin);
        return 0;
    }

    free_program(&prog);
    fprintf(stderr, "error: unknown command '%s'\n", cmd);
    return 1;
}
