/*
 * LibGraph3 WebUI — Option C Built-in Backend
 * -------------------------------------------
 * Lightweight, zero-dependency local loopback HTTP server + system browser.
 * Works out-of-the-box on Linux, macOS and Windows with the exact same
 * `window.LibGraph` JavaScript <-> C bridge as the optional CEF OSR plugin.
 */

#include "web_backend.h"
#include "web_internal.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <shellapi.h>
  #include <direct.h>
  typedef SOCKET lg_sock_t;
  #define LG_INVALID_SOCK INVALID_SOCKET
  #define lg_sock_close(s) closesocket(s)
  #define lg_sock_send(s, buf, len) send((s), (const char *)(buf), (int)(len), 0)
  #define lg_sock_recv(s, buf, len) recv((s), (char *)(buf), (int)(len), 0)
#else
  #include <arpa/inet.h>
  #include <errno.h>
  #include <fcntl.h>
  #include <limits.h>
  #include <netinet/in.h>
  #include <poll.h>
  #include <sys/socket.h>
  #include <sys/stat.h>
  #include <sys/types.h>
  #include <unistd.h>
  typedef int lg_sock_t;
  #define LG_INVALID_SOCK (-1)
  #define lg_sock_close(s) close(s)
  #if defined(MSG_NOSIGNAL)
    #define lg_sock_send(s, buf, len) send((s), (buf), (len), MSG_NOSIGNAL)
  #else
    #define lg_sock_send(s, buf, len) send((s), (buf), (len), 0)
  #endif
  #define lg_sock_recv(s, buf, len) recv((s), (buf), (len), 0)
#endif

#define LG_BR_WORKERS       4
#define LG_BR_QUEUE_CAP     32
#define LG_BR_EVENT_CAP     256
#define LG_BR_MAX_REQ_HDR   16384
#define LG_BR_MAX_BODY      (2u * 1024u * 1024u)
#define LG_BR_TOKEN_LEN     32

typedef enum {
    LG_BR_EVT_POST = 1,
    LG_BR_EVT_EVAL = 2,
    LG_BR_EVT_RELOAD = 3,
    LG_BR_EVT_UNLOAD = 4
} LGBrEventType;

typedef struct {
    uint64_t seq;
    LGBrEventType type;
    char *name;
    char *data;
} LGBrEvent;

typedef struct LGBrRpcCall {
    char *method;
    char *payload;
    char *response;
    int done;
    struct LGBrRpcCall *next;
} LGBrRpcCall;

typedef enum {
    LG_BR_CONTENT_NONE = 0,
    LG_BR_CONTENT_HTML = 1,
    LG_BR_CONTENT_FILE = 2,
    LG_BR_CONTENT_REMOTE = 3
} LGBrContentMode;

/* Host callbacks */
static const LGWebHostOps *g_host = NULL;

/* Server lifecycle */
static int g_initialized = 0;
static int g_running = 0;
static int g_visible = 0;
static int g_ready = 0;
static int g_ready_pending = 0;
static int g_browser_opened = 0;
static int g_no_open_browser = 0;
static int g_view_w = 800;
static int g_view_h = 600;
static uint16_t g_port = 0;
static lg_sock_t g_listen_sock = LG_INVALID_SOCK;
static char g_token[LG_BR_TOKEN_LEN + 1] = "";
static char g_url[256] = "";

/* Threads & client queue */
static SDL_Thread *g_accept_thread = NULL;
static SDL_Thread *g_workers[LG_BR_WORKERS] = {0};
static SDL_Mutex *g_conn_mutex = NULL;
static SDL_Condition *g_conn_cond = NULL;
static lg_sock_t g_conn_queue[LG_BR_QUEUE_CAP];
static int g_conn_head = 0;
static int g_conn_tail = 0;
static int g_conn_count = 0;

/* Document state */
static SDL_Mutex *g_state_mutex = NULL;
static LGBrContentMode g_content_mode = LG_BR_CONTENT_NONE;
static char *g_html_doc = NULL;
static size_t g_html_len = 0;
static char g_doc_file[1024] = "";
static char g_doc_dir[1024] = "";
static char g_root_dir[1024] = "";
static char g_remote_url[2048] = "";

/* Event ring buffer (C -> JS) */
static SDL_Mutex *g_evt_mutex = NULL;
static SDL_Condition *g_evt_cond = NULL;
static LGBrEvent g_events[LG_BR_EVENT_CAP];
static uint64_t g_evt_seq = 0;

/* RPC queue (HTTP worker -> Main SDL3 thread) */
static SDL_Mutex *g_rpc_mutex = NULL;
static SDL_Condition *g_rpc_cond = NULL;
static LGBrRpcCall *g_rpc_head = NULL;
static LGBrRpcCall *g_rpc_tail = NULL;

/* ------------------------------------------------------------------------- */
/* String / path / encoding helpers                                           */
/* ------------------------------------------------------------------------- */

static char *br_strdup(const char *s) {
    if (!s) return NULL;
    size_t n = strlen(s);
    char *out = (char *)malloc(n + 1);
    if (!out) return NULL;
    memcpy(out, s, n + 1);
    return out;
}

