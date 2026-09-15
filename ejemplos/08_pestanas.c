#include <libgraph3.h>
#include <stdio.h>

int main() {
    initwindow(800, 600, "08 - Pestañas (TabbedPane)");

    const char *tabs[] = {"Datos Personales", "Tabla de Alumnos", "Ajustes"};
    int current_tab = 0;

    /* Datos para la tabla de la segunda pestaña */
    const char *headers[] = {"ID", "Nombre", "Calificacion"};
    const char *data[] = {
        "1", "Ana Martinez", "95",
        "2", "Luis Gomez",   "73",
        "3", "Carlos Ruiz",  "58"
    };
    int sel_row = -1, sel_col = -1;

    /* Variable para un checkbox en la tercera pestaña */
    int modo_oscuro = 0;

    while (1) {
        if (kbhit() && getch() == 27) break; /* ESC para salir */

        cleardevice();
        
        /* Fondo base de la ventana */
        setbkcolor(DARKGRAY);
        cleardevice();

        /* Dibujar las pestañas en la parte superior */
        drawtabs(50, 50, 700, 40, tabs, 3, &current_tab);

        /* Dibujar el marco o panel blanco principal ("el form") */
        setfillstyle(SOLID_FILL, WHITE);
        bar(50, 90, 750, 500);
        setcolor(BLACK);
        rectangle(50, 90, 750, 500);

        /* Renderizar el contenido dependiendo de la pestaña activa */
        if (current_tab == 0) {
            /* Contenido de la Pestaña 1 */
            setcolor(BLUE);
            outtextxy(70, 120, "--- DATOS PERSONALES ---");
            setcolor(BLACK);
            outtextxy(70, 160, "Bienvenido al sistema de administracion.");
            
            if (button(70, 200, 250, 250, "Cargar Datos")) {
                outtextxy(70, 280, "Datos cargados (Simulacion)");
            }
        } 
        else if (current_tab == 1) {
            /* Contenido de la Pestaña 2 (Tabla) */
            setcolor(BLUE);
            outtextxy(70, 120, "--- TABLA DE ALUMNOS ---");
            drawtable(70, 150, 3, 3, 200, 40, headers, data, &sel_row, &sel_col);
        } 
        else if (current_tab == 2) {
            /* Contenido de la Pestaña 3 (Ajustes) */
            setcolor(BLUE);
            outtextxy(70, 120, "--- AJUSTES DEL SISTEMA ---");
            
            checkbox(70, 160, "Activar Modo Oscuro", &modo_oscuro);
            if (modo_oscuro) {
                setcolor(RED);
                outtextxy(70, 200, "(El modo oscuro aun no esta programado!)");
            }
        }

        delay(16);
    }

    closegraph();
    return 0;
}
