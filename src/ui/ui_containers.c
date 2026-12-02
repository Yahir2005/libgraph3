#include "../internal.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
 * Pila de recorte (Clip Rect Stack) para contenedores anidados
 * ============================================================================ */

#define LG_MAX_CLIP_STACK 16
static SDL_Rect lg_clip_stack[LG_MAX_CLIP_STACK];
static int lg_clip_depth = 0;

void begin_clip_rect(int left, int top, int right, int bottom) {
    if (!lg_renderer) return;
    int x1 = (left < right) ? left : right;
    int x2 = (left > right) ? left : right;
    int y1 = (top < bottom) ? top : bottom;
    int y2 = (top > bottom) ? top : bottom;
    SDL_Rect r = { x1, y1, (x2 - x1) + 1, (y2 - y1) + 1 };

    if (lg_clip_depth > 0) {
        SDL_Rect prev = lg_clip_stack[lg_clip_depth - 1];
        int nx1 = (r.x > prev.x) ? r.x : prev.x;
        int ny1 = (r.y > prev.y) ? r.y : prev.y;
        int nx2 = ((r.x + r.w) < (prev.x + prev.w)) ? (r.x + r.w) : (prev.x + prev.w);
        int ny2 = ((r.y + r.h) < (prev.y + prev.h)) ? (r.y + r.h) : (prev.y + prev.h);
        r.x = nx1;
        r.y = ny1;
        r.w = (nx2 > nx1) ? (nx2 - nx1) : 0;
        r.h = (ny2 > ny1) ? (ny2 - ny1) : 0;
    }

    if (lg_clip_depth < LG_MAX_CLIP_STACK) {
        lg_clip_stack[lg_clip_depth++] = r;
    }
    SDL_SetRenderClipRect(lg_renderer, &r);
}

void end_clip_rect(void) {
    if (!lg_renderer || lg_clip_depth <= 0) return;
    lg_clip_depth--;
    if (lg_clip_depth > 0) {
        SDL_SetRenderClipRect(lg_renderer, &lg_clip_stack[lg_clip_depth - 1]);
    } else {
        SDL_SetRenderClipRect(lg_renderer, NULL);
    }
}

/* ============================================================================
 * Scroll Bar y Scroll Pane
 * ============================================================================ */

int scrollbar(int x, int y, int length, int vertical, int *value, int min_val, int max_val, int visible_amount) {
    if (!value || length < 36) return 0;
    if (max_val < min_val) max_val = min_val;
    if (*value < min_val) *value = min_val;
    if (*value > max_val) *value = max_val;
    if (visible_amount < 1) visible_amount = 1;

    int thick = 16;
    int btn_sz = 16;
    int range = max_val - min_val;

    LGUIState state;
    lg_ui_save_state(&state, 12.0f);

    int x1 = x, y1 = y;
    int x2 = vertical ? (x + thick) : (x + length);
    int y2 = vertical ? (y + length) : (y + thick);

    setfillstyle(SOLID_FILL, COLOR(212, 216, 222));
    bar(x1, y1, x2, y2);
    setcolor(DARKGRAY);
    rectangle(x1, y1, x2, y2);

    int b1_x1 = x1, b1_y1 = y1;
    int b1_x2 = vertical ? x2 : (x1 + btn_sz);
    int b1_y2 = vertical ? (y1 + btn_sz) : y2;

    int b2_x1 = vertical ? x1 : (x2 - btn_sz);
    int b2_y1 = vertical ? (y2 - btn_sz) : y1;
    int b2_x2 = x2, b2_y2 = y2;

    lg_ui_bevel_rect(b1_x1, b1_y1, b1_x2, b1_y2, LIGHTGRAY, 0);
    lg_ui_bevel_rect(b2_x1, b2_y1, b2_x2, b2_y2, LIGHTGRAY, 0);

    setcolor(BLACK);
    setfillstyle(SOLID_FILL, BLACK);
    if (vertical) {
        int cx = x1 + thick / 2;
        int t1[6] = { cx, y1 + 4, cx - 4, y1 + 11, cx + 4, y1 + 11 };
        int t2[6] = { cx, y2 - 4, cx - 4, y2 - 11, cx + 4, y2 - 11 };
        fillpoly(3, t1);
        fillpoly(3, t2);
    } else {
        int cy = y1 + thick / 2;
        int t1[6] = { x1 + 4, cy, x1 + 11, cy - 4, x1 + 11, cy + 4 };
        int t2[6] = { x2 - 4, cy, x2 - 11, cy - 4, x2 - 11, cy + 4 };
        fillpoly(3, t1);
        fillpoly(3, t2);
    }

    int track_start = (vertical ? y1 : x1) + btn_sz + 1;
    int track_end   = (vertical ? y2 : x2) - btn_sz - 1;
    int track_len   = track_end - track_start;
    if (track_len < 8) track_len = 8;

    int thumb_len = track_len;
    if (range > 0) {
        thumb_len = (track_len * visible_amount) / (range + visible_amount);
        if (thumb_len < 16) thumb_len = 16;
        if (thumb_len > track_len) thumb_len = track_len;
    }

    int travel = track_len - thumb_len;
    int thumb_pos = track_start + ((range > 0 && travel > 0) ? (((*value - min_val) * travel) / range) : 0);

    if (vertical) {
        lg_ui_bevel_rect(x1 + 1, thumb_pos, x2 - 1, thumb_pos + thumb_len, LIGHTGRAY, 0);
    } else {
        lg_ui_bevel_rect(thumb_pos, y1 + 1, thumb_pos + thumb_len, y2 - 1, LIGHTGRAY, 0);
    }

    int changed = 0;
    if (lg_ui_consume_click_in_rect(b1_x1, b1_y1, b1_x2, b1_y2)) {
        if (*value > min_val) { (*value)--; changed = 1; }
    } else if (lg_ui_consume_click_in_rect(b2_x1, b2_y1, b2_x2, b2_y2)) {
        if (*value < max_val) { (*value)++; changed = 1; }
    } else if (range > 0 && travel > 0 && ismousedown()) {
        int mx = mousex(), my = mousey();
        int in_track = vertical
            ? lg_ui_point_in_rect(mx, my, x1, track_start, x2, track_end)
            : lg_ui_point_in_rect(mx, my, track_start, y1, track_end, y2);
        if (in_track) {
            int rel = (vertical ? my : mx) - track_start - thumb_len / 2;
            if (rel < 0) rel = 0;
            if (rel > travel) rel = travel;
            int nv = min_val + (rel * range) / travel;
            if (nv != *value) { *value = nv; changed = 1; }
        }
    }

    lg_ui_restore_state(&state);
    return changed;
}

