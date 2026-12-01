#include "dos.h"
#undef sleep
#include "conio.h"
#include "bios.h"
#include "internal.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_ASM_VARS    64
#define MAX_INLINE_STRS 16
#define MAX_ASM_INSNS   512
#define MAX_ASM_LABELS  64
#define MAX_VM_STEPS    1000000

typedef struct {
    char name[48];
    int int_val;
    const char *str_val;
    int is_str;
} DosAsmVar;

static union REGS vm_regs;
static struct SREGS vm_sregs;
static unsigned char vm_vga_mem[64000];
static int vm_zero_flag = 0;
static int vm_cursor_row = 0;
static int vm_cursor_col = 0;
static unsigned char vm_text_attr = 0x07;
static unsigned char vm_text_normattr = 0x07;
static int vm_win_left = 1;
static int vm_win_top = 1;
static int vm_win_right = 80;
static int vm_win_bottom = 25;
static unsigned char vm_vsync_toggle = 0;
static int vm_initialized = 0;

static DosAsmVar asm_vars[MAX_ASM_VARS];
static int asm_var_count = 0;

static char inline_strs[MAX_INLINE_STRS][256];
static int inline_str_count = 0;

static void dos_ensure_init(void) {
    if (!vm_initialized) {
        dos_asm_reset();
        vm_initialized = 1;
    }
}

void dos_asm_reset(void) {
    memset(&vm_regs, 0, sizeof(vm_regs));
    memset(&vm_sregs, 0, sizeof(vm_sregs));
    memset(vm_vga_mem, 0, sizeof(vm_vga_mem));
    vm_regs.h.bl = WHITE;
    vm_sregs.ds = 0x1000;
    vm_sregs.cs = 0x1000;
    vm_sregs.ss = 0x1000;
    vm_sregs.es = 0xA000;
    vm_zero_flag = 0;
    vm_cursor_row = 0;
    vm_cursor_col = 0;
    vm_text_attr = 0x07;
    vm_text_normattr = 0x07;
    vm_win_left = 1;
    vm_win_top = 1;
    vm_win_right = 80;
    vm_win_bottom = 25;
    vm_vsync_toggle = 0;
    vm_initialized = 1;
}

static int ci_strcmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static int ci_starts_with(const char *s, const char *prefix) {
    while (*prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) return 0;
        s++;
        prefix++;
    }
    return 1;
}

/* ============================================================================
 * Renderizado de caracteres y píxeles emulados sobre libgraph3
 * ============================================================================ */

static void dos_draw_char(char c, int color, int use_color) {
    int old_color = lg_current_color;
    int old_horiz = lg_current_text_horiz;
    int old_vert = lg_current_text_vert;

    int char_w = textwidth("M");
    int char_h = textheight("M");
    if (char_w <= 0) char_w = 10;
    if (char_h <= 0) char_h = 18;

    if (c == '\r') {
        vm_cursor_col = 0;
    } else if (c == '\n') {
        vm_cursor_col = 0;
        vm_cursor_row++;
    } else if (c == '\b') {
        if (vm_cursor_col > 0) vm_cursor_col--;
    } else {
        if (use_color) setcolor(color & 0x0F);
        settextjustify(LEFT_TEXT, TOP_TEXT);
        char buf[2] = { c, '\0' };
        outtextxy(vm_cursor_col * char_w, vm_cursor_row * char_h, buf);
        vm_cursor_col++;
        int maxx = getmaxx();
        if (maxx > 0 && (vm_cursor_col + 1) * char_w > maxx) {
            vm_cursor_col = 0;
            vm_cursor_row++;
        }
    }

    setcolor(old_color);
    settextjustify(old_horiz, old_vert);
}

static const char *dos_resolve_dx_string(unsigned short dx_val) {
    if (dx_val >= 0xF000 && dx_val < 0xF000 + MAX_INLINE_STRS) {
        return inline_strs[dx_val - 0xF000];
    }
    if (dx_val >= 0xE000 && dx_val < 0xE000 + MAX_ASM_VARS) {
        int idx = dx_val - 0xE000;
        if (asm_vars[idx].is_str) return asm_vars[idx].str_val;
    }
    return NULL;
}

static void dos_draw_string(const char *s, int stop_at_dollar, int max_len, int color, int use_color) {
    if (!s) return;
    for (int i = 0; s[i] != '\0'; i++) {
        if (max_len >= 0 && i >= max_len) break;
        if (stop_at_dollar && s[i] == '$') break;
        dos_draw_char(s[i], color, use_color);
    }
}

/* ============================================================================
 * API clásica <dos.h>: pokeb/poke/peekb/peek e interrupciones int86/int86x
 * ============================================================================ */

void pokeb(unsigned short segment, unsigned short offset, unsigned char value) {
    dos_ensure_init();
    if (segment == 0xA000 && offset < 64000) {
        vm_vga_mem[offset] = value;
        int x = offset % 320;
        int y = offset / 320;
        putpixel(x, y, value & 0x0F);
    } else if (segment == 0xB800 && offset < 4000 && (offset % 2 == 0)) {
        int cell = offset / 2;
        vm_cursor_row = cell / 80;
        vm_cursor_col = cell % 80;
        dos_draw_char((char)value, WHITE, 0);
    }
}

