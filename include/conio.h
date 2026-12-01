#ifndef LIBGRAPH3_CONIO_H
#define LIBGRAPH3_CONIO_H

/* Cabecera puente de compatibilidad para códigos Turbo C (#include <conio.h>) */
#include "_defs.h"
#include "libgraph3.h"

#define _NOCURSOR      0
#define _SOLIDCURSOR   1
#define _NORMALCURSOR  2

struct text_info {
    unsigned char winleft;
    unsigned char wintop;
    unsigned char winright;
    unsigned char winbottom;
    unsigned char attribute;
    unsigned char normattr;
    unsigned char currmode;
    unsigned char screenheight;
    unsigned char screenwidth;
    unsigned char curx;
    unsigned char cury;
};

enum text_modes { LASTMODE = -1, BW40 = 0, C40, BW80, C80, MONO = 7, C4350 = 64 };

#ifdef __cplusplus
extern "C" {
#endif

/* kbhit() y getch() ya provienen de libgraph3.h */
int getche(void);
void clrscr(void);
void clreol(void);
void gotoxy(int x, int y);
int wherex(void);
int wherey(void);
void textcolor(int newcolor);
void textbackground(int newcolor);
void textattr(int newattr);
int putch(int c);
int cputs(const char *str);
int cprintf(const char *format, ...);
int ungetch(int ch);
void highvideo(void);
void lowvideo(void);
void normvideo(void);
void _setcursortype(int cur_t);
void window(int left, int top, int right, int bottom);
void gettextinfo(struct text_info *r);

#ifndef LIBGRAPH3_PORT_DEFS
#define LIBGRAPH3_PORT_DEFS
unsigned char inportb(int portid);
void outportb(int portid, unsigned char value);
int inport(int portid);
void outport(int portid, int value);
#define inp(p)     ((int)inportb(p))
#define outp(p, v) (outportb((p), (unsigned char)(v)), (int)(v))
#endif

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LIBGRAPH3_CONIO_H */
