#include "../internal.h"
#include <stdlib.h>
#include <string.h>

int listview(int left, int top, int right, int bottom, const char *items[], int num_items,
             int *selected_index, int *scroll_offset) {
    if (right - left < 30 || bottom - top < 24 || num_items < 0) return 0;

    int row_h = 22;
    int vis_rows = (bottom - top - 4) / row_h;
    if (vis_rows < 1) vis_rows = 1;

    int need_sb = (num_items > vis_rows) ? 1 : 0;
    int sb_w = need_sb ? 16 : 0;
    int list_right = right - sb_w - (need_sb ? 1 : 0);

    int off = (scroll_offset && *scroll_offset >= 0) ? *scroll_offset : 0;
    int max_off = (num_items > vis_rows) ? (num_items - vis_rows) : 0;
    if (off > max_off) off = max_off;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    lg_ui_bevel_rect(left, top, list_right, bottom, WHITE, 1);

    int clicked = 0;
    if (ismouseclick() && lg_ui_point_in_rect(lg_mouse_x, lg_mouse_y, left + 1, top + 2, list_right - 1, bottom - 2)) {
        int rel_row = (lg_mouse_y - (top + 2)) / row_h;
        int idx = off + rel_row;
        if (idx >= 0 && idx < num_items) {
            if (selected_index) *selected_index = idx;
            clicked = 1;
        }
        clearmouseclick();
    }

    begin_clip_rect(left + 2, top + 2, list_right - 2, bottom - 2);
    settextjustify(LEFT_TEXT, CENTER_TEXT);

    for (int r = 0; r < vis_rows && (off + r) < num_items; r++) {
        int idx = off + r;
        int ry = top + 2 + r * row_h;
        int is_sel = (selected_index && *selected_index == idx);

        if (is_sel) {
            setfillstyle(SOLID_FILL, COLOR(55, 115, 205));
            bar(left + 2, ry, list_right - 2, ry + row_h - 1);
            setcolor(WHITE);
        } else {
            if (r % 2 == 1) {
                setfillstyle(SOLID_FILL, COLOR(244, 246, 250));
                bar(left + 2, ry, list_right - 2, ry + row_h - 1);
            }
            setcolor(BLACK);
        }

        if (items && items[idx]) {
            outtextxy(left + 8, ry + row_h / 2, items[idx]);
        }
    }
    end_clip_rect();

    lg_ui_restore_state(&state);

    if (need_sb) {
        scrollbar(list_right + 1, top, bottom - top, 1, &off, 0, max_off, vis_rows);
    }
    if (scroll_offset) *scroll_offset = off;
    return clicked;
}