typedef struct {
    int left, top, right, bottom;
    int inner_w, inner_h;
    int need_v, need_h;
    LGScrollPane *pane;
} LGScrollPaneCtx;

static LGScrollPaneCtx lg_sp_stack[8];
static int lg_sp_depth = 0;

void begin_scrollpane(int left, int top, int right, int bottom, LGScrollPane *pane,
                      int *out_origin_x, int *out_origin_y) {
    if (!pane) return;

    int sb = 16;
    int need_v = (pane->content_h > (bottom - top - 4)) ? 1 : 0;
    int inner_w = (right - left - 4) - (need_v ? sb : 0);
    int need_h = (pane->content_w > inner_w) ? 1 : 0;
    int inner_h = (bottom - top - 4) - (need_h ? sb : 0);
    if (!need_v && pane->content_h > inner_h) {
        need_v = 1;
        inner_w -= sb;
    }
    if (inner_w < 10) inner_w = 10;
    if (inner_h < 10) inner_h = 10;

    int max_sx = (pane->content_w > inner_w) ? (pane->content_w - inner_w) : 0;
    int max_sy = (pane->content_h > inner_h) ? (pane->content_h - inner_h) : 0;
    if (pane->scroll_x < 0) pane->scroll_x = 0;
    if (pane->scroll_x > max_sx) pane->scroll_x = max_sx;
    if (pane->scroll_y < 0) pane->scroll_y = 0;
    if (pane->scroll_y > max_sy) pane->scroll_y = max_sy;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);
    lg_ui_bevel_rect(left, top, right, bottom, WHITE, 1);
    lg_ui_restore_state(&state);

    if (out_origin_x) *out_origin_x = (left + 2) - pane->scroll_x;
    if (out_origin_y) *out_origin_y = (top + 2) - pane->scroll_y;

    if (lg_sp_depth < 8) {
        lg_sp_stack[lg_sp_depth++] = (LGScrollPaneCtx){
            left, top, right, bottom, inner_w, inner_h, need_v, need_h, pane
        };
    }

    begin_clip_rect(left + 2, top + 2, left + 2 + inner_w, top + 2 + inner_h);
}