static int br_strncasecmp(const char *a, const char *b, size_t n) {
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

static int br_strcasecmp(const char *a, const char *b) {
    while (*a && *b) {
        int da = tolower((unsigned char)*a);
        int db = tolower((unsigned char)*b);
        if (da != db) return da - db;
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static const char *br_strcasestr(const char *haystack, const char *needle) {
    if (!haystack || !needle || !needle[0]) return haystack;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; ++p) {
        if (br_strncasecmp(p, needle, nlen) == 0) return p;
    }
    return NULL;
}

static void br_generate_token(char out[LG_BR_TOKEN_LEN + 1]) {
    static const char hex[] = "0123456789abcdef";
    unsigned char raw[LG_BR_TOKEN_LEN / 2];
    int filled = 0;

#if !defined(_WIN32)
    FILE *ur = fopen("/dev/urandom", "rb");
    if (ur) {
        if (fread(raw, 1, sizeof(raw), ur) == sizeof(raw)) {
            filled = 1;
        }
        fclose(ur);
    }
#endif
    if (!filled) {
        uint64_t seed = (uint64_t)SDL_GetTicksNS() ^
                        ((uint64_t)(uintptr_t)&raw << 13) ^
                        (uint64_t)time(NULL);
        for (size_t i = 0; i < sizeof(raw); ++i) {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            raw[i] = (unsigned char)(seed >> 56);
        }
    }
    for (size_t i = 0; i < sizeof(raw); ++i) {
        out[i * 2]     = hex[(raw[i] >> 4) & 0x0F];
        out[i * 2 + 1] = hex[raw[i] & 0x0F];
    }
    out[LG_BR_TOKEN_LEN] = '\0';
}

static int br_canonical_path(const char *in, char *out, size_t out_size) {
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

static int br_path_within_dir(const char *path, const char *dir) {
    if (!dir || !dir[0]) return 1;
    if (!path || !path[0]) return 0;
    size_t dlen = strlen(dir);
    while (dlen > 1 && dir[dlen - 1] == '/') dlen--;
#if defined(_WIN32)
    if (br_strncasecmp(path, dir, dlen) != 0) return 0;
#else
    if (strncmp(path, dir, dlen) != 0) return 0;
#endif
    return (path[dlen] == '\0' || path[dlen] == '/');
}

static int br_hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static int br_url_decode(const char *src, char *dst, size_t dst_size) {
    if (!src || !dst || dst_size == 0) return 0;
    size_t pos = 0;
    for (size_t i = 0; src[i] != '\0'; ++i) {
        char c = src[i];
        if (c == '%') {
            int hi = br_hex_val(src[i + 1]);
            int lo = (hi >= 0) ? br_hex_val(src[i + 2]) : -1;
            if (hi < 0 || lo < 0) return 0;
            unsigned char decoded = (unsigned char)((hi << 4) | lo);
            if (decoded == 0) return 0; /* Reject NUL smuggling */
            c = (char)decoded;
            i += 2;
        }
        if (pos + 1 >= dst_size) return 0;
        dst[pos++] = c;
    }
    dst[pos] = '\0';
    return 1;
}

static const char *br_mime_type(const char *path) {
    const char *dot = strrchr(path, '.');
    if (!dot) return "application/octet-stream";
    if (br_strcasecmp(dot, ".html") == 0 || br_strcasecmp(dot, ".htm") == 0)
        return "text/html; charset=utf-8";
    if (br_strcasecmp(dot, ".css") == 0)  return "text/css; charset=utf-8";
    if (br_strcasecmp(dot, ".js") == 0 || br_strcasecmp(dot, ".mjs") == 0)
        return "application/javascript; charset=utf-8";
    if (br_strcasecmp(dot, ".json") == 0) return "application/json; charset=utf-8";
    if (br_strcasecmp(dot, ".svg") == 0)  return "image/svg+xml";
    if (br_strcasecmp(dot, ".png") == 0)  return "image/png";
    if (br_strcasecmp(dot, ".jpg") == 0 || br_strcasecmp(dot, ".jpeg") == 0)
        return "image/jpeg";
    if (br_strcasecmp(dot, ".gif") == 0)  return "image/gif";
    if (br_strcasecmp(dot, ".webp") == 0) return "image/webp";
    if (br_strcasecmp(dot, ".ico") == 0)  return "image/x-icon";
    if (br_strcasecmp(dot, ".woff2") == 0) return "font/woff2";
    if (br_strcasecmp(dot, ".woff") == 0) return "font/woff";
    if (br_strcasecmp(dot, ".ttf") == 0)  return "font/ttf";
    if (br_strcasecmp(dot, ".wasm") == 0) return "application/wasm";
    if (br_strcasecmp(dot, ".txt") == 0)  return "text/plain; charset=utf-8";
    if (br_strcasecmp(dot, ".xml") == 0)  return "application/xml; charset=utf-8";
    return "application/octet-stream";
}

static char *br_read_entire_file(const char *path, size_t *out_len) {
    *out_len = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long sz = ftell(f);
    if (sz < 0 || (size_t)sz > LG_WEB_MAX_HTML_BYTES) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';
    *out_len = rd;
    return buf;
}

static char *br_inject_bootstrap(const char *html, size_t len, size_t *out_len) {
    static const char tag[] = "<script src=\"/__lg/bootstrap.js\"></script>";
    size_t tag_len = sizeof(tag) - 1;
    char *out = (char *)malloc(len + tag_len + 2);
    if (!out) return NULL;

    /* Avoid double-injection if user already included it. */
    if (br_strcasestr(html, "/__lg/bootstrap.js") != NULL) {
        memcpy(out, html, len + 1);
        *out_len = len;
        return out;
    }

    size_t insert_at = 0;
    const char *head = br_strcasestr(html, "<head");
    if (head) {
        const char *gt = strchr(head, '>');
        if (gt) insert_at = (size_t)(gt - html) + 1;
    } else {
        const char *html_tag = br_strcasestr(html, "<html");
        if (html_tag) {
            const char *gt = strchr(html_tag, '>');
            if (gt) insert_at = (size_t)(gt - html) + 1;
        }
    }

    memcpy(out, html, insert_at);
    memcpy(out + insert_at, tag, tag_len);
    memcpy(out + insert_at + tag_len, html + insert_at, len - insert_at);
    *out_len = len + tag_len;
    out[*out_len] = '\0';
    return out;
}

/* ------------------------------------------------------------------------- */
/* Event queue (C -> JS)                                                      */
/* ------------------------------------------------------------------------- */

static void br_push_event(LGBrEventType type, const char *name, const char *data) {
    if (!g_evt_mutex) return;
    SDL_LockMutex(g_evt_mutex);
    uint64_t seq = ++g_evt_seq;
    size_t idx = (size_t)(seq % LG_BR_EVENT_CAP);
    free(g_events[idx].name);
    free(g_events[idx].data);
    g_events[idx].seq = seq;
    g_events[idx].type = type;
    g_events[idx].name = name ? br_strdup(name) : NULL;
    g_events[idx].data = data ? br_strdup(data) : NULL;
    SDL_BroadcastCondition(g_evt_cond);
    SDL_UnlockMutex(g_evt_mutex);
}

static void br_clear_events(void) {
    if (!g_evt_mutex) return;
    SDL_LockMutex(g_evt_mutex);
    for (int i = 0; i < LG_BR_EVENT_CAP; ++i) {
        free(g_events[i].name);
        free(g_events[i].data);
        g_events[i].name = NULL;
        g_events[i].data = NULL;
        g_events[i].seq = 0;
        g_events[i].type = 0;
    }
    SDL_UnlockMutex(g_evt_mutex);
}

/* ------------------------------------------------------------------------- */
/* Browser bootstrap JavaScript                                               */
/* ------------------------------------------------------------------------- */

static char *br_build_bootstrap_js(void) {
    static const char tmpl[] =
        "(function(){\n"
        "  if (window.LibGraph) return;\n"
        "  var TOKEN = '%s';\n"
        "  var seq = 0;\n"
        "  var running = true;\n"
        "  function callNative(name, payload, callback) {\n"
        "    var body = '';\n"
        "    if (payload !== undefined && payload !== null) {\n"
        "      body = (typeof payload === 'string') ? payload : JSON.stringify(payload);\n"
        "    }\n"
        "    var p = fetch('/__lg/call', {\n"
        "      method: 'POST',\n"
        "      headers: {\n"
        "        'Content-Type': 'text/plain; charset=utf-8',\n"
        "        'X-LG-Token': TOKEN,\n"
        "        'X-LG-Method': String(name)\n"
        "      },\n"
        "      body: body\n"
        "    }).then(function(res){\n"
        "      return res.text();\n"
        "    }).then(function(raw){\n"
        "      var data = raw;\n"
        "      try { data = JSON.parse(raw); } catch (e) {}\n"
        "      if (typeof callback === 'function') {\n"
        "        try { callback(data); } catch (e) {}\n"
        "      }\n"
        "      return data;\n"
        "    }).catch(function(err){\n"
        "      if (typeof callback === 'function') {\n"
        "        try { callback({ ok: false, error: String(err) }); } catch (e) {}\n"
        "      }\n"
        "      return null;\n"
        "    });\n"
        "    return p;\n"
        "  }\n"
        "  window.LibGraph = {\n"
        "    version: '0.2.0',\n"
        "    backend: 'browser',\n"
        "    message: function(text) { return callNative('__message', String(text), null); },\n"
        "    invoke: function(name, payload, callback) { return callNative(String(name), payload, callback); },\n"
        "    on: function(name, callback) {\n"
        "      if (typeof callback !== 'function') return;\n"
        "      window.addEventListener('libgraph:' + String(name), function(event) {\n"
        "        try { callback(event.detail); } catch (e) {}\n"
        "      });\n"
        "    }\n"
        "  };\n"
        "  window.__libgraphEmit = function(name, raw) {\n"
        "    var data = raw;\n"
        "    try { data = JSON.parse(raw); } catch (e) {}\n"
        "    try {\n"
        "      window.dispatchEvent(new CustomEvent('libgraph:' + String(name), { detail: data }));\n"
        "    } catch (e) {}\n"
        "  };\n"
        "  function pollEvents() {\n"
        "    if (!running) return;\n"
        "    fetch('/__lg/events?since=' + seq, {\n"
        "      headers: { 'X-LG-Token': TOKEN },\n"
        "      cache: 'no-store'\n"
        "    }).then(function(res){\n"
        "      if (res.status === 410) { running = false; return null; }\n"
        "      if (!res.ok) throw new Error('HTTP ' + res.status);\n"
        "      return res.json();\n"
        "    }).then(function(pkg){\n"
        "      if (!pkg) return;\n"
        "      if (typeof pkg.seq === 'number' && pkg.seq > seq) seq = pkg.seq;\n"
        "      if (Array.isArray(pkg.events)) {\n"
        "        for (var i = 0; i < pkg.events.length; ++i) {\n"
        "          var ev = pkg.events[i];\n"
        "          if (ev.type === 'post') {\n"
        "            window.__libgraphEmit(ev.name, ev.data);\n"
        "          } else if (ev.type === 'eval') {\n"
        "            try { (0, eval)(ev.data); } catch (e) { console.error('[LibGraph eval]', e); }\n"
        "          } else if (ev.type === 'reload') {\n"
        "            window.location.reload();\n"
        "            return;\n"
        "          } else if (ev.type === 'unload') {\n"
        "            document.open(); document.write(''); document.close();\n"
        "          }\n"
        "        }\n"
        "      }\n"
        "      setTimeout(pollEvents, 0);\n"
        "    }).catch(function(){\n"
        "      if (running) setTimeout(pollEvents, 300);\n"
        "    });\n"
        "  }\n"
        "  function notifyReady() {\n"
        "    fetch('/__lg/ready', {\n"
        "      method: 'POST',\n"
        "      headers: { 'X-LG-Token': TOKEN }\n"
        "    }).catch(function(){});\n"
        "  }\n"
        "  if (document.readyState === 'loading') {\n"
        "    document.addEventListener('DOMContentLoaded', notifyReady);\n"
        "  } else {\n"
        "    notifyReady();\n"
        "  }\n"
        "  pollEvents();\n"
        "})();\n";

    size_t cap = sizeof(tmpl) + LG_BR_TOKEN_LEN + 16;
    char *out = (char *)malloc(cap);
    if (!out) return NULL;
    snprintf(out, cap, tmpl, g_token);
    return out;
}

/* ------------------------------------------------------------------------- */
/* HTTP I/O helpers                                                           */
/* ------------------------------------------------------------------------- */

static int br_send_all(lg_sock_t sock, const void *data, size_t len) {
    const unsigned char *p = (const unsigned char *)data;
    size_t sent = 0;
    while (sent < len) {
        int n = (int)lg_sock_send(sock, p + sent, len - sent);
        if (n <= 0) return 0;
        sent += (size_t)n;
    }
    return 1;
}

static void br_send_response(lg_sock_t sock, int status, const char *status_text,
                             const char *content_type, const void *body,
                             size_t body_len) {
    char header[512];
    int hlen = snprintf(
        header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Cache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "Connection: close\r\n"
        "\r\n",
        status, status_text, content_type, body_len);
    if (hlen > 0) {
        br_send_all(sock, header, (size_t)hlen);
        if (body && body_len > 0) {
            br_send_all(sock, body, body_len);
        }
    }
}

static int br_find_header(const char *headers, const char *name,
                          char *out, size_t out_size) {
    size_t nlen = strlen(name);
    const char *line = headers;
    while (line && *line) {
        const char *eol = strstr(line, "\r\n");
        size_t llen = eol ? (size_t)(eol - line) : strlen(line);
        if (llen > nlen + 1 &&
            br_strncasecmp(line, name, nlen) == 0 &&
            line[nlen] == ':') {
            const char *val = line + nlen + 1;
            while (*val == ' ' || *val == '\t') val++;
            size_t vlen = (size_t)(line + llen - val);
            while (vlen > 0 && (val[vlen - 1] == ' ' || val[vlen - 1] == '\t')) {
                vlen--;
            }
            if (vlen >= out_size) vlen = out_size - 1;
            memcpy(out, val, vlen);
            out[vlen] = '\0';
            return 1;
        }
        if (!eol) break;
        line = eol + 2;
    }
    if (out && out_size > 0) out[0] = '\0';
    return 0;
}

static int br_validate_token(const char *headers) {
    char tok[128];
    if (!br_find_header(headers, "X-LG-Token", tok, sizeof(tok))) return 0;
    return strcmp(tok, g_token) == 0;
}

static void br_append_str(char **buf, size_t *len, size_t *cap, const char *s) {
    if (!s) return;
    size_t slen = strlen(s);
    if (*len + slen + 1 > *cap) {
        size_t next = (*cap == 0) ? 512 : (*cap * 2);
        while (next < *len + slen + 1) next *= 2;
        char *grown = (char *)realloc(*buf, next);
        if (!grown) return;
        *buf = grown;
        *cap = next;
    }
    memcpy(*buf + *len, s, slen);
    *len += slen;
    (*buf)[*len] = '\0';
}

static void br_handle_events(lg_sock_t sock, const char *query, const char *headers) {
    if (!br_validate_token(headers)) {
        br_send_response(sock, 403, "Forbidden", "application/json",
                         "{\"error\":\"invalid token\"}", 25);
        return;
    }

    uint64_t since = 0;
    if (query) {
        const char *p = strstr(query, "since=");
        if (p) since = strtoull(p + 6, NULL, 10);
    }

    SDL_LockMutex(g_evt_mutex);
    if (g_running && g_evt_seq <= since) {
        SDL_WaitConditionTimeout(g_evt_cond, g_evt_mutex, 200);
    }
    if (!g_running) {
        SDL_UnlockMutex(g_evt_mutex);
        br_send_response(sock, 410, "Gone", "application/json", "{}", 2);
        return;
    }

    uint64_t latest = g_evt_seq;
    char *json = NULL;
    size_t jlen = 0, jcap = 0;
    char head[64];
    snprintf(head, sizeof(head), "{\"seq\":%llu,\"events\":[",
             (unsigned long long)latest);
    br_append_str(&json, &jlen, &jcap, head);

    int first = 1;
    uint64_t start = since + 1;
    if (latest >= LG_BR_EVENT_CAP && start <= latest - LG_BR_EVENT_CAP) {
        start = latest - LG_BR_EVENT_CAP + 1;
    }
    for (uint64_t s = start; s <= latest; ++s) {
        LGBrEvent *ev = &g_events[s % LG_BR_EVENT_CAP];
        if (ev->seq != s) continue;
        if (!first) br_append_str(&json, &jlen, &jcap, ",");
        first = 0;

        const char *tname = "post";
        if (ev->type == LG_BR_EVT_EVAL) tname = "eval";
        else if (ev->type == LG_BR_EVT_RELOAD) tname = "reload";
        else if (ev->type == LG_BR_EVT_UNLOAD) tname = "unload";

        char *qname = g_host && g_host->js_quote
                          ? g_host->js_quote(ev->name ? ev->name : "")
                          : br_strdup("\"\"");
        char *qdata = g_host && g_host->js_quote
                          ? g_host->js_quote(ev->data ? ev->data : "")
                          : br_strdup("\"\"");

        br_append_str(&json, &jlen, &jcap, "{\"type\":\"");
        br_append_str(&json, &jlen, &jcap, tname);
        br_append_str(&json, &jlen, &jcap, "\",\"name\":");
        br_append_str(&json, &jlen, &jcap, qname ? qname : "\"\"");
        br_append_str(&json, &jlen, &jcap, ",\"data\":");
        br_append_str(&json, &jlen, &jcap, qdata ? qdata : "\"\"");
        br_append_str(&json, &jlen, &jcap, "}");

        if (g_host && g_host->free_str) {
            g_host->free_str(qname);
            g_host->free_str(qdata);
        } else {
            free(qname);
            free(qdata);
        }
    }
    SDL_UnlockMutex(g_evt_mutex);

    br_append_str(&json, &jlen, &jcap, "]}");
    if (json) {
        br_send_response(sock, 200, "OK", "application/json; charset=utf-8",
                         json, jlen);
        free(json);
    } else {
        br_send_response(sock, 500, "Internal Server Error", "text/plain",
                         "oom", 3);
    }
}

static void br_handle_call(lg_sock_t sock, const char *headers,
                           const char *body, size_t body_len) {
    if (!br_validate_token(headers)) {
        br_send_response(sock, 403, "Forbidden", "application/json",
                         "{\"ok\":false,\"error\":\"invalid token\"}", 37);
        return;
    }

    char method[128];
    if (!br_find_header(headers, "X-LG-Method", method, sizeof(method)) ||
        !method[0]) {
        br_send_response(sock, 400, "Bad Request", "application/json",
                         "{\"ok\":false,\"error\":\"missing method\"}", 38);
        return;
    }

    LGBrRpcCall call;
    memset(&call, 0, sizeof(call));
    call.method = br_strdup(method);
    call.payload = (char *)malloc(body_len + 1);
    if (!call.method || !call.payload) {
        free(call.method);
        free(call.payload);
        br_send_response(sock, 500, "Internal Server Error", "application/json",
                         "{\"ok\":false,\"error\":\"oom\"}", 25);
        return;
    }
    if (body && body_len > 0) memcpy(call.payload, body, body_len);
    call.payload[body_len] = '\0';

    /* Enqueue for main-thread execution inside lg_web_pump(). */
    SDL_LockMutex(g_rpc_mutex);
    if (!g_running) {
        SDL_UnlockMutex(g_rpc_mutex);
        free(call.method);
        free(call.payload);
        br_send_response(sock, 503, "Service Unavailable", "application/json",
                         "{\"ok\":false,\"error\":\"shutting down\"}", 37);
        return;
    }
    if (g_rpc_tail) g_rpc_tail->next = &call;
    else g_rpc_head = &call;
    g_rpc_tail = &call;

    Uint64 deadline = SDL_GetTicks() + 10000;
    while (!call.done && g_running && SDL_GetTicks() < deadline) {
        SDL_WaitConditionTimeout(g_rpc_cond, g_rpc_mutex, 50);
    }
    int completed = call.done;
    if (!completed) {
        /* Unlink on timeout / shutdown before returning so main thread won't touch stack! */
        LGBrRpcCall **pp = &g_rpc_head;
        LGBrRpcCall *prev = NULL;
        while (*pp) {
            if (*pp == &call) {
                *pp = call.next;
                if (g_rpc_tail == &call) g_rpc_tail = prev;
                break;
            }
            prev = *pp;
            pp = &(*pp)->next;
        }
    }
    SDL_UnlockMutex(g_rpc_mutex);

    if (completed) {
        const char *resp = call.response ? call.response : "null";
        br_send_response(sock, 200, "OK", "application/json; charset=utf-8",
                         resp, strlen(resp));
    } else {
        const char *err = "{\"ok\":false,\"error\":\"main thread timeout\"}";
        br_send_response(sock, 504, "Gateway Timeout", "application/json",
                         err, strlen(err));
    }

    if (call.response) {
        if (g_host && g_host->free_str) g_host->free_str(call.response);
        else free(call.response);
    }
    free(call.method);
    free(call.payload);
}

static void br_handle_root_document(lg_sock_t sock) {
    SDL_LockMutex(g_state_mutex);
    LGBrContentMode mode = g_content_mode;
    char *html_copy = NULL;
    size_t html_len = 0;
    char file_path[1024] = "";

    if (mode == LG_BR_CONTENT_HTML && g_html_doc) {
        html_copy = (char *)malloc(g_html_len + 1);
        if (html_copy) {
            memcpy(html_copy, g_html_doc, g_html_len + 1);
            html_len = g_html_len;
        }
    } else if (mode == LG_BR_CONTENT_FILE && g_doc_file[0]) {
        snprintf(file_path, sizeof(file_path), "%s", g_doc_file);
    }
    SDL_UnlockMutex(g_state_mutex);

    if (mode == LG_BR_CONTENT_FILE && file_path[0]) {
        html_copy = br_read_entire_file(file_path, &html_len);
    }

    if (!html_copy) {
        static const char blank[] =
            "<!doctype html><html><head><meta charset=\"utf-8\">"
            "<title>LibGraph3 WebUI</title></head><body></body></html>";
        html_copy = br_strdup(blank);
        html_len = sizeof(blank) - 1;
    }

    size_t injected_len = 0;
    char *injected = html_copy ? br_inject_bootstrap(html_copy, html_len, &injected_len) : NULL;
    free(html_copy);

    if (injected) {
        br_send_response(sock, 200, "OK", "text/html; charset=utf-8",
                         injected, injected_len);
        free(injected);
    } else {
        br_send_response(sock, 500, "Internal Server Error", "text/plain",
                         "oom", 3);
    }
}

static void br_handle_static_asset(lg_sock_t sock, const char *req_path) {
    char decoded[1024];
    if (!br_url_decode(req_path, decoded, sizeof(decoded))) {
        br_send_response(sock, 400, "Bad Request", "text/plain", "bad path", 8);
        return;
    }
    if (strstr(decoded, "..") != NULL || strchr(decoded, '\\') != NULL) {
        br_send_response(sock, 403, "Forbidden", "text/plain", "forbidden", 9);
        return;
    }

    const char *rel = decoded;
    while (*rel == '/') rel++;

    char base_dir[1024] = "";
    char root_dir[1024] = "";
    SDL_LockMutex(g_state_mutex);
    if (g_content_mode == LG_BR_CONTENT_FILE && g_doc_dir[0]) {
        snprintf(base_dir, sizeof(base_dir), "%s", g_doc_dir);
    }
    if (g_root_dir[0]) {
        snprintf(root_dir, sizeof(root_dir), "%s", g_root_dir);
    }
    SDL_UnlockMutex(g_state_mutex);

    if (!base_dir[0]) {
        br_send_response(sock, 404, "Not Found", "text/plain", "not found", 9);
        return;
    }

    char joined[2100];
    snprintf(joined, sizeof(joined), "%s/%s", base_dir, rel);

    char canonical[2100];
    if (!br_canonical_path(joined, canonical, sizeof(canonical))) {
        br_send_response(sock, 404, "Not Found", "text/plain", "not found", 9);
        return;
    }

    if (!br_path_within_dir(canonical, base_dir) ||
        (root_dir[0] && !br_path_within_dir(canonical, root_dir))) {
        br_send_response(sock, 403, "Forbidden", "text/plain", "forbidden", 9);
        return;
    }

    SDL_PathInfo info;
    if (!SDL_GetPathInfo(canonical, &info) || info.type != SDL_PATHTYPE_FILE) {
        br_send_response(sock, 404, "Not Found", "text/plain", "not found", 9);
        return;
    }

    size_t len = 0;
    char *data = br_read_entire_file(canonical, &len);
    if (!data) {
        br_send_response(sock, 404, "Not Found", "text/plain", "not found", 9);
        return;
    }

    br_send_response(sock, 200, "OK", br_mime_type(canonical), data, len);
    free(data);
}

static void br_handle_client(lg_sock_t sock) {
#if defined(SO_NOSIGPIPE)
    int one = 1;
    setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
#if defined(_WIN32)
    DWORD tv = 5000;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tv, sizeof(tv));
#else
    struct timeval tv;
    tv.tv_sec = 5;
    tv.tv_usec = 0;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif

    char hdr_buf[LG_BR_MAX_REQ_HDR + 1];
    size_t total = 0;
    char *hdr_end = NULL;

    while (total < LG_BR_MAX_REQ_HDR) {
        int n = (int)lg_sock_recv(sock, hdr_buf + total, LG_BR_MAX_REQ_HDR - total);
        if (n <= 0) break;
        total += (size_t)n;
        hdr_buf[total] = '\0';
        hdr_end = strstr(hdr_buf, "\r\n\r\n");
        if (hdr_end) break;
    }
    if (!hdr_end) {
        lg_sock_close(sock);
        return;
    }

    size_t hdr_bytes = (size_t)(hdr_end - hdr_buf) + 4;
    *hdr_end = '\0';

    /* Parse request line: METHOD TARGET HTTP/1.x */
    char method[16] = "";
    char target[1024] = "";
    if (sscanf(hdr_buf, "%15s %1023s", method, target) != 2) {
        br_send_response(sock, 400, "Bad Request", "text/plain", "bad request", 11);
        lg_sock_close(sock);
        return;
    }

    const char *headers = strstr(hdr_buf, "\r\n");
    headers = headers ? headers + 2 : "";

    /* Parse Content-Length and read remaining body if any. */
    size_t content_length = 0;
    char cl_str[32];
    if (br_find_header(headers, "Content-Length", cl_str, sizeof(cl_str))) {
        unsigned long cl = strtoul(cl_str, NULL, 10);
        if (cl > LG_BR_MAX_BODY) {
            br_send_response(sock, 413, "Payload Too Large", "text/plain",
                             "too large", 9);
            lg_sock_close(sock);
            return;
        }
        content_length = (size_t)cl;
    }

    char *body = NULL;
    if (content_length > 0) {
        body = (char *)malloc(content_length + 1);
        if (!body) {
            br_send_response(sock, 500, "Internal Server Error", "text/plain",
                             "oom", 3);
            lg_sock_close(sock);
            return;
        }
        size_t already = total - hdr_bytes;
        if (already > content_length) already = content_length;
        if (already > 0) memcpy(body, hdr_buf + hdr_bytes, already);
        size_t got = already;
        while (got < content_length) {
            int n = (int)lg_sock_recv(sock, body + got, content_length - got);
            if (n <= 0) break;
            got += (size_t)n;
        }
        body[got] = '\0';
        content_length = got;
    }

    /* Split path and query string */
    char path[1024];
    const char *query = strchr(target, '?');
    if (query) {
        size_t plen = (size_t)(query - target);
        if (plen >= sizeof(path)) plen = sizeof(path) - 1;
        memcpy(path, target, plen);
        path[plen] = '\0';
        query++;
    } else {
        snprintf(path, sizeof(path), "%s", target);
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/__lg/bootstrap.js") == 0) {
        char *js = br_build_bootstrap_js();
        if (js) {
            br_send_response(sock, 200, "OK",
                             "application/javascript; charset=utf-8",
                             js, strlen(js));
            free(js);
        } else {
            br_send_response(sock, 500, "Internal Server Error", "text/plain",
                             "oom", 3);
        }
    } else if (strcmp(method, "GET") == 0 && strcmp(path, "/__lg/events") == 0) {
        br_handle_events(sock, query, headers);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/__lg/call") == 0) {
        br_handle_call(sock, headers, body, content_length);
    } else if (strcmp(method, "POST") == 0 && strcmp(path, "/__lg/ready") == 0) {
        if (br_validate_token(headers)) {
            SDL_LockMutex(g_state_mutex);
            g_ready = 1;
            g_ready_pending = 1;
            SDL_UnlockMutex(g_state_mutex);
            br_send_response(sock, 200, "OK", "application/json",
                             "{\"ok\":true}", 11);
        } else {
            br_send_response(sock, 403, "Forbidden", "application/json",
                             "{\"ok\":false}", 12);
        }
    } else if (strcmp(method, "GET") == 0 &&
               (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0)) {
        br_handle_root_document(sock);
    } else if (strcmp(method, "GET") == 0) {
        br_handle_static_asset(sock, path);
    } else {
        br_send_response(sock, 405, "Method Not Allowed", "text/plain",
                         "method not allowed", 18);
    }

    free(body);
    lg_sock_close(sock);
}

/* ------------------------------------------------------------------------- */
/* Server threads                                                             */
/* ------------------------------------------------------------------------- */

static int br_worker_main(void *arg) {
    (void)arg;
    for (;;) {
        SDL_LockMutex(g_conn_mutex);
        while (g_running && g_conn_count == 0) {
            SDL_WaitConditionTimeout(g_conn_cond, g_conn_mutex, 100);
        }
        if (!g_running && g_conn_count == 0) {
            SDL_UnlockMutex(g_conn_mutex);
            break;
        }
        lg_sock_t sock = g_conn_queue[g_conn_head];
        g_conn_head = (g_conn_head + 1) % LG_BR_QUEUE_CAP;
        g_conn_count--;
        SDL_UnlockMutex(g_conn_mutex);

        br_handle_client(sock);
    }
    return 0;
}

static int br_accept_main(void *arg) {
    (void)arg;
    while (g_running) {
#if defined(_WIN32)
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(g_listen_sock, &rfds);
        struct timeval tv = { 0, 50000 };
        int r = select(0, &rfds, NULL, NULL, &tv);
        if (r <= 0) continue;
#else
        struct pollfd pfd;
        pfd.fd = g_listen_sock;
        pfd.events = POLLIN;
        pfd.revents = 0;
        int r = poll(&pfd, 1, 50);
        if (r <= 0 || !(pfd.revents & POLLIN)) continue;
#endif
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        lg_sock_t client = accept(g_listen_sock, (struct sockaddr *)&peer, &peer_len);
        if (client == LG_INVALID_SOCK) continue;

        SDL_LockMutex(g_conn_mutex);
        if (g_running && g_conn_count < LG_BR_QUEUE_CAP) {
            g_conn_queue[g_conn_tail] = client;
            g_conn_tail = (g_conn_tail + 1) % LG_BR_QUEUE_CAP;
            g_conn_count++;
            SDL_SignalCondition(g_conn_cond);
            SDL_UnlockMutex(g_conn_mutex);
        } else {
            SDL_UnlockMutex(g_conn_mutex);
            lg_sock_close(client);
        }
    }
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Cross-platform browser launcher                                            */
/* ------------------------------------------------------------------------- */

#if !defined(_WIN32) && !defined(__APPLE__)
static int br_find_in_path(const char *cmd, char *out, size_t out_size) {
    const char *path_env = getenv("PATH");
    if (!path_env) return 0;
    const char *p = path_env;
    while (*p) {
        const char *colon = strchr(p, ':');
        size_t dlen = colon ? (size_t)(colon - p) : strlen(p);
        if (dlen > 0 && dlen + strlen(cmd) + 2 < out_size) {
            memcpy(out, p, dlen);
            out[dlen] = '/';
            snprintf(out + dlen + 1, out_size - dlen - 1, "%s", cmd);
            if (access(out, X_OK) == 0) return 1;
        }
        if (!colon) break;
        p = colon + 1;
    }
    return 0;
}
#endif

static void br_spawn_browser(const char *url) {
    if (!url || !url[0]) return;
    if (g_no_open_browser) return;
    const char *no_open_env = getenv("LIBGRAPH3_WEB_NO_BROWSER");
    if (no_open_env && strcmp(no_open_env, "1") == 0) return;

#if defined(_WIN32)
    ShellExecuteA(NULL, "open", url, NULL, NULL, SW_SHOWNORMAL);
#elif defined(__APPLE__)
    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        int null_fd = open("/dev/null", O_RDWR);
        if (null_fd >= 0) {
            dup2(null_fd, STDIN_FILENO);
            dup2(null_fd, STDOUT_FILENO);
            dup2(null_fd, STDERR_FILENO);
            if (null_fd > 2) close(null_fd);
        }
        char *argv[] = { (char *)"/usr/bin/open", (char *)url, NULL };
        execv("/usr/bin/open", argv);
        _exit(127);
    }
#else
    static const char *app_browsers[] = {
        "chromium", "chromium-browser", "google-chrome",
        "google-chrome-stable", "microsoft-edge", "brave-browser", NULL
    };
    char bin[512];
    int use_app_mode = 0;
    for (int i = 0; app_browsers[i]; ++i) {
        if (br_find_in_path(app_browsers[i], bin, sizeof(bin))) {
            use_app_mode = 1;
            break;
        }
    }

    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        int null_fd = open("/dev/null", O_RDWR);
        if (null_fd >= 0) {
            dup2(null_fd, STDIN_FILENO);
            dup2(null_fd, STDOUT_FILENO);
            dup2(null_fd, STDERR_FILENO);
            if (null_fd > 2) close(null_fd);
        }
        if (use_app_mode) {
            char app_arg[2100];
            char size_arg[64];
            snprintf(app_arg, sizeof(app_arg), "--app=%s", url);
            snprintf(size_arg, sizeof(size_arg), "--window-size=%d,%d",
                     g_view_w > 100 ? g_view_w : 800,
                     g_view_h > 100 ? g_view_h : 600);
            char *argv[] = { bin, app_arg, size_arg, NULL };
            execv(bin, argv);
        }
        char *fallback[] = { (char *)"xdg-open", (char *)url, NULL };
        execvp("xdg-open", fallback);
        _exit(127);
    }
#endif
}

static void br_maybe_open_browser(void) {
    if (g_browser_opened || !g_visible) return;
    SDL_LockMutex(g_state_mutex);
    LGBrContentMode mode = g_content_mode;
    char target[2048] = "";
    if (mode == LG_BR_CONTENT_REMOTE && g_remote_url[0]) {
        snprintf(target, sizeof(target), "%s", g_remote_url);
    } else if (mode == LG_BR_CONTENT_HTML || mode == LG_BR_CONTENT_FILE) {
        snprintf(target, sizeof(target), "%s", g_url);
    }
    SDL_UnlockMutex(g_state_mutex);

    if (target[0]) {
        g_browser_opened = 1;
        br_spawn_browser(target);
    }
}

/* ------------------------------------------------------------------------- */
/* LGWebBackendOps implementation                                             */
/* ------------------------------------------------------------------------- */

static int br_init(const webui_config *config, int width, int height) {
    if (g_initialized) return WEBUI_OK;

#if defined(_WIN32)
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        if (g_host && g_host->notify_error) {
            g_host->notify_error("WSAStartup failed");
        }
        return WEBUI_ERR_ENGINE;
    }
#endif

    g_view_w = width > 0 ? width : 800;
    g_view_h = height > 0 ? height : 600;
    g_visible = 0;
    g_ready = 0;
    g_ready_pending = 0;
    g_browser_opened = 0;
    g_no_open_browser = (config && config->no_open_browser) ? 1 : 0;
    g_evt_seq = 0;

    br_generate_token(g_token);

    g_conn_mutex  = SDL_CreateMutex();
    g_conn_cond   = SDL_CreateCondition();
    g_state_mutex = SDL_CreateMutex();
    g_evt_mutex   = SDL_CreateMutex();
    g_evt_cond    = SDL_CreateCondition();
    g_rpc_mutex   = SDL_CreateMutex();
    g_rpc_cond    = SDL_CreateCondition();
    if (!g_conn_mutex || !g_conn_cond || !g_state_mutex ||
        !g_evt_mutex || !g_evt_cond || !g_rpc_mutex || !g_rpc_cond) {
        if (g_host && g_host->notify_error) {
            g_host->notify_error("failed to create synchronization primitives");
        }
        return WEBUI_ERR_ENGINE;
    }

    g_listen_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (g_listen_sock == LG_INVALID_SOCK) {
        if (g_host && g_host->notify_error) {
            g_host->notify_error("failed to create loopback TCP socket");
        }
        return WEBUI_ERR_ENGINE;
    }

    int reuse = 1;
    setsockopt(g_listen_sock, SOL_SOCKET, SO_REUSEADDR,
               (const char *)&reuse, sizeof(reuse));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0; /* ephemeral OS-assigned port */

    if (bind(g_listen_sock, (struct sockaddr *)&addr, sizeof(addr)) != 0 ||
        listen(g_listen_sock, 16) != 0) {
        lg_sock_close(g_listen_sock);
        g_listen_sock = LG_INVALID_SOCK;
        if (g_host && g_host->notify_error) {
            g_host->notify_error("failed to bind loopback HTTP server");
        }
        return WEBUI_ERR_ENGINE;
    }

    socklen_t alen = sizeof(addr);
    if (getsockname(g_listen_sock, (struct sockaddr *)&addr, &alen) != 0) {
        lg_sock_close(g_listen_sock);
        g_listen_sock = LG_INVALID_SOCK;
        return WEBUI_ERR_ENGINE;
    }
    g_port = ntohs(addr.sin_port);
    snprintf(g_url, sizeof(g_url), "http://127.0.0.1:%u/", (unsigned)g_port);

    g_conn_head = g_conn_tail = g_conn_count = 0;
    g_running = 1;

    for (int i = 0; i < LG_BR_WORKERS; ++i) {
        g_workers[i] = SDL_CreateThread(br_worker_main, "lg-web-worker", NULL);
    }
    g_accept_thread = SDL_CreateThread(br_accept_main, "lg-web-accept", NULL);
    if (!g_accept_thread) {
        g_running = 0;
        lg_sock_close(g_listen_sock);
        g_listen_sock = LG_INVALID_SOCK;
        return WEBUI_ERR_ENGINE;
    }

    g_initialized = 1;
    return WEBUI_OK;
}

