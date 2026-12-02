cmake_minimum_required(VERSION 3.17)
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS deployment version")
endif()
project(libgraph3 LANGUAGES C CXX)

include(GNUInstallDirs)
include(FetchContent)

if(EXISTS "${CMAKE_BINARY_DIR}/_deps/sdl3-src")
    set(FETCHCONTENT_UPDATES_DISCONNECTED ON)
endif()

# Descargamos el motor base SDL3
FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG main
)
FetchContent_MakeAvailable(SDL3)

# Descargamos la extensión de fuentes SDL3_ttf
FetchContent_Declare(
    SDL3_ttf
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git
    GIT_TAG main
)
FetchContent_MakeAvailable(SDL3_ttf)

option(LIBGRAPH3_BUILD_EXAMPLES "Compilar los programas de ejemplo" OFF)
option(LIBGRAPH3_ENABLE_WEBUI "Compilar el plugin opcional CEF OSR (libgraph3_web)" OFF)

# ---------------------------------------------------------
# 1. CONSTRUCCIÓN DE LA LIBRERÍA MODULAR
# ---------------------------------------------------------
# Nota: libgraph3 incluye por defecto el backend web ligero (Opción C:
# servidor HTTP local + navegador del sistema, sin dependencias externas).
# Nunca enlaza contra libcef.
add_library(graph3 SHARED
    src/core.c
    src/events.c
    src/primitives.c
    src/text.c
    src/images.c
    src/dos_compat.c
    src/ui/ui_basic.c
    src/ui/ui_input.c
    src/ui/ui_select.c
    src/ui/ui_containers.c
    src/ui/ui_table.c
    src/ui/ui_tabs.c
    src/ui/ui_app.c
    src/web/web_core.c
    src/web/web_bridge.c
    src/web/web_events.c
    src/web/web_browser.c
)

