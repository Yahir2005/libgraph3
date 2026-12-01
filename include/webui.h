#ifndef LIBGRAPH3_WEBUI_H
#define LIBGRAPH3_WEBUI_H

/*
 * LibGraph3 WebUI
 * ---------------
 * Dual-backend web UI layer for LibGraph3:
 *
 *  - Default (Option C, WEBUI_BACKEND_BROWSER):
 *      Built-in local loopback HTTP server + system browser. Zero external
 *      dependencies, works out-of-the-box on Linux, macOS and Windows with the
 *      exact same `window.LibGraph` JS<->C bridge.
 *
 *  - Optional (Option A, WEBUI_BACKEND_CEF):
 *      Off-Screen Rendering (OSR) via Chromium Embedded Framework compiled as
 *      a separate optional plugin (`libgraph3_web.so/.dylib/.dll`) loaded at
 *      runtime. Renders directly as an SDL3 texture inside the LibGraph3
 *      window without coupling `libgraph3.so` to `libcef`.
 *
 * Coordinates are expressed in LibGraph3 logical pixels (the same space used
 * by initwindow/initgraph and the BGI primitives).
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WEBUI_VERSION_MAJOR 0
#define WEBUI_VERSION_MINOR 2
#define WEBUI_VERSION_PATCH 0

typedef enum webui_status {
    WEBUI_OK                  =  0,
    WEBUI_ERR_NOT_INITIALIZED = -1,
    WEBUI_ERR_UNAVAILABLE     = -2, /* requested backend is not installed   */
    WEBUI_ERR_INVALID_ARG     = -3,
    WEBUI_ERR_FILE_NOT_FOUND  = -4,
    WEBUI_ERR_ENGINE          = -5,
    WEBUI_ERR_TOO_LARGE       = -6,
    WEBUI_ERR_BUSY            = -7
} webui_status;

typedef enum webui_backend {
    /*
     * Default: uses WEBUI_BACKEND_BROWSER (Option C) unless the environment
     * variable LIBGRAPH3_WEB_BACKEND=cef explicitly requests the CEF plugin.
     */
    WEBUI_BACKEND_AUTO    = 0,
    WEBUI_BACKEND_BROWSER = 1, /* Built-in local HTTP server + system browser */
    WEBUI_BACKEND_CEF     = 2  /* Optional libgraph3_web CEF OSR plugin       */
} webui_backend;

typedef struct webui_rect {
    int x, y;
    int w, h;
} webui_rect;

/*
 * Optional initialization parameters. Always set `size` to sizeof(webui_config)
 * and use WEBUI_CONFIG_INIT. Passing NULL to webui_init_ex() is equivalent to
 * webui_init().
 */
typedef struct webui_config {
    size_t size;                 /* sizeof(webui_config)                   */
    int width;                   /* initial viewport width  (default 400)  */
    int height;                  /* initial viewport height (default 300)  */
    const char *user_data_dir;   /* cache/profile dir (NULL = auto)        */
    const char *subprocess_path; /* CEF helper path (NULL = auto)          */
    const char *resources_dir;   /* CEF resources dir (NULL = auto)        */
    int allow_remote_urls;       /* allow http(s) navigation (default 0)   */
    int enable_devtools;         /* enable remote debugging (default 0)    */
    int transparent;             /* request alpha in the OSR buffer        */
    int enable_sandbox;          /* CEF sandbox (default 0 on Linux dev)   */
    double initial_zoom;         /* 0.0 = engine default                   */
    int backend;                 /* webui_backend (default AUTO -> BROWSER)*/
    int no_open_browser;         /* 1 = start local HTTP without launching */
    const char *plugin_path;     /* explicit libgraph3_web path (CEF only) */
} webui_config;

#define WEBUI_CONFIG_INIT \
    { sizeof(webui_config), 0, 0, NULL, NULL, NULL, 0, 0, 0, 0, 0.0, \
      WEBUI_BACKEND_AUTO, 0, NULL }

/* ------------------------------------------------------------------------- */
/* Lifecycle                                                                  */
/* ------------------------------------------------------------------------- */

/* Initializes WebUI with default settings (Option C: local HTTP + browser). */
int webui_init(void);

/* Same as webui_init() with explicit configuration. */
int webui_init_ex(const webui_config *config);

/* Closes the current page and shuts the engine down. Idempotent. */
int webui_close(void);

/* Closes the current page but keeps the engine initialized. */
int webui_unload(void);

/* Returns 1 when at least one functional web backend is available. */
int webui_available(void);

/* Returns 1 if the specified webui_backend is available at runtime. */
int webui_backend_available(int backend);

/* Returns the currently active webui_backend (0 if not initialized). */
int webui_active_backend(void);

/* Returns 1 when the engine is initialized and the page can be used. */
int webui_is_ready(void);

/* Returns the active local URL (e.g. http://127.0.0.1:PORT/) or "". */
const char *webui_url(void);

/* Human readable description of the last error (never NULL). */
const char *webui_last_error(void);

/* ------------------------------------------------------------------------- */
/* Local content                                                              */
/* ------------------------------------------------------------------------- */

/*
 * Restricts local file loading and static asset serving to `root_dir` and its
 * descendants. Pass NULL or "" to clear the restriction.
 */
int webui_set_root(const char *root_dir);

/*
 * Loads a local HTML file. `path` may be a filesystem path or a file:// URL.
 * Relative CSS/JS/images are resolved by the engine.
 */
int webui_load(const char *path);

/*
 * Loads an in-memory, self-contained HTML document. Relative resources are not
 * resolved; use webui_load() for documents with local assets.
 */
int webui_set_html(const char *html);

int webui_reload(void);

/* Evaluates JavaScript in the top-level frame. Use with trusted strings only. */
int webui_eval(const char *javascript);

/* ------------------------------------------------------------------------- */
/* Geometry and visibility (LibGraph3 logical coordinates)                    */
/* ------------------------------------------------------------------------- */

int webui_show(void);
int webui_hide(void);
int webui_set_position(int x, int y);
int webui_set_size(int width, int height);
int webui_get_bounds(webui_rect *out_rect);
int webui_is_visible(void);

/* Advances the engine explicitly. Optional: the BGI frame pumps it already. */
void webui_pump(void);

/* ------------------------------------------------------------------------- */
/* JavaScript -> C bridge                                                     */
/* ------------------------------------------------------------------------- */

typedef void (*webui_message_cb)(const char *message, void *userdata);

/*
 * Method callback. Receives a UTF-8 JSON payload (or ""), and returns a JSON
 * string. The returned pointer must stay valid until the callback returns; the
 * engine copies it. Return NULL to produce `null` in JavaScript.
 *
 * The callback runs on the main/UI thread and may call LibGraph3 functions.
 */
typedef const char *(*webui_method_cb)(const char *payload_json, void *userdata);

/* Registers a listener for LibGraph.message(text). */
int webui_on_message(webui_message_cb callback, void *userdata);

/* Registers an allow-listed method callable from JavaScript. */
int webui_bind(const char *method, webui_method_cb callback, void *userdata);

int webui_unbind(const char *method);

/* ------------------------------------------------------------------------- */
/* C -> JavaScript bridge                                                     */
/* ------------------------------------------------------------------------- */

/*
 * Emits a `libgraph:<event>` CustomEvent on window with the parsed JSON payload
 * as `event.detail`. The payload is escaped and is never evaluated as code.
 */
int webui_post(const char *event_name, const char *json_payload);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LIBGRAPH3_WEBUI_H */
