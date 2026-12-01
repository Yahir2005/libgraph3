#include "web_backend.h"
#include "web_helper.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdatomic.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <crt_externs.h>
#else
#include <unistd.h>
#endif

#include "include/capi/cef_app_capi.h"
#include "include/capi/cef_browser_capi.h"
#include "include/capi/cef_client_capi.h"
#include "include/capi/cef_display_handler_capi.h"
#include "include/capi/cef_frame_capi.h"
#include "include/capi/cef_life_span_handler_capi.h"
#include "include/capi/cef_load_handler_capi.h"
#include "include/capi/cef_process_message_capi.h"
#include "include/capi/cef_render_handler_capi.h"
#include "include/capi/cef_render_process_handler_capi.h"
#include "include/capi/cef_v8_capi.h"
#include "include/capi/cef_values_capi.h"
#include "include/cef_api_hash.h"

#ifndef CEF_API_VERSION
  #ifdef CEF_API_VERSION_LAST
    #define CEF_API_VERSION CEF_API_VERSION_LAST
  #else
    #define CEF_API_VERSION 15000
  #endif
#endif

#if defined(_WIN32)
#define LG_WEB_EXPORT __declspec(dllexport)
#else
#define LG_WEB_EXPORT __attribute__((visibility("default")))
#endif

/* Fallback bootstrap for the standalone render subprocess (g_host == NULL). */
static const char *LG_CEF_FALLBACK_BOOTSTRAP =
    "(function(){\n"
    "  if (window.LibGraph) return;\n"
    "  var seq = 0, callbacks = {};\n"
    "  function post(name, payload, callback) {\n"
    "    var body = '';\n"
    "    if (payload !== undefined && payload !== null) {\n"
    "      body = (typeof payload === 'string') ? payload : JSON.stringify(payload);\n"
    "    }\n"
    "    return new Promise(function(resolve){\n"
    "      var id = ++seq;\n"
    "      callbacks[id] = function(data){\n"
    "        if (typeof callback === 'function') { try { callback(data); } catch (e) {} }\n"
    "        resolve(data);\n"
    "      };\n"
    "      if (window.__lgPost) {\n"
    "        window.__lgPost(String(name), body, id);\n"
    "      } else {\n"
    "        delete callbacks[id];\n"
    "        resolve(null);\n"
    "      }\n"
    "    });\n"
    "  }\n"
    "  window.LibGraph = {\n"
    "    version: '0.2.0',\n"
    "    backend: 'cef',\n"
    "    message: function(text) { return post('__message', String(text), null); },\n"
    "    invoke: function(name, payload, callback) { return post(String(name), payload, callback); },\n"
    "    on: function(name, callback) {\n"
    "      if (typeof callback !== 'function') return;\n"
    "      window.addEventListener('libgraph:' + String(name), function(event) {\n"
    "        try { callback(event.detail); } catch (e) {}\n"
    "      });\n"
    "    }\n"
    "  };\n"
    "  window.__libgraphResolve = function(id, raw) {\n"
    "    var callback = callbacks[id];\n"
    "    if (!callback) return;\n"
    "    delete callbacks[id];\n"
    "    var data = raw;\n"
    "    try { data = JSON.parse(raw); } catch (e) {}\n"
    "    try { callback(data); } catch (e) {}\n"
    "  };\n"
    "  window.__libgraphEmit = function(name, raw) {\n"
    "    var data = raw;\n"
    "    try { data = JSON.parse(raw); } catch (e) {}\n"
    "    try {\n"
    "      window.dispatchEvent(new CustomEvent('libgraph:' + String(name), { detail: data }));\n"
    "    } catch (e) {}\n"
    "  };\n"
    "})();\n";

static const LGWebHostOps *g_host = NULL;

static void lg_cef_notify_ready(int ready) {
    if (g_host && g_host->notify_ready) g_host->notify_ready(ready);
}

static void lg_cef_notify_error(const char *message) {
    if (g_host && g_host->notify_error) g_host->notify_error(message);
}

/* ------------------------------------------------------------------------- */
/* Reference counting                                                         */
/* ------------------------------------------------------------------------- */

#define LG_CEF_REFCOUNT(TYPE, PREFIX, FIELD)                                   \
    static void CEF_CALLBACK PREFIX##_add_ref(cef_base_ref_counted_t *self) {  \
        TYPE *obj = (TYPE *)self;                                              \
        atomic_fetch_add(&obj->FIELD, 1);                                      \
    }                                                                          \
    static int CEF_CALLBACK PREFIX##_release(cef_base_ref_counted_t *self) {   \
        TYPE *obj = (TYPE *)self;                                              \
        int count = atomic_fetch_sub(&obj->FIELD, 1) - 1;                      \
        if (count == 0) {                                                      \
            free(obj);                                                         \
            return 1;                                                          \
        }                                                                      \
        return 0;                                                              \
    }                                                                          \
    static int CEF_CALLBACK PREFIX##_has_one_ref(cef_base_ref_counted_t *self) {\
        TYPE *obj = (TYPE *)self;                                              \
        return atomic_load(&obj->FIELD) == 1;                                  \
    }                                                                          \
    static int CEF_CALLBACK PREFIX##_has_at_least_one_ref(                     \
        cef_base_ref_counted_t *self) {                                        \
        TYPE *obj = (TYPE *)self;                                              \
        return atomic_load(&obj->FIELD) >= 1;                                  \
    }

#define LG_CEF_BASE(PTR, CEFTYPE, PREFIX)                                      \
    do {                                                                       \
        (PTR)->size = sizeof(CEFTYPE);                                         \
        (PTR)->add_ref = PREFIX##_add_ref;                                     \
        (PTR)->release = PREFIX##_release;                                     \
        (PTR)->has_one_ref = PREFIX##_has_one_ref;                             \
        (PTR)->has_at_least_one_ref = PREFIX##_has_at_least_one_ref;           \
    } while (0)

typedef struct {
    cef_render_handler_t handler;
    atomic_int refs;
} LGRenderHandler;

typedef struct {
    cef_life_span_handler_t handler;
    atomic_int refs;
} LGLifeSpanHandler;

typedef struct {
    cef_load_handler_t handler;
    atomic_int refs;
} LGLoadHandler;

typedef struct {
    cef_display_handler_t handler;
    atomic_int refs;
} LGDisplayHandler;

typedef struct {
    cef_render_process_handler_t handler;
    atomic_int refs;
} LGRenderProcessHandler;

typedef struct {
    cef_v8_handler_t handler;
    atomic_int refs;
} LGV8Handler;

typedef struct {
    cef_client_t client;
    atomic_int refs;
} LGClient;

typedef struct {
    cef_app_t app;
    atomic_int refs;
} LGApp;

LG_CEF_REFCOUNT(LGRenderHandler, lg_render_handler, refs)
LG_CEF_REFCOUNT(LGLifeSpanHandler, lg_life_handler, refs)
LG_CEF_REFCOUNT(LGLoadHandler, lg_load_handler, refs)
LG_CEF_REFCOUNT(LGDisplayHandler, lg_display_handler, refs)
LG_CEF_REFCOUNT(LGRenderProcessHandler, lg_render_process_handler, refs)
LG_CEF_REFCOUNT(LGV8Handler, lg_v8_handler, refs)
LG_CEF_REFCOUNT(LGClient, lg_client, refs)
LG_CEF_REFCOUNT(LGApp, lg_app, refs)

/* ------------------------------------------------------------------------- */
/* Global state (browser process only unless noted)                           */
/* ------------------------------------------------------------------------- */

static int g_cef_initialized = 0;
static int g_cef_ever_shutdown = 0;
static int g_cef_ready = 0;
static int g_cef_visible = 0;
static int g_cef_focused = 0;
static int g_cef_view_w = 400;
static int g_cef_view_h = 300;
static int g_cef_transparent = 0;
static double g_cef_zoom = 1.0;

static char g_cef_root[1024] = "";
static char g_cef_release[1024] = "";
static char g_cef_resources[1024] = "";
static char g_cef_locales[1024] = "";
static char g_cef_helper[1024] = "";
static char g_cef_cache[1024] = "";
static char *g_cef_pending_url = NULL;

