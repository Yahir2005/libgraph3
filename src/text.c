#include "internal.h"

static int lg_user_multx = 1, lg_user_divx = 1;
static int lg_user_multy = 1, lg_user_divy = 1;

void outtextxy(int x, int y, const char *text) {
    if (!lg_default_font || !text || text[0] == '\0') return;
    lg_just_cleared = 0;

    int text_w = 0, text_h = 0;
    TTF_GetStringSize(lg_default_font, text, 0, &text_w, &text_h);

    int adj_x = x;
    if (lg_current_text_horiz == CENTER_TEXT) {
        adj_x = x - (text_w / 2);
    } else if (lg_current_text_horiz == RIGHT_TEXT) {
        adj_x = x - text_w;
    }

    int adj_y = y;
    if (lg_current_text_vert == CENTER_TEXT) {
        adj_y = y - (text_h / 2);
    } else if (lg_current_text_vert == BOTTOM_TEXT) {
        adj_y = y - text_h;
    }

    BGIColor fg = lg_resolve_color(lg_current_color);
    SDL_Color textColor = { fg.r, fg.g, fg.b, 255 };

    SDL_Surface* textSurface = TTF_RenderText_Blended(lg_default_font, text, 0, textColor);
    if (!textSurface) return;

    SDL_Texture* textTexture = SDL_CreateTextureFromSurface(lg_renderer, textSurface);
    if (textTexture) {
        SDL_FRect renderQuad = { (float)adj_x, (float)adj_y, (float)textSurface->w, (float)textSurface->h };
        if (lg_current_text_dir == VERT_DIR) {
            SDL_RenderTextureRotated(lg_renderer, textTexture, NULL, &renderQuad, -90.0, NULL, SDL_FLIP_NONE);
        } else {
            SDL_RenderTexture(lg_renderer, textTexture, NULL, &renderQuad);
        }
        SDL_DestroyTexture(textTexture);
    }

    SDL_DestroySurface(textSurface);
}

void outtext(const char *textstring) {
    if (!textstring) return;
    outtextxy(lg_cp_x, lg_cp_y, textstring);
    if (lg_current_text_horiz == LEFT_TEXT && lg_current_text_dir == HORIZ_DIR) {
        lg_cp_x += textwidth(textstring);
    }
}

int textwidth(const char *text) {
    if (!lg_default_font || !text) return 0;
    int w = 0, h = 0;
    TTF_GetStringSize(lg_default_font, text, 0, &w, &h);
    return w;
}

int textheight(const char *text) {
    if (!lg_default_font || !text) return 0;
    int w = 0, h = 0;
    TTF_GetStringSize(lg_default_font, text, 0, &w, &h);
    return h;
}

void settextstyle(int font, int direction, int charsize) {
    lg_current_font = font;
    lg_current_text_dir = direction;
    lg_current_charsize = charsize;

    int eff_size = charsize;
    if (charsize == USER_CHAR_SIZE) {
        eff_size = (lg_user_divy > 0) ? ((4 * lg_user_multy) / lg_user_divy) : 4;
        if (eff_size <= 0) eff_size = 1;
    } else if (eff_size < 0) {
        eff_size = 1;
    }

    int size = 18;
    if (font == DEFAULT_FONT) {
        /* 9px en modo initgraph/DOS (equivalente al 8x8 clásico) o 12px en initwindow moderno */
        int base_unit = lg_bgi_compat_mode ? 9 : 12;
        if (eff_size <= 6) {
            size = eff_size * base_unit;
        } else {
            int base_max = 6 * base_unit;
            int scaled = base_max + (eff_size - 6) * 4;
            size = (scaled > 96) ? 96 : scaled;
        }
    } else if (font == SMALL_FONT) {
        /* Fuente pequeña BGI (SMALL_FONT = 2) */
        size = eff_size * 3;
        if (size < 10) size = 10;
        if (size > 48) size = 48;
    } else if ((font >= TRIPLEX_FONT && font <= BOLD_FONT)) {
        /* Fuentes vectoriales BGI (TRIPLEX, SANS_SERIF, GOTHIC, SCRIPT, SIMPLEX, BOLD, etc.) */
        if (eff_size <= 10) {
            size = eff_size * 6;
        } else {
            size = 60 + (eff_size - 10) * 2;
        }
        if (size < 12) size = 12;
        if (size > 78) size = 78;
    } else {
        /* Índices fuera de rango en BGI (ej. 14, 17): fallback estilo bitmap 8x8 */
        size = eff_size * 8;
        if (size < 11) size = 11;
        if (size > 72) size = 72;
    }

    lg_current_text_size = size;
    if (lg_default_font) {
        TTF_SetFontSize(lg_default_font, (float)lg_current_text_size);
    }
}

void settextjustify(int horiz, int vert) {
    if (horiz >= 0 && horiz <= 2) lg_current_text_horiz = horiz;
    if (vert >= 0 && vert <= 2) lg_current_text_vert = vert;
}

void setusercharsize(int multx, int divx, int multy, int divy) {
    if (divx > 0) { lg_user_multx = multx; lg_user_divx = divx; }
    if (divy > 0) { lg_user_multy = multy; lg_user_divy = divy; }
    if (lg_current_charsize == USER_CHAR_SIZE) {
        settextstyle(lg_current_font, lg_current_text_dir, USER_CHAR_SIZE);
    }
}

void gettextsettings(struct textsettingstype *texttypeinfo) {
    if (!texttypeinfo) return;
    texttypeinfo->font = lg_current_font;
    texttypeinfo->direction = lg_current_text_dir;
    texttypeinfo->charsize = lg_current_charsize;
    texttypeinfo->horiz = lg_current_text_horiz;
    texttypeinfo->vert = lg_current_text_vert;
}