static void br_shutdown(void) {
    if (!g_initialized) return;

    g_running = 0;
    if (g_conn_mutex) {
        SDL_LockMutex(g_conn_mutex);
        SDL_BroadcastCondition(g_conn_cond);
        SDL_UnlockMutex(g_conn_mutex);
    }
    if (g_evt_mutex) {
        SDL_LockMutex(g_evt_mutex);
        SDL_BroadcastCondition(g_evt_cond);
        SDL_UnlockMutex(g_evt_mutex);
    }
    if (g_rpc_mutex) {
        SDL_LockMutex(g_rpc_mutex);
        SDL_BroadcastCondition(g_rpc_cond);
        SDL_UnlockMutex(g_rpc_mutex);
    }

    if (g_accept_thread) {
        SDL_WaitThread(g_accept_thread, NULL);
        g_accept_thread = NULL;
    }
    for (int i = 0; i < LG_BR_WORKERS; ++i) {
        if (g_workers[i]) {
            SDL_WaitThread(g_workers[i], NULL);
            g_workers[i] = NULL;
        }
    }

    if (g_listen_sock != LG_INVALID_SOCK) {
        lg_sock_close(g_listen_sock);
        g_listen_sock = LG_INVALID_SOCK;
    }

    while (g_conn_count > 0) {
        lg_sock_t s = g_conn_queue[g_conn_head];
        g_conn_head = (g_conn_head + 1) % LG_BR_QUEUE_CAP;
        g_conn_count--;
        lg_sock_close(s);
    }

    br_clear_events();

    free(g_html_doc);
    g_html_doc = NULL;
    g_html_len = 0;
    g_content_mode = LG_BR_CONTENT_NONE;
    g_doc_file[0] = '\0';
    g_doc_dir[0] = '\0';
    g_root_dir[0] = '\0';
    g_remote_url[0] = '\0';
    g_url[0] = '\0';
    g_port = 0;
    g_ready = 0;
    g_ready_pending = 0;
    g_browser_opened = 0;

    if (g_conn_cond)   { SDL_DestroyCondition(g_conn_cond); g_conn_cond = NULL; }
    if (g_conn_mutex)  { SDL_DestroyMutex(g_conn_mutex);    g_conn_mutex = NULL; }
    if (g_state_mutex) { SDL_DestroyMutex(g_state_mutex);   g_state_mutex = NULL; }
    if (g_evt_cond)    { SDL_DestroyCondition(g_evt_cond);  g_evt_cond = NULL; }
    if (g_evt_mutex)   { SDL_DestroyMutex(g_evt_mutex);     g_evt_mutex = NULL; }
    if (g_rpc_cond)    { SDL_DestroyCondition(g_rpc_cond);  g_rpc_cond = NULL; }
    if (g_rpc_mutex)   { SDL_DestroyMutex(g_rpc_mutex);     g_rpc_mutex = NULL; }

#if defined(_WIN32)
    WSACleanup();
#endif
    g_initialized = 0;
}

