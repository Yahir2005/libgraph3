#include "internal.h"
#include <stdio.h>

#define LG_KEY_QUEUE_CAP 64
#define LG_EXT_KEY_PREFIX 0x10000

static int lg_key_queue[LG_KEY_QUEUE_CAP];
static int lg_key_head = 0;
static int lg_key_tail = 0;

static void lg_sync_key_buffer(void) {
    if (lg_key_buffer == 0 && lg_key_head != lg_key_tail) {
        lg_key_buffer = lg_key_queue[lg_key_head];
        lg_key_head = (lg_key_head + 1) % LG_KEY_QUEUE_CAP;
    }
}

static void lg_push_key(int key) {
    if (key == 0) return;
    if (lg_key_buffer == 0) {
        lg_key_buffer = key;
        return;
    }
    int next_tail = (lg_key_tail + 1) % LG_KEY_QUEUE_CAP;
    if (next_tail != lg_key_head) {
        lg_key_queue[lg_key_tail] = key;
        lg_key_tail = next_tail;
    }
}

void lg_ungetch_key(int key) {
    int pushed = (key == 0) ? LG_EXT_KEY_PREFIX : (key & 0xFFFF);
    if (lg_key_buffer == 0) {
        lg_key_buffer = pushed;
        return;
    }
    int prev_head = (lg_key_head - 1 + LG_KEY_QUEUE_CAP) % LG_KEY_QUEUE_CAP;
    if (prev_head != lg_key_tail) {
        lg_key_head = prev_head;
        lg_key_queue[lg_key_head] = lg_key_buffer;
    }
    lg_key_buffer = pushed;
}

static int lg_is_modifier_key(SDL_Keycode k) {
    switch (k) {
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
        case SDLK_LCTRL:
        case SDLK_RCTRL:
        case SDLK_LALT:
        case SDLK_RALT:
        case SDLK_LGUI:
        case SDLK_RGUI:
        case SDLK_CAPSLOCK:
        case SDLK_NUMLOCKCLEAR:
        case SDLK_SCROLLLOCK:
        case SDLK_MODE:
        case SDLK_LEVEL5_SHIFT:
        case SDLK_APPLICATION:
            return 1;
        default:
            return 0;
    }
}

static int lg_translate_extended_dos_key(SDL_Keycode k) {
    switch (k) {
        case SDLK_UP:       return 72;
        case SDLK_DOWN:     return 80;
        case SDLK_LEFT:     return 75;
        case SDLK_RIGHT:    return 77;
        case SDLK_HOME:     return 71;
        case SDLK_END:      return 79;
        case SDLK_PAGEUP:   return 73;
        case SDLK_PAGEDOWN: return 81;
        case SDLK_INSERT:   return 82;
        case SDLK_DELETE:   return 83;
        case SDLK_F1:       return 59;
        case SDLK_F2:       return 60;
        case SDLK_F3:       return 61;
        case SDLK_F4:       return 62;
        case SDLK_F5:       return 63;
        case SDLK_F6:       return 64;
        case SDLK_F7:       return 65;
        case SDLK_F8:       return 66;
        case SDLK_F9:       return 67;
        case SDLK_F10:      return 68;
        case SDLK_F11:      return 133;
        case SDLK_F12:      return 134;
        default:            return 0;
    }
}