static cef_browser_t *g_cef_browser = NULL;
static cef_browser_host_t *g_cef_host = NULL;
static LGClient *g_cef_client = NULL;
static LGApp *g_cef_app = NULL;

static SDL_Mutex *g_cef_frame_mutex = NULL;
static unsigned char *g_cef_frame = NULL;
static int g_cef_frame_w = 0;
static int g_cef_frame_h = 0;
static unsigned int g_cef_frame_generation = 0;

/* Handler singletons (process lifetime). */
static LGRenderHandler *g_render_handler = NULL;
static LGLifeSpanHandler *g_life_handler = NULL;
static LGLoadHandler *g_load_handler = NULL;
static LGDisplayHandler *g_display_handler = NULL;
static LGRenderProcessHandler *g_render_process_handler = NULL;
static LGV8Handler *g_v8_handler = NULL;

/* ------------------------------------------------------------------------- */
/* Small helpers                                                              */
/* ------------------------------------------------------------------------- */

static char *lg_cef_strdup(const char *text) {
    if (!text) return NULL;
    size_t len = strlen(text);
    char *out = (char *)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, text, len + 1);
    return out;
}

static void lg_cef_set_pending_url(const char *url) {
    free(g_cef_pending_url);
    g_cef_pending_url = (url && url[0]) ? lg_cef_strdup(url) : NULL;
}

static void lg_cef_apply_zoom(void) {
    if (!g_cef_host) return;
    if (g_cef_zoom > 0.0 && g_cef_zoom != 1.0) {
        double level = log(g_cef_zoom) / log(1.2);
        g_cef_host->set_zoom_level(g_cef_host, level);
    }
}

static void lg_cef_copy_string(char *dst, size_t dst_size, const char *src) {
    if (!dst || dst_size == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, dst_size, "%s", src);
}

static void lg_cef_debug(const char *format, ...) {
    if (!getenv("LIBGRAPH3_CEF_DEBUG")) return;
    va_list args;
    va_start(args, format);
    fprintf(stderr, "[libgraph3-cef] ");
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    fflush(stderr);
    va_end(args);
}

static int lg_cef_file_exists(const char *path) {
    SDL_PathInfo info;
    return path && path[0] && SDL_GetPathInfo(path, &info) &&
           info.type == SDL_PATHTYPE_FILE;
}

static int lg_cef_dir_exists(const char *path) {
    SDL_PathInfo info;
    return path && path[0] && SDL_GetPathInfo(path, &info) &&
           info.type == SDL_PATHTYPE_DIRECTORY;
}

static void lg_cef_join(char *out, size_t out_size, const char *dir,
                        const char *name) {
    if (!out || out_size == 0) return;
    if (!dir || !dir[0]) {
        lg_cef_copy_string(out, out_size, name);
        return;
    }
    size_t len = strlen(dir);
    int slash = (dir[len - 1] == '/' || dir[len - 1] == '\\');
    snprintf(out, out_size, "%s%s%s", dir, slash ? "" : "/", name ? name : "");
}

static char *lg_cef_absolute(const char *path) {
    if (!path) return NULL;
    if (path[0] == '/' || (path[0] && path[1] == ':')) return lg_cef_strdup(path);
    char *cwd = SDL_GetCurrentDirectory();
    if (!cwd) return lg_cef_strdup(path);
    size_t cwd_len = strlen(cwd);
    size_t path_len = strlen(path);
    char *out = (char *)malloc(cwd_len + path_len + 2);
    if (out) {
        memcpy(out, cwd, cwd_len);
        if (cwd_len > 0 && cwd[cwd_len - 1] != '/') out[cwd_len++] = '/';
        memcpy(out + cwd_len, path, path_len + 1);
    }
    SDL_free(cwd);
    return out;
}

static char *lg_cef_const_to_utf8(const cef_string_t *value) {
    if (!value || !value->str) return NULL;
    cef_string_utf8_t out = {0};
    cef_string_to_utf8(value->str, value->length, &out);
    char *result = lg_cef_strdup(out.str ? out.str : "");
    cef_string_utf8_clear(&out);
    return result;
}

static char *lg_cef_userfree_to_utf8(cef_string_userfree_t value) {
    if (!value) return NULL;
    cef_string_utf8_t out = {0};
    cef_string_to_utf8(value->str, value->length, &out);
    char *result = lg_cef_strdup(out.str ? out.str : "");
    cef_string_utf8_clear(&out);
    cef_string_userfree_free(value);
    return result;
}

static int lg_cef_path_has(const char *root, const char *name) {
    char path[1200];
    lg_cef_join(path, sizeof(path), root, name);
    return lg_cef_file_exists(path);
}

/* Finds a CEF binary distribution root (the directory with include/ and
 * Release/). Never downloads anything. */
static void lg_cef_resolve_paths(const webui_config *config) {
    g_cef_root[0] = '\0';
    g_cef_release[0] = '\0';
    g_cef_resources[0] = '\0';
    g_cef_locales[0] = '\0';
    g_cef_helper[0] = '\0';
    g_cef_cache[0] = '\0';

    const char *base = SDL_GetBasePath();
    char candidate[1200];

    const char *env_root = getenv("LIBGRAPH3_CEF_ROOT");
    if (!env_root) env_root = getenv("CEF_ROOT");

    if (config && config->resources_dir && config->resources_dir[0]) {
        lg_cef_copy_string(g_cef_resources, sizeof(g_cef_resources),
                           config->resources_dir);
        lg_cef_copy_string(g_cef_root, sizeof(g_cef_root),
                           config->resources_dir);
        size_t len = strlen(g_cef_root);
        if (len > 10 && strcmp(g_cef_root + len - 10, "Resources") == 0) {
            size_t cut = len - 10;
            while (cut > 0 && (g_cef_root[cut - 1] == '/' ||
                               g_cef_root[cut - 1] == '\\')) {
                cut--;
            }
            g_cef_root[cut] = '\0';
        }
    } else if (env_root && env_root[0]) {
        lg_cef_copy_string(g_cef_root, sizeof(g_cef_root), env_root);
    } else {
        const char *candidates[4] = { NULL, NULL, NULL, NULL };
        static char c0[1200], c1[1200], c2[1200], c3[1200];
        if (base) {
            lg_cef_join(c0, sizeof(c0), base, "cef");
            lg_cef_join(c1, sizeof(c1), base, "");
            lg_cef_join(c2, sizeof(c2), base, "../cef");
            lg_cef_join(c3, sizeof(c3), base, "../lib/cef");
            candidates[0] = c0;
            candidates[1] = c1;
            candidates[2] = c2;
            candidates[3] = c3;
        }
        for (int i = 0; i < 4; ++i) {
            if (!candidates[i] || !candidates[i][0]) continue;
            lg_cef_join(candidate, sizeof(candidate), candidates[i],
                        "Release/libcef.so");
#if defined(_WIN32)
            lg_cef_join(candidate, sizeof(candidate), candidates[i],
                        "Release/libcef.dll");
#endif
            char direct[1200];
            lg_cef_join(direct, sizeof(direct), candidates[i], "libcef.so");
#if defined(_WIN32)
            lg_cef_join(direct, sizeof(direct), candidates[i], "libcef.dll");
#endif
            if (lg_cef_file_exists(candidate) || lg_cef_file_exists(direct)) {
                lg_cef_copy_string(g_cef_root, sizeof(g_cef_root), candidates[i]);
                break;
            }
        }
        if (g_cef_root[0] == '\0' && base) {
            lg_cef_copy_string(g_cef_root, sizeof(g_cef_root), base);
        }
    }

    if (g_cef_root[0]) {
#if defined(_WIN32)
        lg_cef_join(g_cef_release, sizeof(g_cef_release), g_cef_root, "Release");
        if (!lg_cef_dir_exists(g_cef_release)) {
            lg_cef_copy_string(g_cef_release, sizeof(g_cef_release), g_cef_root);
        }
#else
        lg_cef_join(g_cef_release, sizeof(g_cef_release), g_cef_root, "Release");
        if (!lg_cef_dir_exists(g_cef_release)) {
            lg_cef_copy_string(g_cef_release, sizeof(g_cef_release), g_cef_root);
        }
#endif
    }

    if (g_cef_resources[0] == '\0') {
        const char *env_res = getenv("LIBGRAPH3_CEF_RESOURCES");
        if (!env_res) env_res = getenv("CEF_RESOURCES");
        if (env_res && env_res[0]) {
            lg_cef_copy_string(g_cef_resources, sizeof(g_cef_resources), env_res);
        } else if (g_cef_root[0]) {
            lg_cef_join(g_cef_resources, sizeof(g_cef_resources), g_cef_root,
                        "Resources");
            if (!lg_cef_dir_exists(g_cef_resources)) {
                lg_cef_copy_string(g_cef_resources, sizeof(g_cef_resources),
                                   g_cef_root);
            }
        }
    }

    if (g_cef_resources[0]) {
        lg_cef_join(g_cef_locales, sizeof(g_cef_locales), g_cef_resources,
                    "locales");
        if (!lg_cef_dir_exists(g_cef_locales) && g_cef_root[0]) {
            lg_cef_join(g_cef_locales, sizeof(g_cef_locales), g_cef_root,
                        "locales");
        }
    }

    const char *env_helper = getenv("LIBGRAPH3_CEF_HELPER");
    if (config && config->subprocess_path && config->subprocess_path[0]) {
        lg_cef_copy_string(g_cef_helper, sizeof(g_cef_helper),
                           config->subprocess_path);
    } else if (env_helper && env_helper[0]) {
        lg_cef_copy_string(g_cef_helper, sizeof(g_cef_helper), env_helper);
    } else {
        char name[64];
#if defined(_WIN32)
        snprintf(name, sizeof(name), "libgraph3-webhelper.exe");
#else
        snprintf(name, sizeof(name), "libgraph3-webhelper");
#endif
        if (base) {
            lg_cef_join(g_cef_helper, sizeof(g_cef_helper), base, name);
        }
        if (!lg_cef_file_exists(g_cef_helper) && g_cef_root[0]) {
            lg_cef_join(g_cef_helper, sizeof(g_cef_helper), g_cef_root, name);
        }
    }

    const char *env_cache = getenv("LIBGRAPH3_CEF_CACHE");
    if (config && config->user_data_dir && config->user_data_dir[0]) {
        char *absolute = lg_cef_absolute(config->user_data_dir);
        if (absolute) {
            lg_cef_copy_string(g_cef_cache, sizeof(g_cef_cache), absolute);
            free(absolute);
        }
    } else if (env_cache && env_cache[0]) {
        char *absolute = lg_cef_absolute(env_cache);
        if (absolute) {
            lg_cef_copy_string(g_cef_cache, sizeof(g_cef_cache), absolute);
            free(absolute);
        }
    } else {
        char *pref = SDL_GetPrefPath("libgraph3", "webui");
        if (pref) {
            lg_cef_copy_string(g_cef_cache, sizeof(g_cef_cache), pref);
            SDL_free(pref);
        } else {
            char temp[512];
            snprintf(temp, sizeof(temp), "/tmp/libgraph3-webui-%ld",
                     (long)SDL_GetCurrentThreadID());
            lg_cef_copy_string(g_cef_cache, sizeof(g_cef_cache), temp);
        }
    }

    if (config) {
        g_cef_transparent = config->transparent ? 1 : 0;
        g_cef_zoom = config->initial_zoom > 0.0 ? config->initial_zoom : 1.0;
    }
}

