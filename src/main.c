#include "wangc.h"
#include <dirent.h>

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
    bool in_block_comment = false;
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
        if (!in_block_comment && ls[0] == '}' && cur_ind > 0) cur_ind--;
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
            if (in_block_comment) {
                if (c == '*' && i + 1 < ll && ls[i + 1] == '/') {
                    in_block_comment = false;
                    i++;
                }
                continue;
            }
            if (!in_str && c == '/' && i + 1 < ll && ls[i + 1] == '/') break;
            if (!in_str && c == '/' && i + 1 < ll && ls[i + 1] == '*') {
                in_block_comment = true;
                i++;
                continue;
            }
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

static int fmt_file(const char *path, bool check_only, bool to_stdout) {
    char *src = read_file(path);
    if (!src) return 1;
    char *formatted = format_wang(src);
    bool same = (strcmp(src, formatted) == 0);
    free(src);
    if (to_stdout) {
        fputs(formatted, stdout);
        free(formatted);
        return 0;
    }
    if (check_only) {
        free(formatted);
        if (!same) {
            fprintf(stderr, "fmt: %s needs formatting\n", path);
            return 1;
        }
        return 0;
    }
    if (!same) {
        FILE *f = fopen(path, "w");
        if (!f) { perror(path); free(formatted); return 1; }
        fputs(formatted, f);
        fclose(f);
    }
    free(formatted);
    printf("Formatted: %s\n", path);
    return 0;
}

static int fmt_dir(const char *dir, bool check_only, bool to_stdout) {
    DIR *d = opendir(dir);
    if (!d) { perror(dir); return 1; }
    int rc = 0;
    struct dirent *ent;
    char sub[PATH_MAX];
    while ((ent = readdir(d)) != NULL) {
        const char *nm = ent->d_name;
        if (nm[0] == '.' || strcmp(nm, "node_modules") == 0 || strcmp(nm, "target") == 0) continue;
        snprintf(sub, sizeof(sub), "%s/%s", dir, nm);
        struct stat st;
        if (stat(sub, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (fmt_dir(sub, check_only, to_stdout) != 0) rc = 1;
        } else {
            size_t l = strlen(nm);
            if (l > 3 && strcmp(nm + l - 3, ".wg") == 0) {
                if (fmt_file(sub, check_only, to_stdout) != 0) rc = 1;
            }
        }
    }
    closedir(d);
    return rc;
}

static void cache_dir_path(char *cdir, size_t sz) {
    const char *home = getenv("HOME");
    if (home && home[0]) {
        char pdir[3900];
        snprintf(pdir, sizeof(pdir), "%s/.cache", home);
        mkdir(pdir, 0755);
        snprintf(cdir, sz, "%s/.cache/wang", home);
        mkdir(cdir, 0755);
    } else {
        snprintf(cdir, sz, "/tmp/wang_cache");
        mkdir(cdir, 0755);
    }
}

static int cmd_cache(int argc, char **argv) {
    const char *sub = (argc >= 3) ? argv[2] : "stats";
    char cdir[4000];
    cache_dir_path(cdir, sizeof(cdir));
    DIR *d = opendir(cdir);
    if (!d) {
        if (strcmp(sub, "clean") == 0) { puts("Cache cleaned: 0 files removed."); return 0; }
        printf("Cache: 0 files (0 bytes) in %s\n", cdir);
        return 0;
    }
    struct dirent *ent;
    char path[4256];
    size_t files = 0;
    unsigned long long bytes = 0;
    while ((ent = readdir(d))) {
        if (strncmp(ent->d_name, "bin_", 4) != 0) continue;
        snprintf(path, sizeof(path), "%s/%s", cdir, ent->d_name);
        struct stat st;
        if (stat(path, &st) == 0 && S_ISREG(st.st_mode)) {
            bytes += (unsigned long long)st.st_size;
            if (strcmp(sub, "clean") == 0) remove(path);
            files++;
        }
    }
    closedir(d);
    if (strcmp(sub, "clean") == 0) {
        printf("Cache cleaned: %zu files removed (%.2f MB freed) from %s\n",
               files, (double)bytes / (1024.0 * 1024.0), cdir);
        return 0;
    }
    if (strcmp(sub, "stats") == 0) {
        printf("Cache: %zu files (%.2f MB) in %s\n",
               files, (double)bytes / (1024.0 * 1024.0), cdir);
        return 0;
    }
    fprintf(stderr, "error: unknown cache subcommand '%s' (expected 'stats' or 'clean')\n", sub);
    return 1;
}

static void cache_auto_prune(const char *cdir) {
    DIR *d = opendir(cdir);
    if (!d) return;
    struct dirent *ent;
    size_t count = 0;
    while ((ent = readdir(d))) {
        if (strncmp(ent->d_name, "bin_", 4) == 0 && !strstr(ent->d_name, ".tmp.")) count++;
    }
    closedir(d);
    if (count <= 128) return;
    d = opendir(cdir);
    if (!d) return;
    char path[4256];
    while ((ent = readdir(d))) {
        if (strncmp(ent->d_name, "bin_", 4) != 0 || strstr(ent->d_name, ".tmp.")) continue;
        snprintf(path, sizeof(path), "%s/%s", cdir, ent->d_name);
        remove(path);
    }
    closedir(d);
}

static int cmd_fmt(int argc, char **argv) {
    bool check_only = false, to_stdout = false, from_stdin = false;
    const char *path = NULL;
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--check") == 0) check_only = true;
        else if (strcmp(argv[i], "--stdout") == 0) to_stdout = true;
        else if (strcmp(argv[i], "--stdin") == 0) from_stdin = true;
        else if (!path) path = argv[i];
    }
    if (from_stdin) {
        size_t cap = 4096, len = 0;
        char *buf = xmalloc(cap);
        size_t nr;
        while ((nr = fread(buf + len, 1, cap - len - 1, stdin)) > 0) {
            len += nr;
            if (cap - len < 1024) { cap *= 2; buf = xrealloc(buf, cap); }
        }
        buf[len] = '\0';
        char *formatted = format_wang(buf);
        fputs(formatted, stdout);
        free(formatted);
        free(buf);
        return 0;
    }
    char *toml_entry = NULL;
    if (!path) {
        toml_entry = read_wang_toml_entry();
        path = toml_entry;
    }
    if (!path) { fprintf(stderr, "error: missing file or directory for fmt\n"); return 1; }
    struct stat st;
    int rc;
    if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
        rc = fmt_dir(path, check_only, to_stdout);
    } else {
        rc = fmt_file(path, check_only, to_stdout);
    }
    free(toml_entry);
    return rc;
}

