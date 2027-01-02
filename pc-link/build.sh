#!/bin/bash
# TboiDroid Duo, Copyright (C) 2026 espi0207 <https://github.com/espi0207/tboidroid-duo>
# SPDX-License-Identifier: GPL-3.0-only
# build.sh [out folder] [test]: winmm.dll, with i686-w64-mingw32-gcc (posix threads). test: also goes without Steam, for trying it out; not to be given to anybody
set -e; cd "$(dirname "$0")"; O=${1:-out}; mkdir -p "$O"; A=../android; X=; [ "$2" = test ] && X="-DLINK_WITHOUT_STEAM -DDUO_NET_TEST"
CC=i686-w64-mingw32-gcc-posix; F="-O2 -msse2 -mfpmath=sse -ffp-contract=off -fno-strict-aliasing -fwrapv -mstackrealign -fstack-protector-strong -D_WIN32_WINNT=0x0A00 -D_GNU_SOURCE"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; for f in $A/libm/*.c; do $CC -std=gnu11 $F -fno-builtin -w -include $A/libm/duo_libm.h -I$A/libm -Ishim -c $f -o $T/m_$(basename $f .c).o & done; wait
D="-w -Ishim -I$A"; $CC $F -c winmm.S -o $T/winmm_s.o; $CC -std=gnu11 $F $D -DLINK_MODS_FILES -include shim/mods_files.h -c $A/duo_mods_on.c -o $T/mods_on.o; $CC -std=gnu11 $F $D -I../src/upstream/tools/lua-5.3.3/src -include shim/lua_there.h -DLINK_LUA -c $A/duo_same.c -o $T/same.o
$CC -shared -static -static-libgcc -std=gnu11 $F $X -w -include shim/mods_files.h -Ishim -I$A -DLINK_GAME -DLINK_VERSION='"0.4.0"' link.c mods.c winmm.def $A/duo_net.c $A/duo_secure.c $A/monocypher/monocypher.c $T/*.o -o "$O/winmm.dll" \
  -Wl,--dynamicbase,--nxcompat,--enable-stdcall-fixup -lws2_32 -liphlpapi -lwinhttp -lbcrypt -s
ls -la "$O/winmm.dll"
