#!/bin/bash

# IRShroud test compilation script
# This script compiles all test files with and without IRShroud obfuscation
# 
# Output naming convention:
#   - {name}_main.bin          - Obfuscated version
#   - {name}_main_original.bin - Non-obfuscated version (for comparison in IDA)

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

# Create output directories
mkdir -p "$SCRIPT_DIR/out"

# Copy IRShroudConfig.js to current directory (linker looks for it in cwd)
cp "$IRSHROUD_ROOT/IRShroudConfig.js" .

# Function to compile a test file (both obfuscated and original versions)
compile_test() {
    local name=$1
    local src_file="$SCRIPT_DIR/${name}_main.c"
    local obj_file="$SCRIPT_DIR/out/${name}_main.o"
    local obj_file_orig="$SCRIPT_DIR/out/${name}_main_original.o"
    local bin_file_obf="$SCRIPT_DIR/out/${name}_main.bin"
    local bin_file_orig="$SCRIPT_DIR/out/${name}_main_original.bin"

    if [ ! -f "$src_file" ]; then
        echo "[!] Skipping $name: $src_file not found"
        return
    fi

    echo "[*] Compiling ${name}_main.c..."
    
    # Compile to bitcode for obfuscated version
    echo "    -> Compiling to bitcode (for obfuscation)..."
    clang -O0 -flto=full -c "$src_file" -o "$obj_file"

    # Link with IRShroud obfuscation
    echo "    -> Linking with IRShroud obfuscation..."
    clang -flto=full -fuse-ld=lld \
        -Wl,--load-pass-plugin="$BUILD_DIR/libIRShroud.so" \
        "$obj_file" \
        -o "$bin_file_obf"

    echo "[+] Created (obfuscated):     $bin_file_obf"

    # Compile original version without obfuscation (direct compilation, no LTO)
    echo "    -> Compiling original (no obfuscation)..."
    clang -O0 "$src_file" -o "$bin_file_orig"

    echo "[+] Created (original):       $bin_file_orig"
}

echo "========================================"
echo "IRShroud Test Compilation"
echo "========================================"
echo ""
echo "Building both OBFUSCATED and ORIGINAL versions"
echo "for side-by-side comparison in IDA Pro"
echo ""
echo "----------------------------------------"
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
compile_test "ccobf"
echo ""

# Also compile the original main.c if it exists
if [ -f "$SCRIPT_DIR/main.c" ]; then
    echo "[*] Compiling main.c..."
    
    # Obfuscated version
    clang -O0 -flto=full -c "$SCRIPT_DIR/main.c" -o "$SCRIPT_DIR/out/main.o"
    clang -flto=full -fuse-ld=lld \
        -Wl,--load-pass-plugin="$BUILD_DIR/libIRShroud.so" \
        "$SCRIPT_DIR/out/main.o" \
        -o "$SCRIPT_DIR/out/main.bin"
    echo "[+] Created (obfuscated):     $SCRIPT_DIR/out/main.bin"

    # Original version
    clang -O0 "$SCRIPT_DIR/main.c" -o "$SCRIPT_DIR/out/main_original.bin"
    echo "[+] Created (original):       $SCRIPT_DIR/out/main_original.bin"
    echo ""
fi

echo "========================================"
echo "Compilation Complete!"
echo "========================================"
echo ""
echo "Output files are in: $SCRIPT_DIR/out/"
echo ""
echo "Naming convention:"
echo "  *_main.bin          - Obfuscated version"
echo "  *_main_original.bin - Original (no obfuscation)"
echo ""
echo "----------------------------------------"
echo "Test the obfuscated binaries:"
echo "----------------------------------------"
echo "  MBA:    ./out/mba_main.bin 5 3"
echo "  SIBR:   ./out/sib_main.bin 42"
echo "  BBS:    ./out/bbs_main.bin \"hello\" 5 10 20 30"
echo "  CFF:    ./out/cff_main.bin 5"
echo "  STRENC: ./out/strenc_main.bin"
echo "  JCI:    ./out/jci_main.bin"
echo "  BCF:    ./out/bcf_main.bin"
echo "  BCFG:   ./out/bcfg_main.bin"
echo "  IC:     ./out/ic_main.bin"
echo "  OC:     ./out/oc_main.bin"
echo "  FO:     ./out/fo_main.bin \"TestString\""
echo "  MF:     ./out/mf_main.bin 15 7 3"
echo "  JMPOBF: ./out/jmpobf_main.bin 42 \"hello\""
echo "  CCOBF:  ./out/ccobf_main.bin 10"
if [ -f "$SCRIPT_DIR/out/main.bin" ]; then
    echo "  Main:   ./out/main.bin 5 3"
fi
echo ""
echo "----------------------------------------"
echo "For IDA Pro comparison:"
echo "----------------------------------------"
echo "  Load both versions side by side:"
echo "    - out/{name}_main.bin          (obfuscated)"
echo "    - out/{name}_main_original.bin (original)"
echo ""
