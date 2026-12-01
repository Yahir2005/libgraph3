#define _GNU_SOURCE
#include "../internal.h"
#include "web_internal.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
  #include <dlfcn.h>
  #include <limits.h>
#else
  #include <direct.h>
#endif

typedef struct {
    int initialized;
    int visible;
    int focused;
    int ready;
    int x;
    int y;
    int width;
    int height;
    webui_config config;
    char *owned_user_data_dir;
    char *owned_subprocess_path;
    char *owned_resources_dir;
    char *owned_plugin_path;
} LGWebState;

static LGWebState g_web = {0};
static char g_web_error[512] = "";
static char g_web_root[1024] = "";

static const LGWebBackendOps *g_backend = NULL;
static SDL_SharedObject *g_cef_plugin_so = NULL;
static const LGWebBackendOps *g_cef_plugin_ops = NULL;

static SDL_Texture *g_web_texture = NULL;
static int g_web_texture_w = 0;
static int g_web_texture_h = 0;
static unsigned int g_web_texture_generation = 0;
static int g_web_texture_has_generation = 0;

/* ------------------------------------------------------------------------- */
/* Small string / path / security helpers                                     */
/* ------------------------------------------------------------------------- */

static void lg_web_set_error(const char *message) {
    if (!message) message = "";
    snprintf(g_web_error, sizeof(g_web_error), "%s", message);
}

static char *lg_web_strdup(const char *text) {
    if (!text) return NULL;
    size_t len = strlen(text);
    char *out = (char *)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, text, len + 1);
    return out;
}

static void lg_web_free_str(char *ptr) {
    free(ptr);
}

static int lg_web_strncasecmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        int da = tolower(ca);
        int db = tolower(cb);
        if (da != db) return da - db;
        if (ca == '\0') return 0;
    }
    return 0;
}

static int lg_web_is_http_url(const char *path) {
    return path && (lg_web_strncasecmp(path, "http://", 7) == 0 ||
                    lg_web_strncasecmp(path, "https://", 8) == 0);
}

static int lg_web_is_file_url(const char *path) {
    return path && lg_web_strncasecmp(path, "file://", 7) == 0;
}

/* Detects RFC 3986 URI schemes like "javascript:", "chrome:", "ftp://", etc. */
static int lg_web_has_uri_scheme(const char *path) {
    if (!path || !isalpha((unsigned char)path[0])) return 0;
    /* Exclude Windows drive letters like C:\ or C:/ */
    if (path[1] == ':' && (path[2] == '\\' || path[2] == '/')) return 0;
    for (const char *p = path + 1; *p; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c == ':') return 1;
        if (!(isalnum(c) || c == '+' || c == '-' || c == '.')) return 0;
    }
    return 0;
}

static int lg_web_canonical_path(const char *in, char *out, size_t out_size) {
    if (!in || !in[0] || !out || out_size == 0) return 0;
#if defined(_WIN32)
    if (!_fullpath(out, in, out_size)) return 0;
    for (char *p = out; *p; ++p) {
        if (*p == '\\') *p = '/';
    }
    return 1;
#else
    char resolved[PATH_MAX];
    if (!realpath(in, resolved)) return 0;
    snprintf(out, out_size, "%s", resolved);
    return 1;
#endif
}

static int lg_web_path_within(const char *path, const char *root) {
    if (!root || !root[0]) return 1;
    if (!path || !path[0]) return 0;
    size_t rlen = strlen(root);
    while (rlen > 1 && root[rlen - 1] == '/') rlen--;
#if defined(_WIN32)
    if (lg_web_strncasecmp(path, root, rlen) != 0) return 0;
#else
    if (strncmp(path, root, rlen) != 0) return 0;
#endif
    return (path[rlen] == '\0' || path[rlen] == '/');
}

static char *lg_web_percent_encode(const char *path, int keep_slash) {
    static const char hex[] = "0123456789ABCDEF";
    size_t len = strlen(path);
    char *out = (char *)malloc(len * 3 + 1);
    if (!out) return NULL;
    size_t pos = 0;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)path[i];
        int safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                   (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                   c == '.' || c == '~' || c == ':';
        if (keep_slash && c == '/') safe = 1;
        if (safe) {
            out[pos++] = (char)c;
        } else {
            out[pos++] = '%';
            out[pos++] = hex[(c >> 4) & 0x0F];
            out[pos++] = hex[c & 0x0F];
        }
    }
    out[pos] = '\0';
    return out;
}