void end_scrollpane(void) {
    end_clip_rect();
    if (lg_sp_depth <= 0) return;
    LGScrollPaneCtx ctx = lg_sp_stack[--lg_sp_depth];
    LGScrollPane *p = ctx.pane;

    int max_sx = (p->content_w > ctx.inner_w) ? (p->content_w - ctx.inner_w) : 0;
    int max_sy = (p->content_h > ctx.inner_h) ? (p->content_h - ctx.inner_h) : 0;

    if (ctx.need_v) {
        int v_len = (ctx.bottom - ctx.top) - (ctx.need_h ? 16 : 0);
        scrollbar(ctx.right - 16, ctx.top, v_len, 1, &p->scroll_y, 0, max_sy, ctx.inner_h);
    }
    if (ctx.need_h) {
        int h_len = (ctx.right - ctx.left) - (ctx.need_v ? 16 : 0);
        scrollbar(ctx.left, ctx.bottom - 16, h_len, 0, &p->scroll_x, 0, max_sx, ctx.inner_w);
    }
}

/* ============================================================================
 * Split Pane
 * ============================================================================ */

int splitpane(int left, int top, int right, int bottom, int vertical_split,
              float *ratio, int *first_rect4, int *second_rect4) {
    float r = (ratio) ? *ratio : 0.5f;
    if (r < 0.12f) r = 0.12f;
    if (r > 0.88f) r = 0.88f;

    int div_thick = 6;
    int dragged = 0;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);
    setcolor(DARKGRAY);
    rectangle(left, top, right, bottom);

    if (vertical_split) {
        int total_w = (right - left) - div_thick;
        if (total_w < 20) total_w = 20;
        int split_x = left + (int)((float)total_w * r);

        if (ismousedown() && lg_ui_point_in_rect(mousex(), mousey(), split_x - 10, top, split_x + div_thick + 10, bottom)) {
            r = (float)(mousex() - left - div_thick / 2) / (float)total_w;
            if (r < 0.12f) r = 0.12f;
            if (r > 0.88f) r = 0.88f;
            split_x = left + (int)((float)total_w * r);
            dragged = 1;
        }

        lg_ui_bevel_rect(split_x, top + 1, split_x + div_thick, bottom - 1, LIGHTGRAY, 0);
        int mid_y = top + (bottom - top) / 2;
        setcolor(DARKGRAY);
        for (int k = -6; k <= 6; k += 6) {
            putpixel(split_x + 3, mid_y + k, DARKGRAY);
        }

        if (first_rect4) {
            first_rect4[0] = left + 1; first_rect4[1] = top + 1;
            first_rect4[2] = split_x - 1; first_rect4[3] = bottom - 1;
        }
        if (second_rect4) {
            second_rect4[0] = split_x + div_thick + 1; second_rect4[1] = top + 1;
            second_rect4[2] = right - 1; second_rect4[3] = bottom - 1;
        }
    } else {
        int total_h = (bottom - top) - div_thick;
        if (total_h < 20) total_h = 20;
        int split_y = top + (int)((float)total_h * r);

        if (ismousedown() && lg_ui_point_in_rect(mousex(), mousey(), left, split_y - 10, right, split_y + div_thick + 10)) {
            r = (float)(mousey() - top - div_thick / 2) / (float)total_h;
            if (r < 0.12f) r = 0.12f;
            if (r > 0.88f) r = 0.88f;
            split_y = top + (int)((float)total_h * r);
            dragged = 1;
        }

        lg_ui_bevel_rect(left + 1, split_y, right - 1, split_y + div_thick, LIGHTGRAY, 0);
        int mid_x = left + (right - left) / 2;
        for (int k = -6; k <= 6; k += 6) {
            putpixel(mid_x + k, split_y + 3, DARKGRAY);
        }

        if (first_rect4) {
            first_rect4[0] = left + 1; first_rect4[1] = top + 1;
            first_rect4[2] = right - 1; first_rect4[3] = split_y - 1;
        }
        if (second_rect4) {
            second_rect4[0] = left + 1; second_rect4[1] = split_y + div_thick + 1;
            second_rect4[2] = right - 1; second_rect4[3] = bottom - 1;
        }
    }

    if (ratio) *ratio = r;
    lg_ui_restore_state(&state);
    return dragged;
}

/* ============================================================================
 * Desktop Pane, Internal Frame y Layered Pane
 * ============================================================================ */

static int lg_current_ui_layer = LG_LAYER_DEFAULT;
static int lg_next_frame_z = 1;

void desktoppane(int left, int top, int right, int bottom) {
    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    lg_ui_bevel_rect(left, top, right, bottom, COLOR(55, 102, 152), 1);
    for (int y = top + 16; y < bottom - 8; y += 24) {
        for (int x = left + 16; x < right - 8; x += 24) {
            putpixel(x, y, COLOR(85, 132, 182));
        }
    }

    lg_ui_restore_state(&state);
}

static LGInternalFrame *lg_top_clicked_frame = NULL;
static LGInternalFrame *lg_active_drag_frame = NULL;
static int lg_lp_bounds[4] = { 0, 0, 0, 0 };
static int lg_lp_has_bounds = 0;