/* ------------------------------------------------------------------------- */
/* V8 bridge (render process)                                                 */
/* ------------------------------------------------------------------------- */

static int CEF_CALLBACK lg_v8_execute(cef_v8_handler_t *self,
                                      const cef_string_t *name,
                                      cef_v8_value_t *object,
                                      size_t argumentsCount,
                                      cef_v8_value_t *const *arguments,
                                      cef_v8_value_t **retval,
                                      cef_string_t *exception) {
    (void)self;
    (void)name;
    (void)object;
    (void)exception;
    if (retval) *retval = NULL;
    if (!arguments || argumentsCount < 3) return 1;

    char *method = lg_cef_userfree_to_utf8(arguments[0]->get_string_value(arguments[0]));
    char *payload = lg_cef_userfree_to_utf8(arguments[1]->get_string_value(arguments[1]));
    int id = arguments[2]->get_int_value(arguments[2]);
    if (!method) {
        free(payload);
        return 1;
    }

    cef_string_t message_name = {0};
    cef_string_from_ascii("lg", 2, &message_name);
    cef_process_message_t *message = cef_process_message_create(&message_name);
    cef_string_clear(&message_name);
    if (message) {
        cef_list_value_t *list = message->get_argument_list(message);
        if (list) {
            cef_string_t value = {0};
            cef_string_from_utf8(method, strlen(method), &value);
            list->set_string(list, 0, &value);
            cef_string_clear(&value);

            const char *safe_payload = payload ? payload : "";
            cef_string_from_utf8(safe_payload, strlen(safe_payload), &value);
            list->set_string(list, 1, &value);
            cef_string_clear(&value);
            list->set_int(list, 2, id);
            list->base.release(&list->base);
        }

        cef_v8_context_t *context = cef_v8_context_get_current_context();
        int sent = 0;
        if (context) {
            cef_frame_t *frame = context->get_frame(context);
            if (frame) {
                frame->send_process_message(frame, PID_BROWSER, message);
                sent = 1;
                frame->base.release(&frame->base);
            }
            context->base.release(&context->base);
        }
        if (!sent) {
            message->base.release(&message->base);
        }
    }

    free(method);
    free(payload);
    return 1;
}

static void CEF_CALLBACK lg_render_process_on_context_created(
    cef_render_process_handler_t *self,
    cef_browser_t *browser,
    cef_frame_t *frame,
    cef_v8_context_t *context) {
    (void)self;
    if (context && frame && g_v8_handler) {
        cef_v8_value_t *global = context->get_global(context);
        if (global) {
            cef_string_t key = {0};
            cef_string_from_ascii("__lgPost", 8, &key);
            cef_string_t name = {0};
            cef_string_from_ascii("__lgPost", 8, &name);
            cef_v8_value_t *function =
                cef_v8_value_create_function(&name, &g_v8_handler->handler);
            if (function) {
                global->set_value_bykey(global, &key, function,
                                        V8_PROPERTY_ATTRIBUTE_NONE);
                function->base.release(&function->base);
            }
            cef_string_clear(&name);
            cef_string_clear(&key);
            global->base.release(&global->base);
        }

        const char *bootstrap = (g_host && g_host->js_bootstrap)
                                    ? g_host->js_bootstrap()
                                    : LG_CEF_FALLBACK_BOOTSTRAP;
        cef_string_t code = {0};
        cef_string_from_utf8(bootstrap, strlen(bootstrap), &code);
        cef_string_t url = {0};
        cef_string_from_ascii("libgraph3://bootstrap.js", 26, &url);
        cef_v8_value_t *retval = NULL;
        cef_v8_exception_t *exception = NULL;
        context->eval(context, &code, &url, 0, &retval, &exception);
        if (retval) retval->base.release(&retval->base);
        if (exception) exception->base.release(&exception->base);
        cef_string_clear(&url);
        cef_string_clear(&code);
    }

    if (browser) browser->base.release(&browser->base);
    if (frame) frame->base.release(&frame->base);
    if (context) context->base.release(&context->base);
}

static void CEF_CALLBACK lg_render_process_on_context_released(
    cef_render_process_handler_t *self,
    cef_browser_t *browser,
    cef_frame_t *frame,
    cef_v8_context_t *context) {
    (void)self;
    if (browser) browser->base.release(&browser->base);
    if (frame) frame->base.release(&frame->base);
    if (context) context->base.release(&context->base);
}

/* ------------------------------------------------------------------------- */
/* Render handler (browser process)                                           */
/* ------------------------------------------------------------------------- */

static void CEF_CALLBACK lg_render_get_view_rect(cef_render_handler_t *self,
                                                 cef_browser_t *browser,
                                                 cef_rect_t *rect) {
    (void)self;
    if (rect) {
        rect->x = 0;
        rect->y = 0;
        rect->width = g_cef_view_w > 0 ? g_cef_view_w : 1;
        rect->height = g_cef_view_h > 0 ? g_cef_view_h : 1;
    }
    if (browser) browser->base.release(&browser->base);
}

