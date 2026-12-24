#ifndef WANGC_H
#define WANGC_H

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

#define WANG_VERSION "0.1.0"

/* ============================================================
 * Shared Types & AST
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

typedef enum {
    TOK_EOF = 0,
    TOK_IDENT,
    TOK_INT,
    TOK_FLOAT,
    TOK_STR,
    TOK_FSTR,
    /* keywords */
    TOK_FN,
    TOK_STRUCT,
    TOK_ENUM,
    TOK_IMPL,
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
    TOK_DEFER,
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
    TOK_PLUS_EQ,
    TOK_MINUS_EQ,
    TOK_STAR_EQ,
    TOK_SLASH_EQ,
    TOK_PERCENT_EQ,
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
    TOK_BANG,
    TOK_QUESTION,
    TOK_PIPE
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
    EXPR_FSTR,
    EXPR_VAR,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_CALL,
    EXPR_FIELD,
    EXPR_INDEX,
    EXPR_ARRAY,
    EXPR_STRUCT_LIT,
    EXPR_ENUM_LIT,
    EXPR_MATCH,
    EXPR_IF,
    EXPR_TRY
} ExprKind;

typedef struct Expr Expr;

typedef struct {
    char *name;
    Expr *expr;
} FieldInit;

typedef struct MatchArm MatchArm;

struct Expr {
    ExprKind kind;
    Type ty;
    int line, col;
    char *text;          /* literal text, var, callee, field, or struct name */
    TokenKind op;
    Expr *left;          /* unary operand, binary lhs, field/index base, match subj, try operand */
    Expr *right;         /* binary rhs, index expr */
    Expr **args;         /* call args or array literal elements */
    size_t argc;
    FieldInit *fields;   /* struct literal initializers */
    size_t field_count;
    MatchArm *arms;      /* match expression arms */
    size_t arm_count;
    int temp_id;         /* unique suffix for EXPR_MATCH / EXPR_TRY temps */
    int ok_idx;          /* EXPR_TRY: success variant index */
    int err_idx;         /* EXPR_TRY: error variant index on operand enum */
    int ret_err_idx;     /* EXPR_TRY: error variant index on enclosing fn return enum */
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
    STMT_DEFER,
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

struct MatchArm {
    bool is_wildcard;
    char *enum_name;
    char *variant_name;
    char *bind_name;
    Type bind_ty;
    int enum_id;
    int variant_idx;
    Block body;
    Expr *expr;
    int line, col;
};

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
    bool *has_payload;
    TypeRef *payload_refs;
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

typedef struct {
    bool use_args;
    bool use_print_num;
    bool use_env;
    bool use_fs;
    bool use_fs_io;
    bool use_fs_ops;
    bool use_fs_read;
    bool use_conv;
    bool use_parse;
    bool use_time;
    bool use_os;
    bool use_proc_exec;
    bool use_map;
    bool use_map_del;
    bool use_map_keys;
    bool use_json;
    bool use_str_contains;
    bool use_str_len;
    bool use_str_ops;
    bool use_str_case;
    bool use_str_cat;
    bool use_str_split;
    bool use_str_join;
    bool use_fs_read_lines;
    bool use_fs_write_lines;
    bool use_assert;
    bool use_count_lines;
    bool use_find_dir;
    bool use_find_files;
    bool use_grep;
    bool use_pthread;
    bool use_read_line;
    bool use_sleep;
    bool use_proc_status;
    bool use_temp_path;
    bool use_tty;
    bool use_read_all_stdin;
    bool use_args_pos;
    bool use_sort_str;
    bool use_sort_i64;
    bool use_path_ops;
    bool use_glob;
    bool use_fs_bytes;
    bool use_env_set;
    bool use_term_width;
    bool use_str_fmt;
} RuntimeNeeds;

typedef struct {
    const char *name;
    size_t argc;
    TypeKind args[4];
    TypeKind ret;
    bool is_poly;
} BuiltinSig;

/* util.c */
void *xmalloc(size_t sz);
void *xcalloc(size_t n, size_t sz);
void *xrealloc(void *ptr, size_t sz);
char *xstrndup(const char *s, size_t n);
char *xstrdup(const char *s);
char *read_file(const char *path);
char *dir_of(const char *path);
char *join_path(const char *dir, const char *rel);
char *unquote_str(const char *quoted);
Type ty_prim(TypeKind k);
Type ty_struct(int id);
Type ty_enum(int id);
Type ty_array(Type elem);
Type ty_elem(Type arr);
bool ty_is_num(Type t);
bool ty_eq(Type a, Type b);
bool ty_compat(Type expected, Type actual);
void diag_set_json(bool enabled);
bool diag_is_json(void);
void diag_emit(const char *code, const char *path, int line, int col, const char *msg);
void diag_flush_json(const char *path, bool ok);
void diag_clear(void);
void diag_write_lsp_array(FILE *out);
void write_json_str(FILE *out, const char *s);

/* lexer.c */
bool lex_source(const char *src, const char *path, TokenVec *out);
void tokvec_free(TokenVec *v);

/* parser.c */
void block_push(Block *b, Stmt *s);
void prog_register_arr_elem(Program *p, Type elem);
int find_struct_idx(const Program *p, const char *name);
int find_enum_idx(const Program *p, const char *name);
int find_variant_idx(const EnumDecl *en, const char *name);
bool enum_has_payloads(const EnumDecl *ed);
FnDecl *find_fn(const Program *p, const char *name);
const char *type_str_buf(Type t, char *buf, size_t bsz, const Program *p);
bool load_module(const char *path, Program *prog);
void free_program(Program *p);

/* checker.c */
const BuiltinSig *find_builtin(const char *name);
bool check_program(Program *prog, const char *root_path, RuntimeNeeds *needs, bool is_test);

/* codegen.c */
void emit_program(const Program *prog, FILE *out, const RuntimeNeeds *needs, bool is_test, bool test_json, const char *source_path);

/* lsp.c */
int run_lsp_server(void);

#endif /* WANGC_H */
