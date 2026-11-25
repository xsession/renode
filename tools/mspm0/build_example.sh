#!/bin/sh
# Build an MSPM0 SDK DriverLib example out of tree with GCC (SysConfig run through Node).
#   MSPM0_SDK=<sdk> SYSCONFIG=<sysconfig dir> GCC_ARM=<gcc root, bin/arm-none-eabi-gcc> \
#     ./build_example.sh <board, e.g. LP_MSPM0G3507> <example> [out dir]
# Prints the path of the .out (ELF).
set -e
SDK=${MSPM0_SDK:?set MSPM0_SDK}
SYSCFG=${SYSCONFIG:?set SYSCONFIG}
GCC=${GCC_ARM:-/usr}
board=$1; ex=$2
out=${3:-${TMPDIR:-/tmp}/mspm0_examples}
src=$SDK/examples/nortos/$board/driverlib/$ex
[ -d "$src" ] || { echo "no example $src" >&2; exit 1; }
rm -rf "$out/$board/$ex"
mkdir -p "$out/$board"
# only the sources, the SysConfig file and the gcc project (not the IAR/Keil/TI Clang ones)
mkdir -p "$out/$board/$ex"
find "$src" -maxdepth 1 -type f -exec cp {} "$out/$board/$ex/" \;
cp -r "$src/gcc" "$out/$board/$ex/gcc"
cd "$out/$board/$ex/gcc"
cat > imports.mak <<MAK
GCC_ARMCOMPILER ?= $GCC
SYSCONFIG_TOOL ?= node $SYSCFG/dist/cli.js
RM = rm -f
RMDIR = rm -rf
MAK
# DriverLib (linked last, through the generated -T script) needs libgcc's division helpers:
# pull them in up front
sed -e 's|^include \$(MSPM0_SDK_INSTALL_DIR)/imports.mak|include imports.mak|' -e 's|^\(\s*\)-lnosys \\$|\1-lnosys -Wl,-u,__aeabi_uidiv -Wl,-u,__aeabi_uidivmod \\|' makefile > makefile.local
mv makefile.local makefile
make -s MSPM0_SDK_INSTALL_DIR="$SDK" >build.log 2>&1 || { tail -20 build.log >&2; exit 1; }
ls "$PWD"/*.out
