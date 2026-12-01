# Guía del Modo `--legacy`, Audio PC Speaker y Compatibilidad MS-DOS / Turbo C++

LibGraph3 permite compilar y ejecutar programas clásicos de **Turbo C / Borland C++ (MS-DOS)** en Linux y macOS 12+ prácticamente sin modificar el código original.

---

## 1. Compilación con `cgraph --legacy`

```bash
cgraph --legacy mi_programa_dos.c
cgraph --legacy MI_PROYECTO.CPP
```

Cuando se pasa `--legacy`, `cgraph` ejecuta automáticamente el pre-traductor **`cgraph-asm --legacy`** y ajusta las banderas del compilador (GCC y Clang/Apple Clang):

1. **Cabeceras insensibles a mayúsculas/minúsculas y rutas DOS:** Resuelve `#include <GRAPHICS.H>`, `#include "carpeta\util.h"` y similares (además `/usr/local/include/` instala enlaces simbólicos en mayúsculas).
2. **Firmas clásicas de `main` y constantes:** Convierte `void main()` / `main()` sin tipo a `int main()`, y `const N = 10;` a `const int N = 10;`.
3. **Inyección de `<legacy.h>`:** Provee `gets()`, `randomize()`, `random(n)`, `itoa()` y compatibilidad con punteros `far`/`near`/`huge`/`_Cdecl`.
4. **Bloques literales `asm { ... }`:** Traduce bloques ensamblador x86 (p. ej. `mov ax, 13h`, `int 10h`, `int 33h`, `mov ah, 0Ch`, escritura en `0xA000`/`0xB800`) al intérprete integrado `dos_asm(...)`.
5. **Extensión `.C` mayúscula:** En modo `--legacy`, los archivos `.C` se compilan como C (no como C++).
6. **Banderas tolerantes para código antiguo:** `-DLIBGRAPH3_LEGACY=1 -Wno-write-strings`, más `-fcommon -Wno-implicit-function-declaration -Wno-implicit-int -Wno-return-type` en C, y `-fpermissive` (GCC) / `-Wno-c++11-narrowing -Wno-null-conversion` (Clang) en C++.

---

## 2. Cabeceras Puente Incluidas

| Cabecera | Qué emula |
|---|---|
| `<graphics.h>` | API BGI completa (`initgraph`, `DETECT`, primitivas, rellenos, páginas, paleta, fuentes, viewports). |
| `<conio.h>` | `getch`, `getche`, `kbhit`, `ungetch`, `clrscr`, `clreol`, `gotoxy`, `wherex`, `wherey`, `textcolor`, `textbackground`, `textattr`, `highvideo`, `lowvideo`, `normvideo`, `_setcursortype`, `window`, `gettextinfo`, `putch`, `cputs`, `cprintf`. |
| `<dos.h>` | `delay`, `sleep`, `sound`, `nosound`, `int86`, `int86x`, `geninterrupt`, `union REGS`, `struct SREGS`, `pokeb`/`poke`/`peekb`/`peek`, `inportb`/`outportb` (incluye VSync en `0x3DA`), `getdate`, `gettime`, `dos_asm`, macro `ASM(...)`. |
| `<bios.h>` | `bioskey` y `_bios_keybrd` (`_KEYBRD_READ`, `_KEYBRD_READY`, `_KEYBRD_SHIFTSTATUS`, `_NKEYBRD_*`). |
| `<alloc.h>`, `<mem.h>` | `farmalloc`, `farfree`, `coreleft`, `farcoreleft`, `movmem`, `setmem`. |
| `<iostream.h>`, `<fstream.h>`, `<iomanip.h>` | Envoltorios pre-estándar C++ sin contaminar el espacio global con símbolos conflictivos (`left`, `copy`, etc.). |
| `<process.h>`, `<legacy.h>`, `<_null.h>`, `<_defs.h>` | Utilidades de proceso y definiciones clásicas de Borland. |

---

## 3. Sonido PC Speaker Real (`sound()` y `nosound()`)

En `<dos.h>` se implementa un sintetizador de onda cuadrada real sobre `SDL_AudioStream` (44.1 kHz, 16-bit):

```c
#include <graphics.h>
#include <dos.h>

int main(void) {
    int gd = DETECT, gm = 0;
    initgraph(&gd, &gm, "");

    sound(440);  /* La 4 (440 Hz) */
    delay(200);
    sound(554);  /* Do# 5 */
    delay(200);
    sound(659);  /* Mi 5 */
    delay(300);
    nosound();   /* Silencia el PC Speaker */

    closegraph();
    return 0;
}
```

* `sound(0)` equivale a `nosound()`.
* `closegraph()` detiene y libera el stream de audio automáticamente.
* `delay(ms)` actualiza la pantalla al entrar para que algoritmos paso a paso (p. ej. Bresenham punto a punto con `putpixel()` + `delay()`) se vean animarse en tiempo real.

---

## 4. Teclado DOS Completo (`getch()` y `bioskey()`)

`getch()` devuelve caracteres ASCII normales (incluyendo `a-z`, `A-Z`, `0-9`, `+`, `-`, `*`, `/`, signos de puntuación y teclas del teclado numérico) y usa el protocolo clásico de **dos bytes (`0` + scan code)** para teclas especiales:

| Tecla | Primer `getch()` | Segundo `getch()` (scan code) |
|---|---|---|
| Flecha Arriba / Abajo | `0` | `72` / `80` |
| Flecha Izquierda / Derecha | `0` | `75` / `77` |
| `Home` / `End` | `0` | `71` / `79` |
| `Page Up` / `Page Down` | `0` | `73` / `81` |
| `Insert` / `Delete` | `0` | `82` / `83` |
| `F1` .. `F10` | `0` | `59` .. `68` |
| `F11` / `F12` | `0` | `133` / `134` |
| `Enter` / `Esc` / `Backspace` / `Tab` | `13` / `27` / `8` / `9` | *(un solo byte)* |

Ejemplo estándar de lectura:
```c
int ch = getch();
if (ch == 0) {
    int sc = getch();
    if (sc == 72) { /* Arriba */ }
} else if (ch == '+' || ch == '-' || ch == 'f') {
    /* Acciones con teclas ASCII */
}
```

---

## 5. Bloques `asm {}` sin `cgraph`

Si compilas directamente con `gcc`/`g++` sin pasar por `cgraph`, usa la macro `ASM(...)` de `<dos.h>`:

```c
ASM(
    mov ax, 13h
    int 10h
);
```

Consulta los ejemplos funcionales:
* [examples/13_legacy_sonido_teclado.c](../examples/13_legacy_sonido_teclado.c) — PC Speaker + teclas extendidas DOS + animación con `delay()`.
* [examples/dos_asm_demo.c](../examples/dos_asm_demo.c) — Interrupciones `INT 10h`, `INT 33h` y memoria VGA `0xA000`.