void poke(unsigned short segment, unsigned short offset, unsigned short value) {
    pokeb(segment, offset, (unsigned char)(value & 0xFF));
    pokeb(segment, (unsigned short)(offset + 1), (unsigned char)((value >> 8) & 0xFF));
}

unsigned char peekb(unsigned short segment, unsigned short offset) {
    dos_ensure_init();
    if (segment == 0xA000 && offset < 64000) {
        return vm_vga_mem[offset];
    }
    return 0;
}

unsigned short peek(unsigned short segment, unsigned short offset) {
    return (unsigned short)peekb(segment, offset) |
           ((unsigned short)peekb(segment, (unsigned short)(offset + 1)) << 8);
}

void sound(unsigned int frequency) { (void)frequency; }
void nosound(void) {}

char *itoa(int value, char *str, int base) {
    if (!str || base < 2 || base > 36) return str;
    char *ptr = str;
    int neg = 0;
    unsigned int uval;

    if (value < 0 && base == 10) {
        neg = 1;
        uval = (unsigned int)(-(long)value);
    } else {
        uval = (unsigned int)value;
    }

    do {
        unsigned int rem = uval % (unsigned int)base;
        *ptr++ = (rem < 10) ? (char)('0' + rem) : (char)('a' + (rem - 10));
        uval /= (unsigned int)base;
    } while (uval > 0);

    if (neg) *ptr++ = '-';
    *ptr = '\0';

    /* Invertir la cadena en su lugar */
    for (char *a = str, *b = ptr - 1; a < b; a++, b--) {
        char tmp = *a;
        *a = *b;
        *b = tmp;
    }
    return str;
}

void dos_sleep(unsigned int seconds) {
    if (lg_window) {
        delay((int)(seconds * 1000u));
    } else {
        sleep(seconds);
    }
}

void dos_randomize(void) {
    srand((unsigned int)time(NULL));
}

int dos_random(int n) {
    return (n > 0) ? (rand() % n) : 0;
}

static int mouse_bounds_set_x = 0;
static int mouse_bounds_set_y = 0;
static int mouse_min_x = 0, mouse_max_x = 639;
static int mouse_min_y = 0, mouse_max_y = 479;

static void dos_apply_video_mode(unsigned char mode) {
    vm_cursor_row = 0;
    vm_cursor_col = 0;
    switch (mode) {
        case 0x00: case 0x01:
        case 0x04: case 0x05:
        case 0x0D: case 0x13:
            memset(vm_vga_mem, 0, sizeof(vm_vga_mem));
            lg_set_resolution(320, 200);
            break;
        case 0x06: case 0x0E:
            lg_set_resolution(640, 200);
            break;
        case 0x0F: case 0x10:
            lg_set_resolution(640, 350);
            break;
        case 0x6A:
            lg_set_resolution(800, 600);
            break;
        case 0x02: case 0x03: case 0x07:
        case 0x11: case 0x12:
        default:
            lg_set_resolution(640, 480);
            break;
    }
}

static void dos_apply_vesa_mode(unsigned short vesa_mode) {
    unsigned short m = vesa_mode & 0x01FF;
    vm_cursor_row = 0;
    vm_cursor_col = 0;
    switch (m) {
        case 0x100: lg_set_resolution(640, 400); break;
        case 0x101: lg_set_resolution(640, 480); break;
        case 0x102:
        case 0x103: lg_set_resolution(800, 600); break;
        case 0x104:
        case 0x105: lg_set_resolution(1024, 768); break;
        case 0x106:
        case 0x107: lg_set_resolution(1280, 1024); break;
        default:    lg_set_resolution(640, 480); break;
    }
}