static char *lg_web_path_to_file_url(const char *canonical) {
    if (!canonical) return NULL;
    char *encoded = lg_web_percent_encode(canonical, 1);
    if (!encoded) return NULL;

    size_t len = strlen(encoded);
    char *url = (char *)malloc(len + 10);
    if (!url) {
        free(encoded);
        return NULL;
    }
    if (encoded[0] == '/') {
        snprintf(url, len + 10, "file://%s", encoded);
    } else {
        snprintf(url, len + 10, "file:///%s", encoded);
    }
    free(encoded);
    return url;
}

static char *lg_web_base64(const unsigned char *data, size_t len) {
    static const char table[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t out_len = ((len + 2) / 3) * 4;
    char *out = (char *)malloc(out_len + 1);
    if (!out) return NULL;
    size_t pos = 0;
    for (size_t i = 0; i < len; i += 3) {
        unsigned int a = data[i];
        unsigned int b = (i + 1 < len) ? data[i + 1] : 0;
        unsigned int c = (i + 2 < len) ? data[i + 2] : 0;
        unsigned int triple = (a << 16) | (b << 8) | c;
        out[pos++] = table[(triple >> 18) & 0x3F];
        out[pos++] = table[(triple >> 12) & 0x3F];
        out[pos++] = (i + 1 < len) ? table[(triple >> 6) & 0x3F] : '=';
        out[pos++] = (i + 2 < len) ? table[triple & 0x3F] : '=';
    }
    out[pos] = '\0';
    return out;
}

static void lg_web_destroy_texture(void) {
    if (g_web_texture) {
        SDL_DestroyTexture(g_web_texture);
        g_web_texture = NULL;
    }
    g_web_texture_w = 0;
    g_web_texture_h = 0;
    g_web_texture_generation = 0;
    g_web_texture_has_generation = 0;
}

static void lg_web_free_owned_config(void) {
    free(g_web.owned_user_data_dir);
    free(g_web.owned_subprocess_path);
    free(g_web.owned_resources_dir);
    free(g_web.owned_plugin_path);
    g_web.owned_user_data_dir = NULL;
    g_web.owned_subprocess_path = NULL;
    g_web.owned_resources_dir = NULL;
    g_web.owned_plugin_path = NULL;
}

/* ------------------------------------------------------------------------- */
/* Host ops & dynamic Option A (CEF) plugin loader                            */
/* ------------------------------------------------------------------------- */

static const LGWebHostOps g_host_ops = {
    LG_WEB_BACKEND_ABI_VERSION,
    lg_web_notify_ready,
    lg_web_notify_error,
    lg_web_bridge_dispatch,
    lg_web_free_str,
    lg_web_js_bootstrap,
    lg_web_js_quote
};

static const char *lg_web_plugin_filename(void) {
#if defined(_WIN32)
    return "libgraph3_web.dll";
#elif defined(__APPLE__)
    return "libgraph3_web.dylib";
#else
    return "libgraph3_web.so";
#endif
}

static const LGWebBackendOps *lg_web_try_load_plugin_path(const char *path) {
    if (!path || !path[0]) return NULL;
    SDL_SharedObject *so = SDL_LoadObject(path);
    if (!so) return NULL;

    lg_web_plugin_entry_fn entry =
        (lg_web_plugin_entry_fn)SDL_LoadFunction(so, LG_WEB_PLUGIN_ENTRY_SYMBOL);
    if (!entry) {
        SDL_UnloadObject(so);
        return NULL;
    }

    const LGWebBackendOps *ops = entry(&g_host_ops);
    if (!ops || ops->abi_version != LG_WEB_BACKEND_ABI_VERSION) {
        SDL_UnloadObject(so);
        return NULL;
    }

    g_cef_plugin_so = so;
    g_cef_plugin_ops = ops;
    return ops;
}

static const LGWebBackendOps *lg_web_load_cef_plugin(const char *explicit_path) {
    if (g_cef_plugin_ops) return g_cef_plugin_ops;

    const char *libname = lg_web_plugin_filename();
    const LGWebBackendOps *ops = NULL;

    if (explicit_path && explicit_path[0]) {
        ops = lg_web_try_load_plugin_path(explicit_path);
        if (ops) return ops;
    }

    const char *env_path = getenv("LIBGRAPH3_WEB_PLUGIN");
    if (env_path && env_path[0]) {
        ops = lg_web_try_load_plugin_path(env_path);
        if (ops) return ops;
    }

    char candidate[1200];
    const char *base = SDL_GetBasePath();
    if (base && base[0]) {
        snprintf(candidate, sizeof(candidate), "%s%s", base, libname);
        ops = lg_web_try_load_plugin_path(candidate);
        if (ops) return ops;

        snprintf(candidate, sizeof(candidate), "%s../lib/%s", base, libname);
        ops = lg_web_try_load_plugin_path(candidate);
        if (ops) return ops;
    }

#if !defined(_WIN32)
    Dl_info dli;
    if (dladdr((const void *)&lg_web_load_cef_plugin, &dli) && dli.dli_fname) {
        char self_dir[1024];
        snprintf(self_dir, sizeof(self_dir), "%s", dli.dli_fname);
        char *slash = strrchr(self_dir, '/');
        if (slash) {
            *slash = '\0';
            snprintf(candidate, sizeof(candidate), "%s/%s", self_dir, libname);
            ops = lg_web_try_load_plugin_path(candidate);
            if (ops) return ops;
        }
    }
#endif

    ops = lg_web_try_load_plugin_path(libname);
    if (ops) return ops;

#if !defined(_WIN32)
    snprintf(candidate, sizeof(candidate), "/usr/local/lib/%s", libname);
    ops = lg_web_try_load_plugin_path(candidate);
    if (ops) return ops;
#endif

    return NULL;
}

static int lg_web_resolve_backend_id(int requested) {
    if (requested == WEBUI_BACKEND_BROWSER || requested == WEBUI_BACKEND_CEF) {
        return requested;
    }
    /* WEBUI_BACKEND_AUTO: Option C (Browser) by default, unless env asks for CEF. */
    const char *env_backend = getenv("LIBGRAPH3_WEB_BACKEND");
    if (env_backend && env_backend[0]) {
        if (lg_web_strncasecmp(env_backend, "cef", 3) == 0) {
            return WEBUI_BACKEND_CEF;
        }
        if (lg_web_strncasecmp(env_backend, "browser", 7) == 0 ||
            lg_web_strncasecmp(env_backend, "http", 4) == 0) {
            return WEBUI_BACKEND_BROWSER;
        }
    }
    return WEBUI_BACKEND_BROWSER;
}

/* ------------------------------------------------------------------------- */
/* Public lifecycle & introspection API                                       */
/* ------------------------------------------------------------------------- */

int webui_available(void) {
    return 1; /* Built-in Option C backend is always available. */
}

int webui_backend_available(int backend) {
    if (backend == WEBUI_BACKEND_AUTO || backend == WEBUI_BACKEND_BROWSER) {
        return 1;
    }
    if (backend == WEBUI_BACKEND_CEF) {
        return lg_web_load_cef_plugin(NULL) != NULL ? 1 : 0;
    }
    return 0;
}

int webui_active_backend(void) {
    if (!g_web.initialized || !g_backend) return 0;
    return g_backend->backend_id;
}

const char *webui_url(void) {
    if (!g_web.initialized || !g_backend || !g_backend->get_url) return "";
    const char *u = g_backend->get_url();
    return u ? u : "";
}

int webui_init(void) {
    return webui_init_ex(NULL);
}

int webui_init_ex(const webui_config *config) {
    if (g_web.initialized) return WEBUI_OK;

    webui_config cfg = WEBUI_CONFIG_INIT;
    cfg.width = 400;
    cfg.height = 300;
    cfg.initial_zoom = 1.0;

    if (config) {
        if (config->size == 0) {
            lg_web_set_error("webui_config.size must be sizeof(webui_config)");
            return WEBUI_ERR_INVALID_ARG;
        }
        size_t copy_size = config->size < sizeof(cfg) ? config->size : sizeof(cfg);
        memcpy(&cfg, config, copy_size);
        cfg.size = sizeof(cfg);
    }

    if (cfg.width <= 0) cfg.width = 400;
    if (cfg.height <= 0) cfg.height = 300;
    if (cfg.initial_zoom <= 0.0) cfg.initial_zoom = 1.0;

    int chosen = lg_web_resolve_backend_id(cfg.backend);
    const LGWebBackendOps *backend = NULL;

    if (chosen == WEBUI_BACKEND_CEF) {
        backend = lg_web_load_cef_plugin(cfg.plugin_path);
        if (!backend) {
            lg_web_set_error("Optional CEF plugin (libgraph3_web) not found; "
                             "build with -DLIBGRAPH3_ENABLE_WEBUI=ON or use "
                             "default WEBUI_BACKEND_BROWSER");
            return WEBUI_ERR_UNAVAILABLE;
        }
    } else {
        backend = lg_web_browser_backend(&g_host_ops);
    }

    g_web_error[0] = '\0';
    int rc = backend->init(&cfg, cfg.width, cfg.height);
    if (rc != WEBUI_OK) {
        if (g_web_error[0] == '\0') {
            lg_web_set_error("the web engine could not be initialized");
        }
        return rc;
    }

    lg_web_free_owned_config();
    memset(&g_web, 0, sizeof(g_web));
    g_web.initialized = 1;
    g_web.visible = 0;
    g_web.focused = 0;
    g_web.ready = 0;
    g_web.x = 0;
    g_web.y = 0;
    g_web.width = cfg.width;
    g_web.height = cfg.height;
    g_web.config = cfg;
    g_web.owned_user_data_dir   = lg_web_strdup(cfg.user_data_dir);
    g_web.owned_subprocess_path = lg_web_strdup(cfg.subprocess_path);
    g_web.owned_resources_dir   = lg_web_strdup(cfg.resources_dir);
    g_web.owned_plugin_path     = lg_web_strdup(cfg.plugin_path);
    g_web.config.user_data_dir   = g_web.owned_user_data_dir;
    g_web.config.subprocess_path = g_web.owned_subprocess_path;
    g_web.config.resources_dir   = g_web.owned_resources_dir;
    g_web.config.plugin_path     = g_web.owned_plugin_path;

    g_backend = backend;
    if (g_web_root[0] && g_backend->set_root) {
        g_backend->set_root(g_web_root);
    }
    if (g_backend->set_visible) {
        g_backend->set_visible(0);
    }
    g_web_error[0] = '\0';
    lg_web_destroy_texture();
    return WEBUI_OK;
}

int webui_unload(void) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    int rc = g_backend->unload ? g_backend->unload() : WEBUI_OK;
    g_web.ready = 0;
    lg_web_set_focus(0);
    return rc;
}