static void print_outline(const Program *prog, const char *entry, bool json_mode, const char *sym_filter) {
    char tb[64];
    if (json_mode) {
        fputs("{\"file\":", stdout);
        write_json_str(stdout, entry);
        fputs(",\"structs\":[", stdout);
        size_t sc = 0;
        for (size_t i = 0; i < prog->struct_len; i++) {
            const StructDecl *sd = prog->structs[i];
            if (sym_filter && strcmp(sd->name, sym_filter) != 0) continue;
            if (sc++ > 0) fputc(',', stdout);
            fputs("{\"name\":", stdout);
            write_json_str(stdout, sd->name);
            fputs(",\"file\":", stdout);
            write_json_str(stdout, sd->path ? sd->path : entry);
            fprintf(stdout, ",\"line\":%d,\"fields\":[", sd->line);
            for (size_t f = 0; f < sd->field_count; f++) {
                if (f > 0) fputc(',', stdout);
                fputs("{\"name\":", stdout);
                write_json_str(stdout, sd->fields[f].name);
                fputs(",\"type\":", stdout);
                write_json_str(stdout, type_str_buf(sd->fields[f].ty_ref.resolved, tb, sizeof(tb), prog));
                fputc('}', stdout);
            }
            fputs("]}", stdout);
        }
        fputs("],\"enums\":[", stdout);
        size_t ec = 0;
        for (size_t i = 0; i < prog->enum_len; i++) {
            const EnumDecl *ed = prog->enums[i];
            if (sym_filter && strcmp(ed->name, sym_filter) != 0) continue;
            if (ec++ > 0) fputc(',', stdout);
            fputs("{\"name\":", stdout);
            write_json_str(stdout, ed->name);
            fputs(",\"file\":", stdout);
            write_json_str(stdout, ed->path ? ed->path : entry);
            fprintf(stdout, ",\"line\":%d,\"variants\":[", ed->line);
            for (size_t v = 0; v < ed->variant_count; v++) {
                if (v > 0) fputc(',', stdout);
                if (ed->has_payload && ed->has_payload[v]) {
                    char vb[128];
                    snprintf(vb, sizeof(vb), "%s(%s)", ed->variants[v],
                             type_str_buf(ed->payload_refs[v].resolved, tb, sizeof(tb), prog));
                    write_json_str(stdout, vb);
                } else {
                    write_json_str(stdout, ed->variants[v]);
                }
            }
            fputs("]}", stdout);
        }
        fputs("],\"fns\":[", stdout);
        size_t fc = 0;
        for (size_t i = 0; i < prog->fn_len; i++) {
            const FnDecl *fn = prog->fns[i];
            if (sym_filter && strcmp(fn->name, sym_filter) != 0) continue;
            if (fc++ > 0) fputc(',', stdout);
            fputs("{\"name\":", stdout);
            write_json_str(stdout, fn->name);
            fputs(",\"file\":", stdout);
            write_json_str(stdout, fn->path ? fn->path : entry);
            fprintf(stdout, ",\"line\":%d,\"params\":[", fn->line);
            for (size_t p = 0; p < fn->param_count; p++) {
                if (p > 0) fputc(',', stdout);
                fputs("{\"name\":", stdout);
                write_json_str(stdout, fn->params[p].name);
                fputs(",\"type\":", stdout);
                write_json_str(stdout, type_str_buf(fn->params[p].ty_ref.resolved, tb, sizeof(tb), prog));
                fputc('}', stdout);
            }
            fputs("],\"ret\":", stdout);
            write_json_str(stdout, type_str_buf(fn->ret_ty, tb, sizeof(tb), prog));
            fputc('}', stdout);
        }
        fputs("]}\n", stdout);
        return;
    }
    for (size_t i = 0; i < prog->struct_len; i++) {
        const StructDecl *sd = prog->structs[i];
        if (sym_filter && strcmp(sd->name, sym_filter) != 0) continue;
        printf("struct %s { ", sd->name);
        for (size_t f = 0; f < sd->field_count; f++) {
            if (f > 0) fputs(", ", stdout);
            printf("%s: %s", sd->fields[f].name, type_str_buf(sd->fields[f].ty_ref.resolved, tb, sizeof(tb), prog));
        }
        puts(" }");
    }
    for (size_t i = 0; i < prog->enum_len; i++) {
        const EnumDecl *ed = prog->enums[i];
        if (sym_filter && strcmp(ed->name, sym_filter) != 0) continue;
        printf("enum %s { ", ed->name);
        for (size_t v = 0; v < ed->variant_count; v++) {
            if (v > 0) fputs(", ", stdout);
            fputs(ed->variants[v], stdout);
            if (ed->has_payload && ed->has_payload[v]) {
                printf("(%s)", type_str_buf(ed->payload_refs[v].resolved, tb, sizeof(tb), prog));
            }
        }
        puts(" }");
    }
    for (size_t i = 0; i < prog->fn_len; i++) {
        const FnDecl *fn = prog->fns[i];
        if (sym_filter && strcmp(fn->name, sym_filter) != 0) continue;
        printf("fn %s(", fn->name);
        for (size_t p = 0; p < fn->param_count; p++) {
            if (p > 0) fputs(", ", stdout);
            printf("%s: %s", fn->params[p].name, type_str_buf(fn->params[p].ty_ref.resolved, tb, sizeof(tb), prog));
        }
        printf(") -> %s\n", type_str_buf(fn->ret_ty, tb, sizeof(tb), prog));
    }
}

