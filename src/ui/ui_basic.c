#include "../internal.h"
#include <stdio.h>

void lg_ui_save_state(LGUIState *state, float ui_font_size) {
    state->color = lg_current_color;
    state->fill_color = lg_current_fill_color;
    state->fill_pattern = lg_current_fill_pattern;
    state->text_horiz = lg_current_text_horiz;
    state->text_vert = lg_current_text_vert;
    state->text_size = lg_current_text_size;
    if (lg_default_font) {
        TTF_SetFontSize(lg_default_font, ui_font_size);
    }
}

void lg_ui_restore_state(const LGUIState *state) {
    setcolor(state->color);
    setfillstyle(state->fill_pattern, state->fill_color);
    settextjustify(state->text_horiz, state->text_vert);
    if (lg_default_font) {
        TTF_SetFontSize(lg_default_font, (float)state->text_size);
    }
}

int button(int left, int top, int right, int bottom, const char *text) {
    LGUIState state;
    lg_ui_save_state(&state, 16.0f);

    setfillstyle(SOLID_FILL, LIGHTGRAY);
    bar(left, top, right, bottom);

    setcolor(WHITE);
    line(left, top, right, top);
    line(left, top, left, bottom);

    setcolor(DARKGRAY);
    line(right, bottom, right, top);
    line(right, bottom, left, bottom);

    setcolor(BLACK);
    int cx = left + ((right - left) / 2);
    int cy = top + ((bottom - top) / 2);

    settextjustify(CENTER_TEXT, CENTER_TEXT);
    outtextxy(cx, cy, text);

    lg_ui_restore_state(&state);

    if (ismouseclick()) {
        if (lg_mouse_x >= left && lg_mouse_x <= right && lg_mouse_y >= top && lg_mouse_y <= bottom) {
            clearmouseclick();
            return 1;
        }
    }

    return 0;
}

int checkbox(int x, int y, const char *text, int *estado) {
    int w = 16, h = 16;
    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    setfillstyle(SOLID_FILL, WHITE);
    bar(x, y, x + w, y + h);

    setcolor(DARKGRAY);
    line(x, y, x + w, y);
    line(x, y, x, y + h);
    setcolor(LIGHTGRAY);
    line(x + w, y + h, x + w, y);
    line(x + w, y + h, x, y + h);

    if (*estado == 1) {
        setcolor(BLACK);
        line(x + 3, y + 3, x + w - 3, y + h - 3);
        line(x + 3, y + h - 3, x + w - 3, y + 3);
    }

    setcolor(WHITE);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    outtextxy(x + w + 8, y + 2, text);

    int text_w = textwidth(text);
    int text_h = textheight(text);
    int click_w = w + 8 + text_w;
    int click_h = (text_h > h) ? text_h : h;

    int clicked = 0;
    if (ismouseclick()) {
        if (lg_mouse_x >= x && lg_mouse_x <= x + click_w &&
            lg_mouse_y >= y && lg_mouse_y <= y + click_h) {
            *estado = !(*estado);
            clearmouseclick();
            clicked = 1;
        }
    }

    lg_ui_restore_state(&state);
    return clicked;
}

void progressbar(int left, int top, int right, int bottom, int porcentaje) {
    if (porcentaje < 0) porcentaje = 0;
    if (porcentaje > 100) porcentaje = 100;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    setfillstyle(SOLID_FILL, DARKGRAY);
    bar(left, top, right, bottom);

    setcolor(LIGHTGRAY);
    line(left, bottom, right, bottom);
    line(right, top, right, bottom);
    setcolor(BLACK);
    line(left, top, right, top);
    line(left, top, left, bottom);

    if (porcentaje > 0) {
        int ancho_total = (right - left) - 2;
        int ancho_relleno = (ancho_total * porcentaje) / 100;

        setfillstyle(SOLID_FILL, LIGHTGREEN);
        bar(left + 1, top + 1, left + 1 + ancho_relleno, bottom - 1);
    }

    char texto_porcentaje[16];
    sprintf(texto_porcentaje, "%d%%", porcentaje);

    int cx = left + ((right - left) / 2);
    int cy = top + ((bottom - top) / 2);

    if (porcentaje > 50) {
        setcolor(BLACK);
    } else {
        setcolor(WHITE);
    }

    settextjustify(CENTER_TEXT, CENTER_TEXT);
    outtextxy(cx, cy, texto_porcentaje);

    lg_ui_restore_state(&state);
}

int slider(int x, int y, int len, const char *text, int *valor) {
    if (*valor < 0) *valor = 0;
    if (*valor > 100) *valor = 100;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    setcolor(DARKGRAY);
    line(x, y + 10, x + len, y + 10);
    setcolor(WHITE);
    line(x, y + 11, x + len, y + 11);

    int thumb_x = x + (len * (*valor)) / 100;

    setfillstyle(SOLID_FILL, LIGHTGRAY);
    bar(thumb_x - 5, y, thumb_x + 5, y + 20);

    setcolor(WHITE);
    line(thumb_x - 5, y, thumb_x + 5, y);
    line(thumb_x - 5, y, thumb_x - 5, y + 20);
    setcolor(DARKGRAY);
    line(thumb_x - 5, y + 20, thumb_x + 5, y + 20);
    line(thumb_x + 5, y, thumb_x + 5, y + 20);

    setcolor(WHITE);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    outtextxy(x + len + 15, y + 2, text);

    int dragged = 0;
    if (ismousedown() && len > 0) {
        if (mousex() >= x && mousex() <= x + len &&
            mousey() >= y - 10 && mousey() <= y + 30) {
            float proporcion = (float)(mousex() - x) / (float)len;
            *valor = (int)(proporcion * 100.0f);
            if (*valor < 0) *valor = 0;
            if (*valor > 100) *valor = 100;
            dragged = 1;
        }
    }

    lg_ui_restore_state(&state);
    return dragged;
}
