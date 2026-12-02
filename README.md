# libgraph3: BGI / `<graphics.h>` Moderno para Linux y macOS

**libgraph3** es una reimplementación moderna, ligera y acelerada por hardware de la clásica librería `graphics.h` (Borland Graphics Interface - BGI) de MS-DOS. Está construida en C puro utilizando **SDL 3** y **CMake**, diseñada para compilar y funcionar de manera nativa en **Linux** y **macOS 12+**, manteniendo retrocompatibilidad con Turbo C++ mientras suma componentes UI estilo Swing y soporte híbrido **WebUI (HTML/CSS/JS)**.

## 🚀 Motivación

La librería original `libgraph` (1.0.2) lleva abandonada desde 2006. Sus dependencias en SDL 1.2 y Guile, sumadas a su antiguo sistema de construcción *Autotools*, hacen que sea casi imposible instalarla en sistemas actuales sin múltiples errores de compilación (`-fcommon`, *undefined references*, etc.).

Este proyecto nace para ayudar a estudiantes de ingeniería de software y entusiastas de la programación a modernizar sus algoritmos y tareas clásicas. **libgraph3** reemplaza la emulación de software en RAM por aceleración gráfica directa en VRAM (GPU), manteniendo intacta la simplicidad de uso de la API original de Borland.

## ✨ Características Principales

* **100% Acelerada por Hardware (Anti-Flicker):** Las primitivas geométricas envían instrucciones directas a la tarjeta gráfica mediante SDL 3. Utiliza una textura persistente como memoria de video para garantizar **cero parpadeos** (*flickering*) en animaciones.
* **True Color y Retrocompatibilidad:** Utiliza la nueva macro `COLOR(r,g,b)` para renderizar millones de colores, mientras mantiene la compatibilidad 100% estricta con los clásicos colores DOS (`YELLOW`, `RED`, etc.) de Turbo C.
* **Resoluciones HD:** Soporte para resoluciones dinámicas mediante `initwindow(width, height)`.
* **Carga de Imágenes (Sprites):** Soporte para capturar y pegar porciones de la VRAM (`getimage` / `putimage`), y para cargar archivos gráficos externos (`readimagefile`) ideal para videojuegos retro.
* **Teclado Asíncrono y Protocolo DOS Completo:** `kbhit()`, `getch()` (incluyendo prefijo `0` + scan code para flechas y `F1-F12`) y `bioskey()`.
* **Sonido PC Speaker en SDL3:** Sintetizador de onda cuadrada real para `sound(freq)` y `nosound()` de `<dos.h>`.
* **Tipografía Dinámica e Independiente:** Motor de texto TrueType (`SDL3_ttf`) con escalado al vuelo. Descarga automáticamente una fuente libre durante la instalación, asegurando total portabilidad.
* **Suite UI Estilo Swing Integrada:** Más de 20 widgets y contenedores (`button`, `togglebutton`, `radiobutton`, `passwordfield`, `formattedfield`, `spinner`, `combobox`, `listview`, `treeview`, `toolbar`, `scrollpane`, `splitpane`, `desktoppane`, `internalframe`, `textpane`, `editorpane`, tablas y pestañas).
* **WebUI Híbrido (`<webui.h>`):** Permite construir interfaces en HTML/CSS/JS con puente bidireccional `window.LibGraph` ↔ C/C++. Por defecto usa un servidor HTTP local integrado + navegador del sistema (**0 dependencias extra**), y opcionalmente puede cargar el plugin separado `libgraph3_web` (CEF OSR) para renderizar la UI como textura dentro de la ventana SDL3.

---

## 🛠️ Instalación Rápida (Un Clic)

Todo el proceso de descarga de dependencias, compilación, e instalación en el sistema operativo ha sido automatizado en un único *script* inteligente. Soporta **Debian/Ubuntu, Fedora y macOS**.

Abre tu terminal y ejecuta:

```bash
# 1. Clonar el repositorio
git clone https://github.com/<TU_USUARIO>/libgraph3.git
cd libgraph3

# 2. Ejecutar el Instalador (por defecto sin CEF, ligero)
chmod +x install.sh
./install.sh

# Opcional: compilar e instalar también el plugin CEF OSR (libgraph3_web)
./install.sh --with-cef=/ruta/a/cef_binary
```

El instalador te preguntará si deseas bajar las dependencias (como `cmake`, `git` o herramientas X11/Wayland), descargará las fuentes necesarias, compilará la librería, instalará los binarios en tu sistema e inyectará el atajo universal de compilación.

---

## 💻 Guía de Uso

