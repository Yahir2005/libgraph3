#include "../internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LG_UI_MAX_WIDGETS 256
#define LG_UI_TEXT_CAP    256

typedef enum {
    LG_W_NONE = 0,
    LG_W_PANEL,
    LG_W_LABEL,
    LG_W_SEPARATOR,
    LG_W_BUTTON,
    LG_W_TOGGLEBUTTON,
    LG_W_CHECKBOX,
    LG_W_RADIOBUTTON,
    LG_W_BUTTONGROUP,
    LG_W_SLIDER,
    LG_W_SPINNER,
    LG_W_PROGRESSBAR,
    LG_W_TEXTFIELD,
    LG_W_PASSWORDFIELD,
    LG_W_FORMATTEDFIELD,
    LG_W_FORMATTEDMASK,
    LG_W_TEXTAREA,
    LG_W_COMBOBOX,
    LG_W_LISTVIEW,
    LG_W_TREEVIEW,
    LG_W_TOOLBAR,
    LG_W_TEXTPANE,
    LG_W_EDITORPANE
} LGWidgetType;

typedef struct {
    LGWidgetType type;
    int visible;
    int a, b, c, d;          /* geometry: (x,y,w,h) or (left,top,right,bottom) */
    int extra1, extra2, extra3; /* color / vertical / min / format / etc. */
    char text[LG_UI_TEXT_CAP];
    const char *const_text;  /* large static text such as textpane markup */

    int *int_ptr;
    char *buf_ptr;
    int buf_max;
    const char **items;
    int num_items;
    LGTreeNode *nodes;

    int focused;
    int open;
    int scroll_y;
    int cursor_line;

    ui_callback_t cb;
    ui_index_callback_t idx_cb;
    void *userdata;
} LGWidget;

static LGWidget g_widgets[LG_UI_MAX_WIDGETS];
static int g_widget_count = 0;
static int g_ui_bg_color = COLOR(238, 242, 247);
static int g_ui_running = 0;
static ui_callback_t g_draw_cb = NULL;
static void *g_draw_ud = NULL;
static ui_key_callback_t g_key_cb = NULL;
static void *g_key_ud = NULL;

static int ui_is_focusable_text(const LGWidget *w) {
    if (!w || !w->visible) return 0;
    switch (w->type) {
        case LG_W_TEXTFIELD:
        case LG_W_PASSWORDFIELD:
        case LG_W_FORMATTEDFIELD:
        case LG_W_FORMATTEDMASK:
        case LG_W_TEXTAREA:
        case LG_W_EDITORPANE:
            return 1;
        default:
            return 0;
    }
}

static int ui_alloc_widget(LGWidgetType type) {
    if (g_widget_count >= LG_UI_MAX_WIDGETS) return -1;
    int id = g_widget_count++;
    memset(&g_widgets[id], 0, sizeof(LGWidget));
    g_widgets[id].type = type;
    g_widgets[id].visible = 1;
    return id;
}

static void ui_copy_text(char *dst, const char *src) {
    if (!dst) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, LG_UI_TEXT_CAP, "%s", src);
}

void ui_reset(void) {
    memset(g_widgets, 0, sizeof(g_widgets));
    g_widget_count = 0;
    g_ui_bg_color = COLOR(238, 242, 247);
    g_ui_running = 0;
    g_draw_cb = NULL;
    g_draw_ud = NULL;
    g_key_cb = NULL;
    g_key_ud = NULL;
}

void ui_set_background(int color) {
    g_ui_bg_color = color;
}

void ui_set_draw_callback(ui_callback_t cb, void *userdata) {
    g_draw_cb = cb;
    g_draw_ud = userdata;
}

void ui_set_key_callback(ui_key_callback_t cb, void *userdata) {
    g_key_cb = cb;
    g_key_ud = userdata;
}

void ui_quit(void) {
    g_ui_running = 0;
}

void ui_set_visible(int widget_id, int visible) {
    if (widget_id < 0 || widget_id >= g_widget_count) return;
    g_widgets[widget_id].visible = visible ? 1 : 0;
    if (!visible) {
        g_widgets[widget_id].focused = 0;
        g_widgets[widget_id].open = 0;
    }
}

void ui_set_text(int widget_id, const char *text) {
    if (widget_id < 0 || widget_id >= g_widget_count) return;
    ui_copy_text(g_widgets[widget_id].text, text);
    if (g_widgets[widget_id].type == LG_W_TEXTPANE) {
        g_widgets[widget_id].const_text = text;
    }
}