void layeredpane_begin(int left, int top, int right, int bottom) {
    lg_current_ui_layer = LG_LAYER_DEFAULT;
    lg_top_clicked_frame = NULL;
    lg_lp_bounds[0] = left;
    lg_lp_bounds[1] = top;
    lg_lp_bounds[2] = right;
    lg_lp_bounds[3] = bottom;
    lg_lp_has_bounds = 1;
    begin_clip_rect(left, top, right, bottom);
}

void layeredpane_set_layer(int layer_level) {
    lg_current_ui_layer = layer_level;
}

int layeredpane_get_layer(void) {
    return lg_current_ui_layer;
}

static int lg_cmp_frames_ptr(const void *a, const void *b) {
    const LGInternalFrame *fa = *(const LGInternalFrame *const *)a;
    const LGInternalFrame *fb = *(const LGInternalFrame *const *)b;
    if (!fa || !fb) return 0;
    if (fa->layer != fb->layer) return (fa->layer > fb->layer) - (fa->layer < fb->layer);
    return (fa->z_order > fb->z_order) - (fa->z_order < fb->z_order);
}

void layeredpane_sort_frames(LGInternalFrame *frames[], int num_frames) {
    if (!frames || num_frames <= 0) return;
    if (num_frames > 1) {
        qsort(frames, (size_t)num_frames, sizeof(LGInternalFrame *), lg_cmp_frames_ptr);
    }

    /* Resolver impacto de clic de arriba hacia abajo para no atravesar ventanas */
    lg_procesar_eventos();
    lg_top_clicked_frame = NULL;
    if (ismouseclick() &&
        (!lg_lp_has_bounds ||
         lg_ui_point_in_rect(lg_click_x, lg_click_y,
                             lg_lp_bounds[0], lg_lp_bounds[1],
                             lg_lp_bounds[2], lg_lp_bounds[3]))) {
        int cx = lg_click_x;
        int cy = lg_click_y;
        int title_h = 26;
        for (int i = num_frames - 1; i >= 0; i--) {
            LGInternalFrame *f = frames[i];
            if (!f || f->closed) continue;
            int fx1 = f->x;
            int fy1 = f->y;
            int fw  = (f->w > 120) ? f->w : 120;
            int fh  = (f->h > 60)  ? f->h : 60;
            if (f->minimized) {
                fw = 180;
                fh = title_h + 2;
            }
            if (f->maximized || lg_ui_point_in_rect(cx, cy, fx1, fy1, fx1 + fw, fy1 + fh)) {
                lg_top_clicked_frame = f;
                f->z_order = ++lg_next_frame_z;
                if (num_frames > 1) {
                    qsort(frames, (size_t)num_frames, sizeof(LGInternalFrame *), lg_cmp_frames_ptr);
                }
                break;
            }
        }
    }
}

void layeredpane_end(void) {
    lg_current_ui_layer = LG_LAYER_DEFAULT;
    lg_top_clicked_frame = NULL;
    lg_lp_has_bounds = 0;
    end_clip_rect();
}