int webui_close(void) {
    if (!g_web.initialized) {
        lg_web_destroy_texture();
        return WEBUI_OK;
    }

    if (g_backend && g_backend->shutdown) {
        g_backend->shutdown();
    }
    g_backend = NULL;
    lg_web_destroy_texture();
    lg_web_free_owned_config();
    memset(&g_web, 0, sizeof(g_web));
    g_web_error[0] = '\0';
    lg_web_bridge_reset();
    return WEBUI_OK;
}

int webui_is_ready(void) {
    if (!g_web.initialized || !g_backend) return 0;
    if (g_backend->ready) return g_backend->ready() ? 1 : 0;
    return g_web.ready ? 1 : 0;
}

const char *webui_last_error(void) {
    return g_web_error;
}

/* ------------------------------------------------------------------------- */
/* Content & root security                                                    */
/* ------------------------------------------------------------------------- */

int webui_set_root(const char *root_dir) {
    if (!root_dir || !root_dir[0]) {
        g_web_root[0] = '\0';
        if (g_backend && g_backend->set_root) g_backend->set_root(NULL);
        return WEBUI_OK;
    }
    char canonical[1024];
    if (!lg_web_canonical_path(root_dir, canonical, sizeof(canonical))) {
        lg_web_set_error("webui_set_root directory does not exist");
        return WEBUI_ERR_FILE_NOT_FOUND;
    }
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(canonical, &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
        lg_web_set_error("webui_set_root path is not a directory");
        return WEBUI_ERR_INVALID_ARG;
    }
    snprintf(g_web_root, sizeof(g_web_root), "%s", canonical);
    if (g_backend && g_backend->set_root) {
        g_backend->set_root(g_web_root);
    }
    return WEBUI_OK;
}

