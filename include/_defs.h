#ifndef LIBGRAPH3_DEFS_H
#define LIBGRAPH3_DEFS_H

/* Modificadores de puntero segmentado de 16 bits (MS-DOS) anulados en 32/64 bits */
#ifndef far
#define far
#endif
#ifndef near
#define near
#endif
#ifndef huge
#define huge
#endif
#ifndef _Cdecl
#define _Cdecl
#endif
#ifndef cdecl
#define cdecl
#endif

#ifndef LIBGRAPH3_ASM_BIND_HELPERS
#define LIBGRAPH3_ASM_BIND_HELPERS
#ifdef __cplusplus
extern "C" {
#endif
void dos_asm(const char *code);
void dos_asm_bind_str(const char *name, const char *str);
void dos_asm_bind_int(const char *name, int value);
#ifdef __cplusplus
}
inline void lg_asm_bind_auto(const char *name, const char *str) { dos_asm_bind_str(name, str); }
inline void lg_asm_bind_auto(const char *name, char *str) { dos_asm_bind_str(name, str); }
inline void lg_asm_bind_auto(const char *name, long long val) { dos_asm_bind_int(name, (int)val); }
#define LG_ASM_BIND(v) lg_asm_bind_auto(#v, (v))
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
static inline void lg_asm_bind_i(const char *n, long long v) { dos_asm_bind_int(n, (int)v); }
#define LG_ASM_BIND(v) _Generic((v), \
    char *: dos_asm_bind_str, \
    const char *: dos_asm_bind_str, \
    default: lg_asm_bind_i)(#v, (v))
#else
#define LG_ASM_BIND(v) dos_asm_bind_int(#v, (int)(long)(v))
#endif
#endif

#endif /* LIBGRAPH3_DEFS_H */