int internalframe(LGInternalFrame *frame, const char *title, const int bounds_rect4[4], int *client_rect4) {
    if (!frame || frame->closed) return 0;
    if (frame->z_order == 0) frame->z_order = lg_next_frame_z++;

    int bx1 = bounds_rect4 ? bounds_rect4[0] : 0;
    int by1 = bounds_rect4 ? bounds_rect4[1] : 0;
    int bx2 = bounds_rect4 ? bounds_rect4[2] : getmaxx();
    int by2 = bounds_rect4 ? bounds_rect4[3] : getmaxy();

    int title_h = 26;
    int fw  = (frame->w > 120) ? frame->w : 120;
    int fh  = (frame->h > 60)  ? frame->h : 60;
    if (bounds_rect4) {
        int max_w = (bx2 - bx1) - 4;
        int max_h = (by2 - by1) - 4;
        if (max_w > 120 && fw > max_w) fw = max_w;
        if (max_h > 60  && fh > max_h) fh = max_h;
    }

    int fx1 = frame->x;
    int fy1 = frame->y;

    if (frame->maximized) {
        fx1 = bx1 + 2;
        fy1 = by1 + 2;
        fw  = (bx2 - bx1) - 4;
        fh  = (by2 - by1) - 4;
    } else {
        if (frame->minimized) {
            fw = 180;
            fh = title_h + 2;
        }
        if (bounds_rect4) {
            if (fx1 < bx1) fx1 = bx1;
            if (fy1 < by1) fy1 = by1;
            if (fx1 + fw > bx2) fx1 = bx2 - fw;
            if (fy1 + title_h > by2) fy1 = by2 - title_h;
            if (fx1 < bx1) fx1 = bx1;
            if (fy1 < by1) fy1 = by1;
            frame->x = fx1;
            frame->y = fy1;
        }
    }

    int fx2 = fx1 + fw;
    int fy2 = fy1 + fh;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    int btn_w = 20;
    int close_x1 = fx2 - 4 - btn_w;
    int max_x1   = close_x1 - 3 - btn_w;
    int min_x1   = max_x1 - 3 - btn_w;
    int btn_y1   = fy1 + 4;
    int btn_y2   = fy1 + title_h - 2;

    int can_interact = (lg_top_clicked_frame == NULL || lg_top_clicked_frame == frame);

    /* Botones de ventana y arrastre (solo la ventana superior en el punto del clic) */
    if (can_interact) {
        if (lg_ui_consume_click_in_rect(close_x1, btn_y1, close_x1 + btn_w, btn_y2)) {
            frame->closed = 1;
            frame->dragging = 0;
            if (lg_active_drag_frame == frame) lg_active_drag_frame = NULL;
            lg_ui_restore_state(&state);
            return 0;
        }
        if (lg_ui_consume_click_in_rect(max_x1, btn_y1, max_x1 + btn_w, btn_y2)) {
            frame->z_order = ++lg_next_frame_z;
            if (!frame->maximized) {
                frame->saved_x = frame->x; frame->saved_y = frame->y;
                frame->saved_w = frame->w; frame->saved_h = frame->h;
                frame->maximized = 1;
                frame->minimized = 0;
            } else {
                frame->x = frame->saved_x; frame->y = frame->saved_y;
                frame->w = frame->saved_w; frame->h = frame->saved_h;
                frame->maximized = 0;
            }
        } else if (lg_ui_consume_click_in_rect(min_x1, btn_y1, min_x1 + btn_w, btn_y2)) {
            frame->z_order = ++lg_next_frame_z;
            frame->minimized = !frame->minimized;
            if (frame->minimized) frame->maximized = 0;
        } else if (!frame->maximized &&
                   (lg_active_drag_frame == NULL || lg_active_drag_frame == frame) &&
                   lg_ui_consume_click_in_rect(fx1, fy1, min_x1 - 2, fy1 + title_h)) {
            frame->z_order = ++lg_next_frame_z;
            frame->dragging = 1;
            lg_active_drag_frame = frame;
            frame->drag_dx = lg_click_x - frame->x;
            frame->drag_dy = lg_click_y - frame->y;
        } else if (ismouseclick() && lg_ui_point_in_rect(lg_click_x, lg_click_y, fx1, fy1, fx2, fy2)) {
            frame->z_order = ++lg_next_frame_z;
        }
    }

    if (frame->dragging) {
        if (ismousedown() && !frame->maximized) {
            int nx = mousex() - frame->drag_dx;
            int ny = mousey() - frame->drag_dy;
            if (nx < bx1) nx = bx1;
            if (ny < by1) ny = by1;
            if (nx + fw > bx2) nx = bx2 - fw;
            if (ny + title_h > by2) ny = by2 - title_h;
            frame->x = nx;
            frame->y = ny;
            fx1 = nx; fy1 = ny; fx2 = fx1 + fw; fy2 = fy1 + fh;
            close_x1 = fx2 - 4 - btn_w;
            max_x1   = close_x1 - 3 - btn_w;
            min_x1   = max_x1 - 3 - btn_w;
            btn_y1   = fy1 + 4;
            btn_y2   = fy1 + title_h - 2;
        } else {
            frame->dragging = 0;
            if (lg_active_drag_frame == frame) lg_active_drag_frame = NULL;
        }
    }

    /* Sombra y cuerpo */
    setfillstyle(SOLID_FILL, COLOR(35, 45, 60));
    bar(fx1 + 3, fy1 + 3, fx2 + 3, fy2 + 3);

    lg_ui_bevel_rect(fx1, fy1, fx2, fy2, COLOR(238, 240, 245), 0);
    setcolor(DARKGRAY);
    rectangle(fx1, fy1, fx2, fy2);

    /* Barra de título */
    setfillstyle(SOLID_FILL, COLOR(42, 82, 145));
    bar(fx1 + 2, fy1 + 2, fx2 - 2, fy1 + title_h);

    if (title) {
        begin_clip_rect(fx1 + 6, fy1 + 2, min_x1 - 4, fy1 + title_h);
        setcolor(WHITE);
        settextjustify(LEFT_TEXT, CENTER_TEXT);
        outtextxy(fx1 + 8, fy1 + title_h / 2 + 1, title);
        end_clip_rect();
    }

    lg_ui_bevel_rect(min_x1, btn_y1, min_x1 + btn_w, btn_y2, LIGHTGRAY, 0);
    lg_ui_bevel_rect(max_x1, btn_y1, max_x1 + btn_w, btn_y2, LIGHTGRAY, 0);
    lg_ui_bevel_rect(close_x1, btn_y1, close_x1 + btn_w, btn_y2, COLOR(220, 95, 90), 0);

    setcolor(BLACK);
    line(min_x1 + 5, btn_y2 - 4, min_x1 + btn_w - 5, btn_y2 - 4);
    rectangle(max_x1 + 5, btn_y1 + 4, max_x1 + btn_w - 5, btn_y2 - 4);
    setcolor(WHITE);
    line(close_x1 + 6, btn_y1 + 4, close_x1 + btn_w - 6, btn_y2 - 4);
    line(close_x1 + 6, btn_y2 - 4, close_x1 + btn_w - 6, btn_y1 + 4);

    lg_ui_restore_state(&state);

    if (frame->minimized) return 0;

    if (client_rect4) {
        client_rect4[0] = fx1 + 4;
        client_rect4[1] = fy1 + title_h + 4;
        client_rect4[2] = fx2 - 4;
        client_rect4[3] = fy2 - 4;
    }
    return 1;
}