int webui_load(const char *path) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    if (!path || path[0] == '\0') return WEBUI_ERR_INVALID_ARG;

    if (lg_web_is_http_url(path)) {
        if (!g_web.config.allow_remote_urls) {
            lg_web_set_error("remote URLs are disabled; use webui_init_ex() with allow_remote_urls=1");
            return WEBUI_ERR_INVALID_ARG;
        }
        g_web.ready = 0;
        return g_backend->load(path);
    }

    if (lg_web_has_uri_scheme(path) && !lg_web_is_file_url(path)) {
        lg_web_set_error("unsupported or blocked URI scheme in webui_load()");
        return WEBUI_ERR_INVALID_ARG;
    }

    const char *fs_path = path;
    if (lg_web_is_file_url(path)) {
        fs_path = path + 7;
#if defined(_WIN32)
        if (fs_path[0] == '/' && fs_path[1] && fs_path[2] == ':') fs_path++;
#endif
    }

    char canonical[1024];
    if (!lg_web_canonical_path(fs_path, canonical, sizeof(canonical))) {
        char message[512];
        snprintf(message, sizeof(message), "HTML file not found: %s", path);
        lg_web_set_error(message);
        return WEBUI_ERR_FILE_NOT_FOUND;
    }

    SDL_PathInfo info;
    if (!SDL_GetPathInfo(canonical, &info) || info.type != SDL_PATHTYPE_FILE) {
        char message[512];
        snprintf(message, sizeof(message), "HTML file not found: %s", path);
        lg_web_set_error(message);
        return WEBUI_ERR_FILE_NOT_FOUND;
    }

    if (g_web_root[0] && !lg_web_path_within(canonical, g_web_root)) {
        lg_web_set_error("HTML file is outside webui_set_root() directory");
        return WEBUI_ERR_INVALID_ARG;
    }

    g_web.ready = 0;
    int rc;
    if (g_backend->backend_id == WEBUI_BACKEND_CEF) {
        char *url = lg_web_path_to_file_url(canonical);
        if (!url) {
            lg_web_set_error("could not build the file URL");
            return WEBUI_ERR_INVALID_ARG;
        }
        rc = g_backend->load(url);
        free(url);
    } else {
        rc = g_backend->load(canonical);
    }

    if (rc != WEBUI_OK && g_web_error[0] == '\0') {
        lg_web_set_error("the web engine rejected the URL");
    }
    return rc;
}

