#include "web_internal.h"

/* CEF-compatible event flags (kept local so this file stays engine agnostic). */
#define LG_WEB_FLAG_CAPS_LOCK_ON          (1u << 0)
#define LG_WEB_FLAG_SHIFT_DOWN            (1u << 1)
#define LG_WEB_FLAG_CONTROL_DOWN          (1u << 2)
#define LG_WEB_FLAG_ALT_DOWN              (1u << 3)
#define LG_WEB_FLAG_LEFT_MOUSE_BUTTON     (1u << 4)
#define LG_WEB_FLAG_MIDDLE_MOUSE_BUTTON   (1u << 5)
#define LG_WEB_FLAG_RIGHT_MOUSE_BUTTON    (1u << 6)
#define LG_WEB_FLAG_COMMAND_DOWN          (1u << 7)
#define LG_WEB_FLAG_NUM_LOCK_ON           (1u << 8)
#define LG_WEB_FLAG_IS_KEY_PAD            (1u << 9)
#define LG_WEB_FLAG_IS_REPEAT             (1u << 13)

#define LG_WEB_WHEEL_DELTA_PX             120

static int g_mouse_inside = 0;
static int g_mouse_down_in_web = 0;

static int lg_web_point_in_bounds(float x, float y, const webui_rect *bounds) {
    if (!bounds) return 0;
    return x >= (float)bounds->x && y >= (float)bounds->y &&
           x < (float)(bounds->x + bounds->w) &&
           y < (float)(bounds->y + bounds->h);
}

