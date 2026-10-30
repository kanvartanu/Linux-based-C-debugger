#!/bin/bash
set -euo pipefail

# Reference implementation of the debugger.  CL_* wraps ptrace, ML_* owns the
# DWARF model and the breakpoint/set/watch state, Dbgr_Entry.c is the command
# loop.  Debug info and disassembly are read from dwarfdump and objdump.

SRC="$(dirname "$0")/src"

mkdir -p /app
cp "$SRC"/*.c "$SRC"/*.h /app/

cd /app
gcc -Wall -o trnsDebgr *.c
