#!/usr/bin/env python3
"""Compile one source the way arm_census.py's SA2_OBJ/SA2_OPT build does, into SA2_OBJ: for a quick rebuild of a file.
   SA2_OBJ=build/zeebo/res SA2_OPT="-O2 ..." SA2_PRELUDE=... SA2_GEN=... python3 tools/zeebo/cc_one.py path/to/file.c [...]"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import arm_census as a
fl = a.flags([], True)
for p in sys.argv[1:]:
    r = a.run((p, fl))
    print(p, "ok" if r["ok"] else r["first"])
