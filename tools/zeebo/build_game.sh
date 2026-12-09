#!/bin/sh
# The whole chain for build/zeebo/sa2g.mod, from the C of the tree:
#   1. every source to an ARM object (build/zeebo/res), arm_census.py with SA2_OBJ and the optimising flags
#   2. link_census.py: the list of the resident's objects, and its undefined names
#   3. link_programs.py: each overlay program as one object (build/zeebo/progs) and the table the loader asks (programs_zeebo.c)
#   4. the files the table and the loader hook add, then the list again
#   5. make game
# GEN is where the generated bodies of the upstream build live (its build/gen); the disc's files: tools/zeebo/stage_disc.py.
set -e
cd "$(dirname "$0")/../.."
GEN=${GEN:-$HOME/projects/sa2-zeebo-stuff/gen-from-ryzen/gen}
export SA2_OBJ=$PWD/build/zeebo/res SA2_PRELUDE=ports/zeebo/include/zeebo_prelude.h SA2_GEN=$GEN
export SA2_OPT="-O2 -ffunction-sections -fdata-sections -fno-tree-vectorize -fno-tree-loop-distribute-patterns -march=armv6 -mno-thumb-interwork"
mkdir -p "$SA2_OBJ"
nice -n 10 python3 tools/zeebo/arm_census.py "${CENSUS_JSON:-build/zeebo/census.json}" -j "${JOBS:-4}" | head -1
python3 tools/zeebo/link_census.py "$SA2_OBJ" | head -3
python3 tools/zeebo/link_programs.py "$SA2_OBJ" build/zeebo/progs ports/zeebo/src/programs_zeebo.c | tail -5
python3 tools/zeebo/cc_one.py ports/zeebo/src/programs_zeebo.c
python3 tools/zeebo/link_census.py "$SA2_OBJ" | head -3
make -C ports/zeebo game
python3 tools/zeebo/gen_ovl.py build/zeebo/sa2g.elf build/zeebo/progs build/zeebo/ovl | tail -1   # make game does this too