int webui_set_html(const char *html) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    if (!html) return WEBUI_ERR_INVALID_ARG;

    size_t len = strlen(html);
    if (len > LG_WEB_MAX_HTML_BYTES) {
        lg_web_set_error("HTML document is too large");
        return WEBUI_ERR_TOO_LARGE;
    }

    g_web.ready = 0;
    if (g_backend->backend_id != WEBUI_BACKEND_CEF) {
        return g_backend->set_html(html);
    }

    /* CEF backend receives a UTF-8 base64 data URL. */
    char *encoded = lg_web_base64((const unsigned char *)html, len);
    if (!encoded) return WEBUI_ERR_BUSY;

    const char *prefix = "data:text/html;charset=utf-8;base64,";
    size_t prefix_len = strlen(prefix);
    size_t encoded_len = strlen(encoded);
    char *url = (char *)malloc(prefix_len + encoded_len + 1);
    if (!url) {
        free(encoded);
        return WEBUI_ERR_BUSY;
    }
    memcpy(url, prefix, prefix_len);
    memcpy(url + prefix_len, encoded, encoded_len + 1);
    free(encoded);

    int rc = g_backend->set_html(url);
    free(url);
    return rc;
}

int webui_reload(void) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    return g_backend->reload ? g_backend->reload() : WEBUI_OK;
}

int webui_eval(const char *javascript) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    if (!javascript) return WEBUI_ERR_INVALID_ARG;
    return g_backend->eval ? g_backend->eval(javascript) : WEBUI_ERR_UNAVAILABLE;
}

/* ------------------------------------------------------------------------- */
/* Geometry & visibility                                                      */
/* ------------------------------------------------------------------------- */

int webui_show(void) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    g_web.visible = 1;
    if (g_backend->set_visible) g_backend->set_visible(1);
    return WEBUI_OK;
}

int webui_hide(void) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    g_web.visible = 0;
    lg_web_set_focus(0);
    if (g_backend->set_visible) g_backend->set_visible(0);
    return WEBUI_OK;
}

