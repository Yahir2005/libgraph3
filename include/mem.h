#ifndef LIBGRAPH3_MEM_H
#define LIBGRAPH3_MEM_H

/* Cabecera puente para códigos Turbo C/C++ que usan #include <mem.h> */
#include "_defs.h"
#include "_null.h"

#ifdef __cplusplus
#include <cstring>
#else
#include <string.h>
#endif

#ifndef movmem
#define movmem(src, dest, len) memmove((dest), (src), (len))
#define setmem(dest, len, val) memset((dest), (val), (len))
#endif

#endif /* LIBGRAPH3_MEM_H */
