#ifndef LIBGRAPH3_WEB_INTERNAL_H
#define LIBGRAPH3_WEB_INTERNAL_H

#include "webui.h"
#include "web_backend.h"
#include <SDL3/SDL.h>

#define LG_WEB_MAX_METHODS 64
#define LG_WEB_MAX_MESSAGE_BYTES (1024u * 1024u)
#define LG_WEB_MAX_RESPONSE_BYTES (4u * 1024u * 1024u)
#define LG_WEB_MAX_NAME 64
#define LG_WEB_MAX_HTML_BYTES (8u * 1024u * 1024u)

/* ------------------------------------------------------------------------- */
/* Active backend input forwarding (implemented in web_core.c)                */
/* ------------------------------------------------------------------------- */

void lg_web_backend_mouse_move(int x, int y, int leave, unsigned int modifiers);
void lg_web_backend_mouse_button(int x, int y, int button, int up,
                                 int click_count, unsigned int modifiers);
void lg_web_backend_mouse_wheel(int x, int y, int dx, int dy,
                                unsigned int modifiers);
void lg_web_backend_key(int down, int keycode, unsigned int modifiers,
                        unsigned int character);
void lg_web_backend_text(const char *utf8);

/* Called by backends when the page/browser state changes. */
void lg_web_notify_ready(int ready);
void lg_web_notify_error(const char *message);

/* ------------------------------------------------------------------------- */
/* Bridge (web_bridge.c)                                                      */
/* ------------------------------------------------------------------------- */

void lg_web_bridge_reset(void);
int  lg_web_bridge_set_message(webui_message_cb callback, void *userdata);
int  lg_web_bridge_bind(const char *method, webui_method_cb callback, void *userdata);
int  lg_web_bridge_unbind(const char *method);
int  lg_web_bridge_has_method(const char *method);

/*
 * Executes an allow-listed method. Returns a newly allocated JSON response
 * (free() by the caller), or NULL on allocation failure.
 */
char *lg_web_bridge_dispatch(const char *method, const char *payload);

/* Returns the bootstrap JavaScript installed in CEF frames. */
const char *lg_web_js_bootstrap(void);

/* Escapes a UTF-8 string as a JavaScript string literal (with quotes). */
char *lg_web_js_quote(const char *text);

int  lg_web_valid_method_name(const char *name);

/* ------------------------------------------------------------------------- */
/* Event routing (web_events.c)                                               */
/* ------------------------------------------------------------------------- */

int  lg_web_route_event(const SDL_Event *event, const webui_rect *bounds);

/* ------------------------------------------------------------------------- */
/* Hooks called by core.c / events.c                                          */
/* ------------------------------------------------------------------------- */

int  lg_web_active(void);
int  lg_web_visible(void);
int  lg_web_focused(void);
void lg_web_set_focus(int focused);
void lg_web_pump(void);
void lg_web_render_overlay(SDL_Renderer *renderer);
int  lg_web_handle_event(const SDL_Event *event);
void lg_web_on_video_resize(int width, int height);
void lg_web_shutdown(void);

#endif /* LIBGRAPH3_WEB_INTERNAL_H */
