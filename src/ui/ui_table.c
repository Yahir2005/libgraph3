#include "../internal.h"

int drawtable(int x, int y, int rows, int cols, int cell_w, int cell_h, const char *headers[], const char *data[], int *sel_row, int *sel_col) {
    if (rows <= 0 || cols <= 0 || cell_w <= 0 || cell_h <= 0) return 0;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    int header_offset = (headers != NULL) ? 1 : 0;
    int total_rows = rows + header_offset;

    int table_w = cols * cell_w;
    int table_h = total_rows * cell_h;

    int clicked = 0;

    if (ismouseclick()) {
        if (lg_mouse_x >= x && lg_mouse_x < x + table_w && lg_mouse_y >= y && lg_mouse_y < y + table_h) {
            int click_r = (lg_mouse_y - y) / cell_h;
            int click_c = (lg_mouse_x - x) / cell_w;

            if (click_r >= header_offset) {
                if (sel_row) *sel_row = click_r - header_offset;
                if (sel_col) *sel_col = click_c;
                clicked = 1;
            }
            clearmouseclick();
        }
    }

    settextjustify(CENTER_TEXT, CENTER_TEXT);

    if (headers != NULL) {
        setfillstyle(SOLID_FILL, DARKGRAY);
        setcolor(WHITE);
        for (int c = 0; c < cols; c++) {
            int cx = x + c * cell_w;
            int cy = y;
            bar(cx, cy, cx + cell_w, cy + cell_h);
            rectangle(cx, cy, cx + cell_w, cy + cell_h);
            if (headers[c]) {
                outtextxy(cx + cell_w / 2, cy + cell_h / 2, headers[c]);
            }
        }
    }

    setcolor(BLACK);
    for (int r = 0; r < rows; r++) {
        int cy = y + (r + header_offset) * cell_h;
        for (int c = 0; c < cols; c++) {
            int cx = x + c * cell_w;

            if (sel_row && sel_col && *sel_row == r && *sel_col == c) {
                setfillstyle(SOLID_FILL, COLOR(173, 216, 230));
            } else if (sel_row && *sel_row == r) {
                setfillstyle(SOLID_FILL, COLOR(215, 235, 255));
            } else if (r % 2 == 0) {
                setfillstyle(SOLID_FILL, WHITE);
            } else {
                setfillstyle(SOLID_FILL, COLOR(240, 240, 240));
            }

            bar(cx, cy, cx + cell_w, cy + cell_h);
            rectangle(cx, cy, cx + cell_w, cy + cell_h);

            if (data) {
                const char *cell_text = data[r * cols + c];
                if (cell_text) {
                    outtextxy(cx + cell_w / 2, cy + cell_h / 2, cell_text);
                }
            }
        }
    }

    lg_ui_restore_state(&state);
    return clicked;
}
