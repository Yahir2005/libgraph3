#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_ident_char(int c) {
    return isalnum((unsigned char)c) || c == '_';
}

static int ci_eq(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static char *read_entire_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);

    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t n = fread(buf, 1, (size_t)sz, f);
    buf[n] = '\0';
    fclose(f);
    if (out_len) *out_len = n;
    return buf;
}

static void emit_line_directive(FILE *out, int line, const char *path) {
    fprintf(out, "#line %d \"", line);
    for (const char *p = path; *p; p++) {
        if (*p == '\\' || *p == '"') fputc('\\', out);
        fputc(*p, out);
    }
    fputs("\"\n", out);
}

static int is_asm_reserved_or_color(const char *tok) {
    static const char *const words[] = {
        /* Registros x86-16 */
        "ax", "bx", "cx", "dx", "si", "di", "sp", "bp", "ip",
        "al", "ah", "bl", "bh", "cl", "ch", "dl", "dh",
        "es", "ds", "cs", "ss", "flags",
        /* Opcodes y directivas */
        "mov", "add", "sub", "inc", "dec", "xor", "and", "or",
        "shl", "shr", "cmp", "int", "jmp", "jz", "jnz", "je", "jne",
        "jc", "jnc", "loop", "call", "ret", "nop", "push", "pop",
        "stosb", "rep", "byte", "word", "dword", "ptr", "offset",
        "short", "near", "far", "seg",
        /* Constantes de color BGI */
        "BLACK", "BLUE", "GREEN", "CYAN", "RED", "MAGENTA", "BROWN",
        "LIGHTGRAY", "DARKGRAY", "LIGHTBLUE", "LIGHTGREEN", "LIGHTCYAN",
        "LIGHTRED", "LIGHTMAGENTA", "YELLOW", "WHITE", NULL
    };
    for (int i = 0; words[i] != NULL; i++) {
        if (ci_eq(tok, words[i])) return 1;
    }
    return 0;
}

static size_t skip_asm_comment_or_str(const char *p, const char *end) {
    if (p >= end) return 0;
    if (*p == '"' || *p == '\'') {
        char q = *p;
        const char *s = p + 1;
        while (s < end) {
            if (*s == '\\' && s + 1 < end) { s += 2; continue; }
            if (*s++ == q) break;
        }
        return (size_t)(s - p);
    }
    if (*p == '/' && p + 1 < end && p[1] == '/') {
        const char *s = p + 2;
        while (s < end && *s != '\n') s++;
        return (size_t)(s - p);
    }
    if (*p == '/' && p + 1 < end && p[1] == '*') {
        const char *s = p + 2;
        while (s + 1 < end && !(*s == '*' && s[1] == '/')) s++;
        if (s + 1 < end) s += 2;
        else s = end;
        return (size_t)(s - p);
    }
    return 0;
}