void ui_set_focus(int widget_id) {
    for (int i = 0; i < g_widget_count; i++) {
        g_widgets[i].focused = 0;
    }
    if (widget_id >= 0 && widget_id < g_widget_count &&
        ui_is_focusable_text(&g_widgets[widget_id])) {
        g_widgets[widget_id].focused = 1;
    }
}

/* ------------------------------------------------------------------------- */
/* Constructores de widgets retenidos                                         */
/* ------------------------------------------------------------------------- */

int ui_add_panel(int left, int top, int right, int bottom, const char *title) {
    int id = ui_alloc_widget(LG_W_PANEL);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    ui_copy_text(g_widgets[id].text, title);
    return id;
}

int ui_add_label(int x, int y, const char *text, int color) {
    int id = ui_alloc_widget(LG_W_LABEL);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].extra1 = color;
    ui_copy_text(g_widgets[id].text, text);
    return id;
}

int ui_add_separator(int x, int y, int length, int vertical) {
    int id = ui_alloc_widget(LG_W_SEPARATOR);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = length;
    g_widgets[id].extra1 = vertical ? 1 : 0;
    return id;
}

int ui_add_button(int left, int top, int right, int bottom, const char *text,
                  ui_callback_t on_click, void *userdata) {
    int id = ui_alloc_widget(LG_W_BUTTON);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    ui_copy_text(g_widgets[id].text, text);
    g_widgets[id].cb = on_click;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_togglebutton(int left, int top, int right, int bottom, const char *text,
                        int *active, ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_TOGGLEBUTTON);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    ui_copy_text(g_widgets[id].text, text);
    g_widgets[id].int_ptr = active;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_checkbox(int x, int y, const char *text, int *state,
                    ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_CHECKBOX);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    ui_copy_text(g_widgets[id].text, text);
    g_widgets[id].int_ptr = state;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_radiobutton(int x, int y, const char *text, int value, int *group_selected,
                       ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_RADIOBUTTON);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].extra1 = value;
    ui_copy_text(g_widgets[id].text, text);
    g_widgets[id].int_ptr = group_selected;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_buttongroup(int x, int y, const char *options[], int num_options,
                       int *selected_index, int horizontal,
                       ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_BUTTONGROUP);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].items = options;
    g_widgets[id].num_items = num_options;
    g_widgets[id].int_ptr = selected_index;
    g_widgets[id].extra1 = horizontal ? 1 : 0;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_slider(int x, int y, int len, const char *text, int *value,
                  ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_SLIDER);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = len;
    ui_copy_text(g_widgets[id].text, text);
    g_widgets[id].int_ptr = value;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_spinner(int x, int y, int width, int *value,
                   int min_val, int max_val, int step,
                   ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_SPINNER);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = width;
    g_widgets[id].int_ptr = value;
    g_widgets[id].extra1 = min_val;
    g_widgets[id].extra2 = max_val;
    g_widgets[id].extra3 = step;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_progressbar(int left, int top, int right, int bottom, int *percent) {
    int id = ui_alloc_widget(LG_W_PROGRESSBAR);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    g_widgets[id].int_ptr = percent;
    return id;
}

int ui_add_textfield(int x, int y, int width, char *buffer, int max_len) {
    int id = ui_alloc_widget(LG_W_TEXTFIELD);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = width;
    g_widgets[id].buf_ptr = buffer;
    g_widgets[id].buf_max = max_len;
    return id;
}

int ui_add_passwordfield(int x, int y, int width, char *buffer, int max_len) {
    int id = ui_alloc_widget(LG_W_PASSWORDFIELD);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = width;
    g_widgets[id].buf_ptr = buffer;
    g_widgets[id].buf_max = max_len;
    return id;
}

int ui_add_formattedfield(int x, int y, int width, char *buffer, int max_len, int format_type) {
    int id = ui_alloc_widget(LG_W_FORMATTEDFIELD);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = width;
    g_widgets[id].buf_ptr = buffer;
    g_widgets[id].buf_max = max_len;
    g_widgets[id].extra1 = format_type;
    return id;
}

int ui_add_formattedfield_mask(int x, int y, int width, char *buffer, int max_len, const char *mask) {
    int id = ui_alloc_widget(LG_W_FORMATTEDMASK);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = width;
    g_widgets[id].buf_ptr = buffer;
    g_widgets[id].buf_max = max_len;
    ui_copy_text(g_widgets[id].text, mask);
    return id;
}

