#include "internal.h"
#include <math.h>
#include <stdlib.h>

#define PI 3.14159265358979323846

static void lg_apply_draw_color(int color_code) {
    lg_just_cleared = 0;
    BGIColor fg = lg_resolve_color(color_code);
    SDL_SetRenderDrawColor(lg_renderer, fg.r, fg.g, fg.b, SDL_ALPHA_OPAQUE);
}

void line(int x1, int y1, int x2, int y2) {
    lg_apply_draw_color(lg_current_color);
    SDL_RenderLine(lg_renderer, (float)x1, (float)y1, (float)x2, (float)y2);
}

void putpixel(int x, int y, int color) {
    int old_color = lg_current_color;
    setcolor(color);
    lg_apply_draw_color(lg_current_color);
    SDL_RenderPoint(lg_renderer, (float)x, (float)y);
    setcolor(old_color);
}

static SDL_FRect lg_make_normalized_frect(int left, int top, int right, int bottom) {
    int x1 = (left < right) ? left : right;
    int x2 = (left > right) ? left : right;
    int y1 = (top < bottom) ? top : bottom;
    int y2 = (top > bottom) ? top : bottom;
    float w = (float)(x2 - x1);
    float h = (float)(y2 - y1);
    if (w < 1.0f) w = 1.0f;
    if (h < 1.0f) h = 1.0f;
    SDL_FRect rect = { (float)x1, (float)y1, w, h };
    return rect;
}

void rectangle(int left, int top, int right, int bottom) {
    lg_apply_draw_color(lg_current_color);
    SDL_FRect rect = lg_make_normalized_frect(left, top, right, bottom);
    SDL_RenderRect(lg_renderer, &rect);
}

void circle(int xc, int yc, int r) {
    lg_apply_draw_color(lg_current_color);
    int x = 0, y = r;
    int d = 3 - 2 * r;
    while (y >= x) {
        SDL_RenderPoint(lg_renderer, (float)(xc + x), (float)(yc + y));
        SDL_RenderPoint(lg_renderer, (float)(xc - x), (float)(yc + y));
        SDL_RenderPoint(lg_renderer, (float)(xc + x), (float)(yc - y));
        SDL_RenderPoint(lg_renderer, (float)(xc - x), (float)(yc - y));
        SDL_RenderPoint(lg_renderer, (float)(xc + y), (float)(yc + x));
        SDL_RenderPoint(lg_renderer, (float)(xc - y), (float)(yc + x));
        SDL_RenderPoint(lg_renderer, (float)(xc + y), (float)(yc - x));
        SDL_RenderPoint(lg_renderer, (float)(xc - y), (float)(yc - x));
        x++;
        if (d > 0) { y--; d = d + 4 * (x - y) + 10; }
        else { d = d + 4 * x + 6; }
    }
}

void moveto(int x, int y) {
    lg_cp_x = x;
    lg_cp_y = y;
}

void lineto(int x, int y) {
    line(lg_cp_x, lg_cp_y, x, y);
    lg_cp_x = x;
    lg_cp_y = y;
}

void moverel(int dx, int dy) {
    lg_cp_x += dx;
    lg_cp_y += dy;
}

void linerel(int dx, int dy) {
    line(lg_cp_x, lg_cp_y, lg_cp_x + dx, lg_cp_y + dy);
    lg_cp_x += dx;
    lg_cp_y += dy;
}

void drawpoly(int numpoints, const int *polypoints) {
    if (numpoints < 2 || !polypoints) return;
    for (int i = 0; i < numpoints - 1; i++) {
        line(polypoints[i * 2], polypoints[i * 2 + 1],
             polypoints[(i + 1) * 2], polypoints[(i + 1) * 2 + 1]);
    }
}

