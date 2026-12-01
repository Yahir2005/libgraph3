#!/bin/bash
set -e

CEF_ROOT_ARG="${CEF_ROOT:-${LIBGRAPH3_CEF_ROOT:-}}"
ENABLE_CEF=0
for arg in "$@"; do
    case "$arg" in
        --with-cef=*)
            CEF_ROOT_ARG="${arg#*=}"
            ENABLE_CEF=1
            ;;
        --with-cef)
            ENABLE_CEF=1
            ;;
    esac
done

echo "===================================================="
echo "   Instalador Inteligente de libgraph3 (Bash)       "
echo "===================================================="

OS_TYPE="unknown"
if [[ "$OSTYPE" == "darwin"* ]]; then
    OS_TYPE="macos"
    echo "[INFO] Plataforma detectada: macOS (Homebrew)"
elif command -v apt >/dev/null 2>&1; then
    OS_TYPE="debian"
    echo "[INFO] Plataforma detectada: Debian/Ubuntu (apt)"
elif command -v dnf >/dev/null 2>&1; then
    OS_TYPE="fedora"
    echo "[INFO] Plataforma detectada: Fedora/RHEL (dnf)"
else
    echo "[ERROR] Gestor de paquetes no soportado."
    exit 1
fi

read -p "¿Deseas instalar las dependencias del sistema (cmake, git, gcc, x11, etc)? [s/n]: " opc
if [[ "$opc" == "s" || "$opc" == "S" ]]; then
    echo "[1/4] Instalando pre-requisitos de desarrollo..."
    if [ "$OS_TYPE" == "debian" ]; then
        sudo apt update && sudo DEBIAN_FRONTEND=noninteractive apt install -y cmake git build-essential libfreetype-dev libharfbuzz-dev libx11-dev libwayland-dev libxkbcommon-dev libxext-dev libxrender-dev libxcursor-dev libxi-dev libxfixes-dev libxrandr-dev libxss-dev libxtst-dev
    elif [ "$OS_TYPE" == "fedora" ]; then
        sudo dnf groupinstall -y "Development Tools" && sudo dnf install -y cmake git libX11-devel wayland-devel
    elif [ "$OS_TYPE" == "macos" ]; then
        brew install cmake git pkg-config freetype harfbuzz
    fi
else
    echo "[1/4] Saltando instalación de dependencias."
fi

echo "[2/5] Compilando libgraph3..."
mkdir -p build && cd build
CMAKE_EXTRA_ARGS=("-DFETCHCONTENT_QUIET=OFF")
if [ "$OS_TYPE" == "macos" ]; then
    BREW_PREFIX=$(brew --prefix 2>/dev/null || echo "/usr/local")
    CMAKE_EXTRA_ARGS+=("-DCMAKE_PREFIX_PATH=$BREW_PREFIX")
fi
if [ "$ENABLE_CEF" -eq 1 ]; then
    if [ -z "$CEF_ROOT_ARG" ] || [ ! -d "$CEF_ROOT_ARG" ]; then
        echo "[ERROR] --with-cef requiere CEF_ROOT apuntando a una distribucion binaria de CEF."
        exit 1
    fi
    echo "[INFO] Activando plugin opcional CEF OSR (libgraph3_web) desde: $CEF_ROOT_ARG"
    CMAKE_EXTRA_ARGS+=("-DLIBGRAPH3_ENABLE_WEBUI=ON" "-DCEF_ROOT=$CEF_ROOT_ARG")
else
    CMAKE_EXTRA_ARGS+=("-DLIBGRAPH3_ENABLE_WEBUI=OFF")
fi
cmake .. "${CMAKE_EXTRA_ARGS[@]}"
make -j$(nproc 2>/dev/null || sysctl -n hw.logicalcpu 2>/dev/null || echo 2)

echo "[3/5] Instalando librerías globalmente en el sistema..."
sudo mkdir -p /usr/local/lib /usr/local/include /usr/local/bin /usr/local/share/libgraph3
EXT="so"
if [ "$OS_TYPE" == "macos" ]; then EXT="dylib"; fi