static int dos_handle_interrupt(int intno, union REGS *regs, struct SREGS *sregs) {
    (void)sregs;
    dos_ensure_init();

    if (intno == 0x10) {
        unsigned char ah = regs->h.ah;
        if (regs->x.ax == 0x4F02) {
            dos_apply_vesa_mode(regs->x.bx);
            regs->x.ax = 0x004F;
        } else if (ah == 0x00) {
            dos_apply_video_mode(regs->h.al);
        } else if (ah == 0x02) {
            vm_cursor_row = regs->h.dh;
            vm_cursor_col = regs->h.dl;
        } else if (ah == 0x03) {
            regs->h.dh = (unsigned char)vm_cursor_row;
            regs->h.dl = (unsigned char)vm_cursor_col;
        } else if (ah == 0x09 || ah == 0x0A) {
            int count = (regs->x.cx > 0) ? regs->x.cx : 1;
            int save_col = vm_cursor_col;
            int save_row = vm_cursor_row;
            for (int i = 0; i < count; i++) {
                dos_draw_char((char)regs->h.al, regs->h.bl, ah == 0x09);
            }
            vm_cursor_col = save_col;
            vm_cursor_row = save_row;
        } else if (ah == 0x0C) {
            int x = regs->x.cx;
            int y = regs->x.dx;
            int color = regs->h.al;
            putpixel(x, y, color);
            if (x >= 0 && x < 320 && y >= 0 && y < 200) {
                vm_vga_mem[y * 320 + x] = (unsigned char)color;
            }
        } else if (ah == 0x0D) {
            int x = regs->x.cx;
            int y = regs->x.dx;
            regs->h.al = (x >= 0 && x < 320 && y >= 0 && y < 200) ? vm_vga_mem[y * 320 + x] : 0;
        } else if (ah == 0x0E) {
            dos_draw_char((char)regs->h.al, regs->h.bl, 1);
        } else if (ah == 0x13) {
            vm_cursor_row = regs->h.dh;
            vm_cursor_col = regs->h.dl;
            const char *str = dos_resolve_dx_string(regs->x.dx);
            if (!str) str = dos_resolve_dx_string(regs->x.bx);
            dos_draw_string(str, 0, regs->x.cx > 0 ? regs->x.cx : -1, regs->h.bl, 1);
        }
    } else if (intno == 0x13) {
        if (regs->h.ah == 0x00 && regs->h.al == 0x00) {
            dos_apply_video_mode(0x13);
        }
    } else if (intno == 0x16) {
        unsigned char ah = regs->h.ah;
        if (ah == 0x00 || ah == 0x10) {
            int k = getch();
            if (k == 0) {
                int sc = getch();
                regs->h.ah = (unsigned char)sc;
                regs->h.al = 0;
            } else if (k == 27) {
                regs->h.ah = 1;
                regs->h.al = 27;
            } else if (k == 13) {
                regs->h.ah = 28;
                regs->h.al = 13;
            } else if (k == 8) {
                regs->h.ah = 14;
                regs->h.al = 8;
            } else if (k == 9) {
                regs->h.ah = 15;
                regs->h.al = 9;
            } else if (k == ' ') {
                regs->h.ah = 57;
                regs->h.al = ' ';
            } else {
                regs->h.ah = 0;
                regs->h.al = (unsigned char)k;
            }
        } else if (ah == 0x01 || ah == 0x11) {
            int ready = kbhit();
            regs->x.ax = ready ? 1 : 0;
            if (ready) regs->x.flags &= (unsigned short)~(1u << 6);
            else       regs->x.flags |= (unsigned short)(1u << 6);
        } else if (ah == 0x02 || ah == 0x12) {
            SDL_Keymod mod = SDL_GetModState();
            unsigned char mask = 0;
            if (mod & SDL_KMOD_RSHIFT) mask |= 0x01;
            if (mod & SDL_KMOD_LSHIFT) mask |= 0x02;
            if (mod & SDL_KMOD_CTRL)   mask |= 0x04;
            if (mod & SDL_KMOD_ALT)    mask |= 0x08;
            if (mod & SDL_KMOD_SCROLL) mask |= 0x10;
            if (mod & SDL_KMOD_NUM)    mask |= 0x20;
            if (mod & SDL_KMOD_CAPS)   mask |= 0x40;
            regs->h.al = mask;
            regs->h.ah = 0;
        }
    } else if (intno == 0x21) {
        unsigned char ah = regs->h.ah;
        if (ah == 0x02) {
            dos_draw_char((char)regs->h.dl, lg_current_color, 0);
        } else if (ah == 0x09) {
            const char *str = dos_resolve_dx_string(regs->x.dx);
            dos_draw_string(str, 1, -1, lg_current_color, 0);
        }
    } else if (intno == 0x33) {
        unsigned short ax = regs->x.ax;
        if (ax == 0x0000) {
            mouse_bounds_set_x = 0;
            mouse_bounds_set_y = 0;
            regs->x.ax = 0xFFFF;
            regs->x.bx = 2;
        } else if (ax == 0x0001) {
            if (lg_window) SDL_ShowCursor();
        } else if (ax == 0x0002) {
            if (lg_window) SDL_HideCursor();
        } else if (ax == 0x0003) {
            if (lg_window) {
                lg_update_screen();
                lg_procesar_eventos();
                SDL_Delay(5);
            }
            float lx = 0.0f, ly = 0.0f;
            SDL_MouseButtonFlags btns = SDL_GetMouseState(&lx, &ly);
            if (lg_renderer) {
                float rx = lx, ry = ly;
                SDL_RenderCoordinatesFromWindow(lg_renderer, lx, ly, &rx, &ry);
                lx = rx;
                ly = ry;
            }
            int mx = (int)lx;
            int my = (int)ly;
            if (mouse_bounds_set_x) {
                if (mx < mouse_min_x) mx = mouse_min_x;
                if (mx > mouse_max_x) mx = mouse_max_x;
            }
            if (mouse_bounds_set_y) {
                if (my < mouse_min_y) my = mouse_min_y;
                if (my > mouse_max_y) my = mouse_max_y;
            }
            lg_mouse_x = mx;
            lg_mouse_y = my;
            unsigned short bmask = 0;
            if (btns & SDL_BUTTON_LMASK) bmask |= 1;
            if (btns & SDL_BUTTON_RMASK) bmask |= 2;
            regs->x.bx = bmask;
            regs->x.cx = (unsigned short)mx;
            regs->x.dx = (unsigned short)my;
        } else if (ax == 0x0004) {
            if (lg_window) {
                SDL_WarpMouseInWindow(lg_window, (float)regs->x.cx, (float)regs->x.dx);
            }
        } else if (ax == 0x0007) {
            mouse_bounds_set_x = 1;
            mouse_min_x = (int)regs->x.cx;
            mouse_max_x = (int)regs->x.dx;
        } else if (ax == 0x0008) {
            mouse_bounds_set_y = 1;
            mouse_min_y = (int)regs->x.cx;
            mouse_max_y = (int)regs->x.dx;
        }
    }
    return (int)regs->x.ax;
}

