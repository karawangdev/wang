#include "wangc.h"

static const BuiltinSig g_builtins[] = {
    { "print",           1, { TY_UNKNOWN }, TY_VOID, true },
    { "eprint",          1, { TY_UNKNOWN }, TY_VOID, true },
    { "embed_file",      1, { TY_STR }, TY_STR, true },
    { "read_line",       0, { 0 }, TY_STR, false },
    { "sleep_ms",        1, { TY_I64 }, TY_VOID, false },
    { "proc_status",     1, { TY_ARRAY }, TY_I64, false },
    { "fs_temp_path",    1, { TY_STR }, TY_STR, false },
    { "embed_bytes",     1, { TY_STR }, TY_ARRAY, true },
    { "assert",          2, { TY_BOOL, TY_STR }, TY_VOID, false },
    { "len",             1, { TY_UNKNOWN }, TY_I64,  true },
    { "push",            2, { TY_UNKNOWN, TY_UNKNOWN }, TY_VOID, true },
    { "pop",             1, { TY_UNKNOWN }, TY_UNKNOWN, true },
    { "str_split",       2, { TY_STR, TY_STR }, TY_ARRAY, false },
    { "str_join",        2, { TY_ARRAY, TY_STR }, TY_STR, false },
    { "fs_read_lines",   1, { TY_STR }, TY_ARRAY, false },
    { "fs_write_lines",  2, { TY_STR, TY_ARRAY }, TY_BOOL, false },
    { "print_num",       1, { TY_I64 }, TY_VOID, false },
    { "args_count",      0, { 0 }, TY_I64, false },
    { "arg",             1, { TY_I64 }, TY_STR, false },
    { "arg_has",         1, { TY_STR }, TY_BOOL, false },
    { "arg_val",         2, { TY_STR, TY_STR }, TY_STR, false },
    { "args_pos",        0, { 0 }, TY_ARRAY, false },
    { "is_tty_stdout",   0, { 0 }, TY_BOOL, false },
    { "is_tty_stdin",    0, { 0 }, TY_BOOL, false },
    { "read_all_stdin",  0, { 0 }, TY_STR, false },
    { "sort_str",        1, { TY_ARRAY }, TY_ARRAY, false },
    { "sort_i64",        1, { TY_ARRAY }, TY_ARRAY, false },
    { "path_join",       2, { TY_STR, TY_STR }, TY_STR, false },
    { "path_dir",        1, { TY_STR }, TY_STR, false },
    { "path_base",       1, { TY_STR }, TY_STR, false },
    { "path_ext",        1, { TY_STR }, TY_STR, false },
    { "fs_cwd",          0, { 0 }, TY_STR, false },
    { "fs_size",         1, { TY_STR }, TY_I64, false },
    { "fs_read_bytes",   1, { TY_STR }, TY_ARRAY, false },
    { "fs_write_bytes",  2, { TY_STR, TY_ARRAY }, TY_BOOL, false },
    { "fs_home",         0, { 0 }, TY_STR, false },
    { "env_set",         2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "term_width",      0, { 0 }, TY_I64, false },
    { "glob_match",      2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "env_get",         1, { TY_STR }, TY_STR, false },
    { "fs_exists",       1, { TY_STR }, TY_BOOL, false },
    { "fs_is_dir",       1, { TY_STR }, TY_BOOL, false },
    { "fs_read",         1, { TY_STR }, TY_STR, false },
    { "fs_write",        2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "fs_append",       2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "fs_mkdir",        1, { TY_STR }, TY_BOOL, false },
    { "fs_remove",       1, { TY_STR }, TY_BOOL, false },
    { "str_sub",         3, { TY_STR, TY_I64, TY_I64 }, TY_STR, false },
    { "i64_to_str",      1, { TY_I64 }, TY_STR, false },
    { "f64_to_str",      1, { TY_F64 }, TY_STR, false },
    { "str_to_i64",      1, { TY_STR }, TY_I64, false },
    { "str_to_f64",      1, { TY_STR }, TY_F64, false },
    { "str_is_i64",      1, { TY_STR }, TY_BOOL, false },
    { "str_is_f64",      1, { TY_STR }, TY_BOOL, false },
    { "time_ms",         0, { 0 }, TY_I64, false },
    { "os_exit",         1, { TY_I64 }, TY_VOID, false },
    { "proc_run",        1, { TY_STR }, TY_STR, false },
    { "proc_exec",       1, { TY_ARRAY }, TY_STR, false },
    { "proc_last_code",  0, { 0 }, TY_I64, false },
    { "map_new",         0, { 0 }, TY_I64, false },
    { "map_set_str",     3, { TY_I64, TY_STR, TY_STR }, TY_VOID, false },
    { "map_get_str",     2, { TY_I64, TY_STR }, TY_STR, false },
    { "map_set_i64",     3, { TY_I64, TY_STR, TY_I64 }, TY_VOID, false },
    { "map_get_i64",     2, { TY_I64, TY_STR }, TY_I64, false },
    { "map_get_or",      3, { TY_I64, TY_STR, TY_I64 }, TY_I64, false },
    { "map_inc",         2, { TY_I64, TY_STR }, TY_I64, false },
    { "map_has",         2, { TY_I64, TY_STR }, TY_BOOL, false },
    { "map_del",         2, { TY_I64, TY_STR }, TY_BOOL, false },
    { "map_len",         1, { TY_I64 }, TY_I64, false },
    { "map_keys",        1, { TY_I64 }, TY_ARRAY, false },
    { "json_escape",     1, { TY_STR }, TY_STR, false },
    { "json_quote",      1, { TY_STR }, TY_STR, false },
    { "json_get",        2, { TY_STR, TY_STR }, TY_STR, false },
    { "str_repeat",      2, { TY_STR, TY_I64 }, TY_STR, false },
    { "str_pad_left",    2, { TY_STR, TY_I64 }, TY_STR, false },
    { "str_pad_right",   2, { TY_STR, TY_I64 }, TY_STR, false },
    { "str_contains",    2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_len",         1, { TY_STR }, TY_I64, false },
    { "str_byte",        2, { TY_STR, TY_I64 }, TY_I64, false },
    { "str_starts_with", 2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_ends_with",   2, { TY_STR, TY_STR }, TY_BOOL, false },
    { "str_trim",        1, { TY_STR }, TY_STR, false },
    { "str_replace",     3, { TY_STR, TY_STR, TY_STR }, TY_STR, false },
    { "str_upper",       1, { TY_STR }, TY_STR, false },
    { "str_lower",       1, { TY_STR }, TY_STR, false },
    { "str_index_of",    2, { TY_STR, TY_STR }, TY_I64, false },
    { "fs_count_lines",  1, { TY_STR }, TY_I64, false },
    { "fs_find_dir",     1, { TY_STR }, TY_I64, false },
    { "fs_find_files",   1, { TY_STR }, TY_ARRAY, false },
    { "wgrep_file",      2, { TY_STR, TY_STR }, TY_I64, false },
    { "wgrep_dir",       2, { TY_STR, TY_STR }, TY_I64, false },
    { "wgrep_auto",      2, { TY_STR, TY_STR }, TY_I64, false },
};
static const size_t g_builtin_count = sizeof(g_builtins) / sizeof(g_builtins[0]);

const BuiltinSig *find_builtin(const char *name) {
    for (size_t i = 0; i < g_builtin_count; i++) {
        if (strcmp(g_builtins[i].name, name) == 0) return &g_builtins[i];
    }
    return NULL;
}

static void mark_builtin_need(RuntimeNeeds *n, const char *name) {
    if (strcmp(name, "args_count") == 0 || strcmp(name, "arg") == 0 ||
        strcmp(name, "arg_has") == 0 || strcmp(name, "arg_val") == 0) n->use_args = true;
    else if (strcmp(name, "args_pos") == 0) { n->use_args = true; n->use_args_pos = true; }
    else if (strcmp(name, "is_tty_stdout") == 0 || strcmp(name, "is_tty_stdin") == 0) n->use_tty = true;
    else if (strcmp(name, "read_all_stdin") == 0) n->use_read_all_stdin = true;
    else if (strcmp(name, "sort_str") == 0) n->use_sort_str = true;
    else if (strcmp(name, "sort_i64") == 0) n->use_sort_i64 = true;
    else if (strcmp(name, "path_join") == 0 || strcmp(name, "path_dir") == 0 ||
             strcmp(name, "path_base") == 0 || strcmp(name, "path_ext") == 0 ||
             strcmp(name, "fs_cwd") == 0) n->use_path_ops = true;
    else if (strcmp(name, "fs_size") == 0) n->use_fs = true;
    else if (strcmp(name, "fs_read_bytes") == 0 || strcmp(name, "fs_write_bytes") == 0) n->use_fs_bytes = true;
    else if (strcmp(name, "fs_home") == 0 || strcmp(name, "env_set") == 0) n->use_env_set = true;
    else if (strcmp(name, "term_width") == 0) n->use_term_width = true;
    else if (strcmp(name, "glob_match") == 0) n->use_glob = true;
    else if (strcmp(name, "print_num") == 0) n->use_print_num = true;
    else if (strcmp(name, "env_get") == 0) n->use_env = true;
    else if (strcmp(name, "fs_exists") == 0 || strcmp(name, "fs_is_dir") == 0) n->use_fs = true;
    else if (strcmp(name, "fs_read") == 0) n->use_fs_read = true;
    else if (strcmp(name, "fs_write") == 0 || strcmp(name, "fs_append") == 0) n->use_fs_io = true;
    else if (strcmp(name, "fs_mkdir") == 0 || strcmp(name, "fs_remove") == 0) { n->use_fs_ops = true; n->use_fs = true; }
    else if (strcmp(name, "i64_to_str") == 0 || strcmp(name, "f64_to_str") == 0 || strcmp(name, "str_sub") == 0) n->use_conv = true;
    else if (strcmp(name, "str_to_i64") == 0 || strcmp(name, "str_to_f64") == 0 ||
             strcmp(name, "str_is_i64") == 0 || strcmp(name, "str_is_f64") == 0) n->use_parse = true;
    else if (strcmp(name, "time_ms") == 0) n->use_time = true;
    else if (strcmp(name, "read_line") == 0) n->use_read_line = true;
    else if (strcmp(name, "sleep_ms") == 0) n->use_sleep = true;
    else if (strcmp(name, "proc_status") == 0) { n->use_proc_status = true; n->use_proc_exec = true; }
    else if (strcmp(name, "fs_temp_path") == 0) n->use_temp_path = true;
    else if (strcmp(name, "os_exit") == 0 || strcmp(name, "proc_run") == 0) n->use_os = true;
    else if (strcmp(name, "proc_exec") == 0 || strcmp(name, "proc_last_code") == 0) n->use_proc_exec = true;
    else if (strcmp(name, "map_keys") == 0) { n->use_map = true; n->use_map_keys = true; }
    else if (strcmp(name, "map_del") == 0) { n->use_map = true; n->use_map_del = true; }
    else if (strncmp(name, "map_", 4) == 0) n->use_map = true;
    else if (strcmp(name, "json_escape") == 0 || strcmp(name, "json_quote") == 0 || strcmp(name, "json_get") == 0) n->use_json = true;
    else if (strcmp(name, "str_repeat") == 0 || strcmp(name, "str_pad_left") == 0 || strcmp(name, "str_pad_right") == 0) n->use_str_fmt = true;
    else if (strcmp(name, "str_contains") == 0) n->use_str_contains = true;
    else if (strcmp(name, "str_len") == 0 || strcmp(name, "str_byte") == 0) n->use_str_len = true;
    else if (strcmp(name, "str_starts_with") == 0 || strcmp(name, "str_ends_with") == 0 ||
             strcmp(name, "str_trim") == 0 || strcmp(name, "str_replace") == 0) n->use_str_ops = true;
    else if (strcmp(name, "str_upper") == 0 || strcmp(name, "str_lower") == 0 || strcmp(name, "str_index_of") == 0) n->use_str_case = true;
    else if (strcmp(name, "str_split") == 0) n->use_str_split = true;
    else if (strcmp(name, "str_join") == 0) n->use_str_join = true;
    else if (strcmp(name, "fs_read_lines") == 0) { n->use_fs_read_lines = true; n->use_fs_read = true; }
    else if (strcmp(name, "fs_write_lines") == 0) { n->use_fs_write_lines = true; }
    else if (strcmp(name, "assert") == 0) n->use_assert = true;
    else if (strcmp(name, "fs_count_lines") == 0) n->use_count_lines = true;
    else if (strcmp(name, "fs_find_dir") == 0) { n->use_find_dir = true; n->use_fs = true; }
    else if (strcmp(name, "fs_find_files") == 0) { n->use_find_files = true; n->use_fs = true; }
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
    int defer_depth;
    FnDecl *cur_fn;
    bool had_error;
} Checker;

static void c_error(Checker *c, const char *code, int line, int col, const char *msg) {
    diag_emit(code, c->path, line, col, msg);
    c->had_error = true;
}

static Type resolve_type_ref(Checker *c, TypeRef *r, int line, int col) {
    if (!r->type_name) return ty_prim(TY_UNKNOWN);
    Type base;
    if (strcmp(r->type_name, "i64") == 0 || strcmp(r->type_name, "int") == 0 || strcmp(r->type_name, "map") == 0) base = ty_prim(TY_I64);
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

static bool infer_ret_from_expr(const FnDecl *fn, const Expr *e, Type *out) {
    if (!e) return false;
    switch (e->kind) {
        case EXPR_INT: *out = ty_prim(TY_I64); return true;
        case EXPR_FLOAT: *out = ty_prim(TY_F64); return true;
        case EXPR_BOOL: *out = ty_prim(TY_BOOL); return true;
        case EXPR_STR: *out = ty_prim(TY_STR); return true;
        case EXPR_VAR:
            for (size_t i = 0; i < fn->param_count; i++) {
                if (strcmp(fn->params[i].name, e->text) == 0) {
                    *out = fn->params[i].ty_ref.resolved;
                    return true;
                }
            }
            return false;
        case EXPR_BINARY: {
            if (e->op == TOK_PLUS) {
                Type lt;
                if (infer_ret_from_expr(fn, e->left, &lt) && lt.kind == TY_STR) {
                    *out = ty_prim(TY_STR);
                    return true;
                }
            }
            if (e->op == TOK_EQ || e->op == TOK_NE || e->op == TOK_LT ||
                e->op == TOK_LE || e->op == TOK_GT || e->op == TOK_GE ||
                e->op == TOK_AND || e->op == TOK_OR) {
                *out = ty_prim(TY_BOOL);
                return true;
            }
            Type lt, rt;
            bool ok_l = infer_ret_from_expr(fn, e->left, &lt);
            bool ok_r = infer_ret_from_expr(fn, e->right, &rt);
            if ((ok_l && lt.kind == TY_F64) || (ok_r && rt.kind == TY_F64)) {
                *out = ty_prim(TY_F64);
                return true;
            }
            *out = ty_prim(TY_I64);
            return true;
        }
        case EXPR_FSTR:
            *out = ty_prim(TY_STR);
            return true;
        case EXPR_CALL: {
            const BuiltinSig *b = find_builtin(e->text);
            if (b && !b->is_poly) {
                if (b->ret == TY_ARRAY && (strcmp(e->text, "str_split") == 0 ||
                                           strcmp(e->text, "fs_find_files") == 0 ||
                                           strcmp(e->text, "fs_read_lines") == 0 ||
                                           strcmp(e->text, "map_keys") == 0)) {
                    *out = ty_array(ty_prim(TY_STR));
                    return true;
                }
                *out = ty_prim(b->ret);
                return true;
            }
            return false;
        }
        default:
            return false;
    }
}

static bool block_infer_return_ty(const FnDecl *fn, const Block *b, bool *found_any, Type *out) {
    for (size_t i = 0; i < b->len; i++) {
        const Stmt *s = b->stmts[i];
        if (s->kind == STMT_RETURN && s->expr) {
            *found_any = true;
            if (infer_ret_from_expr(fn, s->expr, out)) return true;
        } else if (s->kind == STMT_IF) {
            if (block_infer_return_ty(fn, &s->then_blk, found_any, out)) return true;
            const Stmt *cur = s;
            while (cur->else_if) {
                cur = cur->else_if;
                if (block_infer_return_ty(fn, &cur->then_blk, found_any, out)) return true;
            }
            if (cur->has_else && block_infer_return_ty(fn, &cur->else_blk, found_any, out)) return true;
        } else if (s->kind == STMT_WHILE || s->kind == STMT_FOR_RANGE || s->kind == STMT_FOR_EACH) {
            if (block_infer_return_ty(fn, &s->then_blk, found_any, out)) return true;
        } else if (s->kind == STMT_MATCH) {
            for (size_t a = 0; a < s->arm_count; a++) {
                if (block_infer_return_ty(fn, &s->arms[a].body, found_any, out)) return true;
            }
        }
    }
    return false;
}

static bool stmt_always_returns(const Program *prog, const Stmt *s);
static Type check_expr(Checker *c, Expr *e);
static void check_stmt(Checker *c, Stmt *s);
static void check_block(Checker *c, Block *b);

static void check_match_arms(Checker *c, Type st, MatchArm *arms, size_t arm_count,
                             int line, int col, bool is_expr, Type *out_ty) {
    bool has_wild = false;
    size_t vcount = (st.kind == TY_ENUM) ? c->prog->enums[st.id]->variant_count : 0;
    bool *covered = (vcount > 0) ? xcalloc(vcount, sizeof(bool)) : NULL;
    Type res_ty = ty_prim(TY_UNKNOWN);

    for (size_t i = 0; i < arm_count; i++) {
        MatchArm *arm = &arms[i];
        if (arm->is_wildcard) {
            has_wild = true;
            if (is_expr) {
                Type at = check_expr(c, arm->expr);
                if (at.kind == TY_VOID) {
                    c_error(c, "W0301", arm->expr->line, arm->expr->col, "match expression arm cannot be void");
                } else if (res_ty.kind == TY_UNKNOWN) {
                    res_ty = at;
                } else if (!ty_compat(res_ty, at)) {
                    c_error(c, "W0301", arm->expr->line, arm->expr->col, "match expression arms must have the same type");
                }
            } else {
                check_block(c, &arm->body);
            }
            continue;
        }
        if (st.kind == TY_ENUM) {
            const EnumDecl *en = c->prog->enums[st.id];
            if (arm->enum_name[0] == '\0') {
                free(arm->enum_name);
                arm->enum_name = xstrdup(en->name);
            }
            if (strcmp(arm->enum_name, en->name) != 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "match arm expects enum '%s', got '%s'", en->name, arm->enum_name);
                c_error(c, "W0301", arm->line, arm->col, msg);
                if (is_expr) check_expr(c, arm->expr);
                else check_block(c, &arm->body);
            } else {
                int vi = find_variant_idx(en, arm->variant_name);
                if (vi < 0) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "enum '%s' has no variant '%s'", en->name, arm->variant_name);
                    c_error(c, "W0302", arm->line, arm->col, msg);
                    if (is_expr) check_expr(c, arm->expr);
                    else check_block(c, &arm->body);
                } else {
                    arm->enum_id = st.id;
                    arm->variant_idx = vi;
                    if (covered) covered[vi] = true;
                    bool has_p = (en->has_payload && en->has_payload[vi]);
                    if (has_p && !arm->bind_name) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "match pattern '%s::%s' must bind its payload (use '%s::%s(v)' or '(_)')",
                                 en->name, en->variants[vi], en->name, en->variants[vi]);
                        c_error(c, "W0303", arm->line, arm->col, msg);
                    } else if (!has_p && arm->bind_name) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "variant '%s::%s' has no payload to bind", en->name, en->variants[vi]);
                        c_error(c, "W0303", arm->line, arm->col, msg);
                    }
                    c->scope_depth++;
                    if (has_p && arm->bind_name && strcmp(arm->bind_name, "_") != 0) {
                        arm->bind_ty = en->payload_refs[vi].resolved;
                        sym_push(c, arm->bind_name, arm->bind_ty, false, arm->line, arm->col);
                    } else {
                        arm->bind_ty = ty_prim(TY_UNKNOWN);
                    }
                    if (is_expr) {
                        Type at = check_expr(c, arm->expr);
                        if (at.kind == TY_VOID) {
                            c_error(c, "W0301", arm->expr->line, arm->expr->col, "match expression arm cannot be void");
                        } else if (res_ty.kind == TY_UNKNOWN) {
                            res_ty = at;
                        } else if (!ty_compat(res_ty, at)) {
                            c_error(c, "W0301", arm->expr->line, arm->expr->col, "match expression arms must have the same type");
                        }
                    } else {
                        for (size_t k = 0; k < arm->body.len; k++) check_stmt(c, arm->body.stmts[k]);
                    }
                    scope_pop(c);
                }
            }
        } else {
            if (is_expr) check_expr(c, arm->expr);
            else check_block(c, &arm->body);
        }
    }
    if (st.kind == TY_ENUM && !has_wild && covered) {
        const EnumDecl *en = c->prog->enums[st.id];
        for (size_t v = 0; v < vcount; v++) {
            if (!covered[v]) {
                char msg[256];
                snprintf(msg, sizeof(msg), "non-exhaustive match on '%s': missing variant '%s::%s'",
                         en->name, en->name, en->variants[v]);
                c_error(c, "W0305", line, col, msg);
            }
        }
    }
    free(covered);
    if (out_ty) *out_ty = res_ty;
}

