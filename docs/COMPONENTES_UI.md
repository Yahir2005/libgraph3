# Guía de Componentes UI Estilo Swing en LibGraph3

LibGraph3 incluye una suite completa de controles y contenedores de interfaz gráfica en modo inmediato (sin callbacks complejos ni árboles de objetos pesados), declarados en [include/libgraph3.h](../include/libgraph3.h).

Todos los widgets se dibujan dentro del bucle principal del programa antes de `delay(16)` y responden automáticamente al ratón y teclado de SDL3.

> **Importante:** Si tu bucle lee `kbhit()` / `getch()` (por ejemplo para salir con `ESC` o cambiar foco con `TAB`), colócalo **después** de dibujar los campos de texto (`textfield`, `passwordfield`, `formattedfield`, `textarea`, `editorpane`) para no consumir las teclas antes de que los campos las lean.

---

## 1. Botones y Selección

| Función | Firma / Uso | Retorno |
|---|---|---|
| **Button** | `button(left, top, right, bottom, text)` | `1` al hacer clic. |
| **Toggle Button** | `togglebutton(left, top, right, bottom, text, int *active)` | `1` si cambió el estado (`*active` alterna `0`/`1`). |
| **Check Box** | `checkbox(x, y, text, int *estado)` *(en C++ acepta `bool*`)* | `1` si cambió. |
| **Radio Button** | `radiobutton(x, y, text, value, int *group_selected)` | `1` si se seleccionó `value`. |
| **Button Group** | `buttongroup(x, y, const char *options[], num_options, int *selected, int horizontal)` | `1` si cambió la selección. |
| **Tool Bar** | `toolbar(x, y, width, height, const char *items[], num_items)` | Índice del botón pulsado o `-1`. Usa `"|"` o `"-"` para insertar separadores visuales. |

---

## 2. Entradas de Texto y Valores Numéricos

| Componente | Función | Notas |
|---|---|---|
| **Text Field** | `textfield(x, y, width, buffer, max_len, &focused)` | Campo de texto de una línea con cursor, Backspace y soporte UTF-8 / ASCII. |
| **Password Field** | `passwordfield(x, y, width, buffer, max_len, &focused)` | Oculta el contenido con `*` manteniendo el texto real en `buffer`. |
| **Formatted Field** | `formattedfield(x, y, width, buffer, max_len, format_type, &focused)` | Filtra caracteres según `format_type`: `LG_FMT_INTEGER`, `LG_FMT_DECIMAL`, `LG_FMT_DATE`, `LG_FMT_UPPER`, `LG_FMT_ALPHA`. |
| **Formatted Field (Máscara)** | `formattedfield_mask(x, y, width, buffer, max_len, mask, &focused)` | Aplica una máscara literal (p. ej. `"(###) ###-####"`): `#` dígito, `A`/`U` letra (mayúscula), `*` alfanumérico, resto literal fijo. |
| **Spinner** | `spinner(x, y, width, &value, min_val, max_val, step)` | Selector numérico con botones `▲`/`▼` y límites. |
| **Slider** | `slider(x, y, len, text, &valor)` | Deslizador horizontal (`0..100`). |
| **Progress Bar** | `progressbar(left, top, right, bottom, porcentaje)` | Barra de progreso (`0..100`). |
| **Input Dialog** | `inputdialog_int(prompt)` | Cuadro modal para capturar un entero. |

---

## 3. Áreas de Texto, Texto Enriquecido y Editor de Código

### Text Area
```c
int textarea(int left, int top, int right, int bottom,
             char *buffer, int max_len, int *scroll_y, int *is_focused);
```
Soporta múltiples líneas (`Enter` inserta `\n`), desplazamiento vertical automático y barra de scroll integrada.

### Text Pane (Texto con Markup ligero)
```c
void textpane(int left, int top, int right, int bottom,
              const char *markup_text, int *scroll_y);
```
Etiquetas soportadas:
* `# Título` — encabezado destacado.
* `- Elemento` — viñeta de lista.
* `<b>texto</b>` — texto resaltado/negrita.
* `[red]...[/red]`, `[blue]...[/blue]`, `[green]...[/green]`, `[gray]...[/gray]` — colores inline.

### Editor Pane (Editor de código C/C++)
```c
int editorpane(int left, int top, int right, int bottom,
               char *buffer, int max_len, int *scroll_y,
               int *cursor_line, int *is_focused);
```
Incluye columna de números de línea, resaltado sintáctico de palabras clave de C/C++, comentarios, cadenas y directivas `#include`.

---

## 4. Listas, Desplegables, Tablas y Árboles

* **Combo Box:** `combobox(x, y, width, items, num_items, &selected_index, &is_open)`
  * *Consejo de dibujo:* Dibuja `combobox(...)` **al final del frame** cuando `is_open == 1` para que su lista desplegable se pinte encima de otros controles.
* **List View:** `listview(left, top, right, bottom, items, num_items, &selected_index, &scroll_offset)`
* **Table:** `drawtable(x, y, rows, cols, cell_w, cell_h, headers, data, &sel_row, &sel_col)`
* **Tree View:** `treeview(left, top, right, bottom, LGTreeNode nodes[], num_nodes, &selected_index, &scroll_offset)`

```c
typedef struct {
    const char *label;
    int depth;        /* Nivel de sangría: 0 raíz, 1 hijo, 2 nieto... */
    int has_children; /* 1 si muestra flecha expandir/colapsar */
    int expanded;     /* 1 abierto, 0 colapsado */
} LGTreeNode;
```

---

## 5. Contenedores, Scroll, Split Pane y Escritorio MDI

