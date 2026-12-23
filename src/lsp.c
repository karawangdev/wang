#include "wangc.h"
#include <ctype.h>
#include <unistd.h>

typedef struct {
    char *uri;
    char *path;
    char *text;
} LspDoc;

static LspDoc *g_docs = NULL;
static size_t g_doc_len = 0, g_doc_cap = 0;

static void lsp_send(const char *json) {
    size_t len = strlen(json);
    fprintf(stdout, "Content-Length: %zu\r\n\r\n", len);
    fwrite(json, 1, len, stdout);
    fflush(stdout);
}

static char *lsp_read_msg(void) {
    char line[1024];
    long content_len = -1;
    while (fgets(line, sizeof(line), stdin)) {
        if (line[0] == '\r' || line[0] == '\n') break;
        if (strncasecmp(line, "Content-Length:", 15) == 0) {
            content_len = strtol(line + 15, NULL, 10);
        }
    }
    if (content_len <= 0) return NULL;
    char *buf = xmalloc((size_t)content_len + 1);
    size_t got = 0;
    while (got < (size_t)content_len) {
        size_t n = fread(buf + got, 1, (size_t)content_len - got, stdin);
        if (n == 0) { free(buf); return NULL; }
        got += n;
    }
    buf[content_len] = '\0';
    return buf;
}

static const char *json_find_key(const char *src, const char *key) {
    size_t kl = strlen(key);
    const char *p = src;
    while (*p) {
        if (*p == '"') {
            p++;
            const char *st = p;
            while (*p && *p != '"') {
                if (*p == '\\' && p[1]) p += 2;
                else p++;
            }
            size_t len = (size_t)(p - st);
            if (*p == '"') p++;
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            if (len == kl && strncmp(st, key, kl) == 0 && *p == ':') {
                p++;
                while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
                return p;
            }
        } else {
            p++;
        }
    }
    return NULL;
}

static char *json_parse_str_at(const char *p) {
    if (!p || *p != '"') return NULL;
    p++;
    size_t cap = 64, len = 0;
    char *out = xmalloc(cap);
    while (*p && *p != '"') {
        char ch = *p++;
        if (ch == '\\' && *p) {
            char e = *p++;
            if (e == 'n') ch = '\n';
            else if (e == 'r') ch = '\r';
            else if (e == 't') ch = '\t';
            else if (e == '"') ch = '"';
            else if (e == '\\') ch = '\\';
            else if (e == '/') ch = '/';
            else if (e == 'u' && isxdigit((unsigned char)p[0]) && isxdigit((unsigned char)p[1]) &&
                     isxdigit((unsigned char)p[2]) && isxdigit((unsigned char)p[3])) {
                char hex[5] = { p[0], p[1], p[2], p[3], '\0' };
                unsigned long cp = strtoul(hex, NULL, 16);
                ch = (cp < 128) ? (char)cp : '?';
                p += 4;
            } else {
                ch = e;
            }
        }
        if (len + 2 >= cap) { cap *= 2; out = xrealloc(out, cap); }
        out[len++] = ch;
    }
    out[len] = '\0';
    return out;
}

static char *json_get_str(const char *src, const char *key) {
    return json_parse_str_at(json_find_key(src, key));
}

static char *json_get_id_raw(const char *src) {
    const char *p = json_find_key(src, "id");
    if (!p) return NULL;
    if (*p == '"') {
        const char *st = p++;
        while (*p && *p != '"') { if (*p == '\\' && p[1]) p += 2; else p++; }
        if (*p == '"') p++;
        return xstrndup(st, (size_t)(p - st));
    }
    const char *st = p;
    while (*p && (isdigit((unsigned char)*p) || *p == '-')) p++;
    if (p == st) return NULL;
    return xstrndup(st, (size_t)(p - st));
}

static int json_get_int(const char *src, const char *key, int def) {
    const char *p = json_find_key(src, key);
    if (!p || (!isdigit((unsigned char)*p) && *p != '-')) return def;
    return (int)strtol(p, NULL, 10);
}

