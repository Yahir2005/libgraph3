#ifndef LIBGRAPH3_H
#define LIBGRAPH3_H

#ifdef __cplusplus
#include <cstddef>
#include <string>
#include <vector>
extern "C" {
#endif

#define DETECT 0

/* Drivers gráficos clásicos de BGI */
#define CGA      1
#define MCGA     2
#define EGA      3
#define EGA64    4
#define EGAMONO  5
#define IBM8514  6
#define HERCMONO 7
#define ATT400   8
#define VGA      9
#define PC3270   10
#define SVGA     11

/* Modos de video BGI */
#define CGAC0    0
#define CGAC1    1
#define CGAC2    2
#define CGAC3    3
#define CGAHI    4
#define EGALO    0
#define EGAHI    1
#define VGALO    0
#define VGAMED   1
#define VGAHI    2
#define IBM8514LO 0
#define IBM8514HI 1
#define SVGA_640x480   0
#define SVGA_800x600   1
#define SVGA_1024x768  2
#define SVGA_1280x720  3
#define SVGA_1280x1024 4

/* Códigos de estado BGI */
#define grOk             0
#define grNoInitGraph   -1
#define grNotDetected   -2
#define grFileNotFound  -3
#define grInvalidDriver -4
#define grNoLoadMem     -5
#define grNoScanMem     -6
#define grNoFloodMem    -7
#define grFontNotFound  -8
#define grNoFontMem     -9
#define grInvalidMode   -10
#define grError         -11
#define grIOerror       -12
#define grInvalidFont   -13
#define grInvalidFontNum -14
#define grInvalidVersion -18

#define CURRENT_DRIVER  -1
#define MAXCOLORS       15

/* Fuentes y estilos de línea clásicos de BGI */
#define DEFAULT_FONT     0
#define TRIPLEX_FONT     1
#define SMALL_FONT       2
#define SANS_SERIF_FONT  3
#define GOTHIC_FONT      4
#define SCRIPT_FONT      5
#define SIMPLEX_FONT     6
#define TRIPLEX_SCR_FONT 7
#define COMPLEX_FONT     8
#define EUROPEAN_FONT    9
#define BOLD_FONT        10
#define HORIZ_DIR        0
#define VERT_DIR         1
#define USER_CHAR_SIZE   0

#define SOLID_LINE   0
#define DOTTED_LINE  1
#define CENTER_LINE  2
#define DASHED_LINE  3
#define USERBIT_LINE 4
#define NORM_WIDTH   1
#define THICK_WIDTH  3

/* Paleta clásica de BGI */
#define BLACK 0
#define BLUE 1
#define GREEN 2
#define CYAN 3
#define RED 4
#define MAGENTA 5
#define BROWN 6
#define LIGHTGRAY 7
#define DARKGRAY 8
#define LIGHTBLUE 9
#define LIGHTGREEN 10
#define LIGHTCYAN 11
#define LIGHTRED 12
#define LIGHTMAGENTA 13
#define YELLOW 14
#define WHITE 15

/* Estilos de Relleno */
#define EMPTY_FILL 0
#define SOLID_FILL 1

/* Macros para settextjustify */
#define LEFT_TEXT    0
#define CENTER_TEXT  1
#define RIGHT_TEXT   2
#define BOTTOM_TEXT  0
#define TOP_TEXT     2

/* Macro para True Color (El bit 24 en 1 indica que es RGB personalizado) */
#define COLOR(r, g, b) (0x01000000 | (((r) & 0xFF) << 16) | (((g) & 0xFF) << 8) | ((b) & 0xFF))

/* Memoria Visual y Sprites */
#define COPY_PUT 0
#define XOR_PUT  1
#define OR_PUT   2
#define AND_PUT  3
#define NOT_PUT  4

struct linesettingstype {
    int linestyle;
    unsigned int upattern;
    int thickness;
};

struct textsettingstype {
    int font;
    int direction;
    int charsize;
    int horiz;
    int vert;
};

struct fillsettingstype {
    int pattern;
    int color;
};

struct viewporttype {
    int left, top, right, bottom;
    int clip;
};

struct arccoordstype {
    int x, y;
    int xstart, ystart, xend, yend;
};

struct palettetype {
    unsigned char size;
    signed char colors[MAXCOLORS + 1];
};

/* Inicialización y Control de Modo BGI */
void initgraph(int *graphdriver, int *graphmode, const char *pathtodriver);
void detectgraph(int *graphdriver, int *graphmode);
void initwindow(int width, int height, const char* title);
void closegraph(void);
void delay(int millis);
int graphresult(void);
const char *grapherrormsg(int errorcode);
void graphdefaults(void);
void setlinestyle(int linestyle, unsigned int upattern, int thickness);
void getlinesettings(struct linesettingstype *lineinfo);
int getmaxcolor(void);
int getmaxmode(void);
int getgraphmode(void);
void setgraphmode(int mode);
void restorecrtmode(void);
const char *getdrivername(void);
const char *getmodename(int mode_number);
void getmoderange(int graphdriver, int *lomode, int *himode);
void getaspectratio(int *xasp, int *yasp);
void setaspectratio(int xasp, int yasp);

/* Viewports y Paginación */
void setviewport(int left, int top, int right, int bottom, int clip);
void clearviewport(void);
void getviewsettings(struct viewporttype *viewport);
void setactivepage(int page);
void setvisualpage(int page);

/* Geometría Avanzada y Rellenos */
void drawpoly(int numpoints, const int *polypoints);
void fillpoly(int numpoints, const int *polypoints);
void ellipse(int x, int y, int stangle, int endangle, int xradius, int yradius);
void fillellipse(int x, int y, int xradius, int yradius);
void arc(int x, int y, int stangle, int endangle, int radius);
void pieslice(int x, int y, int stangle, int endangle, int radius);
void sector(int x, int y, int stangle, int endangle, int xradius, int yradius);
void getarccoords(struct arccoordstype *arccoords);

/* Nuevas primitivas de dibujo y Paleta */
void setcolor(int color);
void setbkcolor(int color);
void cleardevice(void);
void line(int x1, int y1, int x2, int y2);
void setpalette(int colornum, int color);
void setallpalette(const struct palettetype *palette);
void setrgbpalette(int colornum, int red, int green, int blue);
void getpalette(struct palettetype *palette);
struct palettetype *getdefaultpalette(void);
int getpalettesize(void);

/* Geometría */
void putpixel(int x, int y, int color);
unsigned int getpixel(int x, int y);
void rectangle(int left, int top, int right, int bottom);
void circle(int x, int y, int radius);

/* Figuras con Relleno */
void setfillstyle(int pattern, int color);
void getfillsettings(struct fillsettingstype *fillinfo);
void bar(int left, int top, int right, int bottom);
void bar3d(int left, int top, int right, int bottom, int depth, int topflag);
void floodfill(int x, int y, int border);

/* Cursor Gráfico */
void moveto(int x, int y);
void lineto(int x, int y);
void moverel(int dx, int dy);
void linerel(int dx, int dy);

/* Interacción y Eventos */
int kbhit(void);
int getch(void);

/* Texto moderno y BGI */
void outtext(const char *textstring);
void outtextxy(int x, int y, const char *text);

int getmaxx(void);
int getmaxy(void);
int textwidth(const char *text);
int textheight(const char *text);

/* Lectores de Estado (Getters) */
int getx(void);
int gety(void);
int getcolor(void);
int getbkcolor(void);

/* Funciones de Texto Dinámico */
void settextstyle(int font, int direction, int charsize);
void settextjustify(int horiz, int vert);
void setusercharsize(int multx, int divx, int multy, int divy);
void gettextsettings(struct textsettingstype *texttypeinfo);

unsigned int imagesize(int left, int top, int right, int bottom);
void getimage(int left, int top, int right, int bottom, void *bitmap);
void putimage(int left, int top, void *bitmap, int op);
void readimagefile(const char *filename, int left, int top, int right, int bottom);

/* Modos para Formatted Field */
#define LG_FMT_INTEGER 0
#define LG_FMT_DECIMAL 1
#define LG_FMT_DATE    2
#define LG_FMT_UPPER   3
#define LG_FMT_ALPHA   4

/* Niveles Z estándar para Layered Pane / Internal Frames */
#define LG_LAYER_DESKTOP 0
#define LG_LAYER_DEFAULT 100
#define LG_LAYER_PALETTE 200
#define LG_LAYER_MODAL   300
#define LG_LAYER_POPUP   400
#define LG_LAYER_DRAG    500

typedef struct {
    const char *label;
    int depth;
    int has_children;
    int expanded;
} LGTreeNode;

typedef struct {
    int content_w;
    int content_h;
    int scroll_x;
    int scroll_y;
} LGScrollPane;

typedef struct {
    int x, y, w, h;
    int saved_x, saved_y, saved_w, saved_h;
    int minimized;
    int maximized;
    int closed;
    int layer;
    int z_order;
    int dragging;
    int drag_dx;
    int drag_dy;
} LGInternalFrame;

/* Soporte para Ratón y UI */
int ismouseclick(void);
void clearmouseclick(void);
int ismousedown(void);
int mousex(void);
int mousey(void);
int button(int left, int top, int right, int bottom, const char *text);
int togglebutton(int left, int top, int right, int bottom, const char *text, int *active);
int checkbox(int x, int y, const char *text, int *estado);
int radiobutton(int x, int y, const char *text, int value, int *group_selected);
int buttongroup(int x, int y, const char *options[], int num_options, int *selected_index, int horizontal);
void separator(int x, int y, int length, int vertical);
void panel(int left, int top, int right, int bottom, const char *title);
void progressbar(int left, int top, int right, int bottom, int porcentaje);
int slider(int x, int y, int len, const char *text, int *valor);
int spinner(int x, int y, int width, int *value, int min_val, int max_val, int step);
int textfield(int x, int y, int width, char *buffer, int max_len, int *is_focused);
int passwordfield(int x, int y, int width, char *buffer, int max_len, int *is_focused);
int formattedfield(int x, int y, int width, char *buffer, int max_len, int format_type, int *is_focused);
int formattedfield_mask(int x, int y, int width, char *buffer, int max_len, const char *mask, int *is_focused);
int textarea(int left, int top, int right, int bottom, char *buffer, int max_len, int *scroll_y, int *is_focused);
int listview(int left, int top, int right, int bottom, const char *items[], int num_items, int *selected_index, int *scroll_offset);
int combobox(int x, int y, int width, const char *items[], int num_items, int *selected_index, int *is_open);
int toolbar(int x, int y, int width, int height, const char *items[], int num_items);
int treeview(int left, int top, int right, int bottom, LGTreeNode nodes[], int num_nodes, int *selected_index, int *scroll_offset);
int scrollbar(int x, int y, int length, int vertical, int *value, int min_val, int max_val, int visible_amount);
void begin_scrollpane(int left, int top, int right, int bottom, LGScrollPane *pane, int *out_origin_x, int *out_origin_y);
void end_scrollpane(void);
void begin_clip_rect(int left, int top, int right, int bottom);
void end_clip_rect(void);
int splitpane(int left, int top, int right, int bottom, int vertical_split, float *ratio, int *first_rect4, int *second_rect4);
void desktoppane(int left, int top, int right, int bottom);
int internalframe(LGInternalFrame *frame, const char *title, const int bounds_rect4[4], int *client_rect4);
void layeredpane_begin(int left, int top, int right, int bottom);
void layeredpane_set_layer(int layer_level);
int layeredpane_get_layer(void);
void layeredpane_sort_frames(LGInternalFrame *frames[], int num_frames);
void layeredpane_end(void);
void textpane(int left, int top, int right, int bottom, const char *markup_text, int *scroll_y);
int editorpane(int left, int top, int right, int bottom, char *buffer, int max_len, int *scroll_y, int *cursor_line, int *is_focused);
int drawtable(int x, int y, int rows, int cols, int cell_w, int cell_h, const char *headers[], const char *data[], int *sel_row, int *sel_col);
int drawtabs(int x, int y, int total_width, int tab_height, const char *tabs[], int num_tabs, int *active_tab);

/* Cuadros de Diálogo (UI) */
int inputdialog_int(const char *prompt);

/* ============================================================================
 * Modo Retenido Opcional (UI sin bucle while manual: ui_add_* + ui_run())
 * ============================================================================ */
typedef void (*ui_callback_t)(void *userdata);
typedef void (*ui_index_callback_t)(int index, void *userdata);
typedef void (*ui_key_callback_t)(int key, void *userdata);

void ui_reset(void);
void ui_set_background(int color);
void ui_set_draw_callback(ui_callback_t cb, void *userdata);
void ui_set_key_callback(ui_key_callback_t cb, void *userdata);
void ui_run(void);
void ui_step(void);
void ui_quit(void);

void ui_set_visible(int widget_id, int visible);
void ui_set_text(int widget_id, const char *text);
void ui_set_focus(int widget_id);

int ui_add_panel(int left, int top, int right, int bottom, const char *title);
int ui_add_label(int x, int y, const char *text, int color);
int ui_add_separator(int x, int y, int length, int vertical);
int ui_add_button(int left, int top, int right, int bottom, const char *text, ui_callback_t on_click, void *userdata);
int ui_add_togglebutton(int left, int top, int right, int bottom, const char *text, int *active, ui_callback_t on_change, void *userdata);
int ui_add_checkbox(int x, int y, const char *text, int *state, ui_callback_t on_change, void *userdata);
int ui_add_radiobutton(int x, int y, const char *text, int value, int *group_selected, ui_callback_t on_change, void *userdata);
int ui_add_buttongroup(int x, int y, const char *options[], int num_options, int *selected_index, int horizontal, ui_callback_t on_change, void *userdata);
int ui_add_slider(int x, int y, int len, const char *text, int *value, ui_callback_t on_change, void *userdata);
int ui_add_spinner(int x, int y, int width, int *value, int min_val, int max_val, int step, ui_callback_t on_change, void *userdata);
int ui_add_progressbar(int left, int top, int right, int bottom, int *percent);
int ui_add_textfield(int x, int y, int width, char *buffer, int max_len);
int ui_add_passwordfield(int x, int y, int width, char *buffer, int max_len);
int ui_add_formattedfield(int x, int y, int width, char *buffer, int max_len, int format_type);
int ui_add_formattedfield_mask(int x, int y, int width, char *buffer, int max_len, const char *mask);
int ui_add_textarea(int left, int top, int right, int bottom, char *buffer, int max_len);
int ui_add_combobox(int x, int y, int width, const char *items[], int num_items, int *selected_index, ui_callback_t on_change, void *userdata);
int ui_add_listview(int left, int top, int right, int bottom, const char *items[], int num_items, int *selected_index, ui_callback_t on_change, void *userdata);
int ui_add_treeview(int left, int top, int right, int bottom, LGTreeNode nodes[], int num_nodes, int *selected_index, ui_callback_t on_change, void *userdata);
int ui_add_toolbar(int x, int y, int width, int height, const char *items[], int num_items, ui_index_callback_t on_click, void *userdata);
int ui_add_textpane(int left, int top, int right, int bottom, const char *markup_text);
int ui_add_editorpane(int left, int top, int right, int bottom, char *buffer, int max_len);

#ifdef __cplusplus
} /* extern "C" */

