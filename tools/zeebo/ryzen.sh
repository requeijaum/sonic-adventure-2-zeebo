#!/bin/sh
# Offload heavy work to the ryzen (8 cores, 192.168.1.62). The ideapad has 16 threads but runs the zeebx tests.
#   tools/zeebo/ryzen.sh sync                    rsync the tree (not build/ or .git) to ryzen
#   tools/zeebo/ryzen.sh run 'CMD...'            sync, then run CMD in the remote tree with the ARM toolchain on PATH
#   tools/zeebo/ryzen.sh census [-j8]            full arm_census syntax pass (~40 s there), JSON fetched to build/ryzen-census.json
#   tools/zeebo/ryzen.sh pull PATH...            copy remote files/dirs (relative to the tree) back here
# Remote tree: /mnt/200GB/sonic-adventure-2-zeebo. Toolchain: /mnt/200GB/toolchains/arm/bin (copied from the ideapad's Debian gcc 14.2.1).
set -e
H=192.168.1.62
R=/mnt/200GB/sonic-adventure-2-zeebo
cd "$(dirname "$0")/../.."
sync_tree() { rsync -a --exclude=build/ --exclude=.git/ --exclude=__pycache__/ ./ $H:$R/; }
remote() { ssh $H "export PATH=/mnt/200GB/toolchains/arm/bin:\$PATH LC_ALL=C; cd $R && $1"; }
case "$1" in
  sync) sync_tree ;;
  run) shift; sync_tree; remote "$*" ;;
  census) shift; sync_tree
    remote "SA2_PRELUDE=ports/zeebo/include/zeebo_prelude.h python3 tools/zeebo/arm_census.py /mnt/200GB/sa2-ryzen-work/census.json -j 8 $*" | tail -15
    mkdir -p build; scp -q $H:/mnt/200GB/sa2-ryzen-work/census.json build/ryzen-census.json ;;
  pull) shift; for p in "$@"; do mkdir -p "$(dirname "$p")"; rsync -a $H:$R/$p "$(dirname "$p")/"; done ;;
  *) sed -n 2,8p "$0"; exit 1 ;;
esac
