#include "../internal.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int inputdialog_int(const char *prompt) {
    int cx = getmaxx() / 2;
    int cy = getmaxy() / 2;
    int w = 320, h = 140;
    int left = cx - w / 2, top = cy - h / 2, right = cx + w / 2, bottom = cy + h / 2;

    unsigned int bg_size = imagesize(left, top, right, bottom);
    void *bg_saved = NULL;
    if (bg_size > 0) {
        bg_saved = malloc(bg_size);
        if (bg_saved) getimage(left, top, right, bottom, bg_saved);
    }

    char input_buffer[20] = "";
    int buf_len = 0;
    int typing = 1;

    LGUIState state;
    lg_ui_save_state(&state, 16.0f);
    settextjustify(CENTER_TEXT, CENTER_TEXT);

    while (typing) {
        lg_ui_bevel_rect(left, top, right - 1, bottom - 1, LIGHTGRAY, 0);

        setcolor(BLACK);
        if (prompt) outtextxy(cx, cy - 30, prompt);

        lg_ui_bevel_rect(cx - 100, cy + 5, cx + 100, cy + 35, WHITE, 1);
        setcolor(BLACK);
        outtextxy(cx, cy + 20, input_buffer);

        int key = getch();
        if (key == '\r' || key == '\n' || key == 13) {
            typing = 0;
        } else if (key == '\b' || key == 8) {
            if (buf_len > 0) {
                input_buffer[--buf_len] = '\0';
            }
        } else if (buf_len < 18) {
            if ((key >= '0' && key <= '9') || (key == '-' && buf_len == 0)) {
                input_buffer[buf_len++] = (char)key;
                input_buffer[buf_len] = '\0';
            }
        }
    }

    if (bg_saved) {
        putimage(left, top, bg_saved, COPY_PUT);
        free(bg_saved);
    }

    lg_ui_restore_state(&state);
    return atoi(input_buffer);
}

static int lg_is_mask_placeholder(char m) {
    return (m == '#' || m == 'A' || m == 'U' || m == '*');
}

static void lg_apply_mask_char(char *buffer, int max_len, const char *mask, int key) {
    int len = (int)strlen(buffer);
    int mask_len = (int)strlen(mask);

    while (len < mask_len && len < max_len - 1 && !lg_is_mask_placeholder(mask[len])) {
        buffer[len] = mask[len];
        len++;
        buffer[len] = '\0';
    }
    /* Recompute cleanly if auto-inserted literals */
    len = (int)strlen(buffer);
    if (len >= mask_len || len >= max_len - 1) return;

    char spec = mask[len];
    int ok = 0;
    char out_ch = (char)key;
    if (spec == '#') {
        ok = isdigit((unsigned char)key);
    } else if (spec == 'A') {
        ok = isalpha((unsigned char)key);
    } else if (spec == 'U') {
        ok = isalpha((unsigned char)key);
        out_ch = (char)toupper((unsigned char)key);
    } else if (spec == '*') {
        ok = isalnum((unsigned char)key);
    }

    if (ok) {
        buffer[len++] = out_ch;
        buffer[len] = '\0';
        while (len < mask_len && len < max_len - 1 && !lg_is_mask_placeholder(mask[len])) {
            buffer[len] = mask[len];
            len++;
            buffer[len] = '\0';
        }
    }
}