/* ============================================================================
 * Sobrecargas y utilidades ergonómicas para C++ (std::string, std::vector, RAII)
 * ============================================================================ */

inline void initwindow(int width, int height) {
    initwindow(width, height, "libgraph3 - Motor SDL3");
}

inline void initwindow(int width, int height, const std::string& title) {
    initwindow(width, height, title.c_str());
}

inline void outtext(const std::string& text) {
    outtext(text.c_str());
}

inline void outtextxy(int x, int y, const std::string& text) {
    outtextxy(x, y, text.c_str());
}

inline int textwidth(const std::string& text) {
    return textwidth(text.c_str());
}

inline int textheight(const std::string& text) {
    return textheight(text.c_str());
}

inline void readimagefile(const std::string& filename, int left, int top, int right, int bottom) {
    readimagefile(filename.c_str(), left, top, right, bottom);
}

inline void drawpoly(const std::vector<int>& polypoints) {
    if (polypoints.size() >= 4) {
        drawpoly(static_cast<int>(polypoints.size() / 2), &polypoints[0]);
    }
}

inline void fillpoly(const std::vector<int>& polypoints) {
    if (polypoints.size() >= 6) {
        fillpoly(static_cast<int>(polypoints.size() / 2), &polypoints[0]);
    }
}

inline void putimage(int left, int top, void *bitmap) {
    putimage(left, top, bitmap, COPY_PUT);
}

