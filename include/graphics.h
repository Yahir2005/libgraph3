#ifndef LIBGRAPH3_GRAPHICS_H
#define LIBGRAPH3_GRAPHICS_H

/* Cabecera puente de compatibilidad para códigos BGI clásicos (#include <graphics.h>) */
#include "_defs.h"
#include "libgraph3.h"
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

/* Patrones de relleno BGI adicionales (mapeados a relleno sólido en SDL3) */
#ifndef LINE_FILL
#define LINE_FILL       2
#define LTSLASH_FILL    3
#define SLASH_FILL      4
#define BKSLASH_FILL    5
#define LTBKSLASH_FILL  6
#define HATCH_FILL      7
#define XHATCH_FILL     8
#define INTERLEAVE_FILL 9
#define WIDE_DOT_FILL   10
#define CLOSE_DOT_FILL  11
#define USER_FILL       12
#endif

/* Modos de putimage BGI */
#ifndef XOR_PUT
#define XOR_PUT 1
#define OR_PUT  2
#define AND_PUT 3
#define NOT_PUT 4
#endif

#ifndef LIBGRAPH3_TURBOC_HELPERS
#define LIBGRAPH3_TURBOC_HELPERS
#ifdef __cplusplus
extern "C" {
#endif
char *itoa(int value, char *str, int base);
void dos_sleep(unsigned int seconds);
void dos_randomize(void);
int dos_random(int n);
#ifdef __cplusplus
}
#endif
#define sleep(s)    dos_sleep((unsigned int)(s))
#define randomize() dos_randomize()
#define random(n)   dos_random((int)(n))
#endif

#endif /* LIBGRAPH3_GRAPHICS_H */