static int lg_singleline_input_core(int x, int y, int width, char *buffer, int max_len,
                                    int *is_focused, int is_password, int fmt_type, const char *mask) {
    if (!buffer || max_len <= 1 || width <= 0) return 0;

    int h = 30;
    int focused = (is_focused && *is_focused) ? 1 : 0;
    LGUIState state;
    lg_ui_save_state(&state, 15.0f);

    int click_x = 0, click_y = 0;
    if (lg_ui_frame_click(&click_x, &click_y)) {
        if (lg_ui_point_in_rect(click_x, click_y, x, y, x + width, y + h)) {
            focused = 1;
            clearmouseclick();
        } else {
            focused = 0;
        }
        if (is_focused) *is_focused = focused;
    }

    const char *eff_mask = (fmt_type == LG_FMT_DATE) ? "##/##/####" : mask;

    if (focused) {
        lg_ui_text_focus_mode = LG_UI_TEXT_FOCUS_SINGLE;
        int key;
        while ((key = lg_pop_key_for_text()) != 0) {
            int len = (int)strlen(buffer);
            if ((key == '\b' || key == 8) && len > 0) {
                buffer[--len] = '\0';
                if (eff_mask) {
                    while (len > 0 && len < (int)strlen(eff_mask) && !lg_is_mask_placeholder(eff_mask[len])) {
                        buffer[--len] = '\0';
                    }
                }
            } else if (key >= 32 && key <= 126 && len < max_len - 1) {
                if (eff_mask) {
                    lg_apply_mask_char(buffer, max_len, eff_mask, key);
                } else if (fmt_type == LG_FMT_INTEGER) {
                    if (isdigit((unsigned char)key) || (key == '-' && len == 0)) {
                        buffer[len++] = (char)key;
                        buffer[len] = '\0';
                    }
                } else if (fmt_type == LG_FMT_DECIMAL) {
                    if (isdigit((unsigned char)key) || (key == '-' && len == 0) ||
                        (key == '.' && strchr(buffer, '.') == NULL)) {
                        buffer[len++] = (char)key;
                        buffer[len] = '\0';
                    }
                } else if (fmt_type == LG_FMT_UPPER) {
                    buffer[len++] = (char)toupper((unsigned char)key);
                    buffer[len] = '\0';
                } else if (fmt_type == LG_FMT_ALPHA) {
                    if (isalpha((unsigned char)key) || key == ' ') {
                        buffer[len++] = (char)key;
                        buffer[len] = '\0';
                    }
                } else {
                    buffer[len++] = (char)key;
                    buffer[len] = '\0';
                }
            }
        }
    }

    setfillstyle(SOLID_FILL, WHITE);
    bar(x, y, x + width, y + h);
    setcolor(focused ? BLUE : DARKGRAY);
    rectangle(x, y, x + width, y + h);

    char masked_buf[256];
    const char *shown = buffer;
    if (is_password) {
        size_t n = strlen(buffer);
        if (n >= sizeof(masked_buf)) n = sizeof(masked_buf) - 1;
        memset(masked_buf, '*', n);
        masked_buf[n] = '\0';
        shown = masked_buf;
    }

    begin_clip_rect(x + 2, y + 2, x + width - 2, y + h - 2);
    setcolor(BLACK);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    outtextxy(x + 8, y + (h / 2), shown);

    if (focused && ((SDL_GetTicks() / 500) % 2 == 0)) {
        int text_w = textwidth(shown);
        setcolor(BLACK);
        line(x + 8 + text_w + 2, y + 6, x + 8 + text_w + 2, y + h - 6);
    }
    end_clip_rect();

    lg_ui_restore_state(&state);
    return focused;
}

int textfield(int x, int y, int width, char *buffer, int max_len, int *is_focused) {
    return lg_singleline_input_core(x, y, width, buffer, max_len, is_focused, 0, -1, NULL);
}

int passwordfield(int x, int y, int width, char *buffer, int max_len, int *is_focused) {
    return lg_singleline_input_core(x, y, width, buffer, max_len, is_focused, 1, -1, NULL);
}

int formattedfield(int x, int y, int width, char *buffer, int max_len, int format_type, int *is_focused) {
    return lg_singleline_input_core(x, y, width, buffer, max_len, is_focused, 0, format_type, NULL);
}

int formattedfield_mask(int x, int y, int width, char *buffer, int max_len, const char *mask, int *is_focused) {
    return lg_singleline_input_core(x, y, width, buffer, max_len, is_focused, 0, -1, mask);
}

int spinner(int x, int y, int width, int *value, int min_val, int max_val, int step) {
    if (!value || width < 36) return 0;
    if (step <= 0) step = 1;
    if (*value < min_val) *value = min_val;
    if (*value > max_val) *value = max_val;

    int h = 28;
    int btn_w = 22;
    int box_right = x + width - btn_w;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    lg_ui_bevel_rect(x, y, box_right, y + h, WHITE, 1);

    char num_str[32];
    snprintf(num_str, sizeof(num_str), "%d", *value);
    setcolor(BLACK);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    outtextxy(x + 8, y + h / 2, num_str);

    int bx1 = box_right + 1;
    int bx2 = x + width;
    int mid_y = y + h / 2;

    lg_ui_bevel_rect(bx1, y, bx2, mid_y - 1, LIGHTGRAY, 0);
    lg_ui_bevel_rect(bx1, mid_y, bx2, y + h, LIGHTGRAY, 0);

    int cx = bx1 + (bx2 - bx1) / 2;
    int up_tri[6] = { cx, y + 3, cx - 4, mid_y - 4, cx + 4, mid_y - 4 };
    int dn_tri[6] = { cx, y + h - 3, cx - 4, mid_y + 4, cx + 4, mid_y + 4 };
    setcolor(BLACK);
    setfillstyle(SOLID_FILL, BLACK);
    fillpoly(3, up_tri);
    fillpoly(3, dn_tri);

    int changed = 0;
    if (lg_ui_consume_click_in_rect(bx1, y, bx2, mid_y - 1)) {
        int nv = *value + step;
        if (nv > max_val) nv = max_val;
        if (nv != *value) { *value = nv; changed = 1; }
    } else if (lg_ui_consume_click_in_rect(bx1, mid_y, bx2, y + h)) {
        int nv = *value - step;
        if (nv < min_val) nv = min_val;
        if (nv != *value) { *value = nv; changed = 1; }
    }

    lg_ui_restore_state(&state);
    return changed;
}