static int br_unload(void) {
    if (!g_initialized) return WEBUI_ERR_NOT_INITIALIZED;
    SDL_LockMutex(g_state_mutex);
    free(g_html_doc);
    g_html_doc = NULL;
    g_html_len = 0;
    g_content_mode = LG_BR_CONTENT_NONE;
    g_doc_file[0] = '\0';
    g_doc_dir[0] = '\0';
    g_remote_url[0] = '\0';
    g_ready = 0;
    g_ready_pending = 0;
    SDL_UnlockMutex(g_state_mutex);

    br_push_event(LG_BR_EVT_UNLOAD, NULL, NULL);
    if (g_host && g_host->notify_ready) g_host->notify_ready(0);
    return WEBUI_OK;
}

static void br_pump(void) {
    if (!g_initialized) return;

    /* Deliver pending ready notification on the main thread. */
    int notify_rdy = 0;
    SDL_LockMutex(g_state_mutex);
    if (g_ready_pending) {
        g_ready_pending = 0;
        notify_rdy = g_ready;
    }
    SDL_UnlockMutex(g_state_mutex);
    if (notify_rdy && g_host && g_host->notify_ready) {
        g_host->notify_ready(1);
    }

    /* Execute queued JS -> C calls strictly on the main SDL3 thread. */
    for (;;) {
        SDL_LockMutex(g_rpc_mutex);
        LGBrRpcCall *call = g_rpc_head;
        if (call) {
            g_rpc_head = call->next;
            if (!g_rpc_head) g_rpc_tail = NULL;
            call->next = NULL;
        }
        SDL_UnlockMutex(g_rpc_mutex);
        if (!call) break;

        char *resp = NULL;
        if (g_host && g_host->bridge_dispatch) {
            resp = g_host->bridge_dispatch(call->method, call->payload);
        }

        SDL_LockMutex(g_rpc_mutex);
        call->response = resp;
        call->done = 1;
        SDL_BroadcastCondition(g_rpc_cond);
        SDL_UnlockMutex(g_rpc_mutex);
    }
}

