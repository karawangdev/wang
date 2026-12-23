#include "wangc.h"

void block_push(Block *b, Stmt *s) {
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

void prog_register_arr_elem(Program *p, Type elem) {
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

int find_struct_idx(const Program *p, const char *name) {
    for (size_t i = 0; i < p->struct_len; i++) {
        if (strcmp(p->structs[i]->name, name) == 0) return (int)i;
    }
    return -1;
}

int find_enum_idx(const Program *p, const char *name) {
    for (size_t i = 0; i < p->enum_len; i++) {
        if (strcmp(p->enums[i]->name, name) == 0) return (int)i;
    }
    return -1;
}

int find_variant_idx(const EnumDecl *en, const char *name) {
    for (size_t i = 0; i < en->variant_count; i++) {
        if (strcmp(en->variants[i], name) == 0) return (int)i;
    }
    return -1;
}

bool enum_has_payloads(const EnumDecl *ed) {
    if (!ed || !ed->has_payload) return false;
    for (size_t i = 0; i < ed->variant_count; i++) {
        if (ed->has_payload[i]) return true;
    }
    return false;
}

FnDecl *find_fn(const Program *p, const char *name) {
    for (size_t i = 0; i < p->fn_len; i++) {
        if (strcmp(p->fns[i]->name, name) == 0) return p->fns[i];
    }
    return NULL;
}

const char *type_str_buf(Type t, char *buf, size_t bsz, const Program *p) {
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


typedef struct {
    const TokenVec *toks;
    const char *path;
    size_t pos;
    bool allow_struct_lit;
    bool had_error;
    bool panic_mode;
    int err_count;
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
    p->had_error = true;
    if (!p->panic_mode && p->err_count < 16) {
        char buf[512];
        snprintf(buf, sizeof(buf), "%s (found '%s')", msg, t->kind == TOK_EOF ? "EOF" : t->text);
        diag_emit("W0201", p->path, t->line, t->col, buf);
        p->err_count++;
        p->panic_mode = true;
    }
}

static void p_sync_stmt(Parser *p) {
    if (p_peek(p)->kind != TOK_EOF && p_peek(p)->kind != TOK_RBRACE) p_next(p);
    while (p_peek(p)->kind != TOK_EOF) {
        TokenKind k = p_peek(p)->kind;
        if (k == TOK_SEMI) { p_next(p); break; }
        if (k == TOK_LET || k == TOK_VAR || k == TOK_IF || k == TOK_WHILE ||
            k == TOK_FOR || k == TOK_MATCH || k == TOK_RETURN || k == TOK_BREAK ||
            k == TOK_CONTINUE || k == TOK_RBRACE || k == TOK_FN ||
            k == TOK_STRUCT || k == TOK_ENUM) {
            break;
        }
        p_next(p);
    }
    p->panic_mode = false;
}

static void p_sync_toplevel(Parser *p) {
    if (p_peek(p)->kind != TOK_EOF) p_next(p);
    while (p_peek(p)->kind != TOK_EOF) {
        TokenKind k = p_peek(p)->kind;
        if (k == TOK_IMPORT || k == TOK_STRUCT || k == TOK_ENUM || k == TOK_FN) break;
        p_next(p);
    }
    p->panic_mode = false;
}

static Expr *clone_expr(const Expr *e) {
    if (!e) return NULL;
    Expr *c = new_expr(e->kind, e->line, e->col);
    c->ty = e->ty;
    c->text = e->text ? xstrdup(e->text) : NULL;
    c->op = e->op;
    c->left = clone_expr(e->left);
    c->right = clone_expr(e->right);
    if (e->argc > 0) {
        c->args = xmalloc(e->argc * sizeof(Expr *));
        c->argc = e->argc;
        for (size_t i = 0; i < e->argc; i++) c->args[i] = clone_expr(e->args[i]);
    }
    if (e->field_count > 0) {
        c->fields = xmalloc(e->field_count * sizeof(FieldInit));
        c->field_count = e->field_count;
        for (size_t i = 0; i < e->field_count; i++) {
            c->fields[i].name = xstrdup(e->fields[i].name);
            c->fields[i].expr = clone_expr(e->fields[i].expr);
        }
    }
    return c;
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
    while (!p->panic_mode) {
        if (p_match(p, TOK_DOT)) {
            const Token *fn = p_peek(p);
            if (fn->kind != TOK_IDENT) {
                p_error(p, fn, "expected field name after '.'");
                return base;
            }
            p_next(p);
            if (p_match(p, TOK_LPAREN)) {
                /* Method call: obj.method(a, b) -> EXPR_CALL with text=".method", args[0]=obj */
                Expr *mc = new_expr(EXPR_CALL, fn->line, fn->col);
                size_t mlen = strlen(fn->text);
                mc->text = xmalloc(mlen + 2);
                mc->text[0] = '.';
                memcpy(mc->text + 1, fn->text, mlen + 1);
                size_t cap = 4;
                mc->args = xmalloc(cap * sizeof(Expr *));
                mc->args[mc->argc++] = base;
                bool prev = p->allow_struct_lit;
                p->allow_struct_lit = true;
                while (!p->panic_mode && p_peek(p)->kind != TOK_RPAREN && p_peek(p)->kind != TOK_EOF) {
                    Expr *arg = parse_expr(p, 0);
                    if (mc->argc == cap) { cap *= 2; mc->args = xrealloc(mc->args, cap * sizeof(Expr *)); }
                    mc->args[mc->argc++] = arg;
                    if (!p_match(p, TOK_COMMA)) break;
                }
                p->allow_struct_lit = prev;
                p_expect(p, TOK_RPAREN, "expected ')' after method arguments");
                base = mc;
            } else {
                Expr *fe = new_expr(EXPR_FIELD, fn->line, fn->col);
                fe->text = xstrdup(fn->text);
                fe->left = base;
                base = fe;
            }
        } else if (p_match(p, TOK_LBRACKET)) {
            bool prev = p->allow_struct_lit;
            p->allow_struct_lit = true;
            if (p_match(p, TOK_DOTDOT)) {
                Expr *end = parse_expr(p, 0);
                p->allow_struct_lit = prev;
                p_expect(p, TOK_RBRACKET, "expected ']' after slice");
                Expr *zero = new_expr(EXPR_INT, base->line, base->col);
                zero->text = xstrdup("0");
                zero->ty = ty_prim(TY_I64);
                Expr *sl = new_expr(EXPR_CALL, base->line, base->col);
                sl->text = xstrdup("str_sub");
                sl->args = xmalloc(3 * sizeof(Expr *));
                sl->args[0] = base;
                sl->args[1] = zero;
                sl->args[2] = end;
                sl->argc = 3;
                base = sl;
            } else {
                Expr *idx = parse_expr(p, 0);
                if (p_match(p, TOK_DOTDOT)) {
                    Expr *end = NULL;
                    if (p_peek(p)->kind == TOK_RBRACKET) {
                        end = new_expr(EXPR_INT, base->line, base->col);
                        end->text = xstrdup("9223372036854775807");
                        end->ty = ty_prim(TY_I64);
                    } else {
                        end = parse_expr(p, 0);
                    }
                    p->allow_struct_lit = prev;
                    p_expect(p, TOK_RBRACKET, "expected ']' after slice");
                    Expr *sl = new_expr(EXPR_CALL, base->line, base->col);
                    sl->text = xstrdup("str_sub");
                    sl->args = xmalloc(3 * sizeof(Expr *));
                    sl->args[0] = base;
                    sl->args[1] = idx;
                    sl->args[2] = end;
                    sl->argc = 3;
                    base = sl;
                } else {
                    p->allow_struct_lit = prev;
                    p_expect(p, TOK_RBRACKET, "expected ']' after index");
                    Expr *ie = new_expr(EXPR_INDEX, base->line, base->col);
                    ie->left = base;
                    ie->right = idx;
                    base = ie;
                }
            }
        } else if (p_match(p, TOK_QUESTION)) {
            Expr *te = new_expr(EXPR_TRY, p_peek(p)->line, p_peek(p)->col);
            te->left = base;
            base = te;
        } else {
            break;
        }
    }
    return base;
}

static Expr *parse_fstr(Parser *p, const Token *t) {
    Expr *e = new_expr(EXPR_FSTR, t->line, t->col);
    e->ty = ty_prim(TY_STR);
    const char *raw = t->text;
    size_t rlen = strlen(raw);
    if (rlen < 3) return e;
    const char *s = raw + 2;
    size_t n = rlen - 3;
    size_t cap = 0, i = 0;

    size_t lcap = n + 4, llen = 0;
    char *lbuf = xmalloc(lcap);
    lbuf[llen++] = '"';

    while (i < n && !p->had_error) {
        if (s[i] == '{' && i + 1 < n && s[i + 1] == '{') {
            if (llen + 2 >= lcap) { lcap *= 2; lbuf = xrealloc(lbuf, lcap); }
            lbuf[llen++] = '{'; i += 2; continue;
        }
        if (s[i] == '}' && i + 1 < n && s[i + 1] == '}') {
            if (llen + 2 >= lcap) { lcap *= 2; lbuf = xrealloc(lbuf, lcap); }
            lbuf[llen++] = '}'; i += 2; continue;
        }
        if (s[i] == '{') {
            if (llen > 1) {
                lbuf[llen++] = '"'; lbuf[llen] = '\0';
                Expr *lit = new_expr(EXPR_STR, t->line, t->col);
                lit->text = xstrdup(lbuf);
                lit->ty = ty_prim(TY_STR);
                if (e->argc == cap) { cap = cap ? cap * 2 : 4; e->args = xrealloc(e->args, cap * sizeof(Expr *)); }
                e->args[e->argc++] = lit;
                llen = 1;
            }
            size_t es = i + 1;
            int depth = 1;
            bool in_q = false;
            i++;
            while (i < n && depth > 0) {
                if (in_q) {
                    if (s[i] == '\\' && i + 1 < n) { i += 2; continue; }
                    if (s[i] == '"') in_q = false;
                } else {
                    if (s[i] == '"') in_q = true;
                    else if (s[i] == '{') depth++;
                    else if (s[i] == '}') depth--;
                }
                if (depth > 0) i++;
            }
            if (depth != 0) {
                p_error(p, t, "unterminated '{' in f-string");
                break;
            }
            size_t elen = i - es;
            i++; /* skip '}' */
            if (elen == 0) {
                p_error(p, t, "empty '{}' interpolation in f-string");
                break;
            }
            char *esrc = xstrndup(s + es, elen);
            TokenVec etoks;
            if (!lex_source(esrc, p->path, &etoks)) {
                free(esrc);
                p->had_error = true;
                break;
            }
            free(esrc);
            Parser sp = { &etoks, p->path, 0, true, false, false, 0 };
            Expr *sub = parse_expr(&sp, 0);
            if (!sp.had_error && p_peek(&sp)->kind != TOK_EOF) {
                p_error(&sp, p_peek(&sp), "unexpected token inside f-string interpolation");
            }
            tokvec_free(&etoks);
            if (sp.had_error) { p->had_error = true; break; }
            if (e->argc == cap) { cap = cap ? cap * 2 : 4; e->args = xrealloc(e->args, cap * sizeof(Expr *)); }
            e->args[e->argc++] = sub;
            continue;
        }
        if (s[i] == '}') {
            p_error(p, t, "unmatched '}' in f-string (escape as '}}')");
            break;
        }
        if (llen + 2 >= lcap) { lcap *= 2; lbuf = xrealloc(lbuf, lcap); }
        lbuf[llen++] = s[i++];
    }
    if (!p->had_error && llen > 1) {
        lbuf[llen++] = '"'; lbuf[llen] = '\0';
        Expr *lit = new_expr(EXPR_STR, t->line, t->col);
        lit->text = xstrdup(lbuf);
        lit->ty = ty_prim(TY_STR);
        if (e->argc == cap) { cap = cap ? cap * 2 : 4; e->args = xrealloc(e->args, cap * sizeof(Expr *)); }
        e->args[e->argc++] = lit;
    }
    free(lbuf);
    return e;
}

static Expr *parse_expr(Parser *p, int min_prec);

static bool parse_match_pattern(Parser *p, MatchArm *arm) {
    memset(arm, 0, sizeof(*arm));
    arm->enum_id = -1;
    arm->variant_idx = -1;
    const Token *pt = p_peek(p);
    arm->line = pt->line;
    arm->col = pt->col;
    if (pt->kind == TOK_IDENT && strcmp(pt->text, "_") == 0) {
        p_next(p);
        arm->is_wildcard = true;
        return true;
    }
    if (pt->kind == TOK_DOT) {
        p_next(p);
        arm->enum_name = xstrdup("");
    } else {
        if (pt->kind != TOK_IDENT) {
            p_error(p, pt, "expected enum pattern 'Enum::Variant', '.Variant', or '_'");
            return false;
        }
        p_next(p);
        arm->enum_name = xstrdup(pt->text);
        p_expect(p, TOK_DCOLON, "expected '::' in match enum pattern");
    }
    const Token *vn = p_peek(p);
    if (vn->kind != TOK_IDENT) {
        p_error(p, vn, "expected variant name in match pattern");
        return false;
    }
    p_next(p);
    arm->variant_name = xstrdup(vn->text);
    if (p_match(p, TOK_LPAREN)) {
        const Token *bn = p_peek(p);
        if (bn->kind != TOK_IDENT) {
            p_error(p, bn, "expected binding name in enum match pattern");
            return false;
        }
        p_next(p);
        arm->bind_name = xstrdup(bn->text);
        p_expect(p, TOK_RPAREN, "expected ')' after enum match binding");
    }
    return true;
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
    } else if (t->kind == TOK_FSTR) {
        p_next(p);
        base = parse_fstr(p, t);
    } else if (t->kind == TOK_LBRACKET) {
        p_next(p);
        base = new_expr(EXPR_ARRAY, t->line, t->col);
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = true;
        size_t cap = 0;
        while (!p->panic_mode && p_peek(p)->kind != TOK_RBRACKET && p_peek(p)->kind != TOK_EOF) {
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
    } else if (t->kind == TOK_IF) {
        p_next(p);
        base = new_expr(EXPR_IF, t->line, t->col);
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = false;
        base->left = parse_expr(p, 0);
        p->allow_struct_lit = prev;
        p_expect(p, TOK_LBRACE, "expected '{' after if expression condition");
        base->right = parse_expr(p, 0);
        p_expect(p, TOK_RBRACE, "expected '}' after if expression branch");
        p_expect(p, TOK_ELSE, "expected 'else' in if expression");
        Expr *else_e = NULL;
        if (p_peek(p)->kind == TOK_IF) {
            else_e = parse_primary(p);
        } else {
            p_expect(p, TOK_LBRACE, "expected '{' after 'else' in if expression");
            else_e = parse_expr(p, 0);
            p_expect(p, TOK_RBRACE, "expected '}' after else expression branch");
        }
        base->args = xmalloc(sizeof(Expr *));
        base->args[0] = else_e;
        base->argc = 1;
    } else if (t->kind == TOK_MATCH) {
        p_next(p);
        base = new_expr(EXPR_MATCH, t->line, t->col);
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = false;
        base->left = parse_expr(p, 0);
        p->allow_struct_lit = prev;
        p_expect(p, TOK_LBRACE, "expected '{' after match expression");
        size_t acap = 0;
        while (!p->had_error && p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_EOF) {
            if (p_match(p, TOK_COMMA) || p_match(p, TOK_SEMI)) continue;
            MatchArm arm;
            if (!parse_match_pattern(p, &arm)) {
                free(arm.enum_name);
                free(arm.variant_name);
                free(arm.bind_name);
                break;
            }
            p_expect(p, TOK_FAT_ARROW, "expected '=>' after match pattern");
            arm.expr = parse_expr(p, 0);
            p_match(p, TOK_COMMA);
            if (base->arm_count == acap) {
                acap = acap ? acap * 2 : 4;
                base->arms = xrealloc(base->arms, acap * sizeof(MatchArm));
            }
            base->arms[base->arm_count++] = arm;
        }
        p_expect(p, TOK_RBRACE, "expected '}' after match expression");
    } else if (t->kind == TOK_IDENT) {
        p_next(p);
        if (p_match(p, TOK_LPAREN)) {
            base = new_expr(EXPR_CALL, t->line, t->col);
            base->text = xstrdup(t->text);
            bool prev = p->allow_struct_lit;
            p->allow_struct_lit = true;
            size_t cap = 0;
            while (!p->panic_mode && p_peek(p)->kind != TOK_RPAREN && p_peek(p)->kind != TOK_EOF) {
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
            while (!p->panic_mode && p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_EOF) {
                const Token *fn = p_peek(p);
                if (fn->kind != TOK_IDENT) {
                    p_error(p, fn, "expected field name in struct literal");
                    break;
                }
                p_next(p);
                Expr *fv = NULL;
                if (p_match(p, TOK_COLON)) {
                    fv = parse_expr(p, 0);
                } else {
                    fv = new_expr(EXPR_VAR, fn->line, fn->col);
                    fv->text = xstrdup(fn->text);
                }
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
            if (p_match(p, TOK_LPAREN)) {
                bool prev = p->allow_struct_lit;
                p->allow_struct_lit = true;
                size_t cap = 0;
                while (!p->panic_mode && p_peek(p)->kind != TOK_RPAREN && p_peek(p)->kind != TOK_EOF) {
                    Expr *arg = parse_expr(p, 0);
                    if (base->argc == cap) { cap = cap ? cap * 2 : 4; base->args = xrealloc(base->args, cap * sizeof(Expr *)); }
                    base->args[base->argc++] = arg;
                    if (!p_match(p, TOK_COMMA)) break;
                }
                p->allow_struct_lit = prev;
                p_expect(p, TOK_RPAREN, "expected ')' after arguments");
            }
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
    while (!p->panic_mode) {
        TokenKind op = p_peek(p)->kind;
        if (op == TOK_PIPE && min_prec == 0) {
            const Token *pt = p_next(p);
            const Token *fn = p_peek(p);
            if (fn->kind != TOK_IDENT) {
                p_error(p, fn, "expected function name after '|>'");
                return lhs;
            }
            p_next(p);
            Expr *call = new_expr(EXPR_CALL, pt->line, pt->col);
            call->text = xstrdup(fn->text);
            size_t cap = 4;
            call->args = xmalloc(cap * sizeof(Expr *));
            call->args[call->argc++] = lhs;
            if (p_match(p, TOK_LPAREN)) {
                bool prev = p->allow_struct_lit;
                p->allow_struct_lit = true;
                while (!p->panic_mode && p_peek(p)->kind != TOK_RPAREN && p_peek(p)->kind != TOK_EOF) {
                    Expr *a = parse_expr(p, 0);
                    if (call->argc == cap) { cap *= 2; call->args = xrealloc(call->args, cap * sizeof(Expr *)); }
                    call->args[call->argc++] = a;
                    if (!p_match(p, TOK_COMMA)) break;
                }
                p->allow_struct_lit = prev;
                p_expect(p, TOK_RPAREN, "expected ')' after pipe call arguments");
            }
            lhs = parse_postfix(p, call);
            continue;
        }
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
    if (p_match(p, TOK_LET)) {
        Stmt *ms = new_stmt(STMT_MATCH, t->line, t->col);
        MatchArm arm;
        if (!parse_match_pattern(p, &arm)) {
            free(arm.enum_name);
            free(arm.variant_name);
            free(arm.bind_name);
            return ms;
        }
        p_expect(p, TOK_ASSIGN, "expected '=' after 'if let' pattern");
        bool prev = p->allow_struct_lit;
        p->allow_struct_lit = false;
        ms->expr = parse_expr(p, 0);
        p->allow_struct_lit = prev;
        arm.body = parse_block(p);
        MatchArm wild;
        memset(&wild, 0, sizeof(wild));
        wild.is_wildcard = true;
        wild.enum_id = -1;
        wild.variant_idx = -1;
        wild.line = t->line;
        wild.col = t->col;
        if (p_match(p, TOK_ELSE)) {
            if (p_peek(p)->kind == TOK_IF) block_push(&wild.body, parse_if(p));
            else wild.body = parse_block(p);
        }
        ms->arms = xmalloc(2 * sizeof(MatchArm));
        ms->arms[0] = arm;
        ms->arms[1] = wild;
        ms->arm_count = 2;
        return ms;
    }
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

    if (t->kind == TOK_DEFER) {
        p_next(p);
        Stmt *s = new_stmt(STMT_DEFER, t->line, t->col);
        if (p_peek(p)->kind == TOK_LBRACE) {
            s->then_blk = parse_block(p);
        } else {
            block_push(&s->then_blk, parse_stmt(p));
        }
        return s;
    }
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
            if (!parse_match_pattern(p, &arm)) {
                free(arm.enum_name);
                free(arm.variant_name);
                free(arm.bind_name);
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

    /* Expression OR assignment (var = rhs, p.x = rhs, arr[i] = rhs, +=, -=, *=, /=) */
    Expr *lhs = parse_expr(p, 0);
    TokenKind pk = p_peek(p)->kind;
    if (pk == TOK_ASSIGN) {
        p_next(p);
        Expr *rhs = parse_expr(p, 0);
        p_match(p, TOK_SEMI);
        Stmt *s = new_stmt(STMT_ASSIGN, lhs->line, lhs->col);
        s->target = lhs;
        s->expr = rhs;
        return s;
    }
    if (pk == TOK_PLUS_EQ || pk == TOK_MINUS_EQ || pk == TOK_STAR_EQ || pk == TOK_SLASH_EQ || pk == TOK_PERCENT_EQ) {
        const Token *opt = p_next(p);
        TokenKind bop = (pk == TOK_PLUS_EQ) ? TOK_PLUS :
                        (pk == TOK_MINUS_EQ) ? TOK_MINUS :
                        (pk == TOK_STAR_EQ) ? TOK_STAR :
                        (pk == TOK_SLASH_EQ) ? TOK_SLASH : TOK_PERCENT;
        Expr *rhs = parse_expr(p, 0);
        p_match(p, TOK_SEMI);
        Expr *bin = new_expr(EXPR_BINARY, opt->line, opt->col);
        bin->op = bop;
        bin->left = clone_expr(lhs);
        bin->right = rhs;
        Stmt *s = new_stmt(STMT_ASSIGN, lhs->line, lhs->col);
        s->target = lhs;
        s->expr = bin;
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
    while (p->err_count < 16 && p_peek(p)->kind != TOK_RBRACE && p_peek(p)->kind != TOK_EOF) {
        TokenKind pk = p_peek(p)->kind;
        if (pk == TOK_FN || pk == TOK_STRUCT || pk == TOK_ENUM || pk == TOK_IMPORT) break;
        if (p_match(p, TOK_SEMI)) continue;
        block_push(&b, parse_stmt(p));
        if (p->panic_mode) p_sync_stmt(p);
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

bool load_module(const char *path, Program *prog) {
    char real_buf[PATH_MAX];
    const char *canon = realpath(path, real_buf);
    if (!canon) {
        char msg[512];
        snprintf(msg, sizeof(msg), "cannot resolve module '%s'", path);
        diag_emit("W0202", path, 0, 0, msg);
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
    Parser p = { &toks, path, 0, true, false, false, 0 };
    while (p.err_count < 16 && p_peek(&p)->kind != TOK_EOF) {
        if (p_match(&p, TOK_IMPORT)) {
            const Token *imp = p_peek(&p);
            if (imp->kind != TOK_STR) {
                p_error(&p, imp, "expected module path string after 'import'");
                p_sync_toplevel(&p);
                continue;
            }
            p_next(&p);
            p_match(&p, TOK_SEMI);
            char *rel = unquote_str(imp->text);
            char *full = join_path(base_dir, rel);
            free(rel);
            bool ok = load_module(full, prog);
            free(full);
            if (!ok) { p.had_error = true; p.panic_mode = false; }
        } else if (p_peek(&p)->kind == TOK_STRUCT) {
            StructDecl *sd = parse_struct(&p);
            if (sd) prog_add_struct(prog, sd);
            if (p.panic_mode) p_sync_toplevel(&p);
        } else if (p_peek(&p)->kind == TOK_ENUM) {
            const Token *et = p_next(&p);
            const Token *en = p_peek(&p);
            if (en->kind != TOK_IDENT) {
                p_error(&p, en, "expected enum name");
                p_sync_toplevel(&p);
                continue;
            }
            p_next(&p);
            EnumDecl *ed = xcalloc(1, sizeof(EnumDecl));
            ed->name = xstrdup(en->text);
            ed->line = et->line;
            ed->col = et->col;
            ed->path = xstrdup(path);
            p_expect(&p, TOK_LBRACE, "expected '{' after enum name");
            size_t vcap = 0;
            while (!p.panic_mode && p_peek(&p)->kind != TOK_RBRACE && p_peek(&p)->kind != TOK_EOF) {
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
                    ed->has_payload = xrealloc(ed->has_payload, vcap * sizeof(bool));
                    ed->payload_refs = xrealloc(ed->payload_refs, vcap * sizeof(TypeRef));
                }
                size_t vi = ed->variant_count++;
                ed->variants[vi] = xstrdup(vn->text);
                ed->has_payload[vi] = false;
                memset(&ed->payload_refs[vi], 0, sizeof(TypeRef));
                ed->payload_refs[vi].resolved = ty_prim(TY_UNKNOWN);
                if (p_match(&p, TOK_LPAREN)) {
                    ed->has_payload[vi] = true;
                    ed->payload_refs[vi] = parse_type_ref(&p);
                    p_expect(&p, TOK_RPAREN, "expected ')' after enum payload type");
                }
                p_match(&p, TOK_COMMA);
                p_match(&p, TOK_SEMI);
            }
            p_expect(&p, TOK_RBRACE, "expected '}' after enum declaration");
            prog_add_enum(prog, ed);
            if (p.panic_mode) p_sync_toplevel(&p);
        } else if (p_peek(&p)->kind == TOK_IMPL) {
            p_next(&p);
            const Token *tn = p_peek(&p);
            if (tn->kind != TOK_IDENT) {
                p_error(&p, tn, "expected type name after 'impl'");
                p_sync_toplevel(&p);
                continue;
            }
            char *tname = xstrdup(tn->text);
            p_next(&p);
            p_expect(&p, TOK_LBRACE, "expected '{' after impl type name");
            while (!p.panic_mode && p_peek(&p)->kind != TOK_RBRACE && p_peek(&p)->kind != TOK_EOF) {
                if (p_match(&p, TOK_SEMI)) continue;
                if (p_peek(&p)->kind != TOK_FN) {
                    p_error(&p, p_peek(&p), "expected 'fn' inside impl block");
                    break;
                }
                FnDecl *fn = parse_fn(&p);
                if (fn) {
                    char mname[256];
                    snprintf(mname, sizeof(mname), "%s__%s", tname, fn->name);
                    free(fn->name);
                    fn->name = xstrdup(mname);
                    if (fn->param_count > 0 && strcmp(fn->params[0].name, "self") == 0 && !fn->params[0].has_ty) {
                        free(fn->params[0].ty_ref.type_name);
                        fn->params[0].ty_ref.type_name = xstrdup(tname);
                        fn->params[0].has_ty = true;
                    }
                    prog_add_fn(prog, fn);
                }
            }
            p_expect(&p, TOK_RBRACE, "expected '}' after impl block");
            free(tname);
            if (p.panic_mode) p_sync_toplevel(&p);
        } else if (p_peek(&p)->kind == TOK_FN) {
            FnDecl *fn = parse_fn(&p);
            if (fn) prog_add_fn(prog, fn);
            if (p.panic_mode) p_sync_toplevel(&p);
        } else {
            p_error(&p, p_peek(&p), "expected 'import', 'struct', 'enum', 'impl', or 'fn' at top level");
            p_sync_toplevel(&p);
        }
    }

    free(base_dir);
    tokvec_free(&toks);
    return !p.had_error;
}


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
    for (size_t i = 0; i < e->arm_count; i++) {
        free(e->arms[i].enum_name);
        free(e->arms[i].variant_name);
        free(e->arms[i].bind_name);
        free_expr(e->arms[i].expr);
    }
    free(e->arms);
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
        free(s->arms[i].bind_name);
        free_block(&s->arms[i].body);
    }
    free(s->arms);
    free(s);
}

static void free_block(Block *b) {
    for (size_t i = 0; i < b->len; i++) free_stmt(b->stmts[i]);
    free(b->stmts);
}

void free_program(Program *p) {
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
        for (size_t v = 0; v < ed->variant_count; v++) {
            free(ed->variants[v]);
            if (ed->payload_refs) free(ed->payload_refs[v].type_name);
        }
        free(ed->variants);
        free(ed->has_payload);
        free(ed->payload_refs);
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