static int lg_translate_key(const SDL_KeyboardEvent *kev) {
    SDL_Keycode k = kev->key;
    if (k == 0 || lg_is_modifier_key(k)) return 0;

    switch (k) {
        case SDLK_RETURN:
        case SDLK_RETURN2:
        case SDLK_KP_ENTER:     return 13;
        case SDLK_ESCAPE:       return 27;
        case SDLK_BACKSPACE:
        case SDLK_KP_BACKSPACE: return 8;
        case SDLK_TAB:
        case SDLK_KP_TAB:       return 9;
        case SDLK_KP_0:         return '0';
        case SDLK_KP_1:         return '1';
        case SDLK_KP_2:         return '2';
        case SDLK_KP_3:         return '3';
        case SDLK_KP_4:         return '4';
        case SDLK_KP_5:         return '5';
        case SDLK_KP_6:         return '6';
        case SDLK_KP_7:         return '7';
        case SDLK_KP_8:         return '8';
        case SDLK_KP_9:         return '9';
        case SDLK_KP_PERIOD:    return '.';
        case SDLK_KP_PLUS:      return '+';
        case SDLK_KP_MINUS:     return '-';
        case SDLK_KP_MULTIPLY:  return '*';
        case SDLK_KP_DIVIDE:    return '/';
        default:                break;
    }

    if (k >= 'a' && k <= 'z') {
        int shift = (kev->mod & SDL_KMOD_SHIFT) != 0;
        int caps  = (kev->mod & SDL_KMOD_CAPS) != 0;
        if (shift ^ caps) {
            return (int)(k - 'a' + 'A');
        }
        return (int)k;
    }

    return (int)k;
}

void lg_procesar_eventos(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (lg_renderer) {
            SDL_ConvertEventToRenderCoordinates(lg_renderer, &event);
        }
        if (event.type == SDL_EVENT_QUIT) {
            lg_push_key(27); /* ESC */
        } else if (event.type == SDL_EVENT_KEY_DOWN) {
            int ext = lg_translate_extended_dos_key(event.key.key);
            if (ext != 0) {
                lg_push_key(LG_EXT_KEY_PREFIX);
                lg_push_key(ext);
            } else {
                int translated = lg_translate_key(&event.key);
                if (translated != 0) {
                    lg_push_key(translated);
                }
            }
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            lg_mouse_x = (int)event.button.x;
            lg_mouse_y = (int)event.button.y;
            lg_mouse_clicked = 1;
            lg_mouse_down = 1;
        } else if (event.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            lg_mouse_down = 0;
        } else if (event.type == SDL_EVENT_MOUSE_MOTION) {
            lg_mouse_x = (int)event.motion.x;
            lg_mouse_y = (int)event.motion.y;
        }
    }
    lg_sync_key_buffer();
}

int lg_pop_key_for_text(void) {
    lg_sync_key_buffer();
    if (lg_key_buffer == 0 || lg_key_buffer == 27) {
        return 0;
    }
    if (lg_key_buffer == LG_EXT_KEY_PREFIX) {
        lg_key_buffer = 0;
        lg_sync_key_buffer();
        if (lg_key_buffer != 0) {
            lg_key_buffer = 0;
            lg_sync_key_buffer();
        }
        return 0;
    }
    int key = lg_key_buffer;
    lg_key_buffer = 0;
    lg_sync_key_buffer();
    return key;
}

int kbhit(void) {
    if (!lg_window) return 0;
    lg_update_screen();
    lg_procesar_eventos();
    return (lg_key_buffer != 0) ? 1 : 0;
}

int getch(void) {
    if (!lg_window) return getchar();
    lg_update_screen();
    lg_sync_key_buffer();
    while (lg_key_buffer == 0) {
        lg_procesar_eventos();
        SDL_Delay(10);
    }
    int key = lg_key_buffer;
    lg_key_buffer = 0;
    lg_sync_key_buffer();
    if (key == LG_EXT_KEY_PREFIX) {
        return 0;
    }
    return key;
}

int ismouseclick(void) {
    return lg_mouse_clicked;
}

void clearmouseclick(void) {
    lg_mouse_clicked = 0;
}

int ismousedown(void) {
    float live_x, live_y;
    SDL_MouseButtonFlags estado_botones = SDL_GetMouseState(&live_x, &live_y);
    if (estado_botones & SDL_BUTTON_LMASK) {
        if (lg_renderer) {
            float rx = live_x, ry = live_y;
            SDL_RenderCoordinatesFromWindow(lg_renderer, live_x, live_y, &rx, &ry);
            live_x = rx;
            live_y = ry;
        }
        lg_mouse_x = (int)live_x;
        lg_mouse_y = (int)live_y;
        return 1;
    }
    return 0;
}

int mousex(void) { return lg_mouse_x; }
int mousey(void) { return lg_mouse_y; }
