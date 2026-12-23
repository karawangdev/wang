#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define WANG_VERSION "1.1.0"

/* ============================================================
 * Memory & Path Helpers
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

static char *dir_of(const char *path) {
    const char *slash = strrchr(path, '/');
    if (!slash) return xstrdup(".");
    if (slash == path) return xstrdup("/");
    return xstrndup(path, (size_t)(slash - path));
}

static char *join_path(const char *dir, const char *rel) {
    if (rel[0] == '/') return xstrdup(rel);
    size_t dl = strlen(dir), rl = strlen(rel);
    char *out = xmalloc(dl + rl + 2);
    sprintf(out, "%s/%s", dir, rel);
    return out;
}

static char *unquote_str(const char *quoted) {
    size_t l = strlen(quoted);
    if (l < 2) return xstrdup("");
    return xstrndup(quoted + 1, l - 2);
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
    TY_STRUCT,
    TY_ENUM,
    TY_ARRAY,
    TY_UNKNOWN
} TypeKind;

typedef struct {
    TypeKind kind;
    int id;         /* struct or enum index when TY_STRUCT/TY_ENUM */
    TypeKind elem;  /* element kind when TY_ARRAY */
    int elem_id;    /* element struct/enum index when TY_ARRAY */
} Type;

static Type ty_prim(TypeKind k) {
    return (Type){ k, -1, TY_UNKNOWN, -1 };
}

static Type ty_struct(int id) {
    return (Type){ TY_STRUCT, id, TY_UNKNOWN, -1 };
}

static Type ty_enum(int id) {
    return (Type){ TY_ENUM, id, TY_UNKNOWN, -1 };
}

static Type ty_array(Type elem) {
    return (Type){ TY_ARRAY, -1, elem.kind, elem.id };
}

static Type ty_elem(Type arr) {
    return (Type){ arr.elem, arr.elem_id, TY_UNKNOWN, -1 };
}

static bool ty_is_num(Type t) {
    return t.kind == TY_I64 || t.kind == TY_F64;
}

static bool ty_eq(Type a, Type b) {
    if (a.kind != b.kind) return false;
    if (a.kind == TY_STRUCT || a.kind == TY_ENUM) return a.id == b.id;
    if (a.kind == TY_ARRAY) return a.elem == b.elem && a.elem_id == b.elem_id;
    return true;
}

