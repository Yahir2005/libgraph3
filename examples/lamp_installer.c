#include <libgraph3.h>
#include <stdio.h>

int main(void) {
    initwindow(700, 480, "Instalador LAMP / XAMPP - libgraph3");

    const char *tabs[] = {"Componentes", "Instalacion", "Resumen"};
    int active_tab = 0;

    int comp_apache = 1;
    int comp_mysql = 1;
    int comp_php = 1;
    int comp_phpmyadmin = 0;

    int progreso = 0;
    int instalando = 0;

    const char *headers[] = {"Paquete", "Version", "Estado"};
    const char *data[9];

    while (1) {
        if (kbhit()) {
            int k = getch();
            if (k == 27) break;
        }

        setbkcolor(COLOR(225, 230, 238));
        cleardevice();

        setcolor(COLOR(25, 45, 85));
        outtextxy(40, 20, "Asistente de Instalacion LAMP Stack (Demo UI)");

        drawtabs(40, 55, 620, 35, tabs, 3, &active_tab);

        setfillstyle(SOLID_FILL, WHITE);
        bar(40, 90, 660, 430);
        setcolor(DARKGRAY);
        rectangle(40, 90, 660, 430);

        if (active_tab == 0) {
            setcolor(BLACK);
            outtextxy(70, 120, "Selecciona los servicios a instalar:");

            setfillstyle(SOLID_FILL, DARKGRAY);
            bar(65, 150, 420, 315);
            checkbox(80, 165, "Apache HTTP Server (2.4)", &comp_apache);
            checkbox(80, 200, "MariaDB / MySQL Server", &comp_mysql);
            checkbox(80, 235, "PHP 8.x + Extensiones", &comp_php);
            checkbox(80, 270, "phpMyAdmin Web UI", &comp_phpmyadmin);

            if (button(480, 360, 630, 400, "Siguiente >")) {
                active_tab = 1;
            }
        } else if (active_tab == 1) {
            setcolor(BLACK);
            outtextxy(70, 125, "Progreso de instalacion:");
            progressbar(70, 165, 630, 200, progreso);

            if (instalando && progreso < 100) {
                progreso += 2;
                if (progreso >= 100) {
                    progreso = 100;
                    instalando = 0;
                }
            }

            setcolor(DARKGRAY);
            if (progreso == 0 && !instalando) {
                outtextxy(70, 225, "Presiona 'Instalar Ahora' para iniciar.");
            } else if (instalando) {
                outtextxy(70, 225, "Descargando y configurando paquetes...");
            } else {
                setcolor(GREEN);
                outtextxy(70, 225, "Instalacion completada con exito!");
            }

            if (!instalando && progreso < 100) {
                if (button(70, 360, 230, 400, "Instalar Ahora")) {
                    instalando = 1;
                }
            }
            if (progreso == 100) {
                if (button(480, 360, 630, 400, "Ver Resumen")) {
                    active_tab = 2;
                }
            }
        } else if (active_tab == 2) {
            setcolor(BLACK);
            outtextxy(70, 120, "Estado final de componentes:");

            data[0] = "Apache2";    data[1] = "2.4.58"; data[2] = comp_apache ? "Instalado" : "Omitido";
            data[3] = "MySQL";      data[4] = "8.0.36"; data[5] = comp_mysql ? "Instalado" : "Omitido";
            data[6] = "PHP";        data[7] = "8.3.4";  data[8] = comp_php ? "Instalado" : "Omitido";

            drawtable(70, 155, 3, 3, 180, 38, headers, data, NULL, NULL);

            if (button(480, 360, 630, 400, "Salir")) {
                break;
            }
        }

        delay(16);
    }

    closegraph();
    return 0;
}