static int CEF_CALLBACK lg_render_get_screen_info(cef_render_handler_t *self,
                                                  cef_browser_t *browser,
                                                  cef_screen_info_t *info) {
    (void)self;
    if (info) {
        info->size = sizeof(cef_screen_info_t);
        info->device_scale_factor = 1.0f;
        info->depth = 32;
        info->depth_per_component = 8;
        info->is_monochrome = 0;
        info->rect.x = 0;
        info->rect.y = 0;
        info->rect.width = g_cef_view_w;
        info->rect.height = g_cef_view_h;
        info->available_rect = info->rect;
    }
    if (browser) browser->base.release(&browser->base);
    return 1;
}

static void CEF_CALLBACK lg_render_on_paint(cef_render_handler_t *self,
                                            cef_browser_t *browser,
                                            cef_paint_element_type_t type,
                                            size_t dirty_rects_count,
                                            cef_rect_t const *dirty_rects,
                                            const void *buffer,
                                            int width,
                                            int height) {
    (void)self;
    (void)dirty_rects_count;
    (void)dirty_rects;

    if (type == PET_VIEW && buffer && width > 0 && height > 0 && g_cef_frame_mutex) {
        size_t bytes = (size_t)width * (size_t)height * 4u;
        SDL_LockMutex(g_cef_frame_mutex);
        if (g_cef_frame_w != width || g_cef_frame_h != height) {
            unsigned char *grown = (unsigned char *)realloc(g_cef_frame, bytes);
            if (grown) {
                g_cef_frame = grown;
                g_cef_frame_w = width;
                g_cef_frame_h = height;
            }
        }
        if (g_cef_frame && g_cef_frame_w == width && g_cef_frame_h == height) {
            memcpy(g_cef_frame, buffer, bytes);
            g_cef_frame_generation++;
        }
        SDL_UnlockMutex(g_cef_frame_mutex);
    }

    if (browser) browser->base.release(&browser->base);
}

/* ------------------------------------------------------------------------- */
/* Life span handler                                                          */
/* ------------------------------------------------------------------------- */

static void CEF_CALLBACK lg_life_on_after_created(cef_life_span_handler_t *self,
                                                  cef_browser_t *browser) {
    (void)self;
    if (!browser) return;

    if (g_cef_browser) {
        g_cef_browser->base.release(&g_cef_browser->base);
        g_cef_browser = NULL;
    }
    g_cef_browser = browser;
    g_cef_browser->base.add_ref(&g_cef_browser->base);

    if (g_cef_host) {
        g_cef_host->base.release(&g_cef_host->base);
        g_cef_host = NULL;
    }
    g_cef_host = g_cef_browser->get_host(g_cef_browser);
    if (g_cef_host) {
        g_cef_host->was_resized(g_cef_host);
        g_cef_host->was_hidden(g_cef_host, g_cef_visible ? 0 : 1);
        g_cef_host->set_focus(g_cef_host, g_cef_focused ? 1 : 0);
        lg_cef_apply_zoom();
    }

    g_cef_ready = 0;
    lg_cef_notify_ready(0);

    if (g_cef_pending_url && g_cef_pending_url[0]) {
        cef_frame_t *frame = g_cef_browser->get_main_frame(g_cef_browser);
        if (frame) {
            cef_string_t url = {0};
            cef_string_from_utf8(g_cef_pending_url, strlen(g_cef_pending_url), &url);
            frame->load_url(frame, &url);
            cef_string_clear(&url);
            frame->base.release(&frame->base);
        }
    }

    browser->base.release(&browser->base);
}

static int CEF_CALLBACK lg_life_do_close(cef_life_span_handler_t *self,
                                         cef_browser_t *browser) {
    (void)self;
    if (browser) browser->base.release(&browser->base);
    return 0;
}

static void CEF_CALLBACK lg_life_on_before_close(cef_life_span_handler_t *self,
                                                 cef_browser_t *browser) {
    (void)self;
    if (g_cef_host) {
        g_cef_host->base.release(&g_cef_host->base);
        g_cef_host = NULL;
    }
    if (g_cef_browser) {
        g_cef_browser->base.release(&g_cef_browser->base);
        g_cef_browser = NULL;
    }
    g_cef_ready = 0;
    lg_cef_notify_ready(0);
    if (browser) browser->base.release(&browser->base);
}

static int CEF_CALLBACK lg_life_on_before_popup(
    cef_life_span_handler_t *self,
    cef_browser_t *browser,
    cef_frame_t *frame,
    int popup_id,
    const cef_string_t *target_url,
    const cef_string_t *target_frame_name,
    cef_window_open_disposition_t target_disposition,
    int user_gesture,
    const cef_popup_features_t *popup_features,
    cef_window_info_t *window_info,
    cef_client_t **client,
    cef_browser_settings_t *settings,
    cef_dictionary_value_t **extra_info,
    int *no_javascript_access) {
    (void)self;
    (void)popup_id;
    (void)target_url;
    (void)target_frame_name;
    (void)target_disposition;
    (void)user_gesture;
    (void)popup_features;
    (void)window_info;
    (void)client;
    (void)settings;
    (void)extra_info;
    (void)no_javascript_access;
    if (browser) browser->base.release(&browser->base);
    if (frame) frame->base.release(&frame->base);
    return 1; /* Block popups: the host application owns all windows. */
}

/* ------------------------------------------------------------------------- */
/* Load handler                                                               */
/* ------------------------------------------------------------------------- */

static void CEF_CALLBACK lg_load_on_load_end(cef_load_handler_t *self,
                                             cef_browser_t *browser,
                                             cef_frame_t *frame,
                                             int http_status_code) {
    (void)self;
    (void)http_status_code;
    if (frame && frame->is_main(frame)) {
        lg_cef_apply_zoom();
        g_cef_ready = 1;
        lg_cef_notify_ready(1);
    }
    if (browser) browser->base.release(&browser->base);
    if (frame) frame->base.release(&frame->base);
}

static void CEF_CALLBACK lg_load_on_load_error(cef_load_handler_t *self,
                                               cef_browser_t *browser,
                                               cef_frame_t *frame,
                                               cef_errorcode_t error_code,
                                               const cef_string_t *error_text,
                                               const cef_string_t *failed_url) {
    (void)self;
    if (error_code != ERR_ABORTED) {
        char *text = lg_cef_const_to_utf8(error_text);
        char *url = lg_cef_const_to_utf8(failed_url);
        char message[768];
        snprintf(message, sizeof(message), "%s (%s)",
                 text ? text : "load error", url ? url : "?");
        lg_cef_notify_error(message);
        free(text);
        free(url);
    }
    if (browser) browser->base.release(&browser->base);
    if (frame) frame->base.release(&frame->base);
}

/* ------------------------------------------------------------------------- */
/* Display handler                                                            */
/* ------------------------------------------------------------------------- */