int textarea(int left, int top, int right, int bottom, char *buffer, int max_len, int *scroll_y, int *is_focused) {
    if (!buffer || max_len <= 1 || right - left < 40 || bottom - top < 28) return 0;

    int sb_w = 16;
    int text_right = right - sb_w - 1;
    int line_h = 18;
    int vis_lines = (bottom - top - 8) / line_h;
    if (vis_lines < 1) vis_lines = 1;

    int focused = (is_focused && *is_focused) ? 1 : 0;
    int sy = (scroll_y && *scroll_y >= 0) ? *scroll_y : 0;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    int click_x = 0, click_y = 0;
    if (lg_ui_frame_click(&click_x, &click_y)) {
        if (lg_ui_point_in_rect(click_x, click_y, left, top, text_right, bottom)) {
            focused = 1;
            clearmouseclick();
        } else if (!lg_ui_point_in_rect(click_x, click_y, text_right + 1, top, right, bottom)) {
            focused = 0;
        }
        if (is_focused) *is_focused = focused;
    }

    int auto_scroll_end = 0;
    if (focused) {
        lg_ui_text_focus_mode = LG_UI_TEXT_FOCUS_MULTILINE;
        int key;
        while ((key = lg_pop_key_for_multiline(0)) != 0) {
            int len = (int)strlen(buffer);
            if ((key == '\b' || key == 8) && len > 0) {
                buffer[--len] = '\0';
                auto_scroll_end = 1;
            } else if ((key == '\n' || (key >= 32 && key <= 126)) && len < max_len - 1) {
                buffer[len++] = (char)key;
                buffer[len] = '\0';
                auto_scroll_end = 1;
            }
        }
    }

    setfillstyle(SOLID_FILL, WHITE);
    bar(left, top, text_right, bottom);
    setcolor(focused ? BLUE : DARKGRAY);
    rectangle(left, top, text_right, bottom);

    /* Contar y partir líneas visuales */
    int max_w = (text_right - left) - 14;
    if (max_w < 20) max_w = 20;

    int total_lines = 0;
    const char *line_starts[512];
    int line_lens[512];

    const char *p = buffer;
    while (total_lines < 512) {
        line_starts[total_lines] = p;
        char seg[256];
        int slen = 0;
        while (p[slen] != '\0' && p[slen] != '\n' && slen < 250) {
            seg[slen] = p[slen];
            seg[slen + 1] = '\0';
            if (slen > 0 && textwidth(seg) > max_w) {
                break;
            }
            slen++;
        }
        line_lens[total_lines] = slen;
        total_lines++;
        p += slen;
        if (*p == '\0') break;
        if (*p == '\n') {
            p++;
            if (*p == '\0' && total_lines < 512) {
                line_starts[total_lines] = p;
                line_lens[total_lines] = 0;
                total_lines++;
                break;
            }
        }
    }

    int max_scroll = (total_lines > vis_lines) ? (total_lines - vis_lines) : 0;
    if (auto_scroll_end) sy = max_scroll;
    if (sy > max_scroll) sy = max_scroll;
    if (sy < 0) sy = 0;

    begin_clip_rect(left + 2, top + 2, text_right - 2, bottom - 2);
    setcolor(BLACK);
    settextjustify(LEFT_TEXT, TOP_TEXT);

    int last_drawn_w = 0;
    int last_drawn_y = top + 4;
    for (int i = 0; i < vis_lines && (sy + i) < total_lines; i++) {
        int idx = sy + i;
        char row_buf[256];
        int rl = line_lens[idx];
        if (rl >= (int)sizeof(row_buf)) rl = (int)sizeof(row_buf) - 1;
        memcpy(row_buf, line_starts[idx], (size_t)rl);
        row_buf[rl] = '\0';
        int ry = top + 4 + i * line_h;
        outtextxy(left + 6, ry, row_buf);
        if (idx == total_lines - 1) {
            last_drawn_w = textwidth(row_buf);
            last_drawn_y = ry;
        }
    }

    if (focused && (sy + vis_lines >= total_lines) && ((SDL_GetTicks() / 500) % 2 == 0)) {
        setcolor(BLACK);
        line(left + 6 + last_drawn_w + 1, last_drawn_y + 1,
             left + 6 + last_drawn_w + 1, last_drawn_y + line_h - 2);
    }
    end_clip_rect();

    lg_ui_restore_state(&state);
    scrollbar(text_right + 1, top, bottom - top, 1, &sy, 0, max_scroll, vis_lines);
    if (scroll_y) *scroll_y = sy;
    return focused;
}