inline int button(int left, int top, int right, int bottom, const std::string& text) {
    return button(left, top, right, bottom, text.c_str());
}

inline int checkbox(int x, int y, const char *text, bool *estado) {
    int tmp = (estado && *estado) ? 1 : 0;
    int res = checkbox(x, y, text, &tmp);
    if (estado) *estado = (tmp != 0);
    return res;
}

inline int checkbox(int x, int y, const std::string& text, int *estado) {
    return checkbox(x, y, text.c_str(), estado);
}

inline int checkbox(int x, int y, const std::string& text, bool *estado) {
    return checkbox(x, y, text.c_str(), estado);
}

inline int slider(int x, int y, int len, const std::string& text, int *valor) {
    return slider(x, y, len, text.c_str(), valor);
}

inline int inputdialog_int(const std::string& prompt) {
    return inputdialog_int(prompt.c_str());
}

inline int textfield(int x, int y, int width, char *buffer, int max_len, bool *is_focused) {
    int tmp = (is_focused && *is_focused) ? 1 : 0;
    int res = textfield(x, y, width, buffer, max_len, &tmp);
    if (is_focused) *is_focused = (tmp != 0);
    return res;
}

inline int textfield(int x, int y, int width, std::string& text, int max_len, int *is_focused) {
    if (max_len <= 1) return 0;
    std::vector<char> buf(static_cast<std::size_t>(max_len), '\0');
    std::size_t copy_len = text.size();
    if (copy_len >= static_cast<std::size_t>(max_len)) {
        copy_len = static_cast<std::size_t>(max_len - 1);
    }
    for (std::size_t i = 0; i < copy_len; ++i) {
        buf[i] = text[i];
    }
    int res = textfield(x, y, width, &buf[0], max_len, is_focused);
    text.assign(&buf[0]);
    return res;
}

