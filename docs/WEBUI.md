# Guía de WebUI en LibGraph3 (`<webui.h>`)

LibGraph3 incluye un subsistema **WebUI de doble backend** que permite combinar gráficos BGI/SDL3 en C/C++ con interfaces modernas en HTML, CSS y JavaScript usando el mismo puente bidireccional (`window.LibGraph`).

---

## 1. Arquitectura de Doble Backend

| Característica | **Por defecto — Opción C (`WEBUI_BACKEND_BROWSER`)** | **Opcional — Opción A (`WEBUI_BACKEND_CEF`)** |
|---|---|---|
| Motor | Servidor HTTP local (`127.0.0.1`) + navegador del sistema | Chromium Embedded Framework (CEF) Off-Screen Rendering |
| Dependencias extra | **Ninguna** (compilado en `libgraph3`) | Plugin separado `libgraph3_web.{so,dylib,dll}` + `libcef` (~300 MB) |
| Renderizado | Ventana externa (modo `--app=` en Chromium/Chrome/Edge o navegador por defecto) | Textura SDL3 (`SDL_PIXELFORMAT_BGRA32`) compuesta dentro de la misma ventana BGI |
| Plataformas | Linux, macOS 12+, Windows | Linux x64, Windows MSVC (macOS requiere `.app` bundle) |
| Puente JS ↔ C | `window.LibGraph` (`invoke`, `message`, `on`) | Idéntico: `window.LibGraph` (`invoke`, `message`, `on`) |
| Activación | **Automática por defecto** (`webui_init()`) | `cfg.backend = WEBUI_BACKEND_CEF` o `LIBGRAPH3_WEB_BACKEND=cef` |

> **`libgraph3.so` nunca enlaza contra `libcef.so`.** Incluso cuando compilas el plugin opcional con `-DLIBGRAPH3_ENABLE_WEBUI=ON`, el núcleo sigue siendo liviano y carga `libgraph3_web` dinámicamente en tiempo de ejecución mediante `SDL_LoadObject()`.

---

## 2. Inicio Rápido (HTML en memoria)

```c
#include <libgraph3.h>
#include <webui.h>
#include <stdio.h>

static const char *cb_saludar(const char *payload, void *ud) {
    (void)ud;
    printf("Desde JS: %s\n", payload);
    return "{\"ok\":true,\"respuesta\":\"Hola desde C\"}";
}

int main(void) {
    initwindow(800, 500, "Mi App WebUI");

    webui_init(); /* Usa Opción C (HTTP local + navegador) por defecto */
    webui_bind("saludar", cb_saludar, NULL);
    webui_set_html(
        "<!doctype html><html><body>"
        "<button onclick=\"LibGraph.invoke('saludar', 'hola', console.log)\">Llamar a C</button>"
        "</body></html>"
    );
    webui_show();

    while (!kbhit()) {
        cleardevice();
        setcolor(LIGHTCYAN);
        outtextxy(20, 20, "URL WebUI:");
        outtextxy(20, 44, webui_url());
        delay(16);
    }

    webui_close();
    closegraph();
    return 0;
}
```

Compila normalmente sin flags adicionales:
```bash
cgraph mi_app.c
./mi_app
```

---

## 3. Cargar Archivos Locales (HTML + CSS + JS)

Para proyectos con hojas de estilo, scripts e imágenes en una carpeta, combina `webui_set_root()` y `webui_load()` (consulta [examples/10_webui_archivos.c](../examples/10_webui_archivos.c)):

```c
webui_set_root("examples/webui_app");
webui_load("examples/webui_app/index.html");
webui_show();
```

* En modo **Browser (Opción C)**, LibGraph3 sirve `index.html` en `/` (inyectando `<script src="/__lg/bootstrap.js"></script>` automáticamente) y sirve los archivos hermanos (`.css`, `.js`, `.png`, `.svg`, `.woff2`, etc.) validando que no escapen del directorio permitido.
* En modo **CEF (Opción A)**, carga la ruta canónica como `file://...` y verifica igualmente que pertenezca a `webui_set_root()`.

---

## 4. Referencia de la API C (`<webui.h>`)

### Enums y configuración