static int CEF_CALLBACK lg_display_on_console_message(
    cef_display_handler_t *self,
    cef_browser_t *browser,
    cef_log_severity_t level,
    const cef_string_t *message,
    const cef_string_t *source,
    int line) {
    (void)self;
    char *text = lg_cef_const_to_utf8(message);
    char *src = lg_cef_const_to_utf8(source);
    if (text) {
        fprintf(stderr, "[webui:%d] %s (%s:%d)\n", (int)level, text,
                src ? src : "?", line);
    }
    free(text);
    free(src);
    if (browser) browser->base.release(&browser->base);
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Client                                                                     */
/* ------------------------------------------------------------------------- */

static cef_render_handler_t *CEF_CALLBACK lg_client_get_render_handler(
    cef_client_t *self) {
    (void)self;
    if (!g_render_handler) return NULL;
    g_render_handler->handler.base.add_ref(&g_render_handler->handler.base);
    return &g_render_handler->handler;
}

static cef_life_span_handler_t *CEF_CALLBACK lg_client_get_life_span_handler(
    cef_client_t *self) {
    (void)self;
    if (!g_life_handler) return NULL;
    g_life_handler->handler.base.add_ref(&g_life_handler->handler.base);
    return &g_life_handler->handler;
}

static cef_load_handler_t *CEF_CALLBACK lg_client_get_load_handler(
    cef_client_t *self) {
    (void)self;
    if (!g_load_handler) return NULL;
    g_load_handler->handler.base.add_ref(&g_load_handler->handler.base);
    return &g_load_handler->handler;
}

static cef_display_handler_t *CEF_CALLBACK lg_client_get_display_handler(
    cef_client_t *self) {
    (void)self;
    if (!g_display_handler) return NULL;
    g_display_handler->handler.base.add_ref(&g_display_handler->handler.base);
    return &g_display_handler->handler;
}

static void lg_cef_respond(cef_frame_t *frame, int id, const char *json) {
    if (!frame || id <= 0 || !g_host || !g_host->js_quote) return;
    char *quoted = g_host->js_quote(json ? json : "null");
    if (!quoted) return;
    size_t size = strlen(quoted) + 64;
    char *script = (char *)malloc(size);
    if (script) {
        snprintf(script, size, "window.__libgraphResolve(%d,%s);", id, quoted);
        cef_string_t code = {0};
        cef_string_from_utf8(script, strlen(script), &code);
        frame->execute_java_script(frame, &code, NULL, 0);
        cef_string_clear(&code);
        free(script);
    }
    if (g_host->free_str) g_host->free_str(quoted);
    else free(quoted);
}

static int CEF_CALLBACK lg_client_on_process_message_received(
    cef_client_t *self,
    cef_browser_t *browser,
    cef_frame_t *frame,
    cef_process_id_t source_process,
    cef_process_message_t *message) {
    (void)self;
    int handled = 0;

    if (message && source_process == PID_RENDERER) {
        char *name = lg_cef_userfree_to_utf8(message->get_name(message));
        if (name && strcmp(name, "lg") == 0) {
            cef_list_value_t *list = message->get_argument_list(message);
            if (list) {
                char *method = lg_cef_userfree_to_utf8(list->get_string(list, 0));
                char *payload = lg_cef_userfree_to_utf8(list->get_string(list, 1));
                int id = list->get_int(list, 2);
                if (method && g_host && g_host->bridge_dispatch) {
                    char *response = g_host->bridge_dispatch(
                        method, payload ? payload : "");
                    lg_cef_respond(frame, id, response);
                    if (g_host->free_str) g_host->free_str(response);
                    else free(response);
                }
                free(method);
                free(payload);
                list->base.release(&list->base);
            }
            handled = 1;
        }
        free(name);
    }

    if (message) message->base.release(&message->base);
    if (browser) browser->base.release(&browser->base);
    if (frame) frame->base.release(&frame->base);
    return handled;
}

/* ------------------------------------------------------------------------- */
/* App / handler construction                                                 */
/* ------------------------------------------------------------------------- */

static LGRenderHandler *lg_cef_make_render_handler(void) {
    LGRenderHandler *handler = (LGRenderHandler *)calloc(1, sizeof(*handler));
    if (!handler) return NULL;
    LG_CEF_BASE(&handler->handler.base, cef_render_handler_t, lg_render_handler);
    handler->handler.get_view_rect = lg_render_get_view_rect;
    handler->handler.get_screen_info = lg_render_get_screen_info;
    handler->handler.on_paint = lg_render_on_paint;
    atomic_store(&handler->refs, 1);
    return handler;
}

static LGLifeSpanHandler *lg_cef_make_life_handler(void) {
    LGLifeSpanHandler *handler = (LGLifeSpanHandler *)calloc(1, sizeof(*handler));
    if (!handler) return NULL;
    LG_CEF_BASE(&handler->handler.base, cef_life_span_handler_t, lg_life_handler);
    handler->handler.on_after_created = lg_life_on_after_created;
    handler->handler.do_close = lg_life_do_close;
    handler->handler.on_before_close = lg_life_on_before_close;
    handler->handler.on_before_popup = lg_life_on_before_popup;
    atomic_store(&handler->refs, 1);
    return handler;
}

static LGLoadHandler *lg_cef_make_load_handler(void) {
    LGLoadHandler *handler = (LGLoadHandler *)calloc(1, sizeof(*handler));
    if (!handler) return NULL;
    LG_CEF_BASE(&handler->handler.base, cef_load_handler_t, lg_load_handler);
    handler->handler.on_load_end = lg_load_on_load_end;
    handler->handler.on_load_error = lg_load_on_load_error;
    atomic_store(&handler->refs, 1);
    return handler;
}

static LGDisplayHandler *lg_cef_make_display_handler(void) {
    LGDisplayHandler *handler = (LGDisplayHandler *)calloc(1, sizeof(*handler));
    if (!handler) return NULL;
    LG_CEF_BASE(&handler->handler.base, cef_display_handler_t, lg_display_handler);
    handler->handler.on_console_message = lg_display_on_console_message;
    atomic_store(&handler->refs, 1);
    return handler;
}

static LGRenderProcessHandler *lg_cef_make_render_process_handler(void) {
    LGRenderProcessHandler *handler =
        (LGRenderProcessHandler *)calloc(1, sizeof(*handler));
    if (!handler) return NULL;
    LG_CEF_BASE(&handler->handler.base, cef_render_process_handler_t,
                lg_render_process_handler);
    handler->handler.on_context_created = lg_render_process_on_context_created;
    handler->handler.on_context_released = lg_render_process_on_context_released;
    atomic_store(&handler->refs, 1);
    return handler;
}

static LGV8Handler *lg_cef_make_v8_handler(void) {
    LGV8Handler *handler = (LGV8Handler *)calloc(1, sizeof(*handler));
    if (!handler) return NULL;
    LG_CEF_BASE(&handler->handler.base, cef_v8_handler_t, lg_v8_handler);
    handler->handler.execute = lg_v8_execute;
    atomic_store(&handler->refs, 1);
    return handler;
}

static void lg_cef_handlers_init(void) {
    if (!g_render_handler) g_render_handler = lg_cef_make_render_handler();
    if (!g_life_handler) g_life_handler = lg_cef_make_life_handler();
    if (!g_load_handler) g_load_handler = lg_cef_make_load_handler();
    if (!g_display_handler) g_display_handler = lg_cef_make_display_handler();
    if (!g_render_process_handler)
        g_render_process_handler = lg_cef_make_render_process_handler();
    if (!g_v8_handler) g_v8_handler = lg_cef_make_v8_handler();
}

static void lg_cef_handlers_release(void) {
    if (g_render_handler) {
        g_render_handler->handler.base.release(&g_render_handler->handler.base);
        g_render_handler = NULL;
    }
    if (g_life_handler) {
        g_life_handler->handler.base.release(&g_life_handler->handler.base);
        g_life_handler = NULL;
    }
    if (g_load_handler) {
        g_load_handler->handler.base.release(&g_load_handler->handler.base);
        g_load_handler = NULL;
    }
    if (g_display_handler) {
        g_display_handler->handler.base.release(&g_display_handler->handler.base);
        g_display_handler = NULL;
    }
    if (g_render_process_handler) {
        g_render_process_handler->handler.base.release(
            &g_render_process_handler->handler.base);
        g_render_process_handler = NULL;
    }
    if (g_v8_handler) {
        g_v8_handler->handler.base.release(&g_v8_handler->handler.base);
        g_v8_handler = NULL;
    }
}

static cef_render_process_handler_t *CEF_CALLBACK
lg_app_get_render_process_handler(cef_app_t *self) {
    (void)self;
    if (!g_render_process_handler) return NULL;
    g_render_process_handler->handler.base.add_ref(
        &g_render_process_handler->handler.base);
    return &g_render_process_handler->handler;
}

static LGApp *lg_cef_create_app(void) {
    lg_cef_handlers_init();
    LGApp *app = (LGApp *)calloc(1, sizeof(*app));
    if (!app) return NULL;
    LG_CEF_BASE(&app->app.base, cef_app_t, lg_app);
    app->app.get_render_process_handler = lg_app_get_render_process_handler;
    atomic_store(&app->refs, 1);
    return app;
}

static LGClient *lg_cef_create_client(void) {
    lg_cef_handlers_init();
    LGClient *client = (LGClient *)calloc(1, sizeof(*client));
    if (!client) return NULL;
    LG_CEF_BASE(&client->client.base, cef_client_t, lg_client);
    client->client.get_render_handler = lg_client_get_render_handler;
    client->client.get_life_span_handler = lg_client_get_life_span_handler;
    client->client.get_load_handler = lg_client_get_load_handler;
    client->client.get_display_handler = lg_client_get_display_handler;
    client->client.on_process_message_received =
        lg_client_on_process_message_received;
    atomic_store(&client->refs, 1);
    return client;
}

/* ------------------------------------------------------------------------- */
/* Browser lifecycle                                                          */
/* ------------------------------------------------------------------------- */

static int lg_cef_ensure_browser(void) {
    if (g_cef_browser) return WEBUI_OK;
    lg_cef_debug("ensure_browser start");
    if (!g_cef_client) return WEBUI_ERR_ENGINE;

    cef_window_info_t window_info = {0};
    window_info.size = sizeof(window_info);
    window_info.windowless_rendering_enabled = 1;
    window_info.shared_texture_enabled = 0;
    window_info.external_begin_frame_enabled = 0;
#ifdef CEF_RUNTIME_STYLE_ALLOY
    window_info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
#endif
    window_info.bounds.x = 0;
    window_info.bounds.y = 0;
    window_info.bounds.width = g_cef_view_w;
    window_info.bounds.height = g_cef_view_h;

    cef_browser_settings_t settings = {0};
    settings.size = sizeof(settings);
    settings.windowless_frame_rate = 60;
    settings.background_color = g_cef_transparent ? 0u : 0xFFFFFFFFu;
    settings.javascript = STATE_ENABLED;
    settings.webgl = STATE_ENABLED;

    const char *url_text = (g_cef_pending_url && g_cef_pending_url[0])
                               ? g_cef_pending_url
                               : "about:blank";
    cef_string_t url = {0};
    cef_string_from_utf8(url_text, strlen(url_text), &url);

    lg_cef_debug("create_browser call");
    int ok = cef_browser_host_create_browser(&window_info, &g_cef_client->client,
                                             &url, &settings, NULL, NULL);
    lg_cef_debug("create_browser returned %d", ok);
    cef_string_clear(&url);
    return ok ? WEBUI_OK : WEBUI_ERR_ENGINE;
}

static int lg_cef_load_url(const char *url) {
    if (!g_cef_browser) return WEBUI_ERR_NOT_INITIALIZED;
    cef_frame_t *frame = g_cef_browser->get_main_frame(g_cef_browser);
    if (!frame) return WEBUI_ERR_ENGINE;
    cef_string_t value = {0};
    cef_string_from_utf8(url, strlen(url), &value);
    frame->load_url(frame, &value);
    cef_string_clear(&value);
    frame->base.release(&frame->base);
    return WEBUI_OK;
}

static int lg_cef_eval(const char *script) {
    if (!g_cef_browser) return WEBUI_ERR_NOT_INITIALIZED;
    cef_frame_t *frame = g_cef_browser->get_main_frame(g_cef_browser);
    if (!frame) return WEBUI_ERR_ENGINE;
    cef_string_t code = {0};
    cef_string_from_utf8(script, strlen(script), &code);
    frame->execute_java_script(frame, &code, NULL, 0);
    cef_string_clear(&code);
    frame->base.release(&frame->base);
    return WEBUI_OK;
}

/* ------------------------------------------------------------------------- */
/* Backend API (LGWebBackendOps implementation)                               */
/* ------------------------------------------------------------------------- */

static int lg_cef_backend_init(const webui_config *config, int width, int height) {
    if (g_cef_initialized) return WEBUI_OK;
    if (g_cef_ever_shutdown) {
        lg_cef_notify_error("CEF cannot be re-initialized after shutdown in the same process");
        return WEBUI_ERR_ENGINE;
    }

    cef_api_hash(CEF_API_VERSION, 0);

    g_cef_view_w = width > 0 ? width : 400;
    g_cef_view_h = height > 0 ? height : 300;
    g_cef_visible = 0;
    g_cef_focused = 0;
    g_cef_ready = 0;
    lg_cef_set_pending_url(NULL);

    if (!g_cef_frame_mutex) {
        g_cef_frame_mutex = SDL_CreateMutex();
        if (!g_cef_frame_mutex) return WEBUI_ERR_ENGINE;
    }
    if (!g_cef_frame) {
        g_cef_frame = (unsigned char *)malloc((size_t)g_cef_view_w *
                                             (size_t)g_cef_view_h * 4u);
        if (!g_cef_frame) return WEBUI_ERR_ENGINE;
        g_cef_frame_w = g_cef_view_w;
        g_cef_frame_h = g_cef_view_h;
        g_cef_frame_generation = 0;
    }

    lg_cef_resolve_paths(config);
    lg_cef_debug("root=%s resources=%s locales=%s helper=%s cache=%s",
                 g_cef_root, g_cef_resources, g_cef_locales, g_cef_helper,
                 g_cef_cache);

    if (!g_cef_helper[0] || !lg_cef_file_exists(g_cef_helper)) {
        lg_cef_notify_error("CEF helper executable not found; set "
                            "webui_config.subprocess_path or LIBGRAPH3_CEF_HELPER env");
        return WEBUI_ERR_ENGINE;
    }

    lg_cef_debug("creating handlers");
    g_cef_client = lg_cef_create_client();
    g_cef_app = lg_cef_create_app();
    if (!g_cef_client || !g_cef_app) {
        if (g_cef_client) {
            g_cef_client->client.base.release(&g_cef_client->client.base);
            g_cef_client = NULL;
        }
        if (g_cef_app) {
            g_cef_app->app.base.release(&g_cef_app->app.base);
            g_cef_app = NULL;
        }
        lg_cef_handlers_release();
        lg_cef_notify_error("out of memory creating CEF handlers");
        return WEBUI_ERR_ENGINE;
    }

    cef_settings_t settings = {0};
    settings.size = sizeof(settings);
    settings.no_sandbox = (config && config->enable_sandbox) ? 0 : 1;
    settings.multi_threaded_message_loop = 0;
    settings.external_message_pump = 0;
    settings.windowless_rendering_enabled = 1;
    settings.persist_session_cookies = 0;
    settings.log_severity = getenv("LIBGRAPH3_CEF_DEBUG") ? LOGSEVERITY_VERBOSE
                                                          : LOGSEVERITY_WARNING;
    const char *log_path = getenv("LIBGRAPH3_CEF_LOG");
    if (log_path && log_path[0]) {
        cef_string_from_utf8(log_path, strlen(log_path), &settings.log_file);
    } else if (getenv("LIBGRAPH3_CEF_DEBUG")) {
        const char *fallback_log = "/tmp/libgraph3-cef.log";
        cef_string_from_utf8(fallback_log, strlen(fallback_log), &settings.log_file);
    }
    settings.background_color = g_cef_transparent ? 0u : 0xFFFFFFFFu;
    settings.remote_debugging_port = (config && config->enable_devtools) ? 9222 : -1;

    cef_string_from_utf8(g_cef_helper, strlen(g_cef_helper),
                         &settings.browser_subprocess_path);
    if (g_cef_resources[0]) {
        cef_string_from_utf8(g_cef_resources, strlen(g_cef_resources),
                             &settings.resources_dir_path);
    }
    if (g_cef_locales[0]) {
        cef_string_from_utf8(g_cef_locales, strlen(g_cef_locales),
                             &settings.locales_dir_path);
    }
    if (g_cef_cache[0]) {
        cef_string_from_utf8(g_cef_cache, strlen(g_cef_cache),
                             &settings.root_cache_path);
    }

    cef_main_args_t main_args = {0};
#if defined(_WIN32)
    main_args.instance = GetModuleHandleW(NULL);
#else
    extern int lg_cef_argc;
    extern char **lg_cef_argv;
    main_args.argc = lg_cef_argc > 0 ? lg_cef_argc : 1;
    static char *fallback_argv[] = { (char *)"libgraph3", NULL };
    main_args.argv = lg_cef_argc > 0 ? lg_cef_argv : fallback_argv;
#endif

    /*
     * CEF expects cef_execute_process() to run once from the browser process
     * entry point even when a separate helper executable handles sub-processes.
     * It returns -1 in the browser process. Both this call and cef_initialize()
     * take ownership of one app reference.
     */
    g_cef_app->app.base.add_ref(&g_cef_app->app.base);
    lg_cef_debug("cef_execute_process begin");
    int execute_rc = cef_execute_process(&main_args, &g_cef_app->app, NULL);
    lg_cef_debug("cef_execute_process done rc=%d", execute_rc);
    if (execute_rc >= 0) {
        lg_cef_notify_error("CEF started as a sub-process unexpectedly");
        cef_string_clear(&settings.browser_subprocess_path);
        cef_string_clear(&settings.log_file);
        cef_string_clear(&settings.resources_dir_path);
        cef_string_clear(&settings.locales_dir_path);
        cef_string_clear(&settings.root_cache_path);
        g_cef_client->client.base.release(&g_cef_client->client.base);
        g_cef_client = NULL;
        g_cef_app->app.base.release(&g_cef_app->app.base);
        g_cef_app = NULL;
        lg_cef_handlers_release();
        return WEBUI_ERR_ENGINE;
    }

    /* Pass an extra ref to cef_initialize so g_cef_app stays valid until shutdown. */
    g_cef_app->app.base.add_ref(&g_cef_app->app.base);
    lg_cef_debug("cef_initialize begin");
    if (!cef_initialize(&main_args, &settings, &g_cef_app->app, NULL)) {
        int code = cef_get_exit_code();
        char message[256];
        snprintf(message, sizeof(message),
                 "cef_initialize failed (exit code %d); check CEF_ROOT=%s",
                 code, g_cef_root[0] ? g_cef_root : "(not found)");
        lg_cef_notify_error(message);

        cef_string_clear(&settings.browser_subprocess_path);
        cef_string_clear(&settings.log_file);
        cef_string_clear(&settings.resources_dir_path);
        cef_string_clear(&settings.locales_dir_path);
        cef_string_clear(&settings.root_cache_path);
        g_cef_client->client.base.release(&g_cef_client->client.base);
        g_cef_client = NULL;
        g_cef_app->app.base.release(&g_cef_app->app.base);
        g_cef_app = NULL;
        lg_cef_handlers_release();
        return WEBUI_ERR_ENGINE;
    }

    lg_cef_debug("cef_initialize done");
    cef_string_clear(&settings.browser_subprocess_path);
    cef_string_clear(&settings.log_file);
    cef_string_clear(&settings.resources_dir_path);
    cef_string_clear(&settings.locales_dir_path);
    cef_string_clear(&settings.root_cache_path);
    g_cef_initialized = 1;
    int browser_rc = lg_cef_ensure_browser();
    lg_cef_debug("browser create rc=%d", browser_rc);
    return browser_rc;
}

static void lg_cef_backend_shutdown(void) {
    if (!g_cef_initialized) {
        g_cef_ready = 0;
        return;
    }

    if (g_cef_host) {
        g_cef_host->close_browser(g_cef_host, 1);
    }

    for (int i = 0; i < 400 && g_cef_browser; ++i) {
        cef_do_message_loop_work();
        SDL_Delay(1);
    }

    if (g_cef_host) {
        g_cef_host->base.release(&g_cef_host->base);
        g_cef_host = NULL;
    }
    if (g_cef_browser) {
        g_cef_browser->base.release(&g_cef_browser->base);
        g_cef_browser = NULL;
    }
    if (g_cef_client) {
        g_cef_client->client.base.release(&g_cef_client->client.base);
        g_cef_client = NULL;
    }
    if (g_cef_app) {
        g_cef_app->app.base.release(&g_cef_app->app.base);
        g_cef_app = NULL;
    }
    lg_cef_handlers_release();

    cef_shutdown();
    g_cef_initialized = 0;
    g_cef_ever_shutdown = 1;
    g_cef_ready = 0;
    lg_cef_set_pending_url(NULL);

    if (g_cef_frame_mutex) {
        SDL_DestroyMutex(g_cef_frame_mutex);
        g_cef_frame_mutex = NULL;
    }
    free(g_cef_frame);
    g_cef_frame = NULL;
    g_cef_frame_w = 0;
    g_cef_frame_h = 0;
    g_cef_frame_generation = 0;
}

static int lg_cef_backend_unload(void) {
    if (!g_cef_initialized) return WEBUI_ERR_NOT_INITIALIZED;
    if (g_cef_host) {
        g_cef_host->close_browser(g_cef_host, 1);
    }
    for (int i = 0; i < 400 && g_cef_browser; ++i) {
        cef_do_message_loop_work();
        SDL_Delay(1);
    }
    lg_cef_set_pending_url(NULL);
    g_cef_ready = 0;
    lg_cef_notify_ready(0);
    return WEBUI_OK;
}

static void lg_cef_backend_pump(void) {
    if (g_cef_initialized) {
        cef_do_message_loop_work();
    }
}

static int lg_cef_backend_ready(void) {
    return g_cef_ready ? 1 : 0;
}

static int lg_cef_backend_load(const char *url) {
    if (!g_cef_initialized) return WEBUI_ERR_NOT_INITIALIZED;
    if (!url) return WEBUI_ERR_INVALID_ARG;
    lg_cef_set_pending_url(url);
    if (!g_cef_browser) {
        return lg_cef_ensure_browser();
    }
    return lg_cef_load_url(url);
}

static int lg_cef_backend_set_html(const char *data_url) {
    if (!data_url) return WEBUI_ERR_INVALID_ARG;
    return lg_cef_backend_load(data_url);
}

static int lg_cef_backend_eval(const char *javascript) {
    if (!javascript) return WEBUI_ERR_INVALID_ARG;
    return lg_cef_eval(javascript);
}

static int lg_cef_backend_reload(void) {
    if (!g_cef_initialized || !g_cef_browser) return WEBUI_ERR_NOT_INITIALIZED;
    g_cef_browser->reload(g_cef_browser);
    return WEBUI_OK;
}

static void lg_cef_backend_set_visible(int visible) {
    g_cef_visible = visible ? 1 : 0;
    if (g_cef_host) {
        g_cef_host->was_hidden(g_cef_host, g_cef_visible ? 0 : 1);
    }
}

static void lg_cef_backend_resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    g_cef_view_w = width;
    g_cef_view_h = height;
    if (g_cef_host) {
        g_cef_host->was_resized(g_cef_host);
        g_cef_host->invalidate(g_cef_host, PET_VIEW);
    }
}

