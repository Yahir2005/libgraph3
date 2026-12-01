#include <libgraph3.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    initwindow(900, 620, "09 - Suite Completa de Componentes UI (libgraph3)");

    const char *tabs[] = {
        "1. Controles & Campos",
        "2. Listas, Combo & Arbol",
        "3. Scroll & Split Pane",
        "4. Desktop, Frames & Editor"
    };
    int active_tab = 0;

    const char *tb_items[] = { "Nuevo", "Abrir", "Guardar", "|", "Compilar", "Ejecutar", "|", "Salir" };

    /* Estado Pestaña 1 */
    char pass_buf[32] = "secreto123";
    int pass_focus = 0;
    char date_buf[16] = "30/11/2026";
    int date_focus = 0;
    char phone_buf[20] = "(238) 123-4567";
    int phone_focus = 0;
    int modo_oscuro = 0;
    const char *temas[] = { "Clasico BGI", "Swing Metal", "Moderno Azul" };
    int tema_sel = 1;
    int spin_val = 25;
    char notas_buf[512] = "Escribe aqui en el Text Area...\nSoporta multiples lineas y barra de desplazamiento.";
    int notas_scroll = 0;
    int notas_focus = 0;

    /* Estado Pestaña 2 */
    const char *lenguajes[] = {
        "C (ISO C11)", "C++ (ISO C++17)", "Turbo C++ 3.0",
        "Ensamblador x86", "Pascal", "Fortran", "Rust", "Python", "Go"
    };
    int list_sel = 2, list_scroll = 0;
    const char *resoluciones[] = { "320x200 (VGA 13h)", "640x480 (VGAHI)", "800x600 (SVGA)", "1024x768 (XGA)" };
    int combo_sel = 1, combo_open = 0;

    LGTreeNode arbol[] = {
        { "Proyecto libgraph3", 0, 1, 1 },
        { "include",            1, 1, 1 },
        { "libgraph3.h",        2, 0, 0 },
        { "graphics.h",         2, 0, 0 },
        { "dos.h",              2, 0, 0 },
        { "src",                1, 1, 1 },
        { "core.c",             2, 0, 0 },
        { "ui_containers.c",    2, 0, 0 },
        { "examples",           1, 1, 0 },
        { "09_suite_ui.c",      2, 0, 0 }
    };
    int tree_sel = 0, tree_scroll = 0;

    /* Estado Pestaña 3 */
    float split_ratio = 0.45f;
    LGScrollPane sp = { 560, 420, 0, 0 };
    int rich_scroll = 0;
    const char *rich_doc =
        "# Documentacion Text Pane\n"
        "Bienvenido al componente <b>Text Pane</b> de [blue]libgraph3[/blue].\n\n"
        "- Soporta texto en <b>negritas</b> y colores como [red]rojo[/red] o [green]verde[/green].\n"
        "- Ajuste automatico de palabras al ancho del contenedor.\n"
        "- Barra de desplazamiento integrada.\n\n"
        "[gray]Ideal para manuales interactivos, ayuda en pantalla y visores de notas.[/gray]";

    /* Estado Pestaña 4 */
    LGInternalFrame win_info = { 30, 130, 310, 220, 0, 0, 0, 0, 0, 0, 0, LG_LAYER_DEFAULT, 1, 0, 0, 0 };
    LGInternalFrame win_editor = { 360, 115, 500, 440, 0, 0, 0, 0, 0, 0, 0, LG_LAYER_PALETTE, 2, 0, 0, 0 };
    char code_buf[1024] =
        "#include <graphics.h>\n\n"
        "// Codigo editable en Editor Pane\n"
        "int main(void) {\n"
        "    int gd = DETECT, gm;\n"
        "    initgraph(&gd, &gm, \"\");\n"
        "    circle(320, 240, 80);\n"
        "    return 0;\n"
        "}";
    int code_scroll = 0, code_line = 1, code_focus = 0;

    char status_msg[128] = "Listo. Explora las 4 pestanas o presiona ESC para salir.";

    while (1) {
        setbkcolor(modo_oscuro ? COLOR(34, 38, 46) : COLOR(218, 223, 232));
        cleardevice();

        int tb_click = toolbar(10, 8, 880, 32, tb_items, 8);
        if (tb_click == 7) break;
        if (tb_click >= 0) {
            snprintf(status_msg, sizeof(status_msg), "Tool Bar: accion '%s' ejecutada.", tb_items[tb_click]);
        }

        drawtabs(10, 48, 880, 32, tabs, 4, &active_tab);

        if (active_tab == 0) {
            panel(10, 85, 440, 575, "Autenticacion, Formato y Opciones");
            setcolor(BLACK);
            outtextxy(28, 122, "Password Field:");
            passwordfield(28, 142, 260, pass_buf, sizeof(pass_buf), &pass_focus);

            outtextxy(28, 185, "Formatted Field (Fecha DD/MM/AAAA):");
            formattedfield(28, 205, 180, date_buf, sizeof(date_buf), LG_FMT_DATE, &date_focus);

            outtextxy(28, 248, "Formatted Mask (Telefono):");
            formattedfield_mask(28, 268, 200, phone_buf, sizeof(phone_buf), "(###) ###-####", &phone_focus);

            separator(28, 314, 390, 0);

            outtextxy(28, 328, "Toggle Button y Spinner:");
            togglebutton(28, 350, 185, 382, modo_oscuro ? "Modo Oscuro: ON" : "Modo Oscuro: OFF", &modo_oscuro);
            spinner(210, 352, 120, &spin_val, 0, 100, 5);

            separator(28, 398, 390, 0);
            outtextxy(28, 412, "Radio Buttons (Button Group):");
            buttongroup(28, 436, temas, 3, &tema_sel, 0);

            panel(455, 85, 890, 575, "Text Area Multilinea");
            textarea(472, 125, 872, 555, notas_buf, sizeof(notas_buf), &notas_scroll, &notas_focus);
        } else if (active_tab == 1) {
            panel(10, 85, 440, 575, "List y Combo Box");
            setcolor(BLACK);
            outtextxy(28, 125, "List (Seleccion desplazable):");
            listview(28, 148, 420, 340, lenguajes, 9, &list_sel, &list_scroll);

            separator(28, 358, 392, 0);
            outtextxy(28, 375, "Combo Box (Desplegable):");
            /* El Combo Box se dibuja al final del bloque para que su lista quede al frente */

            panel(455, 85, 890, 575, "Tree (Vista Jerarquica Expandible)");
            treeview(472, 125, 872, 555, arbol, 10, &tree_sel, &tree_scroll);

            combobox(28, 400, 280, resoluciones, 4, &combo_sel, &combo_open);
        } else if (active_tab == 2) {
            panel(10, 85, 890, 575, "Split Pane Redimensionable + Scroll Pane + Text Pane");
            int r1[4], r2[4];
            splitpane(24, 120, 876, 560, 1, &split_ratio, r1, r2);

            int ox = 0, oy = 0;
            begin_scrollpane(r1[0] + 4, r1[1] + 4, r1[2] - 4, r1[3] - 4, &sp, &ox, &oy);
            for (int row = 0; row < 12; row++) {
                char item[64];
                snprintf(item, sizeof(item), "Elemento desplazable #%d en lienzo virtual (560x420)", row + 1);
                setfillstyle(SOLID_FILL, (row % 2 == 0) ? COLOR(225, 236, 250) : COLOR(242, 245, 250));
                bar(ox + 10, oy + 10 + row * 32, ox + 530, oy + 36 + row * 32);
                setcolor(COLOR(30, 60, 110));
                rectangle(ox + 10, oy + 10 + row * 32, ox + 530, oy + 36 + row * 32);
                outtextxy(ox + 20, oy + 16 + row * 32, item);
            }
            end_scrollpane();

            textpane(r2[0] + 4, r2[1] + 4, r2[2] - 4, r2[3] - 4, rich_doc, &rich_scroll);
        } else if (active_tab == 3) {
            int desk_bounds[4] = { 10, 85, 890, 575 };
            desktoppane(desk_bounds[0], desk_bounds[1], desk_bounds[2], desk_bounds[3]);

            if (win_info.closed && button(24, 95, 190, 122, "Reabrir Info")) {
                win_info.closed = 0;
            }
            if (win_editor.closed && button(200, 95, 370, 122, "Reabrir Editor")) {
                win_editor.closed = 0;
            }

            layeredpane_begin(desk_bounds[0], desk_bounds[1], desk_bounds[2], desk_bounds[3]);
            LGInternalFrame *frames[2] = { &win_info, &win_editor };
            layeredpane_sort_frames(frames, 2);

            for (int f = 0; f < 2; f++) {
                int crect[4];
                layeredpane_set_layer(frames[f]->layer);
                if (frames[f] == &win_info) {
                    if (internalframe(&win_info, "Internal Frame - Inspector", desk_bounds, crect)) {
                        begin_clip_rect(crect[0], crect[1], crect[2], crect[3]);
                        setcolor(BLACK);
                        char lbuf[64];
                        snprintf(lbuf, sizeof(lbuf), "Linea actual editor: %d", code_line);
                        outtextxy(crect[0] + 10, crect[1] + 12, "Arrastra la barra de titulo!");
                        outtextxy(crect[0] + 10, crect[1] + 36, lbuf);
                        progressbar(crect[0] + 10, crect[1] + 70, crect[2] - 10, crect[1] + 96, spin_val);
                        end_clip_rect();
                    }
                } else {
                    if (internalframe(&win_editor, "Editor Pane (C/C++ Highlight)", desk_bounds, crect)) {
                        editorpane(crect[0] + 4, crect[1] + 4, crect[2] - 4, crect[3] - 4,
                                   code_buf, sizeof(code_buf), &code_scroll, &code_line, &code_focus);
                    }
                }
            }
            layeredpane_end();
        }

        setfillstyle(SOLID_FILL, COLOR(45, 52, 64));
        bar(0, 586, 900, 620);
        setcolor(WHITE);
        outtextxy(14, 595, status_msg);

        if (kbhit()) {
            int k = getch();
            if (k == 27) break;
        }

        delay(16);
    }

    closegraph();
    return 0;
}
