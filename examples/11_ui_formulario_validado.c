/*
 * 11_ui_formulario_validado.c
 * ---------------------------
 * Ejemplo práctico de formulario de registro utilizando los nuevos componentes
 * UI estilo Swing: panel, separator, textfield, passwordfield, formattedfield,
 * formattedfield_mask, buttongroup/radiobutton, togglebutton, spinner,
 * combobox, textarea y progressbar.
 *
 * Compilación:
 *   cgraph examples/11_ui_formulario_validado.c -o 11_ui_formulario_validado
 */

#include <libgraph3.h>
#include <stdio.h>
#include <string.h>

static void set_focus_index(int idx, int *f0, int *f1, int *f2, int *f3, int *f4, int *f5) {
    *f0 = (idx == 0);
    *f1 = (idx == 1);
    *f2 = (idx == 2);
    *f3 = (idx == 3);
    *f4 = (idx == 4);
    *f5 = (idx == 5);
}

int main(void) {
    initwindow(940, 620, "11 - Formulario Validado (UI Swing libgraph3)");

    char nombre[64] = "";
    int f_nombre = 1; /* Foco inicial listo para escribir */

    char clave[32] = "";
    int f_clave = 0;
    int mostrar_aviso = 0;

    char fecha[16] = ""; /* Formato DD/MM/AAAA: solo digitos, '/' automatico */
    int f_fecha = 0;

    char telefono[20] = ""; /* Mascara (###) ###-####: solo digitos */
    int f_tel = 0;

    char codigo[16] = "LG3";
    int f_codigo = 0;

    const char *planes[] = { "Estudiante", "Docente", "Pro" };
    int plan_sel = 0;

    int edad = 20;
    int notificaciones = 1;

    const char *sistemas[] = { "Linux (Ubuntu/Debian)", "Linux (Fedora)", "macOS 12+", "Windows" };
    int so_sel = 0;
    int so_open = 0;

    char bio[256] = "Proyecto grafico con libgraph3 y SDL3.";
    int bio_scroll = 0;
    int f_bio = 0;

    char estado[160] = "Escribe tu nombre, fecha (solo numeros DDMMAAAA) y telefono. TAB cambia de campo, ESC sale.";

    int running = 1;
    while (running) {
        /* Calcular porcentaje de llenado */
        int score = 0;
        if (strlen(nombre) >= 3) score += 25;
        if (strlen(clave) >= 6) score += 25;
        if (strlen(fecha) >= 10) score += 25;
        if (strlen(telefono) >= 14) score += 25;

        setbkcolor(COLOR(238, 242, 247));
        cleardevice();

        /* Encabezado */
        setfillstyle(SOLID_FILL, COLOR(24, 52, 92));
        bar(0, 0, 940, 50);
        settextstyle(SMALL_FONT, HORIZ_DIR, 6); /* 18px */
        settextjustify(LEFT_TEXT, CENTER_TEXT);
        setcolor(WHITE);
        outtextxy(20, 25, "Registro de Usuario - Componentes UI Validados");

        /* Estilo compacto y limpio para etiquetas (12px) */
        settextstyle(DEFAULT_FONT, HORIZ_DIR, 1);
        settextjustify(LEFT_TEXT, TOP_TEXT);

        /* ================= Columna izquierda: Datos de cuenta ================= */
        panel(20, 66, 460, 540, "Datos de Cuenta");

        setcolor(BLACK);
        outtextxy(38, 102, "Nombre completo:");
        textfield(38, 122, 402, nombre, sizeof(nombre), &f_nombre);

        outtextxy(38, 164, "Contrasena (min. 6 caracteres):");
        passwordfield(38, 184, 402, clave, sizeof(clave), &f_clave);

        separator(38, 228, 402, 0);

        outtextxy(38, 240, "Fecha (DD/MM/AAAA):");
        formattedfield(38, 260, 194, fecha, sizeof(fecha), LG_FMT_DATE, &f_fecha);

        outtextxy(248, 240, "Codigo (MAYUS):");
        formattedfield(248, 260, 192, codigo, sizeof(codigo), LG_FMT_UPPER, &f_codigo);

        outtextxy(38, 304, "Telefono (###) ###-####:");
        formattedfield_mask(38, 324, 250, telefono, sizeof(telefono), "(###) ###-####", &f_tel);

        outtextxy(304, 304, "Edad:");
        spinner(304, 325, 136, &edad, 12, 99, 1);

        separator(38, 368, 402, 0);

        outtextxy(38, 380, "Tipo de perfil:");
        buttongroup(38, 404, planes, 3, &plan_sel, 1);

        togglebutton(38, 444, 260, 478,
                     notificaciones ? "Alertas: ACTIVAS" : "Alertas: APAGADAS",
                     &notificaciones);

        setcolor(DARKGRAY);
        outtextxy(38, 496, "Tip: Fecha y Telefono aceptan digitos (formato automatico).");

        /* ================= Columna derecha: Preferencias y notas ============== */
        panel(480, 66, 920, 540, "Entorno y Resumen");

        setcolor(BLACK);
        outtextxy(498, 102, "Sistema operativo:");

        /* Dibujar textarea y botones antes que el combobox para que su menu quede encima */
        outtextxy(498, 166, "Notas / Biografia:");
        textarea(498, 186, 902, 342, bio, sizeof(bio), &bio_scroll, &f_bio);

        separator(498, 358, 404, 0);

        outtextxy(498, 372, "Completitud del formulario:");
        progressbar(498, 394, 902, 420, score);

        int registrar = button(498, 446, 690, 484, "Registrar");
        if (button(710, 446, 902, 484, "Limpiar")) {
            nombre[0] = '\0';
            clave[0] = '\0';
            fecha[0] = '\0';
            telefono[0] = '\0';
            bio[0] = '\0';
            set_focus_index(0, &f_nombre, &f_clave, &f_fecha, &f_codigo, &f_tel, &f_bio);
            snprintf(estado, sizeof(estado), "Formulario reiniciado.");
            mostrar_aviso = 0;
        }

        /* ComboBox dibujado al final para que su lista desplegable quede arriba */
        combobox(498, 122, 404, sistemas, 4, &so_sel, &so_open);

        /*
         * IMPORTANTE: leer kbhit()/getch() DESPUES de dibujar los campos de texto
         * para no consumir las letras antes de textfield/formattedfield/textarea.
         */
        if (kbhit()) {
            int ch = getch();
            if (ch == 27) {
                running = 0;
            } else if (ch == 9) { /* TAB recorre los campos */
                int cur = f_nombre ? 0 : f_clave ? 1 : f_fecha ? 2 :
                          f_codigo ? 3 : f_tel ? 4 : f_bio ? 5 : -1;
                set_focus_index((cur + 1) % 6,
                                &f_nombre, &f_clave, &f_fecha, &f_codigo, &f_tel, &f_bio);
            } else if (ch == 13 && !f_bio) {
                registrar = 1;
            }
        }

        if (registrar) {
            if (strlen(nombre) < 3) {
                snprintf(estado, sizeof(estado), "Error: ingresa un nombre de al menos 3 letras.");
                mostrar_aviso = 1;
            } else if (strlen(clave) < 6) {
                snprintf(estado, sizeof(estado), "Error: la contrasena debe tener al menos 6 caracteres.");
                mostrar_aviso = 1;
            } else {
                snprintf(estado, sizeof(estado),
                         "Registrado: %s | Fecha: %s | %s (%d anos) | %s",
                         nombre, fecha[0] ? fecha : "N/A", planes[plan_sel], edad, sistemas[so_sel]);
                mostrar_aviso = 0;
            }
        }

        /* Barra de estado inferior */
        setfillstyle(SOLID_FILL, mostrar_aviso ? COLOR(254, 226, 226) : COLOR(220, 232, 245));
        bar(20, 556, 920, 602);
        setcolor(mostrar_aviso ? RED : COLOR(20, 50, 90));
        rectangle(20, 556, 920, 602);
        settextjustify(LEFT_TEXT, CENTER_TEXT);
        outtextxy(34, 579, estado);

        delay(16);
    }

    closegraph();
    return 0;
}