static bool ty_compat(Type expected, Type actual) {
    if (expected.kind == TY_UNKNOWN || actual.kind == TY_UNKNOWN) return true;
    if (ty_eq(expected, actual)) return true;
    if (expected.kind == TY_F64 && actual.kind == TY_I64) return true;
    if (expected.kind == TY_ARRAY && actual.kind == TY_ARRAY && actual.elem == TY_UNKNOWN) return true;
    return false;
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
    TOK_STRUCT,
    TOK_ENUM,
    TOK_MATCH,
    TOK_IMPORT,
    TOK_LET,
    TOK_VAR,
    TOK_IF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_FOR,
    TOK_IN,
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
    TOK_LBRACKET,
    TOK_RBRACKET,
    TOK_COMMA,
    TOK_COLON,
    TOK_DCOLON,
    TOK_DOT,
    TOK_DOTDOT,
    TOK_ARROW,
    TOK_FAT_ARROW,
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
    if (n == 6 && strncmp(s, "struct", 6) == 0) return TOK_STRUCT;
    if (n == 4 && strncmp(s, "enum", 4) == 0) return TOK_ENUM;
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

typedef struct {
    char *type_name;      /* base type name (e.g., "i64", "Point") */
    bool is_array;
    Type resolved;
} TypeRef;

typedef enum {
    EXPR_INT = 0,
    EXPR_FLOAT,
    EXPR_BOOL,
    EXPR_STR,
    EXPR_VAR,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_CALL,
    EXPR_FIELD,
    EXPR_INDEX,
    EXPR_ARRAY,
    EXPR_STRUCT_LIT,
    EXPR_ENUM_LIT
} ExprKind;

typedef struct Expr Expr;

typedef struct {
    char *name;
    Expr *expr;
} FieldInit;

struct Expr {
    ExprKind kind;
    Type ty;
    int line, col;
    char *text;          /* literal text, var, callee, field, or struct name */
    TokenKind op;
    Expr *left;          /* unary operand, binary lhs, field/index base */
    Expr *right;         /* binary rhs, index expr */
    Expr **args;         /* call args or array literal elements */
    size_t argc;
    FieldInit *fields;   /* struct literal initializers */
    size_t field_count;
};

typedef enum {
    STMT_LET = 0,
    STMT_VAR,
    STMT_ASSIGN,         /* var = expr, field = expr, or arr[i] = expr */
    STMT_IF,
    STMT_WHILE,
    STMT_FOR_RANGE,
    STMT_FOR_EACH,
    STMT_MATCH,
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

typedef struct {
    bool is_wildcard;
    char *enum_name;
    char *variant_name;
    int enum_id;
    int variant_idx;
    Block body;
    int line, col;
} MatchArm;

struct Stmt {
    StmtKind kind;
    int line, col;
    char *name;
    TypeRef decl_ty_ref;
    bool has_decl_ty;
    Type resolved_ty;
    Expr *target;        /* lvalue for STMT_ASSIGN */
    Expr *expr;          /* init, rhs, cond, return expr, range start, iter array, or match subject */
    Expr *expr2;         /* range end for STMT_FOR_RANGE */
    int temp_id;         /* unique suffix for loop/match temps */
    Block then_blk;
    Stmt *else_if;
    Block else_blk;
    bool has_else;
    MatchArm *arms;
    size_t arm_count;
};

typedef struct {
    char *name;
    TypeRef ty_ref;
} FieldDecl;

typedef struct {
    char *name;
    FieldDecl *fields;
    size_t field_count;
    int line, col;
    char *path;
} StructDecl;

typedef struct {
    char *name;
    TypeRef ty_ref;
    bool has_ty;
} Param;

typedef struct {
    char *name;
    char **variants;
    size_t variant_count;
    int line, col;
    char *path;
} EnumDecl;

typedef struct {
    char *name;
    Param *params;
    size_t param_count;
    TypeRef ret_ref;
    bool has_ret_ty;
    Type ret_ty;
    Block body;
    int line, col;
    char *path;
} FnDecl;

typedef struct {
    StructDecl **structs;
    size_t struct_len, struct_cap;
    EnumDecl **enums;
    size_t enum_len, enum_cap;
    FnDecl **fns;
    size_t fn_len, fn_cap;
    char **loaded_paths;
    size_t loaded_len, loaded_cap;
    /* array element types used in program (for C99 typedef emission) */
    Type *arr_types;
    size_t arr_len, arr_cap;
    int next_temp;
} Program;

static void block_push(Block *b, Stmt *s) {
    if (b->len == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 16;
        b->stmts = xrealloc(b->stmts, b->cap * sizeof(Stmt *));
    }
    b->stmts[b->len++] = s;
}

static void prog_add_struct(Program *p, StructDecl *st) {
    if (p->struct_len == p->struct_cap) {
        p->struct_cap = p->struct_cap ? p->struct_cap * 2 : 8;
        p->structs = xrealloc(p->structs, p->struct_cap * sizeof(StructDecl *));
    }
    p->structs[p->struct_len++] = st;
}

static void prog_add_enum(Program *p, EnumDecl *en) {
    if (p->enum_len == p->enum_cap) {
        p->enum_cap = p->enum_cap ? p->enum_cap * 2 : 8;
        p->enums = xrealloc(p->enums, p->enum_cap * sizeof(EnumDecl *));
    }
    p->enums[p->enum_len++] = en;
}

static void prog_add_fn(Program *p, FnDecl *fn) {
    if (p->fn_len == p->fn_cap) {
        p->fn_cap = p->fn_cap ? p->fn_cap * 2 : 8;
        p->fns = xrealloc(p->fns, p->fn_cap * sizeof(FnDecl *));
    }
    p->fns[p->fn_len++] = fn;
}

static bool prog_has_loaded(const Program *p, const char *canon) {
    for (size_t i = 0; i < p->loaded_len; i++) {
        if (strcmp(p->loaded_paths[i], canon) == 0) return true;
    }
    return false;
}

static void prog_mark_loaded(Program *p, const char *canon) {
    if (p->loaded_len == p->loaded_cap) {
        p->loaded_cap = p->loaded_cap ? p->loaded_cap * 2 : 8;
        p->loaded_paths = xrealloc(p->loaded_paths, p->loaded_cap * sizeof(char *));
    }
    p->loaded_paths[p->loaded_len++] = xstrdup(canon);
}

static void prog_register_arr_elem(Program *p, Type elem) {
    if (elem.kind == TY_UNKNOWN || elem.kind == TY_VOID || elem.kind == TY_ARRAY) return;
    for (size_t i = 0; i < p->arr_len; i++) {
        if (ty_eq(p->arr_types[i], elem)) return;
    }
    if (p->arr_len == p->arr_cap) {
        p->arr_cap = p->arr_cap ? p->arr_cap * 2 : 8;
        p->arr_types = xrealloc(p->arr_types, p->arr_cap * sizeof(Type));
    }
    p->arr_types[p->arr_len++] = elem;
}

static Expr *new_expr(ExprKind k, int line, int col) {
    Expr *e = xcalloc(1, sizeof(Expr));
    e->kind = k;
    e->ty = ty_prim(TY_UNKNOWN);
    e->line = line;
    e->col = col;
    return e;
}

static Stmt *new_stmt(StmtKind k, int line, int col) {
    Stmt *s = xcalloc(1, sizeof(Stmt));
    s->kind = k;
    s->resolved_ty = ty_prim(TY_UNKNOWN);
    s->line = line;
    s->col = col;
    return s;
}

static int find_struct_idx(const Program *p, const char *name) {
    for (size_t i = 0; i < p->struct_len; i++) {
        if (strcmp(p->structs[i]->name, name) == 0) return (int)i;
    }
    return -1;
}

static int find_enum_idx(const Program *p, const char *name) {
    for (size_t i = 0; i < p->enum_len; i++) {
        if (strcmp(p->enums[i]->name, name) == 0) return (int)i;
    }
    return -1;
}

static int find_variant_idx(const EnumDecl *en, const char *name) {
    for (size_t i = 0; i < en->variant_count; i++) {
        if (strcmp(en->variants[i], name) == 0) return (int)i;
    }
    return -1;
}

static FnDecl *find_fn(const Program *p, const char *name) {
    for (size_t i = 0; i < p->fn_len; i++) {
        if (strcmp(p->fns[i]->name, name) == 0) return p->fns[i];
    }
    return NULL;
}

static const char *type_str_buf(Type t, char *buf, size_t bsz, const Program *p) {
    switch (t.kind) {
        case TY_VOID: return "void";
        case TY_I64: return "i64";
        case TY_F64: return "f64";
        case TY_BOOL: return "bool";
        case TY_STR: return "str";
        case TY_STRUCT:
            return (t.id >= 0 && (size_t)t.id < p->struct_len) ? p->structs[t.id]->name : "struct";
        case TY_ENUM:
            return (t.id >= 0 && (size_t)t.id < p->enum_len) ? p->enums[t.id]->name : "enum";
        case TY_ARRAY: {
            char eb[64];
            Type e = ty_elem(t);
            snprintf(buf, bsz, "[%s]", type_str_buf(e, eb, sizeof(eb), p));
            return buf;
        }
        default: return "unknown";
    }
}

/* ============================================================
 * Parser (with recursive module import)
 * ============================================================ */

typedef struct {
    const TokenVec *toks;
    const char *path;
    size_t pos;
    bool allow_struct_lit;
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

static TypeRef parse_type_ref(Parser *p) {
    TypeRef r;
    memset(&r, 0, sizeof(r));
    r.resolved = ty_prim(TY_UNKNOWN);
    if (p_match(p, TOK_LBRACKET)) {
        r.is_array = true;
        const Token *t = p_peek(p);
        if (t->kind != TOK_IDENT) {
            p_error(p, t, "expected element type name inside '[...]'");
            return r;
        }
        p_next(p);
        r.type_name = xstrdup(t->text);
        p_expect(p, TOK_RBRACKET, "expected ']' after array element type");
        return r;
    }
    const Token *t = p_peek(p);
    if (t->kind != TOK_IDENT) {
        p_error(p, t, "expected type name (i64, f64, bool, str, void, [T], or struct)");
        return r;
    }
    p_next(p);
    r.type_name = xstrdup(t->text);
    return r;
}

static Expr *parse_expr(Parser *p, int min_prec);

static Expr *parse_postfix(Parser *p, Expr *base) {
    while (!p->had_error) {
        if (p_match(p, TOK_DOT)) {
            const Token *fn = p_peek(p);
            if (fn->kind != TOK_IDENT) {
                p_error(p, fn, "expected field name after '.'");
                return base;
            }
            p_next(p);
            Expr *fe = new_expr(EXPR_FIELD, fn->line, fn->col);
            fe->text = xstrdup(fn->text);
            fe->left = base;
            base = fe;
        } else if (p_match(p, TOK_LBRACKET)) {
            bool prev = p->allow_struct_lit;
            p->allow_struct_lit = true;
            Expr *idx = parse_expr(p, 0);
            p->allow_struct_lit = prev;
            p_expect(p, TOK_RBRACKET, "expected ']' after index");
            Expr *ie = new_expr(EXPR_INDEX, base->line, base->col);
            ie->left = base;
            ie->right = idx;
            base = ie;
        } else {
            break;
        }
    }
    return base;
}

static Expr *parse_primary(Parser *p) {
    const Token *t = p_peek(p);
    Expr *base = NULL;

    if (t->kind == TOK_INT) {
        p_next(p);
        base = new_expr(EXPR_INT, t->line, t->col);
        base->text = xstrdup(t->text);
        base->ty = ty_prim(TY_I64);
    } else if (t->kind == TOK_FLOAT) {
        p_next(p);
        base = new_expr(EXPR_FLOAT, t->line, t->col);
        base->text = xstrdup(t->text);
        base->ty = ty_prim(TY_F64);
    } else if (t->kind == TOK_TRUE || t->kind == TOK_FALSE) {
        p_next(p);
        base = new_expr(EXPR_BOOL, t->line, t->col);
        base->text = xstrdup(t->text);
        base->ty = ty_prim(TY_BOOL);
    } else if (t->kind == TOK_STR) {
        p_next(p);
        base = new_expr(EXPR_STR, t->line, t->col);
        base->text = xstrdup(t->text);
        base->ty = ty_prim(TY_STR);
    } else if (t->kind == TOK_LBRACKET) {
        p_next(p);
        base = new_expr(EXPR_ARRAY, t->line, t->col);
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = true;
        size_t cap = 0;
        while (!p->had_error && p_peek(p)->kind != TOK_RBRACKET && p_peek(p)->kind != TOK_EOF) {
            Expr *elem = parse_expr(p, 0);
            if (base->argc == cap) {
                cap = cap ? cap * 2 : 4;
                base->args = xrealloc(base->args, cap * sizeof(Expr *));
            }
            base->args[base->argc++] = elem;
            if (!p_match(p, TOK_COMMA)) break;
        }
        p->allow_struct_lit = prev;
        p_expect(p, TOK_RBRACKET, "expected ']' after array literal");
    } else if (t->kind == TOK_MINUS || t->kind == TOK_BANG) {
        p_next(p);
        base = new_expr(EXPR_UNARY, t->line, t->col);
        base->op = t->kind;
        base->left = parse_primary(p);
        return base;
    } else if (t->kind == TOK_LPAREN) {
        p_next(p);
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = true;
        base = parse_expr(p, 0);
        p->allow_struct_lit = prev;
        p_expect(p, TOK_RPAREN, "expected ')'");
    } else if (t->kind == TOK_IDENT) {
        p_next(p);
        if (p_match(p, TOK_LPAREN)) {
            base = new_expr(EXPR_CALL, t->line, t->col);
            base->text = xstrdup(t->text);
            bool prev = p->allow_struct_lit;
            p->allow_struct_lit = true;
            size_t cap = 0;
            while (!p->had_error && p_peek(p)->kind != TOK_RPAREN && p_peek(p)->kind != TOK_EOF) {
                Expr *arg = parse_expr(p, 0);
                if (base->argc == cap) {
                    cap = cap ? cap * 2 : 4;
                    base->args = xrealloc(base->args, cap * sizeof(Expr *));
                }
                base->args[base->argc++] = arg;
                if (!p_match(p, TOK_COMMA)) break;
            }
            p->allow_struct_lit = prev;
            p_expect(p, TOK_RPAREN, "expected ')' after arguments");
        } else if (p->allow_struct_lit && p_peek(p)->kind == TOK_LBRACE) {
            p_next(p); /* '{' */
            base = new_expr(EXPR_STRUCT_LIT, t->line, t->col);
            base->text = xstrdup(t->text);
            size_t fcap = 0;
            while (!p->had_error && p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_EOF) {
                const Token *fn = p_peek(p);
                if (fn->kind != TOK_IDENT) {
                    p_error(p, fn, "expected field name in struct literal");
                    break;
                }
                p_next(p);
                p_expect(p, TOK_COLON, "expected ':' after field name");
                Expr *fv = parse_expr(p, 0);
                if (base->field_count == fcap) {
                    fcap = fcap ? fcap * 2 : 4;
                    base->fields = xrealloc(base->fields, fcap * sizeof(FieldInit));
                }
                base->fields[base->field_count++] = (FieldInit){ xstrdup(fn->text), fv };
                if (!p_match(p, TOK_COMMA)) break;
            }
            p_expect(p, TOK_RBRACE, "expected '}' after struct literal");
        } else if (p_match(p, TOK_DCOLON)) {
            const Token *vn = p_peek(p);
            if (vn->kind != TOK_IDENT) {
                p_error(p, vn, "expected enum variant name after '::'");
                return new_expr(EXPR_INT, t->line, t->col);
            }
            p_next(p);
            base = new_expr(EXPR_ENUM_LIT, t->line, t->col);
            base->text = xstrdup(t->text);
            base->right = new_expr(EXPR_VAR, vn->line, vn->col);
            base->right->text = xstrdup(vn->text);
        } else {
            base = new_expr(EXPR_VAR, t->line, t->col);
            base->text = xstrdup(t->text);
        }
    } else {
        p_error(p, t, "expected expression");
        return new_expr(EXPR_INT, t->line, t->col);
    }

    return parse_postfix(p, base);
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
    const Token *t = p_next(p);
    Stmt *s = new_stmt(STMT_IF, t->line, t->col);
    bool prev = p->allow_struct_lit;
    p->allow_struct_lit = false;
    s->expr = parse_expr(p, 0);
    p->allow_struct_lit = prev;
    s->then_blk = parse_block(p);
    if (p_match(p, TOK_ELSE)) {
        s->has_else = true;
        if (p_peek(p)->kind == TOK_IF) s->else_if = parse_if(p);
        else s->else_blk = parse_block(p);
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
            s->decl_ty_ref = parse_type_ref(p);
            s->has_decl_ty = true;
        }
        p_expect(p, TOK_ASSIGN, "expected '=' in variable declaration");
        s->expr = parse_expr(p, 0);
        p_match(p, TOK_SEMI);
        return s;
    }
    if (t->kind == TOK_IF) return parse_if(p);
    if (t->kind == TOK_WHILE) {
        p_next(p);
        Stmt *s = new_stmt(STMT_WHILE, t->line, t->col);
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = false;
        s->expr = parse_expr(p, 0);
        p->allow_struct_lit = prev;
        s->then_blk = parse_block(p);
        return s;
    }
    if (t->kind == TOK_FOR) {
        p_next(p);
        const Token *vn = p_peek(p);
        if (vn->kind != TOK_IDENT) {
            p_error(p, vn, "expected loop variable name after 'for'");
            return new_stmt(STMT_BREAK, t->line, t->col);
        }
        p_next(p);
        p_expect(p, TOK_IN, "expected 'in' in for loop");
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = false;
        Expr *first = parse_expr(p, 0);
        if (p_match(p, TOK_DOTDOT)) {
            Expr *end_e = parse_expr(p, 0);
            p->allow_struct_lit = prev;
            Stmt *s = new_stmt(STMT_FOR_RANGE, t->line, t->col);
            s->name = xstrdup(vn->text);
            s->expr = first;
            s->expr2 = end_e;
            s->then_blk = parse_block(p);
            return s;
        }
        p->allow_struct_lit = prev;
        Stmt *s = new_stmt(STMT_FOR_EACH, t->line, t->col);
        s->name = xstrdup(vn->text);
        s->expr = first;
        s->then_blk = parse_block(p);
        return s;
    }
    if (t->kind == TOK_MATCH) {
        p_next(p);
        Stmt *s = new_stmt(STMT_MATCH, t->line, t->col);
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = false;
        s->expr = parse_expr(p, 0);
        p->allow_struct_lit = prev;
        p_expect(p, TOK_LBRACE, "expected '{' after match expression");
        size_t acap = 0;
        while (!p->had_error && p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_EOF) {
            if (p_match(p, TOK_COMMA) || p_match(p, TOK_SEMI)) continue;
            MatchArm arm;
            memset(&arm, 0, sizeof(arm));
            arm.enum_id = -1;
            arm.variant_idx = -1;
            const Token *pt = p_peek(p);
            arm.line = pt->line;
            arm.col = pt->col;
            if (pt->kind == TOK_IDENT && strcmp(pt->text, "_") == 0) {
                p_next(p);
                arm.is_wildcard = true;
            } else if (pt->kind == TOK_IDENT) {
                p_next(p);
                arm.enum_name = xstrdup(pt->text);
                p_expect(p, TOK_DCOLON, "expected '::' in match enum pattern");
                const Token *vn = p_peek(p);
                if (vn->kind != TOK_IDENT) {
                    p_error(p, vn, "expected variant name in match pattern");
                    break;
                }
                p_next(p);
                arm.variant_name = xstrdup(vn->text);
            } else {
                p_error(p, pt, "expected enum pattern 'Enum::Variant' or '_'");
                break;
            }
            p_expect(p, TOK_FAT_ARROW, "expected '=>' after match pattern");
            if (p_peek(p)->kind == TOK_LBRACE) {
                arm.body = parse_block(p);
            } else {
                block_push(&arm.body, parse_stmt(p));
            }
            p_match(p, TOK_COMMA);
            if (s->arm_count == acap) {
                acap = acap ? acap * 2 : 4;
                s->arms = xrealloc(s->arms, acap * sizeof(MatchArm));
            }
            s->arms[s->arm_count++] = arm;
        }
        p_expect(p, TOK_RBRACE, "expected '}' after match arms");
        return s;
    }
    if (t->kind == TOK_RETURN) {
        p_next(p);
        Stmt *s = new_stmt(STMT_RETURN, t->line, t->col);
        if (p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_SEMI && p_peek(p)->kind != TOK_EOF) {
            if (p_peek(p)->line == t->line) s->expr = parse_expr(p, 0);
        }
        p_match(p, TOK_SEMI);
        return s;
    }
    if (t->kind == TOK_BREAK) { p_next(p); p_match(p, TOK_SEMI); return new_stmt(STMT_BREAK, t->line, t->col); }
    if (t->kind == TOK_CONTINUE) { p_next(p); p_match(p, TOK_SEMI); return new_stmt(STMT_CONTINUE, t->line, t->col); }

    /* Expression OR assignment (var = rhs, p.x = rhs, arr[i] = rhs) */
    Expr *lhs = parse_expr(p, 0);
    if (p_match(p, TOK_ASSIGN)) {
        Expr *rhs = parse_expr(p, 0);
        p_match(p, TOK_SEMI);
        Stmt *s = new_stmt(STMT_ASSIGN, lhs->line, lhs->col);
        s->target = lhs;
        s->expr = rhs;
        return s;
    }
    p_match(p, TOK_SEMI);
    Stmt *s = new_stmt(STMT_EXPR, lhs->line, lhs->col);
    s->expr = lhs;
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

static StructDecl *parse_struct(Parser *p) {
    const Token *st_tok = p_next(p); /* 'struct' */
    const Token *name = p_peek(p);
    if (name->kind != TOK_IDENT) {
        p_error(p, name, "expected struct name");
        return NULL;
    }
    p_next(p);
    StructDecl *sd = xcalloc(1, sizeof(StructDecl));
    sd->name = xstrdup(name->text);
    sd->line = st_tok->line;
    sd->col = st_tok->col;
    sd->path = xstrdup(p->path);

    if (!p_expect(p, TOK_LBRACE, "expected '{' after struct name")) return sd;
    size_t fcap = 0;
    while (!p->had_error && p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_EOF) {
        if (p_match(p, TOK_COMMA) || p_match(p, TOK_SEMI)) continue;
        const Token *fn = p_peek(p);
        if (fn->kind != TOK_IDENT) {
            p_error(p, fn, "expected field name in struct declaration");
            break;
        }
        p_next(p);
        p_expect(p, TOK_COLON, "expected ':' after struct field name");
        TypeRef tr = parse_type_ref(p);
        if (sd->field_count == fcap) {
            fcap = fcap ? fcap * 2 : 4;
            sd->fields = xrealloc(sd->fields, fcap * sizeof(FieldDecl));
        }
        sd->fields[sd->field_count++] = (FieldDecl){ xstrdup(fn->text), tr };
        p_match(p, TOK_COMMA);
        p_match(p, TOK_SEMI);
    }
    p_expect(p, TOK_RBRACE, "expected '}' after struct declaration");
    return sd;
}

static FnDecl *parse_fn(Parser *p) {
    const Token *ft = p_next(p); /* 'fn' */
    const Token *name = p_peek(p);
    if (name->kind != TOK_IDENT) {
        p_error(p, name, "expected function name");
        return NULL;
    }
    p_next(p);
    FnDecl *fn = xcalloc(1, sizeof(FnDecl));
    fn->name = xstrdup(name->text);
    fn->ret_ty = ty_prim(TY_VOID);
    fn->line = ft->line;
    fn->col = ft->col;
    fn->path = xstrdup(p->path);

    if (!p_expect(p, TOK_LPAREN, "expected '(' after function name")) return fn;
    size_t pcap = 0;
    while (!p->had_error && p_peek(p)->kind != TOK_RPAREN && p_peek(p)->kind != TOK_EOF) {
        const Token *pn = p_peek(p);
        if (pn->kind != TOK_IDENT) {
            p_error(p, pn, "expected parameter name");
            return fn;
        }
        p_next(p);
        Param pr;
        memset(&pr, 0, sizeof(pr));
        pr.name = xstrdup(pn->text);
        if (p_match(p, TOK_COLON)) {
            pr.ty_ref = parse_type_ref(p);
            pr.has_ty = true;
        } else {
            pr.ty_ref.type_name = xstrdup("i64");
            pr.ty_ref.resolved = ty_prim(TY_I64);
        }
        if (fn->param_count == pcap) {
            pcap = pcap ? pcap * 2 : 4;
            fn->params = xrealloc(fn->params, pcap * sizeof(Param));
        }
        fn->params[fn->param_count++] = pr;
        if (!p_match(p, TOK_COMMA)) break;
    }
    p_expect(p, TOK_RPAREN, "expected ')' after parameters");
    if (p_match(p, TOK_ARROW)) {
        fn->ret_ref = parse_type_ref(p);
        fn->has_ret_ty = true;
    }
    fn->body = parse_block(p);
    return fn;
}

static bool load_module(const char *path, Program *prog) {
    char real_buf[PATH_MAX];
    const char *canon = realpath(path, real_buf);
    if (!canon) {
        fprintf(stderr, "error[W0202]: cannot resolve module '%s'\n", path);
        return false;
    }
    if (prog_has_loaded(prog, canon)) return true;
    prog_mark_loaded(prog, canon);

    char *src = read_file(canon);
    if (!src) return false;

    TokenVec toks;
    if (!lex_source(src, path, &toks)) {
        tokvec_free(&toks);
        free(src);
        return false;
    }
    free(src);

    char *base_dir = dir_of(canon);
    Parser p = { &toks, path, 0, true, false };
    while (!p.had_error && p_peek(&p)->kind != TOK_EOF) {
        if (p_match(&p, TOK_IMPORT)) {
            const Token *imp = p_peek(&p);
            if (imp->kind != TOK_STR) {
                p_error(&p, imp, "expected module path string after 'import'");
                break;
            }
            p_next(&p);
            p_match(&p, TOK_SEMI);
            char *rel = unquote_str(imp->text);
            char *full = join_path(base_dir, rel);
            free(rel);
            bool ok = load_module(full, prog);
            free(full);
            if (!ok) { p.had_error = true; break; }
        } else if (p_peek(&p)->kind == TOK_STRUCT) {
            StructDecl *sd = parse_struct(&p);
            if (sd) prog_add_struct(prog, sd);
        } else if (p_peek(&p)->kind == TOK_ENUM) {
            const Token *et = p_next(&p);
            const Token *en = p_peek(&p);
            if (en->kind != TOK_IDENT) {
                p_error(&p, en, "expected enum name");
                break;
            }
            p_next(&p);
            EnumDecl *ed = xcalloc(1, sizeof(EnumDecl));
            ed->name = xstrdup(en->text);
            ed->line = et->line;
            ed->col = et->col;
            ed->path = xstrdup(path);
            p_expect(&p, TOK_LBRACE, "expected '{' after enum name");
            size_t vcap = 0;
            while (!p.had_error && p_peek(&p)->kind != TOK_RBRACE && p_peek(&p)->kind != TOK_EOF) {
                if (p_match(&p, TOK_COMMA) || p_match(&p, TOK_SEMI)) continue;
                const Token *vn = p_peek(&p);
                if (vn->kind != TOK_IDENT) {
                    p_error(&p, vn, "expected variant name in enum declaration");
                    break;
                }
                p_next(&p);
                if (ed->variant_count == vcap) {
                    vcap = vcap ? vcap * 2 : 4;
                    ed->variants = xrealloc(ed->variants, vcap * sizeof(char *));
                }
                ed->variants[ed->variant_count++] = xstrdup(vn->text);
                p_match(&p, TOK_COMMA);
                p_match(&p, TOK_SEMI);
            }
            p_expect(&p, TOK_RBRACE, "expected '}' after enum declaration");
            prog_add_enum(prog, ed);
        } else if (p_peek(&p)->kind == TOK_FN) {
            FnDecl *fn = parse_fn(&p);
            if (fn) prog_add_fn(prog, fn);
        } else {
            p_error(&p, p_peek(&p), "expected 'import', 'struct', 'enum', or 'fn' at top level");
            break;
        }
    }

    free(base_dir);
    tokvec_free(&toks);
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
    bool use_fs_read;
    bool use_conv;
    bool use_parse;
    bool use_time;
    bool use_os;
    bool use_map;
    bool use_json;
    bool use_str_contains;
    bool use_str_len;
    bool use_str_ops;
    bool use_str_cat;
    bool use_str_split;
    bool use_assert;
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
    bool is_poly;
} BuiltinSig;

static const BuiltinSig g_builtins[] = {
    { "print",           1, { TY_UNKNOWN }, TY_VOID, true },
    { "assert",          2, { TY_BOOL, TY_STR }, TY_VOID, false },
    { "len",             1, { TY_UNKNOWN }, TY_I64,  true },
    { "push",            2, { TY_UNKNOWN, TY_UNKNOWN }, TY_VOID, true },
    { "str_split",       2, { TY_STR, TY_STR }, TY_ARRAY, false },
    { "print_num",       1, { TY_I64 }, TY_VOID, false },
    { "args_count",      0, { 0 }, TY_I64, false },
    { "arg",             1, { TY_I64 }, TY_STR, false },
    { "env_get",         1, { TY_STR }, TY_STR, false },
    { "fs_exists",       1, { TY_STR }, TY_BOOL, false },
    { "fs_is_dir",       1, { TY_STR }, TY_BOOL, false },
    { "fs_read",         1, { TY_STR }, TY_STR, false },
    { "fs_write",        2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "fs_append",       2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_sub",         3, { TY_STR, TY_I64, TY_I64 }, TY_STR, false },
    { "i64_to_str",      1, { TY_I64 }, TY_STR, false },
    { "f64_to_str",      1, { TY_F64 }, TY_STR, false },
    { "str_to_i64",      1, { TY_STR }, TY_I64, false },
    { "str_to_f64",      1, { TY_STR }, TY_F64, false },
    { "time_ms",         0, { 0 }, TY_I64, false },
    { "os_exit",         1, { TY_I64 }, TY_VOID, false },
    { "proc_run",        1, { TY_STR }, TY_STR, false },
    { "map_new",         0, { 0 }, TY_I64, false },
    { "map_set_str",     3, { TY_I64, TY_STR, TY_STR }, TY_VOID, false },
    { "map_get_str",     2, { TY_I64, TY_STR }, TY_STR, false },
    { "map_set_i64",     3, { TY_I64, TY_STR, TY_I64 }, TY_VOID, false },
    { "map_get_i64",     2, { TY_I64, TY_STR }, TY_I64, false },
    { "map_has",         2, { TY_I64, TY_STR }, TY_BOOL, false },
    { "map_len",         1, { TY_I64 }, TY_I64, false },
    { "json_escape",     1, { TY_STR }, TY_STR, false },
    { "json_get",        2, { TY_STR, TY_STR }, TY_STR, false },
    { "str_contains",    2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_len",         1, { TY_STR }, TY_I64, false },
    { "str_starts_with", 2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_ends_with",   2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_trim",        1, { TY_STR }, TY_STR, false },
    { "str_replace",     3, { TY_STR, TY_STR, TY_STR }, TY_STR, false },
    { "fs_count_lines",  1, { TY_STR }, TY_I64, false },
    { "fs_find_dir",     1, { TY_STR }, TY_I64, false },
    { "wgrep_file",      2, { TY_STR, TY_STR }, TY_I64, false },
    { "wgrep_dir",       2, { TY_STR, TY_STR }, TY_I64, false },
    { "wgrep_auto",      2, { TY_STR, TY_STR }, TY_I64, false },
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
    else if (strcmp(name, "fs_read") == 0) n->use_fs_read = true;
    else if (strcmp(name, "fs_write") == 0 || strcmp(name, "fs_append") == 0) n->use_fs_io = true;
    else if (strcmp(name, "i64_to_str") == 0 || strcmp(name, "f64_to_str") == 0 || strcmp(name, "str_sub") == 0) n->use_conv = true;
    else if (strcmp(name, "str_to_i64") == 0 || strcmp(name, "str_to_f64") == 0) n->use_parse = true;
    else if (strcmp(name, "time_ms") == 0) n->use_time = true;
    else if (strcmp(name, "os_exit") == 0 || strcmp(name, "proc_run") == 0) n->use_os = true;
    else if (strncmp(name, "map_", 4) == 0) n->use_map = true;
    else if (strcmp(name, "json_escape") == 0 || strcmp(name, "json_get") == 0) n->use_json = true;
    else if (strcmp(name, "str_contains") == 0) n->use_str_contains = true;
    else if (strcmp(name, "str_len") == 0) n->use_str_len = true;
    else if (strcmp(name, "str_starts_with") == 0 || strcmp(name, "str_ends_with") == 0 ||
             strcmp(name, "str_trim") == 0 || strcmp(name, "str_replace") == 0) n->use_str_ops = true;
    else if (strcmp(name, "str_split") == 0) n->use_str_split = true;
    else if (strcmp(name, "assert") == 0) n->use_assert = true;
    else if (strcmp(name, "fs_count_lines") == 0) n->use_count_lines = true;
    else if (strcmp(name, "fs_find_dir") == 0) { n->use_find_dir = true; n->use_fs = true; }
    else if (strcmp(name, "wgrep_file") == 0) { n->use_grep = true; n->use_fs = true; }
    else if (strcmp(name, "wgrep_dir") == 0 || strcmp(name, "wgrep_auto") == 0) {
        n->use_grep = true; n->use_pthread = true; n->use_fs = true;
    }
}

typedef struct {
    const char *name;
    Type ty;
    bool is_mut;
    int depth;
} Sym;

typedef struct {
    const char *path;
    Program *prog;
    RuntimeNeeds *needs;
    Sym *syms;
    size_t sym_len, sym_cap;
    int scope_depth;
    int loop_depth;
    FnDecl *cur_fn;
    bool had_error;
} Checker;

static void c_error(Checker *c, const char *code, int line, int col, const char *msg) {
    fprintf(stderr, "error[%s] %s:%d:%d: %s\n", code, c->path, line, col, msg);
    c->had_error = true;
}

static Type resolve_type_ref(Checker *c, TypeRef *r, int line, int col) {
    if (!r->type_name) return ty_prim(TY_UNKNOWN);
    Type base;
    if (strcmp(r->type_name, "i64") == 0 || strcmp(r->type_name, "int") == 0) base = ty_prim(TY_I64);
    else if (strcmp(r->type_name, "f64") == 0 || strcmp(r->type_name, "float") == 0) base = ty_prim(TY_F64);
    else if (strcmp(r->type_name, "bool") == 0) base = ty_prim(TY_BOOL);
    else if (strcmp(r->type_name, "str") == 0) base = ty_prim(TY_STR);
    else if (strcmp(r->type_name, "void") == 0) base = ty_prim(TY_VOID);
    else {
        int si = find_struct_idx(c->prog, r->type_name);
        if (si >= 0) {
            base = ty_struct(si);
        } else {
            int ei = find_enum_idx(c->prog, r->type_name);
            if (ei >= 0) {
                base = ty_enum(ei);
            } else {
                char msg[256];
                snprintf(msg, sizeof(msg), "unknown type '%s'", r->type_name);
                c_error(c, "W0301", line, col, msg);
                base = ty_prim(TY_UNKNOWN);
            }
        }
    }
    if (r->is_array) {
        prog_register_arr_elem(c->prog, base);
        r->resolved = ty_array(base);
    } else {
        r->resolved = base;
    }
    return r->resolved;
}

static Sym *sym_lookup(Checker *c, const char *name) {
    for (size_t i = c->sym_len; i > 0; i--) {
        if (strcmp(c->syms[i - 1].name, name) == 0) return &c->syms[i - 1];
    }
    return NULL;
}

static void sym_push(Checker *c, const char *name, Type ty, bool is_mut, int line, int col) {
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
    while (c->sym_len > 0 && c->syms[c->sym_len - 1].depth == c->scope_depth) c->sym_len--;
    c->scope_depth--;
}

static bool base_is_mut(Checker *c, const Expr *e) {
    while (e->kind == EXPR_FIELD || e->kind == EXPR_INDEX) e = e->left;
    if (e->kind != EXPR_VAR) return false;
    Sym *s = sym_lookup(c, e->text);
    return s ? s->is_mut : false;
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
        if ((s->kind == STMT_WHILE || s->kind == STMT_FOR_RANGE || s->kind == STMT_FOR_EACH) &&
            block_has_return_expr(&s->then_blk)) return true;
    }
    return false;
}

static int find_field_idx(const StructDecl *sd, const char *name) {
    for (size_t i = 0; i < sd->field_count; i++) {
        if (strcmp(sd->fields[i].name, name) == 0) return (int)i;
    }
    return -1;
}

static Type check_expr(Checker *c, Expr *e) {
    switch (e->kind) {
        case EXPR_INT:   return e->ty = ty_prim(TY_I64);
        case EXPR_FLOAT: return e->ty = ty_prim(TY_F64);
        case EXPR_BOOL:  return e->ty = ty_prim(TY_BOOL);
        case EXPR_STR:   return e->ty = ty_prim(TY_STR);
        case EXPR_VAR: {
            Sym *s = sym_lookup(c, e->text);
            if (!s) {
                char msg[256];
                snprintf(msg, sizeof(msg), "undefined variable '%s'", e->text);
                c_error(c, "W0302", e->line, e->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            return e->ty = s->ty;
        }
        case EXPR_ARRAY: {
            if (e->argc == 0) return e->ty = ty_array(ty_prim(TY_UNKNOWN));
            Type elem = check_expr(c, e->args[0]);
            for (size_t i = 1; i < e->argc; i++) {
                Type et = check_expr(c, e->args[i]);
                if (elem.kind == TY_I64 && et.kind == TY_F64) elem = ty_prim(TY_F64);
                else if (!ty_compat(elem, et)) {
                    char b1[64], b2[64], msg[256];
                    snprintf(msg, sizeof(msg), "array element %zu expects %s, got %s",
                             i + 1, type_str_buf(elem, b1, sizeof(b1), c->prog),
                             type_str_buf(et, b2, sizeof(b2), c->prog));
                    c_error(c, "W0301", e->args[i]->line, e->args[i]->col, msg);
                }
            }
            prog_register_arr_elem(c->prog, elem);
            return e->ty = ty_array(elem);
        }
        case EXPR_STRUCT_LIT: {
            int si = find_struct_idx(c->prog, e->text);
            if (si < 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "unknown struct '%s'", e->text);
                c_error(c, "W0302", e->line, e->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            const StructDecl *sd = c->prog->structs[si];
            for (size_t i = 0; i < e->field_count; i++) {
                Type vt = check_expr(c, e->fields[i].expr);
                int fi = find_field_idx(sd, e->fields[i].name);
                if (fi < 0) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "struct '%s' has no field '%s'", sd->name, e->fields[i].name);
                    c_error(c, "W0302", e->fields[i].expr->line, e->fields[i].expr->col, msg);
                } else if (!ty_compat(sd->fields[fi].ty_ref.resolved, vt)) {
                    char b1[64], b2[64], msg[256];
                    snprintf(msg, sizeof(msg), "field '%s.%s' expects %s, got %s",
                             sd->name, e->fields[i].name,
                             type_str_buf(sd->fields[fi].ty_ref.resolved, b1, sizeof(b1), c->prog),
                             type_str_buf(vt, b2, sizeof(b2), c->prog));
                    c_error(c, "W0301", e->fields[i].expr->line, e->fields[i].expr->col, msg);
                }
            }
            return e->ty = ty_struct(si);
        }
        case EXPR_FIELD: {
            Type bt = check_expr(c, e->left);
            if (bt.kind != TY_STRUCT) {
                if (bt.kind != TY_UNKNOWN) c_error(c, "W0301", e->line, e->col, "field access requires a struct value");
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            const StructDecl *sd = c->prog->structs[bt.id];
            int fi = find_field_idx(sd, e->text);
            if (fi < 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "struct '%s' has no field '%s'", sd->name, e->text);
                c_error(c, "W0302", e->line, e->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            return e->ty = sd->fields[fi].ty_ref.resolved;
        }
        case EXPR_INDEX: {
            Type bt = check_expr(c, e->left);
            Type it = check_expr(c, e->right);
            if (it.kind != TY_I64 && it.kind != TY_UNKNOWN) {
                c_error(c, "W0301", e->right->line, e->right->col, "array index must be i64");
            }
            if (bt.kind != TY_ARRAY) {
                if (bt.kind != TY_UNKNOWN) c_error(c, "W0301", e->line, e->col, "indexing requires an array value");
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            return e->ty = ty_elem(bt);
        }
        case EXPR_ENUM_LIT: {
            int ei = find_enum_idx(c->prog, e->text);
            if (ei < 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "unknown enum '%s'", e->text);
                c_error(c, "W0302", e->line, e->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            int vi = find_variant_idx(c->prog->enums[ei], e->right->text);
            if (vi < 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "enum '%s' has no variant '%s'", e->text, e->right->text);
                c_error(c, "W0302", e->right->line, e->right->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            return e->ty = ty_enum(ei);
        }
        case EXPR_UNARY: {
            Type inner = check_expr(c, e->left);
            if (e->op == TOK_MINUS) {
                if (!ty_is_num(inner) && inner.kind != TY_UNKNOWN) c_error(c, "W0301", e->line, e->col, "unary '-' requires i64 or f64");
                return e->ty = inner;
            }
            if (e->op == TOK_BANG) {
                if (inner.kind != TY_BOOL && inner.kind != TY_UNKNOWN) c_error(c, "W0301", e->line, e->col, "unary '!' requires bool");
                return e->ty = ty_prim(TY_BOOL);
            }
            return e->ty = ty_prim(TY_UNKNOWN);
        }
        case EXPR_BINARY: {
            Type lt = check_expr(c, e->left);
            Type rt = check_expr(c, e->right);
            if (e->op == TOK_AND || e->op == TOK_OR) {
                if ((lt.kind != TY_BOOL && lt.kind != TY_UNKNOWN) || (rt.kind != TY_BOOL && rt.kind != TY_UNKNOWN)) {
                    c_error(c, "W0301", e->line, e->col, "logical operators '&&'/'||' require bool operands");
                }
                return e->ty = ty_prim(TY_BOOL);
            }
            if (e->op == TOK_EQ || e->op == TOK_NE) {
                if (!ty_eq(lt, rt) && !(ty_is_num(lt) && ty_is_num(rt)) && lt.kind != TY_UNKNOWN && rt.kind != TY_UNKNOWN) {
                    c_error(c, "W0301", e->line, e->col, "cannot compare mismatched types");
                }
                return e->ty = ty_prim(TY_BOOL);
            }
            if (e->op == TOK_LT || e->op == TOK_LE || e->op == TOK_GT || e->op == TOK_GE) {
                if (e->op == TOK_PLUS && lt.kind == TY_STR && rt.kind == TY_STR) {
                c->needs->use_str_cat = true;
                return e->ty = ty_prim(TY_STR);
            }
            if ((!ty_is_num(lt) && lt.kind != TY_UNKNOWN) || (!ty_is_num(rt) && rt.kind != TY_UNKNOWN)) {
                    c_error(c, "W0301", e->line, e->col, "ordering comparison requires numeric operands");
                }
                return e->ty = ty_prim(TY_BOOL);
            }
            if (e->op == TOK_PLUS && lt.kind == TY_STR && rt.kind == TY_STR) {
                c->needs->use_str_cat = true;
                return e->ty = ty_prim(TY_STR);
            }
            if ((!ty_is_num(lt) && lt.kind != TY_UNKNOWN) || (!ty_is_num(rt) && rt.kind != TY_UNKNOWN)) {
                c_error(c, "W0301", e->line, e->col, "arithmetic operator requires numeric operands");
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            if (e->op == TOK_PERCENT && (lt.kind == TY_F64 || rt.kind == TY_F64)) {
                c_error(c, "W0301", e->line, e->col, "'%' operator requires i64 operands");
                return e->ty = ty_prim(TY_I64);
            }
            return e->ty = (lt.kind == TY_F64 || rt.kind == TY_F64) ? ty_prim(TY_F64) : ty_prim(TY_I64);
        }
        case EXPR_CALL: {
            const BuiltinSig *b = find_builtin(e->text);
            if (b) {
                mark_builtin_need(c->needs, e->text);
                if (e->argc != b->argc) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "'%s' expects %zu argument(s), got %zu", b->name, b->argc, e->argc);
                    c_error(c, "W0303", e->line, e->col, msg);
                    return e->ty = ty_prim(b->ret);
                }
                if (strcmp(e->text, "print") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind == TY_VOID || at.kind == TY_STRUCT || at.kind == TY_ARRAY) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "print() supports i64, f64, bool, str");
                    }
                    return e->ty = ty_prim(TY_VOID);
                }
                if (strcmp(e->text, "len") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind != TY_STR && at.kind != TY_ARRAY && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "len() requires str or array");
                    }
                    return e->ty = ty_prim(TY_I64);
                }
                if (strcmp(e->text, "str_split") == 0) {
                    for (size_t i = 0; i < 2; i++) {
                        Type at = check_expr(c, e->args[i]);
                        if (at.kind != TY_STR && at.kind != TY_UNKNOWN) {
                            c_error(c, "W0301", e->args[i]->line, e->args[i]->col, "str_split() expects str arguments");
                        }
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_array(ty_prim(TY_STR));
                }
                if (strcmp(e->text, "push") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    Type vt = check_expr(c, e->args[1]);
                    if (at.kind != TY_ARRAY) {
                        if (at.kind != TY_UNKNOWN) c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "push() requires an array");
                        return e->ty = ty_prim(TY_VOID);
                    }
                    if (!base_is_mut(c, e->args[0])) {
                        c_error(c, "W0304", e->args[0]->line, e->args[0]->col, "cannot push() to immutable array (declare with 'var')");
                    }
                    Type el = ty_elem(at);
                    if (!ty_compat(el, vt)) {
                        char b1[64], b2[64], msg[256];
                        snprintf(msg, sizeof(msg), "push() expects %s, got %s",
                                 type_str_buf(el, b1, sizeof(b1), c->prog),
                                 type_str_buf(vt, b2, sizeof(b2), c->prog));
                        c_error(c, "W0301", e->args[1]->line, e->args[1]->col, msg);
                    }
                    prog_register_arr_elem(c->prog, el);
                    return e->ty = ty_prim(TY_VOID);
                }
                for (size_t i = 0; i < e->argc; i++) {
                    Type at = check_expr(c, e->args[i]);
                    if (!ty_compat(ty_prim(b->args[i]), at)) {
                        char b2[64], msg[256];
                        snprintf(msg, sizeof(msg), "argument %zu of '%s' expects %s, got %s",
                                 i + 1, b->name,
                                 type_str_buf(ty_prim(b->args[i]), b2, sizeof(b2), c->prog),
                                 type_str_buf(at, b2, sizeof(b2), c->prog));
                        c_error(c, "W0301", e->args[i]->line, e->args[i]->col, msg);
                    }
                }
                return e->ty = ty_prim(b->ret);
            }
            FnDecl *fn = find_fn(c->prog, e->text);
            if (!fn) {
                char msg[256];
                snprintf(msg, sizeof(msg), "undefined function '%s'", e->text);
                c_error(c, "W0302", e->line, e->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            if (e->argc != fn->param_count) {
                char msg[256];
                snprintf(msg, sizeof(msg), "'%s' expects %zu argument(s), got %zu", fn->name, fn->param_count, e->argc);
                c_error(c, "W0303", e->line, e->col, msg);
                return e->ty = fn->ret_ty;
            }
            for (size_t i = 0; i < e->argc; i++) {
                Type at = check_expr(c, e->args[i]);
                if (!ty_compat(fn->params[i].ty_ref.resolved, at)) {
                    char b1[64], b2[64], msg[256];
                    snprintf(msg, sizeof(msg), "argument %zu of '%s' expects %s, got %s",
                             i + 1, fn->name,
                             type_str_buf(fn->params[i].ty_ref.resolved, b1, sizeof(b1), c->prog),
                             type_str_buf(at, b2, sizeof(b2), c->prog));
                    c_error(c, "W0301", e->args[i]->line, e->args[i]->col, msg);
                }
            }
            return e->ty = fn->ret_ty;
        }
    }
    return e->ty = ty_prim(TY_UNKNOWN);
}

static void check_block(Checker *c, Block *b);

static void check_stmt(Checker *c, Stmt *s) {
    switch (s->kind) {
        case STMT_LET:
        case STMT_VAR: {
            Type init_ty = check_expr(c, s->expr);
            Type final_ty = s->has_decl_ty ? resolve_type_ref(c, &s->decl_ty_ref, s->line, s->col) : init_ty;
            if (s->has_decl_ty && !ty_compat(final_ty, init_ty)) {
                char b1[64], b2[64], msg[256];
                snprintf(msg, sizeof(msg), "variable '%s' expects %s, got %s",
                         s->name, type_str_buf(final_ty, b1, sizeof(b1), c->prog),
                         type_str_buf(init_ty, b2, sizeof(b2), c->prog));
                c_error(c, "W0301", s->line, s->col, msg);
            }
            if (final_ty.kind == TY_VOID) {
                char msg[256];
                snprintf(msg, sizeof(msg), "variable '%s' cannot have type void", s->name);
                c_error(c, "W0301", s->line, s->col, msg);
            }
            if (final_ty.kind == TY_ARRAY && final_ty.elem == TY_UNKNOWN) {
                c_error(c, "W0301", s->line, s->col, "empty array literal requires explicit type annotation (e.g. var xs: [i64] = [])");
            }
            s->resolved_ty = final_ty;
            sym_push(c, s->name, final_ty, s->kind == STMT_VAR, s->line, s->col);
            break;
        }
        case STMT_ASSIGN: {
            Type lt = check_expr(c, s->target);
            Type rt = check_expr(c, s->expr);
            if (s->target->kind != EXPR_VAR && s->target->kind != EXPR_FIELD && s->target->kind != EXPR_INDEX) {
                c_error(c, "W0304", s->line, s->col, "invalid assignment target");
                break;
            }
            if (!base_is_mut(c, s->target)) {
                c_error(c, "W0304", s->line, s->col, "cannot reassign immutable variable/field/element (declare with 'var')");
            }
            if (!ty_compat(lt, rt)) {
                char b1[64], b2[64], msg[256];
                snprintf(msg, sizeof(msg), "cannot assign %s to target of type %s",
                         type_str_buf(rt, b1, sizeof(b1), c->prog),
                         type_str_buf(lt, b2, sizeof(b2), c->prog));
                c_error(c, "W0301", s->line, s->col, msg);
            }
            break;
        }
        case STMT_IF: {
            Type ct = check_expr(c, s->expr);
            if (ct.kind != TY_BOOL && ct.kind != TY_UNKNOWN) c_error(c, "W0301", s->expr->line, s->expr->col, "'if' condition must be bool");
            check_block(c, &s->then_blk);
            if (s->else_if) check_stmt(c, s->else_if);
            else if (s->has_else) check_block(c, &s->else_blk);
            break;
        }
        case STMT_WHILE: {
            Type ct = check_expr(c, s->expr);
            if (ct.kind != TY_BOOL && ct.kind != TY_UNKNOWN) c_error(c, "W0301", s->expr->line, s->expr->col, "'while' condition must be bool");
            c->loop_depth++;
            check_block(c, &s->then_blk);
            c->loop_depth--;
            break;
        }
        case STMT_FOR_RANGE: {
            Type st = check_expr(c, s->expr);
            Type et = check_expr(c, s->expr2);
            if ((st.kind != TY_I64 && st.kind != TY_UNKNOWN) || (et.kind != TY_I64 && et.kind != TY_UNKNOWN)) {
                c_error(c, "W0301", s->line, s->col, "range bounds in 'for i in a..b' must be i64");
            }
            s->temp_id = c->prog->next_temp++;
            c->scope_depth++;
            sym_push(c, s->name, ty_prim(TY_I64), false, s->line, s->col);
            c->loop_depth++;
            for (size_t i = 0; i < s->then_blk.len; i++) check_stmt(c, s->then_blk.stmts[i]);
            c->loop_depth--;
            scope_pop(c);
            break;
        }
        case STMT_FOR_EACH: {
            Type at = check_expr(c, s->expr);
            Type el = ty_prim(TY_UNKNOWN);
            if (at.kind != TY_ARRAY) {
                if (at.kind != TY_UNKNOWN) c_error(c, "W0301", s->expr->line, s->expr->col, "'for x in expr' requires an array");
            } else {
                el = ty_elem(at);
            }
            s->resolved_ty = el;
            s->temp_id = c->prog->next_temp++;
            c->scope_depth++;
            sym_push(c, s->name, el, false, s->line, s->col);
            c->loop_depth++;
            for (size_t i = 0; i < s->then_blk.len; i++) check_stmt(c, s->then_blk.stmts[i]);
            c->loop_depth--;
            scope_pop(c);
            break;
        }
        case STMT_MATCH: {
            Type st = check_expr(c, s->expr);
            if (st.kind != TY_ENUM && st.kind != TY_UNKNOWN) {
                c_error(c, "W0301", s->expr->line, s->expr->col, "'match' subject must be an enum");
            }
            bool has_wild = false;
            size_t vcount = (st.kind == TY_ENUM) ? c->prog->enums[st.id]->variant_count : 0;
            bool *covered = (vcount > 0) ? xcalloc(vcount, sizeof(bool)) : NULL;
            for (size_t i = 0; i < s->arm_count; i++) {
                MatchArm *arm = &s->arms[i];
                if (arm->is_wildcard) {
                    has_wild = true;
                } else if (st.kind == TY_ENUM) {
                    const EnumDecl *en = c->prog->enums[st.id];
                    if (strcmp(arm->enum_name, en->name) != 0) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "match arm expects enum '%s', got '%s'", en->name, arm->enum_name);
                        c_error(c, "W0301", arm->line, arm->col, msg);
                    } else {
                        int vi = find_variant_idx(en, arm->variant_name);
                        if (vi < 0) {
                            char msg[256];
                            snprintf(msg, sizeof(msg), "enum '%s' has no variant '%s'", en->name, arm->variant_name);
                            c_error(c, "W0302", arm->line, arm->col, msg);
                        } else {
                            arm->enum_id = st.id;
                            arm->variant_idx = vi;
                            if (covered) covered[vi] = true;
                        }
                    }
                }
                check_block(c, &arm->body);
            }
            if (st.kind == TY_ENUM && !has_wild && covered) {
                const EnumDecl *en = c->prog->enums[st.id];
                for (size_t v = 0; v < vcount; v++) {
                    if (!covered[v]) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "non-exhaustive match on '%s': missing variant '%s::%s'",
                                 en->name, en->name, en->variants[v]);
                        c_error(c, "W0305", s->line, s->col, msg);
                    }
                }
            }
            free(covered);
            s->temp_id = c->prog->next_temp++;
            break;
        }
        case STMT_RETURN: {
            bool is_main = (strcmp(c->cur_fn->name, "main") == 0);
            if (s->expr) {
                Type rt = check_expr(c, s->expr);
                if (is_main) {
                    if (rt.kind != TY_I64 && rt.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", s->line, s->col, "'main' return value must be i64 exit code");
                    }
                } else if (!ty_compat(c->cur_fn->ret_ty, rt)) {
                    char b1[64], b2[64], msg[256];
                    snprintf(msg, sizeof(msg), "function '%s' returns %s, got %s",
                             c->cur_fn->name, type_str_buf(c->cur_fn->ret_ty, b1, sizeof(b1), c->prog),
                             type_str_buf(rt, b2, sizeof(b2), c->prog));
                    c_error(c, "W0301", s->line, s->col, msg);
                }
            } else if (!is_main && c->cur_fn->ret_ty.kind != TY_VOID) {
                char b1[64], msg[256];
                snprintf(msg, sizeof(msg), "function '%s' expects return value of type %s",
                         c->cur_fn->name, type_str_buf(c->cur_fn->ret_ty, b1, sizeof(b1), c->prog));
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

static bool check_program(Program *prog, const char *root_path, RuntimeNeeds *needs, bool is_test) {
    memset(needs, 0, sizeof(*needs));
    Checker c = { 0 };
    c.path = root_path;
    c.prog = prog;
    c.needs = needs;

    /* Check duplicate enums */
    for (size_t i = 0; i < prog->enum_len; i++) {
        for (size_t j = 0; j < i; j++) {
            if (strcmp(prog->enums[j]->name, prog->enums[i]->name) == 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "duplicate enum '%s'", prog->enums[i]->name);
                c.path = prog->enums[i]->path;
                c_error(&c, "W0303", prog->enums[i]->line, prog->enums[i]->col, msg);
            }
        }
    }

    /* Check duplicate structs */
    for (size_t i = 0; i < prog->struct_len; i++) {
        for (size_t j = 0; j < i; j++) {
            if (strcmp(prog->structs[j]->name, prog->structs[i]->name) == 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "duplicate struct '%s'", prog->structs[i]->name);
                c.path = prog->structs[i]->path;
                c_error(&c, "W0303", prog->structs[i]->line, prog->structs[i]->col, msg);
            }
        }
    }
    /* Resolve struct field types */
    for (size_t i = 0; i < prog->struct_len; i++) {
        StructDecl *sd = prog->structs[i];
        c.path = sd->path;
        for (size_t f = 0; f < sd->field_count; f++) {
            resolve_type_ref(&c, &sd->fields[f].ty_ref, sd->line, sd->col);
        }
    }

    /* Pre-pass: resolve function signatures & check duplicate names */
    bool has_main = false;
    for (size_t i = 0; i < prog->fn_len; i++) {
        FnDecl *fn = prog->fns[i];
        c.path = fn->path;
        for (size_t p = 0; p < fn->param_count; p++) {
            resolve_type_ref(&c, &fn->params[p].ty_ref, fn->line, fn->col);
        }
        if (strcmp(fn->name, "main") == 0) {
            has_main = true;
            fn->ret_ty = ty_prim(TY_I64);
        } else if (fn->has_ret_ty) {
            fn->ret_ty = resolve_type_ref(&c, &fn->ret_ref, fn->line, fn->col);
        } else {
            fn->ret_ty = block_has_return_expr(&fn->body) ? ty_prim(TY_I64) : ty_prim(TY_VOID);
        }
        for (size_t j = 0; j < i; j++) {
            if (strcmp(prog->fns[j]->name, fn->name) == 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "duplicate function '%s'", fn->name);
                c_error(&c, "W0303", fn->line, fn->col, msg);
            }
        }
    }
    if (!has_main && !is_test) {
        c.path = root_path;
        c_error(&c, "W0302", 1, 1, "missing required 'fn main()'");
    }

    /* Check function bodies */
    for (size_t i = 0; i < prog->fn_len; i++) {
        FnDecl *fn = prog->fns[i];
        c.path = fn->path;
        c.cur_fn = fn;
        c.sym_len = 0;
        c.scope_depth = 1;
        c.loop_depth = 0;
        for (size_t p = 0; p < fn->param_count; p++) {
            sym_push(&c, fn->params[p].name, fn->params[p].ty_ref.resolved, false, fn->line, fn->col);
        }
        check_block(&c, &fn->body);
    }

    free(c.syms);
    return !c.had_error;
}

/* ============================================================
 * C99 Codegen
 * ============================================================ */

static const char *elem_tag(Type t, char *buf, size_t bsz, const Program *p) {
    switch (t.kind) {
        case TY_I64: return "i64";
        case TY_F64: return "f64";
        case TY_BOOL: return "bool";
        case TY_STR: return "str";
        case TY_STRUCT:
            snprintf(buf, bsz, "st_%s", p->structs[t.id]->name);
            return buf;
        case TY_ENUM:
            snprintf(buf, bsz, "en_%s", p->enums[t.id]->name);
            return buf;
        default: return "i64";
    }
}

static const char *c_type(Type t, char *buf, size_t bsz, const Program *p) {
    switch (t.kind) {
        case TY_VOID: return "void";
        case TY_I64: return "long long";
        case TY_F64: return "double";
        case TY_BOOL: return "bool";
        case TY_STR: return "const char *";
        case TY_STRUCT:
            snprintf(buf, bsz, "wg_st_%s", p->structs[t.id]->name);
            return buf;
        case TY_ENUM:
            snprintf(buf, bsz, "wg_en_%s", p->enums[t.id]->name);
            return buf;
        case TY_ARRAY: {
            char tb[64];
            snprintf(buf, bsz, "wg_arr_%s", elem_tag(ty_elem(t), tb, sizeof(tb), p));
            return buf;
        }
        default: return "long long";
    }
}

static void emit_runtime(FILE *out, const RuntimeNeeds *n) {
    fprintf(out, "/* Generated by wangc v%s (Wang -> C99) */\n", WANG_VERSION);
    fprintf(out, "#include <stdbool.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n");
    if (n->use_fs || n->use_count_lines) fprintf(out, "#include <sys/stat.h>\n");
    if (n->use_count_lines || n->use_grep) fprintf(out, "#include <fcntl.h>\n#include <sys/mman.h>\n#include <unistd.h>\n");
    if (n->use_find_dir || n->use_grep) fprintf(out, "#include <dirent.h>\n");
    if (n->use_pthread) fprintf(out, "#include <pthread.h>\n");
    if (n->use_time) fprintf(out, "#include <sys/time.h>\n");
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
    if (n->use_str_cat) {
        fprintf(out, "static const char *wg_str_cat(const char *a, const char *b) {\n");
        fprintf(out, "    size_t la = a ? strlen(a) : 0, lb = b ? strlen(b) : 0;\n");
        fprintf(out, "    char *o = malloc(la + lb + 1);\n");
        fprintf(out, "    if (la) memcpy(o, a, la); if (lb) memcpy(o + la, b, lb); o[la + lb] = '\\0'; return o;\n}\n");
    }
    if (n->use_assert) {
        fprintf(out, "static void wg_assert(bool cond, const char *msg) {\n");
        fprintf(out, "    if (!cond) { fprintf(stderr, \"FAIL: %%s\\n\", msg ? msg : \"assertion failed\"); exit(1); }\n}\n");
    }
    if (n->use_fs_read) {
        fprintf(out, "static const char *fs_read(const char *p) {\n");
        fprintf(out, "    FILE *f = fopen(p, \"rb\"); if (!f) return \"\";\n");
        fprintf(out, "    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);\n");
        fprintf(out, "    if (sz < 0) { fclose(f); return \"\"; }\n");
        fprintf(out, "    char *b = malloc((size_t)sz + 1); size_t nr = fread(b, 1, (size_t)sz, f); b[nr] = '\\0'; fclose(f); return b;\n}\n");
    }
    if (n->use_conv) {
        fprintf(out, "static const char *i64_to_str(long long v) { char *b = malloc(32); snprintf(b, 32, \"%%lld\", v); return b; }\n");
        fprintf(out, "static const char *f64_to_str(double v) { char *b = malloc(64); snprintf(b, 64, \"%%g\", v); return b; }\n");
        fprintf(out, "static const char *str_sub(const char *s, long long st, long long en) {\n");
        fprintf(out, "    if (!s) return \"\"; long long l = (long long)strlen(s);\n");
        fprintf(out, "    if (st < 0) st = 0; if (en > l) en = l; if (en <= st) return \"\";\n");
        fprintf(out, "    size_t n = (size_t)(en - st); char *b = malloc(n + 1); memcpy(b, s + st, n); b[n] = '\\0'; return b;\n}\n");
    }
    if (n->use_parse) {
        fprintf(out, "static long long str_to_i64(const char *s) { return s ? strtoll(s, NULL, 10) : 0; }\n");
        fprintf(out, "static double str_to_f64(const char *s) { return s ? strtod(s, NULL) : 0.0; }\n");
    }
    if (n->use_time) {
        fprintf(out, "static long long time_ms(void) { struct timeval tv; gettimeofday(&tv, NULL); return (long long)tv.tv_sec * 1000LL + (long long)(tv.tv_usec / 1000); }\n");
    }
    if (n->use_os) {
        fprintf(out, "static void os_exit(long long code) { exit((int)code); }\n");
        fprintf(out, "static const char *proc_run(const char *cmd) {\n");
        fprintf(out, "    if (!cmd) return \"\";\n");
        fprintf(out, "    FILE *p = popen(cmd, \"r\"); if (!p) return \"\";\n");
        fprintf(out, "    size_t cap = 4096, len = 0; char *buf = malloc(cap);\n");
        fprintf(out, "    for (;;) {\n");
        fprintf(out, "        if (len + 1024 > cap) { cap *= 2; buf = realloc(buf, cap); }\n");
        fprintf(out, "        size_t nr = fread(buf + len, 1, cap - len - 1, p); len += nr;\n");
        fprintf(out, "        if (nr == 0) break;\n");
        fprintf(out, "    }\n    pclose(p); buf[len] = '\\0';\n");
        fprintf(out, "    while (len > 0 && (buf[len-1] == '\\n' || buf[len-1] == '\\r')) buf[--len] = '\\0';\n");
        fprintf(out, "    return buf;\n}\n");
    }
    if (n->use_map) {
        fprintf(out, "typedef struct { char *key; char *sv; long long iv; bool used; } wg_me_t;\n");
        fprintf(out, "typedef struct { wg_me_t *slots; size_t cap, len; } wg_map_t;\n");
        fprintf(out, "static wg_map_t *wg_maps = NULL; static size_t wg_map_cnt = 0, wg_map_cap = 0;\n");
        fprintf(out, "static unsigned long long wg_hash(const char *s) {\n");
        fprintf(out, "    unsigned long long h = 1469598103934665603ULL;\n");
        fprintf(out, "    while (*s) { h ^= (unsigned char)*s++; h *= 1099511628211ULL; }\n    return h;\n}\n");
        fprintf(out, "static long long map_new(void) {\n");
        fprintf(out, "    if (wg_map_cnt == wg_map_cap) { wg_map_cap = wg_map_cap ? wg_map_cap * 2 : 8; wg_maps = realloc(wg_maps, wg_map_cap * sizeof(wg_map_t)); }\n");
        fprintf(out, "    wg_map_t *m = &wg_maps[wg_map_cnt]; m->cap = 32; m->len = 0; m->slots = calloc(m->cap, sizeof(wg_me_t));\n");
        fprintf(out, "    return (long long)wg_map_cnt++;\n}\n");
        fprintf(out, "static wg_me_t *wg_map_slot(wg_map_t *m, const char *k, bool insert) {\n");
        fprintf(out, "    if (insert && (m->len + 1) * 2 >= m->cap) {\n");
        fprintf(out, "        size_t nc = m->cap * 2; wg_me_t *ns = calloc(nc, sizeof(wg_me_t));\n");
        fprintf(out, "        for (size_t i = 0; i < m->cap; i++) {\n");
        fprintf(out, "            if (!m->slots[i].used) continue;\n");
        fprintf(out, "            size_t idx = (size_t)(wg_hash(m->slots[i].key) %% nc);\n");
        fprintf(out, "            while (ns[idx].used) idx = (idx + 1) %% nc;\n");
        fprintf(out, "            ns[idx] = m->slots[i];\n        }\n");
        fprintf(out, "        free(m->slots); m->slots = ns; m->cap = nc;\n    }\n");
        fprintf(out, "    size_t idx = (size_t)(wg_hash(k) %% m->cap);\n");
        fprintf(out, "    for (size_t i = 0; i < m->cap; i++) {\n");
        fprintf(out, "        wg_me_t *e = &m->slots[(idx + i) %% m->cap];\n");
        fprintf(out, "        if (!e->used) {\n");
        fprintf(out, "            if (!insert) return NULL;\n");
        fprintf(out, "            e->used = true; e->key = strdup(k); e->sv = NULL; e->iv = 0; m->len++; return e;\n        }\n");
        fprintf(out, "        if (strcmp(e->key, k) == 0) return e;\n    }\n    return NULL;\n}\n");
        fprintf(out, "static void map_set_str(long long id, const char *k, const char *v) { if (id < 0 || (size_t)id >= wg_map_cnt || !k) return; wg_me_t *e = wg_map_slot(&wg_maps[id], k, true); free(e->sv); e->sv = strdup(v ? v : \"\"); }\n");
        fprintf(out, "static const char *map_get_str(long long id, const char *k) { if (id < 0 || (size_t)id >= wg_map_cnt || !k) return \"\"; wg_me_t *e = wg_map_slot(&wg_maps[id], k, false); return (e && e->sv) ? e->sv : \"\"; }\n");
        fprintf(out, "static void map_set_i64(long long id, const char *k, long long v) { if (id < 0 || (size_t)id >= wg_map_cnt || !k) return; wg_me_t *e = wg_map_slot(&wg_maps[id], k, true); e->iv = v; }\n");
        fprintf(out, "static long long map_get_i64(long long id, const char *k) { if (id < 0 || (size_t)id >= wg_map_cnt || !k) return 0; wg_me_t *e = wg_map_slot(&wg_maps[id], k, false); return e ? e->iv : 0; }\n");
        fprintf(out, "static bool map_has(long long id, const char *k) { if (id < 0 || (size_t)id >= wg_map_cnt || !k) return false; return wg_map_slot(&wg_maps[id], k, false) != NULL; }\n");
        fprintf(out, "static long long map_len(long long id) { if (id < 0 || (size_t)id >= wg_map_cnt) return 0; return (long long)wg_maps[id].len; }\n");
    }
    if (n->use_json) {
        fprintf(out, "static const char *json_escape(const char *s) {\n");
        fprintf(out, "    if (!s) return \"\";\n");
        fprintf(out, "    size_t cap = strlen(s) * 2 + 16, len = 0; char *o = malloc(cap);\n");
        fprintf(out, "    for (const char *p = s; *p; p++) {\n");
        fprintf(out, "        unsigned char c = (unsigned char)*p;\n");
        fprintf(out, "        if (c == '\"' || c == '\\\\') { o[len++] = '\\\\'; o[len++] = (char)c; }\n");
        fprintf(out, "        else if (c == '\\n') { o[len++] = '\\\\'; o[len++] = 'n'; }\n");
        fprintf(out, "        else if (c == '\\r') { o[len++] = '\\\\'; o[len++] = 'r'; }\n");
        fprintf(out, "        else if (c == '\\t') { o[len++] = '\\\\'; o[len++] = 't'; }\n");
        fprintf(out, "        else o[len++] = (char)c;\n    }\n    o[len] = '\\0'; return o;\n}\n");
        fprintf(out, "static const char *json_get(const char *json, const char *key) {\n");
        fprintf(out, "    if (!json || !key) return \"\";\n");
        fprintf(out, "    size_t kl = strlen(key); char *pat = malloc(kl + 3); sprintf(pat, \"\\\"%%s\\\"\", key);\n");
        fprintf(out, "    const char *p = strstr(json, pat); free(pat); if (!p) return \"\";\n");
        fprintf(out, "    p = strchr(p + kl + 2, ':'); if (!p) return \"\"; p++;\n");
        fprintf(out, "    while (*p == ' ' || *p == '\\t' || *p == '\\r' || *p == '\\n') p++;\n");
        fprintf(out, "    if (*p == '\"') {\n");
        fprintf(out, "        p++; const char *st = p; while (*p && !(*p == '\"' && p[-1] != '\\\\')) p++;\n");
        fprintf(out, "        size_t l = (size_t)(p - st); char *o = malloc(l + 1); memcpy(o, st, l); o[l] = '\\0'; return o;\n    }\n");
        fprintf(out, "    const char *st = p; while (*p && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\\n' && *p != '\\r' && *p != '\\t') p++;\n");
        fprintf(out, "    size_t l = (size_t)(p - st); char *o = malloc(l + 1); memcpy(o, st, l); o[l] = '\\0'; return o;\n}\n");
    }
    if (n->use_str_len) {
        fprintf(out, "static long long str_len(const char *s) { return s ? (long long)strlen(s) : 0; }\n");
    }
    if (n->use_str_ops) {
        fprintf(out, "static bool str_starts_with(const char *s, const char *p) { if (!s || !p) return false; size_t pl = strlen(p); return strncmp(s, p, pl) == 0; }\n");
        fprintf(out, "static bool str_ends_with(const char *s, const char *suf) { if (!s || !suf) return false; size_t sl = strlen(s), xl = strlen(suf); return sl >= xl && strcmp(s + sl - xl, suf) == 0; }\n");
        fprintf(out, "static const char *str_trim(const char *s) {\n");
        fprintf(out, "    if (!s) return \"\";\n");
        fprintf(out, "    while (*s == ' ' || *s == '\\t' || *s == '\\r' || *s == '\\n') s++;\n");
        fprintf(out, "    size_t l = strlen(s);\n");
        fprintf(out, "    while (l > 0 && (s[l-1] == ' ' || s[l-1] == '\\t' || s[l-1] == '\\r' || s[l-1] == '\\n')) l--;\n");
        fprintf(out, "    char *o = malloc(l + 1); memcpy(o, s, l); o[l] = '\\0'; return o;\n}\n");
        fprintf(out, "static const char *str_replace(const char *s, const char *from, const char *to) {\n");
        fprintf(out, "    if (!s || !from || !to || !*from) return s ? s : \"\";\n");
        fprintf(out, "    size_t fl = strlen(from), tl = strlen(to), cap = strlen(s) + 32, len = 0;\n");
        fprintf(out, "    char *o = malloc(cap); const char *p = s;\n");
        fprintf(out, "    while (*p) {\n");
        fprintf(out, "        const char *hit = strstr(p, from);\n");
        fprintf(out, "        size_t chunk = hit ? (size_t)(hit - p) : strlen(p);\n");
        fprintf(out, "        if (len + chunk + tl + 1 > cap) { while (len + chunk + tl + 1 > cap) cap *= 2; o = realloc(o, cap); }\n");
        fprintf(out, "        memcpy(o + len, p, chunk); len += chunk;\n");
        fprintf(out, "        if (!hit) break;\n");
        fprintf(out, "        memcpy(o + len, to, tl); len += tl; p = hit + fl;\n");
        fprintf(out, "    }\n    o[len] = '\\0'; return o;\n}\n");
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

static void emit_expr(FILE *out, const Expr *e, const Program *prog) {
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
        case EXPR_FIELD:
            emit_expr(out, e->left, prog);
            fprintf(out, ".%s", e->text);
            break;
        case EXPR_INDEX:
            emit_expr(out, e->left, prog);
            fputs(".data[(size_t)(", out);
            emit_expr(out, e->right, prog);
            fputs(")]", out);
            break;
        case EXPR_ARRAY: {
            char tb[64], eb[64];
            if (e->argc == 0) {
                fputs("{0}", out);
                break;
            }
            Type el = ty_elem(e->ty);
            const char *tag = elem_tag(el, tb, sizeof(tb), prog);
            const char *ect = c_type(el, eb, sizeof(eb), prog);
            fprintf(out, "wg_from_%s(%zu, (%s%s[]){", tag, e->argc, el.kind == TY_STR ? "" : "const ", ect);
            for (size_t i = 0; i < e->argc; i++) {
                if (i > 0) fputs(", ", out);
                emit_expr(out, e->args[i], prog);
            }
            fputs("})", out);
            break;
        }
        case EXPR_STRUCT_LIT: {
            fprintf(out, "(wg_st_%s){", e->text);
            for (size_t i = 0; i < e->field_count; i++) {
                if (i > 0) fputs(", ", out);
                fprintf(out, ".%s = ", e->fields[i].name);
                emit_expr(out, e->fields[i].expr, prog);
            }
            fputc('}', out);
            break;
        }
        case EXPR_ENUM_LIT:
            fprintf(out, "WG_E_%s_%s", e->text, e->right->text);
            break;
        case EXPR_UNARY:
            fprintf(out, "(%s(", op_str(e->op));
            emit_expr(out, e->left, prog);
            fputs("))", out);
            break;
        case EXPR_BINARY:
            if ((e->op == TOK_EQ || e->op == TOK_NE) && e->left->ty.kind == TY_STR && e->right->ty.kind == TY_STR) {
                fputs("(strcmp(", out);
                emit_expr(out, e->left, prog);
                fputs(", ", out);
                emit_expr(out, e->right, prog);
                fprintf(out, ") %s 0)", e->op == TOK_EQ ? "==" : "!=");
            } else if (e->op == TOK_PLUS && e->left->ty.kind == TY_STR && e->right->ty.kind == TY_STR) {
                fputs("wg_str_cat(", out);
                emit_expr(out, e->left, prog);
                fputs(", ", out);
                emit_expr(out, e->right, prog);
                fputc(')', out);
            } else {
                fputc('(', out);
                emit_expr(out, e->left, prog);
                fprintf(out, " %s ", op_str(e->op));
                emit_expr(out, e->right, prog);
                fputc(')', out);
            }
            break;
        case EXPR_CALL:
            if (strcmp(e->text, "print") == 0) {
                TypeKind at = e->args[0]->ty.kind;
                if (at == TY_I64) {
                    fputs("printf(\"%lld\\n\", (long long)(", out);
                    emit_expr(out, e->args[0], prog);
                    fputs("))", out);
                } else if (at == TY_F64) {
                    fputs("printf(\"%g\\n\", (double)(", out);
                    emit_expr(out, e->args[0], prog);
                    fputs("))", out);
                } else if (at == TY_BOOL) {
                    fputs("printf(\"%s\\n\", (", out);
                    emit_expr(out, e->args[0], prog);
                    fputs(") ? \"true\" : \"false\")", out);
                } else {
                    fputs("printf(\"%s\\n\", ", out);
                    emit_expr(out, e->args[0], prog);
                    fputc(')', out);
                }
                break;
            }
            if (strcmp(e->text, "len") == 0) {
                if (e->args[0]->ty.kind == TY_STR) {
                    fputs("((long long)strlen(", out);
                    emit_expr(out, e->args[0], prog);
                    fputs("))", out);
                } else {
                    fputs("((long long)(", out);
                    emit_expr(out, e->args[0], prog);
                    fputs(".len))", out);
                }
                break;
            }
            if (strcmp(e->text, "push") == 0) {
                char tb[64];
                const char *tag = elem_tag(ty_elem(e->args[0]->ty), tb, sizeof(tb), prog);
                fprintf(out, "wg_push_%s(&(", tag);
                emit_expr(out, e->args[0], prog);
                fputs("), ", out);
                emit_expr(out, e->args[1], prog);
                fputc(')', out);
                break;
            }
            if (strcmp(e->text, "assert") == 0) {
                fputs("wg_assert(", out);
                emit_expr(out, e->args[0], prog);
                fputs(", ", out);
                emit_expr(out, e->args[1], prog);
                fputc(')', out);
                break;
            }
            if (strcmp(e->text, "str_split") == 0) {
                fputs("wg_str_split(", out);
                emit_expr(out, e->args[0], prog);
                fputs(", ", out);
                emit_expr(out, e->args[1], prog);
                fputc(')', out);
                break;
            }
            if (find_builtin(e->text)) fprintf(out, "%s(", e->text);
            else fprintf(out, "wg_fn_%s(", e->text);
            for (size_t i = 0; i < e->argc; i++) {
                if (i > 0) fputs(", ", out);
                emit_expr(out, e->args[i], prog);
            }
            fputc(')', out);
            break;
    }
}

static void emit_block(FILE *out, const Block *b, int indent, bool is_main, const Program *prog);

static void emit_stmt(FILE *out, const Stmt *s, int indent, bool is_main, const Program *prog) {
    char tb[64];
    emit_indent(out, indent);
    switch (s->kind) {
        case STMT_LET:
            if (s->resolved_ty.kind == TY_STR) {
                fprintf(out, "const char *const wg_v_%s = ", s->name);
            } else {
                fprintf(out, "const %s wg_v_%s = ", c_type(s->resolved_ty, tb, sizeof(tb), prog), s->name);
            }
            emit_expr(out, s->expr, prog);
            fputs(";\n", out);
            break;
        case STMT_VAR:
            fprintf(out, "%s wg_v_%s = ", c_type(s->resolved_ty, tb, sizeof(tb), prog), s->name);
            emit_expr(out, s->expr, prog);
            fputs(";\n", out);
            break;
        case STMT_ASSIGN:
            emit_expr(out, s->target, prog);
            fputs(" = ", out);
            emit_expr(out, s->expr, prog);
            fputs(";\n", out);
            break;
        case STMT_IF:
            fputs("if (", out);
            emit_expr(out, s->expr, prog);
            fputs(") {\n", out);
            emit_block(out, &s->then_blk, indent + 1, is_main, prog);
            emit_indent(out, indent);
            if (s->else_if) {
                const Stmt *ei = s->else_if;
                fputs("} else if (", out);
                emit_expr(out, ei->expr, prog);
                fputs(") {\n", out);
                emit_block(out, &ei->then_blk, indent + 1, is_main, prog);
                const Stmt *cur = ei;
                while (cur->else_if) {
                    cur = cur->else_if;
                    emit_indent(out, indent);
                    fputs("} else if (", out);
                    emit_expr(out, cur->expr, prog);
                    fputs(") {\n", out);
                    emit_block(out, &cur->then_blk, indent + 1, is_main, prog);
                }
                if (cur->has_else) {
                    emit_indent(out, indent);
                    fputs("} else {\n", out);
                    emit_block(out, &cur->else_blk, indent + 1, is_main, prog);
                }
                emit_indent(out, indent);
                fputs("}\n", out);
            } else if (s->has_else) {
                fputs("} else {\n", out);
                emit_block(out, &s->else_blk, indent + 1, is_main, prog);
                emit_indent(out, indent);
                fputs("}\n", out);
            } else {
                fputs("}\n", out);
            }
            break;
        case STMT_WHILE:
            fputs("while (", out);
            emit_expr(out, s->expr, prog);
            fputs(") {\n", out);
            emit_block(out, &s->then_blk, indent + 1, is_main, prog);
            emit_indent(out, indent);
            fputs("}\n", out);
            break;
        case STMT_FOR_RANGE:
            fprintf(out, "for (long long wg_v_%s = (", s->name);
            emit_expr(out, s->expr, prog);
            fprintf(out, "), wg_end_%d = (", s->temp_id);
            emit_expr(out, s->expr2, prog);
            fprintf(out, "); wg_v_%s < wg_end_%d; wg_v_%s++) {\n", s->name, s->temp_id, s->name);
            emit_block(out, &s->then_blk, indent + 1, is_main, prog);
            emit_indent(out, indent);
            fputs("}\n", out);
            break;
        case STMT_FOR_EACH: {
            char ab[64], eb[64];
            fputs("{\n", out);
            emit_indent(out, indent + 1);
            fprintf(out, "%s wg_it_%d = (", c_type(s->expr->ty, ab, sizeof(ab), prog), s->temp_id);
            emit_expr(out, s->expr, prog);
            fputs(");\n", out);
            emit_indent(out, indent + 1);
            fprintf(out, "for (size_t wg_idx_%d = 0; wg_idx_%d < wg_it_%d.len; wg_idx_%d++) {\n",
                    s->temp_id, s->temp_id, s->temp_id, s->temp_id);
            emit_indent(out, indent + 2);
            if (s->resolved_ty.kind == TY_STR) {
                fprintf(out, "const char *const wg_v_%s = wg_it_%d.data[wg_idx_%d];\n",
                        s->name, s->temp_id, s->temp_id);
            } else {
                fprintf(out, "const %s wg_v_%s = wg_it_%d.data[wg_idx_%d];\n",
                        c_type(s->resolved_ty, eb, sizeof(eb), prog), s->name, s->temp_id, s->temp_id);
            }
            emit_block(out, &s->then_blk, indent + 2, is_main, prog);
            emit_indent(out, indent + 1);
            fputs("}\n", out);
            emit_indent(out, indent);
            fputs("}\n", out);
            break;
        }
        case STMT_MATCH: {
            char tb2[64];
            fputs("{\n", out);
            emit_indent(out, indent + 1);
            fprintf(out, "%s wg_m_%d = (", c_type(s->expr->ty, tb2, sizeof(tb2), prog), s->temp_id);
            emit_expr(out, s->expr, prog);
            fputs(");\n", out);
            emit_indent(out, indent + 1);
            fprintf(out, "switch (wg_m_%d) {\n", s->temp_id);
            for (size_t i = 0; i < s->arm_count; i++) {
                const MatchArm *arm = &s->arms[i];
                emit_indent(out, indent + 2);
                if (arm->is_wildcard) fputs("default: {\n", out);
                else fprintf(out, "case WG_E_%s_%s: {\n", arm->enum_name, arm->variant_name);
                emit_block(out, &arm->body, indent + 3, is_main, prog);
                emit_indent(out, indent + 3);
                fputs("break;\n", out);
                emit_indent(out, indent + 2);
                fputs("}\n", out);
            }
            emit_indent(out, indent + 1);
            fputs("}\n", out);
            emit_indent(out, indent);
            fputs("}\n", out);
            break;
        }
        case STMT_RETURN:
            if (s->expr) {
                fputs(is_main ? "return (int)(" : "return ", out);
                emit_expr(out, s->expr, prog);
                fputs(is_main ? ");\n" : ";\n", out);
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
            emit_expr(out, s->expr, prog);
            fputs(";\n", out);
            break;
    }
}

static void emit_block(FILE *out, const Block *b, int indent, bool is_main, const Program *prog) {
    for (size_t i = 0; i < b->len; i++) emit_stmt(out, b->stmts[i], indent, is_main, prog);
}

static void emit_program(const Program *prog, FILE *out, const RuntimeNeeds *needs, bool is_test) {
    emit_runtime(out, needs);

    /* Enum typedefs */
    for (size_t i = 0; i < prog->enum_len; i++) {
        const EnumDecl *ed = prog->enums[i];
        fputs("typedef enum {\n", out);
        for (size_t v = 0; v < ed->variant_count; v++) {
            fprintf(out, "    WG_E_%s_%s = %zu,\n", ed->name, ed->variants[v], v);
        }
        fprintf(out, "} wg_en_%s;\n\n", ed->name);
    }

    /* Struct typedefs */
    for (size_t i = 0; i < prog->struct_len; i++) {
        const StructDecl *sd = prog->structs[i];
        fputs("typedef struct {\n", out);
        for (size_t f = 0; f < sd->field_count; f++) {
            char tb[64];
            fprintf(out, "    %s %s;\n", c_type(sd->fields[f].ty_ref.resolved, tb, sizeof(tb), prog), sd->fields[f].name);
        }
        fprintf(out, "} wg_st_%s;\n\n", sd->name);
    }

    /* Dynamic array typedefs & helpers */
    for (size_t i = 0; i < prog->arr_len; i++) {
        char tb[64], eb[64];
        Type el = prog->arr_types[i];
        const char *tag = elem_tag(el, tb, sizeof(tb), prog);
        const char *ect = c_type(el, eb, sizeof(eb), prog);
        fprintf(out, "typedef struct { %s *data; size_t len, cap; } wg_arr_%s;\n", ect, tag);
        fprintf(out, "static inline wg_arr_%s wg_from_%s(size_t n, %s%s *items) {\n", tag, tag, el.kind == TY_STR ? "" : "const ", ect);
        fprintf(out, "    wg_arr_%s a = {0};\n", tag);
        fprintf(out, "    if (n > 0) { a.cap = n; a.len = n; a.data = malloc(n * sizeof(*a.data)); memcpy(a.data, items, n * sizeof(*a.data)); }\n");
        fprintf(out, "    return a;\n}\n");
        fprintf(out, "static inline void wg_push_%s(wg_arr_%s *a, %s v) {\n", tag, tag, ect);
        fprintf(out, "    if (a->len == a->cap) { a->cap = a->cap ? a->cap * 2 : 8; a->data = realloc(a->data, a->cap * sizeof(*a->data)); }\n");
        fprintf(out, "    a->data[a->len++] = v;\n}\n\n");
    }

    if (needs->use_str_split) {
        fprintf(out, "static wg_arr_str wg_str_split(const char *s, const char *sep) {\n");
        fprintf(out, "    wg_arr_str a = {0};\n");
        fprintf(out, "    if (!s) return a;\n");
        fprintf(out, "    if (!sep || !*sep) { wg_push_str(&a, strdup(s)); return a; }\n");
        fprintf(out, "    size_t sl = strlen(sep); const char *p = s;\n");
        fprintf(out, "    for (;;) {\n");
        fprintf(out, "        const char *hit = strstr(p, sep);\n");
        fprintf(out, "        size_t len = hit ? (size_t)(hit - p) : strlen(p);\n");
        fprintf(out, "        char *part = malloc(len + 1); memcpy(part, p, len); part[len] = '\\0';\n");
        fprintf(out, "        wg_push_str(&a, part);\n");
        fprintf(out, "        if (!hit) break;\n");
        fprintf(out, "        p = hit + sl;\n");
        fprintf(out, "    }\n    return a;\n}\n\n");
    }

    /* Forward declarations */
    for (size_t i = 0; i < prog->fn_len; i++) {
        const FnDecl *fn = prog->fns[i];
        if (strcmp(fn->name, "main") == 0) continue;
        char rb[64];
        fprintf(out, "static %s wg_fn_%s(", c_type(fn->ret_ty, rb, sizeof(rb), prog), fn->name);
        if (fn->param_count == 0) fputs("void", out);
        for (size_t p = 0; p < fn->param_count; p++) {
            char pb[64];
            if (p > 0) fputs(", ", out);
            fprintf(out, "%s wg_v_%s", c_type(fn->params[p].ty_ref.resolved, pb, sizeof(pb), prog), fn->params[p].name);
        }
        fputs(");\n", out);
    }
    if (prog->fn_len > 1) fputc('\n', out);

    /* Function definitions */
    for (size_t i = 0; i < prog->fn_len; i++) {
        const FnDecl *fn = prog->fns[i];
        bool is_main = (strcmp(fn->name, "main") == 0);
        if (is_main && is_test) continue;
        if (is_main) {
            fputs("int main(int argc, char **argv) {\n", out);
            if (needs->use_args) fputs("    wg_argc = argc; wg_argv = argv;\n", out);
            else fputs("    (void)argc; (void)argv;\n", out);
            emit_block(out, &fn->body, 1, true, prog);
            fputs("    return 0;\n}\n\n", out);
        } else {
            char rb[64];
            fprintf(out, "static %s wg_fn_%s(", c_type(fn->ret_ty, rb, sizeof(rb), prog), fn->name);
            if (fn->param_count == 0) fputs("void", out);
            for (size_t p = 0; p < fn->param_count; p++) {
                char pb[64];
                if (p > 0) fputs(", ", out);
                fprintf(out, "%s wg_v_%s", c_type(fn->params[p].ty_ref.resolved, pb, sizeof(pb), prog), fn->params[p].name);
            }
            fputs(") {\n", out);
            emit_block(out, &fn->body, 1, false, prog);
            fputs("}\n\n", out);
        }
    }

    if (is_test) {
        size_t tcount = 0;
        fputs("int main(void) {\n", out);
        for (size_t i = 0; i < prog->fn_len; i++) {
            const FnDecl *fn = prog->fns[i];
            if (strncmp(fn->name, "test_", 5) == 0 && fn->param_count == 0) {
                fprintf(out, "    wg_fn_%s();\n", fn->name);
                fprintf(out, "    printf(\"[PASS] %s\\n\");\n", fn->name);
                tcount++;
            }
        }
        fprintf(out, "    printf(\"%zu/%zu tests passed!\\n\");\n", tcount, tcount);
        fputs("    return 0;\n}\n\n", out);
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
    for (size_t i = 0; i < e->field_count; i++) {
        free(e->fields[i].name);
        free_expr(e->fields[i].expr);
    }
    free(e->fields);
    free(e);
}

static void free_block(Block *b);

static void free_stmt(Stmt *s) {
    if (!s) return;
    free(s->name);
    free(s->decl_ty_ref.type_name);
    free_expr(s->target);
    free_expr(s->expr);
    free_expr(s->expr2);
    free_block(&s->then_blk);
    free_stmt(s->else_if);
    free_block(&s->else_blk);
    for (size_t i = 0; i < s->arm_count; i++) {
        free(s->arms[i].enum_name);
        free(s->arms[i].variant_name);
        free_block(&s->arms[i].body);
    }
    free(s->arms);
    free(s);
}

static void free_block(Block *b) {
    for (size_t i = 0; i < b->len; i++) free_stmt(b->stmts[i]);
    free(b->stmts);
}

static void free_program(Program *p) {
    for (size_t i = 0; i < p->struct_len; i++) {
        StructDecl *sd = p->structs[i];
        free(sd->name);
        free(sd->path);
        for (size_t f = 0; f < sd->field_count; f++) {
            free(sd->fields[f].name);
            free(sd->fields[f].ty_ref.type_name);
        }
        free(sd->fields);
        free(sd);
    }
    free(p->structs);
    for (size_t i = 0; i < p->enum_len; i++) {
        EnumDecl *ed = p->enums[i];
        free(ed->name);
        free(ed->path);
        for (size_t v = 0; v < ed->variant_count; v++) free(ed->variants[v]);
        free(ed->variants);
        free(ed);
    }
    free(p->enums);
    for (size_t i = 0; i < p->fn_len; i++) {
        FnDecl *fn = p->fns[i];
        free(fn->name);
        free(fn->path);
        free(fn->ret_ref.type_name);
        for (size_t j = 0; j < fn->param_count; j++) {
            free(fn->params[j].name);
            free(fn->params[j].ty_ref.type_name);
        }
        free(fn->params);
        free_block(&fn->body);
        free(fn);
    }
    free(p->fns);
    for (size_t i = 0; i < p->loaded_len; i++) free(p->loaded_paths[i]);
    free(p->loaded_paths);
    free(p->arr_types);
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

static char *read_wang_toml_entry(void) {
    FILE *f = fopen("wang.toml", "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return NULL; }
    char *txt = xmalloc((size_t)sz + 1);
    size_t nr = fread(txt, 1, (size_t)sz, f);
    txt[nr] = '\0';
    fclose(f);
    char *save = NULL;
    char *entry = NULL;
    for (char *ln = strtok_r(txt, "\n", &save); ln; ln = strtok_r(NULL, "\n", &save)) {
        while (*ln == ' ' || *ln == '\t') ln++;
        if (strncmp(ln, "entry", 5) == 0) {
            char *eq = strchr(ln, '=');
            if (!eq) continue;
            char *q1 = strchr(eq + 1, '"');
            if (!q1) continue;
            char *q2 = strchr(q1 + 1, '"');
            if (!q2) continue;
            entry = xstrndup(q1 + 1, (size_t)(q2 - q1 - 1));
            break;
        }
    }
    free(txt);
    return entry;
}

static char *format_wang(const char *src) {
    size_t cap = strlen(src) + 256, len = 0;
    char *out = xmalloc(cap);
    int indent = 0;
    const char *p = src;
    while (*p) {
        const char *ls = p;
        while (*p && *p != '\n') p++;
        const char *le = p;
        if (*p == '\n') p++;
        while (ls < le && (*ls == ' ' || *ls == '\t' || *ls == '\r')) ls++;
        while (le > ls && (le[-1] == ' ' || le[-1] == '\t' || le[-1] == '\r')) le--;
        size_t ll = (size_t)(le - ls);
        if (ll == 0) {
            if (len + 2 > cap) { cap *= 2; out = xrealloc(out, cap); }
            out[len++] = '\n';
            continue;
        }
        int cur_ind = indent;
        if (ls[0] == '}' && cur_ind > 0) cur_ind--;
        size_t pad = (size_t)cur_ind * 4;
        if (len + pad + ll + 2 > cap) { while (len + pad + ll + 2 > cap) cap *= 2; out = xrealloc(out, cap); }
        memset(out + len, ' ', pad);
        len += pad;
        memcpy(out + len, ls, ll);
        len += ll;
        out[len++] = '\n';

        bool in_str = false;
        for (size_t i = 0; i < ll; i++) {
            char c = ls[i];
            if (!in_str && c == '/' && i + 1 < ll && ls[i + 1] == '/') break;
            if (in_str && c == '\\' && i + 1 < ll) { i++; continue; }
            if (c == '"') { in_str = !in_str; continue; }
            if (in_str) continue;
            if (c == '{') indent++;
            else if (c == '}' && indent > 0) indent--;
        }
    }
    out[len] = '\0';
    return out;
}

static int cmd_init(const char *dir) {
    char p_src[1024], p_tests[1024], p_toml[1024], p_main[1024], p_test[1024];
    if (strcmp(dir, ".") != 0) mkdir(dir, 0755);
    snprintf(p_src, sizeof(p_src), "%s/src", dir);
    snprintf(p_tests, sizeof(p_tests), "%s/tests", dir);
    mkdir(p_src, 0755);
    mkdir(p_tests, 0755);
    snprintf(p_toml, sizeof(p_toml), "%s/wang.toml", dir);
    snprintf(p_main, sizeof(p_main), "%s/src/main.wg", dir);
    snprintf(p_test, sizeof(p_test), "%s/tests/main_test.wg", dir);

    FILE *f = fopen(p_toml, "w");
    if (!f) { perror(p_toml); return 1; }
    fprintf(f, "[package]\nname = \"app\"\nversion = \"0.1.0\"\nentry = \"src/main.wg\"\n");
    fclose(f);

    f = fopen(p_main, "w");
    if (!f) { perror(p_main); return 1; }
    fprintf(f, "fn greet(name: str) -> str {\n    return \"Hello, \" + name + \"!\"\n}\n\nfn main() {\n    print(greet(\"Wang\"))\n}\n");
    fclose(f);

    f = fopen(p_test, "w");
    if (!f) { perror(p_test); return 1; }
    fprintf(f, "import \"../src/main.wg\"\n\nfn test_greet() {\n    assert(greet(\"Wang\") == \"Hello, Wang!\", \"greet mismatch\")\n}\n");
    fclose(f);

    printf("Initialized Wang project in %s\n", dir);
    return 0;
}

static int cmd_fmt(int argc, char **argv) {
    bool check_only = false, to_stdout = false;
    const char *path = NULL;
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--check") == 0) check_only = true;
        else if (strcmp(argv[i], "--stdout") == 0) to_stdout = true;
        else if (!path) path = argv[i];
    }
    char *toml_entry = NULL;
    if (!path) {
        toml_entry = read_wang_toml_entry();
        path = toml_entry;
    }
    if (!path) { fprintf(stderr, "error: missing file for fmt\n"); return 1; }
    char *src = read_file(path);
    if (!src) { free(toml_entry); return 1; }
    char *formatted = format_wang(src);
    bool same = (strcmp(src, formatted) == 0);
    free(src);
    if (to_stdout) {
        fputs(formatted, stdout);
        free(formatted);
        free(toml_entry);
        return 0;
    }
    if (check_only) {
        free(formatted);
        if (!same) {
            fprintf(stderr, "fmt: %s needs formatting\n", path);
            free(toml_entry);
            return 1;
        }
        free(toml_entry);
        return 0;
    }
    if (!same) {
        FILE *f = fopen(path, "w");
        if (!f) { perror(path); free(formatted); free(toml_entry); return 1; }
        fputs(formatted, f);
        fclose(f);
    }
    free(formatted);
    printf("Formatted: %s\n", path);
    free(toml_entry);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        printf("wangc v%s - Wang (.wg) general-purpose -> C99 compiler\n\n", WANG_VERSION);
        printf("Usage:\n");
        printf("  wangc init [dir]                     Scaffold wang.toml, src/main.wg, tests/main_test.wg\n");
        printf("  wangc doctor                         Check local toolchain\n");
        printf("  wangc fmt [--check|--stdout] [file]  Format Wang source code\n");
        printf("  wangc check [file.wg]                Lex, parse, resolve imports & type-check\n");
        printf("  wangc emit-c [file.wg]               Emit standalone C99\n");
        printf("  wangc build [file.wg] -o <out>       Compile to native binary\n");
        printf("  wangc run [file.wg] [args...]        Compile and run immediately\n");
        printf("  wangc test [file.wg]                 Run all fn test_*() functions\n");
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
    if (strcmp(cmd, "init") == 0) {
        return cmd_init(argc >= 3 ? argv[2] : ".");
    }

    char *toml_entry = NULL;
    if (strcmp(cmd, "fmt") == 0) {
        return cmd_fmt(argc, argv);
    }

    const char *input = NULL;
    int arg_start = 3;
    if (argc >= 3 && argv[2][0] != '-') {
        input = argv[2];
    } else {
        toml_entry = read_wang_toml_entry();
        if (toml_entry) {
            input = toml_entry;
            arg_start = 2;
        }
    }
    if (!input) {
        fprintf(stderr, "error: missing input .wg file (and no wang.toml entry found)\n");
        free(toml_entry);
        return 1;
    }

    Program prog;
    memset(&prog, 0, sizeof(prog));

    if (!load_module(input, &prog)) {
        free_program(&prog);
        free(toml_entry);
        return 1;
    }

    bool is_test = (strcmp(cmd, "test") == 0);
    RuntimeNeeds needs;
    if (!check_program(&prog, input, &needs, is_test)) {
        free_program(&prog);
        free(toml_entry);
        return 1;
    }

    if (strcmp(cmd, "check") == 0) {
        printf("OK: %s\n", input);
        free_program(&prog);
        free(toml_entry);
        return 0;
    }
    if (strcmp(cmd, "emit-c") == 0) {
        emit_program(&prog, stdout, &needs, false);
        free_program(&prog);
        free(toml_entry);
        return 0;
    }
    if (strcmp(cmd, "build") == 0 || strcmp(cmd, "run") == 0 || is_test) {
        bool is_run = (strcmp(cmd, "run") == 0) || is_test;
        char out_tmp[] = "/tmp/wang_bin_XXXXXX";
        const char *out_bin = "a.out";
        if (is_run) {
            int bfd = mkstemp(out_tmp);
            if (bfd < 0) { perror("mkstemp"); free_program(&prog); free(toml_entry); return 1; }
            close(bfd);
            out_bin = out_tmp;
        } else {
            for (int i = arg_start; i < argc - 1; i++) {
                if (strcmp(argv[i], "-o") == 0) out_bin = argv[i + 1];
            }
        }

        char tmp_c[] = "/tmp/wang_src_XXXXXX.c";
        int cfd = mkstemps(tmp_c, 2);
        if (cfd < 0) {
            perror("mkstemps");
            if (is_run) remove(out_tmp);
            free_program(&prog);
            free(toml_entry);
            return 1;
        }
        FILE *f = fdopen(cfd, "w");
        if (!f) {
            close(cfd);
            remove(tmp_c);
            if (is_run) remove(out_tmp);
            free_program(&prog);
            free(toml_entry);
            return 1;
        }
        emit_program(&prog, f, &needs, is_test);
        fclose(f);
        free_program(&prog);
        free(toml_entry);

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
            int extra = is_test ? 0 : (argc - arg_start);
            if (extra < 0) extra = 0;
            char **r_argv = xmalloc((size_t)(extra + 2) * sizeof(char *));
            r_argv[0] = (char *)out_bin;
            for (int i = 0; i < extra; i++) r_argv[i + 1] = argv[arg_start + i];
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
    free(toml_entry);
    fprintf(stderr, "error: unknown command '%s'\n", cmd);
    return 1;
}