void ellipse(int x, int y, int stangle, int endangle, int xradius, int yradius) {
    if (xradius <= 0 || yradius <= 0) return;

    lg_apply_draw_color(lg_current_color);

    float step = 1.0f / (float)(xradius > yradius ? xradius : yradius);
    float start_rad = stangle * (float)PI / 180.0f;
    float end_rad = endangle * (float)PI / 180.0f;

    if (end_rad < start_rad) end_rad += 2.0f * (float)PI;

    float last_px = x + xradius * cosf(start_rad);
    float last_py = y - yradius * sinf(start_rad);

    lg_last_arc.x = x;
    lg_last_arc.y = y;
    lg_last_arc.xstart = (int)roundf(last_px);
    lg_last_arc.ystart = (int)roundf(last_py);

    for (float theta = start_rad + step; theta <= end_rad; theta += step) {
        float px = x + xradius * cosf(theta);
        float py = y - yradius * sinf(theta);
        SDL_RenderLine(lg_renderer, last_px, last_py, px, py);
        last_px = px;
        last_py = py;
    }

    float final_px = x + xradius * cosf(end_rad);
    float final_py = y - yradius * sinf(end_rad);
    SDL_RenderLine(lg_renderer, last_px, last_py, final_px, final_py);
    lg_last_arc.xend = (int)roundf(final_px);
    lg_last_arc.yend = (int)roundf(final_py);
}

void arc(int x, int y, int stangle, int endangle, int radius) {
    ellipse(x, y, stangle, endangle, radius, radius);
}

void setfillstyle(int pattern, int color) {
    lg_current_fill_pattern = pattern;
    if (color >= 0) {
        lg_current_fill_color = color;
    }
}

void bar(int left, int top, int right, int bottom) {
    if (lg_current_fill_pattern == EMPTY_FILL) return;

    lg_apply_draw_color(lg_current_fill_color);
    SDL_FRect rect = lg_make_normalized_frect(left, top, right, bottom);
    SDL_RenderFillRect(lg_renderer, &rect);
}

typedef struct {
    int x, y;
} FillPoint;

