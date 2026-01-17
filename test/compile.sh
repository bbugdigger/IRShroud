#!/bin/bash

# IRShroud test compilation script
# This script compiles all test files with IRShroud obfuscation

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
IRSHROUD_ROOT="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$IRSHROUD_ROOT/build"

# Check if libIRShroud.so exists
if [ ! -f "$BUILD_DIR/libIRShroud.so" ]; then
    echo "Error: libIRShroud.so not found in $BUILD_DIR"
    echo "Please build IRShroud first:"
    echo "  cd $IRSHROUD_ROOT"
    echo "  cmake -S . -B build -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++"
    echo "  cmake --build build --parallel 4"
    exit 1
fi

# Create output directory
mkdir -p "$SCRIPT_DIR/out"

# Copy IRShroudConfig.js to current directory (linker looks for it in cwd)
cp "$IRSHROUD_ROOT/IRShroudConfig.js" .

# Function to compile a test file
compile_test() {
    local name=$1
    local src_file="$SCRIPT_DIR/${name}_main.c"
    local obj_file="$SCRIPT_DIR/out/${name}_main.o"
    local bin_file="$SCRIPT_DIR/out/${name}_main"

    if [ ! -f "$src_file" ]; then
        echo "[!] Skipping $name: $src_file not found"
        return
    fi

    echo "[*] Compiling ${name}_main.c to bitcode..."
    clang -O0 -flto=full -c "$src_file" -o "$obj_file"

    echo "[*] Linking ${name}_main with IRShroud obfuscation..."
    clang -flto=full -fuse-ld=lld \
        -Wl,--load-pass-plugin="$BUILD_DIR/libIRShroud.so" \
        "$obj_file" \
        -o "$bin_file"

    echo "[+] Created: $bin_file"
}

echo "========================================"
echo "IRShroud Test Compilation"
echo "========================================"
echo ""

# Compile all test files
compile_test "mba"
echo ""
compile_test "sib"
echo ""
compile_test "bbs"
echo ""
compile_test "cff"
echo ""
compile_test "strenc"
echo ""
compile_test "jci"
echo ""
compile_test "bcf"
echo ""
compile_test "bcfg"
echo ""
compile_test "ic"
echo ""
compile_test "oc"
echo ""
compile_test "fo"
echo ""
compile_test "mf"
echo ""
compile_test "jmpobf"
echo ""

# Also compile the original main.c if it exists
if [ -f "$SCRIPT_DIR/main.c" ]; then
    echo "[*] Compiling main.c to bitcode..."
    clang -O0 -flto=full -c "$SCRIPT_DIR/main.c" -o "$SCRIPT_DIR/out/main.o"

    echo "[*] Linking main with IRShroud obfuscation..."
    clang -flto=full -fuse-ld=lld \
        -Wl,--load-pass-plugin="$BUILD_DIR/libIRShroud.so" \
        "$SCRIPT_DIR/out/main.o" \
        -o "$SCRIPT_DIR/out/main"

    echo "[+] Created: $SCRIPT_DIR/out/main"
    echo ""
fi

echo "========================================"
echo "Compilation Complete!"
echo "========================================"
echo ""
echo "Test the binaries:"
echo "  MBA:    $SCRIPT_DIR/out/mba_main 5 3"
echo "  SIBR:   $SCRIPT_DIR/out/sib_main 42"
echo "  BBS:    $SCRIPT_DIR/out/bbs_main \"hello\" 5 10 20 30"
echo "  CFF:    $SCRIPT_DIR/out/cff_main 5"
echo "  STRENC: $SCRIPT_DIR/out/strenc_main"
echo "  JCI:    $SCRIPT_DIR/out/jci_main"
echo "  BCF:    $SCRIPT_DIR/out/bcf_main"
echo "  BCFG:   $SCRIPT_DIR/out/bcfg_main"
echo "  IC:     $SCRIPT_DIR/out/ic_main"
echo "  OC:     $SCRIPT_DIR/out/oc_main"
echo "  FO:     $SCRIPT_DIR/out/fo_main \"TestString\""
echo "  MF:     $SCRIPT_DIR/out/mf_main 15 7 3"
echo "  JMPOBF: $SCRIPT_DIR/out/jmpobf_main 42 \"hello\""
if [ -f "$SCRIPT_DIR/out/main" ]; then
    echo "  Main: $SCRIPT_DIR/out/main 5 3"
fi