static void emit_escaped_asm_string(FILE *out, const char *start, const char *end) {
    char labels[32][64];
    int label_count = 0;

    /* Paso 1: recolectar etiquetas locales (identificador:) dentro del bloque asm */
    for (const char *p = start; p < end; ) {
        size_t skip = skip_asm_comment_or_str(p, end);
        if (skip > 0) { p += skip; continue; }
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *s = p;
            while (p < end && is_ident_char(*p)) p++;
            const char *q = p;
            while (q < end && (*q == ' ' || *q == '\t')) q++;
            if (q < end && *q == ':') {
                size_t len = (size_t)(p - s);
                if (len > 0 && len < 64 && label_count < 32) {
                    char tmp[64];
                    memcpy(tmp, s, len);
                    tmp[len] = '\0';
                    if (!is_asm_reserved_or_color(tmp)) {
                        snprintf(labels[label_count++], 64, "%s", tmp);
                    }
                }
            }
            continue;
        }
        p++;
    }

    /* Paso 2: recolectar variables de C referenciadas como operandos */
    char vars[32][64];
    int var_count = 0;
    for (const char *p = start; p < end; ) {
        size_t skip = skip_asm_comment_or_str(p, end);
        if (skip > 0) { p += skip; continue; }
        if (isdigit((unsigned char)*p)) {
            while (p < end && is_ident_char(*p)) p++;
            continue;
        }
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *s = p;
            while (p < end && is_ident_char(*p)) p++;
            size_t len = (size_t)(p - s);
            if (len > 0 && len < 64) {
                char tok[64];
                memcpy(tok, s, len);
                tok[len] = '\0';
                int is_lbl = 0;
                for (int k = 0; k < label_count; k++) {
                    if (ci_eq(tok, labels[k])) { is_lbl = 1; break; }
                }
                if (!is_lbl && !is_asm_reserved_or_color(tok)) {
                    int dup = 0;
                    for (int k = 0; k < var_count; k++) {
                        if (strcmp(vars[k], tok) == 0) { dup = 1; break; }
                    }
                    if (!dup && var_count < 32) {
                        snprintf(vars[var_count++], 64, "%s", tok);
                    }
                }
            }
            continue;
        }
        p++;
    }

    if (var_count > 0) {
        fputs("do { ", out);
        for (int k = 0; k < var_count; k++) {
            fprintf(out, "LG_ASM_BIND(%s); ", vars[k]);
        }
    }

    fputs("dos_asm(\"", out);
    for (const char *p = start; p < end; p++) {
        if (*p == '\r') continue;
        if (*p == '\\') fputs("\\\\", out);
        else if (*p == '"') fputs("\\\"", out);
        else if (*p == '\n') fputs("\\n", out);
        else fputc(*p, out);
    }

    if (var_count > 0) {
        fputs("\"); } while (0);\n", out);
    } else {
        fputs("\");\n", out);
    }
}

static int match_asm_keyword(const char *src, size_t pos, size_t len, size_t *kw_end) {
    static const char *kws[] = {"__asm", "_asm", "asm", NULL};
    if (pos > 0 && is_ident_char(src[pos - 1])) return 0;

    for (int i = 0; kws[i] != NULL; i++) {
        size_t kw_len = strlen(kws[i]);
        if (pos + kw_len <= len && strncmp(src + pos, kws[i], kw_len) == 0) {
            if (pos + kw_len < len && is_ident_char(src[pos + kw_len])) continue;
            size_t j = pos + kw_len;
            while (j < len && isspace((unsigned char)src[j])) j++;
            if (j < len && src[j] == '{') {
                *kw_end = j;
                return 1;
            }
        }
    }
    return 0;
}

static void extract_dirname(const char *path, char *out_dir, size_t cap) {
    const char *slash = strrchr(path, '/');
    if (!slash) {
        snprintf(out_dir, cap, ".");
        return;
    }
    size_t len = (size_t)(slash - path);
    if (len == 0) {
        snprintf(out_dir, cap, "/");
        return;
    }
    if (len >= cap) len = cap - 1;
    memcpy(out_dir, path, len);
    out_dir[len] = '\0';
}

static const char *match_known_header_ci(const char *name) {
    static const char *const std_headers[] = {
        "stdio.h", "stdlib.h", "string.h", "math.h", "ctype.h", "time.h",
        "float.h", "limits.h", "errno.h", "fcntl.h", "signal.h", "assert.h",
        "stdarg.h", "stddef.h", "unistd.h", "graphics.h", "conio.h", "dos.h",
        "bios.h", "alloc.h", "mem.h", "iomanip.h", "iostream.h", "fstream.h",
        "process.h", "_null.h", "_defs.h", "legacy.h", "libgraph3.h", NULL
    };
    for (int i = 0; std_headers[i] != NULL; i++) {
        if (ci_eq(name, std_headers[i])) return std_headers[i];
    }
    return NULL;
}

