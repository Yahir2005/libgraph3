cmake_minimum_required(VERSION 3.17)
if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS deployment version")
endif()
project(libgraph3 LANGUAGES C CXX)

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

# ---------------------------------------------------------
# 1. CONSTRUCCIÓN DE LA LIBRERÍA MODULAR
# ---------------------------------------------------------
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
)

target_include_directories(graph3
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(graph3 PUBLIC SDL3::SDL3 SDL3_ttf::SDL3_ttf m)

if(APPLE)
    set_target_properties(graph3 PROPERTIES
        MACOSX_RPATH TRUE
        INSTALL_RPATH "@loader_path;/usr/local/lib"
    )
endif()

# ---------------------------------------------------------
# 2. HERRAMIENTAS Y EJEMPLOS (Opcionales)
# ---------------------------------------------------------
option(LIBGRAPH3_BUILD_EXAMPLES "Compilar los programas de ejemplo" OFF)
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
include(GNUInstallDirs)

# Instala libgraph3.so / .dylib en /usr/local/lib
install(TARGETS graph3 DESTINATION ${CMAKE_INSTALL_LIBDIR})

# Instala el pre-traductor de bloques asm {} en /usr/local/bin
install(TARGETS cgraph-asm DESTINATION ${CMAKE_INSTALL_BINDIR})

# Instala las cabeceras públicas en /usr/local/include
install(FILES
    include/libgraph3.h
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
