#!/bin/sh
# Build qemu-system-sh4 with the fixes the oracle needs (qemu-sh4.patch): FIPR, FTRV and FSRRA work (FIPR and FTRV take
# FPSCR.PR=0 and number their vectors, as the SH-4 manual says; distro qemu 10.2.1 has FIPR summing fr[m+i]*fr[n+i], FTRV
# always on FV0, and both illegal at PR=0), FSCA exists (it had no case), and ROTR/ROTL set T (they cleared it). Prints the binary's path. About 10 minutes on 6 cores, 1 GB of disk.
#   ports/zeebo/tests/sh4/build_qemu.sh [DIR]
set -e
DIR=${1:-$HOME/projects/sa2-zeebo-stuff/qemu-src}
VER=10.2.1
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$DIR"
cd "$DIR"
[ -f q.tar.xz ] || curl -sSL -o q.tar.xz https://download.qemu.org/qemu-$VER.tar.xz
[ -d qemu-$VER ] || tar xf q.tar.xz
cd qemu-$VER
patch -p2 -N < "$HERE/qemu-sh4.patch" || true   # qemu-fipr.patch is the first, smaller version of this
mkdir -p build && cd build
../configure --target-list=sh4-softmmu --disable-docs --disable-tools --disable-guest-agent --disable-kvm --disable-vnc \
    --disable-gtk --disable-sdl --disable-opengl --disable-curses --disable-slirp --disable-libusb --disable-fdt
nice ninja qemu-system-sh4
echo "$PWD/qemu-system-sh4"