static void lg_cef_backend_set_focus(int focused) {
    g_cef_focused = focused ? 1 : 0;
    if (g_cef_host) {
        g_cef_host->set_focus(g_cef_host, g_cef_focused);
    }
}

static uint32_t lg_cef_input_modifiers(void) {
    SDL_Keymod mod = SDL_GetModState();
    uint32_t flags = 0;
    if (mod & SDL_KMOD_CAPS) flags |= EVENTFLAG_CAPS_LOCK_ON;
    if (mod & SDL_KMOD_SHIFT) flags |= EVENTFLAG_SHIFT_DOWN;
    if (mod & SDL_KMOD_CTRL) flags |= EVENTFLAG_CONTROL_DOWN;
    if (mod & SDL_KMOD_ALT) flags |= EVENTFLAG_ALT_DOWN;
    if (mod & SDL_KMOD_GUI) flags |= EVENTFLAG_COMMAND_DOWN;
    if (mod & SDL_KMOD_NUM) flags |= EVENTFLAG_NUM_LOCK_ON;
    return flags;
}

static void lg_cef_backend_mouse_move(int x, int y, int leave,
                                      unsigned int modifiers) {
    if (!g_cef_host) return;
    cef_mouse_event_t event = {0};
    event.x = x;
    event.y = y;
    event.modifiers = modifiers ? (uint32_t)modifiers : lg_cef_input_modifiers();
    g_cef_host->send_mouse_move_event(g_cef_host, &event, leave ? 1 : 0);
}

