#ifndef LIBGRAPH3_DOS_H
#define LIBGRAPH3_DOS_H

#include "_defs.h"
#include "libgraph3.h"
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#ifdef __cplusplus
#include <string>
extern "C" {
#endif

/* ============================================================================
 * Estructuras de registros x86 de 16 bits compatibles con Turbo C <dos.h>
 * ============================================================================ */

struct WORDREGS {
    unsigned short ax;
    unsigned short bx;
    unsigned short cx;
    unsigned short dx;
    unsigned short si;
    unsigned short di;
    unsigned short cflag;
    unsigned short flags;
};

struct BYTEREGS {
    unsigned char al, ah;
    unsigned char bl, bh;
    unsigned char cl, ch;
    unsigned char dl, dh;
};

union REGS {
    struct WORDREGS x;
    struct BYTEREGS h;
};

struct SREGS {
    unsigned short es;
    unsigned short cs;
    unsigned short ss;
    unsigned short ds;
};

/* Macros clásicas de puntero lejano (Far Pointer) 16:16 */
#define MK_FP(seg, off) ((unsigned long)(((unsigned long)(seg) << 16) | ((unsigned short)(off))))
#define FP_SEG(fp)      ((unsigned short)(((unsigned long)(fp)) >> 16))
#define FP_OFF(fp)      ((unsigned short)((unsigned long)(fp)))

/* ============================================================================
 * Interrupciones BIOS / DOS y acceso a memoria de video (emulados vía libgraph3)
 * ============================================================================ */

int int86(int intno, union REGS *inregs, union REGS *outregs);
int int86x(int intno, union REGS *inregs, union REGS *outregs, struct SREGS *segregs);
void geninterrupt(int intno);

void pokeb(unsigned short segment, unsigned short offset, unsigned char value);
void poke(unsigned short segment, unsigned short offset, unsigned short value);
unsigned char peekb(unsigned short segment, unsigned short offset);
unsigned short peek(unsigned short segment, unsigned short offset);

void sound(unsigned int frequency);
void nosound(void);

struct date {
    int da_year;
    char da_day;
    char da_mon;
};

struct time {
    unsigned char ti_min;
    unsigned char ti_hour;
    unsigned char ti_hund;
    unsigned char ti_sec;
};

void dos_getdate(struct date *datep);
#define getdate(p) dos_getdate(p)
void gettime(struct time *timep);

#ifndef LIBGRAPH3_PORT_DEFS
#define LIBGRAPH3_PORT_DEFS
unsigned char inportb(int portid);
void outportb(int portid, unsigned char value);
int inport(int portid);
void outport(int portid, int value);
#define inp(p)     ((int)inportb(p))
#define outp(p, v) (outportb((p), (unsigned char)(v)), (int)(v))
#endif

#ifndef LIBGRAPH3_TURBOC_HELPERS
#define LIBGRAPH3_TURBOC_HELPERS
char *itoa(int value, char *str, int base);
void dos_sleep(unsigned int seconds);
void dos_randomize(void);
int dos_random(int n);
#define sleep(s)    dos_sleep((unsigned int)(s))
#define randomize() dos_randomize()
#define random(n)   dos_random((int)(n))
#endif

/* ============================================================================
 * Intérprete de bloques asm {} estilo Turbo C (INT 10h, INT 21h, INT 33h, VGA)
 * ============================================================================ */

void dos_asm(const char *code);
void dos_asm_set_reg(const char *reg_name, unsigned short value);
unsigned short dos_asm_get_reg(const char *reg_name);
void dos_asm_bind_str(const char *name, const char *str);
void dos_asm_bind_int(const char *name, int value);
void dos_asm_reset(void);

/* Macro portable para gcc/g++ sin necesidad de pre-traductor */
#define ASM(...)         dos_asm(#__VA_ARGS__)
#define ASM_EXEC(...)    dos_asm(#__VA_ARGS__)
#define ASM_BIND_INT(v)  dos_asm_bind_int(#v, (int)(v))
#define ASM_BIND_STR(v)  dos_asm_bind_str(#v, (v))

#ifdef __cplusplus
} /* extern "C" */

inline void dos_asm(const std::string& code) {
    dos_asm(code.c_str());
}
#endif

#endif /* LIBGRAPH3_DOS_H */