target_include_directories(graph3
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(graph3 PUBLIC SDL3::SDL3 SDL3_ttf::SDL3_ttf)
if(UNIX)
    target_link_libraries(graph3 PUBLIC m ${CMAKE_DL_LIBS})
elseif(WIN32)
    target_link_libraries(graph3 PRIVATE ws2_32 shell32)
endif()

if(APPLE)
    set_target_properties(graph3 PROPERTIES
        MACOSX_RPATH TRUE
        INSTALL_RPATH "@loader_path;/usr/local/lib"
    )
endif()

# ---------------------------------------------------------
# 1B. PLUGIN OPCIONAL CEF OSR (Opción A: libgraph3_web)
# ---------------------------------------------------------
# Se compila como librería separada cargada dinámicamente por libgraph3
# cuando el usuario solicita WEBUI_BACKEND_CEF o LIBGRAPH3_WEB_BACKEND=cef.
if(LIBGRAPH3_ENABLE_WEBUI)
    # No descargamos CEF automaticamente: es una distribucion de ~300 MB.
    if(NOT CEF_ROOT AND DEFINED ENV{CEF_ROOT})
        set(CEF_ROOT "$ENV{CEF_ROOT}")
    endif()
    if(NOT CEF_ROOT AND DEFINED ENV{LIBGRAPH3_CEF_ROOT})
        set(CEF_ROOT "$ENV{LIBGRAPH3_CEF_ROOT}")
    endif()
    if(NOT CEF_ROOT)
        message(FATAL_ERROR
            "LIBGRAPH3_ENABLE_WEBUI=ON requiere CEF_ROOT apuntando a una "
            "distribucion binaria oficial de CEF (no se descarga sola).")
    endif()
    if(NOT EXISTS "${CEF_ROOT}/include/capi/cef_app_capi.h")
        message(FATAL_ERROR
            "CEF_ROOT='${CEF_ROOT}' no contiene include/capi/cef_app_capi.h. "
            "Descarga una distribucion CEF y ajusta CEF_ROOT.")
    endif()

    find_library(LIBGRAPH3_CEF_LIBRARY
        NAMES cef
        PATHS "${CEF_ROOT}/Release" "${CEF_ROOT}"
        NO_DEFAULT_PATH)
    if(NOT LIBGRAPH3_CEF_LIBRARY)
        message(FATAL_ERROR
            "No se encontro libcef en '${CEF_ROOT}/Release'.")
    endif()

    add_library(graph3_web SHARED src/web/web_cef.c)
    target_compile_definitions(graph3_web PRIVATE LIBGRAPH3_WITH_CEF=1)
    if(DEFINED LIBGRAPH3_CEF_API_VERSION)
        target_compile_definitions(graph3_web PRIVATE CEF_API_VERSION=${LIBGRAPH3_CEF_API_VERSION})
    endif()
    target_include_directories(graph3_web PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src/web
        "${CEF_ROOT}"
    )
    target_link_libraries(graph3_web PRIVATE SDL3::SDL3 "${LIBGRAPH3_CEF_LIBRARY}")
    if(UNIX)
        target_link_libraries(graph3_web PRIVATE m)
    endif()
    if(APPLE)
        set_target_properties(graph3_web PROPERTIES
            MACOSX_RPATH TRUE
            BUILD_RPATH "${CEF_ROOT}/Release"
            INSTALL_RPATH "@loader_path;@loader_path/cef;/usr/local/lib"
        )
    else()
        set_target_properties(graph3_web PROPERTIES
            BUILD_RPATH "${CEF_ROOT}/Release"
            INSTALL_RPATH "$ORIGIN:$ORIGIN/cef"
        )
    endif()

    add_executable(libgraph3-webhelper tools/webhelper.c)
    target_link_libraries(libgraph3-webhelper PRIVATE graph3_web)
    target_include_directories(libgraph3-webhelper PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/web
    )
    if(APPLE)
        set_target_properties(libgraph3-webhelper PROPERTIES
            MACOSX_RPATH TRUE
            BUILD_RPATH "${CEF_ROOT}/Release"
            INSTALL_RPATH "@executable_path;@executable_path/../lib"
        )
    else()
        set_target_properties(libgraph3-webhelper PROPERTIES
            BUILD_RPATH "${CEF_ROOT}/Release"
            INSTALL_RPATH "$ORIGIN:$ORIGIN/../lib:$ORIGIN/../lib/cef"
        )
    endif()

    install(TARGETS graph3_web DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(TARGETS libgraph3-webhelper DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

# ---------------------------------------------------------
# 2. HERRAMIENTAS Y EJEMPLOS (Opcionales)
# ---------------------------------------------------------
if(LIBGRAPH3_BUILD_EXAMPLES)
    file(GLOB EXAMPLE_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/examples/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/examples/*.cpp"
    )
    foreach(EXAMPLE_SRC ${EXAMPLE_SOURCES})
        get_filename_component(EXAMPLE_NAME ${EXAMPLE_SRC} NAME_WE)
        add_executable(${EXAMPLE_NAME} ${EXAMPLE_SRC})
        target_link_libraries(${EXAMPLE_NAME} PRIVATE graph3)
    endforeach()
endif()

add_executable(installer tools/installer.c)
add_executable(cgraph-asm tools/asm_prep.c)

# ---------------------------------------------------------
# 3. REGLAS DE INSTALACIÓN (sudo cmake --install build)
# ---------------------------------------------------------

# Instala libgraph3.so / .dylib en /usr/local/lib
install(TARGETS graph3 DESTINATION ${CMAKE_INSTALL_LIBDIR})

# Instala el pre-traductor de bloques asm {} en /usr/local/bin
install(TARGETS cgraph-asm DESTINATION ${CMAKE_INSTALL_BINDIR})

# Instala las cabeceras públicas en /usr/local/include
install(FILES
    include/libgraph3.h
    include/webui.h
    include/dos.h
    include/graphics.h
    include/conio.h
    include/iostream.h
    include/fstream.h
    include/iomanip.h
    include/alloc.h
    include/mem.h
    include/bios.h
    include/_null.h
    include/_defs.h
    include/legacy.h
    include/process.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# Instala la fuente por defecto en /usr/local/share/libgraph3/font.ttf
install(FILES assets/font.ttf DESTINATION ${CMAKE_INSTALL_DATADIR}/libgraph3)