sudo cp -RP $(find _deps \( -name "libSDL3.${EXT}*" -o -name "libSDL3.*.${EXT}" \)) /usr/local/lib/ 2>/dev/null || true
sudo cp -RP $(find _deps \( -name "libSDL3_ttf.${EXT}*" -o -name "libSDL3_ttf.*.${EXT}" \)) /usr/local/lib/ 2>/dev/null || true
sudo cp -RP libgraph3.${EXT}* /usr/local/lib/ 2>/dev/null || true

# Plugin opcional CEF OSR (Opción A: libgraph3_web + helper + runtime CEF)
if ls libgraph3_web.${EXT}* >/dev/null 2>&1; then
    echo "[INFO] Instalando plugin opcional CEF (libgraph3_web.${EXT} + libgraph3-webhelper)..."
    sudo cp -RP libgraph3_web.${EXT}* /usr/local/lib/ 2>/dev/null || true
    sudo cp libgraph3-webhelper /usr/local/bin/libgraph3-webhelper 2>/dev/null || true
    if [ -n "$CEF_ROOT_ARG" ] && [ -d "$CEF_ROOT_ARG/Release" ]; then
        sudo mkdir -p /usr/local/lib/cef
        sudo cp -RP "$CEF_ROOT_ARG/Release/"* /usr/local/lib/cef/ 2>/dev/null || true
        if [ -d "$CEF_ROOT_ARG/Resources" ]; then
            sudo cp -RP "$CEF_ROOT_ARG/Resources/"* /usr/local/lib/cef/ 2>/dev/null || true
        fi
    fi
elif ls ../build-cef/libgraph3_web.${EXT}* >/dev/null 2>&1; then
    echo "[INFO] Instalando plugin opcional CEF encontrado en build-cef/..."
    sudo cp -RP ../build-cef/libgraph3_web.${EXT}* /usr/local/lib/ 2>/dev/null || true
    sudo cp ../build-cef/libgraph3-webhelper /usr/local/bin/libgraph3-webhelper 2>/dev/null || true
fi

for hdr in libgraph3.h webui.h dos.h graphics.h conio.h iostream.h fstream.h iomanip.h alloc.h mem.h bios.h _null.h _defs.h legacy.h process.h; do
    sudo cp "../include/$hdr" /usr/local/include/ 2>/dev/null || true
done
for hdr in dos.h graphics.h conio.h iostream.h fstream.h iomanip.h alloc.h mem.h bios.h _null.h _defs.h legacy.h process.h; do
    upper=$(printf '%s' "$hdr" | tr '[:lower:]' '[:upper:]')
    if [ ! -e "/usr/local/include/$upper" ]; then
        sudo ln -sf "/usr/local/include/$hdr" "/usr/local/include/$upper" 2>/dev/null || true
    fi
done
sudo cp cgraph-asm /usr/local/bin/cgraph-asm 2>/dev/null || true

# Instalación de la fuente base portable
sudo mkdir -p /usr/local/share/libgraph3
if [ -f "../assets/font.ttf" ]; then
    echo "Instalando fuente local desde assets/font.ttf..."
    sudo cp ../assets/font.ttf /usr/local/share/libgraph3/font.ttf
else
    echo "Descargando fuente OpenSans portable..."
    sudo curl -sL https://raw.githubusercontent.com/google/fonts/main/ofl/opensans/OpenSans-Regular.ttf -o /usr/local/share/libgraph3/font.ttf || true

    if [ "$OS_TYPE" == "macos" ]; then
        size=$(stat -f "%z" "/usr/local/share/libgraph3/font.ttf" 2>/dev/null || echo 0)
    else
        size=$(stat -c%s "/usr/local/share/libgraph3/font.ttf" 2>/dev/null || echo 0)
    fi

    if [ "$size" -lt 10000 ]; then
        echo "[ADVERTENCIA] No se pudo descargar la fuente de internet. Usando fuente local del sistema..."
        if [ "$OS_TYPE" == "macos" ]; then
            if [ -f "/System/Library/Fonts/Supplemental/Arial.ttf" ]; then
                sudo cp /System/Library/Fonts/Supplemental/Arial.ttf /usr/local/share/libgraph3/font.ttf 2>/dev/null || true
            elif [ -f "/Library/Fonts/Arial.ttf" ]; then
                sudo cp /Library/Fonts/Arial.ttf /usr/local/share/libgraph3/font.ttf 2>/dev/null || true
            fi
        else
            sudo cp /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf /usr/local/share/libgraph3/font.ttf 2>/dev/null || true
        fi
    fi
