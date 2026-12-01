#include "../internal.h"

int drawtabs(int x, int y, int total_width, int tab_height, const char *tabs[], int num_tabs, int *active_tab) {
    if (num_tabs <= 0 || total_width <= 0 || tab_height <= 0) return 0;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    int tab_w = total_width / num_tabs;
    int clicked = 0;

    if (ismouseclick() && tab_w > 0) {
        if (lg_mouse_x >= x && lg_mouse_x < x + total_width && lg_mouse_y >= y && lg_mouse_y < y + tab_height) {
            int clicked_index = (lg_mouse_x - x) / tab_w;
            if (clicked_index >= 0 && clicked_index < num_tabs) {
                if (active_tab) *active_tab = clicked_index;
                clicked = 1;
            }
            clearmouseclick();
        }
    }

    settextjustify(CENTER_TEXT, CENTER_TEXT);

    for (int i = 0; i < num_tabs; i++) {
        int tx = x + i * tab_w;
        int ty = y;
        int is_active = (active_tab && *active_tab == i);

        setfillstyle(SOLID_FILL, is_active ? WHITE : LIGHTGRAY);
        bar(tx, ty, tx + tab_w, ty + tab_height);

        setcolor(BLACK);
        rectangle(tx, ty, tx + tab_w, ty + tab_height);

        if (is_active) {
            setcolor(WHITE);
            line(tx + 1, ty + tab_height, tx + tab_w - 1, ty + tab_height);
        }

        setcolor(BLACK);
        if (tabs && tabs[i]) {
            outtextxy(tx + tab_w / 2, ty + tab_height / 2, tabs[i]);
        }
    }

    lg_ui_restore_state(&state);
    return clicked;
}