inline int textfield(int x, int y, int width, std::string& text, int max_len, bool *is_focused) {
    int tmp = (is_focused && *is_focused) ? 1 : 0;
    int res = textfield(x, y, width, text, max_len, &tmp);
    if (is_focused) *is_focused = (tmp != 0);
    return res;
}

inline int togglebutton(int left, int top, int right, int bottom, const char *text, bool *active) {
    int tmp = (active && *active) ? 1 : 0;
    int res = togglebutton(left, top, right, bottom, text, &tmp);
    if (active) *active = (tmp != 0);
    return res;
}

inline int togglebutton(int left, int top, int right, int bottom, const std::string& text, int *active) {
    return togglebutton(left, top, right, bottom, text.c_str(), active);
}

inline int togglebutton(int left, int top, int right, int bottom, const std::string& text, bool *active) {
    return togglebutton(left, top, right, bottom, text.c_str(), active);
}

inline int radiobutton(int x, int y, const std::string& text, int value, int *group_selected) {
    return radiobutton(x, y, text.c_str(), value, group_selected);
}

inline void panel(int left, int top, int right, int bottom, const std::string& title) {
    panel(left, top, right, int(bottom), title.c_str());
}

inline int passwordfield(int x, int y, int width, char *buffer, int max_len, bool *is_focused) {
    int tmp = (is_focused && *is_focused) ? 1 : 0;
    int res = passwordfield(x, y, width, buffer, max_len, &tmp);
    if (is_focused) *is_focused = (tmp != 0);
    return res;
}