int main(int argc, char **argv) {
    if (argc < 2 || strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
        printf("wangc v%s - Wang (.wg) general-purpose -> C99 compiler\n\n", WANG_VERSION);
        printf("Usage:\n");
        printf("  wangc init [dir]                     Scaffold wang.toml, src/main.wg, tests/main_test.wg\n");
        printf("  wangc doctor                         Check local toolchain\n");
        printf("  wangc cache [stats|clean]            Inspect or clear ~/.cache/wang\n");
        printf("  wangc fmt [--check|--stdout] <path>  Format .wg file or directory recursively\n");
        printf("  wangc check [--json] [file.wg]       Lex, parse, resolve imports & type-check\n");
        printf("  wangc outline [--json] [file.wg]     Print compact signatures (no bodies)\n");
        printf("  wangc emit-c [file.wg]               Emit standalone C99\n");
        printf("  wangc build [file.wg] -o <out>       Compile to native binary\n");
        printf("  wangc run [file.wg] [args...]        Compile and run immediately\n");
        printf("  wangc test [--json] [file.wg]        Run all fn test_*() functions\n");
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
    if (strcmp(cmd, "cache") == 0) {
        return cmd_cache(argc, argv);
    }

    char *toml_entry = NULL;
    if (strcmp(cmd, "lsp") == 0) {
        return run_lsp_server();
    }
    if (strcmp(cmd, "fmt") == 0) {
        return cmd_fmt(argc, argv);
    }

    bool json_mode = false;
    bool strip_mode = false;
    bool is_test = (strcmp(cmd, "test") == 0);
    bool is_outline = (strcmp(cmd, "outline") == 0);
    bool is_build = (strcmp(cmd, "build") == 0);
    const char *input = NULL;
    const char *sym_filter = NULL;
    int arg_start = 3;
    if (strcmp(cmd, "check") == 0 || is_test || is_outline || is_build) {
        for (int i = 2; i < argc; i++) {
            if (!is_build && strcmp(argv[i], "--json") == 0) json_mode = true;
            else if (is_build && strcmp(argv[i], "--strip") == 0) strip_mode = true;
            else if (is_build && strcmp(argv[i], "-o") == 0 && i + 1 < argc) i++;
            else if (is_outline && strcmp(argv[i], "--symbol") == 0 && i + 1 < argc) sym_filter = argv[++i];
            else if (!input && argv[i][0] != '-') { input = argv[i]; arg_start = i + 1; }
        }
        diag_set_json(json_mode);
        if (!input) {
            toml_entry = read_wang_toml_entry();
            if (toml_entry) input = toml_entry;
        }
    } else if (argc >= 3 && argv[2][0] != '-') {
        input = argv[2];
    } else {
        toml_entry = read_wang_toml_entry();
        if (toml_entry) {
            input = toml_entry;
            arg_start = 2;
        }
    }
    if (!input) {
        if (json_mode) {
            diag_emit("W0202", "", 0, 0, "missing input .wg file (and no wang.toml entry found)");
            diag_flush_json("", false);
        } else {
            fprintf(stderr, "error: missing input .wg file (and no wang.toml entry found)\n");
        }
        free(toml_entry);
        return 1;
    }

    Program prog;
    memset(&prog, 0, sizeof(prog));

    if (!load_module(input, &prog)) {
        if (json_mode) diag_flush_json(input, false);
        free_program(&prog);
        free(toml_entry);
        return 1;
    }

    RuntimeNeeds needs;
    if (!check_program(&prog, input, &needs, is_test || is_outline)) {
        if (json_mode) diag_flush_json(input, false);
        free_program(&prog);
        free(toml_entry);
        return 1;
    }

    if (is_outline) {
        print_outline(&prog, input, json_mode, sym_filter);
        free_program(&prog);
        free(toml_entry);
        return 0;
    }

    if (strcmp(cmd, "check") == 0) {
        if (json_mode) diag_flush_json(input, true);
        else printf("OK: %s\n", input);
        free_program(&prog);
        free(toml_entry);
        return 0;
    }
    if (strcmp(cmd, "emit-c") == 0) {
        emit_program(&prog, stdout, &needs, false, false, input);
        free_program(&prog);
        free(toml_entry);
        return 0;
    }
    if (strcmp(cmd, "build") == 0 || strcmp(cmd, "run") == 0 || is_test) {
        bool is_run = (strcmp(cmd, "run") == 0) || is_test;
        char tmp_c[] = "/tmp/wang_src_XXXXXX.c";
        int cfd = mkstemps(tmp_c, 2);
        if (cfd < 0) {
            perror("mkstemps");
            free_program(&prog);
            free(toml_entry);
            return 1;
        }
        FILE *f = fdopen(cfd, "w");
        if (!f) {
            close(cfd);
            remove(tmp_c);
            free_program(&prog);
            free(toml_entry);
            return 1;
        }
        emit_program(&prog, f, &needs, is_test, is_test && json_mode, input);
        fclose(f);
        free_program(&prog);
        free(toml_entry);

        const char *out_bin = "a.out";
        char cache_bin[4096];
        char cache_tmp[4128];
        bool cache_hit = false;

        if (is_run) {
            /* Compute FNV-1a 64-bit hash of generated C99 source + version + flags */
            unsigned long long h = 14695981039346656037ULL;
            for (const unsigned char *p = (const unsigned char *)WANG_VERSION; *p; p++) {
                h ^= *p; h *= 1099511628211ULL;
            }
            h ^= (unsigned long long)(needs.use_pthread ? 1 : 0); h *= 1099511628211ULL;
            FILE *hf = fopen(tmp_c, "rb");
            if (hf) {
                unsigned char buf[8192];
                size_t nr;
                while ((nr = fread(buf, 1, sizeof(buf), hf)) > 0) {
                    for (size_t i = 0; i < nr; i++) { h ^= buf[i]; h *= 1099511628211ULL; }
                }
                fclose(hf);
            }
            char cdir[4000];
            cache_dir_path(cdir, sizeof(cdir));
            snprintf(cache_bin, sizeof(cache_bin), "%s/bin_%016llx", cdir, h);
            snprintf(cache_tmp, sizeof(cache_tmp), "%s.tmp.%ld", cache_bin, (long)getpid());
            out_bin = cache_bin;
            if (access(cache_bin, X_OK) == 0) {
                cache_hit = true;
                remove(tmp_c);
            } else {
                cache_auto_prune(cdir);
            }
        } else {
            for (int i = arg_start; i < argc; i++) {
                if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) out_bin = argv[++i];
            }
        }

        if (!cache_hit) {
            char *cc_argv[9];
            int ci = 0;
            cc_argv[ci++] = "cc";
            cc_argv[ci++] = "-O3";
            cc_argv[ci++] = "-march=native";
            if (needs.use_pthread) cc_argv[ci++] = "-pthread";
            cc_argv[ci++] = tmp_c;
            cc_argv[ci++] = "-o";
            cc_argv[ci++] = (char *)(is_run ? cache_tmp : out_bin);
            cc_argv[ci] = NULL;

            int rc = run_proc(cc_argv);
            remove(tmp_c);
            if (rc != 0) {
                if (is_run) remove(cache_tmp);
                return 1;
            }
            if (is_run) {
                if (rename(cache_tmp, cache_bin) != 0) {
                    remove(cache_tmp);
                    perror("rename");
                    return 1;
                }
            } else {
                if (strip_mode) {
#ifdef __APPLE__
                    char *s_argv[] = { "strip", "-x", (char *)out_bin, NULL };
#else
                    char *s_argv[] = { "strip", (char *)out_bin, NULL };
#endif
                    (void)run_proc(s_argv);
                }
            }
        }

        if (is_run) {
            int extra = is_test ? 0 : (argc - arg_start);
            if (extra < 0) extra = 0;
            char **r_argv = xmalloc((size_t)(extra + 2) * sizeof(char *));
            r_argv[0] = (char *)out_bin;
            for (int i = 0; i < extra; i++) r_argv[i + 1] = argv[arg_start + i];
            r_argv[extra + 1] = NULL;
            int rc = run_proc(r_argv);
            free(r_argv);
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