void floodfill(int x, int y, int border) {
    if (!lg_renderer || lg_current_fill_pattern == EMPTY_FILL) return;
    if (lg_logical_width > 0 && lg_logical_height > 0) {
        if (x < 0 || x >= lg_logical_width || y < 0 || y >= lg_logical_height) return;
    }

    BGIColor fill_bgi = lg_resolve_color(lg_current_fill_color);
    Uint32 fill_color = (255u << 24) | ((Uint32)fill_bgi.r << 16) | ((Uint32)fill_bgi.g << 8) | (Uint32)fill_bgi.b;

    BGIColor border_bgi = lg_resolve_color(border);
    Uint32 target_border = (255u << 24) | ((Uint32)border_bgi.r << 16) | ((Uint32)border_bgi.g << 8) | (Uint32)border_bgi.b;

    /* Lectura rápida 1x1 para salir sin copiar toda la VRAM si el punto ya está relleno o en borde */
    SDL_Rect probe_rect = { x, y, 1, 1 };
    SDL_Surface *probe_raw = SDL_RenderReadPixels(lg_renderer, &probe_rect);
    if (probe_raw) {
        SDL_Surface *probe = SDL_ConvertSurface(probe_raw, SDL_PIXELFORMAT_ARGB8888);
        SDL_DestroySurface(probe_raw);
        if (probe) {
            Uint32 probe_color = ((Uint32 *)probe->pixels)[0];
            SDL_DestroySurface(probe);
            if (probe_color == target_border || probe_color == fill_color) {
                return;
            }
        }
    }

    SDL_Surface* raw_surf = SDL_RenderReadPixels(lg_renderer, NULL);
    if (!raw_surf) return;

    SDL_Surface* surf = SDL_ConvertSurface(raw_surf, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(raw_surf);
    if (!surf) return;

    int w = surf->w;
    int h = surf->h;

    if (x < 0 || x >= w || y < 0 || y >= h) {
        SDL_DestroySurface(surf);
        return;
    }

    Uint32* pixels = (Uint32*)surf->pixels;
    Uint32 start_color = pixels[y * w + x];

    if (start_color == target_border || start_color == fill_color) {
        SDL_DestroySurface(surf);
        return;
    }

    int stack_capacity = 8192;
    FillPoint* stack = (FillPoint*)malloc((size_t)stack_capacity * sizeof(FillPoint));
    if (!stack) {
        SDL_DestroySurface(surf);
        return;
    }

    int stack_ptr = 0;
    stack[stack_ptr++] = (FillPoint){ x, y };

    while (stack_ptr > 0) {
        FillPoint pt = stack[--stack_ptr];
        int cx = pt.x;
        int cy = pt.y;

        if (cy < 0 || cy >= h) continue;

        Uint32 current_pixel = pixels[cy * w + cx];
        if (current_pixel == target_border || current_pixel == fill_color) continue;

        int lx = cx;
        while (lx > 0 && pixels[cy * w + (lx - 1)] != target_border && pixels[cy * w + (lx - 1)] != fill_color) {
            lx--;
        }

        int rx = cx;
        while (rx < w - 1 && pixels[cy * w + (rx + 1)] != target_border && pixels[cy * w + (rx + 1)] != fill_color) {
            rx++;
        }

        for (int i = lx; i <= rx; i++) {
            pixels[cy * w + i] = fill_color;
        }

        for (int dy = -1; dy <= 1; dy += 2) {
            int ny = cy + dy;
            if (ny < 0 || ny >= h) continue;

            int in_span = 0;
            for (int i = lx; i <= rx; i++) {
                Uint32 np = pixels[ny * w + i];
                if (np != target_border && np != fill_color) {
                    if (!in_span) {
                        if (stack_ptr >= stack_capacity) {
                            int new_capacity = stack_capacity * 2;
                            FillPoint* new_stack = (FillPoint*)realloc(stack, (size_t)new_capacity * sizeof(FillPoint));
                            if (new_stack) {
                                stack = new_stack;
                                stack_capacity = new_capacity;
                            } else {
                                break;
                            }
                        }
                        stack[stack_ptr++] = (FillPoint){ i, ny };
                        in_span = 1;
                    }
                } else {
                    in_span = 0;
                }
            }
        }
    }

    free(stack);

    SDL_Texture* tex = SDL_CreateTextureFromSurface(lg_renderer, surf);
    if (tex) {
        lg_just_cleared = 0;
        SDL_RenderTexture(lg_renderer, tex, NULL, NULL);
        SDL_DestroyTexture(tex);
    }
    SDL_DestroySurface(surf);
}

unsigned int getpixel(int x, int y) {
    if (!lg_renderer || x < 0 || y < 0) return 0u;

    SDL_Rect rect = { x, y, 1, 1 };
    SDL_Surface *raw = SDL_RenderReadPixels(lg_renderer, &rect);
    if (!raw) return 0u;

    SDL_Surface *conv = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(raw);
    if (!conv) return 0u;

    Uint32 pixel = ((const Uint32 *)conv->pixels)[0];
    SDL_DestroySurface(conv);

    Uint8 r = (Uint8)((pixel >> 16) & 0xFF);
    Uint8 g = (Uint8)((pixel >> 8) & 0xFF);
    Uint8 b = (Uint8)(pixel & 0xFF);
    return (unsigned int)lg_match_palette_color(r, g, b);
}

static int lg_cmp_int(const void *a, const void *b) {
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

void fillpoly(int numpoints, const int *polypoints) {
    if (!lg_renderer || numpoints < 3 || !polypoints) return;

    if (lg_current_fill_pattern != EMPTY_FILL) {
        int min_y = polypoints[1];
        int max_y = polypoints[1];
        for (int i = 1; i < numpoints; i++) {
            int py = polypoints[i * 2 + 1];
            if (py < min_y) min_y = py;
            if (py > max_y) max_y = py;
        }

        int stack_nodes[256];
        int *nodes = stack_nodes;
        if (numpoints > 256) {
            nodes = (int *)malloc((size_t)numpoints * sizeof(int));
            if (!nodes) return;
        }

        lg_apply_draw_color(lg_current_fill_color);
        for (int y = min_y; y <= max_y; y++) {
            int count = 0;
            int j = numpoints - 1;
            for (int i = 0; i < numpoints; i++) {
                int x1 = polypoints[i * 2];
                int y1 = polypoints[i * 2 + 1];
                int x2 = polypoints[j * 2];
                int y2 = polypoints[j * 2 + 1];
                if ((y1 <= y && y2 > y) || (y2 <= y && y1 > y)) {
                    float ix = (float)x1 + ((float)(y - y1) / (float)(y2 - y1)) * (float)(x2 - x1);
                    nodes[count++] = (int)roundf(ix);
                }
                j = i;
            }
            if (count >= 2) {
                qsort(nodes, (size_t)count, sizeof(int), lg_cmp_int);
                for (int k = 0; k + 1 < count; k += 2) {
                    SDL_RenderLine(lg_renderer, (float)nodes[k], (float)y, (float)nodes[k + 1], (float)y);
                }
            }
        }

        if (nodes != stack_nodes) free(nodes);
    }

    drawpoly(numpoints, polypoints);
    int last_idx = (numpoints - 1) * 2;
    if (polypoints[0] != polypoints[last_idx] || polypoints[1] != polypoints[last_idx + 1]) {
        line(polypoints[last_idx], polypoints[last_idx + 1], polypoints[0], polypoints[1]);
    }
}

void fillellipse(int x, int y, int xradius, int yradius) {
    if (!lg_renderer || xradius <= 0 || yradius <= 0) return;

    if (lg_current_fill_pattern != EMPTY_FILL) {
        lg_apply_draw_color(lg_current_fill_color);
        float yr2 = (float)yradius * (float)yradius;
        for (int dy = -yradius; dy <= yradius; dy++) {
            float ratio = 1.0f - ((float)(dy * dy) / yr2);
            if (ratio < 0.0f) ratio = 0.0f;
            int dx = (int)roundf((float)xradius * sqrtf(ratio));
            SDL_RenderLine(lg_renderer, (float)(x - dx), (float)(y + dy), (float)(x + dx), (float)(y + dy));
        }
    }

    ellipse(x, y, 0, 360, xradius, yradius);
}

void sector(int x, int y, int stangle, int endangle, int xradius, int yradius) {
    if (!lg_renderer || xradius <= 0 || yradius <= 0) return;

    float start_rad = (float)stangle * (float)PI / 180.0f;
    float end_rad = (float)endangle * (float)PI / 180.0f;
    if (end_rad <= start_rad) end_rad += 2.0f * (float)PI;

    int is_full = (abs(endangle - stangle) >= 360);
    int segments = (xradius > yradius ? xradius : yradius);
    if (segments < 24) segments = 24;
    if (segments > 180) segments = 180;

    int max_pts = segments + 3;
    int pts[184 * 2];
    int n = 0;

    if (!is_full) {
        pts[n * 2] = x;
        pts[n * 2 + 1] = y;
        n++;
    }

    for (int i = 0; i <= segments && n < max_pts; i++) {
        float t = start_rad + (end_rad - start_rad) * ((float)i / (float)segments);
        pts[n * 2] = (int)roundf((float)x + (float)xradius * cosf(t));
        pts[n * 2 + 1] = (int)roundf((float)y - (float)yradius * sinf(t));
        n++;
    }

    fillpoly(n, pts);

    lg_last_arc.x = x;
    lg_last_arc.y = y;
    lg_last_arc.xstart = (int)roundf((float)x + (float)xradius * cosf(start_rad));
    lg_last_arc.ystart = (int)roundf((float)y - (float)yradius * sinf(start_rad));
    lg_last_arc.xend = (int)roundf((float)x + (float)xradius * cosf(end_rad));
    lg_last_arc.yend = (int)roundf((float)y - (float)yradius * sinf(end_rad));
}

void pieslice(int x, int y, int stangle, int endangle, int radius) {
    sector(x, y, stangle, endangle, radius, radius);
}

void bar3d(int left, int top, int right, int bottom, int depth, int topflag) {
    if (!lg_renderer) return;

    int x1 = (left < right) ? left : right;
    int x2 = (left > right) ? left : right;
    int y1 = (top < bottom) ? top : bottom;
    int y2 = (top > bottom) ? top : bottom;

    bar(x1, y1, x2, y2);
    rectangle(x1, y1, x2, y2);

    if (depth <= 0) return;

    int dx = depth;
    int dy = (depth * 2) / 3;
    if (dy < 1) dy = depth;

    line(x2, y1, x2 + dx, y1 - dy);
    line(x2, y2, x2 + dx, y2 - dy);
    line(x2 + dx, y1 - dy, x2 + dx, y2 - dy);

    if (topflag) {
        line(x1, y1, x1 + dx, y1 - dy);
        line(x1 + dx, y1 - dy, x2 + dx, y1 - dy);
    }
}