static int resolve_ci_relpath(const char *base_dir, const char *rel_path, char *out_rel, size_t cap) {
    char cur_dir[1024];
    snprintf(cur_dir, sizeof(cur_dir), "%s", base_dir);
    out_rel[0] = '\0';

    const char *p = rel_path;
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;

        const char *next = strchr(p, '/');
        size_t seg_len = next ? (size_t)(next - p) : strlen(p);
        char seg[256];
        if (seg_len >= sizeof(seg)) return 0;
        memcpy(seg, p, seg_len);
        seg[seg_len] = '\0';

        const char *matched_name = NULL;
        char found_name[256];
        if (strcmp(seg, ".") == 0 || strcmp(seg, "..") == 0) {
            snprintf(found_name, sizeof(found_name), "%s", seg);
            matched_name = found_name;
        } else {
            DIR *d = opendir(cur_dir);
            if (!d) return 0;
            struct dirent *ent;
            while ((ent = readdir(d)) != NULL) {
                if (ci_eq(ent->d_name, seg)) {
                    snprintf(found_name, sizeof(found_name), "%s", ent->d_name);
                    matched_name = found_name;
                    break;
                }
            }
            closedir(d);
        }

        if (!matched_name) return 0;

        size_t cur_len = strlen(cur_dir);
        snprintf(cur_dir + cur_len, sizeof(cur_dir) - cur_len, "/%s", matched_name);
        size_t out_len = strlen(out_rel);
        snprintf(out_rel + out_len, cap - out_len, "%s%s", (out_len > 0 ? "/" : ""), matched_name);

        p += seg_len;
    }
    return out_rel[0] != '\0';
}

static int try_rewrite_legacy_include(const char *src, size_t pos, size_t len, const char *src_dir,
                                      FILE *out, size_t *next_pos) {
    if (src[pos] != '#') return 0;
    size_t p = pos + 1;
    while (p < len && (src[p] == ' ' || src[p] == '\t')) p++;
    if (p + 7 > len || strncmp(src + p, "include", 7) != 0) return 0;
    p += 7;
    if (p < len && is_ident_char(src[p])) return 0;
    while (p < len && (src[p] == ' ' || src[p] == '\t')) p++;
    if (p >= len || (src[p] != '<' && src[p] != '"')) return 0;

    char open_ch = src[p++];
    char close_ch = (open_ch == '<') ? '>' : '"';
    size_t name_start = p;
    while (p < len && src[p] != close_ch && src[p] != '\n' && src[p] != '\r') p++;
    if (p >= len || src[p] != close_ch) return 0;

    size_t raw_len = p - name_start;
    if (raw_len == 0 || raw_len >= 512) return 0;
    char hdr[512];
    for (size_t k = 0; k < raw_len; k++) {
        hdr[k] = (src[name_start + k] == '\\') ? '/' : src[name_start + k];
    }
    hdr[raw_len] = '\0';

    const char *known = match_known_header_ci(hdr);
    char resolved[512];
    if (known) {
        fprintf(out, "#include %c%s%c", open_ch, known, close_ch);
        *next_pos = p + 1;
        return 1;
    }

    if (resolve_ci_relpath(src_dir, hdr, resolved, sizeof(resolved))) {
        fprintf(out, "#include \"%s\"", resolved);
        *next_pos = p + 1;
        return 1;
    }

    return 0;
}

static size_t skip_ws_and_comments(const char *src, size_t p, size_t len) {
    while (p < len) {
        if (src[p] == ' ' || src[p] == '\t' || src[p] == '\r' || src[p] == '\n') {
            p++;
        } else if (src[p] == '/' && p + 1 < len && src[p + 1] == '/') {
            p += 2;
            while (p < len && src[p] != '\n') p++;
        } else if (src[p] == '/' && p + 1 < len && src[p + 1] == '*') {
            p += 2;
            while (p + 1 < len && !(src[p] == '*' && src[p + 1] == '/')) p++;
            if (p + 1 < len) p += 2;
        } else {
            break;
        }
    }
    return p;
}

