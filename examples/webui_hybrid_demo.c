/*
 * LibGraph3 WebUI Hybrid Demo
 * ---------------------------
 * Demonstrates the dual-backend WebUI architecture:
 *   - Default (Option C): Built-in local HTTP server + system browser
 *     (zero external dependencies, works on Linux/macOS/Windows).
 *   - Optional (Option A): Pass `--cef` or set LIBGRAPH3_WEB_BACKEND=cef
 *     to render the exact same HTML/JS UI as an SDL3 OSR texture inside
 *     the LibGraph3 window via optional `libgraph3_web`.
 *
 * Build (after installing libgraph3):
 *   cgraph examples/webui_hybrid_demo.c -o webui_hybrid_demo
 * Or with CMake:
 *   cmake -B build -DLIBGRAPH3_BUILD_EXAMPLES=ON && cmake --build build
 */

#include <libgraph3.h>
#include <webui.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int speed;
    int radius;
    int color_index;
    int running;
    int clicks;
    char status[128];
} DemoState;

static const int g_palette[] = {
    LIGHTCYAN, LIGHTGREEN, YELLOW, LIGHTMAGENTA, LIGHTRED, WHITE
};

static const char *cb_set_speed(const char *payload, void *ud) {
    DemoState *st = (DemoState *)ud;
    int v = atoi(payload ? payload : "3");
    if (v < 0) v = 0;
    if (v > 20) v = 20;
    st->speed = v;
    snprintf(st->status, sizeof(st->status), "Velocidad actualizada a %d", v);
    static char resp[128];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"speed\":%d}", st->speed);
    return resp;
}

static const char *cb_set_radius(const char *payload, void *ud) {
    DemoState *st = (DemoState *)ud;
    int v = atoi(payload ? payload : "90");
    if (v < 20) v = 20;
    if (v > 200) v = 200;
    st->radius = v;
    snprintf(st->status, sizeof(st->status), "Radio actualizado a %d px", v);
    static char resp[128];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"radius\":%d}", st->radius);
    return resp;
}

static const char *cb_next_color(const char *payload, void *ud) {
    (void)payload;
    DemoState *st = (DemoState *)ud;
    st->color_index = (st->color_index + 1) % (int)(sizeof(g_palette) / sizeof(g_palette[0]));
    st->clicks++;
    snprintf(st->status, sizeof(st->status), "Color #%d (clics: %d)",
             st->color_index, st->clicks);
    static char resp[128];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"colorIndex\":%d,\"clicks\":%d}",
             st->color_index, st->clicks);
    return resp;
}

static void cb_message(const char *msg, void *ud) {
    DemoState *st = (DemoState *)ud;
    snprintf(st->status, sizeof(st->status), "JS: %.100s", msg ? msg : "");
}

static const char *DEMO_HTML =
    "<!doctype html>\n"
    "<html lang=\"es\">\n"
    "<head>\n"
    "  <meta charset=\"utf-8\">\n"
    "  <title>LibGraph3 WebUI Panel</title>\n"
    "  <style>\n"
    "    * { box-sizing: border-box; font-family: system-ui, sans-serif; }\n"
    "    body { margin: 0; padding: 16px; background: #101622; color: #e8eef8; }\n"
    "    .card { background: #182235; border: 1px solid #2b3c5e; border-radius: 10px; padding: 14px; }\n"
    "    h2 { margin: 0 0 8px 0; font-size: 16px; color: #67e8f9; }\n"
    "    .meta { font-size: 12px; color: #94a3b8; margin-bottom: 12px; }\n"
    "    label { display: block; font-size: 13px; margin: 10px 0 4px; }\n"
    "    input[type=range] { width: 100%; }\n"
    "    button { margin-top: 12px; width: 100%; padding: 8px 12px; border: 0; border-radius: 6px;\n"
    "             background: #0ea5e9; color: #08121f; font-weight: 700; cursor: pointer; }\n"
    "    button:hover { background: #38bdf8; }\n"
    "    #telemetry { margin-top: 12px; font-family: monospace; font-size: 12px;\n"
    "                 background: #0b111d; padding: 8px; border-radius: 6px; color: #a7f3d0; }\n"
    "  </style>\n"
    "</head>\n"
    "<body>\n"
    "  <div class=\"card\">\n"
    "    <h2>Panel Híbrido LibGraph3</h2>\n"
    "    <div class=\"meta\">Backend activo: <strong id=\"backend\">...</strong></div>\n"
    "    <label>Velocidad: <span id=\"spdVal\">4</span></label>\n"
    "    <input id=\"spd\" type=\"range\" min=\"0\" max=\"20\" value=\"4\">\n"
    "    <label>Radio: <span id=\"radVal\">90</span> px</label>\n"
    "    <input id=\"rad\" type=\"range\" min=\"20\" max=\"180\" value=\"90\">\n"
    "    <button id=\"colorBtn\">Cambiar color BGI</button>\n"
    "    <div id=\"telemetry\">Esperando telemetría desde C...</div>\n"
    "  </div>\n"
    "  <script>\n"
    "    document.getElementById('backend').textContent = (window.LibGraph && LibGraph.backend) || 'unknown';\n"
    "    document.getElementById('spd').addEventListener('input', function(e) {\n"
    "      document.getElementById('spdVal').textContent = e.target.value;\n"
    "      LibGraph.invoke('set_speed', e.target.value);\n"
    "    });\n"
    "    document.getElementById('rad').addEventListener('input', function(e) {\n"
    "      document.getElementById('radVal').textContent = e.target.value;\n"
    "      LibGraph.invoke('set_radius', e.target.value);\n"
    "    });\n"
    "    document.getElementById('colorBtn').addEventListener('click', function() {\n"
    "      LibGraph.invoke('next_color', '', function(res) {\n"
    "        LibGraph.message('Color cambiado (' + (res && res.clicks) + ')');\n"
    "      });\n"
    "    });\n"
    "    LibGraph.on('telemetry', function(data) {\n"
    "      document.getElementById('telemetry').textContent =\n"
    "        'Frame: ' + data.frame + ' | FPS: ' + data.fps + ' | Ángulo: ' + data.angle + '°';\n"
    "    });\n"
    "  </script>\n"
    "</body>\n"
    "</html>\n";