int int86(int intno, union REGS *inregs, union REGS *outregs) {
    union REGS tmp;
    if (inregs) tmp = *inregs;
    else memset(&tmp, 0, sizeof(tmp));
    int ret = dos_handle_interrupt(intno, &tmp, &vm_sregs);
    if (outregs) *outregs = tmp;
    return ret;
}

int int86x(int intno, union REGS *inregs, union REGS *outregs, struct SREGS *segregs) {
    union REGS tmp;
    struct SREGS stmp = vm_sregs;
    if (inregs) tmp = *inregs;
    else memset(&tmp, 0, sizeof(tmp));
    if (segregs) stmp = *segregs;
    int ret = dos_handle_interrupt(intno, &tmp, &stmp);
    if (outregs) *outregs = tmp;
    return ret;
}

void geninterrupt(int intno) {
    dos_handle_interrupt(intno, &vm_regs, &vm_sregs);
}

/* ============================================================================
 * Vinculación de variables C/C++ y acceso directo a registros de la VM
 * ============================================================================ */

void dos_asm_bind_int(const char *name, int value) {
    if (!name) return;
    for (int i = 0; i < asm_var_count; i++) {
        if (ci_strcmp(asm_vars[i].name, name) == 0) {
            asm_vars[i].int_val = value;
            asm_vars[i].is_str = 0;
            return;
        }
    }
    if (asm_var_count < MAX_ASM_VARS) {
        snprintf(asm_vars[asm_var_count].name, sizeof(asm_vars[asm_var_count].name), "%s", name);
        asm_vars[asm_var_count].int_val = value;
        asm_vars[asm_var_count].str_val = NULL;
        asm_vars[asm_var_count].is_str = 0;
        asm_var_count++;
    }
}

void dos_asm_bind_str(const char *name, const char *str) {
    if (!name) return;
    for (int i = 0; i < asm_var_count; i++) {
        if (ci_strcmp(asm_vars[i].name, name) == 0) {
            asm_vars[i].str_val = str;
            asm_vars[i].is_str = 1;
            return;
        }
    }
    if (asm_var_count < MAX_ASM_VARS) {
        snprintf(asm_vars[asm_var_count].name, sizeof(asm_vars[asm_var_count].name), "%s", name);
        asm_vars[asm_var_count].int_val = 0;
        asm_vars[asm_var_count].str_val = str;
        asm_vars[asm_var_count].is_str = 1;
        asm_var_count++;
    }
}

static unsigned short *vm_reg16_ptr(const char *name) {
    if (ci_strcmp(name, "ax") == 0) return &vm_regs.x.ax;
    if (ci_strcmp(name, "bx") == 0) return &vm_regs.x.bx;
    if (ci_strcmp(name, "cx") == 0) return &vm_regs.x.cx;
    if (ci_strcmp(name, "dx") == 0) return &vm_regs.x.dx;
    if (ci_strcmp(name, "si") == 0) return &vm_regs.x.si;
    if (ci_strcmp(name, "di") == 0) return &vm_regs.x.di;
    if (ci_strcmp(name, "es") == 0) return &vm_sregs.es;
    if (ci_strcmp(name, "ds") == 0) return &vm_sregs.ds;
    if (ci_strcmp(name, "cs") == 0) return &vm_sregs.cs;
    if (ci_strcmp(name, "ss") == 0) return &vm_sregs.ss;
    return NULL;
}

static unsigned char *vm_reg8_ptr(const char *name) {
    if (ci_strcmp(name, "al") == 0) return &vm_regs.h.al;
    if (ci_strcmp(name, "ah") == 0) return &vm_regs.h.ah;
    if (ci_strcmp(name, "bl") == 0) return &vm_regs.h.bl;
    if (ci_strcmp(name, "bh") == 0) return &vm_regs.h.bh;
    if (ci_strcmp(name, "cl") == 0) return &vm_regs.h.cl;
    if (ci_strcmp(name, "ch") == 0) return &vm_regs.h.ch;
    if (ci_strcmp(name, "dl") == 0) return &vm_regs.h.dl;
    if (ci_strcmp(name, "dh") == 0) return &vm_regs.h.dh;
    return NULL;
}

void dos_asm_set_reg(const char *reg_name, unsigned short value) {
    dos_ensure_init();
    if (!reg_name) return;
    unsigned short *r16 = vm_reg16_ptr(reg_name);
    if (r16) { *r16 = value; return; }
    unsigned char *r8 = vm_reg8_ptr(reg_name);
    if (r8) { *r8 = (unsigned char)(value & 0xFF); }
}

unsigned short dos_asm_get_reg(const char *reg_name) {
    dos_ensure_init();
    if (!reg_name) return 0;
    unsigned short *r16 = vm_reg16_ptr(reg_name);
    if (r16) return *r16;
    unsigned char *r8 = vm_reg8_ptr(reg_name);
    if (r8) return *r8;
    return 0;
}

/* ============================================================================
 * Mini ensamblador / intérprete x86 de 16 bits para bloques asm {}
 * ============================================================================ */

typedef enum {
    OP_NONE = 0,
    OP_MOV, OP_ADD, OP_SUB, OP_INC, OP_DEC,
    OP_XOR, OP_AND, OP_OR, OP_SHL, OP_SHR, OP_CMP,
    OP_INT, OP_STOSB, OP_REP_STOSB,
    OP_LOOP, OP_JMP, OP_JZ, OP_JNZ, OP_NOP
} AsmOp;

