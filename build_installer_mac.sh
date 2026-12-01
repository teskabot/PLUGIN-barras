#!/bin/bash
# Arma el instalador de macOS: dist/BARRAS-<version>.pkg y .dmg (con el .pkg adentro)
#   bash build_installer_mac.sh
#
# Requisitos: Xcode o sus Command Line Tools, CMake y, en Apple Silicon, Rosetta.
# Sale universal (Apple Silicon + Intel). whisper/ggml elige el código según la CPU, así que
# se compila una vez por arquitectura y después se unen los binarios.
# La versión sale de project(Barras VERSION ...) en CMakeLists.txt.
set -euo pipefail

cd "$(dirname "$0")"
VERSION="$(sed -n 's/^project(Barras VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
[ -n "$VERSION" ] || { echo "[x] No encuentro la versión en CMakeLists.txt" >&2; exit 1; }
command -v cmake >/dev/null || { echo "[x] Falta CMake: brew install cmake" >&2; exit 1; }
GEN=(-G "Unix Makefiles"); command -v ninja >/dev/null && GEN=(-G Ninja)
STAGE="$(mktemp -d "${TMPDIR:-/tmp}/barras-installer.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT

build() { # arquitectura, opciones de CPU...
    local arch="$1"; shift
    echo "== BARRAS $VERSION ($arch)"
    # La transcripción corre en CPU (use_gpu = false): Metal quedaría compilado sin usarse.
    # El BLAS de Accelerate que usa ggml pide macOS 13.3: en uno anterior colgaría el DAW.
    cmake -S . -B "build/mac-$arch" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_OSX_ARCHITECTURES="$arch" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
        -DBARRAS_NATIVE=OFF -DGGML_METAL=OFF -DGGML_BLAS=OFF "$@"
    cmake --build "build/mac-$arch" --parallel --target Barras_AU Barras_VST3
}
# M1 en adelante / Intel Haswell (2013) en adelante
build arm64 -DGGML_CPU_ARM_ARCH=armv8.2-a+dotprod+fp16
build x86_64 -DGGML_SSE42=ON -DGGML_AVX=ON -DGGML_AVX2=ON -DGGML_FMA=ON -DGGML_F16C=ON -DGGML_BMI2=ON -DGGML_AVX512=OFF

echo "== Archivos"
PKGROOT="$STAGE/root"
merge() { # formato, bundle, carpeta destino
    local arm="build/mac-arm64/Barras_artefacts/Release/$1/$2"
    local x86="build/mac-x86_64/Barras_artefacts/Release/$1/$2"
    mkdir -p "$PKGROOT/$3"
    ditto "$arm" "$PKGROOT/$3/$2"
    lipo -create "$arm/Contents/MacOS/Barras" "$x86/Contents/MacOS/Barras" -output "$PKGROOT/$3/$2/Contents/MacOS/Barras"
    xattr -cr "$PKGROOT/$3/$2"
    codesign --force -s - "$PKGROOT/$3/$2"
    codesign --verify --strict "$PKGROOT/$3/$2"
}
merge AU Barras.component "Library/Audio/Plug-Ins/Components"
merge VST3 Barras.vst3 "Library/Audio/Plug-Ins/VST3"
SUPPORT="$PKGROOT/Library/Application Support/Barras"
mkdir -p "$SUPPORT"
cp installer/THIRD_PARTY.txt Fonts/OFL-*.txt installer/mac/resources/LEEME.txt "$SUPPORT/"

echo "== Instalador"
PLIST="$STAGE/components.plist"
pkgbuild --analyze --root "$PKGROOT" "$PLIST" >/dev/null
i=0
while /usr/libexec/PlistBuddy -c "Print :$i" "$PLIST" >/dev/null 2>&1; do
    # Sin esto, si el plugin ya existe en otra carpeta, Installer lo "reubica" ahí.
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$PLIST" 2>/dev/null \
        || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$PLIST"
    i=$((i + 1))
done
pkgbuild --root "$PKGROOT" --component-plist "$PLIST" --identifier com.teskadev.barras.pkg \
    --version "$VERSION" --install-location / "$STAGE/Barras.pkg" >/dev/null
sed "s/@VERSION@/$VERSION/g" installer/mac/distribution.xml > "$STAGE/distribution.xml"
mkdir -p dist "$STAGE/dmg"
OUT="dist/BARRAS-$VERSION.pkg"
productbuild --distribution "$STAGE/distribution.xml" --resources installer/mac/resources --package-path "$STAGE" "$OUT" >/dev/null
cp "$OUT" "$STAGE/dmg/Instalar BARRAS.pkg"
cp installer/mac/resources/LEEME.txt "$STAGE/dmg/"
hdiutil create -volname "BARRAS" -srcfolder "$STAGE/dmg" -fs HFS+ -format UDZO -ov "dist/BARRAS-$VERSION.dmg" >/dev/null
ls -lh dist/*.pkg dist/*.dmg