inline int passwordfield(int x, int y, int width, std::string& text, int max_len, int *is_focused) {
    if (max_len <= 1) return 0;
    std::vector<char> buf(static_cast<std::size_t>(max_len), '\0');
    std::size_t copy_len = text.size() < static_cast<std::size_t>(max_len - 1) ? text.size() : static_cast<std::size_t>(max_len - 1);
    for (std::size_t i = 0; i < copy_len; ++i) buf[i] = text[i];
    int res = passwordfield(x, y, width, &buf[0], max_len, is_focused);
    text.assign(&buf[0]);
    return res;
}

inline int passwordfield(int x, int y, int width, std::string& text, int max_len, bool *is_focused) {
    int tmp = (is_focused && *is_focused) ? 1 : 0;
    int res = passwordfield(x, y, width, text, max_len, &tmp);
    if (is_focused) *is_focused = (tmp != 0);
    return res;
}

inline int formattedfield(int x, int y, int width, char *buffer, int max_len, int format_type, bool *is_focused) {
    int tmp = (is_focused && *is_focused) ? 1 : 0;
    int res = formattedfield(x, y, width, buffer, max_len, format_type, &tmp);
    if (is_focused) *is_focused = (tmp != 0);
    return res;
}

inline int formattedfield_mask(int x, int y, int width, char *buffer, int max_len, const std::string& mask, int *is_focused) {
    return formattedfield_mask(x, y, width, buffer, max_len, mask.c_str(), is_focused);
}

