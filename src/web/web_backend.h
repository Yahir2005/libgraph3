#ifndef LIBGRAPH3_WEB_BACKEND_H
#define LIBGRAPH3_WEB_BACKEND_H

#include "webui.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LG_WEB_BACKEND_ABI_VERSION 1
#define LG_WEB_PLUGIN_ENTRY_SYMBOL "lg_web_plugin_entry"

/*
 * Host services passed from libgraph3 core into a backend (built-in or
 * dynamically loaded plugin). Using this table avoids circular link
 * dependencies between libgraph3.so and libgraph3_web.so.
 */
typedef struct LGWebHostOps {
    int abi_version;
    void (*notify_ready)(int ready);
    void (*notify_error)(const char *message);
    char *(*bridge_dispatch)(const char *method, const char *payload);
    void (*free_str)(char *ptr);
    const char *(*js_bootstrap)(void);
    char *(*js_quote)(const char *text);
} LGWebHostOps;

/*
 * Backend vtable implemented by:
 *   - web_browser.c (Option C: built-in local HTTP server + system browser)
 *   - web_cef.c     (Option A: optional libgraph3_web CEF OSR plugin)
 */
typedef struct LGWebBackendOps {
    int abi_version;
    int backend_id;
    int renders_overlay; /* 1 = OSR texture composited into SDL3, 0 = external */

    int  (*init)(const webui_config *config, int width, int height);
    void (*shutdown)(void);
    int  (*unload)(void);
    void (*pump)(void);
    int  (*ready)(void);

    int  (*load)(const char *path_or_url);
    int  (*set_html)(const char *html);
    int  (*eval)(const char *javascript);
    int  (*reload)(void);
    int  (*post_event)(const char *event_name, const char *json_payload);
    int  (*set_root)(const char *root_dir);

    void (*set_visible)(int visible);
    void (*resize)(int width, int height);
    void (*set_focus)(int focused);
    void (*mouse_move)(int x, int y, int leave, unsigned int modifiers);
    void (*mouse_button)(int x, int y, int button, int up, int click_count,
                         unsigned int modifiers);
    void (*mouse_wheel)(int x, int y, int dx, int dy, unsigned int modifiers);
    void (*key)(int down, int keycode, unsigned int modifiers,
                unsigned int character);
    void (*text)(const char *utf8);

    int  (*frame)(int *width, int *height, unsigned int *generation);
    int  (*copy_frame)(void *dst, int dst_pitch, int dst_width, int dst_height);

    const char *(*get_url)(void);
} LGWebBackendOps;

typedef const LGWebBackendOps *(*lg_web_plugin_entry_fn)(const LGWebHostOps *host);

/* Built-in Option C backend entry point (compiled into libgraph3). */
const LGWebBackendOps *lg_web_browser_backend(const LGWebHostOps *host);

#ifdef __cplusplus
}
#endif

#endif /* LIBGRAPH3_WEB_BACKEND_H */