static int find_matching_paren(const char *src, size_t lparen_pos, size_t len, size_t *out_rparen) {
    int depth = 1;
    size_t p = lparen_pos + 1;
    while (p < len && depth > 0) {
        if (src[p] == '"' || src[p] == '\'') {
            char q = src[p++];
            while (p < len) {
                if (src[p] == '\\' && p + 1 < len) { p += 2; continue; }
                if (src[p++] == q) break;
            }
            continue;
        }
        if (src[p] == '(') depth++;
        else if (src[p] == ')') {
            depth--;
            if (depth == 0) {
                *out_rparen = p;
                return 1;
            }
        }
        p++;
    }
    return 0;
}

static int is_c_type_or_qual_kw(const char *tok) {
    static const char *const kws[] = {
        "int", "char", "short", "long", "float", "double", "signed", "unsigned",
        "void", "bool", "wchar_t", "auto", "struct", "class", "union", "enum",
        "typedef", "const", "volatile", "static", "extern", "inline", "virtual",
        "explicit", "friend", "mutable", "register", NULL
    };
    for (int i = 0; kws[i] != NULL; i++) {
        if (strcmp(tok, kws[i]) == 0) return 1;
    }
    return 0;
}

static int try_rewrite_legacy_main(const char *src, size_t pos, size_t len, int at_decl_boundary,
                                   FILE *out, size_t *next_pos, int *pending_main_body) {
    if (!at_decl_boundary || (pos > 0 && is_ident_char(src[pos - 1]))) return 0;

    if (pos + 4 <= len && strncmp(src + pos, "void", 4) == 0 && !is_ident_char(src[pos + 4])) {
        size_t p = skip_ws_and_comments(src, pos + 4, len);
        if (p + 4 <= len && strncmp(src + p, "main", 4) == 0 && !is_ident_char(src[p + 4])) {
            size_t lp = skip_ws_and_comments(src, p + 4, len);
            size_t rp = 0;
            if (lp < len && src[lp] == '(' && find_matching_paren(src, lp, len, &rp)) {
                size_t after = skip_ws_and_comments(src, rp + 1, len);
                if (after < len && (src[after] == '{' || src[after] == ';')) {
                    fputs("int", out);
                    *next_pos = pos + 4;
                    if (src[after] == '{') *pending_main_body = 1;
                    return 1;
                }
            }
        }
    }

    if (pos + 4 <= len && strncmp(src + pos, "main", 4) == 0 && !is_ident_char(src[pos + 4])) {
        size_t lp = skip_ws_and_comments(src, pos + 4, len);
        size_t rp = 0;
        if (lp < len && src[lp] == '(' && find_matching_paren(src, lp, len, &rp)) {
            size_t after = skip_ws_and_comments(src, rp + 1, len);
            if (after < len && src[after] == '{') {
                fputs("int main", out);
                *next_pos = pos + 4;
                *pending_main_body = 1;
                return 1;
            }
        }
    }

    return 0;
}

static int try_rewrite_legacy_const(const char *src, size_t pos, size_t len,
                                    FILE *out, size_t *next_pos) {
    if (pos > 0 && is_ident_char(src[pos - 1])) return 0;
    if (pos + 5 > len || strncmp(src + pos, "const", 5) != 0 || is_ident_char(src[pos + 5])) return 0;

    size_t p = pos + 5;
    if (p >= len || (src[p] != ' ' && src[p] != '\t')) return 0;
    while (p < len && (src[p] == ' ' || src[p] == '\t')) p++;

    size_t id_start = p;
    if (p >= len || (!isalpha((unsigned char)src[p]) && src[p] != '_')) return 0;
    while (p < len && is_ident_char(src[p])) p++;
    size_t id_len = p - id_start;
    if (id_len == 0 || id_len >= 128) return 0;

    char ident[128];
    memcpy(ident, src + id_start, id_len);
    ident[id_len] = '\0';
    if (is_c_type_or_qual_kw(ident)) return 0;

    size_t eq = p;
    while (eq < len && (src[eq] == ' ' || src[eq] == '\t')) eq++;
    if (eq >= len || src[eq] != '=' || (eq + 1 < len && src[eq + 1] == '=')) return 0;

    fprintf(out, "const int %s", ident);
    *next_pos = p;
    return 1;
}