inline int combobox(int x, int y, int width, const char *items[], int num_items, int *selected_index, bool *is_open) {
    int tmp = (is_open && *is_open) ? 1 : 0;
    int res = combobox(x, y, width, items, num_items, selected_index, &tmp);
    if (is_open) *is_open = (tmp != 0);
    return res;
}

inline int internalframe(LGInternalFrame *frame, const std::string& title, const int bounds_rect4[4], int *client_rect4) {
    return internalframe(frame, title.c_str(), bounds_rect4, client_rect4);
}

inline void textpane(int left, int top, int right, int bottom, const std::string& markup_text, int *scroll_y) {
    textpane(left, top, right, bottom, markup_text.c_str(), scroll_y);
}

namespace libgraph3 {

/**
 * @brief Manejador RAII para abrir y cerrar automáticamente la ventana gráfica en C++.
 */
class ScopedGraph {
public:
    ScopedGraph(int width, int height, const std::string& title = "libgraph3 - C++") {
        initwindow(width, height, title.c_str());
    }

    ~ScopedGraph() {
        closegraph();
    }

#if __cplusplus >= 201103L
    ScopedGraph(const ScopedGraph&) = delete;
    ScopedGraph& operator=(const ScopedGraph&) = delete;
#else
private:
    ScopedGraph(const ScopedGraph&);
    ScopedGraph& operator=(const ScopedGraph&);
#endif
};

} /* namespace libgraph3 */

#endif /* __cplusplus */

#endif /* LIBGRAPH3_H */