static bool block_always_returns(const Program *prog, const Block *b) {
    for (size_t i = 0; i < b->len; i++) {
        if (stmt_always_returns(prog, b->stmts[i])) return true;
    }
    return false;
}

static bool stmt_always_returns(const Program *prog, const Stmt *s) {
    if (s->kind == STMT_RETURN) return true;
    if (s->kind == STMT_IF) {
        if (!block_always_returns(prog, &s->then_blk)) return false;
        if (s->else_if) return stmt_always_returns(prog, s->else_if);
        if (s->has_else) return block_always_returns(prog, &s->else_blk);
        return false;
    }
    if (s->kind == STMT_MATCH) {
        if (s->arm_count == 0) return false;
        bool has_wild = false;
        size_t vcount = (s->expr && s->expr->ty.kind == TY_ENUM)
                            ? prog->enums[s->expr->ty.id]->variant_count
                            : 0;
        bool *covered = (vcount > 0) ? xcalloc(vcount, sizeof(bool)) : NULL;
        bool all_ret = true;
        for (size_t i = 0; i < s->arm_count; i++) {
            const MatchArm *arm = &s->arms[i];
            if (!block_always_returns(prog, &arm->body)) {
                all_ret = false;
                break;
            }
            if (arm->is_wildcard) has_wild = true;
            else if (covered && arm->variant_idx >= 0 && (size_t)arm->variant_idx < vcount) {
                covered[arm->variant_idx] = true;
            }
        }
        bool exhaustive = has_wild;
        if (!exhaustive && covered) {
            exhaustive = true;
            for (size_t v = 0; v < vcount; v++) {
                if (!covered[v]) { exhaustive = false; break; }
            }
        }
        free(covered);
        return all_ret && exhaustive;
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
                char mname[256];
                snprintf(mname, sizeof(mname), "%s__%s", e->text, e->right->text);
                if (find_fn(c->prog, mname)) {
                    free(e->text);
                    e->text = xstrdup(mname);
                    e->kind = EXPR_CALL;
                    return check_expr(c, e);
                }
                char msg[256];
                snprintf(msg, sizeof(msg), "unknown enum '%s'", e->text);
                c_error(c, "W0302", e->line, e->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            const EnumDecl *en = c->prog->enums[ei];
            int vi = find_variant_idx(en, e->right->text);
            if (vi < 0) {
                char mname[256];
                snprintf(mname, sizeof(mname), "%s__%s", e->text, e->right->text);
                if (find_fn(c->prog, mname)) {
                    free(e->text);
                    e->text = xstrdup(mname);
                    e->kind = EXPR_CALL;
                    return check_expr(c, e);
                }
                char msg[256];
                snprintf(msg, sizeof(msg), "enum '%s' has no variant '%s'", e->text, e->right->text);
                c_error(c, "W0302", e->right->line, e->right->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            bool expects_p = (en->has_payload && en->has_payload[vi]);
            if (expects_p && e->argc != 1) {
                char msg[256];
                snprintf(msg, sizeof(msg), "variant '%s::%s' requires a payload argument", en->name, en->variants[vi]);
                c_error(c, "W0303", e->line, e->col, msg);
            } else if (!expects_p && e->argc > 0) {
                char msg[256];
                snprintf(msg, sizeof(msg), "variant '%s::%s' takes no payload argument", en->name, en->variants[vi]);
                c_error(c, "W0303", e->line, e->col, msg);
            } else if (expects_p && e->argc == 1) {
                Type pt = check_expr(c, e->args[0]);
                Type want = en->payload_refs[vi].resolved;
                if (!ty_compat(want, pt)) {
                    char b1[64], b2[64], msg[256];
                    snprintf(msg, sizeof(msg), "variant '%s::%s' expects %s, got %s",
                             en->name, en->variants[vi],
                             type_str_buf(want, b1, sizeof(b1), c->prog),
                             type_str_buf(pt, b2, sizeof(b2), c->prog));
                    c_error(c, "W0301", e->args[0]->line, e->args[0]->col, msg);
                }
            }
            return e->ty = ty_enum(ei);
        }
        case EXPR_IF: {
            Type ct = check_expr(c, e->left);
            if (ct.kind != TY_BOOL && ct.kind != TY_UNKNOWN) {
                c_error(c, "W0301", e->left->line, e->left->col, "if expression condition must be bool");
            }
            Type tt = check_expr(c, e->right);
            Type et = check_expr(c, e->args[0]);
            if (tt.kind == TY_VOID || et.kind == TY_VOID) {
                c_error(c, "W0301", e->line, e->col, "if expression branches cannot be void");
            } else if (!ty_compat(tt, et) && !ty_compat(et, tt)) {
                c_error(c, "W0301", e->line, e->col, "if expression branches must have the same type");
            }
            if (tt.kind == TY_F64 || et.kind == TY_F64) return e->ty = ty_prim(TY_F64);
            return e->ty = tt;
        }
        case EXPR_MATCH: {
            Type st = check_expr(c, e->left);
            if (st.kind != TY_ENUM && st.kind != TY_UNKNOWN) {
                c_error(c, "W0301", e->left->line, e->left->col, "'match' subject must be an enum");
            }
            if (e->arm_count == 0) {
                c_error(c, "W0305", e->line, e->col, "match expression must have at least one arm");
            }
            Type res_ty = ty_prim(TY_UNKNOWN);
            check_match_arms(c, st, e->arms, e->arm_count, e->line, e->col, true, &res_ty);
            e->temp_id = c->prog->next_temp++;
            return e->ty = res_ty;
        }
        case EXPR_TRY: {
            if (c->defer_depth > 0) {
                c_error(c, "W0304", e->line, e->col, "cannot use '?' operator inside a 'defer' block");
            }
            Type st = check_expr(c, e->left);
            if (st.kind != TY_ENUM) {
                if (st.kind != TY_UNKNOWN) {
                    c_error(c, "W0301", e->line, e->col, "'?' operator requires a Result/Option tagged enum");
                }
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            const EnumDecl *en = c->prog->enums[st.id];
            int ok_idx = find_variant_idx(en, "Ok");
            if (ok_idx < 0) ok_idx = find_variant_idx(en, "Some");
            int err_idx = find_variant_idx(en, "Err");
            if (err_idx < 0) err_idx = find_variant_idx(en, "None");
            if (ok_idx < 0 || err_idx < 0 || !en->has_payload || !en->has_payload[ok_idx]) {
                char msg[256];
                snprintf(msg, sizeof(msg), "enum '%s' is not compatible with '?' (needs Ok(T)/Err(E) or Some(T)/None)", en->name);
                c_error(c, "W0301", e->line, e->col, msg);
                return e->ty = ty_prim(TY_UNKNOWN);
            }
            if (!c->cur_fn || strcmp(c->cur_fn->name, "main") == 0 || c->cur_fn->ret_ty.kind != TY_ENUM) {
                c_error(c, "W0301", e->line, e->col, "'?' operator requires enclosing function to return a compatible Result/Option enum");
                return e->ty = en->payload_refs[ok_idx].resolved;
            }
            const EnumDecl *ret_en = c->prog->enums[c->cur_fn->ret_ty.id];
            int ret_err_idx = find_variant_idx(ret_en, en->variants[err_idx]);
            if (ret_err_idx < 0) {
                ret_err_idx = find_variant_idx(ret_en, "Err");
                if (ret_err_idx < 0) ret_err_idx = find_variant_idx(ret_en, "None");
            }
            bool op_has_err_p = (en->has_payload && en->has_payload[err_idx]);
            bool ret_has_err_p = (ret_err_idx >= 0 && ret_en->has_payload && ret_en->has_payload[ret_err_idx]);
            if (ret_err_idx < 0 || op_has_err_p != ret_has_err_p ||
                (op_has_err_p && !ty_compat(ret_en->payload_refs[ret_err_idx].resolved, en->payload_refs[err_idx].resolved))) {
                char msg[256];
                snprintf(msg, sizeof(msg), "'?' cannot propagate '%s::%s' into return enum '%s'",
                         en->name, en->variants[err_idx], ret_en->name);
                c_error(c, "W0301", e->line, e->col, msg);
            }
            e->ok_idx = ok_idx;
            e->err_idx = err_idx;
            e->ret_err_idx = ret_err_idx;
            e->temp_id = c->prog->next_temp++;
            return e->ty = en->payload_refs[ok_idx].resolved;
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
                if (lt.kind == TY_ENUM && enum_has_payloads(c->prog->enums[lt.id])) {
                    c_error(c, "W0301", e->line, e->col, "cannot use '=='/'!=' on tagged enum with payloads (use 'match')");
                } else if (!ty_eq(lt, rt) && !(ty_is_num(lt) && ty_is_num(rt)) && lt.kind != TY_UNKNOWN && rt.kind != TY_UNKNOWN) {
                    c_error(c, "W0301", e->line, e->col, "cannot compare mismatched types");
                }
                return e->ty = ty_prim(TY_BOOL);
            }
            if (e->op == TOK_LT || e->op == TOK_LE || e->op == TOK_GT || e->op == TOK_GE) {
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
        case EXPR_FSTR:
            for (size_t i = 0; i < e->argc; i++) {
                Type pt = check_expr(c, e->args[i]);
                if (pt.kind == TY_I64 || pt.kind == TY_F64) c->needs->use_conv = true;
                if (pt.kind != TY_STR && pt.kind != TY_I64 && pt.kind != TY_F64 && pt.kind != TY_BOOL && pt.kind != TY_UNKNOWN) {
                    c_error(c, "W0301", e->args[i]->line, e->args[i]->col, "f-string supports i64, f64, bool, str");
                }
            }
            if (e->argc > 1) c->needs->use_str_cat = true;
            return e->ty = ty_prim(TY_STR);
        case EXPR_CALL: {
            if (e->text[0] == '.') {
                /* Method call desugaring: obj.method(args...) -> Type__method(obj, args...) */
                Type rt = check_expr(c, e->args[0]);
                const char *tname = NULL;
                if (rt.kind == TY_STRUCT) tname = c->prog->structs[rt.id]->name;
                else if (rt.kind == TY_ENUM) tname = c->prog->enums[rt.id]->name;
                if (!tname) {
                    if (rt.kind != TY_UNKNOWN) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "cannot call method '%s' on non-struct/enum type", e->text + 1);
                        c_error(c, "W0301", e->line, e->col, msg);
                    }
                    return e->ty = ty_prim(TY_UNKNOWN);
                }
                char mname[256];
                snprintf(mname, sizeof(mname), "%s__%s", tname, e->text + 1);
                if (!find_fn(c->prog, mname)) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "type '%s' has no method '%s'", tname, e->text + 1);
                    c_error(c, "W0302", e->line, e->col, msg);
                    return e->ty = ty_prim(TY_UNKNOWN);
                }
                free(e->text);
                e->text = xstrdup(mname);
            }
            const BuiltinSig *b = find_builtin(e->text);
            if (b) {
                mark_builtin_need(c->needs, e->text);
                if (e->argc != b->argc) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "'%s' expects %zu argument(s), got %zu", b->name, b->argc, e->argc);
                    c_error(c, "W0303", e->line, e->col, msg);
                    return e->ty = ty_prim(b->ret);
                }
                if (strcmp(e->text, "print") == 0 || strcmp(e->text, "eprint") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind == TY_VOID || at.kind == TY_STRUCT || at.kind == TY_ARRAY) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col,
                                strcmp(e->text, "eprint") == 0 ? "eprint() supports i64, f64, bool, str" : "print() supports i64, f64, bool, str");
                    }
                    return e->ty = ty_prim(TY_VOID);
                }
                if (strcmp(e->text, "embed_file") == 0) {
                    if (e->args[0]->kind != EXPR_STR) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "embed_file() requires a string literal path");
                        return e->ty = ty_prim(TY_STR);
                    }
                    /* Unquote raw token text (e.g. "foo/bar.txt") */
                    const char *raw = e->args[0]->text;
                    size_t rlen = strlen(raw);
                    char *rel = (rlen >= 2 && raw[0] == '"' && raw[rlen - 1] == '"')
                        ? xstrndup(raw + 1, rlen - 2)
                        : xstrdup(raw);
                    char full[4096];
                    if (rel[0] == '/') {
                        snprintf(full, sizeof(full), "%s", rel);
                    } else {
                        const char *slash = c->path ? strrchr(c->path, '/') : NULL;
                        if (slash) {
                            size_t dlen = (size_t)(slash - c->path);
                            snprintf(full, sizeof(full), "%.*s/%s", (int)dlen, c->path, rel);
                        } else {
                            snprintf(full, sizeof(full), "%s", rel);
                        }
                    }
                    free(rel);
                    FILE *fp = fopen(full, "rb");
                    if (!fp) {
                        char msg[512];
                        snprintf(msg, sizeof(msg), "embed_file: cannot open '%.400s'", full);
                        c_error(c, "W0202", e->args[0]->line, e->args[0]->col, msg);
                        return e->ty = ty_prim(TY_STR);
                    }
                    fseek(fp, 0, SEEK_END);
                    long sz = ftell(fp);
                    fseek(fp, 0, SEEK_SET);
                    if (sz < 0) sz = 0;
                    unsigned char *data = xmalloc((size_t)sz + 1);
                    size_t got = (sz > 0) ? fread(data, 1, (size_t)sz, fp) : 0;
                    fclose(fp);
                    /* Escape as a valid C string literal */
                    size_t cap = got * 4 + 3;
                    char *lit = xmalloc(cap);
                    size_t o = 0;
                    lit[o++] = '"';
                    for (size_t i = 0; i < got; i++) {
                        unsigned char ch = data[i];
                        if (ch == '\\') { lit[o++] = '\\'; lit[o++] = '\\'; }
                        else if (ch == '"') { lit[o++] = '\\'; lit[o++] = '"'; }
                        else if (ch == '\n') { lit[o++] = '\\'; lit[o++] = 'n'; }
                        else if (ch == '\r') { lit[o++] = '\\'; lit[o++] = 'r'; }
                        else if (ch == '\t') { lit[o++] = '\\'; lit[o++] = 't'; }
                        else if (ch < 0x20 || ch == 0x7f) {
                            o += (size_t)snprintf(lit + o, 5, "\\x%02x", ch);
                        } else {
                            lit[o++] = (char)ch;
                        }
                    }
                    lit[o++] = '"';
                    lit[o] = '\0';
                    free(data);
                    free(e->text);
                    e->kind = EXPR_STR;
                    e->text = lit;
                    return e->ty = ty_prim(TY_STR);
                }
                if (strcmp(e->text, "len") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind != TY_STR && at.kind != TY_ARRAY && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "len() requires str or array");
                    }
                    return e->ty = ty_prim(TY_I64);
                }
                if (strcmp(e->text, "embed_bytes") == 0) {
                    if (e->args[0]->kind != EXPR_STR) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "embed_bytes() requires a string literal path");
                        return e->ty = ty_array(ty_prim(TY_I64));
                    }
                    const char *raw = e->args[0]->text;
                    size_t rlen = strlen(raw);
                    char *rel = (rlen >= 2 && raw[0] == '"' && raw[rlen - 1] == '"')
                        ? xstrndup(raw + 1, rlen - 2)
                        : xstrdup(raw);
                    char full[4096];
                    if (rel[0] == '/') {
                        snprintf(full, sizeof(full), "%s", rel);
                    } else {
                        const char *slash = c->path ? strrchr(c->path, '/') : NULL;
                        if (slash) {
                            size_t dlen = (size_t)(slash - c->path);
                            snprintf(full, sizeof(full), "%.*s/%s", (int)dlen, c->path, rel);
                        } else {
                            snprintf(full, sizeof(full), "%s", rel);
                        }
                    }
                    free(rel);
                    FILE *fp = fopen(full, "rb");
                    if (!fp) {
                        char msg[512];
                        snprintf(msg, sizeof(msg), "embed_bytes: cannot open '%.400s'", full);
                        c_error(c, "W0202", e->args[0]->line, e->args[0]->col, msg);
                        return e->ty = ty_array(ty_prim(TY_I64));
                    }
                    fseek(fp, 0, SEEK_END);
                    long sz = ftell(fp);
                    fseek(fp, 0, SEEK_SET);
                    if (sz < 0) sz = 0;
                    unsigned char *data = xmalloc((size_t)sz + 1);
                    size_t got = (sz > 0) ? fread(data, 1, (size_t)sz, fp) : 0;
                    fclose(fp);
                    free(e->args[0]->text);
                    free(e->args[0]);
                    free(e->text);
                    e->text = NULL;
                    e->kind = EXPR_ARRAY;
                    e->args = got ? xrealloc(e->args, got * sizeof(Expr *)) : NULL;
                    e->argc = got;
                    for (size_t i = 0; i < got; i++) {
                        Expr *b = xcalloc(1, sizeof(Expr));
                        b->kind = EXPR_INT;
                        b->ty = ty_prim(TY_I64);
                        b->line = e->line;
                        b->col = e->col;
                        char nb[8];
                        snprintf(nb, sizeof(nb), "%u", (unsigned)data[i]);
                        b->text = xstrdup(nb);
                        e->args[i] = b;
                    }
                    free(data);
                    prog_register_arr_elem(c->prog, ty_prim(TY_I64));
                    return e->ty = ty_array(ty_prim(TY_I64));
                }
                if (strcmp(e->text, "proc_exec") == 0 || strcmp(e->text, "proc_status") == 0) {
                    bool is_st = (strcmp(e->text, "proc_status") == 0);
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind != TY_ARRAY || at.elem != TY_STR) {
                        if (at.kind != TY_UNKNOWN) c_error(c, "W0301", e->args[0]->line, e->args[0]->col,
                                                           is_st ? "proc_status() expects [str]" : "proc_exec() expects [str]");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_prim(is_st ? TY_I64 : TY_STR);
                }
                if (strcmp(e->text, "fs_find_files") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind != TY_STR && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "fs_find_files() expects str");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_array(ty_prim(TY_STR));
                }
                if (strcmp(e->text, "str_join") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    Type st = check_expr(c, e->args[1]);
                    if ((at.kind != TY_ARRAY || at.elem != TY_STR) && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "str_join() expects [str] as first argument");
                    }
                    if (st.kind != TY_STR && st.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[1]->line, e->args[1]->col, "str_join() expects str separator");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_prim(TY_STR);
                }
                if (strcmp(e->text, "fs_read_lines") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind != TY_STR && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "fs_read_lines() expects str");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_array(ty_prim(TY_STR));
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
                if (strcmp(e->text, "args_pos") == 0) {
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_array(ty_prim(TY_STR));
                }
                if (strcmp(e->text, "fs_read_bytes") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind != TY_STR && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "fs_read_bytes() expects str path");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_I64));
                    return e->ty = ty_array(ty_prim(TY_I64));
                }
                if (strcmp(e->text, "fs_write_bytes") == 0) {
                    Type pt = check_expr(c, e->args[0]);
                    Type bt = check_expr(c, e->args[1]);
                    if (pt.kind != TY_STR && pt.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "fs_write_bytes() expects str path");
                    }
                    if ((bt.kind != TY_ARRAY || bt.elem != TY_I64) && bt.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[1]->line, e->args[1]->col, "fs_write_bytes() expects [i64] bytes");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_I64));
                    return e->ty = ty_prim(TY_BOOL);
                }
                if (strcmp(e->text, "sort_str") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if ((at.kind != TY_ARRAY || at.elem != TY_STR) && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "sort_str() expects [str]");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_array(ty_prim(TY_STR));
                }
                if (strcmp(e->text, "sort_i64") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if ((at.kind != TY_ARRAY || at.elem != TY_I64) && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "sort_i64() expects [i64]");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_I64));
                    return e->ty = ty_array(ty_prim(TY_I64));
                }
                if (strcmp(e->text, "map_keys") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind != TY_I64 && at.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "map_keys() expects i64 map id");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_array(ty_prim(TY_STR));
                }
                if (strcmp(e->text, "fs_write_lines") == 0) {
                    Type pt = check_expr(c, e->args[0]);
                    Type lt = check_expr(c, e->args[1]);
                    if (pt.kind != TY_STR && pt.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "fs_write_lines() expects str path");
                    }
                    if ((lt.kind != TY_ARRAY || lt.elem != TY_STR) && lt.kind != TY_UNKNOWN) {
                        c_error(c, "W0301", e->args[1]->line, e->args[1]->col, "fs_write_lines() expects [str] lines");
                    }
                    prog_register_arr_elem(c->prog, ty_prim(TY_STR));
                    return e->ty = ty_prim(TY_BOOL);
                }
                if (strcmp(e->text, "pop") == 0) {
                    Type at = check_expr(c, e->args[0]);
                    if (at.kind != TY_ARRAY) {
                        if (at.kind != TY_UNKNOWN) c_error(c, "W0301", e->args[0]->line, e->args[0]->col, "pop() requires an array");
                        return e->ty = ty_prim(TY_UNKNOWN);
                    }
                    if (!base_is_mut(c, e->args[0])) {
                        c_error(c, "W0304", e->args[0]->line, e->args[0]->col, "cannot pop() from immutable array (declare with 'var')");
                    }
                    Type el = ty_elem(at);
                    prog_register_arr_elem(c->prog, el);
                    return e->ty = el;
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
            check_match_arms(c, st, s->arms, s->arm_count, s->line, s->col, false, NULL);
            s->temp_id = c->prog->next_temp++;
            break;
        }
        case STMT_RETURN: {
            if (c->defer_depth > 0) {
                c_error(c, "W0304", s->line, s->col, "cannot use 'return' inside a 'defer' block");
                if (s->expr) check_expr(c, s->expr);
                break;
            }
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
        case STMT_DEFER: {
            int saved_loop = c->loop_depth;
            c->loop_depth = 0;
            c->defer_depth++;
            check_block(c, &s->then_blk);
            c->defer_depth--;
            c->loop_depth = saved_loop;
            break;
        }
        case STMT_BREAK:
        case STMT_CONTINUE:
            if (c->loop_depth == 0) {
                c_error(c, "W0304", s->line, s->col,
                        c->defer_depth > 0
                            ? (s->kind == STMT_BREAK ? "cannot 'break' out of a 'defer' block" : "cannot 'continue' out of a 'defer' block")
                            : (s->kind == STMT_BREAK ? "'break' used outside loop" : "'continue' used outside loop"));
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

bool check_program(Program *prog, const char *root_path, RuntimeNeeds *needs, bool is_test) {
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

    /* Resolve enum payload types */
    for (size_t i = 0; i < prog->enum_len; i++) {
        EnumDecl *ed = prog->enums[i];
        c.path = ed->path;
        for (size_t v = 0; v < ed->variant_count; v++) {
            if (ed->has_payload && ed->has_payload[v]) {
                Type pt = resolve_type_ref(&c, &ed->payload_refs[v], ed->line, ed->col);
                if (pt.kind == TY_VOID) {
                    c_error(&c, "W0301", ed->line, ed->col, "enum payload cannot have type void");
                } else if (pt.kind == TY_ARRAY) {
                    c_error(&c, "W0301", ed->line, ed->col, "enum payload cannot be a raw array (wrap it in a struct)");
                } else if (pt.kind == TY_ENUM && pt.id == (int)i) {
                    c_error(&c, "W0301", ed->line, ed->col, "recursive enum payload is not supported");
                }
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
            bool found_any = false;
            Type inferred = ty_prim(TY_I64);
            if (block_infer_return_ty(fn, &fn->body, &found_any, &inferred)) {
                fn->ret_ty = inferred;
            } else {
                fn->ret_ty = found_any ? ty_prim(TY_I64) : ty_prim(TY_VOID);
            }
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
        /* Implicit return for trailing expression, match, or if/else statement in non-void functions */
        if (strcmp(fn->name, "main") != 0 && fn->ret_ty.kind != TY_VOID && fn->body.len > 0) {
            Stmt *last = fn->body.stmts[fn->body.len - 1];
            if (last->kind == STMT_EXPR) {
                last->kind = STMT_RETURN;
            } else if (last->kind == STMT_MATCH) {
                bool all_expr = last->arm_count > 0;
                for (size_t ai = 0; ai < last->arm_count; ai++) {
                    Block *ab = &last->arms[ai].body;
                    if (ab->len == 0 || ab->stmts[ab->len - 1]->kind != STMT_EXPR) {
                        all_expr = false;
                        break;
                    }
                }
                if (all_expr) {
                    for (size_t ai = 0; ai < last->arm_count; ai++) {
                        Block *ab = &last->arms[ai].body;
                        ab->stmts[ab->len - 1]->kind = STMT_RETURN;
                    }
                }
            } else if (last->kind == STMT_IF) {
                Stmt *cur = last;
                bool ok = true;
                while (cur && cur->kind == STMT_IF) {
                    if (cur->then_blk.len == 0 || cur->then_blk.stmts[cur->then_blk.len - 1]->kind != STMT_EXPR) {
                        ok = false; break;
                    }
                    if (cur->else_if) {
                        cur = cur->else_if;
                    } else if (cur->has_else && cur->else_blk.len > 0 &&
                               cur->else_blk.stmts[cur->else_blk.len - 1]->kind == STMT_EXPR) {
                        break;
                    } else {
                        ok = false; break;
                    }
                }
                if (ok) {
                    cur = last;
                    while (cur && cur->kind == STMT_IF) {
                        cur->then_blk.stmts[cur->then_blk.len - 1]->kind = STMT_RETURN;
                        if (cur->else_if) {
                            cur = cur->else_if;
                        } else {
                            cur->else_blk.stmts[cur->else_blk.len - 1]->kind = STMT_RETURN;
                            break;
                        }
                    }
                }
            }
        }
        check_block(&c, &fn->body);
        if (strcmp(fn->name, "main") != 0 && fn->ret_ty.kind != TY_VOID) {
            if (!block_always_returns(prog, &fn->body)) {
                char rb[64], msg[256];
                snprintf(msg, sizeof(msg), "not all control paths in function '%s' return a value of type %s",
                         fn->name, type_str_buf(fn->ret_ty, rb, sizeof(rb), prog));
                c_error(&c, "W0306", fn->line, fn->col, msg);
            }
        }
    }

    free(c.syms);
    return !c.had_error;
}