static int br_ready(void) {
    return g_ready ? 1 : 0;
}

static int br_set_root(const char *root_dir) {
    if (!g_state_mutex) return WEBUI_OK;
    SDL_LockMutex(g_state_mutex);
    if (!root_dir || !root_dir[0]) {
        g_root_dir[0] = '\0';
        SDL_UnlockMutex(g_state_mutex);
        return WEBUI_OK;
    }
    char canonical[1024];
    if (!br_canonical_path(root_dir, canonical, sizeof(canonical))) {
        SDL_UnlockMutex(g_state_mutex);
        return WEBUI_ERR_FILE_NOT_FOUND;
    }
    snprintf(g_root_dir, sizeof(g_root_dir), "%s", canonical);
    SDL_UnlockMutex(g_state_mutex);
    return WEBUI_OK;
}

static int br_load(const char *path_or_url) {
    if (!g_initialized) return WEBUI_ERR_NOT_INITIALIZED;
    if (!path_or_url || !path_or_url[0]) return WEBUI_ERR_INVALID_ARG;

    if (br_strncasecmp(path_or_url, "http://", 7) == 0 ||
        br_strncasecmp(path_or_url, "https://", 8) == 0) {
        SDL_LockMutex(g_state_mutex);
        g_content_mode = LG_BR_CONTENT_REMOTE;
        snprintf(g_remote_url, sizeof(g_remote_url), "%s", path_or_url);
        g_ready = 1;
        g_ready_pending = 1;
        SDL_UnlockMutex(g_state_mutex);
        br_maybe_open_browser();
        return WEBUI_OK;
    }

    char local_path[1024];
    if (br_strncasecmp(path_or_url, "file://", 7) == 0) {
        const char *p = path_or_url + 7;
#if defined(_WIN32)
        if (p[0] == '/' && p[1] && p[2] == ':') p++;
#endif
        if (!br_url_decode(p, local_path, sizeof(local_path))) {
            return WEBUI_ERR_INVALID_ARG;
        }
    } else {
        snprintf(local_path, sizeof(local_path), "%s", path_or_url);
    }

    char canonical[1024];
    if (!br_canonical_path(local_path, canonical, sizeof(canonical))) {
        return WEBUI_ERR_FILE_NOT_FOUND;
    }

    SDL_LockMutex(g_state_mutex);
    if (g_root_dir[0] && !br_path_within_dir(canonical, g_root_dir)) {
        SDL_UnlockMutex(g_state_mutex);
        if (g_host && g_host->notify_error) {
            g_host->notify_error("HTML file is outside webui_set_root() directory");
        }
        return WEBUI_ERR_INVALID_ARG;
    }

    free(g_html_doc);
    g_html_doc = NULL;
    g_html_len = 0;
    g_content_mode = LG_BR_CONTENT_FILE;
    snprintf(g_doc_file, sizeof(g_doc_file), "%s", canonical);

    snprintf(g_doc_dir, sizeof(g_doc_dir), "%s", canonical);
    char *slash = strrchr(g_doc_dir, '/');
    if (slash) {
        if (slash == g_doc_dir) slash[1] = '\0';
        else *slash = '\0';
    }
    g_ready = 0;
    SDL_UnlockMutex(g_state_mutex);

    if (g_browser_opened) {
        br_push_event(LG_BR_EVT_RELOAD, NULL, NULL);
    } else {
        br_maybe_open_browser();
    }
    return WEBUI_OK;
}