int main(int argc, char **argv) {
    int legacy_mode = 0;
    const char *in_path = NULL;
    const char *out_path = NULL;

    for (int a = 1; a < argc; a++) {
        if (strcmp(argv[a], "--legacy") == 0) {
            legacy_mode = 1;
        } else if (!in_path) {
            in_path = argv[a];
        } else if (!out_path) {
            out_path = argv[a];
        } else {
            fprintf(stderr, "Uso: %s [--legacy] <entrada> <salida>\n", argv[0]);
            return 1;
        }
    }

    if (!in_path || !out_path) {
        fprintf(stderr, "Uso: %s [--legacy] <entrada> <salida>\n", argv[0]);
        return 1;
    }

    size_t len = 0;
    char *src = read_entire_file(in_path, &len);
    if (!src) {
        fprintf(stderr, "Error: no se pudo leer '%s'\n", in_path);
        return 1;
    }

    FILE *out = fopen(out_path, "wb");
    if (!out) {
        fprintf(stderr, "Error: no se pudo escribir '%s'\n", out_path);
        free(src);
        return 1;
    }

    char src_dir[1024];
    extract_dirname(in_path, src_dir, sizeof(src_dir));

    if (legacy_mode) {
        fputs("#ifndef LIBGRAPH3_LEGACY\n#define LIBGRAPH3_LEGACY 1\n#endif\n#include <legacy.h>\n", out);
        emit_line_directive(out, 1, in_path);
    }

    int line = 1;
    int at_line_start = 1;
    int at_decl_boundary = 1;
    int pending_main_body = 0;
    int in_void_main_body = 0;
    int main_brace_depth = 0;

    size_t i = 0;
    while (i < len) {
        /* 1. Preservar cadenas y caracteres literales */
        if (src[i] == '"' || src[i] == '\'') {
            char q = src[i];
            fputc(src[i++], out);
            while (i < len) {
                if (src[i] == '\n') line++;
                fputc(src[i], out);
                if (src[i] == '\\' && i + 1 < len) {
                    i++;
                    if (src[i] == '\n') line++;
                    fputc(src[i++], out);
                    continue;
                }
                if (src[i++] == q) break;
            }
            at_line_start = 0;
            at_decl_boundary = 0;
            continue;
        }

        /* 2. Preservar comentarios // */
        if (src[i] == '/' && i + 1 < len && src[i + 1] == '/') {
            while (i < len && src[i] != '\n') fputc(src[i++], out);
            at_line_start = 0;
            continue;
        }

        /* 3. Preservar comentarios de bloque */
        if (src[i] == '/' && i + 1 < len && src[i + 1] == '*') {
            fputc(src[i++], out);
            fputc(src[i++], out);
            while (i < len) {
                if (src[i] == '\n') line++;
                if (src[i] == '*' && i + 1 < len && src[i + 1] == '/') {
                    fputc(src[i++], out);
                    fputc(src[i++], out);
                    break;
                }
                fputc(src[i++], out);
            }
            at_line_start = 0;
            continue;
        }

        /* 4. Modo --legacy: resolver #include insensible a mayúsculas/minúsculas */
        if (legacy_mode && at_line_start && src[i] == '#') {
            size_t next_i = i;
            if (try_rewrite_legacy_include(src, i, len, src_dir, out, &next_i)) {
                i = next_i;
                at_line_start = 0;
                at_decl_boundary = 0;
                continue;
            }
        }

        /* 5. Detectar bloque asm { ... } estilo Turbo C */
        size_t brace_pos = 0;
        if (match_asm_keyword(src, i, len, &brace_pos)) {
            for (size_t k = i; k <= brace_pos; k++) {
                if (src[k] == '\n') line++;
            }
            size_t body_start = brace_pos + 1;
            size_t p = body_start;
            int depth = 1;
            while (p < len && depth > 0) {
                if (src[p] == '"' || src[p] == '\'') {
                    char q = src[p++];
                    while (p < len) {
                        if (src[p] == '\n') line++;
                        if (src[p] == '\\' && p + 1 < len) { p += 2; continue; }
                        if (src[p++] == q) break;
                    }
                    continue;
                }
                if (src[p] == '/' && p + 1 < len && src[p + 1] == '/') {
                    while (p < len && src[p] != '\n') p++;
                    continue;
                }
                if (src[p] == '/' && p + 1 < len && src[p + 1] == '*') {
                    p += 2;
                    while (p + 1 < len && !(src[p] == '*' && src[p + 1] == '/')) {
                        if (src[p] == '\n') line++;
                        p++;
                    }
                    if (p + 1 < len) p += 2;
                    continue;
                }
                if (src[p] == '\n') line++;
                if (src[p] == '{') depth++;
                else if (src[p] == '}') depth--;
                p++;
            }

            size_t body_end = (depth == 0) ? (p - 1) : p;
            emit_escaped_asm_string(out, src + body_start, src + body_end);
            emit_line_directive(out, line, in_path);
            i = p;
            at_line_start = 1;
            at_decl_boundary = 1;
            continue;
        }

        /* 6. Modo --legacy: void main(), main(), const X = ... y return; en main */
        if (legacy_mode) {
            size_t next_i = i;
            if (!in_void_main_body &&
                try_rewrite_legacy_main(src, i, len, at_decl_boundary, out, &next_i, &pending_main_body)) {
                i = next_i;
                at_line_start = 0;
                at_decl_boundary = 0;
                continue;
            }
            if (try_rewrite_legacy_const(src, i, len, out, &next_i)) {
                i = next_i;
                at_line_start = 0;
                at_decl_boundary = 0;
                continue;
            }
            if (in_void_main_body && (i == 0 || !is_ident_char(src[i - 1])) &&
                i + 6 <= len && strncmp(src + i, "return", 6) == 0 && !is_ident_char(src[i + 6])) {
                size_t p = i + 6;
                while (p < len && (src[p] == ' ' || src[p] == '\t' || src[p] == '\r')) p++;
                if (p < len && src[p] == ';') {
                    fputs("return 0;", out);
                    i = p + 1;
                    at_line_start = 0;
                    at_decl_boundary = 1;
                    continue;
                }
            }
        }

        char ch = src[i++];
        fputc(ch, out);

        if (ch == '\n') {
            line++;
            at_line_start = 1;
            at_decl_boundary = 1;
        } else if (ch == ' ' || ch == '\t' || ch == '\r') {
            /* conservar at_line_start y at_decl_boundary */
        } else {
            at_line_start = 0;
            if (ch == '{') {
                if (pending_main_body) {
                    pending_main_body = 0;
                    in_void_main_body = 1;
                    main_brace_depth = 1;
                } else if (in_void_main_body) {
                    main_brace_depth++;
                }
                at_decl_boundary = 1;
            } else if (ch == '}') {
                if (in_void_main_body) {
                    main_brace_depth--;
                    if (main_brace_depth <= 0) {
                        in_void_main_body = 0;
                        main_brace_depth = 0;
                    }
                }
                at_decl_boundary = 1;
            } else {
                at_decl_boundary = (ch == ';');
            }
        }
    }

    fclose(out);
    free(src);
    return 0;
}
