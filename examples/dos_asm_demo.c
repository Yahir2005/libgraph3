#include <libgraph3.h>
#include <dos.h>

int main(void) {
    initwindow(640, 480, "Compatibilidad Turbo C <dos.h> y bloques ASM");

    setbkcolor(BLACK);
    cleardevice();

    /* 1. Escribir texto en posicion (fila=2, col=4) usando BIOS INT 10h (AH=02h / AH=0Eh) */
    ASM(
        mov ah, 02h
        mov dh, 2
        mov dl, 4
        int 10h

        mov bl, YELLOW
        mov ah, 0Eh
        mov al, 'H'
        int 10h
        mov al, 'o'
        int 10h
        mov al, 'l'
        int 10h
        mov al, 'a'
        int 10h
        mov al, '!'
        int 10h
    );

    /* 2. Escribir cadena terminada en '$' usando DOS INT 21h (AH=09h) */
    setcolor(LIGHTCYAN);
    ASM(
        mov ah, 02h
        mov dh, 4
        mov dl, 4
        int 10h

        mov dx, "Texto dibujado via INT 21h (AH=09h)$"
        mov ah, 09h
        int 21h
    );

    /* 3. Dibujar una linea horizontal de pixeles con un bucle ASM e INT 10h (AH=0Ch) */
    ASM(
        mov ah, 0Ch
        mov al, LIGHTGREEN
        mov cx, 100
        mov dx, 180
    bucle_pixeles:
        int 10h
        inc cx
        cmp cx, 300
        jnz bucle_pixeles
    );

    /* 4. Escribir pixeles directamente en memoria VGA A000h (Modo 13h: 320x200) */
    ASM(
        mov ax, 0A000h
        mov es, ax
        mov di, 38450   /* y = 120, x = 50 -> 120*320 + 50 */
        mov al, LIGHTRED
        mov cx, 80
        rep stosb
    );

    /* 5. Uso clasico de int86() en C */
    union REGS regs;
    regs.h.ah = 0x0C;
    regs.h.al = WHITE;
    for (int x = 100; x < 300; x += 4) {
        regs.x.cx = (unsigned short)x;
        regs.x.dx = 200;
        int86(0x10, &regs, &regs);
    }

    setcolor(LIGHTGRAY);
    outtextxy(40, 420, "Presiona cualquier tecla para salir...");
    getch();

    closegraph();
    return 0;
}
