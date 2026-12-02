/*
 * 14_ui_sin_bucle.c
 * -----------------
 * Demuestra el Modo Retenido opcional de libgraph3 (ui_add_* + ui_run()):
 * permite crear formularios e interfaces completas con checkbox, slider,
 * progressbar, textfield, combobox, spinner y botones SIN escribir ningún
 * bucle while manual ni gestionar kbhit(), foco TAB o z-order de popups.
 *
 * Compilación:
 *   cgraph examples/14_ui_sin_bucle.c -o 14_ui_sin_bucle
 */

#include <libgraph3.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char nombre[64];
    char fecha[16];
    int relleno;
    int mostrar_ejes;
    int brillo;     /* Enlazado al slider y progressbar (0..100) */
    int anillos;    /* Enlazado al spinner (1..8) */
    int color_sel;  /* Enlazado al buttongroup */
    int figura_sel; /* Enlazado al combobox */
    int lbl_estado; /* ID del label de estado para actualizarlo con ui_set_text() */
} AppState;

static const int g_colores[3] = { LIGHTCYAN, YELLOW, LIGHTGREEN };
static const char *g_figuras[3] = { "Circulo", "Cuadrado", "Diana" };

static void actualizar_estado(void *ud) {
    AppState *st = (AppState *)ud;
    char msg[160];
    snprintf(msg, sizeof(msg),
             "Usuario: %s | Figura: %s | Escala: %d%% | Anillos: %d | Relleno: %s",
             st->nombre[0] ? st->nombre : "(sin nombre)",
             g_figuras[st->figura_sel],
             st->brillo,
             st->anillos,
             st->relleno ? "SI" : "NO");
    ui_set_text(st->lbl_estado, msg);
}

static void on_aplicar(void *ud) {
    AppState *st = (AppState *)ud;
    char msg[160];
    snprintf(msg, sizeof(msg),
             "Configuracion guardada para '%s' (fecha: %s).",
             st->nombre[0] ? st->nombre : "Invitado",
             st->fecha[0] ? st->fecha : "N/A");
    ui_set_text(st->lbl_estado, msg);
}

static void on_salir(void *ud) {
    (void)ud;
    ui_quit();
}

/* Callback opcional para mezclar dibujo BGI personalizado con widgets retenidos */
static void on_dibujar_preview(void *ud) {
    AppState *st = (AppState *)ud;

    /* Encabezado superior */
    setfillstyle(SOLID_FILL, COLOR(24, 52, 92));
    bar(0, 0, 900, 48);
    settextstyle(SMALL_FONT, HORIZ_DIR, 6);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    setcolor(WHITE);
    outtextxy(20, 24, "LibGraph3 - Interfaz sin bucle while (ui_run)");

    /* Vista previa BGI en el lado derecho */
    int px1 = 480, py1 = 96, px2 = 862, py2 = 430;
    setfillstyle(SOLID_FILL, COLOR(16, 24, 38));
    bar(px1, py1, px2, py2);
    setcolor(DARKGRAY);
    rectangle(px1, py1, px2, py2);

    int cx = (px1 + px2) / 2;
    int cy = (py1 + py2) / 2;

    if (st->mostrar_ejes) {
        setcolor(COLOR(48, 64, 92));
        line(px1 + 10, cy, px2 - 10, cy);
        line(cx, py1 + 10, cx, py2 - 10);
    }

    int radio = 20 + (st->brillo * 110) / 100;
    int col = g_colores[st->color_sel % 3];

    if (st->relleno) {
        setfillstyle(SOLID_FILL, COLOR(26, 70, 118));
        if (st->figura_sel == 1) {
            bar(cx - radio, cy - radio, cx + radio, cy + radio);
        } else {
            fillellipse(cx, cy, radio, radio);
        }
    }

    setcolor(col);
    for (int i = 0; i < st->anillos; i++) {
        int r = radio - i * (radio / (st->anillos + 1));
        if (r < 6) break;
        if (st->figura_sel == 1) {
            rectangle(cx - r, cy - r, cx + r, cy + r);
        } else {
            circle(cx, cy, r);
        }
    }
}

int main(void) {
    initwindow(900, 560, "14 - UI Retenida Sin Bucle While (libgraph3)");

    AppState st;
    memset(&st, 0, sizeof(st));
    st.relleno = 1;
    st.mostrar_ejes = 1;
    st.brillo = 65;
    st.anillos = 3;
    st.color_sel = 0;
    st.figura_sel = 0;

    static const char *colores_lbl[] = { "Cyan", "Amarillo", "Verde" };

    ui_set_background(COLOR(238, 242, 247));
    ui_set_draw_callback(on_dibujar_preview, &st);

    /* Panel izquierdo de controles (declarativo, sin bucle while) */
    ui_add_panel(20, 64, 446, 482, "Controles Reactivos");

    ui_add_label(38, 98, "Nombre (escribe rapido sin perder letras):", BLACK);
    int id_nombre = ui_add_textfield(38, 118, 390, st.nombre, sizeof(st.nombre));
    ui_set_focus(id_nombre);

    ui_add_label(38, 158, "Fecha (DD/MM/AAAA):", BLACK);
    ui_add_formattedfield(38, 178, 180, st.fecha, sizeof(st.fecha), LG_FMT_DATE);

    ui_add_label(234, 158, "Anillos:", BLACK);
    ui_add_spinner(234, 179, 120, &st.anillos, 1, 8, 1, actualizar_estado, &st);

    /* ComboBox declarado antes que controles inferiores: ui_run() lo dibuja arriba */
    ui_add_label(38, 218, "Figura:", BLACK);
    ui_add_combobox(38, 238, 180, g_figuras, 3, &st.figura_sel, actualizar_estado, &st);

    ui_add_checkbox(234, 244, "Relleno", &st.relleno, actualizar_estado, &st);

    ui_add_separator(38, 280, 390, 0);

    ui_add_slider(38, 296, 290, "Escala (%)", &st.brillo, actualizar_estado, &st);
    ui_add_progressbar(38, 344, 428, 368, &st.brillo);

    ui_add_label(38, 382, "Color de trazo:", BLACK);
    ui_add_buttongroup(38, 404, colores_lbl, 3, &st.color_sel, 1, actualizar_estado, &st);

    ui_add_togglebutton(38, 438, 178, 470, "Ejes Guia", &st.mostrar_ejes, actualizar_estado, &st);
    ui_add_button(194, 438, 312, 470, "Guardar", on_aplicar, &st);
    ui_add_button(326, 438, 428, 470, "Salir", on_salir, NULL);

    /* Etiqueta del panel derecho y barra de estado inferior */
    ui_add_label(480, 72, "Vista previa BGI en vivo (callback ui_set_draw_callback):", COLOR(24, 52, 92));
    ui_add_panel(20, 496, 880, 544, "");
    st.lbl_estado = ui_add_label(34, 514, "Listo - usa TAB para cambiar foco, ESC o 'Salir' para cerrar.", COLOR(20, 50, 90));

    /* Un solo llamado reemplaza todo el bucle while/cleardevice/kbhit/delay */
    ui_run();

    closegraph();
    return 0;
}
