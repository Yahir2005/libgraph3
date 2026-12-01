#!/bin/bash
set -e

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
        brew install cmake git
    fi
else
    echo "[1/4] Saltando instalación de dependencias."
fi

echo "[2/4] Compilando libgraph3..."
mkdir -p build && cd build
cmake .. -DFETCHCONTENT_QUIET=OFF
make -j$(nproc 2>/dev/null || sysctl -n hw.logicalcpu 2>/dev/null || echo 2)

echo "[3/4] Instalando librerías globalmente en el sistema..."
EXT="so"
if [ "$OS_TYPE" == "macos" ]; then EXT="dylib"; fi

sudo cp -RP $(find _deps -name "libSDL3.${EXT}*") /usr/local/lib/ 2>/dev/null || true
sudo cp -RP $(find _deps -name "libSDL3_ttf.${EXT}*") /usr/local/lib/ 2>/dev/null || true
sudo cp -RP libgraph3.${EXT} /usr/local/lib/ 2>/dev/null || true
for hdr in libgraph3.h dos.h graphics.h conio.h iostream.h fstream.h iomanip.h alloc.h mem.h bios.h _null.h _defs.h process.h; do
    sudo cp "../include/$hdr" /usr/local/include/ 2>/dev/null || true
done
for hdr in dos.h graphics.h conio.h iostream.h fstream.h iomanip.h alloc.h mem.h bios.h _null.h _defs.h process.h; do
    upper=$(printf '%s' "$hdr" | tr '[:lower:]' '[:upper:]')
    sudo ln -sf "/usr/local/include/$hdr" "/usr/local/include/$upper" 2>/dev/null || true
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
            sudo cp /System/Library/Fonts/Supplemental/Arial.ttf /usr/local/share/libgraph3/font.ttf 2>/dev/null || true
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
EXT="${FILENAME##*.}"
EXT_LOWER=$(printf '%s' "$EXT" | tr '[:upper:]' '[:lower:]')
OUTFILE="${FILENAME%.*}"

COMPILER="gcc"
if [[ "$EXT_LOWER" == "cpp" || "$EXT_LOWER" == "cc" || "$EXT_LOWER" == "cxx" || "$EXT" == "C" || "$(basename "$0")" == "cgraph++" ]]; then
    COMPILER="g++"
fi

LEGACY_FLAGS=()
if [ "$LEGACY_MODE" -eq 1 ]; then
    LEGACY_FLAGS+=("-DLIBGRAPH3_LEGACY=1" "-Wno-write-strings")
    if [ "$COMPILER" = "g++" ]; then
        LEGACY_FLAGS+=("-fpermissive")
    fi
fi

TARGET_SRC="$SRC_FILE"
TMP_SRC=""
if command -v cgraph-asm >/dev/null 2>&1; then
    if [ "$LEGACY_MODE" -eq 1 ] || grep -Eq '(^|[^[:alnum:]_])(__|_)?asm[[:space:]]*\{' "$SRC_FILE" 2>/dev/null; then
        TMP_SRC=$(mktemp "/tmp/cgraph_XXXXXX.${EXT}")
        if [ "$LEGACY_MODE" -eq 1 ]; then
            cgraph-asm --legacy "$SRC_FILE" "$TMP_SRC"
        else
            cgraph-asm "$SRC_FILE" "$TMP_SRC"
        fi
        TARGET_SRC="$TMP_SRC"
    fi
fi

echo "Compilando ($COMPILER) $SRC_FILE -> $OUTFILE ..."
if [[ "$OSTYPE" == "darwin"* ]]; then
    $COMPILER "$TARGET_SRC" "${LEGACY_FLAGS[@]}" "${EXTRA_ARGS[@]}" -o "$OUTFILE" -I/usr/local/include -L/usr/local/lib -lgraph3 -lm
    STATUS=$?
else
    $COMPILER "$TARGET_SRC" "${LEGACY_FLAGS[@]}" "${EXTRA_ARGS[@]}" -o "$OUTFILE" -lgraph3 -lm
    STATUS=$?
fi

if [ -n "$TMP_SRC" ]; then
    rm -f "$TMP_SRC"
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