/* ============================================================================
 * Text Pane (texto enriquecido ligero) y Editor Pane (editor con numeración)
 * ============================================================================ */

static int lg_parse_markup_tag(const char *p, int *bold, int *col, size_t *tag_len) {
    if (*p == '<') {
        if (strncmp(p, "<b>", 3) == 0)  { *bold = 1; *tag_len = 3; return 1; }
        if (strncmp(p, "</b>", 4) == 0) { *bold = 0; *tag_len = 4; return 1; }
    } else if (*p == '[') {
        if (strncmp(p, "[red]", 5) == 0)   { *col = RED; *tag_len = 5; return 1; }
        if (strncmp(p, "[blue]", 6) == 0)  { *col = BLUE; *tag_len = 6; return 1; }
        if (strncmp(p, "[green]", 7) == 0) { *col = GREEN; *tag_len = 7; return 1; }
        if (strncmp(p, "[gray]", 6) == 0)  { *col = DARKGRAY; *tag_len = 6; return 1; }
        if (strncmp(p, "[/red]", 6) == 0 || strncmp(p, "[/blue]", 7) == 0 ||
            strncmp(p, "[/gray]", 7) == 0) {
            *col = BLACK;
            *tag_len = (size_t)(strchr(p, ']') - p + 1);
            return 1;
        }
        if (strncmp(p, "[/green]", 8) == 0) { *col = BLACK; *tag_len = 8; return 1; }
    }
    return 0;
}

void textpane(int left, int top, int right, int bottom, const char *markup_text, int *scroll_y) {
    if (!markup_text || right - left < 40 || bottom - top < 28) return;

    int sb_w = 16;
    int pane_right = right - sb_w - 1;
    int max_w = (pane_right - left) - 16;
    if (max_w < 30) max_w = 30;
    int line_h = 20;
    int vis_lines = (bottom - top - 8) / line_h;
    if (vis_lines < 1) vis_lines = 1;

    int sy = (scroll_y && *scroll_y >= 0) ? *scroll_y : 0;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);
    lg_ui_bevel_rect(left, top, pane_right, bottom, WHITE, 1);

    begin_clip_rect(left + 2, top + 2, pane_right - 2, bottom - 2);
    settextjustify(LEFT_TEXT, TOP_TEXT);

    int cur_line = 0;
    int cur_x = left + 8;
    int bold = 0;
    int col = BLACK;
    int heading = 0;
    int at_bol = 1;

    const char *p = markup_text;
    while (*p) {
        if (at_bol) {
            heading = 0;
            if (p[0] == '#' && p[1] == ' ') {
                heading = 1;
                p += 2;
            } else if ((p[0] == '-' || p[0] == '*') && p[1] == ' ') {
                if (cur_line >= sy && cur_line < sy + vis_lines) {
                    int ry = top + 5 + (cur_line - sy) * line_h;
                    setcolor(COLOR(40, 90, 165));
                    setfillstyle(SOLID_FILL, COLOR(40, 90, 165));
                    fillellipse(left + 13, ry + 8, 2, 2);
                }
                cur_x = left + 22;
                p += 2;
            }
            at_bol = 0;
        }

        if (*p == '\n') {
            cur_line++;
            cur_x = left + 8;
            at_bol = 1;
            p++;
            continue;
        }

        size_t tlen = 0;
        if (lg_parse_markup_tag(p, &bold, &col, &tlen)) {
            p += tlen;
            continue;
        }

        /* Extraer palabra siguiente (hasta espacio, salto o etiqueta) */
        char word[128];
        int wlen = 0;
        while (p[wlen] && p[wlen] != '\n' && p[wlen] != '<' && p[wlen] != '[' && wlen < 120) {
            char c = p[wlen++];
            word[wlen - 1] = c;
            if (c == ' ') break;
        }
        word[wlen] = '\0';
        if (wlen == 0) { p++; continue; }

        if (lg_default_font) {
            TTF_SetFontSize(lg_default_font, heading ? 17.0f : 14.0f);
        }
        int ww = textwidth(word);
        if (cur_x > left + 8 && (cur_x - (left + 8) + ww) > max_w) {
            cur_line++;
            cur_x = left + 8;
        }

        if (cur_line >= sy && cur_line < sy + vis_lines) {
            int ry = top + 4 + (cur_line - sy) * line_h;
            int draw_col = heading ? COLOR(25, 65, 140) : col;
            setcolor(draw_col);
            outtextxy(cur_x, ry, word);
            if (bold || heading) {
                outtextxy(cur_x + 1, ry, word);
            }
        }
        cur_x += ww;
        p += wlen;
    }
    end_clip_rect();

    int total_lines = cur_line + 1;
    int max_sy = (total_lines > vis_lines) ? (total_lines - vis_lines) : 0;
    if (sy > max_sy) sy = max_sy;

    lg_ui_restore_state(&state);
    scrollbar(pane_right + 1, top, bottom - top, 1, &sy, 0, max_sy, vis_lines);
    if (scroll_y) *scroll_y = sy;
}

