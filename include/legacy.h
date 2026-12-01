#ifndef LIBGRAPH3_LEGACY_H
#define LIBGRAPH3_LEGACY_H

#include "_defs.h"
#ifdef __cplusplus
#include <cstdio>
#include <cstdlib>
extern "C" {
#else
#include <stdio.h>
#include <stdlib.h>
#endif

#ifndef LIBGRAPH3_TURBOC_CORE_HELPERS
#define LIBGRAPH3_TURBOC_CORE_HELPERS
char *itoa(int value, char *str, int base);
char *dos_gets(char *str);
void dos_sleep(unsigned int seconds);
void dos_randomize(void);
int dos_random(int n);
void sound(unsigned int frequency);
void nosound(void);
void dos_asm(const char *code);
#define randomize() dos_randomize()
#define random(n)   dos_random((int)(n))
#ifndef gets
#define gets(s)     dos_gets(s)
#endif
#endif

#ifdef __cplusplus
}
#endif

#endif /* LIBGRAPH3_LEGACY_H */
