#ifndef LIBGRAPH3_INTERNAL_H
#define LIBGRAPH3_INTERNAL_H

#include "libgraph3.h"
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <stddef.h>

typedef struct {
    Uint8 r, g, b;
} BGIColor;

typedef struct {
    int color;
    int fill_color;
    int fill_pattern;
    int text_horiz;
    int text_vert;
    int text_size;
} LGUIState;

/* Recursos SDL principales */
extern SDL_Window* lg_window;
extern SDL_Renderer* lg_renderer;
extern SDL_Texture* lg_screen_texture;
extern TTF_Font* lg_default_font;

/* Estado gráfico y de dibujo */
extern int lg_logical_width;
extern int lg_logical_height;
extern int lg_just_cleared;
extern int lg_current_color;
extern int lg_current_bkcolor;
extern int lg_cp_x;
extern int lg_cp_y;
extern int lg_current_fill_color;
extern int lg_current_fill_pattern;
extern struct arccoordstype lg_last_arc;
extern struct viewporttype lg_viewport;

/* Estado de texto */
extern int lg_current_text_horiz;
extern int lg_current_text_vert;
extern int lg_current_text_size;
extern int lg_current_font;
extern int lg_current_text_dir;
extern int lg_current_charsize;

/* Estado de entrada (teclado y ratón) */
extern int lg_key_buffer;
extern int lg_mouse_x;
extern int lg_mouse_y;
extern int lg_mouse_clicked;
extern int lg_mouse_down;

/* Funciones internas compartidas */
BGIColor lg_resolve_color(int color_code);
int lg_match_palette_color(Uint8 r, Uint8 g, Uint8 b);
void lg_update_screen(void);
void lg_procesar_eventos(void);
void lg_set_resolution(int width, int height);
int lg_pop_key_for_text(void);
void lg_ungetch_key(int key);

/* Helpers compartidos para aislamiento de estado en widgets UI */
void lg_ui_save_state(LGUIState *state, float ui_font_size);
void lg_ui_restore_state(const LGUIState *state);

#endif
