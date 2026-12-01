#include "internal.h"
#include <stdio.h>
#include <string.h>

static void lg_normalize_bounds(int left, int top, int right, int bottom, int *x, int *y, int *w, int *h) {
    int x1 = (left < right) ? left : right;
    int x2 = (left > right) ? left : right;
    int y1 = (top < bottom) ? top : bottom;
    int y2 = (top > bottom) ? top : bottom;
    *x = x1;
    *y = y1;
    *w = x2 - x1;
    *h = y2 - y1;
}

unsigned int imagesize(int left, int top, int right, int bottom) {
    int x, y, w, h;
    lg_normalize_bounds(left, top, right, bottom, &x, &y, &w, &h);
    (void)x; (void)y;
    if (w <= 0 || h <= 0) return 0;

    return 8 + (unsigned int)(w * h * 4);
}

void getimage(int left, int top, int right, int bottom, void *bitmap) {
    if (!bitmap) return;

    int x, y, w, h;
    lg_normalize_bounds(left, top, right, bottom, &x, &y, &w, &h);
    if (w <= 0 || h <= 0) return;

    int *header = (int *)bitmap;
    header[0] = w;
    header[1] = h;

    Uint32 *pixel_data = (Uint32 *)((char *)bitmap + 8);

    SDL_Rect rect = { x, y, w, h };
    SDL_Surface* raw_surf = SDL_RenderReadPixels(lg_renderer, &rect);
    if (!raw_surf) return;

    SDL_Surface* surf = SDL_ConvertSurface(raw_surf, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(raw_surf);
    if (!surf) return;

    memcpy(pixel_data, surf->pixels, (size_t)w * (size_t)h * 4);
    SDL_DestroySurface(surf);
}

void putimage(int left, int top, void *bitmap, int op) {
    if (!bitmap || !lg_renderer) return;

    int *header = (int *)bitmap;
    int w = header[0];
    int h = header[1];
    if (w <= 0 || h <= 0) return;

    Uint32 *src_pixels = (Uint32 *)((char *)bitmap + 8);

    if (op == COPY_PUT) {
        SDL_Surface* surf = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_ARGB8888, src_pixels, w * 4);
        if (!surf) return;

        SDL_Texture* tex = SDL_CreateTextureFromSurface(lg_renderer, surf);
        if (tex) {
            lg_just_cleared = 0;
            SDL_FRect dest = { (float)left, (float)top, (float)w, (float)h };
            SDL_RenderTexture(lg_renderer, tex, NULL, &dest);
            SDL_DestroyTexture(tex);
        }
        SDL_DestroySurface(surf);
        return;
    }

    /* Operaciones bitwise BGI: XOR_PUT, OR_PUT, AND_PUT, NOT_PUT */
    int dx = left;
    int dy = top;
    int dw = w;
    int dh = h;
    if (lg_logical_width > 0 && lg_logical_height > 0) {
        if (dx < 0) { dw += dx; dx = 0; }
        if (dy < 0) { dh += dy; dy = 0; }
        if (dx + dw > lg_logical_width)  dw = lg_logical_width - dx;
        if (dy + dh > lg_logical_height) dh = lg_logical_height - dy;
    }
    if (dw <= 0 || dh <= 0) return;

    int sx = dx - left;
    int sy = dy - top;

    SDL_Rect dst_rect = { dx, dy, dw, dh };
    SDL_Surface *raw_dst = SDL_RenderReadPixels(lg_renderer, &dst_rect);
    if (!raw_dst) return;

    SDL_Surface *dst_surf = SDL_ConvertSurface(raw_dst, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(raw_dst);
    if (!dst_surf) return;

    for (int row = 0; row < dh; row++) {
        Uint32 *dst_row = (Uint32 *)((Uint8 *)dst_surf->pixels + row * dst_surf->pitch);
        Uint32 *src_row = src_pixels + (sy + row) * w + sx;
        for (int col = 0; col < dw; col++) {
            Uint32 sp = src_row[col] & 0x00FFFFFFu;
            Uint32 dp = dst_row[col] & 0x00FFFFFFu;
            Uint32 out_rgb = dp;
            if (op == XOR_PUT)      out_rgb = dp ^ sp;
            else if (op == OR_PUT)  out_rgb = dp | sp;
            else if (op == AND_PUT) out_rgb = dp & sp;
            else if (op == NOT_PUT) out_rgb = (~sp) & 0x00FFFFFFu;
            dst_row[col] = 0xFF000000u | out_rgb;
        }
    }

    SDL_Texture *tex = SDL_CreateTextureFromSurface(lg_renderer, dst_surf);
    if (tex) {
        lg_just_cleared = 0;
        SDL_FRect dest = { (float)dx, (float)dy, (float)dw, (float)dh };
        SDL_RenderTexture(lg_renderer, tex, NULL, &dest);
        SDL_DestroyTexture(tex);
    }
    SDL_DestroySurface(dst_surf);
}

void readimagefile(const char *filename, int left, int top, int right, int bottom) {
    if (!filename || !lg_renderer) return;

    char path_buf[512];
    size_t i = 0;
    for (; filename[i] && i < sizeof(path_buf) - 1; i++) {
        path_buf[i] = (filename[i] == '\\') ? '/' : filename[i];
    }
    path_buf[i] = '\0';

    SDL_Surface* surf = SDL_LoadBMP(path_buf);
    if (!surf) {
        printf("Error cargando imagen %s: %s\n", filename, SDL_GetError());
        return;
    }

    SDL_Texture* tex = SDL_CreateTextureFromSurface(lg_renderer, surf);
    if (tex) {
        lg_just_cleared = 0;
        int x, y, w, h;
        lg_normalize_bounds(left, top, right, bottom, &x, &y, &w, &h);
        SDL_FRect dest = { (float)x, (float)y, (float)w, (float)h };
        SDL_RenderTexture(lg_renderer, tex, NULL, &dest);
        SDL_DestroyTexture(tex);
    }
    SDL_DestroySurface(surf);
}