static int lg_web_clamp(int value, int low, int high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static unsigned int lg_web_modifiers(SDL_Keymod mod) {
    unsigned int flags = 0;
    if (mod & SDL_KMOD_CAPS) flags |= LG_WEB_FLAG_CAPS_LOCK_ON;
    if (mod & SDL_KMOD_SHIFT) flags |= LG_WEB_FLAG_SHIFT_DOWN;
    if (mod & SDL_KMOD_CTRL) flags |= LG_WEB_FLAG_CONTROL_DOWN;
    if (mod & SDL_KMOD_ALT) flags |= LG_WEB_FLAG_ALT_DOWN;
    if (mod & SDL_KMOD_GUI) flags |= LG_WEB_FLAG_COMMAND_DOWN;
    if (mod & SDL_KMOD_NUM) flags |= LG_WEB_FLAG_NUM_LOCK_ON;
    return flags;
}

static unsigned int lg_web_mouse_modifiers(SDL_Keymod mod, Uint32 buttons) {
    unsigned int flags = lg_web_modifiers(mod);
    if (buttons & SDL_BUTTON_LMASK) flags |= LG_WEB_FLAG_LEFT_MOUSE_BUTTON;
    if (buttons & SDL_BUTTON_MMASK) flags |= LG_WEB_FLAG_MIDDLE_MOUSE_BUTTON;
    if (buttons & SDL_BUTTON_RMASK) flags |= LG_WEB_FLAG_RIGHT_MOUSE_BUTTON;
    return flags;
}

static int lg_web_mouse_button_code(Uint8 button) {
    switch (button) {
        case SDL_BUTTON_LEFT:   return 0;
        case SDL_BUTTON_MIDDLE: return 1;
        case SDL_BUTTON_RIGHT:  return 2;
        default:                return -1;
    }
}

static int lg_web_keycode(SDL_Keycode key, SDL_Scancode scancode) {
    if (key >= 'a' && key <= 'z') return (int)(key - 'a' + 'A');
    if (key >= 'A' && key <= 'Z') return (int)key;
    if (key >= '0' && key <= '9') return (int)key;

    /* Windows Virtual-Key (VK) codes for standard punctuation / OEM keys. */
    switch (key) {
        case ' ':                return 0x20; /* VK_SPACE */
        case ';':
        case ':':                return 0xBA; /* VK_OEM_1 */
        case '=':
        case '+':                return 0xBB; /* VK_OEM_PLUS */
        case ',':
        case '<':                return 0xBC; /* VK_OEM_COMMA */
        case '-':
        case '_':                return 0xBD; /* VK_OEM_MINUS */
        case '.':
        case '>':                return 0xBE; /* VK_OEM_PERIOD */
        case '/':
        case '?':                return 0xBF; /* VK_OEM_2 */
        case '`':
        case '~':                return 0xC0; /* VK_OEM_3 */
        case '[':
        case '{':                return 0xDB; /* VK_OEM_4 */
        case '\\':
        case '|':                return 0xDC; /* VK_OEM_5 */
        case ']':
        case '}':                return 0xDD; /* VK_OEM_6 */
        case '\'':
        case '"':                return 0xDE; /* VK_OEM_7 */
        case SDLK_RETURN:
        case SDLK_RETURN2:
        case SDLK_KP_ENTER:      return 13;
        case SDLK_ESCAPE:        return 27;
        case SDLK_BACKSPACE:
        case SDLK_KP_BACKSPACE:  return 8;
        case SDLK_TAB:
        case SDLK_KP_TAB:        return 9;
        case SDLK_LEFT:          return 37;
        case SDLK_UP:            return 38;
        case SDLK_RIGHT:         return 39;
        case SDLK_DOWN:          return 40;
        case SDLK_INSERT:        return 45;
        case SDLK_DELETE:        return 46;
        case SDLK_HOME:          return 36;
        case SDLK_END:           return 35;
        case SDLK_PAGEUP:        return 33;
        case SDLK_PAGEDOWN:      return 34;
        case SDLK_PRINTSCREEN:   return 44;
        case SDLK_PAUSE:         return 19;
        case SDLK_MENU:          return 93;
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:        return 16;
        case SDLK_LCTRL:
        case SDLK_RCTRL:         return 17;
        case SDLK_LALT:
        case SDLK_RALT:          return 18;
        case SDLK_LGUI:          return 91;
        case SDLK_RGUI:          return 92;
        case SDLK_CAPSLOCK:      return 20;
        case SDLK_NUMLOCKCLEAR:  return 144;
        case SDLK_SCROLLLOCK:    return 145;
        case SDLK_F1:  return 112;
        case SDLK_F2:  return 113;
        case SDLK_F3:  return 114;
        case SDLK_F4:  return 115;
        case SDLK_F5:  return 116;
        case SDLK_F6:  return 117;
        case SDLK_F7:  return 118;
        case SDLK_F8:  return 119;
        case SDLK_F9:  return 120;
        case SDLK_F10: return 121;
        case SDLK_F11: return 122;
        case SDLK_F12: return 123;
        default: break;
    }

    switch (scancode) {
        case SDL_SCANCODE_KP_0: return 96;
        case SDL_SCANCODE_KP_1: return 97;
        case SDL_SCANCODE_KP_2: return 98;
        case SDL_SCANCODE_KP_3: return 99;
        case SDL_SCANCODE_KP_4: return 100;
        case SDL_SCANCODE_KP_5: return 101;
        case SDL_SCANCODE_KP_6: return 102;
        case SDL_SCANCODE_KP_7: return 103;
        case SDL_SCANCODE_KP_8: return 104;
        case SDL_SCANCODE_KP_9: return 105;
        case SDL_SCANCODE_KP_MULTIPLY: return 106;
        case SDL_SCANCODE_KP_PLUS:     return 107;
        case SDL_SCANCODE_KP_MINUS:    return 109;
        case SDL_SCANCODE_KP_PERIOD:   return 110;
        case SDL_SCANCODE_KP_DIVIDE:   return 111;
        default: break;
    }

    return 0;
}

static void lg_web_local_point(float x, float y, const webui_rect *bounds,
                               int *out_x, int *out_y) {
    *out_x = lg_web_clamp((int)(x - (float)bounds->x), 0,
                          bounds->w > 0 ? bounds->w - 1 : 0);
    *out_y = lg_web_clamp((int)(y - (float)bounds->y), 0,
                          bounds->h > 0 ? bounds->h - 1 : 0);
}

int lg_web_route_event(const SDL_Event *event, const webui_rect *bounds) {
    if (!event || !bounds || bounds->w <= 0 || bounds->h <= 0) return 0;

    switch (event->type) {
        case SDL_EVENT_MOUSE_MOTION: {
            float x = event->motion.x;
            float y = event->motion.y;
            unsigned int mods = lg_web_mouse_modifiers(SDL_GetModState(),
                                                       event->motion.state);
            int inside = lg_web_point_in_bounds(x, y, bounds);
            if (inside || g_mouse_down_in_web) {
                int lx, ly;
                lg_web_local_point(x, y, bounds, &lx, &ly);
                g_mouse_inside = inside;
                lg_web_backend_mouse_move(lx, ly, 0, mods);
                return 1;
            }
            if (g_mouse_inside) {
                g_mouse_inside = 0;
                lg_web_backend_mouse_move(0, 0, 1, mods);
            }
            return 0;
        }

        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            float x = event->button.x;
            float y = event->button.y;
            int button = lg_web_mouse_button_code(event->button.button);
            if (lg_web_point_in_bounds(x, y, bounds)) {
                int lx, ly;
                lg_web_local_point(x, y, bounds, &lx, &ly);
                Uint32 buttons = SDL_GetMouseState(NULL, NULL);
                unsigned int mods = lg_web_mouse_modifiers(SDL_GetModState(), buttons);
                int clicks = event->button.clicks > 0 ? (int)event->button.clicks : 1;
                g_mouse_inside = 1;
                lg_web_set_focus(1);
                lg_web_backend_mouse_move(lx, ly, 0, mods);
                if (button >= 0) {
                    lg_web_backend_mouse_button(lx, ly, button, 0, clicks, mods);
                    g_mouse_down_in_web = 1;
                }
                return 1;
            }
            g_mouse_down_in_web = 0;
            if (lg_web_focused()) lg_web_set_focus(0);
            return 0;
        }

        case SDL_EVENT_MOUSE_BUTTON_UP: {
            if (!g_mouse_down_in_web) return 0;
            int button = lg_web_mouse_button_code(event->button.button);
            int lx, ly;
            lg_web_local_point(event->button.x, event->button.y, bounds, &lx, &ly);
            Uint32 buttons = SDL_GetMouseState(NULL, NULL);
            unsigned int mods = lg_web_mouse_modifiers(SDL_GetModState(), buttons);
            int clicks = event->button.clicks > 0 ? (int)event->button.clicks : 1;
            if (button >= 0) {
                lg_web_backend_mouse_button(lx, ly, button, 1, clicks, mods);
            }
            g_mouse_down_in_web = 0;
            return 1;
        }

        case SDL_EVENT_MOUSE_WHEEL: {
            float x = event->wheel.mouse_x;
            float y = event->wheel.mouse_y;
            if (!lg_web_point_in_bounds(x, y, bounds)) return 0;
            int lx, ly;
            lg_web_local_point(x, y, bounds, &lx, &ly);
            int dx = (int)(event->wheel.x * (float)LG_WEB_WHEEL_DELTA_PX);
            int dy = (int)(event->wheel.y * (float)LG_WEB_WHEEL_DELTA_PX);
            if (dx == 0 && event->wheel.x != 0.0f) {
                dx = (event->wheel.x > 0.0f ? LG_WEB_WHEEL_DELTA_PX : -LG_WEB_WHEEL_DELTA_PX);
            }
            if (dy == 0 && event->wheel.y != 0.0f) {
                dy = (event->wheel.y > 0.0f ? LG_WEB_WHEEL_DELTA_PX : -LG_WEB_WHEEL_DELTA_PX);
            }
            Uint32 buttons = SDL_GetMouseState(NULL, NULL);
            unsigned int mods = lg_web_mouse_modifiers(SDL_GetModState(), buttons);
            lg_web_backend_mouse_wheel(lx, ly, dx, dy, mods);
            return 1;
        }

        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            if (!lg_web_focused()) return 0;
            int down = event->type == SDL_EVENT_KEY_DOWN;
            /* Shift+Escape releases keyboard focus back to BGI; plain Escape goes to web UI. */
            if (down && !event->key.repeat &&
                event->key.key == SDLK_ESCAPE &&
                (event->key.mod & SDL_KMOD_SHIFT)) {
                lg_web_set_focus(0);
                return 1;
            }
            int keycode = lg_web_keycode(event->key.key, event->key.scancode);
            if (keycode == 0) return 1;
            unsigned int modifiers = lg_web_modifiers(event->key.mod);
            if (event->key.repeat) modifiers |= LG_WEB_FLAG_IS_REPEAT;
            if (event->key.scancode >= SDL_SCANCODE_KP_1 &&
                event->key.scancode <= SDL_SCANCODE_KP_0) {
                modifiers |= LG_WEB_FLAG_IS_KEY_PAD;
            }
            lg_web_backend_key(down, keycode, modifiers, 0);
            return 1;
        }

        case SDL_EVENT_TEXT_INPUT: {
            if (!lg_web_focused()) return 0;
            if (event->text.text && event->text.text[0] != '\0') {
                lg_web_backend_text(event->text.text);
            }
            return 1;
        }

        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (lg_web_focused()) lg_web_set_focus(0);
            return 0;

        default:
            return 0;
    }
}
