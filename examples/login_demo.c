#include <libgraph3.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    initwindow(500, 360, "Demo de Login - libgraph3");

    char usuario[64] = "";
    char clave[64] = "";
    int foco_usuario = 1;
    int foco_clave = 0;
    char mensaje[128] = "Ingresa tus credenciales y presiona Iniciar Sesion.";
    int color_mensaje = LIGHTGRAY;

    while (1) {
        setbkcolor(COLOR(30, 34, 42));
        cleardevice();

        setfillstyle(SOLID_FILL, COLOR(45, 50, 60));
        bar(40, 30, 460, 330);
        setcolor(LIGHTGRAY);
        rectangle(40, 30, 460, 330);

        setcolor(WHITE);
        outtextxy(170, 55, "INICIO DE SESION");

        setcolor(LIGHTGRAY);
        outtextxy(70, 100, "Usuario:");
        textfield(70, 125, 360, usuario, sizeof(usuario), &foco_usuario);

        setcolor(LIGHTGRAY);
        outtextxy(70, 170, "Contrasena:");
        passwordfield(70, 195, 360, clave, sizeof(clave), &foco_clave);

        int intentar_login = button(170, 245, 330, 285, "Iniciar Sesion");

        if (kbhit()) {
            int k = getch();
            if (k == 27) {
                break;
            } else if (k == 9) { /* Tab alterna foco entre Usuario y Contrasena */
                foco_usuario = !foco_usuario;
                foco_clave = !foco_usuario;
            } else if (k == 13) { /* Enter envia el formulario */
                intentar_login = 1;
            }
        }

        if (intentar_login) {
            if (strcmp(usuario, "admin") == 0 && strcmp(clave, "1234") == 0) {
                snprintf(mensaje, sizeof(mensaje), "Bienvenido, %s!", usuario);
                color_mensaje = LIGHTGREEN;
            } else {
                snprintf(mensaje, sizeof(mensaje), "Error: usa admin / 1234");
                color_mensaje = LIGHTRED;
            }
        }

        setcolor(color_mensaje);
        outtextxy(70, 300, mensaje);

        delay(16);
    }

    closegraph();
    return 0;
}
