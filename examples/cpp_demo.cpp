#include <libgraph3.h>
#include <string>
#include <vector>

int main() {
    /* RAII: abre la ventana y llama automáticamente a closegraph() al salir */
    libgraph3::ScopedGraph app(800, 520, std::string("Demo C++ Moderno - libgraph3"));

    std::string nombre = "Estudiante";
    bool foco_nombre = false;
    bool mostrar_poligono = true;
    int radio = 45;

    std::vector<int> poligono = {
        560, 140,
        680, 200,
        640, 320,
        480, 320,
        440, 200,
        560, 140
    };

    while (true) {
        if (kbhit() && getch() == 27) break;

        setbkcolor(COLOR(24, 28, 36));
        cleardevice();

        setcolor(WHITE);
        outtextxy(30, 25, std::string("Ejemplo en C++ con std::string, std::vector, bool y ScopedGraph"));

        setcolor(LIGHTGRAY);
        outtextxy(30, 75, std::string("Nombre:"));
        textfield(30, 100, 280, nombre, 32, &foco_nombre);

        checkbox(30, 160, std::string("Mostrar poligono (std::vector)"), &mostrar_poligono);
        slider(30, 220, 200, std::string("Radio del circulo"), &radio);

        if (button(30, 280, 200, 325, std::string("Saludar"))) {
            nombre = "Hola " + nombre;
        }

        setcolor(LIGHTGREEN);
        outtextxy(30, 365, "Hola, " + nombre + "!");

        /* Dibujo geométrico en el panel derecho */
        setcolor(YELLOW);
        circle(560, 240, radio + 15);

        if (mostrar_poligono) {
            setcolor(LIGHTCYAN);
            drawpoly(poligono);
        }

        delay(16);
    }

    return 0;
}