int webui_set_position(int x, int y) {
    if (!g_web.initialized) return WEBUI_ERR_NOT_INITIALIZED;
    g_web.x = x;
    g_web.y = y;
    return WEBUI_OK;
}

int webui_set_size(int width, int height) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    if (width <= 0 || height <= 0) return WEBUI_ERR_INVALID_ARG;
    g_web.width = width;
    g_web.height = height;
    if (g_backend->resize) g_backend->resize(width, height);
    return WEBUI_OK;
}

int webui_get_bounds(webui_rect *out_rect) {
    if (!g_web.initialized) return WEBUI_ERR_NOT_INITIALIZED;
    if (!out_rect) return WEBUI_ERR_INVALID_ARG;
    out_rect->x = g_web.x;
    out_rect->y = g_web.y;
    out_rect->w = g_web.width;
    out_rect->h = g_web.height;
    return WEBUI_OK;
}

int webui_is_visible(void) {
    return (g_web.initialized && g_web.visible) ? 1 : 0;
}

void webui_pump(void) {
    lg_web_pump();
}

/* ------------------------------------------------------------------------- */
/* JS <-> C bridge wrappers                                                   */
/* ------------------------------------------------------------------------- */

int webui_on_message(webui_message_cb callback, void *userdata) {
    return lg_web_bridge_set_message(callback, userdata);
}

int webui_bind(const char *method, webui_method_cb callback, void *userdata) {
    return lg_web_bridge_bind(method, callback, userdata);
}

int webui_unbind(const char *method) {
    return lg_web_bridge_unbind(method);
}

int webui_post(const char *event_name, const char *json_payload) {
    if (!g_web.initialized || !g_backend) return WEBUI_ERR_NOT_INITIALIZED;
    if (!lg_web_valid_method_name(event_name)) return WEBUI_ERR_INVALID_ARG;

    const char *payload = json_payload ? json_payload : "null";
    if (strlen(payload) > LG_WEB_MAX_MESSAGE_BYTES) {
        return WEBUI_ERR_TOO_LARGE;
    }

    if (g_backend->post_event) {
        return g_backend->post_event(event_name, payload);
    }

    char *quoted_name = lg_web_js_quote(event_name);
    char *quoted_payload = lg_web_js_quote(payload);
    if (!quoted_name || !quoted_payload) {
        free(quoted_name);
        free(quoted_payload);
        return WEBUI_ERR_BUSY;
    }

    size_t size = strlen(quoted_name) + strlen(quoted_payload) + 64;
    char *script = (char *)malloc(size);
    if (!script) {
        free(quoted_name);
        free(quoted_payload);
        return WEBUI_ERR_BUSY;
    }
    snprintf(script, size,
             "window.__libgraphEmit && window.__libgraphEmit(%s,%s);",
             quoted_name, quoted_payload);
    free(quoted_name);
    free(quoted_payload);

    int rc = g_backend->eval ? g_backend->eval(script) : WEBUI_ERR_UNAVAILABLE;
    free(script);
    return rc;
}

/* ------------------------------------------------------------------------- */
/* Input forwarding (from web_events.c -> active backend)                     */
/* ------------------------------------------------------------------------- */

void lg_web_backend_mouse_move(int x, int y, int leave, unsigned int modifiers) {
    if (g_backend && g_backend->mouse_move) {
        g_backend->mouse_move(x, y, leave, modifiers);
    }
}

void lg_web_backend_mouse_button(int x, int y, int button, int up,
                                 int click_count, unsigned int modifiers) {
    if (g_backend && g_backend->mouse_button) {
        g_backend->mouse_button(x, y, button, up, click_count, modifiers);
    }
}

void lg_web_backend_mouse_wheel(int x, int y, int dx, int dy,
                                unsigned int modifiers) {
    if (g_backend && g_backend->mouse_wheel) {
        g_backend->mouse_wheel(x, y, dx, dy, modifiers);
    }
}

void lg_web_backend_key(int down, int keycode, unsigned int modifiers,
                        unsigned int character) {
    if (g_backend && g_backend->key) {
        g_backend->key(down, keycode, modifiers, character);
    }
}

void lg_web_backend_text(const char *utf8) {
    if (g_backend && g_backend->text) {
        g_backend->text(utf8);
    }
}