static int br_set_html(const char *html) {
    if (!g_initialized) return WEBUI_ERR_NOT_INITIALIZED;
    if (!html) return WEBUI_ERR_INVALID_ARG;
    size_t len = strlen(html);
    if (len > LG_WEB_MAX_HTML_BYTES) return WEBUI_ERR_TOO_LARGE;

    char *copy = (char *)malloc(len + 1);
    if (!copy) return WEBUI_ERR_BUSY;
    memcpy(copy, html, len + 1);

    SDL_LockMutex(g_state_mutex);
    free(g_html_doc);
    g_html_doc = copy;
    g_html_len = len;
    g_content_mode = LG_BR_CONTENT_HTML;
    g_doc_file[0] = '\0';
    g_doc_dir[0] = '\0';
    g_ready = 0;
    SDL_UnlockMutex(g_state_mutex);

    if (g_browser_opened) {
        br_push_event(LG_BR_EVT_RELOAD, NULL, NULL);
    } else {
        br_maybe_open_browser();
    }
    return WEBUI_OK;
}

static int br_eval(const char *javascript) {
    if (!g_initialized) return WEBUI_ERR_NOT_INITIALIZED;
    if (!javascript) return WEBUI_ERR_INVALID_ARG;
    br_push_event(LG_BR_EVT_EVAL, NULL, javascript);
    return WEBUI_OK;
}

