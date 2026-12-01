/*
 * 12_ui_ide_mdi.c
 * ---------------
 * Ejemplo de escritorio MDI / mini-IDE con contenedores avanzados:
 * toolbar, splitpane, treeview, editorpane (resaltado C), textpane (markup),
 * begin_scrollpane/end_scrollpane, desktoppane, internalframe y layeredpane.
 *
 * Compilación:
 *   cgraph examples/12_ui_ide_mdi.c -o 12_ui_ide_mdi
 */

#include <libgraph3.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    initwindow(980, 620, "12 - Mini-IDE y Ventanas Internas MDI (libgraph3)");

    const char *tb_items[] = { "Nuevo", "Guardar", "|", "Docs", "Lienzo", "|", "Salir" };

    LGTreeNode files[] = {
        { "mi_proyecto",       0, 1, 1 },
        { "src",               1, 1, 1 },
        { "main.c",            2, 0, 0 },
        { "render.c",          2, 0, 0 },
        { "include",           1, 1, 1 },
        { "app.h",             2, 0, 0 },
        { "README.md",         1, 0, 0 }
    };
    int tree_sel = 2;
    int tree_scroll = 0;

    float split_ratio = 0.24f;

    char code_buf[1024] =
        "#include <libgraph3.h>\n"
        "\n"
        "int main(void) {\n"
        "    initwindow(640, 480, \"Demo\");\n"
        "    setcolor(LIGHTCYAN);\n"
        "    circle(320, 240, 90);\n"
        "    getch();\n"
        "    closegraph();\n"
        "    return 0;\n"
        "}\n";
    int code_scroll = 0;
    int code_line = 0;
    int code_focus = 0;

    const char *doc_markup =
        "# Guia Rapida\n"
        "- Arrastra el divisor entre arbol y editor\n"
        "- Haz clic en los archivos del <b>TreeView</b>\n"
        "- Arrastra las ventanas internas en el DesktopPane\n"
        "[blue]Tip:[/blue] Usa la barra superior para abrir o restaurar ventanas.\n"
        "[green]Estado:[/green] LayeredPane ordena el Z-order automaticamente.\n";
    int doc_scroll = 0;

    LGScrollPane canvas_sp = { 460, 320, 0, 0 };

    /* Posiciones iniciales dentro del DesktopPane (x >= 248, y >= 277) y misma capa para alternar foco */
    LGInternalFrame win_docs = { 262, 286, 330, 225, 0, 0, 0, 0, 0, 0, 0, LG_LAYER_DEFAULT, 1, 0, 0, 0 };
    LGInternalFrame win_prev = { 540, 318, 385, 240, 0, 0, 0, 0, 0, 0, 0, LG_LAYER_DEFAULT, 2, 0, 0, 0 };
    LGInternalFrame *frames[2] = { &win_docs, &win_prev };

    char status[128] = "Listo - arrastra las ventanas internas por su barra azul o usa Docs/Lienzo arriba.";

    int running = 1;
    while (running) {
        setbkcolor(COLOR(225, 230, 238));
        cleardevice();

        settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
        settextjustify(LEFT_TEXT, TOP_TEXT);

        int tb = toolbar(0, 0, 980, 36, tb_items, 7);
        if (tb == 0) {
            snprintf(code_buf, sizeof(code_buf), "/* Nuevo archivo */\n#include <libgraph3.h>\n");
            snprintf(status, sizeof(status), "Archivo reiniciado.");
        } else if (tb == 1) {
            snprintf(status, sizeof(status), "Guardado en memoria (%zu bytes).", strlen(code_buf));
        } else if (tb == 3) {
            win_docs.closed = 0;
            win_docs.minimized = 0;
            win_docs.z_order = (win_prev.z_order >= win_docs.z_order) ? (win_prev.z_order + 1) : (win_docs.z_order + 1);
            snprintf(status, sizeof(status), "Ventana 'Ayuda' al frente.");
        } else if (tb == 4) {
            win_prev.closed = 0;
            win_prev.minimized = 0;
            win_prev.z_order = (win_docs.z_order >= win_prev.z_order) ? (win_docs.z_order + 1) : (win_prev.z_order + 1);
            snprintf(status, sizeof(status), "Ventana 'Lienzo' al frente.");
        } else if (tb == 6) {
            running = 0;
        }

        /* SplitPane principal: izquierda = TreeView, derecha = Editor + Desktop MDI */
        int left_rect[4], right_rect[4];
        splitpane(8, 44, 972, 584, 1, &split_ratio, left_rect, right_rect);

        panel(left_rect[0], left_rect[1], left_rect[2], left_rect[3], "Explorador");
        if (treeview(left_rect[0] + 6, left_rect[1] + 24,
                     left_rect[2] - 6, left_rect[3] - 8,
                     files, 7, &tree_sel, &tree_scroll)) {
            snprintf(status, sizeof(status), "Seleccionado: %s", files[tree_sel].label);
        }

        /* Mitad superior derecha: EditorPane con resaltado C */
        int mid_y = right_rect[1] + 225;
        panel(right_rect[0], right_rect[1], right_rect[2], mid_y, "Editor C (EditorPane)");
        editorpane(right_rect[0] + 6, right_rect[1] + 24,
                   right_rect[2] - 6, mid_y - 6,
                   code_buf, sizeof(code_buf), &code_scroll, &code_line, &code_focus);

        /* Mitad inferior derecha: DesktopPane + InternalFrames ordenados con LayeredPane */
        int desk_bounds[4] = { right_rect[0], mid_y + 8, right_rect[2], right_rect[3] };
        desktoppane(desk_bounds[0], desk_bounds[1], desk_bounds[2], desk_bounds[3]);

        layeredpane_begin(desk_bounds[0], desk_bounds[1], desk_bounds[2], desk_bounds[3]);
        layeredpane_sort_frames(frames, 2);
        for (int i = 0; i < 2; ++i) {
            LGInternalFrame *f = frames[i];
            layeredpane_set_layer(f->layer);
            int client[4];
            if (f == &win_docs) {
                if (internalframe(f, "Ayuda (TextPane)", desk_bounds, client)) {
                    textpane(client[0] + 4, client[1] + 4, client[2] - 4, client[3] - 4,
                             doc_markup, &doc_scroll);
                }
            } else {
                if (internalframe(f, "Lienzo (ScrollPane)", desk_bounds, client)) {
                    int ox = 0, oy = 0;
                    begin_scrollpane(client[0] + 4, client[1] + 4,
                                     client[2] - 4, client[3] - 4,
                                     &canvas_sp, &ox, &oy);
                    setfillstyle(SOLID_FILL, COLOR(18, 28, 44));
                    bar(ox, oy, ox + canvas_sp.content_w, oy + canvas_sp.content_h);
                    setcolor(LIGHTCYAN);
                    circle(ox + 160, oy + 120, 75);
                    setcolor(YELLOW);
                    rectangle(ox + 260, oy + 60, ox + 420, oy + 210);
                    setcolor(WHITE);
                    outtextxy(ox + 20, oy + 20, "Contenido desplazable 460x320");
                    end_scrollpane();
                }
            }
        }
        layeredpane_end();

        /* Barra de estado */
        setfillstyle(SOLID_FILL, COLOR(30, 41, 59));
        bar(0, 590, 980, 620);
        setcolor(WHITE);
        settextjustify(LEFT_TEXT, CENTER_TEXT);
        outtextxy(12, 605, status);

        /* Leer ESC despues de editorpane para no consumir teclas de escritura */
        if (kbhit()) {
            int ch = getch();
            if (ch == 27) running = 0;
        }

        delay(16);
    }

    closegraph();
    return 0;
}