fi

if [ "$OS_TYPE" != "macos" ]; then
    echo "[4/5] Actualizando caché del enlazador global (ldconfig)..."
    sudo ldconfig
fi

echo "[5/5] Instalando atajos de compilación 'cgraph' y 'cgraph++'..."
cat << 'EOF' > cgraph
#!/bin/bash
LEGACY_MODE=0
SRC_FILE=""
EXTRA_ARGS=()

for arg in "$@"; do
    if [ "$arg" = "--legacy" ]; then
        LEGACY_MODE=1
    elif [ -z "$SRC_FILE" ] && [ -f "$arg" ]; then
        SRC_FILE="$arg"
    else
        EXTRA_ARGS+=("$arg")
    fi
done

if [ -z "$SRC_FILE" ]; then
    echo "Uso: cgraph [--legacy] <archivo.c|archivo.cpp> [opciones extra]"
    exit 1
fi

FILENAME=$(basename -- "$SRC_FILE")
SRC_DIR=$(cd "$(dirname -- "$SRC_FILE")" && pwd)
EXT="${FILENAME##*.}"
EXT_LOWER=$(printf '%s' "$EXT" | tr '[:upper:]' '[:lower:]')
OUTFILE="${FILENAME%.*}"

COMPILER="gcc"
if [ "$(basename "$0")" = "cgraph++" ]; then
    COMPILER="g++"
elif [[ "$EXT_LOWER" == "cpp" || "$EXT_LOWER" == "cc" || "$EXT_LOWER" == "cxx" ]]; then
    COMPILER="g++"
elif [ "$EXT" = "C" ] && [ "$LEGACY_MODE" -eq 0 ]; then
    COMPILER="g++"
fi

LEGACY_FLAGS=()
if [ "$LEGACY_MODE" -eq 1 ]; then
    LEGACY_FLAGS+=("-DLIBGRAPH3_LEGACY=1" "-Wno-write-strings")
    if "$COMPILER" --version 2>/dev/null | grep -qi clang; then
        if [ "$COMPILER" = "g++" ]; then
            LEGACY_FLAGS+=("-Wno-c++11-narrowing" "-Wno-null-conversion")
        else
            LEGACY_FLAGS+=("-fcommon" "-Wno-implicit-function-declaration" "-Wno-implicit-int" "-Wno-return-type")
        fi
    elif [ "$COMPILER" = "g++" ]; then
        LEGACY_FLAGS+=("-fpermissive" "-Wno-conversion-null" "-Wno-narrowing")
    else
        LEGACY_FLAGS+=("-fcommon" "-Wno-implicit-function-declaration" "-Wno-implicit-int" "-Wno-return-type")
    fi
fi

TMP_DIR=""
TMP_COUNT=0
PREPROC_OUT=""
CGRAPH_ASM=$(command -v cgraph-asm 2>/dev/null || true)
if [ -z "$CGRAPH_ASM" ] && [ -x "/usr/local/bin/cgraph-asm" ]; then
    CGRAPH_ASM="/usr/local/bin/cgraph-asm"
fi

