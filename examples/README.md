# Catálogo de Ejemplos de LibGraph3

Todos los ejemplos pueden compilarse de dos maneras:

1. **Con CMake (todos a la vez):**
   ```bash
   cmake -S . -B build -DLIBGRAPH3_BUILD_EXAMPLES=ON
   cmake --build build -j
   ```
2. **Individualmente con `cgraph` (tras ejecutar `./install.sh`):**
   ```bash
   cgraph examples/09_suite_ui.c -o suite_ui
   ./suite_ui
   ```

---

## Gráficos BGI Clásicos e Interacción

| Archivo | Qué demuestra |
|---|---|
| [01_basico.c](01_basico.c) | Inicialización básica, primitivas geométricas y colores BGI. |
| [02_colores.c](02_colores.c) | Paleta clásica DOS y `COLOR(r, g, b)` True Color. |
| [03_texto.c](03_texto.c) | Motor TrueType, tamaños, fuentes y alineación (`settextstyle`, `settextjustify`). |
| [04_interaccion.c](04_interaccion.c) | Teclado asíncrono (`kbhit`/`getch`) y ratón (`mousex`/`mousey`/`ismouseclick`). |
| [06_avanzado.c](06_avanzado.c) | Sprites en VRAM (`getimage`/`putimage`), rellenos y animaciones sin parpadeo. |
| [cpp_demo.cpp](cpp_demo.cpp) | Uso nativo desde C++ con `std::string`, `std::vector` y `libgraph3::ScopedGraph`. |

## Interfaz Gráfica Estilo Swing (UI)

| Archivo | Qué demuestra |
|---|---|
| [05_interfaz_ui.c](05_interfaz_ui.c) | Controles esenciales: `button`, `checkbox`, `slider`, `progressbar`. |
| [07_tabla.c](07_tabla.c) | Tablas interactivas con `drawtable`. |
| [08_pestanas.c](08_pestanas.c) | Navegación por pestañas con `drawtabs`. |
| [09_suite_ui.c](09_suite_ui.c) | Recorrido completo en 4 pestañas por los 16 nuevos componentes estilo Swing. |
| [11_ui_formulario_validado.c](11_ui_formulario_validado.c) | Formulario práctico con `panel`, `separator`, `passwordfield`, `formattedfield`, `formattedfield_mask`, `buttongroup`, `togglebutton`, `spinner`, `combobox` y `textarea`. |
| [12_ui_ide_mdi.c](12_ui_ide_mdi.c) | Mini-IDE con `toolbar`, `splitpane`, `treeview`, `editorpane`, `textpane`, `begin_scrollpane`, `desktoppane`, `internalframe` y `layeredpane_*`. |
| [14_ui_sin_bucle.c](14_ui_sin_bucle.c) | **Modo Retenido (`ui_add_*` + `ui_run()`):** controles reactivos y vista previa BGI sin escribir ningún bucle `while` manual. |
| [login_demo.c](login_demo.c) | Ventana de inicio de sesión con entrada de texto y contraseña. |
| [lamp_installer.c](lamp_installer.c) | Asistente estilo instalador gráfico con widgets integrados. |

## WebUI Híbrido (HTML/CSS/JS + C/C++)

| Archivo | Qué demuestra |
|---|---|
| [webui_hybrid_demo.c](webui_hybrid_demo.c) | Canvas BGI animado + panel HTML en memoria (`webui_set_html`), puente `window.LibGraph` y telemetría C→JS. Usa Opción C por defecto o `--cef` para el plugin opcional CEF OSR. |
| [10_webui_archivos.c](10_webui_archivos.c) + [webui_app/](webui_app/) | Carga de aplicación web multiarchivo (`index.html`, `style.css`, `app.js`) con `webui_set_root()` y `webui_load()`, sincronización bidireccional de figuras BGI y soporte `--cef`. |

## Compatibilidad MS-DOS / Turbo C++ (`--legacy`)

| Archivo | Qué demuestra |
|---|---|
| [13_legacy_sonido_teclado.c](13_legacy_sonido_teclado.c) | Sintetizador PC Speaker (`sound()`/`nosound()`), teclado DOS extendido (`0 + scancode`, `+`, `-`, `f`, `F1`) y animación progresiva con `delay()`. |
| [dos_asm_demo.c](dos_asm_demo.c) | Interrupciones DOS (`INT 10h`, `INT 33h`), memoria VGA `0xA000` y bloques `asm {}` / `ASM(...)`. |
