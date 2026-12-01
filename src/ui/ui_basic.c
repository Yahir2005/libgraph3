#include "../internal.h"
#include <stdio.h>

void lg_ui_save_state(LGUIState *state, float ui_font_size) {
    state->color = lg_current_color;
    state->fill_color = lg_current_fill_color;
    state->fill_pattern = lg_current_fill_pattern;
    state->text_horiz = lg_current_text_horiz;
    state->text_vert = lg_current_text_vert;
    state->text_size = lg_current_text_size;
    lg_current_text_size = (int)ui_font_size;
    if (lg_default_font) {
        TTF_SetFontSize(lg_default_font, ui_font_size);
    }
}

void lg_ui_restore_state(const LGUIState *state) {
    setcolor(state->color);
    setfillstyle(state->fill_pattern, state->fill_color);
    settextjustify(state->text_horiz, state->text_vert);
    lg_current_text_size = state->text_size;
    if (lg_default_font) {
        TTF_SetFontSize(lg_default_font, (float)state->text_size);
    }
}

void lg_ui_bevel_rect(int left, int top, int right, int bottom, int fill_col, int sunken) {
    if (fill_col >= 0) {
        setfillstyle(SOLID_FILL, fill_col);
        bar(left, top, right, bottom);
    }
    int tl_col = sunken ? DARKGRAY : WHITE;
    int br_col = sunken ? WHITE : DARKGRAY;
    setcolor(tl_col);
    line(left, top, right, top);
    line(left, top, left, bottom);
    setcolor(br_col);
    line(right, bottom, right, top);
    line(right, bottom, left, bottom);
}

int lg_ui_point_in_rect(int px, int py, int left, int top, int right, int bottom) {
    return (px >= left && px <= right && py >= top && py <= bottom);
}

int lg_ui_consume_click_in_rect(int left, int top, int right, int bottom) {
    lg_procesar_eventos();
    if (ismouseclick() && lg_ui_point_in_rect(lg_click_x, lg_click_y, left, top, right, bottom)) {
        clearmouseclick();
        return 1;
    }
    return 0;
}

int lg_ui_frame_click(int *out_x, int *out_y) {
    lg_procesar_eventos();
    if (lg_frame_has_click) {
        if (out_x) *out_x = lg_click_x;
        if (out_y) *out_y = lg_click_y;
        return 1;
    }
    return 0;
}

int button(int left, int top, int right, int bottom, const char *text) {
    LGUIState state;
    lg_ui_save_state(&state, 15.0f);

    lg_ui_bevel_rect(left, top, right, bottom, LIGHTGRAY, 0);

    setcolor(BLACK);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    if (text) {
        outtextxy(left + (right - left) / 2, top + (bottom - top) / 2, text);
    }

    lg_ui_restore_state(&state);
    return lg_ui_consume_click_in_rect(left, top, right, bottom);
}

int togglebutton(int left, int top, int right, int bottom, const char *text, int *active) {
    int is_on = (active && *active) ? 1 : 0;
    LGUIState state;
    lg_ui_save_state(&state, 15.0f);

    int bg = is_on ? COLOR(180, 210, 245) : LIGHTGRAY;
    lg_ui_bevel_rect(left, top, right, bottom, bg, is_on);

    setcolor(is_on ? COLOR(15, 45, 95) : BLACK);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    if (text) {
        int shift = is_on ? 1 : 0;
        outtextxy(left + (right - left) / 2 + shift, top + (bottom - top) / 2 + shift, text);
    }

    int clicked = lg_ui_consume_click_in_rect(left, top, right, bottom);
    if (clicked && active) {
        *active = !(*active);
    }

    lg_ui_restore_state(&state);
    return clicked;
}

int checkbox(int x, int y, const char *text, int *estado) {
    int w = 16, h = 16;
    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    lg_ui_bevel_rect(x, y, x + w, y + h, WHITE, 1);

    if (estado && *estado) {
        setcolor(BLACK);
        line(x + 3, y + 3, x + w - 3, y + h - 3);
        line(x + 3, y + h - 3, x + w - 3, y + 3);
    }

    setcolor(state.color);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    int text_w = 0, text_h = h;
    if (text) {
        outtextxy(x + w + 8, y + 1, text);
        text_w = textwidth(text);
        text_h = textheight(text);
    }

    int click_w = w + 8 + text_w;
    int click_h = (text_h > h) ? text_h : h;
    int clicked = lg_ui_consume_click_in_rect(x, y, x + click_w, y + click_h);
    if (clicked && estado) {
        *estado = !(*estado);
    }

    lg_ui_restore_state(&state);
    return clicked;
}