```c
typedef enum webui_status {
    WEBUI_OK                  =  0,
    WEBUI_ERR_NOT_INITIALIZED = -1,
    WEBUI_ERR_UNAVAILABLE     = -2,
    WEBUI_ERR_INVALID_ARG     = -3,
    WEBUI_ERR_FILE_NOT_FOUND  = -4,
    WEBUI_ERR_ENGINE          = -5,
    WEBUI_ERR_TOO_LARGE       = -6,
    WEBUI_ERR_BUSY            = -7
} webui_status;

typedef enum webui_backend {
    WEBUI_BACKEND_AUTO    = 0, /* Opción C por defecto; respeta LIBGRAPH3_WEB_BACKEND=cef */
    WEBUI_BACKEND_BROWSER = 1, /* Servidor HTTP local + navegador del sistema */
    WEBUI_BACKEND_CEF     = 2  /* Plugin opcional CEF OSR (libgraph3_web) */
} webui_backend;
```

Inicializa `webui_config` siempre con `WEBUI_CONFIG_INIT`:

| Campo | Tipo | Descripción |
|---|---|---|
| `size` | `size_t` | Obligatorio (`sizeof(webui_config)`). |
| `width`, `height` | `int` | Tamaño inicial de la vista web (por defecto `400x300`). |
| `backend` | `int` | `WEBUI_BACKEND_AUTO` (default), `WEBUI_BACKEND_BROWSER` o `WEBUI_BACKEND_CEF`. |
| `no_open_browser` | `int` | `1` inicia el servidor HTTP sin abrir navegador automáticamente (útil en tests/CI). |
| `allow_remote_urls` | `int` | `0` por defecto (bloquea `http://` / `https://` en `webui_load()`). |
| `transparent` | `int` | `1` solicita canal alfa premultiplicado en modo CEF OSR. |
| `enable_devtools` | `int` | `1` habilita puerto de depuración remota `9222` en CEF. |
| `enable_sandbox` | `int` | `0` por defecto para desarrollo Linux en CEF. |
| `initial_zoom` | `double` | Factor de zoom inicial en CEF (`1.0` = 100%). |
| `plugin_path` | `const char *` | Ruta explícita a `libgraph3_web.{so,dylib,dll}`. |
| `user_data_dir`, `subprocess_path`, `resources_dir` | `const char *` | Rutas personalizadas para CEF (`NULL` = autodetección). |

### Funciones principales

| Función | Descripción |
|---|---|
| `webui_init()` / `webui_init_ex(const webui_config *cfg)` | Inicializa el subsistema WebUI. |
| `webui_close()` | Cierra la página y apaga el backend (idempotente). |
| `webui_unload()` | Descarga la página manteniendo el backend activo. |
| `webui_available()` | Devuelve `1` (el backend HTTP+Browser siempre está disponible). |
| `webui_backend_available(int backend)` | Devuelve `1` si `backend` está disponible en tiempo de ejecución. |
| `webui_active_backend()` | Devuelve el `webui_backend` activo (`0` si no está inicializado). |
| `webui_is_ready()` | Devuelve `1` cuando el documento web terminó de cargar. |
| `webui_url()` | Devuelve la URL local activa (p. ej. `http://127.0.0.1:43120/`) o `""`. |
| `webui_last_error()` | Mensaje legible del último error (nunca `NULL`). |
| `webui_set_root(const char *dir)` | Restringe la carga de archivos locales y assets a `dir`. |
| `webui_load(const char *path)` | Carga un archivo HTML local (o URL HTTP si `allow_remote_urls=1`). |
| `webui_set_html(const char *html)` | Carga un documento HTML completo desde memoria (hasta 8 MB). |
| `webui_reload()` / `webui_eval(const char *js)` | Recarga la página o evalúa JavaScript en el marco principal. |
| `webui_show()` / `webui_hide()` / `webui_is_visible()` | Muestra u oculta la capa web (en Opción C abre el navegador al mostrarse). |
| `webui_set_position(x, y)` / `webui_set_size(w, h)` / `webui_get_bounds(&rect)` | Geometría lógica en coordenadas de LibGraph3. |
| `webui_pump()` | Procesa mensajes y callbacks (ya se llama automáticamente en `delay()`, `getch()` y el renderizado). |
| `webui_bind(method, cb, userdata)` / `webui_unbind(method)` | Registra o elimina un método C invocable desde JavaScript (corre en el hilo principal). |
| `webui_on_message(cb, userdata)` | Registra un listener para `LibGraph.message(text)`. |
| `webui_post(event_name, json_payload)` | Envía un evento `libgraph:<event_name>` hacia JavaScript de forma segura (escapado, sin `eval`). |