int combobox(int x, int y, int width, const char *items[], int num_items, int *selected_index, int *is_open) {
    if (width < 40 || num_items < 0) return 0;

    int h = 28;
    int btn_w = 24;
    int open = (is_open && *is_open) ? 1 : 0;
    int sel = (selected_index) ? *selected_index : -1;
    int row_h = 24;
    int popup_rows = (num_items > 8) ? 8 : num_items;
    int popup_top = y + h + 1;
    int popup_bottom = popup_top + popup_rows * row_h + 2;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    int changed = 0;
    int cx = 0, cy = 0;
    if (lg_ui_frame_click(&cx, &cy)) {
        if (!open) {
            if (lg_ui_point_in_rect(cx, cy, x, y, x + width, y + h) && num_items > 0) {
                open = 1;
                clearmouseclick();
            }
        } else {
            if (lg_ui_point_in_rect(cx, cy, x + 1, popup_top + 1, x + width - 1, popup_bottom - 1)) {
                int idx = (cy - (popup_top + 1)) / row_h;
                if (idx >= 0 && idx < popup_rows) {
                    if (selected_index && *selected_index != idx) {
                        *selected_index = idx;
                        sel = idx;
                        changed = 1;
                    }
                }
                open = 0;
                clearmouseclick();
            } else if (lg_ui_point_in_rect(cx, cy, x, y, x + width, y + h)) {
                open = 0;
                clearmouseclick();
            } else {
                open = 0;
            }
        }
        if (is_open) *is_open = open;
    }

    lg_ui_bevel_rect(x, y, x + width - btn_w, y + h, WHITE, 1);
    lg_ui_bevel_rect(x + width - btn_w + 1, y, x + width, y + h, LIGHTGRAY, open);

    int ax = x + width - btn_w / 2;
    int ay = y + h / 2;
    int tri[6] = { ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3 };
    setcolor(BLACK);
    setfillstyle(SOLID_FILL, BLACK);
    fillpoly(3, tri);

    if (items && sel >= 0 && sel < num_items && items[sel]) {
        begin_clip_rect(x + 2, y + 2, x + width - btn_w - 2, y + h - 2);
        setcolor(BLACK);
        settextjustify(LEFT_TEXT, CENTER_TEXT);
        outtextxy(x + 8, y + h / 2, items[sel]);
        end_clip_rect();
    }

    if (open && popup_rows > 0) {
        setfillstyle(SOLID_FILL, WHITE);
        bar(x, popup_top, x + width, popup_bottom);
        setcolor(BLACK);
        rectangle(x, popup_top, x + width, popup_bottom);

        int mx = mousex(), my = mousey();
        begin_clip_rect(x + 1, popup_top + 1, x + width - 1, popup_bottom - 1);
        settextjustify(LEFT_TEXT, CENTER_TEXT);
        for (int i = 0; i < popup_rows; i++) {
            int ry = popup_top + 1 + i * row_h;
            int hovered = lg_ui_point_in_rect(mx, my, x + 1, ry, x + width - 1, ry + row_h - 1);
            if (hovered || i == sel) {
                setfillstyle(SOLID_FILL, hovered ? COLOR(55, 115, 205) : COLOR(215, 232, 252));
                bar(x + 1, ry, x + width - 1, ry + row_h - 1);
                setcolor(hovered ? WHITE : BLACK);
            } else {
                setcolor(BLACK);
            }
            if (items && items[i]) {
                outtextxy(x + 8, ry + row_h / 2, items[i]);
            }
        }
        end_clip_rect();
    }

    lg_ui_restore_state(&state);
    return changed;
}

int toolbar(int x, int y, int width, int height, const char *items[], int num_items) {
    if (!items || num_items <= 0 || width <= 0 || height < 20) return -1;

    LGUIState state;
    lg_ui_save_state(&state, 13.0f);

    lg_ui_bevel_rect(x, y, x + width, y + height, COLOR(225, 228, 234), 0);

    int cur_x = x + 6;
    int clicked_idx = -1;
    int mx = mousex(), my = mousey();

    settextjustify(CENTER_TEXT, CENTER_TEXT);
    for (int i = 0; i < num_items; i++) {
        const char *lbl = items[i] ? items[i] : "";
        if (strcmp(lbl, "|") == 0 || strcmp(lbl, "-") == 0) {
            if (cur_x + 8 <= x + width - 4) {
                separator(cur_x + 3, y + 4, height - 8, 1);
            }
            cur_x += 10;
            continue;
        }

        int bw = textwidth(lbl) + 18;
        if (cur_x + bw > x + width - 4) break;

        int bx1 = cur_x, by1 = y + 3, bx2 = cur_x + bw, by2 = y + height - 3;
        int hovered = lg_ui_point_in_rect(mx, my, bx1, by1, bx2, by2);
        lg_ui_bevel_rect(bx1, by1, bx2, by2, hovered ? COLOR(200, 218, 242) : LIGHTGRAY, 0);

        setcolor(BLACK);
        outtextxy(bx1 + bw / 2, by1 + (by2 - by1) / 2, lbl);

        if (clicked_idx < 0 && lg_ui_consume_click_in_rect(bx1, by1, bx2, by2)) {
            clicked_idx = i;
        }
        cur_x += bw + 4;
    }

    lg_ui_restore_state(&state);
    return clicked_idx;
}