typedef struct {
    AsmOp op;
    char dst[64];
    char src[256];
} AsmInsn;

typedef struct {
    char name[48];
    int target_idx;
} AsmLabel;

static int resolve_bgi_color_name(const char *s, int *out_val) {
    static const struct { const char *name; int val; } colors[] = {
        {"BLACK", BLACK}, {"BLUE", BLUE}, {"GREEN", GREEN}, {"CYAN", CYAN},
        {"RED", RED}, {"MAGENTA", MAGENTA}, {"BROWN", BROWN}, {"LIGHTGRAY", LIGHTGRAY},
        {"DARKGRAY", DARKGRAY}, {"LIGHTBLUE", LIGHTBLUE}, {"LIGHTGREEN", LIGHTGREEN},
        {"LIGHTCYAN", LIGHTCYAN}, {"LIGHTRED", LIGHTRED}, {"LIGHTMAGENTA", LIGHTMAGENTA},
        {"YELLOW", YELLOW}, {"WHITE", WHITE}, {NULL, 0}
    };
    for (int i = 0; colors[i].name != NULL; i++) {
        if (ci_strcmp(s, colors[i].name) == 0) {
            *out_val = colors[i].val;
            return 1;
        }
    }
    return 0;
}

static int parse_number_token(const char *tok, int *out_val) {
    if (!tok || !tok[0]) return 0;
    size_t len = strlen(tok);

    /* Carácter literal 'A' */
    if (len >= 3 && tok[0] == '\'' && tok[len - 1] == '\'') {
        if (tok[1] == '\\' && len >= 4) {
            if (tok[2] == 'n') *out_val = '\n';
            else if (tok[2] == 'r') *out_val = '\r';
            else if (tok[2] == 't') *out_val = '\t';
            else if (tok[2] == 'b') *out_val = '\b';
            else *out_val = (unsigned char)tok[2];
        } else {
            *out_val = (unsigned char)tok[1];
        }
        return 1;
    }

    /* Sufijo hexadecimal estilo Turbo C: 0Ch, 10h, 0A000h */
    if (len >= 2 && (tok[len - 1] == 'h' || tok[len - 1] == 'H') && isdigit((unsigned char)tok[0])) {
        char buf[64];
        if (len - 1 < sizeof(buf)) {
            memcpy(buf, tok, len - 1);
            buf[len - 1] = '\0';
            char *endp = NULL;
            long v = strtol(buf, &endp, 16);
            if (endp && *endp == '\0') { *out_val = (int)v; return 1; }
        }
    }

    /* Sufijo binario: 1010b */
    if (len >= 2 && (tok[len - 1] == 'b' || tok[len - 1] == 'B') && (tok[0] == '0' || tok[0] == '1')) {
        int valid = 1;
        for (size_t i = 0; i < len - 1; i++) {
            if (tok[i] != '0' && tok[i] != '1') { valid = 0; break; }
        }
        if (valid) {
            *out_val = (int)strtol(tok, NULL, 2);
            return 1;
        }
    }

    /* Prefijo 0x o decimal */
    if (isdigit((unsigned char)tok[0]) || (tok[0] == '-' && isdigit((unsigned char)tok[1]))) {
        char *endp = NULL;
        long v = strtol(tok, &endp, 0);
        if (endp && *endp == '\0') { *out_val = (int)v; return 1; }
    }

    return 0;
}

static unsigned short eval_operand(const char *op) {
    if (!op || !op[0]) return 0;

    /* Literal de cadena "..." -> registra en ring buffer */
    if (op[0] == '"') {
        int slot = inline_str_count % MAX_INLINE_STRS;
        inline_str_count++;
        size_t len = strlen(op);
        size_t copy_len = (len >= 2) ? len - 2 : 0;
        if (copy_len >= sizeof(inline_strs[slot])) copy_len = sizeof(inline_strs[slot]) - 1;
        memcpy(inline_strs[slot], op + 1, copy_len);
        inline_strs[slot][copy_len] = '\0';
        return (unsigned short)(0xF000 + slot);
    }

    unsigned short *r16 = vm_reg16_ptr(op);
    if (r16) return *r16;
    unsigned char *r8 = vm_reg8_ptr(op);
    if (r8) return *r8;

    int val = 0;
    if (parse_number_token(op, &val)) return (unsigned short)val;
    if (resolve_bgi_color_name(op, &val)) return (unsigned short)val;

    /* Variable vinculada mediante ASM_BIND_INT / ASM_BIND_STR */
    for (int i = 0; i < asm_var_count; i++) {
        if (ci_strcmp(asm_vars[i].name, op) == 0) {
            if (asm_vars[i].is_str) return (unsigned short)(0xE000 + i);
            return (unsigned short)asm_vars[i].int_val;
        }
    }

    return 0;
}

static int write_operand(const char *dst, unsigned short val) {
    /* Acceso a memoria VGA estilo es:[di], es:[bx], es:[offset] */
    if (strstr(dst, "[") != NULL) {
        unsigned short seg = vm_sregs.ds;
        const char *br = strchr(dst, '[');
        if (ci_starts_with(dst, "es:")) seg = vm_sregs.es;
        char inner[48];
        size_t ilen = 0;
        for (const char *p = br + 1; *p && *p != ']' && ilen < sizeof(inner) - 1; p++) {
            inner[ilen++] = *p;
        }
        inner[ilen] = '\0';
        unsigned short off = eval_operand(inner);
        pokeb(seg, off, (unsigned char)(val & 0xFF));
        return 1;
    }

    unsigned short *r16 = vm_reg16_ptr(dst);
    if (r16) { *r16 = val; return 1; }
    unsigned char *r8 = vm_reg8_ptr(dst);
    if (r8) { *r8 = (unsigned char)(val & 0xFF); return 1; }
    return 0;
}

