#include "internal.h"
#include "web/web_internal.h"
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

static int lg_lookup_alt_letter_scancode(SDL_Keycode base_key) {
    static const struct { char ch; int sc; } table[] = {
        {'q',16},{'w',17},{'e',18},{'r',19},{'t',20},{'y',21},{'u',22},{'i',23},{'o',24},{'p',25},
        {'a',30},{'s',31},{'d',32},{'f',33},{'g',34},{'h',35},{'j',36},{'k',37},{'l',38},
        {'z',44},{'x',45},{'c',46},{'v',47},{'b',48},{'n',49},{'m',50},
        {'1',120},{'2',121},{'3',122},{'4',123},{'5',124},{'6',125},{'7',126},{'8',127},{'9',128},{'0',129}
    };
    int lc = (base_key >= 'A' && base_key <= 'Z') ? (int)(base_key - 'A' + 'a') : (int)base_key;
    for (size_t i = 0; i < sizeof(table) / sizeof(table[0]); i++) {
        if (table[i].ch == lc) return table[i].sc;
    }
    return 0;
}

static int lg_translate_extended_dos_key(const SDL_KeyboardEvent *kev) {
    SDL_Keycode k = kev->key;
    SDL_Keymod mod = kev->mod;
    int shift = (mod & SDL_KMOD_SHIFT) != 0;
    int ctrl  = (mod & SDL_KMOD_CTRL) != 0;
    int lalt  = (mod & SDL_KMOD_LALT) != 0;
    int numlock = (mod & SDL_KMOD_NUM) != 0;

    if ((k == SDLK_TAB || k == SDLK_KP_TAB) && shift && !ctrl && !lalt) {
        return 15; /* Shift+Tab */
    }

    if (k >= SDLK_F1 && k <= SDLK_F10) {
        int idx = (int)(k - SDLK_F1);
        if (lalt)  return 104 + idx;
        if (ctrl)  return 94 + idx;
        if (shift) return 84 + idx;
        return 59 + idx;
    }
    if (k == SDLK_F11 || k == SDLK_F12) {
        int idx = (k == SDLK_F11) ? 0 : 1;
        if (lalt)  return 139 + idx;
        if (ctrl)  return 137 + idx;
        if (shift) return 135 + idx;
        return 133 + idx;
    }

    if (!numlock) {
        switch (kev->scancode) {
            case SDL_SCANCODE_KP_8:      return ctrl ? 141 : 72;
            case SDL_SCANCODE_KP_2:      return ctrl ? 145 : 80;
            case SDL_SCANCODE_KP_4:      return ctrl ? 115 : 75;
            case SDL_SCANCODE_KP_6:      return ctrl ? 116 : 77;
            case SDL_SCANCODE_KP_7:      return ctrl ? 119 : 71;
            case SDL_SCANCODE_KP_1:      return ctrl ? 117 : 79;
            case SDL_SCANCODE_KP_9:      return ctrl ? 132 : 73;
            case SDL_SCANCODE_KP_3:      return ctrl ? 118 : 81;
            case SDL_SCANCODE_KP_0:      return ctrl ? 146 : 82;
            case SDL_SCANCODE_KP_PERIOD: return ctrl ? 147 : 83;
            default: break;
        }
    }

    switch (k) {
        case SDLK_UP:       return ctrl ? 141 : 72;
        case SDLK_DOWN:     return ctrl ? 145 : 80;
        case SDLK_LEFT:     return ctrl ? 115 : 75;
        case SDLK_RIGHT:    return ctrl ? 116 : 77;
        case SDLK_HOME:     return ctrl ? 119 : 71;
        case SDLK_END:      return ctrl ? 117 : 79;
        case SDLK_PAGEUP:   return ctrl ? 132 : 73;
        case SDLK_PAGEDOWN: return ctrl ? 118 : 81;
        case SDLK_INSERT:   return ctrl ? 146 : 82;
        case SDLK_DELETE:   return ctrl ? 147 : 83;
        default: break;
    }

    if (lalt && !(mod & SDL_KMOD_RALT)) {
        int alt_sc = lg_lookup_alt_letter_scancode(k);
        if (alt_sc != 0) return alt_sc;
    }
    return 0;
}