Ya no tienes que escribir pesadas instrucciones `gcc` incluyendo el motor de SDL.
Gracias a que `install.sh` registra un comando global en el sistema, para compilar cualquier código puedes usar simplemente:

```bash
# Para proyectos en C:
cgraph mi_programa.c

# Para proyectos en C++ (autodetecta .cpp/.cc/.cxx/.C o usa cgraph++):
cgraph mi_programa.cpp

# Compilar códigos clásicos de MS-DOS / Turbo C++ con modo --legacy:
cgraph --legacy mi_codigo_turboc.cpp
```
*Esto autocompletará el enlace y te entregará inmediatamente tu archivo ejecutable `./mi_programa`. La bandera `--legacy` activa el pre-procesado de compatibilidad en `cgraph-asm --legacy` (`<legacy.h>`, resolución de `#include` insensible a mayúsculas/minúsculas y rutas con `\`, conversión de `void main()` / `main()` sin tipo a `int main()`, `const X = ...` a `const int X = ...`, bloques `asm {}`, `gets()`, `randomize()`/`random()`), trata extensiones `.C` como C, pasa `-I` al directorio fuente y habilita `-DLIBGRAPH3_LEGACY=1 -Wno-write-strings` (más `-fcommon -Wno-implicit-function-declaration -Wno-implicit-int -Wno-return-type` en C, y `-fpermissive -Wno-conversion-null -Wno-narrowing` en C++).*

### Soporte Nativo para C++
Al incluir `<libgraph3.h>` desde C++, además de la API clásica en `extern "C"`, dispones automáticamente de:
* Sobrecargas directas para `std::string` (`initwindow`, `outtext`, `outtextxy`, `button`, `checkbox`, `slider`, `textfield`, `readimagefile`, `inputdialog_int`, `textwidth`, `textheight`).
* Sobrecargas para `std::vector<int>` en `drawpoly()` y `fillpoly()`, y punteros `bool*` en `checkbox()` y `textfield()`.
* Parámetro de título opcional en `initwindow(width, height)` y modo `COPY_PUT` opcional en `putimage(left, top, bitmap)`.
* Clase RAII `libgraph3::ScopedGraph` para inicializar y cerrar la ventana automáticamente al salir del ámbito.

### Compatibilidad MS-DOS / Turbo C++ (`<graphics.h>`, `<conio.h>`, `<dos.h>`, `<bios.h>`)
Incluyendo las cabeceras clásicas puedes compilar código heredado de Turbo C / Borland C++ sin reescribir su estructura:
* **Cabeceras puente incluidas** (con enlaces simbólicos en mayúsculas `GRAPHICS.H`, `CONIO.H`, `DOS.H`, etc. instalados en `/usr/local/include/`):
  * `<graphics.h>` / `<libgraph3.h>`: API BGI completa (primitivas rellenas, páginas de video, viewport, paleta EGA/VGA, fuentes y errores `gr*`).
  * `<conio.h>`: `getch`, `getche`, `kbhit`, `ungetch`, `clrscr`, `clreol`, `gotoxy`, `wherex`, `wherey`, `textcolor`, `textbackground`, `textattr`, `highvideo`, `lowvideo`, `normvideo`, `_setcursortype`, `window`, `gettextinfo`, `putch`, `cputs`, `cprintf`.
  * `<dos.h>`: `int86`, `int86x`, `geninterrupt`, `union REGS`, `struct SREGS`, `pokeb`/`poke`/`peekb`/`peek`, `getdate`, `gettime`, `sleep`, `delay`, `sound`/`nosound`, `randomize`/`random`, `itoa`, puertos E/S (`inportb`/`outportb`/`inport`/`outport`/`inp`/`outp`, con emulación de VSync en `0x3DA`) e intérprete de bloques `asm {}` (`INT 10h`, `INT 16h`, `INT 21h`, `INT 33h`, memoria VGA `0xA000` / texto `0xB800`).
  * `<bios.h>`: `bioskey` y `_bios_keybrd` (`_KEYBRD_READ`, `_KEYBRD_READY`, `_KEYBRD_SHIFTSTATUS`, `_NKEYBRD_*`).
  * `<alloc.h>`, `<mem.h>`, `<iomanip.h>`, `<iostream.h>`, `<fstream.h>`, `<process.h>`, `<_null.h>`, `<_defs.h>`, `<legacy.h>`: compatibilidad con memoria lejana (`far`/`near`/`huge`/`_Cdecl`, `farmalloc`/`farfree`/`coreleft`/`farcoreleft`), bloques de memoria (`movmem`/`setmem`), utilidades heredadas (`gets`, `randomize`, `random`, `itoa`) y cabeceras pre-estándar C++ sin contaminar el espacio global con símbolos de STL como `copy` o `left`.
* **Con `cgraph`:** Soporta bloques literales `asm { mov ah, 0Ch ... int 10h }` mediante el pre-traductor automático `cgraph-asm` (`cgraph-asm [--legacy] <entrada> <salida>`).
* **Con `gcc`/`g++` directo:** Usa la macro `ASM( ... )` o `dos_asm("...")` (consulta [examples/dos_asm_demo.c](examples/dos_asm_demo.c)).

### WebUI Híbrido (`<webui.h>` — HTML/CSS/JS + C/C++)
Con `<webui.h>` puedes controlar un lienzo BGI desde una interfaz moderna en HTML/CSS/JS con comunicación bidireccional segura en el hilo principal:
* **Por defecto (Opción C — `WEBUI_BACKEND_BROWSER`):** Servidor HTTP local (`127.0.0.1`, puerto efímero y token de sesión) + navegador del sistema. Cero dependencias extra y funciona en Linux, macOS 12+ y Windows sin configuración adicional.
* **Opcional (Opción A — `WEBUI_BACKEND_CEF`):** Plugin independiente `libgraph3_web.{so,dylib,dll}` compilado con `-DLIBGRAPH3_ENABLE_WEBUI=ON -DCEF_ROOT=...` y cargado dinámicamente cuando solicitas `WEBUI_BACKEND_CEF` o `LIBGRAPH3_WEB_BACKEND=cef`. `libgraph3.so` nunca enlaza contra `libcef`.
* Consulta la guía completa en [docs/WEBUI.md](docs/WEBUI.md) y los demos [examples/webui_hybrid_demo.c](examples/webui_hybrid_demo.c) y [examples/10_webui_archivos.c](examples/10_webui_archivos.c).

### Documentación Detallada y Directorio de Ejemplos
* **[docs/WEBUI.md](docs/WEBUI.md):** Guía completa de WebUI (Opción C por defecto, plugin CEF opcional, API C/JS, seguridad y variables de entorno).
* **[docs/COMPONENTES_UI.md](docs/COMPONENTES_UI.md):** Referencia y ejemplos de los componentes UI estilo Swing (formularios, árboles, scroll, split pane, MDI y editor C/C++).
* **[docs/MODO_LEGACY_DOS.md](docs/MODO_LEGACY_DOS.md):** Modo `--legacy`, bloques `asm {}`, audio PC Speaker (`sound()`/`nosound()`) y tabla de teclas extendidas DOS.
* **[examples/README.md](examples/README.md):** Catálogo completo de todos los ejemplos (`01_basico.c` .. `13_legacy_sonido_teclado.c`, `webui_hybrid_demo.c`, `login_demo.c`, `dos_asm_demo.c`, `cpp_demo.cpp`).

### Código Básico (Hola Mundo Gráfico)

```c
#include <libgraph3.h>

int main() {
    // 1. Inicializar ventana de 800x600
    initwindow(800, 600, "Mi Primer Juego");

    // 2. Colores y Dibujo
    setbkcolor(DARKGRAY);
    cleardevice();

    setcolor(COLOR(0, 255, 128)); // True Color
    circle(400, 300, 100);
    
    setfillstyle(SOLID_FILL, BLUE); // Clásico BGI
    floodfill(400, 300, COLOR(0, 255, 128));

    // 3. Interacción
    setcolor(WHITE);
    outtextxy(10, 10, "Presiona una tecla...");
    getch(); 

    closegraph();
    return 0;
}
```

---

## 📚 Referencia de la API (Funciones Portadas)

**Control del Sistema, Modos y Ventana Gráfica:**
* `detectgraph(int *graphdriver, int *graphmode)`, `initgraph(int *gd, int *gm, const char *path)`
* `initwindow(int width, int height, const char* title)` *(Modo Moderno)*
* `closegraph()`, `graphdefaults()`, `restorecrtmode()`
* `graphresult()`, `grapherrormsg(int errorcode)`
* `getgraphmode()`, `setgraphmode(int mode)`, `getmaxmode()`, `getdrivername()`, `getmodename(int mode_number)`, `getmoderange(int graphdriver, int *lomode, int *himode)`
* `setviewport(int left, int top, int right, int bottom, int clip)`, `clearviewport()`, `getviewsettings(struct viewporttype *viewport)`
* `setactivepage(int page)`, `setvisualpage(int page)`
* `getaspectratio(int *xasp, int *yasp)`, `setaspectratio(int xasp, int yasp)`
* `delay(int millis)`

**Lectura de Entorno y Estado:**
* `getmaxx()`, `getmaxy()`, `getmaxcolor()`
* `getx()`, `gety()`, `moveto(int x, int y)`, `moverel(int dx, int dy)`
* `getcolor()`, `getbkcolor()`
* `getlinesettings(struct linesettingstype *lineinfo)`, `getfillsettings(struct fillsettingstype *fillinfo)`
* `getarccoords(struct arccoordstype *arccoords)`
* `textwidth(const char *text)`, `textheight(const char *text)`

**Interacción (Teclado y Ratón):**
* `kbhit()`: Verifica si hay teclas en cola sin pausar el hilo.
* `getch()`, `getche()`, `ungetch(int ch)`
* `bioskey(int cmd)`, `_bios_keybrd(unsigned int cmd)` (`<bios.h>`)
* `mousex()`, `mousey()`, `ismouseclick()`, `clearmouseclick()`, `ismousedown()`

**Geometría y Relleno:**
* `putpixel(int x, int y, int color)`, `getpixel(int x, int y)`
* `line(int x1, int y1, int x2, int y2)`, `lineto(int x, int y)`, `linerel(int dx, int dy)`, `setlinestyle(int linestyle, unsigned int upattern, int thickness)`
* `rectangle(int left, int top, int right, int bottom)`
* `circle(int x, int y, int radius)`
* `ellipse(int x, int y, int stangle, int endangle, int xradius, int yradius)`, `fillellipse(int x, int y, int xradius, int yradius)`
* `arc(int x, int y, int stangle, int endangle, int radius)`, `pieslice(int x, int y, int stangle, int endangle, int radius)`, `sector(int x, int y, int stangle, int endangle, int xradius, int yradius)`
* `drawpoly(int numpoints, const int *polypoints)`, `fillpoly(int numpoints, const int *polypoints)`
* `bar(int left, int top, int right, int bottom)`, `bar3d(int left, int top, int right, int bottom, int depth, int topflag)`
* `floodfill(int x, int y, int border)`

**Colores, Paleta y Estilos:**
* `setcolor(int color)`, `setbkcolor(int color)`
* `setfillstyle(int pattern, int color)`
* `setpalette(int colornum, int color)`, `setallpalette(const struct palettetype *palette)`, `setrgbpalette(int colornum, int red, int green, int blue)`
* `getpalette(struct palettetype *palette)`, `getdefaultpalette()`, `getpalettesize()`
* `cleardevice()`
* Macro `COLOR(R, G, B)`

**Texto:**
* `outtext(const char *textstring)`, `outtextxy(int x, int y, const char *text)`
* `settextstyle(int font, int direction, int charsize)` (`HORIZ_DIR`, `VERT_DIR`, `DEFAULT_FONT`..`BOLD_FONT`, `USER_CHAR_SIZE`)
* `settextjustify(int horiz, int vert)`, `setusercharsize(int multx, int divx, int multy, int divy)`, `gettextsettings(struct textsettingstype *texttypeinfo)`

**Memoria Visual e Imágenes (Sprites):**
* `imagesize(int left, int top, int right, int bottom)`
* `getimage(int left, int top, int right, int bottom, void *bitmap)`
* `putimage(int left, int top, void *bitmap, int op)` (`COPY_PUT`, `XOR_PUT`, `OR_PUT`, `AND_PUT`, `NOT_PUT`)
* `readimagefile(const char *filename, int left, int top, int right, int bottom)` *(soporta separadores `/` y `\`)*

**Controles y Contenedores de Interfaz de Usuario (UI estilo Swing):**
* **Botones y Selección Simple:**
  * `button(left, top, right, bottom, text)`
  * `togglebutton(left, top, right, bottom, text, &active)`
  * `checkbox(x, y, text, &estado)`
  * `radiobutton(x, y, text, value, &group_selected)`
  * `buttongroup(x, y, options, num_options, &selected_index, horizontal)`
  * `toolbar(x, y, width, height, items, num_items)` *(usa `"|"` o `"-"` para separadores integrados)*
* **Entradas de Texto y Valores:**
  * `textfield(x, y, width, buffer, max_len, &is_focused)`
  * `passwordfield(x, y, width, buffer, max_len, &is_focused)`
  * `formattedfield(x, y, width, buffer, max_len, format_type, &is_focused)` (`LG_FMT_INTEGER`, `LG_FMT_DECIMAL`, `LG_FMT_DATE`, `LG_FMT_UPPER`, `LG_FMT_ALPHA`)
  * `formattedfield_mask(x, y, width, buffer, max_len, mask, &is_focused)` (`#` dígito, `A`/`U` letra, `*` alfanumérico)
  * `spinner(x, y, width, &value, min_val, max_val, step)`
  * `slider(x, y, len, text, &valor)`
  * `progressbar(left, top, right, bottom, porcentaje)`
  * `inputdialog_int(prompt)`
* ** Áreas de Texto y Editores:**
  * `textarea(left, top, right, bottom, buffer, max_len, &scroll_y, &is_focused)`
  * `textpane(left, top, right, bottom, markup_text, &scroll_y)` *(soporta `# Título`, `- lista`, `<b>...</b>`, `[red]`/`[blue]`/`[green]`/`[gray]`)*
  * `editorpane(left, top, right, bottom, buffer, max_len, &scroll_y, &cursor_line, &is_focused)` *(numeración de líneas y resaltado C/C++)*
* **Listas, Tablas y Árboles:**
  * `combobox(x, y, width, items, num_items, &selected_index, &is_open)`
  * `listview(left, top, right, bottom, items, num_items, &selected_index, &scroll_offset)`
  * `treeview(left, top, right, bottom, nodes, num_nodes, &selected_index, &scroll_offset)` (`LGTreeNode`)
  * `drawtable(x, y, rows, cols, w, h, headers, data, &sel_row, &sel_col)`
* **Contenedores, Paneles y Ventanas Internas (MDI):**
  * `panel(left, top, right, bottom, title)` y `separator(x, y, length, vertical)`
  * `drawtabs(x, y, total_width, tab_height, tabs, num_tabs, &active_tab)`
  * `scrollbar(x, y, length, vertical, &value, min_val, max_val, visible_amount)`
  * `begin_scrollpane(left, top, right, bottom, &pane, &origin_x, &origin_y)` / `end_scrollpane()` (`LGScrollPane`)
  * `splitpane(left, top, right, bottom, vertical_split, &ratio, first_rect4, second_rect4)`
  * `desktoppane(left, top, right, bottom)` y `internalframe(&frame, title, bounds_rect4, client_rect4)` (`LGInternalFrame`)
  * `layeredpane_begin(...)`, `layeredpane_set_layer(...)`, `layeredpane_sort_frames(...)`, `layeredpane_end()` (`LG_LAYER_*`)
* **Modo Retenido Opcional (sin bucle `while` manual):**
  * `ui_run()`, `ui_step()`, `ui_quit()`, `ui_reset()`, `ui_set_background()`, `ui_set_draw_callback()`, `ui_set_key_callback()`, `ui_set_visible()`, `ui_set_text()`, `ui_set_focus()`
  * Constructores declarativos `ui_add_panel`, `ui_add_label`, `ui_add_button`, `ui_add_togglebutton`, `ui_add_checkbox`, `ui_add_radiobutton`, `ui_add_buttongroup`, `ui_add_slider`, `ui_add_spinner`, `ui_add_progressbar`, `ui_add_textfield`, `ui_add_passwordfield`, `ui_add_formattedfield`, `ui_add_formattedfield_mask`, `ui_add_textarea`, `ui_add_combobox`, `ui_add_listview`, `ui_add_treeview`, `ui_add_toolbar`, `ui_add_textpane`, `ui_add_editorpane` (ver [examples/14_ui_sin_bucle.c](examples/14_ui_sin_bucle.c)).

**Audio PC Speaker (`<dos.h>`):**
* `sound(unsigned frequency)` y `nosound()`

**WebUI Híbrido (`<webui.h>`):**
* Ciclo de vida e introspección: `webui_init()`, `webui_init_ex(&cfg)`, `webui_close()`, `webui_unload()`, `webui_available()`, `webui_backend_available(backend)`, `webui_active_backend()`, `webui_is_ready()`, `webui_url()`, `webui_last_error()`
* Contenido y seguridad: `webui_set_root(dir)`, `webui_load(path)`, `webui_set_html(html)`, `webui_reload()`, `webui_eval(js)`
* Geometría y eventos: `webui_show()`, `webui_hide()`, `webui_set_position(x, y)`, `webui_set_size(w, h)`, `webui_get_bounds(&rect)`, `webui_is_visible()`, `webui_pump()`
* Puente JS ↔ C: `webui_bind(method, cb, userdata)`, `webui_unbind(method)`, `webui_on_message(cb, userdata)`, `webui_post(event, json)` *(y en JS: `LibGraph.invoke`, `LibGraph.message`, `LibGraph.on`)*
