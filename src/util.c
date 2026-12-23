#include "wangc.h"

void *xmalloc(size_t sz) {
    void *p = malloc(sz ? sz : 1);
    if (!p) { fprintf(stderr, "fatal: out of memory\n"); exit(1); }
    return p;
}

void *xcalloc(size_t n, size_t sz) {
    void *p = calloc(n ? n : 1, sz ? sz : 1);
    if (!p) { fprintf(stderr, "fatal: out of memory\n"); exit(1); }
    return p;
}

void *xrealloc(void *ptr, size_t sz) {
    void *p = realloc(ptr, sz ? sz : 1);
    if (!p) { fprintf(stderr, "fatal: out of memory\n"); exit(1); }
    return p;
}

char *xstrndup(const char *s, size_t n) {
    char *p = xmalloc(n + 1);
    memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

char *xstrdup(const char *s) {
    return xstrndup(s, strlen(s));
}

char *read_file(const char *path) {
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

char *dir_of(const char *path) {
    const char *slash = strrchr(path, '/');
    if (!slash) return xstrdup(".");
    if (slash == path) return xstrdup("/");
    return xstrndup(path, (size_t)(slash - path));
}

char *join_path(const char *dir, const char *rel) {
    if (rel[0] == '/') return xstrdup(rel);
    size_t dl = strlen(dir), rl = strlen(rel);
    char *out = xmalloc(dl + rl + 2);
    sprintf(out, "%s/%s", dir, rel);
    return out;
}

char *unquote_str(const char *quoted) {
    size_t l = strlen(quoted);
    if (l < 2) return xstrdup("");
    return xstrndup(quoted + 1, l - 2);
}


Type ty_prim(TypeKind k) {
    return (Type){ k, -1, TY_UNKNOWN, -1 };
}

Type ty_struct(int id) {
    return (Type){ TY_STRUCT, id, TY_UNKNOWN, -1 };
}

Type ty_enum(int id) {
    return (Type){ TY_ENUM, id, TY_UNKNOWN, -1 };
}

Type ty_array(Type elem) {
    return (Type){ TY_ARRAY, -1, elem.kind, elem.id };
}

Type ty_elem(Type arr) {
    return (Type){ arr.elem, arr.elem_id, TY_UNKNOWN, -1 };
}

bool ty_is_num(Type t) {
    return t.kind == TY_I64 || t.kind == TY_F64;
}

bool ty_eq(Type a, Type b) {
    if (a.kind != b.kind) return false;
    if (a.kind == TY_STRUCT || a.kind == TY_ENUM) return a.id == b.id;
    if (a.kind == TY_ARRAY) return a.elem == b.elem && a.elem_id == b.elem_id;
    return true;
}

bool ty_compat(Type expected, Type actual) {
    if (expected.kind == TY_UNKNOWN || actual.kind == TY_UNKNOWN) return true;
    if (ty_eq(expected, actual)) return true;
    if (expected.kind == TY_F64 && actual.kind == TY_I64) return true;
    if (expected.kind == TY_ARRAY && actual.kind == TY_ARRAY && actual.elem == TY_UNKNOWN) return true;
    return false;
}

typedef struct {
    char *code;
    char *path;
    int line;
    int col;
    char *msg;
} DiagEntry;

static bool g_diag_json = false;
static DiagEntry *g_diags = NULL;
static size_t g_diag_len = 0, g_diag_cap = 0;

void write_json_str(FILE *out, const char *s) {
    fputc('"', out);
    for (const char *p = s ? s : ""; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '"' || c == '\\') { fputc('\\', out); fputc((char)c, out); }
        else if (c == '\n') fputs("\\n", out);
        else if (c == '\r') fputs("\\r", out);
        else if (c == '\t') fputs("\\t", out);
        else if (c < 0x20) fprintf(out, "\\u%04x", c);
        else fputc((char)c, out);
    }
    fputc('"', out);
}

void diag_set_json(bool enabled) {
    g_diag_json = enabled;
}

bool diag_is_json(void) {
    return g_diag_json;
}

void diag_emit(const char *code, const char *path, int line, int col, const char *msg) {
    if (!g_diag_json) {
        if (line > 0) {
            fprintf(stderr, "error[%s] %s:%d:%d: %s\n", code, path ? path : "", line, col, msg);
        } else {
            fprintf(stderr, "error[%s]: %s\n", code, msg);
        }
        return;
    }
    if (g_diag_len == g_diag_cap) {
        g_diag_cap = g_diag_cap ? g_diag_cap * 2 : 8;
        g_diags = xrealloc(g_diags, g_diag_cap * sizeof(DiagEntry));
    }
    g_diags[g_diag_len++] = (DiagEntry){
        xstrdup(code ? code : ""),
        xstrdup(path ? path : ""),
        line,
        col,
        xstrdup(msg ? msg : "")
    };
}

static const char *diag_hint_for(const char *code) {
    if (!code) return NULL;
    if (strcmp(code, "W0102") == 0) return "valid escapes are \\n \\t \\r \\\\ \\\" \\0 \\xNN (2 hex digits)";
    if (strcmp(code, "W0103") == 0) return "remove invalid character or close /* ... */ block comment";
    if (strcmp(code, "W0201") == 0) return "check braces/parens; struct literals cannot sit directly after if/while/for/match headers";
    if (strcmp(code, "W0202") == 0) return "check relative import/embed_file path";
    if (strcmp(code, "W0301") == 0) return "match expected types or convert with i64_to_str/f64_to_str/str_to_i64/str_to_f64";
    if (strcmp(code, "W0302") == 0) return "define the missing symbol/type/variant or add fn main()";
    if (strcmp(code, "W0303") == 0) return "check argument count, duplicate name, or tagged-enum payload binding";
    if (strcmp(code, "W0304") == 0) return "use 'var' for mutation and avoid return/break/continue/'?' escaping 'defer'";
    if (strcmp(code, "W0305") == 0) return "cover every enum variant in match or add '_ => ...'";
    if (strcmp(code, "W0306") == 0) return "return a value on every control path or change return type to void";
    return NULL;
}

void diag_flush_json(const char *path, bool ok) {
    fputs("{\"ok\":", stdout);
    fputs(ok ? "true" : "false", stdout);
    fputs(",\"file\":", stdout);
    write_json_str(stdout, path ? path : "");
    fputs(",\"diagnostics\":[", stdout);
    for (size_t i = 0; i < g_diag_len; i++) {
        if (i > 0) fputc(',', stdout);
        fputs("{\"code\":", stdout);
        write_json_str(stdout, g_diags[i].code);
        fputs(",\"file\":", stdout);
        write_json_str(stdout, g_diags[i].path);
        fprintf(stdout, ",\"line\":%d,\"col\":%d,\"message\":", g_diags[i].line, g_diags[i].col);
        write_json_str(stdout, g_diags[i].msg);
        const char *hint = diag_hint_for(g_diags[i].code);
        if (hint) {
            fputs(",\"hint\":", stdout);
            write_json_str(stdout, hint);
        }
        fputc('}', stdout);
        free(g_diags[i].code);
        free(g_diags[i].path);
        free(g_diags[i].msg);
    }
    fputs("]}\n", stdout);
    free(g_diags);
    g_diags = NULL;
    g_diag_len = g_diag_cap = 0;
}

void diag_clear(void) {
    for (size_t i = 0; i < g_diag_len; i++) {
        free(g_diags[i].code);
        free(g_diags[i].path);
        free(g_diags[i].msg);
    }
    free(g_diags);
    g_diags = NULL;
    g_diag_len = g_diag_cap = 0;
}

void diag_write_lsp_array(FILE *out) {
    fputc('[', out);
    for (size_t i = 0; i < g_diag_len; i++) {
        if (i > 0) fputc(',', out);
        int l = g_diags[i].line > 0 ? g_diags[i].line - 1 : 0;
        int c = g_diags[i].col > 0 ? g_diags[i].col - 1 : 0;
        fprintf(out, "{\"range\":{\"start\":{\"line\":%d,\"character\":%d},\"end\":{\"line\":%d,\"character\":%d}},\"severity\":1,\"source\":\"wangc\",\"code\":",
                l, c, l, c + 1);
        write_json_str(out, g_diags[i].code);
        fputs(",\"message\":", out);
        const char *hint = diag_hint_for(g_diags[i].code);
        if (hint) {
            size_t ml = strlen(g_diags[i].msg) + strlen(hint) + 16;
            char *full = xmalloc(ml);
            snprintf(full, ml, "%s (hint: %s)", g_diags[i].msg, hint);
            write_json_str(out, full);
            free(full);
        } else {
            write_json_str(out, g_diags[i].msg);
        }
        fputc('}', out);
    }
    fputc(']', out);
    diag_clear();
}

