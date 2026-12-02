#include "internal.h"
#include "web/web_internal.h"
#include <stdio.h>

SDL_Window* lg_window = NULL;
SDL_Renderer* lg_renderer = NULL;
SDL_Texture* lg_screen_texture = NULL;
TTF_Font* lg_default_font = NULL;

int lg_logical_width = 0;
int lg_logical_height = 0;
int lg_just_cleared = 0;
int lg_current_color = WHITE;
int lg_current_bkcolor = BLACK;
int lg_cp_x = 0;
int lg_cp_y = 0;
int lg_current_fill_color = WHITE;
int lg_current_fill_pattern = SOLID_FILL;

int lg_current_text_horiz = LEFT_TEXT;
int lg_current_text_vert = TOP_TEXT;
int lg_current_text_size = 18;
int lg_current_font = DEFAULT_FONT;
int lg_current_text_dir = HORIZ_DIR;
int lg_current_charsize = 1;
int lg_bgi_compat_mode = 0;

struct arccoordstype lg_last_arc = {0, 0, 0, 0, 0, 0};
struct viewporttype lg_viewport = {0, 0, 639, 479, 1};

int lg_key_buffer = 0;
int lg_ui_text_focus_mode = LG_UI_TEXT_FOCUS_NONE;
Uint64 lg_last_present_ticks = 0;
int lg_mouse_x = 0;
int lg_mouse_y = 0;
int lg_mouse_clicked = 0;
int lg_mouse_down = 0;
int lg_click_x = 0;
int lg_click_y = 0;
int lg_frame_has_click = 0;
int lg_click_age = 0;

#define LG_MAX_PAGES 4
static SDL_Texture* lg_pages[LG_MAX_PAGES] = {NULL, NULL, NULL, NULL};
static int lg_active_page = 0;
static int lg_visual_page = 0;

static int lg_current_graphdriver = VGA;
static int lg_current_graphmode = VGAHI;
static int lg_xasp = 10000;
static int lg_yasp = 10000;

static const BGIColor lg_default_colors[16] = {
    {0, 0, 0},       {0, 0, 170},     {0, 170, 0},     {0, 170, 170},
    {170, 0, 0},     {170, 0, 170},   {170, 85, 0},    {170, 170, 170},
    {85, 85, 85},    {85, 85, 255},   {85, 255, 85},   {85, 255, 255},
    {255, 85, 85},   {255, 85, 255},  {255, 255, 85},  {255, 255, 255}
};

static BGIColor lg_palette[16] = {
    {0, 0, 0},       {0, 0, 170},     {0, 170, 0},     {0, 170, 170},
    {170, 0, 0},     {170, 0, 170},   {170, 85, 0},    {170, 170, 170},
    {85, 85, 85},    {85, 85, 255},   {85, 255, 85},   {85, 255, 255},
    {255, 85, 85},   {255, 85, 255},  {255, 255, 85},  {255, 255, 255}
};

BGIColor lg_resolve_color(int color_code) {
    if (color_code >= 0 && color_code <= 15) {
        return lg_palette[color_code];
    }
    BGIColor c;
    c.r = (color_code >> 16) & 0xFF;
    c.g = (color_code >> 8) & 0xFF;
    c.b = color_code & 0xFF;
    return c;
}

int lg_match_palette_color(Uint8 r, Uint8 g, Uint8 b) {
    for (int i = 0; i < 16; i++) {
        if (lg_palette[i].r == r && lg_palette[i].g == g && lg_palette[i].b == b) {
            return i;
        }
    }
    return COLOR(r, g, b);
}