int main(int argc, char **argv) {
    int want_cef = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--cef") == 0) want_cef = 1;
    }

    initwindow(960, 560, "LibGraph3 — WebUI Hybrid Demo");

    DemoState state;
    memset(&state, 0, sizeof(state));
    state.speed = 4;
    state.radius = 90;
    state.color_index = 0;
    state.running = 1;
    snprintf(state.status, sizeof(state.status), "Listo");

    webui_config cfg = WEBUI_CONFIG_INIT;
    cfg.width = 340;
    cfg.height = 420;
    cfg.backend = want_cef ? WEBUI_BACKEND_CEF : WEBUI_BACKEND_AUTO;

    int rc = webui_init_ex(&cfg);
    if (rc != WEBUI_OK && want_cef) {
        printf("CEF opcional no disponible (%s). Cambiando a backend por defecto (Browser)...\n",
               webui_last_error());
        cfg.backend = WEBUI_BACKEND_BROWSER;
        rc = webui_init_ex(&cfg);
    }
    if (rc != WEBUI_OK) {
        printf("Error iniciando WebUI: %s\n", webui_last_error());
        closegraph();
        return 1;
    }

    printf("WebUI activo: backend=%s url=%s\n",
           webui_active_backend() == WEBUI_BACKEND_CEF ? "CEF (OSR)" : "Browser (HTTP local)",
           webui_url());
    fflush(stdout);

    webui_bind("set_speed", cb_set_speed, &state);
    webui_bind("set_radius", cb_set_radius, &state);
    webui_bind("next_color", cb_next_color, &state);
    webui_on_message(cb_message, &state);

    webui_set_position(590, 70);
    webui_set_size(340, 420);
    webui_set_html(DEMO_HTML);
    webui_show();

    double angle = 0.0;
    int frame = 0;
    int fps_frames = 0;
    int fps = 60;
    unsigned long long last_sec = 0;

    while (state.running) {
        if (kbhit()) {
            int ch = getch();
            if (ch == 27 || ch == 'q' || ch == 'Q') {
                state.running = 0;
                break;
            }
        }

        cleardevice();
        setcolor(DARKGRAY);
        rectangle(20, 20, 560, 540);

        setcolor(WHITE);
        outtextxy(35, 35, "Canvas BGI + Panel WebUI");
        char info[256];
        snprintf(info, sizeof(info), "Backend: %s | %s",
                 webui_active_backend() == WEBUI_BACKEND_CEF
                     ? "CEF OSR (textura)"
                     : "HTTP local + Navegador",
                 state.status);
        outtextxy(35, 60, info);
        if (webui_url()[0]) {
            char url_line[256];
            snprintf(url_line, sizeof(url_line), "URL: %s  (ESC/Q para salir)", webui_url());
            outtextxy(35, 85, url_line);
        }

        int cx = 290;
        int cy = 310;
        int col = g_palette[state.color_index];
        setcolor(col);
        circle(cx, cy, state.radius);
        for (int k = 0; k < 6; ++k) {
            double a = (angle + k * 60.0) * 3.14159265358979323846 / 180.0;
            int px = cx + (int)(cos(a) * state.radius);
            int py = cy + (int)(sin(a) * state.radius);
            line(cx, cy, px, py);
            circle(px, py, 10);
        }

        angle += state.speed;
        if (angle >= 360.0) angle -= 360.0;
        frame++;
        fps_frames++;

        if (frame % 15 == 0) {
            char tel[128];
            snprintf(tel, sizeof(tel),
                     "{\"frame\":%d,\"fps\":%d,\"angle\":%d}",
                     frame, fps, (int)angle);
            webui_post("telemetry", tel);
        }

        if (fps_frames >= 60) {
            fps = fps_frames;
            fps_frames = 0;
            last_sec++;
            (void)last_sec;
        }

        delay(16);
    }

    webui_close();
    closegraph();
    return 0;
}