int treeview(int left, int top, int right, int bottom, LGTreeNode nodes[], int num_nodes,
             int *selected_index, int *scroll_offset) {
    if (!nodes || num_nodes <= 0 || right - left < 40 || bottom - top < 24) return 0;

    int stack_vis[256];
    int *vis_idx = (num_nodes <= 256) ? stack_vis : (int *)malloc((size_t)num_nodes * sizeof(int));
    if (!vis_idx) return 0;

    int vis_count = 0;
    int skip_below_depth = -1;
    for (int i = 0; i < num_nodes; i++) {
        int d = (nodes[i].depth >= 0) ? nodes[i].depth : 0;
        if (skip_below_depth >= 0) {
            if (d > skip_below_depth) continue;
            skip_below_depth = -1;
        }
        vis_idx[vis_count++] = i;
        if (nodes[i].has_children && !nodes[i].expanded) {
            skip_below_depth = d;
        }
    }

    int row_h = 22;
    int vis_rows = (bottom - top - 4) / row_h;
    if (vis_rows < 1) vis_rows = 1;

    int need_sb = (vis_count > vis_rows) ? 1 : 0;
    int tree_right = right - (need_sb ? 17 : 0);

    int off = (scroll_offset && *scroll_offset >= 0) ? *scroll_offset : 0;
    int max_off = (vis_count > vis_rows) ? (vis_count - vis_rows) : 0;
    if (off > max_off) off = max_off;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    lg_ui_bevel_rect(left, top, tree_right, bottom, WHITE, 1);

    int selected_changed = 0;
    if (ismouseclick() && lg_ui_point_in_rect(lg_mouse_x, lg_mouse_y, left + 2, top + 2, tree_right - 2, bottom - 2)) {
        int r = (lg_mouse_y - (top + 2)) / row_h;
        if (off + r >= 0 && off + r < vis_count) {
            int nidx = vis_idx[off + r];
            int d = (nodes[nidx].depth >= 0) ? nodes[nidx].depth : 0;
            int ix = left + 8 + d * 18;
            if (nodes[nidx].has_children && lg_mouse_x >= ix && lg_mouse_x <= ix + 14) {
                nodes[nidx].expanded = !nodes[nidx].expanded;
            } else {
                if (selected_index) *selected_index = nidx;
                selected_changed = 1;
            }
        }
        clearmouseclick();
    }

    begin_clip_rect(left + 2, top + 2, tree_right - 2, bottom - 2);
    settextjustify(LEFT_TEXT, CENTER_TEXT);

    for (int r = 0; r < vis_rows && (off + r) < vis_count; r++) {
        int nidx = vis_idx[off + r];
        int ry = top + 2 + r * row_h;
        int d = (nodes[nidx].depth >= 0) ? nodes[nidx].depth : 0;
        int ix = left + 8 + d * 18;
        int is_sel = (selected_index && *selected_index == nidx);

        if (is_sel) {
            setfillstyle(SOLID_FILL, COLOR(55, 115, 205));
            bar(left + 2, ry, tree_right - 2, ry + row_h - 1);
        }

        if (d > 0) {
            setcolor(is_sel ? LIGHTGRAY : COLOR(175, 180, 190));
            line(ix - 9, ry, ix - 9, ry + row_h / 2);
            line(ix - 9, ry + row_h / 2, ix - 2, ry + row_h / 2);
        }

        int label_x = ix + 16;
        if (nodes[nidx].has_children) {
            int bx = ix, by = ry + 5;
            setfillstyle(SOLID_FILL, WHITE);
            bar(bx, by, bx + 11, by + 11);
            setcolor(DARKGRAY);
            rectangle(bx, by, bx + 11, by + 11);
            setcolor(BLACK);
            line(bx + 2, by + 6, bx + 9, by + 6);
            if (!nodes[nidx].expanded) {
                line(bx + 6, by + 2, bx + 6, by + 9);
            }
        } else {
            setcolor(is_sel ? WHITE : COLOR(140, 150, 165));
            circle(ix + 5, ry + row_h / 2, 2);
        }

        setcolor(is_sel ? WHITE : BLACK);
        if (nodes[nidx].label) {
            outtextxy(label_x, ry + row_h / 2, nodes[nidx].label);
        }
    }
    end_clip_rect();

    lg_ui_restore_state(&state);
    if (need_sb) {
        scrollbar(tree_right + 1, top, bottom - top, 1, &off, 0, max_off, vis_rows);
    }
    if (scroll_offset) *scroll_offset = off;

    if (vis_idx != stack_vis) free(vis_idx);
    return selected_changed;
}
