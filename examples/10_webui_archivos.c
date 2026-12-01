/*
 * 10_webui_archivos.c
 * -------------------
 * Ejemplo de WebUI cargando una aplicación local multiarchivo (HTML + CSS + JS)
 * usando webui_set_root() y webui_load().
 *
 * - Por defecto usa Opción C (servidor HTTP local + navegador del sistema).
 * - Pasa `--cef` para probar el plugin opcional CEF OSR (libgraph3_web).
 *
 * Compilación:
 *   cgraph examples/10_webui_archivos.c -o 10_webui_archivos
 */

#include <libgraph3.h>
#include <webui.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SHAPES 64

typedef struct {
    int type; /* 0=circle, 1=rect, 2=star */
    int x, y;
    int size;
    int color;
} Shape;

typedef struct {
    Shape shapes[MAX_SHAPES];
    int count;
    char log_msg[128];
} CanvasState;

static void draw_star(int cx, int cy, int r) {
    int pts[22];
    for (int i = 0; i < 10; ++i) {
        double rad = (i % 2 == 0) ? (double)r : (double)r * 0.45;
        double ang = (-90.0 + i * 36.0) * 3.14159265358979323846 / 180.0;
        pts[i * 2]     = cx + (int)(cos(ang) * rad);
        pts[i * 2 + 1] = cy + (int)(sin(ang) * rad);
    }
    pts[20] = pts[0];
    pts[21] = pts[1];
    drawpoly(11, pts);
}

static const char *cb_add_shape(const char *payload, void *ud) {
    CanvasState *st = (CanvasState *)ud;
    char kind[32] = "circle";
    int size = 45;
    int color = LIGHTCYAN;

    if (payload && payload[0]) {
        sscanf(payload, "%31[^,],%d,%d", kind, &size, &color);
    }
    if (size < 10) size = 10;
    if (size > 150) size = 150;

    if (st->count < MAX_SHAPES) {
        Shape *s = &st->shapes[st->count];
        s->type = (strcmp(kind, "rect") == 0) ? 1 :
                  (strcmp(kind, "star") == 0) ? 2 : 0;
        s->x = 90 + (st->count * 67) % 360;
        s->y = 140 + (st->count * 53) % 300;
        s->size = size;
        s->color = color;
        st->count++;
    }

    char evt[128];
    snprintf(evt, sizeof(evt), "{\"count\":%d,\"event\":\"add:%s\"}", st->count, kind);
    webui_post("canvas_update", evt);

    static char resp[96];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"count\":%d}", st->count);
    return resp;
}

static const char *cb_clear(const char *payload, void *ud) {
    (void)payload;
    CanvasState *st = (CanvasState *)ud;
    st->count = 0;
    snprintf(st->log_msg, sizeof(st->log_msg), "Lienzo limpiado desde WebUI");
    webui_post("canvas_update", "{\"count\":0,\"event\":\"clear\"}");
    return "{\"ok\":true,\"count\":0}";
}

static void cb_message(const char *msg, void *ud) {
    CanvasState *st = (CanvasState *)ud;
    snprintf(st->log_msg, sizeof(st->log_msg), "%.120s", msg ? msg : "");
}

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

int main(int argc, char **argv) {
    int want_cef = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--cef") == 0) want_cef = 1;
    }

    const char *root_dir = "examples/webui_app";
    const char *entry_html = "examples/webui_app/index.html";
    if (!file_exists(entry_html)) {
        root_dir = "webui_app";
        entry_html = "webui_app/index.html";
    }
    if (!file_exists(entry_html)) {
        printf("Ejecuta este demo desde la raiz del repo o desde examples/.\n");
        return 1;
    }

    initwindow(960, 560, "10 - WebUI con Archivos Locales (HTML/CSS/JS)");

    CanvasState state;
    memset(&state, 0, sizeof(state));
    snprintf(state.log_msg, sizeof(state.log_msg),
             "Abre el panel WebUI o haz clic en el lienzo BGI (ESC/Q para salir)");

    webui_config cfg = WEBUI_CONFIG_INIT;
    cfg.width = 360;
    cfg.height = 440;
    cfg.backend = want_cef ? WEBUI_BACKEND_CEF : WEBUI_BACKEND_AUTO;

    if (webui_init_ex(&cfg) != WEBUI_OK) {
        if (want_cef) {
            printf("CEF no disponible (%s), usando navegador local...\n", webui_last_error());
            cfg.backend = WEBUI_BACKEND_BROWSER;
            if (webui_init_ex(&cfg) != WEBUI_OK) {
                printf("Error WebUI: %s\n", webui_last_error());
                closegraph();
                return 1;
            }
        } else {
            printf("Error WebUI: %s\n", webui_last_error());
            closegraph();
            return 1;
        }
    }

    /* Seguridad: restringir carga y assets estáticos a la carpeta webui_app */
    webui_set_root(root_dir);
    webui_bind("add_shape", cb_add_shape, &state);
    webui_bind("clear_canvas", cb_clear, &state);
    webui_on_message(cb_message, &state);

    webui_set_position(580, 60);
    webui_set_size(360, 440);
    if (webui_load(entry_html) != WEBUI_OK) {
        printf("Error cargando %s: %s\n", entry_html, webui_last_error());
        webui_close();
        closegraph();
        return 1;
    }
    webui_show();

    printf("WebUI listo [%s]: %s\n",
           webui_active_backend() == WEBUI_BACKEND_CEF ? "CEF OSR" : "HTTP local + navegador",
           webui_url());
    fflush(stdout);

    int running = 1;
    while (running) {
        if (kbhit()) {
            int ch = getch();
            if (ch == 27 || ch == 'q' || ch == 'Q') running = 0;
        }

        /* Permitir añadir un círculo haciendo clic en el área BGI */
        if (ismouseclick() && mousex() > 25 && mousex() < 555 &&
            mousey() > 105 && mousey() < 535) {
            if (state.count < MAX_SHAPES) {
                Shape *s = &state.shapes[state.count++];
                s->type = 0;
                s->x = mousex();
                s->y = mousey();
                s->size = 28;
                s->color = YELLOW;
                char evt[128];
                snprintf(evt, sizeof(evt), "{\"count\":%d,\"event\":\"click(%d,%d)\"}",
                         state.count, s->x, s->y);
                webui_post("canvas_update", evt);
            }
            clearmouseclick();
        }

        cleardevice();
        setcolor(DARKGRAY);
        rectangle(20, 20, 560, 540);
        line(20, 100, 560, 100);

        setcolor(WHITE);
        outtextxy(35, 32, "Lienzo BGI sincronizado con HTML/CSS/JS local");
        setcolor(LIGHTCYAN);
        outtextxy(35, 56, state.log_msg);
        if (webui_url()[0]) {
            char line_url[256];
            snprintf(line_url, sizeof(line_url), "URL local: %s", webui_url());
            setcolor(LIGHTGRAY);
            outtextxy(35, 78, line_url);
        }

        for (int i = 0; i < state.count; ++i) {
            Shape *s = &state.shapes[i];
            setcolor(s->color);
            if (s->type == 0) {
                circle(s->x, s->y, s->size);
            } else if (s->type == 1) {
                rectangle(s->x - s->size, s->y - s->size / 2,
                          s->x + s->size, s->y + s->size / 2);
            } else {
                draw_star(s->x, s->y, s->size);
            }
        }

        delay(16);
    }

    webui_close();
    closegraph();
    return 0;
}
