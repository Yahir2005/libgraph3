#ifndef LIBGRAPH3_ALLOC_H
#define LIBGRAPH3_ALLOC_H

/* Cabecera puente para códigos Turbo C/C++ que usan #include <alloc.h> */
#include "_defs.h"
#include "_null.h"

#ifdef __cplusplus
#include <cstdlib>
#else
#include <stdlib.h>
#endif

#ifndef farmalloc
#define farmalloc   malloc
#define farcalloc   calloc
#define farrealloc  realloc
#define farfree     free
#define coreleft()  (655360UL)
#define farcoreleft() (655360UL)
#endif

#endif /* LIBGRAPH3_ALLOC_H */