/* Lee siguiente token del flujo asm, ignorando modificadores como byte/ptr/offset */
static int next_asm_token(const char **cursor, char *out, size_t out_cap) {
    const char *p = *cursor;
    while (*p) {
        while (*p && (isspace((unsigned char)*p) || *p == ',')) p++;
        if (*p == ';') {
            while (*p && *p != '\n') p++;
            continue;
        }
        break;
    }
    if (!*p) { *cursor = p; return 0; }

    size_t n = 0;
    if (*p == '"' || *p == '\'') {
        char quote = *p;
        out[n++] = *p++;
        while (*p && *p != quote && n < out_cap - 2) {
            if (*p == '\\' && p[1]) {
                out[n++] = *p++;
            }
            out[n++] = *p++;
        }
        if (*p == quote && n < out_cap - 1) out[n++] = *p++;
    } else {
        while (*p && !isspace((unsigned char)*p) && *p != ',' && *p != ';') {
            if (n < out_cap - 1) out[n++] = *p;
            if (*p == ':') {
                /* Mantener es:[di] junto si viene '[' inmediatamente después */
                if (p[1] == '[') { p++; continue; }
                p++;
                break;
            }
            p++;
        }
    }
    out[n] = '\0';
    *cursor = p;
    return 1;
}

static int next_asm_operand(const char **cursor, char *out, size_t out_cap) {
    while (next_asm_token(cursor, out, out_cap)) {
        if (ci_strcmp(out, "byte") == 0 || ci_strcmp(out, "word") == 0 ||
            ci_strcmp(out, "ptr") == 0 || ci_strcmp(out, "offset") == 0) {
            continue;
        }
        return 1;
    }
    return 0;
}

static AsmOp classify_opcode(const char *tok, int *arity) {
    struct { const char *name; AsmOp op; int arity; } table[] = {
        {"mov", OP_MOV, 2}, {"add", OP_ADD, 2}, {"sub", OP_SUB, 2},
        {"xor", OP_XOR, 2}, {"and", OP_AND, 2}, {"or", OP_OR, 2},
        {"shl", OP_SHL, 2}, {"shr", OP_SHR, 2}, {"cmp", OP_CMP, 2},
        {"inc", OP_INC, 1}, {"dec", OP_DEC, 1}, {"int", OP_INT, 1},
        {"loop", OP_LOOP, 1}, {"jmp", OP_JMP, 1},
        {"jz", OP_JZ, 1}, {"je", OP_JZ, 1},
        {"jnz", OP_JNZ, 1}, {"jne", OP_JNZ, 1},
        {"stosb", OP_STOSB, 0}, {"nop", OP_NOP, 0},
        {NULL, OP_NONE, 0}
    };
    for (int i = 0; table[i].name != NULL; i++) {
        if (ci_strcmp(tok, table[i].name) == 0) {
            *arity = table[i].arity;
            return table[i].op;
        }
    }
    return OP_NONE;
}

static int find_label(const AsmLabel *labels, int count, const char *name) {
    for (int i = 0; i < count; i++) {
        if (ci_strcmp(labels[i].name, name) == 0) return labels[i].target_idx;
    }
    return -1;
}