static int lg_is_editor_kw(const char *tok) {
    static const char *const kws[] = {
        "int", "void", "char", "float", "double", "long", "short", "unsigned",
        "if", "else", "for", "while", "do", "switch", "case", "break", "return",
        "struct", "typedef", "const", "static", "class", "public", "private", NULL
    };
    for (int i = 0; kws[i] != NULL; i++) {
        if (strcmp(tok, kws[i]) == 0) return 1;
    }
    return 0;
}

static void lg_draw_highlighted_line(int x, int y, const char *line_str) {
    int cx = x;
    const char *p = line_str;

    if (*p == '#') {
        setcolor(COLOR(145, 35, 140));
        outtextxy(cx, y, p);
        return;
    }

    while (*p) {
        if (p[0] == '/' && p[1] == '/') {
            setcolor(COLOR(45, 130, 60));
            outtextxy(cx, y, p);
            return;
        }
        if (*p == '"' || *p == '\'') {
            char q = *p;
            char lit[256];
            int n = 0;
            lit[n++] = *p++;
            while (*p && n < 250) {
                lit[n++] = *p;
                if (*p == '\\' && p[1] && n < 250) { p++; lit[n++] = *p; }
                else if (*p == q) { p++; break; }
                p++;
            }
            lit[n] = '\0';
            setcolor(COLOR(175, 50, 35));
            outtextxy(cx, y, lit);
            cx += textwidth(lit);
            continue;
        }
        if (isalpha((unsigned char)*p) || *p == '_') {
            char id[128];
            int n = 0;
            while ((isalnum((unsigned char)*p) || *p == '_') && n < 120) {
                id[n++] = *p++;
            }
            id[n] = '\0';
            setcolor(lg_is_editor_kw(id) ? COLOR(20, 75, 180) : BLACK);
            outtextxy(cx, y, id);
            cx += textwidth(id);
            continue;
        }
        if (isdigit((unsigned char)*p)) {
            char num[64];
            int n = 0;
            while (isalnum((unsigned char)*p) && n < 60) num[n++] = *p++;
            num[n] = '\0';
            setcolor(COLOR(165, 95, 10));
            outtextxy(cx, y, num);
            cx += textwidth(num);
            continue;
        }

        char sym[32];
        int n = 0;
        while (*p && !isalnum((unsigned char)*p) && *p != '_' && *p != '"' && *p != '\'' &&
               !(p[0] == '/' && p[1] == '/') && n < 28) {
            sym[n++] = *p++;
        }
        sym[n] = '\0';
        setcolor(BLACK);
        outtextxy(cx, y, sym);
        cx += textwidth(sym);
    }
}