static int br_reload(void) {
    if (!g_initialized) return WEBUI_ERR_NOT_INITIALIZED;
    br_push_event(LG_BR_EVT_RELOAD, NULL, NULL);
    return WEBUI_OK;
}

static int br_post_event(const char *event_name, const char *json_payload) {
    if (!g_initialized) return WEBUI_ERR_NOT_INITIALIZED;
    br_push_event(LG_BR_EVT_POST, event_name, json_payload ? json_payload : "null");
    return WEBUI_OK;
}

static void br_set_visible(int visible) {
    g_visible = visible ? 1 : 0;
    if (g_visible) {
        br_maybe_open_browser();
    }
}

static void br_resize(int width, int height) {
    if (width > 0) g_view_w = width;
    if (height > 0) g_view_h = height;
}

static void br_noop_focus(int focused) { (void)focused; }
static void br_noop_mouse_move(int x, int y, int leave, unsigned int mod) {
    (void)x; (void)y; (void)leave; (void)mod;
}
static void br_noop_mouse_button(int x, int y, int btn, int up, int clicks, unsigned int mod) {
    (void)x; (void)y; (void)btn; (void)up; (void)clicks; (void)mod;
}
static void br_noop_mouse_wheel(int x, int y, int dx, int dy, unsigned int mod) {
    (void)x; (void)y; (void)dx; (void)dy; (void)mod;
}
static void br_noop_key(int down, int keycode, unsigned int mod, unsigned int ch) {
    (void)down; (void)keycode; (void)mod; (void)ch;
}
static void br_noop_text(const char *utf8) { (void)utf8; }
static int br_noop_frame(int *w, int *h, unsigned int *gen) {
    (void)w; (void)h; (void)gen; return 0;
}
static int br_noop_copy_frame(void *dst, int pitch, int w, int h) {
    (void)dst; (void)pitch; (void)w; (void)h; return 0;
}

static const char *br_get_url(void) {
    return g_url;
}

static const LGWebBackendOps g_browser_ops = {
    LG_WEB_BACKEND_ABI_VERSION,
    WEBUI_BACKEND_BROWSER,
    0, /* renders_overlay = 0 (runs in external system browser window) */
    br_init,
    br_shutdown,
    br_unload,
    br_pump,
    br_ready,
    br_load,
    br_set_html,
    br_eval,
    br_reload,
    br_post_event,
    br_set_root,
    br_set_visible,
    br_resize,
    br_noop_focus,
    br_noop_mouse_move,
    br_noop_mouse_button,
    br_noop_mouse_wheel,
    br_noop_key,
    br_noop_text,
    br_noop_frame,
    br_noop_copy_frame,
    br_get_url
};

const LGWebBackendOps *lg_web_browser_backend(const LGWebHostOps *host) {
    g_host = host;
    return &g_browser_ops;
}