int radiobutton(int x, int y, const char *text, int value, int *group_selected) {
    int r = 8;
    int cx = x + r;
    int cy = y + r;
    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    setcolor(DARKGRAY);
    setfillstyle(SOLID_FILL, WHITE);
    fillellipse(cx, cy, r, r);

    if (group_selected && *group_selected == value) {
        setcolor(COLOR(25, 95, 190));
        setfillstyle(SOLID_FILL, COLOR(25, 95, 190));
        fillellipse(cx, cy, 4, 4);
    }

    setcolor(state.color);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    int text_w = 0, text_h = r * 2;
    if (text) {
        outtextxy(x + r * 2 + 8, y + 1, text);
        text_w = textwidth(text);
        text_h = textheight(text);
    }

    int click_w = r * 2 + 8 + text_w;
    int click_h = (text_h > r * 2) ? text_h : (r * 2);
    int changed = 0;
    if (lg_ui_consume_click_in_rect(x, y, x + click_w, y + click_h)) {
        if (group_selected && *group_selected != value) {
            *group_selected = value;
            changed = 1;
        }
    }

    lg_ui_restore_state(&state);
    return changed;
}

int buttongroup(int x, int y, const char *options[], int num_options, int *selected_index, int horizontal) {
    if (!options || num_options <= 0) return 0;
    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    int cur_x = x;
    int cur_y = y;
    int changed = 0;

    for (int i = 0; i < num_options; i++) {
        const char *lbl = options[i] ? options[i] : "";
        int tw = textwidth(lbl);
        lg_ui_restore_state(&state);
        if (radiobutton(cur_x, cur_y, lbl, i, selected_index)) {
            changed = 1;
        }
        lg_ui_save_state(&state, 14.0f);

        if (horizontal) {
            cur_x += 28 + tw + 14;
        } else {
            cur_y += 24;
        }
    }

    lg_ui_restore_state(&state);
    return changed;
}

void separator(int x, int y, int length, int vertical) {
    if (length <= 0) return;
    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    if (vertical) {
        setcolor(DARKGRAY);
        line(x, y, x, y + length);
        setcolor(WHITE);
        line(x + 1, y, x + 1, y + length);
    } else {
        setcolor(DARKGRAY);
        line(x, y, x + length, y);
        setcolor(WHITE);
        line(x, y + 1, x + length, y + 1);
    }

    lg_ui_restore_state(&state);
}

void panel(int left, int top, int right, int bottom, const char *title) {
    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    lg_ui_bevel_rect(left, top, right, bottom, COLOR(235, 238, 243), 0);
    setcolor(DARKGRAY);
    rectangle(left, top, right, bottom);

    if (title && title[0] != '\0') {
        int hdr_bottom = top + 24;
        if (hdr_bottom > bottom) hdr_bottom = bottom;
        setfillstyle(SOLID_FILL, COLOR(58, 90, 138));
        bar(left + 1, top + 1, right - 1, hdr_bottom);
        setcolor(WHITE);
        settextjustify(LEFT_TEXT, CENTER_TEXT);
        outtextxy(left + 10, top + (hdr_bottom - top) / 2, title);
    }

    lg_ui_restore_state(&state);
}

void progressbar(int left, int top, int right, int bottom, int porcentaje) {
    if (porcentaje < 0) porcentaje = 0;
    if (porcentaje > 100) porcentaje = 100;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    lg_ui_bevel_rect(left, top, right, bottom, DARKGRAY, 1);

    if (porcentaje > 0) {
        int ancho_total = (right - left) - 2;
        int ancho_relleno = (ancho_total * porcentaje) / 100;
        setfillstyle(SOLID_FILL, LIGHTGREEN);
        bar(left + 1, top + 1, left + 1 + ancho_relleno, bottom - 1);
    }

    char texto_porcentaje[16];
    snprintf(texto_porcentaje, sizeof(texto_porcentaje), "%d%%", porcentaje);

    setcolor((porcentaje > 50) ? BLACK : WHITE);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    outtextxy(left + (right - left) / 2, top + (bottom - top) / 2, texto_porcentaje);

    lg_ui_restore_state(&state);
}

int slider(int x, int y, int len, const char *text, int *valor) {
    if (!valor || len <= 0) return 0;
    if (*valor < 0) *valor = 0;
    if (*valor > 100) *valor = 100;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    setcolor(DARKGRAY);
    line(x, y + 10, x + len, y + 10);
    setcolor(WHITE);
    line(x, y + 11, x + len, y + 11);

    int thumb_x = x + (len * (*valor)) / 100;
    lg_ui_bevel_rect(thumb_x - 5, y, thumb_x + 5, y + 20, LIGHTGRAY, 0);

    if (text) {
        setcolor(state.color);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        outtextxy(x + len + 15, y + 2, text);
    }

    int dragged = 0;
    if (ismousedown() && lg_ui_point_in_rect(mousex(), mousey(), x, y - 10, x + len, y + 30)) {
        float proporcion = (float)(mousex() - x) / (float)len;
        *valor = (int)(proporcion * 100.0f);
        if (*valor < 0) *valor = 0;
        if (*valor > 100) *valor = 100;
        dragged = 1;
    }

    lg_ui_restore_state(&state);
    return dragged;
}