static char *uri_to_path(const char *uri) {
    if (!uri) return xstrdup("");
    if (strncmp(uri, "file://", 7) == 0) return xstrdup(uri + 7);
    return xstrdup(uri);
}

static LspDoc *doc_find(const char *uri) {
    for (size_t i = 0; i < g_doc_len; i++) {
        if (strcmp(g_docs[i].uri, uri) == 0) return &g_docs[i];
    }
    return NULL;
}

static LspDoc *doc_upsert(const char *uri, const char *text) {
    LspDoc *d = doc_find(uri);
    if (!d) {
        if (g_doc_len == g_doc_cap) {
            g_doc_cap = g_doc_cap ? g_doc_cap * 2 : 8;
            g_docs = xrealloc(g_docs, g_doc_cap * sizeof(LspDoc));
        }
        d = &g_docs[g_doc_len++];
        d->uri = xstrdup(uri);
        d->path = uri_to_path(uri);
        d->text = NULL;
    }
    if (text) {
        free(d->text);
        d->text = xstrdup(text);
    }
    return d;
}

static bool path_is_test(const char *p) {
    size_t l = strlen(p);
    return (l >= 8 && strcmp(p + l - 8, "_test.wg") == 0);
}

static void lsp_publish_diags(const LspDoc *d) {
    char tmp[] = "/tmp/wang_lsp_XXXXXX.wg";
    int fd = mkstemps(tmp, 3);
    if (fd < 0) return;
    const char *src = d->text ? d->text : "";
    FILE *f = fdopen(fd, "wb");
    if (!f) { close(fd); unlink(tmp); return; }
    fputs(src, f);
    fclose(f);

    diag_set_json(true);
    diag_clear();
    Program prog = {0};
    RuntimeNeeds needs = {0};
    bool ok = load_module(tmp, &prog);
    if (ok) check_program(&prog, tmp, &needs, path_is_test(d->path));
    free_program(&prog);
    unlink(tmp);

    char *buf = NULL;
    size_t bsz = 0;
    FILE *ms = open_memstream(&buf, &bsz);
    if (ms) {
        fputs("{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{\"uri\":", ms);
        write_json_str(ms, d->uri);
        fputs(",\"diagnostics\":", ms);
        diag_write_lsp_array(ms);
        fputs("}}", ms);
        fclose(ms);
        lsp_send(buf);
        free(buf);
    } else {
        diag_clear();
    }
}

static char *word_at_pos(const char *text, int line, int col) {
    if (!text) return NULL;
    int cl = 0;
    const char *p = text;
    while (*p && cl < line) {
        if (*p == '\n') cl++;
        p++;
    }
    if (cl != line) return NULL;
    const char *ls = p;
    const char *le = ls;
    while (*le && *le != '\n') le++;
    size_t llen = (size_t)(le - ls);
    if (col < 0) col = 0;
    if ((size_t)col >= llen) return NULL;
    size_t s = (size_t)col, e = (size_t)col;
    while (s > 0 && (isalnum((unsigned char)ls[s - 1]) || ls[s - 1] == '_')) s--;
    while (e < llen && (isalnum((unsigned char)ls[e]) || ls[e] == '_')) e++;
    if (s == e) return NULL;
    return xstrndup(ls + s, e - s);
}

static const char *ty_kind_name(TypeKind k) {
    switch (k) {
        case TY_I64: return "i64";
        case TY_F64: return "f64";
        case TY_BOOL: return "bool";
        case TY_STR: return "str";
        case TY_VOID: return "void";
        case TY_ARRAY: return "[T]";
        default: return "any";
    }
}

