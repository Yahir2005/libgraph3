#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_ident_char(int c) {
    return isalnum((unsigned char)c) || c == '_';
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

static void emit_escaped_asm_string(FILE *out, const char *start, const char *end) {
    fputs("dos_asm(\"", out);
    for (const char *p = start; p < end; p++) {
        if (*p == '\r') continue;
        if (*p == '\\') fputs("\\\\", out);
        else if (*p == '"') fputs("\\\"", out);
        else if (*p == '\n') fputs("\\n", out);
        else fputc(*p, out);
    }
    fputs("\");\n", out);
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

    if (legacy_mode) {
        /* Escenario reservado para futuras transformaciones del modo --legacy */
        fprintf(out, "#ifndef LIBGRAPH3_LEGACY\n#define LIBGRAPH3_LEGACY 1\n#endif\n#line 1 \"%s\"\n", in_path);
    }

    int line = 1;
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
            continue;
        }

        /* 2. Preservar comentarios // */
        if (src[i] == '/' && i + 1 < len && src[i + 1] == '/') {
            while (i < len && src[i] != '\n') fputc(src[i++], out);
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
            continue;
        }

        /* 4. Detectar bloque asm { ... } estilo Turbo C */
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
                if (src[p] == '\n') line++;
                if (src[p] == '{') depth++;
                else if (src[p] == '}') depth--;
                p++;
            }

            size_t body_end = (depth == 0) ? (p - 1) : p;
            emit_escaped_asm_string(out, src + body_start, src + body_end);
            fprintf(out, "#line %d \"%s\"\n", line, argv[1]);
            i = p;
            continue;
        }

        if (src[i] == '\n') line++;
        fputc(src[i++], out);
    }

    fclose(out);
    free(src);
    return 0;
}