void dos_asm(const char *code) {
    if (!code) return;
    dos_ensure_init();

    AsmInsn insns[MAX_ASM_INSNS];
    AsmLabel labels[MAX_ASM_LABELS];
    int insn_count = 0;
    int label_count = 0;

    const char *cursor = code;
    char tok[256];

    while (insn_count < MAX_ASM_INSNS && next_asm_token(&cursor, tok, sizeof(tok))) {
        size_t tlen = strlen(tok);
        if (tlen > 1 && tok[tlen - 1] == ':') {
            if (label_count < MAX_ASM_LABELS) {
                tok[tlen - 1] = '\0';
                snprintf(labels[label_count].name, sizeof(labels[label_count].name), "%.47s", tok);
                labels[label_count].target_idx = insn_count;
                label_count++;
            }
            continue;
        }

        if (ci_strcmp(tok, "rep") == 0) {
            char next_tok[64];
            if (next_asm_token(&cursor, next_tok, sizeof(next_tok)) && ci_strcmp(next_tok, "stosb") == 0) {
                insns[insn_count].op = OP_REP_STOSB;
                insns[insn_count].dst[0] = '\0';
                insns[insn_count].src[0] = '\0';
                insn_count++;
            }
            continue;
        }

        int arity = 0;
        AsmOp op = classify_opcode(tok, &arity);
        if (op == OP_NONE) continue;

        AsmInsn *in = &insns[insn_count];
        in->op = op;
        in->dst[0] = '\0';
        in->src[0] = '\0';

        if (arity >= 1) next_asm_operand(&cursor, in->dst, sizeof(in->dst));
        if (arity >= 2) next_asm_operand(&cursor, in->src, sizeof(in->src));
        insn_count++;
    }

    int pc = 0;
    int steps = 0;
    while (pc >= 0 && pc < insn_count && steps < MAX_VM_STEPS) {
        steps++;
        AsmInsn *in = &insns[pc];
        unsigned short a, b, res;

        switch (in->op) {
            case OP_MOV:
                write_operand(in->dst, eval_operand(in->src));
                pc++;
                break;
            case OP_ADD:
                a = eval_operand(in->dst); b = eval_operand(in->src);
                res = (unsigned short)(a + b);
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_SUB:
                a = eval_operand(in->dst); b = eval_operand(in->src);
                res = (unsigned short)(a - b);
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_INC:
                res = (unsigned short)(eval_operand(in->dst) + 1);
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_DEC:
                res = (unsigned short)(eval_operand(in->dst) - 1);
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_XOR:
                res = (unsigned short)(eval_operand(in->dst) ^ eval_operand(in->src));
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_AND:
                res = (unsigned short)(eval_operand(in->dst) & eval_operand(in->src));
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_OR:
                res = (unsigned short)(eval_operand(in->dst) | eval_operand(in->src));
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_SHL:
                res = (unsigned short)(eval_operand(in->dst) << (eval_operand(in->src) & 0x0F));
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_SHR:
                res = (unsigned short)(eval_operand(in->dst) >> (eval_operand(in->src) & 0x0F));
                vm_zero_flag = (res == 0);
                write_operand(in->dst, res);
                pc++;
                break;
            case OP_CMP:
                a = eval_operand(in->dst); b = eval_operand(in->src);
                vm_zero_flag = (a == b);
                vm_regs.x.cflag = (a < b) ? 1 : 0;
                pc++;
                break;
            case OP_INT:
                dos_handle_interrupt((int)eval_operand(in->dst), &vm_regs, &vm_sregs);
                pc++;
                break;
            case OP_STOSB:
                pokeb(vm_sregs.es, vm_regs.x.di, vm_regs.h.al);
                vm_regs.x.di++;
                pc++;
                break;
            case OP_REP_STOSB:
                while (vm_regs.x.cx > 0) {
                    pokeb(vm_sregs.es, vm_regs.x.di, vm_regs.h.al);
                    vm_regs.x.di++;
                    vm_regs.x.cx--;
                }
                pc++;
                break;
            case OP_LOOP: {
                vm_regs.x.cx--;
                int target = find_label(labels, label_count, in->dst);
                pc = (vm_regs.x.cx != 0 && target >= 0) ? target : (pc + 1);
                break;
            }
            case OP_JMP: {
                int target = find_label(labels, label_count, in->dst);
                pc = (target >= 0) ? target : (pc + 1);
                break;
            }
            case OP_JZ: {
                int target = find_label(labels, label_count, in->dst);
                pc = (vm_zero_flag && target >= 0) ? target : (pc + 1);
                break;
            }
            case OP_JNZ: {
                int target = find_label(labels, label_count, in->dst);
                pc = (!vm_zero_flag && target >= 0) ? target : (pc + 1);
                break;
            }
            default:
                pc++;
                break;
        }
    }
}

/* ============================================================================
 * Compatibilidad clásica con <conio.h>
 * ============================================================================ */

int getche(void) {
    int ch = getch();
    if (ch >= 32 && ch <= 126) {
        putch(ch);
    }
    return ch;
}

void clrscr(void) {
    dos_ensure_init();
    vm_cursor_col = vm_win_left - 1;
    vm_cursor_row = vm_win_top - 1;
    if (lg_window) {
        cleardevice();
    } else {
        printf("\033[2J\033[H");
        fflush(stdout);
    }
}

void clreol(void) {
    dos_ensure_init();
    if (lg_window && lg_renderer) {
        int cw = textwidth("M");
        int ch = textheight("M");
        if (cw <= 0) cw = 10;
        if (ch <= 0) ch = 18;
        int x1 = vm_cursor_col * cw;
        int y1 = vm_cursor_row * ch;
        int x2 = vm_win_right * cw - 1;
        int maxx = getmaxx();
        if (maxx > 0 && x2 > maxx) x2 = maxx;
        if (x2 >= x1) {
            int old_pat = lg_current_fill_pattern;
            int old_fc = lg_current_fill_color;
            setfillstyle(SOLID_FILL, lg_current_bkcolor);
            bar(x1, y1, x2, y1 + ch - 1);
            setfillstyle(old_pat, old_fc);
        }
    } else {
        printf("\033[K");
        fflush(stdout);
    }
}

void gotoxy(int x, int y) {
    dos_ensure_init();
    int cx = (x > 0) ? (x - 1) : 0;
    int cy = (y > 0) ? (y - 1) : 0;
    vm_cursor_col = (vm_win_left - 1) + cx;
    vm_cursor_row = (vm_win_top - 1) + cy;
    if (!lg_window) {
        printf("\033[%d;%dH", vm_cursor_row + 1, vm_cursor_col + 1);
        fflush(stdout);
    }
}

int wherex(void) {
    dos_ensure_init();
    int rel = vm_cursor_col - (vm_win_left - 1) + 1;
    return (rel > 0) ? rel : 1;
}

int wherey(void) {
    dos_ensure_init();
    int rel = vm_cursor_row - (vm_win_top - 1) + 1;
    return (rel > 0) ? rel : 1;
}