### Panel, Separator y Tabs
* `panel(left, top, right, bottom, title)` — marco agrupador con título opcional (`NULL` o `""` sin título).
* `separator(x, y, length, vertical)` — línea divisoria horizontal (`vertical=0`) o vertical (`vertical=1`).
* `drawtabs(x, y, total_width, tab_height, tabs, num_tabs, &active_tab)` — pestañas interactivas.

### Scroll Bar y Scroll Pane
```c
LGScrollPane pane = { 600, 420, 0, 0 }; /* content_w, content_h, scroll_x, scroll_y */
int ox = 0, oy = 0;

begin_scrollpane(20, 20, 320, 220, &pane, &ox, &oy);
    /* Dibuja relativo a (ox, oy); todo se recorta automáticamente al área visible */
    circle(ox + 150, oy + 120, 80);
end_scrollpane();
```
También puedes usar `scrollbar(...)` y `begin_clip_rect(...)` / `end_clip_rect()` de forma independiente.

### Split Pane
```c
float ratio = 0.35f;
int first[4], second[4]; /* { left, top, right, bottom } */
splitpane(10, 40, 890, 580, 1 /* 1=vertical, 0=horizontal */, &ratio, first, second);
```
Arrastrar la barra divisora actualiza `ratio` y recalcula ambos rectángulos al instante.

### Desktop Pane, Internal Frame y Layered Pane (MDI)
```c
LGInternalFrame win = { 40, 30, 320, 200, 0,0,0,0, 0,0,0, LG_LAYER_DEFAULT, 1, 0,0,0 };
LGInternalFrame *frames[] = { &win };
int desk[4] = { 20, 50, 880, 560 };

desktoppane(desk[0], desk[1], desk[2], desk[3]);
layeredpane_begin(desk[0], desk[1], desk[2], desk[3]);
layeredpane_sort_frames(frames, 1);

int client[4];
layeredpane_set_layer(win.layer);
if (internalframe(&win, "Ventana Interna", desk, client)) {
    /* Dibuja el contenido dentro de client[0..3] */
}
layeredpane_end();
```

Niveles Z predefinidos (`LG_LAYER_*`):
`LG_LAYER_DESKTOP (0)`, `LG_LAYER_DEFAULT (100)`, `LG_LAYER_PALETTE (200)`, `LG_LAYER_MODAL (300)`, `LG_LAYER_POPUP (400)`, `LG_LAYER_DRAG (500)`.

---

## 6. Modo Retenido Opcional (Sin bucle `while` manual: `ui_add_*` + `ui_run()`)

Si estás construyendo un formulario o aplicación de escritorio y **no quieres escribir manualmente** `while`, `cleardevice()`, `kbhit()`, foco con `TAB` ni cuidar el orden de `combobox`, puedes declarar tus widgets una vez y ceder el bucle a `ui_run()`:

```c
#include <libgraph3.h>

static void on_salir(void *ud) { (void)ud; ui_quit(); }

int main(void) {
    initwindow(520, 320, "Sin bucle while");
    int activo = 1, volumen = 60;
    char nombre[64] = "";

    int id_txt = ui_add_textfield(30, 40, 260, nombre, sizeof(nombre));
    ui_set_focus(id_txt);
    ui_add_checkbox(30, 90, "Activar sonido", &activo, NULL, NULL);
    ui_add_slider(30, 130, 200, "Volumen", &volumen, NULL, NULL);
    ui_add_progressbar(30, 175, 290, 200, &volumen);
    ui_add_button(30, 225, 150, 260, "Salir", on_salir, NULL);

    ui_run(); /* Maneja eventos, TAB, ESC, popups de combobox y redibujo */
    closegraph();
    return 0;
}
```

### API del Modo Retenido
* **Ciclo de vida y control:** `ui_run()`, `ui_step()`, `ui_quit()`, `ui_reset()`, `ui_set_background(color)`, `ui_set_draw_callback(cb, userdata)`, `ui_set_key_callback(cb, userdata)`.
* **Modificación dinámica:** `ui_set_visible(id, visible)`, `ui_set_text(id, text)`, `ui_set_focus(id)`.
* **Constructores (`ui_add_*`, devuelven `int widget_id`):** `ui_add_panel`, `ui_add_label`, `ui_add_separator`, `ui_add_button`, `ui_add_togglebutton`, `ui_add_checkbox`, `ui_add_radiobutton`, `ui_add_buttongroup`, `ui_add_slider`, `ui_add_spinner`, `ui_add_progressbar`, `ui_add_textfield`, `ui_add_passwordfield`, `ui_add_formattedfield`, `ui_add_formattedfield_mask`, `ui_add_textarea`, `ui_add_combobox`, `ui_add_listview`, `ui_add_treeview`, `ui_add_toolbar`, `ui_add_textpane`, `ui_add_editorpane`.

---

## 7. Ejemplos Relacionados

* [examples/09_suite_ui.c](../examples/09_suite_ui.c) — Recorrido completo en 4 pestañas por los 16 nuevos componentes.
* [examples/11_ui_formulario_validado.c](../examples/11_ui_formulario_validado.c) — Formulario real con validación, máscaras, contraseñas y progreso.
* [examples/12_ui_ide_mdi.c](../examples/12_ui_ide_mdi.c) — Mini-IDE con `toolbar`, `splitpane`, `treeview`, `editorpane`, `textpane`, `scrollpane`, `desktoppane` e `internalframe`.
* [examples/14_ui_sin_bucle.c](../examples/14_ui_sin_bucle.c) — Aplicación completa en **Modo Retenido** (`ui_add_*` + `ui_run()`) sin escribir ningún bucle `while`.
* [examples/login_demo.c](../examples/login_demo.c) — Pantalla de acceso con `textfield` y `passwordfield`.