static void lsp_handle_hover(const char *id_raw, const char *msg) {
    char *uri = json_get_str(msg, "uri");
    const char *pos = json_find_key(msg, "position");
    int line = pos ? json_get_int(pos, "line", 0) : 0;
    int col = pos ? json_get_int(pos, "character", 0) : 0;
    LspDoc *d = uri ? doc_find(uri) : NULL;
    char *word = d ? word_at_pos(d->text, line, col) : NULL;

    char sig[512];
    sig[0] = '\0';
    if (word) {
        const BuiltinSig *bs = find_builtin(word);
        if (bs) {
            size_t off = (size_t)snprintf(sig, sizeof(sig), "builtin fn %s(", bs->name);
            for (size_t i = 0; i < bs->argc && off + 16 < sizeof(sig); i++) {
                if (i > 0) off += (size_t)snprintf(sig + off, sizeof(sig) - off, ", ");
                off += (size_t)snprintf(sig + off, sizeof(sig) - off, "%s", ty_kind_name(bs->args[i]));
            }
            snprintf(sig + off, sizeof(sig) - off, ") -> %s", ty_kind_name(bs->ret));
        } else if (d && d->text) {
            char tmp[] = "/tmp/wang_lsp_h_XXXXXX.wg";
            int fd = mkstemps(tmp, 3);
            if (fd >= 0) {
                FILE *f = fdopen(fd, "wb");
                if (f) { fputs(d->text, f); fclose(f); } else { close(fd); }
                diag_set_json(true);
                diag_clear();
                Program prog = {0};
                RuntimeNeeds needs = {0};
                if (load_module(tmp, &prog)) {
                    check_program(&prog, tmp, &needs, path_is_test(d->path));
                    FnDecl *fn = find_fn(&prog, word);
                    if (fn) {
                        char tb[64];
                        size_t off = (size_t)snprintf(sig, sizeof(sig), "fn %s(", fn->name);
                        for (size_t i = 0; i < fn->param_count && off + 64 < sizeof(sig); i++) {
                            if (i > 0) off += (size_t)snprintf(sig + off, sizeof(sig) - off, ", ");
                            off += (size_t)snprintf(sig + off, sizeof(sig) - off, "%s: %s",
                                                    fn->params[i].name,
                                                    type_str_buf(fn->params[i].ty_ref.resolved, tb, sizeof(tb), &prog));
                        }
                        snprintf(sig + off, sizeof(sig) - off, ") -> %s",
                                 type_str_buf(fn->ret_ty, tb, sizeof(tb), &prog));
                    } else if (find_struct_idx(&prog, word) >= 0) {
                        snprintf(sig, sizeof(sig), "struct %s", word);
                    } else if (find_enum_idx(&prog, word) >= 0) {
                        snprintf(sig, sizeof(sig), "enum %s", word);
                    }
                }
                free_program(&prog);
                diag_clear();
                unlink(tmp);
            }
        }
    }

    char *buf = NULL;
    size_t bsz = 0;
    FILE *ms = open_memstream(&buf, &bsz);
    if (ms) {
        fprintf(ms, "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":", id_raw ? id_raw : "null");
        if (sig[0]) {
            char md[600];
            snprintf(md, sizeof(md), "```wang\n%s\n```", sig);
            fputs("{\"contents\":{\"kind\":\"markdown\",\"value\":", ms);
            write_json_str(ms, md);
            fputs("}}", ms);
        } else {
            fputs("null", ms);
        }
        fputc('}', ms);
        fclose(ms);
        lsp_send(buf);
        free(buf);
    }
    free(uri);
    free(word);
}

static void lsp_handle_doc_symbols(const char *id_raw, const char *msg) {
    char *uri = json_get_str(msg, "uri");
    LspDoc *d = uri ? doc_find(uri) : NULL;
    char *buf = NULL;
    size_t bsz = 0;
    FILE *ms = open_memstream(&buf, &bsz);
    if (!ms) { free(uri); return; }
    fprintf(ms, "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":[", id_raw ? id_raw : "null");
    if (d && d->text) {
        char tmp[] = "/tmp/wang_lsp_s_XXXXXX.wg";
        int fd = mkstemps(tmp, 3);
        if (fd >= 0) {
            FILE *f = fdopen(fd, "wb");
            if (f) { fputs(d->text, f); fclose(f); } else { close(fd); }
            diag_set_json(true);
            diag_clear();
            Program prog = {0};
            if (load_module(tmp, &prog)) {
                int first = 1;
                for (size_t i = 0; i < prog.struct_len; i++) {
                    const StructDecl *st = prog.structs[i];
                    int l = st->line > 0 ? st->line - 1 : 0;
                    if (!first) fputc(',', ms);
                    first = 0;
                    fputs("{\"name\":", ms);
                    write_json_str(ms, st->name);
                    fprintf(ms, ",\"kind\":23,\"range\":{\"start\":{\"line\":%d,\"character\":0},\"end\":{\"line\":%d,\"character\":1}},\"selectionRange\":{\"start\":{\"line\":%d,\"character\":0},\"end\":{\"line\":%d,\"character\":1}}}", l, l, l, l);
                }
                for (size_t i = 0; i < prog.enum_len; i++) {
                    const EnumDecl *en = prog.enums[i];
                    int l = en->line > 0 ? en->line - 1 : 0;
                    if (!first) fputc(',', ms);
                    first = 0;
                    fputs("{\"name\":", ms);
                    write_json_str(ms, en->name);
                    fprintf(ms, ",\"kind\":10,\"range\":{\"start\":{\"line\":%d,\"character\":0},\"end\":{\"line\":%d,\"character\":1}},\"selectionRange\":{\"start\":{\"line\":%d,\"character\":0},\"end\":{\"line\":%d,\"character\":1}}}", l, l, l, l);
                }
                for (size_t i = 0; i < prog.fn_len; i++) {
                    const FnDecl *fn = prog.fns[i];
                    int l = fn->line > 0 ? fn->line - 1 : 0;
                    if (!first) fputc(',', ms);
                    first = 0;
                    fputs("{\"name\":", ms);
                    write_json_str(ms, fn->name);
                    fprintf(ms, ",\"kind\":12,\"range\":{\"start\":{\"line\":%d,\"character\":0},\"end\":{\"line\":%d,\"character\":1}},\"selectionRange\":{\"start\":{\"line\":%d,\"character\":0},\"end\":{\"line\":%d,\"character\":1}}}", l, l, l, l);
                }
            }
            free_program(&prog);
            diag_clear();
            unlink(tmp);
        }
    }
    fputs("]}", ms);
    fclose(ms);
    lsp_send(buf);
    free(buf);
    free(uri);
}

static void lsp_handle_completion(const char *id_raw, const char *msg) {
    static const char *kw[] = {
        "fn", "let", "var", "if", "else", "while", "for", "in",
        "return", "break", "continue", "struct", "enum", "impl",
        "match", "defer", "import", "true", "false", "self", NULL
    };
    static const char *bi[] = {
        "print", "eprint", "read_line", "read_all_stdin", "is_tty_stdout", "is_tty_stdin",
        "sleep_ms", "embed_file", "embed_bytes", "args_count", "arg", "arg_has", "arg_val",
        "args_pos", "env_get", "env_set", "fs_home", "fs_cwd", "fs_size", "fs_exists",
        "fs_read", "fs_read_lines", "fs_read_bytes", "fs_write", "fs_write_lines",
        "fs_write_bytes", "fs_find_files", "fs_count_lines", "path_join", "path_dir",
        "path_base", "path_ext", "glob_match", "sort_str", "sort_i64", "str_contains",
        "str_index_of", "str_split", "str_join", "str_trim", "str_upper", "str_lower",
        "map_new", "map_has", "map_inc", "map_get_or", "map_get_i64", "map_set_i64",
        "map_get_str", "map_set_str", "map_keys", "map_del", "json_get", "json_escape",
        "proc_exec", "proc_status", "term_width", "time_ms", "os_exit", "assert", NULL
    };
    char *uri = json_get_str(msg, "uri");
    LspDoc *d = uri ? doc_find(uri) : NULL;
    char *buf = NULL;
    size_t bsz = 0;
    FILE *ms = open_memstream(&buf, &bsz);
    if (!ms) { free(uri); return; }
    fprintf(ms, "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":[", id_raw ? id_raw : "null");
    int first = 1;
    for (int i = 0; kw[i]; i++) {
        if (!first) fputc(',', ms);
        first = 0;
        fprintf(ms, "{\"label\":\"%s\",\"kind\":14}", kw[i]);
    }
    for (int i = 0; bi[i]; i++) {
        fprintf(ms, ",{\"label\":\"%s\",\"kind\":3}", bi[i]);
    }
    if (d && d->text) {
        char tmp[] = "/tmp/wang_lsp_c_XXXXXX.wg";
        int fd = mkstemps(tmp, 3);
        if (fd >= 0) {
            FILE *f = fdopen(fd, "wb");
            if (f) { fputs(d->text, f); fclose(f); } else { close(fd); }
            diag_set_json(true);
            diag_clear();
            Program prog = {0};
            if (load_module(tmp, &prog)) {
                for (size_t i = 0; i < prog.fn_len; i++) {
                    fputs(",{\"label\":", ms);
                    write_json_str(ms, prog.fns[i]->name);
                    fputs(",\"kind\":3}", ms);
                }
                for (size_t i = 0; i < prog.struct_len; i++) {
                    fputs(",{\"label\":", ms);
                    write_json_str(ms, prog.structs[i]->name);
                    fputs(",\"kind\":22}", ms);
                }
                for (size_t i = 0; i < prog.enum_len; i++) {
                    fputs(",{\"label\":", ms);
                    write_json_str(ms, prog.enums[i]->name);
                    fputs(",\"kind\":13}", ms);
                }
            }
            free_program(&prog);
            diag_clear();
            unlink(tmp);
        }
    }
    fputs("]}", ms);
    fclose(ms);
    lsp_send(buf);
    free(buf);
    free(uri);
}

int run_lsp_server(void) {
    bool shutting_down = false;
    for (;;) {
        char *msg = lsp_read_msg();
        if (!msg) break;
        char *method = json_get_str(msg, "method");
        char *id_raw = json_get_id_raw(msg);

        if (method && strcmp(method, "initialize") == 0) {
            char resp[320];
            snprintf(resp, sizeof(resp),
                     "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":{\"capabilities\":{\"textDocumentSync\":1,\"hoverProvider\":true,\"documentSymbolProvider\":true,\"completionProvider\":{\"triggerCharacters\":[\".\",\":\"]}},\"serverInfo\":{\"name\":\"wangc-lsp\",\"version\":\"%s\"}}}",
                     id_raw ? id_raw : "null", WANG_VERSION);
            lsp_send(resp);
        } else if (method && strcmp(method, "shutdown") == 0) {
            shutting_down = true;
            char resp[128];
            snprintf(resp, sizeof(resp), "{\"jsonrpc\":\"2.0\",\"id\":%s,\"result\":null}", id_raw ? id_raw : "null");
            lsp_send(resp);
        } else if (method && strcmp(method, "exit") == 0) {
            free(method); free(id_raw); free(msg);
            return shutting_down ? 0 : 1;
        } else if (method && strcmp(method, "textDocument/didOpen") == 0) {
            char *uri = json_get_str(msg, "uri");
            char *text = json_get_str(msg, "text");
            if (uri) {
                LspDoc *d = doc_upsert(uri, text ? text : "");
                lsp_publish_diags(d);
            }
            free(uri); free(text);
        } else if (method && strcmp(method, "textDocument/didChange") == 0) {
            char *uri = json_get_str(msg, "uri");
            const char *changes = json_find_key(msg, "contentChanges");
            char *text = changes ? json_get_str(changes, "text") : NULL;
            if (uri && text) {
                LspDoc *d = doc_upsert(uri, text);
                lsp_publish_diags(d);
            }
            free(uri); free(text);
        } else if (method && strcmp(method, "textDocument/didSave") == 0) {
            char *uri = json_get_str(msg, "uri");
            if (uri) {
                LspDoc *d = doc_find(uri);
                if (d) lsp_publish_diags(d);
            }
            free(uri);
        } else if (method && strcmp(method, "textDocument/hover") == 0) {
            lsp_handle_hover(id_raw, msg);
        } else if (method && strcmp(method, "textDocument/documentSymbol") == 0) {
            lsp_handle_doc_symbols(id_raw, msg);
        } else if (method && strcmp(method, "textDocument/completion") == 0) {
            lsp_handle_completion(id_raw, msg);
        }
        free(method);
        free(id_raw);
        free(msg);
    }
    return shutting_down ? 0 : 0;
}
