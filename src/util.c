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

