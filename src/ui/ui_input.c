#include "../internal.h"
#include <stdlib.h>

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
        setfillstyle(SOLID_FILL, LIGHTGRAY);
        bar(left, top, right, bottom);

        setcolor(WHITE);
        line(left, top, right - 1, top);
        line(left, top, left, bottom - 1);
        setcolor(DARKGRAY);
        line(right - 1, bottom - 1, right - 1, top);
        line(right - 1, bottom - 1, left, bottom - 1);

        setcolor(BLACK);
        outtextxy(cx, cy - 30, prompt);

        setfillstyle(SOLID_FILL, WHITE);
        bar(cx - 100, cy + 5, cx + 100, cy + 35);
        setcolor(DARKGRAY);
        line(cx - 100, cy + 5, cx + 100, cy + 5);
        line(cx - 100, cy + 5, cx - 100, cy + 35);

        setcolor(BLACK);
        outtextxy(cx, cy + 20, input_buffer);

        int key = getch();

        if (key == '\r' || key == '\n' || key == 13) {
            typing = 0;
        } else if (key == '\b' || key == 8) {
            if (buf_len > 0) {
                buf_len--;
                input_buffer[buf_len] = '\0';
            }
        } else if (buf_len < 18) {
            if ((key >= '0' && key <= '9') || (key == '-' && buf_len == 0)) {
                input_buffer[buf_len] = (char)key;
                buf_len++;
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

int textfield(int x, int y, int width, char *buffer, int max_len, int *is_focused) {
    int h = 30;
    LGUIState state;
    lg_ui_save_state(&state, 16.0f);

    if (ismouseclick()) {
        if (mousex() >= x && mousex() <= x + width &&
            mousey() >= y && mousey() <= y + h) {
            *is_focused = 1;
            clearmouseclick();
        } else if (*is_focused == 1) {
            *is_focused = 0;
        }
    }

    if (*is_focused) {
        int key = lg_pop_key_for_text();
        if (key != 0) {
            int len = 0;
            while (buffer[len] != '\0') len++;

            if ((key == '\b' || key == 8) && len > 0) {
                buffer[len - 1] = '\0';
            } else if (key >= 32 && key <= 126 && len < max_len - 1) {
                buffer[len] = (char)key;
                buffer[len + 1] = '\0';
            }
        }
    }

    setfillstyle(SOLID_FILL, WHITE);
    bar(x, y, x + width, y + h);

    setcolor(*is_focused ? BLUE : DARKGRAY);
    line(x, y, x + width, y);
    line(x, y, x, y + h);
    line(x, y + h, x + width, y + h);
    line(x + width, y, x + width, y + h);

    setcolor(BLACK);
    settextjustify(LEFT_TEXT, CENTER_TEXT);
    outtextxy(x + 8, y + (h / 2), buffer);

    if (*is_focused) {
        int text_w = textwidth(buffer);
        if ((SDL_GetTicks() / 500) % 2 == 0) {
            setcolor(BLACK);
            line(x + 8 + text_w + 2, y + 6, x + 8 + text_w + 2, y + h - 6);
        }
    }

    lg_ui_restore_state(&state);
    return *is_focused;
}