---

## 5. Referencia de la API JavaScript (`window.LibGraph`)

Disponible automáticamente en ambos backends:

```javascript
// Propiedades
LibGraph.version  // "0.2.0"
LibGraph.backend  // "browser" o "cef"

// Invocar método registrado con webui_bind() — soporta callback y Promise
LibGraph.invoke('set_speed', 10, function (respuesta) {
  console.log('Callback:', respuesta);
});
const res = await LibGraph.invoke('next_color', { step: 1 });

// Enviar texto simple a webui_on_message()
LibGraph.message('hola desde el navegador');

// Escuchar eventos enviados desde C con webui_post('telemetry', '{"fps":60}')
LibGraph.on('telemetry', function (detail) {
  console.log('FPS:', detail.fps);
});
```

---

## 6. Seguridad Integrada

* **Loopback estricto:** El servidor de la Opción C escucha únicamente en `127.0.0.1` en un puerto efímero asignado por el SO.
* **Token anti-CSRF por sesión:** Cada ejecución genera un token aleatorio de 128 bits (`X-LG-Token`) requerido por `/__lg/call`, `/__lg/events` y `/__lg/ready`.
* **Aislamiento de rutas:** `webui_set_root()` y el servidor de assets validan rutas canónicas y rechazan `..`, bytes nulos y enlaces simbólicos fuera de la raíz.
* **Esquemas restringidos:** `webui_load()` bloquea esquemas peligrosos (`javascript:`, `chrome:`, `ftp:`, etc.) y bloquea `http://` / `https://` salvo que `allow_remote_urls = 1`.
* **Hilo principal garantizado:** Los callbacks de `webui_bind()` y `webui_on_message()` siempre se despachan en el hilo principal de SDL3, permitiendo llamar primitivas gráficas BGI sin condiciones de carrera.

---

## 7. Compilar e Instalar el Plugin Opcional CEF (Opción A)

1. Descarga una distribución binaria oficial de CEF (`minimal` o `standard`) desde Spotify Automated Builds y descomprímela (p. ej. en `/opt/cef`).
2. Compila con CMake o usando `install.sh`:

```bash
# Opción 1: con install.sh
./install.sh --with-cef=/opt/cef

# Opción 2: manual con CMake
cmake -S . -B build-cef -DLIBGRAPH3_ENABLE_WEBUI=ON -DCEF_ROOT=/opt/cef
cmake --build build-cef -j
```

3. Activa CEF sin recompilar tu aplicación mediante variables de entorno:

```bash
LIBGRAPH3_WEB_BACKEND=cef LIBGRAPH3_WEB_PLUGIN=./build-cef/libgraph3_web.so ./build/webui_hybrid_demo
```

### Variables de entorno útiles

| Variable | Uso |
|---|---|
| `LIBGRAPH3_WEB_BACKEND` | `browser` (por defecto) o `cef` cuando `cfg.backend == WEBUI_BACKEND_AUTO`. |
| `LIBGRAPH3_WEB_PLUGIN` | Ruta explícita a `libgraph3_web.{so,dylib,dll}`. |
| `LIBGRAPH3_WEB_NO_BROWSER` | `1` evita abrir el navegador automáticamente en modo `browser`. |
| `LIBGRAPH3_CEF_ROOT` / `CEF_ROOT` | Directorio raíz de la distribución binaria de CEF. |
| `LIBGRAPH3_CEF_HELPER` | Ruta explícita al ejecutable `libgraph3-webhelper`. |
| `LIBGRAPH3_CEF_DEBUG` | `1` activa trazas verbosas de CEF en `stderr` y log. |
| `LIBGRAPH3_CEF_LOG` | Ruta personalizada para el archivo de log de CEF. |