static int lg_translate_key(const SDL_KeyboardEvent *kev) {
    SDL_Keycode base = kev->key;
    if (base == 0 || lg_is_modifier_key(base)) return 0;

    switch (kev->scancode) {
        case SDL_SCANCODE_KP_PLUS:       return '+';
        case SDL_SCANCODE_KP_MINUS:      return '-';
        case SDL_SCANCODE_KP_MULTIPLY:   return '*';
        case SDL_SCANCODE_KP_DIVIDE:     return '/';
        case SDL_SCANCODE_KP_ENTER:      return 13;
        case SDL_SCANCODE_KP_EQUALS:     return '=';
        case SDL_SCANCODE_KP_COMMA:      return ',';
        case SDL_SCANCODE_KP_LEFTPAREN:  return '(';
        case SDL_SCANCODE_KP_RIGHTPAREN: return ')';
        default: break;
    }

    switch (base) {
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
        case SDLK_KP_EQUALS:    return '=';
        case SDLK_KP_COMMA:     return ',';
        default:                break;
    }

    if ((kev->mod & SDL_KMOD_CTRL) && !(kev->mod & SDL_KMOD_RALT)) {
        if (base >= 'a' && base <= 'z') return (int)(base - 'a' + 1);
        if (base >= 'A' && base <= 'Z') return (int)(base - 'A' + 1);
        if (base == '[')  return 27;
        if (base == '\\') return 28;
        if (base == ']')  return 29;
    }

    /* Consultar el mapa de teclado actual aplicando Shift, AltGr y CapsLock */
    SDL_Keycode k = base;
    if (kev->scancode != SDL_SCANCODE_UNKNOWN) {
        SDL_Keycode mapped = SDL_GetKeyFromScancode(kev->scancode, kev->mod, false);
        if (mapped != 0) k = mapped;
    }

    if (k >= 'a' && k <= 'z') {
        int shift = (kev->mod & SDL_KMOD_SHIFT) != 0;
        int caps  = (kev->mod & SDL_KMOD_CAPS) != 0;
        if (shift ^ caps) {
            return (int)(k - 'a' + 'A');
        }
        return (int)k;
    }

    if ((k & SDLK_SCANCODE_MASK) || k > 255) {
        return 0;
    }

    return (int)k;
}

void lg_procesar_eventos(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (lg_renderer) {
            SDL_ConvertEventToRenderCoordinates(lg_renderer, &event);
        }
        if (lg_web_handle_event(&event)) {
            continue;
        }
        if (event.type == SDL_EVENT_QUIT) {
            lg_push_key(27); /* ESC */
        } else if (event.type == SDL_EVENT_KEY_DOWN) {
            int ext = lg_translate_extended_dos_key(&event.key);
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
            lg_click_x = lg_mouse_x;
            lg_click_y = lg_mouse_y;
            lg_frame_has_click = 1;
            lg_click_age = 0;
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
    lg_procesar_eventos();
    lg_sync_key_buffer();
    if (lg_key_buffer == 0 || lg_key_buffer == 27 || lg_key_buffer == 9 || lg_key_buffer == 13) {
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

int lg_pop_key_for_multiline(int capture_tab) {
    lg_procesar_eventos();
    lg_sync_key_buffer();
    if (lg_key_buffer == 0 || lg_key_buffer == 27) {
        return 0;
    }
    if (!capture_tab && lg_key_buffer == 9) {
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
    if (key == 13) return '\n';
    return key;
}

int kbhit(void) {
    if (!lg_window) return 0;
    Uint64 now = SDL_GetTicks();
    if (lg_last_present_ticks == 0 || (now - lg_last_present_ticks) >= 50) {
        lg_update_screen();
    }
    lg_procesar_eventos();
    if (lg_key_buffer == 0) return 0;

    /*
     * Si un campo de texto (textfield/passwordfield/formattedfield/textarea/editorpane)
     * tiene el foco en este frame, no exponer a kbhit() las teclas de escritura que
     * llegaron a mitad del frame: quedan en cola para el widget en el siguiente frame
     * y solo se reportan las teclas de control que el widget no consume.
     */
    if (lg_ui_text_focus_mode == LG_UI_TEXT_FOCUS_SINGLE) {
        return (lg_key_buffer == 27 || lg_key_buffer == 9 || lg_key_buffer == 13) ? 1 : 0;
    } else if (lg_ui_text_focus_mode == LG_UI_TEXT_FOCUS_MULTILINE) {
        return (lg_key_buffer == 27 || lg_key_buffer == 9) ? 1 : 0;
    } else if (lg_ui_text_focus_mode == LG_UI_TEXT_FOCUS_EDITOR) {
        return (lg_key_buffer == 27) ? 1 : 0;
    }
    return 1;
}

int getch(void) {
    if (!lg_window) return getchar();
    lg_update_screen();
    lg_sync_key_buffer();
    Uint64 last_present = SDL_GetTicks();
    while (lg_key_buffer == 0) {
        lg_procesar_eventos();
        if (lg_web_active()) {
            lg_web_pump();
            if (lg_web_visible()) {
                Uint64 now = SDL_GetTicks();
                if (now - last_present >= 16) {
                    lg_update_screen();
                    last_present = now;
                }
            }
        }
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