void lg_update_screen(void) {
    SDL_Texture *vis = lg_pages[lg_visual_page] ? lg_pages[lg_visual_page] : lg_screen_texture;
    if (!lg_renderer || !vis) return;
    lg_web_pump();
    SDL_SetRenderTarget(lg_renderer, NULL);
    SDL_SetRenderDrawColor(lg_renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(lg_renderer);
    SDL_RenderTexture(lg_renderer, vis, NULL, NULL);
    lg_web_render_overlay(lg_renderer);
    SDL_RenderPresent(lg_renderer);
    lg_last_present_ticks = SDL_GetTicks();
    SDL_SetRenderTarget(lg_renderer, lg_screen_texture);
}

static TTF_Font* lg_load_fallback_font(float size) {
    const char* font_paths[] = {
        "/usr/local/share/libgraph3/font.ttf",
        "./assets/font.ttf",
        "../assets/font.ttf",
        "./font.ttf",
        "../font.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
        "/Library/Fonts/Arial.ttf",
        NULL
    };
    for (int i = 0; font_paths[i] != NULL; i++) {
        TTF_Font* f = TTF_OpenFont(font_paths[i], size);
        if (f) return f;
    }
    return NULL;
}

static void lg_destroy_pages(void) {
    for (int i = 0; i < LG_MAX_PAGES; i++) {
        if (lg_pages[i]) {
            SDL_DestroyTexture(lg_pages[i]);
            lg_pages[i] = NULL;
        }
    }
    lg_screen_texture = NULL;
    lg_active_page = 0;
    lg_visual_page = 0;
}

static void lg_compute_window_size(int width, int height, int *win_w, int *win_h) {
    int scale = (width <= 320 && height <= 240) ? 2 : 1;
    *win_w = width * scale;
    *win_h = height * scale;
}

void lg_set_resolution(int width, int height) {
    if (width <= 0 || height <= 0) return;

    if (!lg_window || !lg_renderer) {
        initwindow(width, height, "libgraph3 - Modo DOS/VGA");
        return;
    }

    lg_logical_width = width;
    lg_logical_height = height;
    lg_viewport = (struct viewporttype){0, 0, width - 1, height - 1, 1};
    lg_web_on_video_resize(width, height);

    int win_w = width, win_h = height;
    lg_compute_window_size(width, height, &win_w, &win_h);
    SDL_SetWindowSize(lg_window, win_w, win_h);
    SDL_SetRenderLogicalPresentation(lg_renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    lg_destroy_pages();
    lg_pages[0] = SDL_CreateTexture(lg_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, width, height);
    lg_screen_texture = lg_pages[0];
    SDL_SetRenderTarget(lg_renderer, lg_screen_texture);
    cleardevice();
}

void initwindow(int width, int height, const char* title) {
    if (lg_window && lg_renderer) {
        lg_set_resolution(width, height);
        return;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("Error inicializando SDL: %s\n", SDL_GetError());
        return;
    }

    int win_w = width, win_h = height;
    lg_compute_window_size(width, height, &win_w, &win_h);

    if (!SDL_CreateWindowAndRenderer(title ? title : "libgraph3", win_w, win_h, SDL_WINDOW_RESIZABLE, &lg_window, &lg_renderer)) {
        printf("Error creando ventana: %s\n", SDL_GetError());
        return;
    }

    if (!TTF_Init()) {
        printf("Error inicializando SDL_ttf: %s\n", SDL_GetError());
        return;
    }

    float init_font_sz = lg_bgi_compat_mode ? 9.0f : 18.0f;
    lg_current_text_size = (int)init_font_sz;
    lg_default_font = lg_load_fallback_font(init_font_sz);
    if (!lg_default_font) {
        printf("Advertencia: No se pudo cargar una fuente TrueType (/usr/local/share/libgraph3/font.ttf o fuentes del sistema). Error: %s\n", SDL_GetError());
    }

    lg_logical_width = width;
    lg_logical_height = height;
    lg_viewport = (struct viewporttype){0, 0, width - 1, height - 1, 1};
    SDL_SetRenderLogicalPresentation(lg_renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    lg_web_on_video_resize(width, height);
    SDL_RaiseWindow(lg_window);
    lg_pages[0] = SDL_CreateTexture(lg_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, width, height);
    lg_screen_texture = lg_pages[0];
    lg_active_page = 0;
    lg_visual_page = 0;
    SDL_SetRenderTarget(lg_renderer, lg_screen_texture);

    cleardevice();
}

static void resolve_bgi_mode(int *gd, int *gm, int *out_w, int *out_h) {
    int driver = (gd != NULL) ? *gd : DETECT;
    int mode = (gm != NULL) ? *gm : 0;

    if (driver == DETECT) {
        driver = VGA;
        mode = VGAHI;
        if (gd) *gd = driver;
        if (gm) *gm = mode;
    }

    int w = 640, h = 480;
    switch (driver) {
        case CGA:
            if (mode == CGAHI) { w = 640; h = 200; }
            else { w = 320; h = 200; }
            break;
        case MCGA:
            if (mode <= 3) { w = 320; h = 200; }
            else if (mode == 4) { w = 640; h = 200; }
            else { w = 640; h = 480; }
            break;
        case EGA:
        case EGA64:
            if (mode == EGALO) { w = 640; h = 200; }
            else { w = 640; h = 350; }
            break;
        case HERCMONO:
            w = 720; h = 348;
            break;
        case VGA:
            if (mode == VGALO) { w = 640; h = 200; }
            else if (mode == VGAMED) { w = 640; h = 350; }
            else { w = 640; h = 480; }
            break;
        case IBM8514:
            if (mode == IBM8514LO) { w = 640; h = 480; }
            else { w = 1024; h = 768; }
            break;
        case SVGA:
            if (mode == SVGA_800x600) { w = 800; h = 600; }
            else if (mode == SVGA_1024x768) { w = 1024; h = 768; }
            else if (mode == SVGA_1280x720) { w = 1280; h = 720; }
            else if (mode == SVGA_1280x1024) { w = 1280; h = 1024; }
            else { w = 640; h = 480; }
            break;
        default:
            w = 640; h = 480;
            break;
    }

    *out_w = w;
    *out_h = h;
}

void initgraph(int *graphdriver, int *graphmode, const char *pathtodriver) {
    (void)pathtodriver;
    int w = 640, h = 480;
    resolve_bgi_mode(graphdriver, graphmode, &w, &h);
    if (graphdriver) lg_current_graphdriver = *graphdriver;
    if (graphmode)   lg_current_graphmode = *graphmode;
    lg_bgi_compat_mode = 1;
    initwindow(w, h, "libgraph3 - Motor SDL3");
}

void detectgraph(int *graphdriver, int *graphmode) {
    if (graphdriver) *graphdriver = VGA;
    if (graphmode)   *graphmode = VGAHI;
}

int graphresult(void) {
    return grOk;
}

const char *grapherrormsg(int errorcode) {
    switch (errorcode) {
        case grOk:             return "No error";
        case grNoInitGraph:    return "BGI graphics not installed";
        case grNotDetected:    return "Graphics hardware not detected";
        case grFileNotFound:   return "Device driver file not found";
        case grInvalidDriver:  return "Invalid device driver file";
        case grInvalidMode:    return "Invalid graphics mode for selected driver";
        default:               return "Graphics error";
    }
}

static int lg_current_linestyle = SOLID_LINE;
static unsigned int lg_current_linepattern = 0xFFFF;
static int lg_current_linethickness = NORM_WIDTH;

void setlinestyle(int linestyle, unsigned int upattern, int thickness) {
    lg_current_linestyle = linestyle;
    lg_current_linepattern = upattern;
    lg_current_linethickness = (thickness > 0) ? thickness : NORM_WIDTH;
}

void getlinesettings(struct linesettingstype *lineinfo) {
    if (!lineinfo) return;
    lineinfo->linestyle = lg_current_linestyle;
    lineinfo->upattern = lg_current_linepattern;
    lineinfo->thickness = lg_current_linethickness;
}

int getmaxcolor(void) { return MAXCOLORS; }
int getmaxmode(void) { return 4; }
int getgraphmode(void) { return lg_current_graphmode; }

void setgraphmode(int mode) {
    lg_current_graphmode = mode;
    int w = 640, h = 480;
    resolve_bgi_mode(&lg_current_graphdriver, &lg_current_graphmode, &w, &h);
    lg_set_resolution(w, h);
}

void restorecrtmode(void) {
    if (lg_renderer) cleardevice();
}

const char *getdrivername(void) { return "EGAVGA"; }

const char *getmodename(int mode_number) {
    if (mode_number == 0) return "640 x 200 VGA";
    if (mode_number == 1) return "640 x 350 VGA";
    if (mode_number == 2) return "640 x 480 VGA";
    return "libgraph3 SDL3 Mode";
}

void getmoderange(int graphdriver, int *lomode, int *himode) {
    (void)graphdriver;
    if (lomode) *lomode = 0;
    if (himode) *himode = 2;
}

void getaspectratio(int *xasp, int *yasp) {
    if (xasp) *xasp = lg_xasp;
    if (yasp) *yasp = lg_yasp;
}

void setaspectratio(int xasp, int yasp) {
    if (xasp > 0) lg_xasp = xasp;
    if (yasp > 0) lg_yasp = yasp;
}

void setviewport(int left, int top, int right, int bottom, int clip) {
    int x1 = (left < right) ? left : right;
    int x2 = (left > right) ? left : right;
    int y1 = (top < bottom) ? top : bottom;
    int y2 = (top > bottom) ? top : bottom;

    lg_viewport.left = x1;
    lg_viewport.top = y1;
    lg_viewport.right = x2;
    lg_viewport.bottom = y2;
    lg_viewport.clip = clip;

    lg_cp_x = 0;
    lg_cp_y = 0;

    if (lg_renderer) {
        if (x1 == 0 && y1 == 0 && x2 >= lg_logical_width - 1 && y2 >= lg_logical_height - 1) {
            SDL_SetRenderViewport(lg_renderer, NULL);
        } else {
            SDL_Rect r = { x1, y1, (x2 - x1) + 1, (y2 - y1) + 1 };
            SDL_SetRenderViewport(lg_renderer, &r);
        }
    }
}

void clearviewport(void) {
    if (!lg_renderer) return;
    BGIColor bg = lg_resolve_color(lg_current_bkcolor);
    SDL_SetRenderDrawColor(lg_renderer, bg.r, bg.g, bg.b, SDL_ALPHA_OPAQUE);
    int w = (lg_viewport.right - lg_viewport.left) + 1;
    int h = (lg_viewport.bottom - lg_viewport.top) + 1;
    SDL_FRect r = { 0.0f, 0.0f, (float)w, (float)h };
    SDL_RenderFillRect(lg_renderer, &r);
    lg_cp_x = 0;
    lg_cp_y = 0;
}

void getviewsettings(struct viewporttype *viewport) {
    if (viewport) *viewport = lg_viewport;
}

static SDL_Texture* lg_get_or_create_page(int page) {
    if (page < 0 || page >= LG_MAX_PAGES || !lg_renderer) return NULL;
    if (!lg_pages[page]) {
        lg_pages[page] = SDL_CreateTexture(lg_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, lg_logical_width, lg_logical_height);
        if (lg_pages[page]) {
            SDL_SetRenderTarget(lg_renderer, lg_pages[page]);
            BGIColor bg = lg_resolve_color(lg_current_bkcolor);
            SDL_SetRenderDrawColor(lg_renderer, bg.r, bg.g, bg.b, SDL_ALPHA_OPAQUE);
            SDL_RenderClear(lg_renderer);
            SDL_SetRenderTarget(lg_renderer, lg_screen_texture);
        }
    }
    return lg_pages[page];
}

void setactivepage(int page) {
    SDL_Texture *t = lg_get_or_create_page(page);
    if (!t) return;
    lg_active_page = page;
    lg_screen_texture = t;
    SDL_SetRenderTarget(lg_renderer, lg_screen_texture);
}

void setvisualpage(int page) {
    if (lg_get_or_create_page(page)) {
        lg_visual_page = page;
    }
}

void setpalette(int colornum, int color) {
    if (colornum < 0 || colornum > 15) return;
    int src = color & 0x0F;
    lg_palette[colornum] = lg_default_colors[src];
}

void setallpalette(const struct palettetype *palette) {
    if (!palette) return;
    int count = (palette->size <= 16) ? palette->size : 16;
    for (int i = 0; i < count; i++) {
        if (palette->colors[i] >= 0) {
            setpalette(i, palette->colors[i]);
        }
    }
}

void setrgbpalette(int colornum, int red, int green, int blue) {
    if (colornum < 0 || colornum > 15) return;
    lg_palette[colornum].r = (Uint8)(red & 0xFF);
    lg_palette[colornum].g = (Uint8)(green & 0xFF);
    lg_palette[colornum].b = (Uint8)(blue & 0xFF);
}

void getpalette(struct palettetype *palette) {
    if (!palette) return;
    palette->size = 16;
    for (int i = 0; i < 16; i++) {
        palette->colors[i] = (signed char)i;
    }
}

struct palettetype *getdefaultpalette(void) {
    static struct palettetype def_pal;
    def_pal.size = 16;
    for (int i = 0; i < 16; i++) {
        def_pal.colors[i] = (signed char)i;
    }
    return &def_pal;
}

int getpalettesize(void) { return 16; }

void graphdefaults(void) {
    for (int i = 0; i < 16; i++) lg_palette[i] = lg_default_colors[i];
    lg_current_color = WHITE;
    lg_current_bkcolor = BLACK;
    lg_current_fill_color = WHITE;
    lg_current_fill_pattern = SOLID_FILL;
    lg_current_linestyle = SOLID_LINE;
    lg_current_linepattern = 0xFFFF;
    lg_current_linethickness = NORM_WIDTH;
    settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
    settextjustify(LEFT_TEXT, TOP_TEXT);
    if (lg_logical_width > 0 && lg_logical_height > 0) {
        setviewport(0, 0, lg_logical_width - 1, lg_logical_height - 1, 1);
    }
}

void getfillsettings(struct fillsettingstype *fillinfo) {
    if (!fillinfo) return;
    fillinfo->pattern = lg_current_fill_pattern;
    fillinfo->color = lg_current_fill_color;
}

void getarccoords(struct arccoordstype *arccoords) {
    if (arccoords) *arccoords = lg_last_arc;
}

void closegraph(void) {
    ui_reset();
    lg_web_shutdown();
    lg_sound_on_closegraph();
    lg_destroy_pages();
    if (lg_default_font) {
        TTF_CloseFont(lg_default_font);
        lg_default_font = NULL;
    }
    TTF_Quit();
    if (lg_renderer) {
        SDL_DestroyRenderer(lg_renderer);
        lg_renderer = NULL;
    }
    if (lg_window) {
        SDL_DestroyWindow(lg_window);
        lg_window = NULL;
    }
    lg_logical_width = 0;
    lg_logical_height = 0;
    lg_key_buffer = 0;
    lg_ui_text_focus_mode = LG_UI_TEXT_FOCUS_NONE;
    lg_last_present_ticks = 0;
    lg_mouse_clicked = 0;
    lg_mouse_down = 0;
    lg_frame_has_click = 0;
    lg_click_age = 0;
    lg_bgi_compat_mode = 0;
    SDL_Quit();
}

void delay(int millis) {
    lg_update_screen();
    if (millis <= 0) {
        lg_procesar_eventos();
        if (lg_web_active()) lg_web_pump();
        return;
    }
    Uint64 start = SDL_GetTicks();
    Uint64 last_present = start;
    while (SDL_GetTicks() - start < (Uint64)millis) {
        lg_procesar_eventos();
        if (lg_web_active()) {
            lg_web_pump();
            if (lg_web_visible()) {
                Uint64 now = SDL_GetTicks();
                if (now - last_present >= 16) {
                    lg_update_screen();
                    last_present = now;
                }
            }
        }
        SDL_Delay(1);
    }
}

void setcolor(int color) {
    if (color >= 0) lg_current_color = color;
}

void setbkcolor(int color) {
    if (color >= 0) {
        lg_current_bkcolor = color;
        if (lg_just_cleared && lg_renderer) {
            cleardevice();
        }
    }
}

void cleardevice(void) {
    lg_ui_text_focus_mode = LG_UI_TEXT_FOCUS_NONE;
    if (lg_frame_has_click) {
        lg_click_age++;
        if (lg_click_age > 1) {
            lg_frame_has_click = 0;
        }
    }
    if (lg_window) {
        lg_procesar_eventos();
        if (lg_frame_has_click && lg_click_age == 0) {
            lg_click_age = 1;
        }
    }
    BGIColor bg = lg_resolve_color(lg_current_bkcolor);
    SDL_SetRenderDrawColor(lg_renderer, bg.r, bg.g, bg.b, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(lg_renderer);
    lg_cp_x = 0;
    lg_cp_y = 0;
    lg_just_cleared = 1;
}

int getmaxx(void) {
    if (!lg_window) return 0;
    if (lg_logical_width > 0) return lg_logical_width - 1;
    int w, h;
    SDL_GetWindowSize(lg_window, &w, &h);
    return w - 1;
}

int getmaxy(void) {
    if (!lg_window) return 0;
    if (lg_logical_height > 0) return lg_logical_height - 1;
    int w, h;
    SDL_GetWindowSize(lg_window, &w, &h);
    return h - 1;
}

int getx(void) { return lg_cp_x; }
int gety(void) { return lg_cp_y; }
int getcolor(void) { return lg_current_color; }
int getbkcolor(void) { return lg_current_bkcolor; }