int ui_add_textarea(int left, int top, int right, int bottom, char *buffer, int max_len) {
    int id = ui_alloc_widget(LG_W_TEXTAREA);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    g_widgets[id].buf_ptr = buffer;
    g_widgets[id].buf_max = max_len;
    return id;
}

int ui_add_combobox(int x, int y, int width, const char *items[], int num_items,
                    int *selected_index, ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_COMBOBOX);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = width;
    g_widgets[id].items = items;
    g_widgets[id].num_items = num_items;
    g_widgets[id].int_ptr = selected_index;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_listview(int left, int top, int right, int bottom, const char *items[], int num_items,
                    int *selected_index, ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_LISTVIEW);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    g_widgets[id].items = items;
    g_widgets[id].num_items = num_items;
    g_widgets[id].int_ptr = selected_index;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_treeview(int left, int top, int right, int bottom, LGTreeNode nodes[], int num_nodes,
                    int *selected_index, ui_callback_t on_change, void *userdata) {
    int id = ui_alloc_widget(LG_W_TREEVIEW);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    g_widgets[id].nodes = nodes;
    g_widgets[id].num_items = num_nodes;
    g_widgets[id].int_ptr = selected_index;
    g_widgets[id].cb = on_change;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_toolbar(int x, int y, int width, int height, const char *items[], int num_items,
                   ui_index_callback_t on_click, void *userdata) {
    int id = ui_alloc_widget(LG_W_TOOLBAR);
    if (id < 0) return -1;
    g_widgets[id].a = x;
    g_widgets[id].b = y;
    g_widgets[id].c = width;
    g_widgets[id].d = height;
    g_widgets[id].items = items;
    g_widgets[id].num_items = num_items;
    g_widgets[id].idx_cb = on_click;
    g_widgets[id].userdata = userdata;
    return id;
}

int ui_add_textpane(int left, int top, int right, int bottom, const char *markup_text) {
    int id = ui_alloc_widget(LG_W_TEXTPANE);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    g_widgets[id].const_text = markup_text;
    return id;
}

int ui_add_editorpane(int left, int top, int right, int bottom, char *buffer, int max_len) {
    int id = ui_alloc_widget(LG_W_EDITORPANE);
    if (id < 0) return -1;
    g_widgets[id].a = left;
    g_widgets[id].b = top;
    g_widgets[id].c = right;
    g_widgets[id].d = bottom;
    g_widgets[id].buf_ptr = buffer;
    g_widgets[id].buf_max = max_len;
    return id;
}

/* ------------------------------------------------------------------------- */
/* Motor de renderizado y eventos retenidos (ui_step / ui_run)                */
/* ------------------------------------------------------------------------- */

static void ui_cycle_focus_tab(void) {
    int cur = -1;
    for (int i = 0; i < g_widget_count; i++) {
        if (ui_is_focusable_text(&g_widgets[i]) && g_widgets[i].focused) {
            cur = i;
            break;
        }
    }
    for (int step = 1; step <= g_widget_count; step++) {
        int next = (cur + step) % g_widget_count;
        if (ui_is_focusable_text(&g_widgets[next])) {
            ui_set_focus(next);
            return;
        }
    }
}

static int ui_point_in_open_combobox_popup(int px, int py) {
    for (int i = 0; i < g_widget_count; i++) {
        const LGWidget *w = &g_widgets[i];
        if (!w->visible || w->type != LG_W_COMBOBOX || !w->open) continue;
        int popup_rows = (w->num_items > 8) ? 8 : w->num_items;
        int popup_top = w->b + 29;
        int popup_bottom = popup_top + popup_rows * 24 + 2;
        if (lg_ui_point_in_rect(px, py, w->a, popup_top, w->a + w->c, popup_bottom)) {
            return 1;
        }
    }
    return 0;
}

static void ui_draw_widget(LGWidget *w) {
    if (!w || !w->visible) return;
    switch (w->type) {
        case LG_W_PANEL:
            panel(w->a, w->b, w->c, w->d, w->text);
            break;
        case LG_W_LABEL:
            setcolor(w->extra1);
            outtextxy(w->a, w->b, w->text);
            break;
        case LG_W_SEPARATOR:
            separator(w->a, w->b, w->c, w->extra1);
            break;
        case LG_W_BUTTON:
            if (button(w->a, w->b, w->c, w->d, w->text) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_TOGGLEBUTTON:
            if (togglebutton(w->a, w->b, w->c, w->d, w->text, w->int_ptr) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_CHECKBOX:
            setcolor(BLACK);
            if (checkbox(w->a, w->b, w->text, w->int_ptr) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_RADIOBUTTON:
            setcolor(BLACK);
            if (radiobutton(w->a, w->b, w->text, w->extra1, w->int_ptr) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_BUTTONGROUP:
            setcolor(BLACK);
            if (buttongroup(w->a, w->b, w->items, w->num_items, w->int_ptr, w->extra1) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_SLIDER:
            setcolor(BLACK);
            if (slider(w->a, w->b, w->c, w->text, w->int_ptr) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_SPINNER:
            if (spinner(w->a, w->b, w->c, w->int_ptr, w->extra1, w->extra2, w->extra3) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_PROGRESSBAR:
            progressbar(w->a, w->b, w->c, w->d, w->int_ptr ? *w->int_ptr : 0);
            break;
        case LG_W_TEXTFIELD:
            textfield(w->a, w->b, w->c, w->buf_ptr, w->buf_max, &w->focused);
            break;
        case LG_W_PASSWORDFIELD:
            passwordfield(w->a, w->b, w->c, w->buf_ptr, w->buf_max, &w->focused);
            break;
        case LG_W_FORMATTEDFIELD:
            formattedfield(w->a, w->b, w->c, w->buf_ptr, w->buf_max, w->extra1, &w->focused);
            break;
        case LG_W_FORMATTEDMASK:
            formattedfield_mask(w->a, w->b, w->c, w->buf_ptr, w->buf_max, w->text, &w->focused);
            break;
        case LG_W_TEXTAREA:
            textarea(w->a, w->b, w->c, w->d, w->buf_ptr, w->buf_max, &w->scroll_y, &w->focused);
            break;
        case LG_W_COMBOBOX:
            if (combobox(w->a, w->b, w->c, w->items, w->num_items, w->int_ptr, &w->open) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_LISTVIEW:
            if (listview(w->a, w->b, w->c, w->d, w->items, w->num_items, w->int_ptr, &w->scroll_y) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_TREEVIEW:
            if (treeview(w->a, w->b, w->c, w->d, w->nodes, w->num_items, w->int_ptr, &w->scroll_y) && w->cb) {
                w->cb(w->userdata);
            }
            break;
        case LG_W_TOOLBAR: {
            int idx = toolbar(w->a, w->b, w->c, w->d, w->items, w->num_items);
            if (idx >= 0 && w->idx_cb) {
                w->idx_cb(idx, w->userdata);
            }
            break;
        }
        case LG_W_TEXTPANE:
            textpane(w->a, w->b, w->c, w->d, w->const_text ? w->const_text : w->text, &w->scroll_y);
            break;
        case LG_W_EDITORPANE:
            editorpane(w->a, w->b, w->c, w->d, w->buf_ptr, w->buf_max,
                       &w->scroll_y, &w->cursor_line, &w->focused);
            break;
        default:
            break;
    }
}

void ui_step(void) {
    setbkcolor(g_ui_bg_color);
    cleardevice();

    if (g_draw_cb) {
        g_draw_cb(g_draw_ud);
    }

    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, TOP_TEXT);

    /*
     * Si hay un combobox abierto y el clic cae sobre su lista desplegable,
     * protegemos el clic durante la Pasada 1 para no activar controles debajo.
     */
    int saved_click = 0;
    if (lg_frame_has_click && ismouseclick() &&
        ui_point_in_open_combobox_popup(lg_click_x, lg_click_y)) {
        saved_click = 1;
        clearmouseclick();
    }

    /* Pasada 1: todos los widgets excepto comboboxes */
    for (int i = 0; i < g_widget_count; i++) {
        if (g_widgets[i].type == LG_W_COMBOBOX) continue;
        ui_draw_widget(&g_widgets[i]);
    }

    /* Pasada 2: comboboxes (sus menús desplegables siempre quedan arriba) */
    if (saved_click) {
        lg_mouse_clicked = 1;
    }
    for (int i = 0; i < g_widget_count; i++) {
        if (g_widgets[i].type != LG_W_COMBOBOX) continue;
        ui_draw_widget(&g_widgets[i]);
    }

    /* Teclas de control globales (TAB cambia foco, ESC cierra ui_run) */
    if (kbhit()) {
        int ch = getch();
        if (ch == 9) {
            ui_cycle_focus_tab();
        } else if (ch == 27) {
            if (g_key_cb) g_key_cb(ch, g_key_ud);
            g_ui_running = 0;
        } else if (g_key_cb) {
            g_key_cb(ch, g_key_ud);
        }
    }

    delay(16);
}

void ui_run(void) {
    g_ui_running = 1;
    while (g_ui_running) {
        ui_step();
    }
}