/* ------------------------------------------------------------------------- */
/* Internal hooks called by core.c / events.c / backends                      */
/* ------------------------------------------------------------------------- */

void lg_web_notify_ready(int ready) {
    g_web.ready = ready ? 1 : 0;
}

void lg_web_notify_error(const char *message) {
    lg_web_set_error(message);
}

int lg_web_active(void) {
    return (g_web.initialized && g_backend) ? 1 : 0;
}

int lg_web_visible(void) {
    return (g_web.initialized && g_web.visible && g_backend &&
            g_backend->renders_overlay) ? 1 : 0;
}

int lg_web_focused(void) {
    return (g_web.initialized && g_web.visible && g_web.focused &&
            g_backend && g_backend->renders_overlay) ? 1 : 0;
}

void lg_web_set_focus(int focused) {
    int next = (g_web.initialized && g_web.visible && focused &&
                g_backend && g_backend->renders_overlay) ? 1 : 0;
    if (g_web.focused == next) return;
    g_web.focused = next;
    if (g_backend && g_backend->set_focus) {
        g_backend->set_focus(next);
    }
    if (lg_window) {
        if (next) SDL_StartTextInput(lg_window);
        else SDL_StopTextInput(lg_window);
    }
}

void lg_web_pump(void) {
    if (g_web.initialized && g_backend && g_backend->pump) {
        g_backend->pump();
    }
}

int lg_web_handle_event(const SDL_Event *event) {
    if (!g_web.initialized || !g_web.visible || !event ||
        !g_backend || !g_backend->renders_overlay) {
        return 0;
    }
    webui_rect bounds = { g_web.x, g_web.y, g_web.width, g_web.height };
    return lg_web_route_event(event, &bounds);
}

void lg_web_render_overlay(SDL_Renderer *renderer) {
    if (!g_web.initialized || !g_web.visible || !renderer ||
        !g_backend || !g_backend->renders_overlay ||
        !g_backend->frame || !g_backend->copy_frame) {
        return;
    }

    int frame_w = 0, frame_h = 0;
    unsigned int generation = 0;
    if (!g_backend->frame(&frame_w, &frame_h, &generation)) return;
    if (frame_w <= 0 || frame_h <= 0) return;

    if (!g_web_texture || g_web_texture_w != frame_w || g_web_texture_h != frame_h) {
        lg_web_destroy_texture();
        /*
         * CEF OSR delivers pixels in memory byte order B, G, R, A.
         * In SDL3, byte-order BGRA is SDL_PIXELFORMAT_BGRA32 (endian-safe;
         * equivalent to ARGB8888 on little-endian, NOT BGRA8888).
         */
        g_web_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_BGRA32,
                                          SDL_TEXTUREACCESS_STREAMING,
                                          frame_w, frame_h);
        if (!g_web_texture) return;
        g_web_texture_w = frame_w;
        g_web_texture_h = frame_h;
    }

    if (!g_web_texture_has_generation || g_web_texture_generation != generation) {
        void *pixels = NULL;
        int pitch = 0;
        if (SDL_LockTexture(g_web_texture, NULL, &pixels, &pitch)) {
            if (pixels) {
                g_backend->copy_frame(pixels, pitch, frame_w, frame_h);
            }
            SDL_UnlockTexture(g_web_texture);
            g_web_texture_generation = generation;
            g_web_texture_has_generation = 1;
        }
    }

    /* CEF OSR produces premultiplied alpha when transparent rendering is enabled. */
    SDL_SetTextureBlendMode(g_web_texture,
                            g_web.config.transparent
                                ? SDL_BLENDMODE_BLEND_PREMULTIPLIED
                                : SDL_BLENDMODE_NONE);

    SDL_FRect dst;
    dst.x = (float)g_web.x;
    dst.y = (float)g_web.y;
    dst.w = (float)(g_web.width > 0 ? g_web.width : frame_w);
    dst.h = (float)(g_web.height > 0 ? g_web.height : frame_h);
    SDL_RenderTexture(renderer, g_web_texture, NULL, &dst);
}

void lg_web_on_video_resize(int width, int height) {
    if (!g_web.initialized || width <= 0 || height <= 0) return;
    if (g_web.x >= width) g_web.x = 0;
    if (g_web.y >= height) g_web.y = 0;
}

void lg_web_shutdown(void) {
    webui_close();
}
