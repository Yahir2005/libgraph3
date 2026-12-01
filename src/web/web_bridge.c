#include "web_internal.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char name[LG_WEB_MAX_NAME + 1];
    webui_method_cb callback;
    void *userdata;
    int used;
} LGWebMethod;

static LGWebMethod g_methods[LG_WEB_MAX_METHODS];
static webui_message_cb g_message_cb = NULL;
static void *g_message_userdata = NULL;

void lg_web_bridge_reset(void) {
    memset(g_methods, 0, sizeof(g_methods));
    g_message_cb = NULL;
    g_message_userdata = NULL;
}

int lg_web_valid_method_name(const char *name) {
    if (!name || name[0] == '\0') return 0;
    size_t len = strlen(name);
    if (len > LG_WEB_MAX_NAME) return 0;
    if (strcmp(name, "__message") == 0) return 0;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (!(isalnum(c) || c == '_' || c == '-' || c == '.')) return 0;
    }
    return 1;
}

int lg_web_bridge_set_message(webui_message_cb callback, void *userdata) {
    g_message_cb = callback;
    g_message_userdata = userdata;
    return WEBUI_OK;
}

int lg_web_bridge_bind(const char *method, webui_method_cb callback, void *userdata) {
    if (!lg_web_valid_method_name(method) || !callback) return WEBUI_ERR_INVALID_ARG;
    for (int i = 0; i < LG_WEB_MAX_METHODS; ++i) {
        if (g_methods[i].used && strcmp(g_methods[i].name, method) == 0) {
            g_methods[i].callback = callback;
            g_methods[i].userdata = userdata;
            return WEBUI_OK;
        }
    }
    for (int i = 0; i < LG_WEB_MAX_METHODS; ++i) {
        if (!g_methods[i].used) {
            g_methods[i].used = 1;
            strncpy(g_methods[i].name, method, LG_WEB_MAX_NAME);
            g_methods[i].name[LG_WEB_MAX_NAME] = '\0';
            g_methods[i].callback = callback;
            g_methods[i].userdata = userdata;
            return WEBUI_OK;
        }
    }
    return WEBUI_ERR_BUSY;
}

int lg_web_bridge_unbind(const char *method) {
    if (!method) return WEBUI_ERR_INVALID_ARG;
    for (int i = 0; i < LG_WEB_MAX_METHODS; ++i) {
        if (g_methods[i].used && strcmp(g_methods[i].name, method) == 0) {
            memset(&g_methods[i], 0, sizeof(g_methods[i]));
            return WEBUI_OK;
        }
    }
    return WEBUI_OK;
}

int lg_web_bridge_has_method(const char *method) {
    if (!method) return 0;
    for (int i = 0; i < LG_WEB_MAX_METHODS; ++i) {
        if (g_methods[i].used && strcmp(g_methods[i].name, method) == 0) return 1;
    }
    return 0;
}

static char *lg_web_strdup(const char *text) {
    if (!text) return NULL;
    size_t len = strlen(text);
    char *out = (char *)malloc(len + 1);
    if (!out) return NULL;
    memcpy(out, text, len + 1);
    return out;
}

char *lg_web_bridge_dispatch(const char *method, const char *payload) {
    if (!method || !payload) return NULL;
    if (strlen(payload) > LG_WEB_MAX_MESSAGE_BYTES) {
        return lg_web_strdup("{\"ok\":false,\"error\":\"payload too large\"}");
    }

    if (strcmp(method, "__message") == 0) {
        if (g_message_cb) {
            g_message_cb(payload, g_message_userdata);
        }
        return lg_web_strdup("{\"ok\":true}");
    }

    for (int i = 0; i < LG_WEB_MAX_METHODS; ++i) {
        if (!g_methods[i].used || strcmp(g_methods[i].name, method) != 0) continue;
        const char *response = g_methods[i].callback(payload, g_methods[i].userdata);
        if (!response) return lg_web_strdup("null");
        if (strlen(response) > LG_WEB_MAX_RESPONSE_BYTES) {
            return lg_web_strdup("{\"ok\":false,\"error\":\"response too large\"}");
        }
        return lg_web_strdup(response);
    }

    char *quoted = lg_web_js_quote(method);
    size_t cap = (quoted ? strlen(quoted) : 4) + 64;
    char *error = (char *)malloc(cap);
    if (error) {
        snprintf(error, cap,
                 "{\"ok\":false,\"error\":\"method not registered\",\"method\":%s}",
                 quoted ? quoted : "null");
    }
    free(quoted);
    return error;
}

char *lg_web_js_quote(const char *text) {
    if (!text) return lg_web_strdup("null");
    size_t len = strlen(text);
    /* Worst case every byte becomes \u00XX (6 bytes) plus quotes/NUL. */
    size_t cap = len * 6 + 3;
    char *out = (char *)malloc(cap);
    if (!out) return NULL;

    size_t pos = 0;
    out[pos++] = '"';
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)text[i];
        switch (c) {
            case '"':  out[pos++] = '\\'; out[pos++] = '"';  break;
            case '\\': out[pos++] = '\\'; out[pos++] = '\\'; break;
            case '\b': out[pos++] = '\\'; out[pos++] = 'b';  break;
            case '\f': out[pos++] = '\\'; out[pos++] = 'f';  break;
            case '\n': out[pos++] = '\\'; out[pos++] = 'n';  break;
            case '\r': out[pos++] = '\\'; out[pos++] = 'r';  break;
            case '\t': out[pos++] = '\\'; out[pos++] = 't';  break;
            default:
                if (c < 0x20) {
                    snprintf(out + pos, cap - pos, "\\u%04x", c);
                    pos += 6;
                } else {
                    out[pos++] = (char)c;
                }
                break;
        }
        if (pos + 8 > cap) {
            char *grown = (char *)realloc(out, cap * 2);
            if (!grown) { free(out); return NULL; }
            out = grown;
            cap *= 2;
        }
    }
    out[pos++] = '"';
    out[pos] = '\0';
    return out;
}

/*
 * JavaScript bootstrap installed by the optional CEF render process on every
 * context. Provides the same `window.LibGraph` API as the built-in browser
 * backend.
 */
static const char *LG_WEB_JS_BOOTSTRAP =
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

const char *lg_web_js_bootstrap(void) {
    return LG_WEB_JS_BOOTSTRAP;
}