void textcolor(int newcolor) {
    dos_ensure_init();
    vm_text_attr = (unsigned char)((vm_text_attr & 0xF0) | (newcolor & 0x0F));
    setcolor(newcolor);
}

void textbackground(int newcolor) {
    dos_ensure_init();
    vm_text_attr = (unsigned char)((vm_text_attr & 0x0F) | ((newcolor & 0x07) << 4));
    setbkcolor(newcolor);
}

void textattr(int newattr) {
    dos_ensure_init();
    vm_text_attr = (unsigned char)(newattr & 0xFF);
    setcolor(newattr & 0x0F);
    setbkcolor((newattr >> 4) & 0x07);
}

void highvideo(void) {
    dos_ensure_init();
    textattr(vm_text_attr | 0x08);
}

void lowvideo(void) {
    dos_ensure_init();
    textattr(vm_text_attr & 0xF7);
}

void normvideo(void) {
    dos_ensure_init();
    textattr(vm_text_normattr);
}

void _setcursortype(int cur_t) {
    if (!lg_window) {
        if (cur_t == _NOCURSOR) {
            printf("\033[?25l");
        } else {
            printf("\033[?25h");
        }
        fflush(stdout);
    }
}

void window(int left, int top, int right, int bottom) {
    dos_ensure_init();
    if (left < 1 || top < 1 || right < left || bottom < top) return;
    vm_win_left = left;
    vm_win_top = top;
    vm_win_right = right;
    vm_win_bottom = bottom;
    vm_cursor_col = left - 1;
    vm_cursor_row = top - 1;
}

void gettextinfo(struct text_info *r) {
    dos_ensure_init();
    if (!r) return;
    r->winleft = (unsigned char)vm_win_left;
    r->wintop = (unsigned char)vm_win_top;
    r->winright = (unsigned char)vm_win_right;
    r->winbottom = (unsigned char)vm_win_bottom;
    r->attribute = vm_text_attr;
    r->normattr = vm_text_normattr;
    r->currmode = (unsigned char)C80;
    r->screenheight = 25;
    r->screenwidth = 80;
    r->curx = (unsigned char)wherex();
    r->cury = (unsigned char)wherey();
}

int ungetch(int ch) {
    if (lg_window) {
        lg_ungetch_key(ch);
        return ch;
    }
    return ungetc(ch, stdin);
}

int putch(int c) {
    dos_ensure_init();
    if (lg_window) {
        dos_draw_char((char)c, lg_current_color, 0);
    } else {
        putchar(c);
        fflush(stdout);
    }
    return c;
}

int cputs(const char *str) {
    if (!str) return 0;
    dos_ensure_init();
    if (lg_window) {
        dos_draw_string(str, 0, -1, lg_current_color, 0);
    } else {
        fputs(str, stdout);
        fflush(stdout);
    }
    return 0;
}

int cprintf(const char *format, ...) {
    if (!format) return 0;
    char buf[1024];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    cputs(buf);
    return n;
}

/* ============================================================================
 * Compatibilidad con <bios.h>, puertos E/S y fecha/hora <dos.h>
 * ============================================================================ */

int bioskey(int cmd) {
    dos_ensure_init();
    if (cmd == _KEYBRD_READY || cmd == _NKEYBRD_READY) {
        if (!kbhit()) return 0;
        if (lg_key_buffer == 0x10000) return 0x5000;
        return ((lg_key_buffer & 0xFF) << 8) | (lg_key_buffer & 0xFF);
    }
    union REGS r;
    memset(&r, 0, sizeof(r));
    r.h.ah = (unsigned char)(cmd & 0xFF);
    int86(0x16, &r, &r);
    return (int)r.x.ax;
}

unsigned int _bios_keybrd(unsigned int cmd) {
    return (unsigned int)bioskey((int)cmd);
}

unsigned char inportb(int portid) {
    dos_ensure_init();
    if (portid == 0x3DA) {
        if (lg_window) {
            lg_update_screen();
            lg_procesar_eventos();
        }
        vm_vsync_toggle ^= 0x09;
        return vm_vsync_toggle;
    }
    if (portid == 0x60) {
        if (kbhit()) return (unsigned char)(lg_key_buffer & 0x7F);
        return 0;
    }
    return 0;
}

void outportb(int portid, unsigned char value) {
    (void)portid;
    (void)value;
}

int inport(int portid) {
    return (int)inportb(portid) | ((int)inportb(portid + 1) << 8);
}

void outport(int portid, int value) {
    outportb(portid, (unsigned char)(value & 0xFF));
    outportb(portid + 1, (unsigned char)((value >> 8) & 0xFF));
}

void dos_getdate(struct date *datep) {
    if (!datep) return;
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (!lt) return;
    datep->da_year = lt->tm_year + 1900;
    datep->da_mon = (char)(lt->tm_mon + 1);
    datep->da_day = (char)lt->tm_mday;
}

void gettime(struct time *timep) {
    if (!timep) return;
    time_t now = time(NULL);
    struct tm *lt = localtime(&now);
    if (!lt) return;
    timep->ti_hour = (unsigned char)lt->tm_hour;
    timep->ti_min = (unsigned char)lt->tm_min;
    timep->ti_sec = (unsigned char)lt->tm_sec;
    timep->ti_hund = (unsigned char)((SDL_GetTicks() % 1000) / 10);
}