int editorpane(int left, int top, int right, int bottom, char *buffer, int max_len,
               int *scroll_y, int *cursor_line, int *is_focused) {
    if (!buffer || max_len <= 1 || right - left < 80 || bottom - top < 32) return 0;

    int sb_w = 16;
    int gutter_w = 38;
    int body_right = right - sb_w - 1;
    int line_h = 18;
    int vis_lines = (bottom - top - 6) / line_h;
    if (vis_lines < 1) vis_lines = 1;

    int focused = (is_focused && *is_focused) ? 1 : 0;
    int sy = (scroll_y && *scroll_y >= 0) ? *scroll_y : 0;

    LGUIState state;
    lg_ui_save_state(&state, 14.0f);

    int click_x = 0, click_y = 0;
    if (lg_ui_frame_click(&click_x, &click_y)) {
        if (lg_ui_point_in_rect(click_x, click_y, left, top, body_right, bottom)) {
            focused = 1;
            clearmouseclick();
        } else if (!lg_ui_point_in_rect(click_x, click_y, body_right + 1, top, right, bottom)) {
            focused = 0;
        }
        if (is_focused) *is_focused = focused;
    }

    int auto_scroll = 0;
    if (focused) {
        lg_ui_text_focus_mode = LG_UI_TEXT_FOCUS_EDITOR;
        int key;
        while ((key = lg_pop_key_for_multiline(1)) != 0) {
            int len = (int)strlen(buffer);
            if ((key == '\b' || key == 8) && len > 0) {
                buffer[--len] = '\0';
                auto_scroll = 1;
            } else if (key == 9 && len + 4 < max_len - 1) {
                memcpy(buffer + len, "    ", 4);
                buffer[len + 4] = '\0';
                auto_scroll = 1;
            } else if ((key == '\n' || (key >= 32 && key <= 126)) && len < max_len - 1) {
                buffer[len++] = (char)key;
                buffer[len] = '\0';
                auto_scroll = 1;
            }
        }
    }

    const char *starts[512];
    int lens[512];
    int total_lines = 0;
    const char *p = buffer;
    while (total_lines < 512) {
        starts[total_lines] = p;
        const char *nl = strchr(p, '\n');
        if (!nl) {
            lens[total_lines++] = (int)strlen(p);
            break;
        }
        lens[total_lines++] = (int)(nl - p);
        p = nl + 1;
    }
    if (total_lines == 0) {
        starts[0] = "";
        lens[0] = 0;
        total_lines = 1;
    }
    if (cursor_line) *cursor_line = total_lines;

    int max_sy = (total_lines > vis_lines) ? (total_lines - vis_lines) : 0;
    if (auto_scroll) sy = max_sy;
    if (sy > max_sy) sy = max_sy;

    setfillstyle(SOLID_FILL, WHITE);
    bar(left, top, body_right, bottom);
    setfillstyle(SOLID_FILL, COLOR(232, 235, 242));
    bar(left + 1, top + 1, left + gutter_w, bottom - 1);
    setcolor(COLOR(195, 200, 210));
    line(left + gutter_w, top + 1, left + gutter_w, bottom - 1);
    setcolor(focused ? BLUE : DARKGRAY);
    rectangle(left, top, body_right, bottom);

    begin_clip_rect(left + 1, top + 2, body_right - 2, bottom - 2);
    for (int i = 0; i < vis_lines && (sy + i) < total_lines; i++) {
        int idx = sy + i;
        int ry = top + 3 + i * line_h;

        if (focused && idx == total_lines - 1) {
            setfillstyle(SOLID_FILL, COLOR(236, 244, 255));
            bar(left + gutter_w + 1, ry, body_right - 2, ry + line_h - 1);
        }

        char lnum[16];
        snprintf(lnum, sizeof(lnum), "%d", idx + 1);
        setcolor(COLOR(110, 118, 132));
        settextjustify(RIGHT_TEXT, TOP_TEXT);
        outtextxy(left + gutter_w - 6, ry, lnum);

        char row[256];
        int rl = lens[idx];
        if (rl >= (int)sizeof(row)) rl = (int)sizeof(row) - 1;
        memcpy(row, starts[idx], (size_t)rl);
        row[rl] = '\0';

        settextjustify(LEFT_TEXT, TOP_TEXT);
        lg_draw_highlighted_line(left + gutter_w + 6, ry, row);

        if (focused && idx == total_lines - 1 && ((SDL_GetTicks() / 500) % 2 == 0)) {
            int cw = textwidth(row);
            setcolor(BLACK);
            line(left + gutter_w + 6 + cw + 1, ry + 1,
                 left + gutter_w + 6 + cw + 1, ry + line_h - 2);
        }
    }
    end_clip_rect();

    lg_ui_restore_state(&state);
    scrollbar(body_right + 1, top, bottom - top, 1, &sy, 0, max_sy, vis_lines);
    if (scroll_y) *scroll_y = sy;
    return focused;
}
