#ifndef LIBGRAPH3_BIOS_H
#define LIBGRAPH3_BIOS_H

/* Cabecera puente para códigos Turbo C/C++ que usan #include <bios.h> */
#include "_defs.h"

#define _KEYBRD_READ         0
#define _NKEYBRD_READ        0x10
#define _KEYBRD_READY        1
#define _NKEYBRD_READY       0x11
#define _KEYBRD_SHIFTSTATUS  2
#define _NKEYBRD_SHIFTSTATUS 0x12

#ifdef __cplusplus
extern "C" {
#endif

int bioskey(int cmd);
unsigned int _bios_keybrd(unsigned int cmd);

#ifdef __cplusplus
}
#endif

#endif /* LIBGRAPH3_BIOS_H */
