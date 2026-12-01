/*
 * 13_legacy_sonido_teclado.c
 * --------------------------
 * Demuestra las mejoras de compatibilidad MS-DOS / Turbo C++:
 *  - Sintetizador PC Speaker real con sound(freq) / nosound() en SDL3
 *  - Teclado DOS completo: letras, '+', '-', 'f', flechas (0 + scancode) y F1-F12
 *  - Dibujo progresivo visible con delay()
 *
 * Compilación:
 *   cgraph examples/13_legacy_sonido_teclado.c -o 13_legacy_sonido_teclado
 *   (o con modo legacy: cgraph --legacy examples/13_legacy_sonido_teclado.c)
 */

#include <graphics.h>
#include <dos.h>
#include <conio.h>
#include <stdio.h>

static void tocar_nota(int freq, int ms) {
    sound(freq);
    delay(ms);
    nosound();
}

int main(void) {
    int gd = DETECT, gm = 0;
    initgraph(&gd, &gm, "");

    int x = getmaxx() / 2;
    int y = getmaxy() / 2;
    int radio = 40;
    int relleno = 0;
    int freq_actual = 440;
    char ultima_tecla[128] = "Presiona flechas, +, -, f, 1-7 (piano), F1 (melodia), ESC para salir";

    /* Pequeña animación progresiva de entrada (verifica delay() paso a paso) */
    cleardevice();
    setcolor(LIGHTCYAN);
    outtextxy(20, 20, "Iniciando demo DOS: sonido PC Speaker + teclado extendido...");
    for (int i = 0; i < 40; ++i) {
        putpixel(80 + i * 12, 60, LIGHTGREEN);
        delay(15);
    }

    int running = 1;
    while (running) {
        cleardevice();

        setcolor(WHITE);
        outtextxy(20, 18, "Demo Compatibilidad MS-DOS: sound()/nosound() + Teclado DOS");
        setcolor(YELLOW);
        outtextxy(20, 42, ultima_tecla);

        setcolor(LIGHTGRAY);
        outtextxy(20, 68, "Controles: Flechas=Mover | +/-=Tamano | f=Relleno | 1..7=Notas | F1=Fanfarria | ESC=Salir");

        /* Dibujar figura interactiva */
        if (relleno) {
            setfillstyle(SOLID_FILL, BLUE);
            fillellipse(x, y, radio, radio);
        }
        setcolor(LIGHTCYAN);
        circle(x, y, radio);

        char estado[128];
        snprintf(estado, sizeof(estado),
                 "Posicion: (%d, %d) | Radio: %d | Relleno(f): %s | Ultima freq: %d Hz",
                 x, y, radio, relleno ? "SI" : "NO", freq_actual);
        setcolor(LIGHTGREEN);
        outtextxy(20, getmaxy() - 30, estado);

        int ch = getch();
        if (ch == 0) {
            /* Tecla extendida DOS (prefijo 0 + scan code) */
            int sc = getch();
            switch (sc) {
                case 72: y -= 15; snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla extendida: FLECHA ARRIBA (0, 72)"); break;
                case 80: y += 15; snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla extendida: FLECHA ABAJO (0, 80)"); break;
                case 75: x -= 15; snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla extendida: FLECHA IZQUIERDA (0, 75)"); break;
                case 77: x += 15; snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla extendida: FLECHA DERECHA (0, 77)"); break;
                case 59: /* F1 */
                    snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla F1 (0, 59): Reproduciendo fanfarria PC Speaker...");
                    tocar_nota(523, 90);
                    tocar_nota(659, 90);
                    tocar_nota(784, 90);
                    tocar_nota(1046, 180);
                    freq_actual = 1046;
                    break;
                default:
                    snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla extendida DOS: prefijo 0, scancode %d", sc);
                    break;
            }
        } else {
            if (ch == 27) {
                running = 0;
            } else if (ch == '+' || ch == '=') {
                if (radio < 160) radio += 8;
                freq_actual = 660;
                tocar_nota(freq_actual, 40);
                snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla '+': radio aumentado a %d", radio);
            } else if (ch == '-') {
                if (radio > 12) radio -= 8;
                freq_actual = 330;
                tocar_nota(freq_actual, 40);
                snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla '-': radio reducido a %d", radio);
            } else if (ch == 'f' || ch == 'F') {
                relleno = !relleno;
                freq_actual = relleno ? 587 : 440;
                tocar_nota(freq_actual, 50);
                snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla 'f': relleno alternado");
            } else if (ch >= '1' && ch <= '7') {
                static const int escala[7] = { 262, 294, 330, 349, 392, 440, 494 };
                static const char *nombres[7] = { "Do", "Re", "Mi", "Fa", "Sol", "La", "Si" };
                int idx = ch - '1';
                freq_actual = escala[idx];
                snprintf(ultima_tecla, sizeof(ultima_tecla),
                         "Nota '%c' (%s - %d Hz) via sound()/nosound()",
                         ch, nombres[idx], freq_actual);
                tocar_nota(freq_actual, 140);
            } else {
                snprintf(ultima_tecla, sizeof(ultima_tecla), "Tecla ASCII: '%c' (codigo %d)",
                         (ch >= 32 && ch <= 126) ? ch : '?', ch);
            }
        }
    }

    nosound();
    closegraph();
    return 0;
}