static void lg_cef_backend_mouse_button(int x, int y, int button, int up,
                                        int click_count,
                                        unsigned int modifiers) {
    if (!g_cef_host || button < 0 || button > 2) return;
    cef_mouse_event_t event = {0};
    event.x = x;
    event.y = y;
    event.modifiers = modifiers ? (uint32_t)modifiers : lg_cef_input_modifiers();
    if (!up) {
        event.modifiers |= (uint32_t)(1u << (4 + button));
    }
    cef_mouse_button_type_t type = MBT_LEFT;
    if (button == 1) type = MBT_MIDDLE;
    else if (button == 2) type = MBT_RIGHT;
    g_cef_host->send_mouse_click_event(g_cef_host, &event, type, up ? 1 : 0,
                                       click_count > 0 ? click_count : 1);
}

static void lg_cef_backend_mouse_wheel(int x, int y, int dx, int dy,
                                       unsigned int modifiers) {
    if (!g_cef_host) return;
    cef_mouse_event_t event = {0};
    event.x = x;
    event.y = y;
    event.modifiers = modifiers ? (uint32_t)modifiers : lg_cef_input_modifiers();
    g_cef_host->send_mouse_wheel_event(g_cef_host, &event, dx, dy);
}

static void lg_cef_backend_key(int down, int keycode, unsigned int modifiers,
                               unsigned int character) {
    if (!g_cef_host || keycode == 0) return;
    cef_key_event_t event = {0};
    event.size = sizeof(event);
    event.type = down ? KEYEVENT_KEYDOWN : KEYEVENT_KEYUP;
    event.modifiers = modifiers;
    event.windows_key_code = keycode;
    event.native_key_code = keycode;
    event.is_system_key = 0;
    event.character = (char16_t)character;
    event.unmodified_character = (char16_t)character;
    event.focus_on_editable_field = 0;
    g_cef_host->send_key_event(g_cef_host, &event);
}