preprocess_src() {
    local fpath="$1"
    local fext="${fpath##*.}"
    if [ "$COMPILER" = "gcc" ] && [ "$fext" = "C" ]; then
        fext="c"
    fi
    if [ -n "$CGRAPH_ASM" ]; then
        if [ "$LEGACY_MODE" -eq 1 ] || grep -Eq '(^|[^[:alnum:]_])(__|_)?asm[[:space:]]*\{' "$fpath" 2>/dev/null; then
            if [ -z "$TMP_DIR" ]; then
                TMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/cgraph.XXXXXX")
            fi
            TMP_COUNT=$((TMP_COUNT + 1))
            local tmpf="$TMP_DIR/src_${TMP_COUNT}.${fext}"
            if [ "$LEGACY_MODE" -eq 1 ]; then
                "$CGRAPH_ASM" --legacy "$fpath" "$tmpf"
            else
                "$CGRAPH_ASM" "$fpath" "$tmpf"
            fi
            PREPROC_OUT="$tmpf"
            return
        fi
    fi
    PREPROC_OUT="$fpath"
}

BUILD_ARGS=()
preprocess_src "$SRC_FILE"
BUILD_ARGS+=("$PREPROC_OUT" "-I$SRC_DIR")

skip_next=0
HAS_CUSTOM_OUT=0
for arg in ${EXTRA_ARGS[@]+"${EXTRA_ARGS[@]}"}; do
    if [ "$skip_next" -eq 1 ]; then
        BUILD_ARGS+=("$arg")
        skip_next=0
        continue
    fi
    case "$arg" in
        -o)
            HAS_CUSTOM_OUT=1
            BUILD_ARGS+=("$arg")
            skip_next=1
            continue
            ;;
        -I|-L|-l|-isystem|-include)
            BUILD_ARGS+=("$arg")
            skip_next=1
            continue
            ;;
    esac
    if [ -f "$arg" ]; then
        arg_ext="${arg##*.}"
        arg_ext_l=$(printf '%s' "$arg_ext" | tr '[:upper:]' '[:lower:]')
        if [[ "$arg_ext_l" == "c" || "$arg_ext_l" == "cpp" || "$arg_ext_l" == "cc" || "$arg_ext_l" == "cxx" ]]; then
            arg_dir=$(cd "$(dirname -- "$arg")" && pwd)
            preprocess_src "$arg"
            BUILD_ARGS+=("$PREPROC_OUT" "-I$arg_dir")
            continue
        fi
    fi
    BUILD_ARGS+=("$arg")
done

OUT_FLAGS=()
if [ "$HAS_CUSTOM_OUT" -eq 0 ]; then
    OUT_FLAGS=("-o" "$OUTFILE")
    echo "Compilando ($COMPILER) $SRC_FILE -> $OUTFILE ..."
else
    echo "Compilando ($COMPILER) $SRC_FILE ..."
fi
if [[ "$OSTYPE" == "darwin"* ]]; then
    "$COMPILER" "${BUILD_ARGS[@]}" ${LEGACY_FLAGS[@]+"${LEGACY_FLAGS[@]}"} ${OUT_FLAGS[@]+"${OUT_FLAGS[@]}"} -I/usr/local/include -L/usr/local/lib -Wl,-rpath,/usr/local/lib -lgraph3 -lm
    STATUS=$?
else
    "$COMPILER" "${BUILD_ARGS[@]}" ${LEGACY_FLAGS[@]+"${LEGACY_FLAGS[@]}"} ${OUT_FLAGS[@]+"${OUT_FLAGS[@]}"} -lgraph3 -lm
    STATUS=$?
fi

if [ -n "$TMP_DIR" ] && [ -d "$TMP_DIR" ]; then
    rm -rf "$TMP_DIR"
fi
exit $STATUS
EOF
chmod +x cgraph
sudo cp cgraph /usr/local/bin/cgraph
sudo ln -sf /usr/local/bin/cgraph /usr/local/bin/cgraph++
rm cgraph

echo "===================================================="
echo " ¡Instalación completada exitosamente!              "
echo " El motor ya está disponible de manera global.      "
echo "                                                    "
echo " Compila tus programas fácilmente usando:           "
echo "   C:   cgraph tu_codigo.c                          "
echo "   C++: cgraph tu_codigo.cpp  (o cgraph++ ...)      "
echo "===================================================="