static void lg_cef_send_char(char16_t value) {
    if (!g_cef_host) return;
    cef_key_event_t event = {0};
    event.size = sizeof(event);
    event.type = KEYEVENT_CHAR;
    event.modifiers = lg_cef_input_modifiers();
    event.windows_key_code = (int)value;
    event.native_key_code = 0;
    event.is_system_key = 0;
    event.character = value;
    event.unmodified_character = value;
    event.focus_on_editable_field = 0;
    g_cef_host->send_key_event(g_cef_host, &event);
}

static void lg_cef_utf8_to_utf16(const char *text, char16_t **out, size_t *out_len) {
    *out = NULL;
    *out_len = 0;
    if (!text) return;
    cef_string_t value = {0};
    cef_string_from_utf8(text, strlen(text), &value);
    if (!value.str) return;
    char16_t *copy = (char16_t *)malloc((value.length + 1) * sizeof(char16_t));
    if (copy) {
        memcpy(copy, value.str, value.length * sizeof(char16_t));
        copy[value.length] = 0;
        *out = copy;
        *out_len = value.length;
    }
    cef_string_clear(&value);
}

static void lg_cef_backend_text(const char *utf8) {
    char16_t *text = NULL;
    size_t length = 0;
    lg_cef_utf8_to_utf16(utf8, &text, &length);
    for (size_t i = 0; i < length; ++i) {
        lg_cef_send_char(text[i]);
    }
    free(text);
}

static int lg_cef_backend_frame(int *width, int *height, unsigned int *generation) {
    if (!g_cef_frame_mutex || !g_cef_frame) return 0;
    SDL_LockMutex(g_cef_frame_mutex);
    int w = g_cef_frame_w;
    int h = g_cef_frame_h;
    unsigned int gen = g_cef_frame_generation;
    SDL_UnlockMutex(g_cef_frame_mutex);
    if (w <= 0 || h <= 0 || gen == 0) return 0;
    if (width) *width = w;
    if (height) *height = h;
    if (generation) *generation = gen;
    return 1;
}

static int lg_cef_backend_copy_frame(void *dst, int dst_pitch, int dst_width,
                                     int dst_height) {
    if (!dst || !g_cef_frame_mutex || !g_cef_frame) return 0;
    SDL_LockMutex(g_cef_frame_mutex);
    int copy_w = g_cef_frame_w < dst_width ? g_cef_frame_w : dst_width;
    int copy_h = g_cef_frame_h < dst_height ? g_cef_frame_h : dst_height;
    if (copy_w > 0 && copy_h > 0) {
        size_t row_bytes = (size_t)copy_w * 4u;
        for (int y = 0; y < copy_h; ++y) {
            memcpy((unsigned char *)dst + (size_t)y * (size_t)dst_pitch,
                   g_cef_frame + (size_t)y * (size_t)g_cef_frame_w * 4u,
                   row_bytes);
        }
    }
    SDL_UnlockMutex(g_cef_frame_mutex);
    return copy_w > 0 && copy_h > 0;
}

static const char *lg_cef_backend_get_url(void) {
    return g_cef_pending_url ? g_cef_pending_url : "";
}

static const LGWebBackendOps g_cef_ops = {
    LG_WEB_BACKEND_ABI_VERSION,
    WEBUI_BACKEND_CEF,
    1, /* renders_overlay = 1 (OSR texture composited into SDL3) */
    lg_cef_backend_init,
    lg_cef_backend_shutdown,
    lg_cef_backend_unload,
    lg_cef_backend_pump,
    lg_cef_backend_ready,
    lg_cef_backend_load,
    lg_cef_backend_set_html,
    lg_cef_backend_eval,
    lg_cef_backend_reload,
    NULL, /* post_event falls back to eval(__libgraphEmit) in web_core.c */
    NULL, /* set_root enforced by web_core.c before load() */
    lg_cef_backend_set_visible,
    lg_cef_backend_resize,
    lg_cef_backend_set_focus,
    lg_cef_backend_mouse_move,
    lg_cef_backend_mouse_button,
    lg_cef_backend_mouse_wheel,
    lg_cef_backend_key,
    lg_cef_backend_text,
    lg_cef_backend_frame,
    lg_cef_backend_copy_frame,
    lg_cef_backend_get_url
};

LG_WEB_EXPORT const LGWebBackendOps *lg_web_plugin_entry(const LGWebHostOps *host) {
    g_host = host;
    return &g_cef_ops;
}

/* ------------------------------------------------------------------------- */
/* Entry points                                                               */
/* ------------------------------------------------------------------------- */

#if defined(__linux__)
int lg_cef_argc = 0;
char **lg_cef_argv = NULL;

__attribute__((constructor)) static void lg_cef_capture_args(void) {
    FILE *file = fopen("/proc/self/cmdline", "rb");
    if (!file) return;
    size_t capacity = 4096;
    size_t used = 0;
    char *buffer = (char *)malloc(capacity);
    if (!buffer) {
        fclose(file);
        return;
    }
    size_t read_bytes;
    while ((read_bytes = fread(buffer + used, 1, capacity - used, file)) > 0) {
        used += read_bytes;
        if (used == capacity) {
            capacity *= 2;
            char *grown = (char *)realloc(buffer, capacity);
            if (!grown) {
                free(buffer);
                fclose(file);
                return;
            }
            buffer = grown;
        }
    }
    fclose(file);

    int argc = 0;
    for (size_t i = 0; i < used; ++i) {
        if (buffer[i] == '\0') argc++;
    }
    if (argc <= 0) {
        free(buffer);
        return;
    }

    char **argv = (char **)calloc((size_t)argc + 1, sizeof(char *));
    if (!argv) {
        free(buffer);
        return;
    }
    int index = 0;
    char *cursor = buffer;
    while (index < argc && cursor < buffer + used) {
        argv[index++] = cursor;
        cursor += strlen(cursor) + 1;
    }
    argv[index] = NULL;
    lg_cef_argc = index;
    lg_cef_argv = argv;
}
#elif defined(__APPLE__)
int lg_cef_argc = 0;
char **lg_cef_argv = NULL;
__attribute__((constructor)) static void lg_cef_capture_args(void) {
    lg_cef_argc = *_NSGetArgc();
    lg_cef_argv = *_NSGetArgv();
}
#elif defined(_WIN32)
int lg_cef_argc = 0;
char **lg_cef_argv = NULL;
#endif

LG_WEB_EXPORT int lg_web_helper_main(int argc, char **argv) {
    lg_cef_debug("helper_main argc=%d", argc);
    cef_api_hash(CEF_API_VERSION, 0);

    cef_main_args_t main_args = {0};
#if defined(_WIN32)
    (void)argc;
    (void)argv;
    main_args.instance = GetModuleHandleW(NULL);
#else
    main_args.argc = argc;
    main_args.argv = argv;
#endif

    LGApp *app = lg_cef_create_app();
    if (!app) return -1;

    int exit_code = cef_execute_process(&main_args, &app->app, NULL);
    lg_cef_debug("helper execute_process exit=%d", exit_code);
    if (exit_code >= 0) {
        return exit_code;
    }

    app->app.base.release(&app->app.base);
    return -1;
}
