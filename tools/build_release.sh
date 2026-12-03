#!/usr/bin/env bash
# HALOCLINE — 64k Linux release build (<= 65,536 bytes self-extracting xz dropper)
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build

# Regenerate minified GLSL header
python3 tools/pack_shaders.py

CC=${CC:-gcc}
LIBS="-lX11 -lasound -lm -lpthread -ldl -fopenmp"

# Size-optimal compiler flags (proven LZMA-friendly instruction layout on Ubuntu 26.04 gcc)
COMMON_FLAGS="-DHALOCLINE_SHIP -I/usr/include/freetype2 -msse4.1 -fopenmp -fcf-protection=none -U_FORTIFY_SOURCE \
 -fno-inline-functions-called-once -fno-caller-saves -fno-move-loop-invariants \
 -fno-tree-loop-optimize -fno-tree-tail-merge -fira-algorithm=priority \
 -fno-ipa-pure-const -fno-tree-fre -fno-schedule-insns2 -fno-peephole2 \
 -falign-functions=1 -falign-jumps=1 -falign-loops=1 -falign-labels=1 \
 -ffast-math -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-stack-protector \
 -ffile-prefix-map=$PWD=. -fno-ident -fno-plt -ffunction-sections -fdata-sections \
 -fno-pie -no-pie -Wl,--gc-sections -Wl,--build-id=none -Wl,-z,norelro \
 -Wl,-z,noseparate-code -Wl,--hash-style=gnu -Wl,-O1 -s"

# Search both -Oz and -Os and LZMA1 parameters (with/without x86 BCJ filter) for smallest 64k stream
best=
best_lc=3
best_lp=0
best_pb=0
best_bcj="--x86"
best_opt="-Oz"

# Safe ELF section-header stripper (Linux execve only uses Program Headers, never Section Headers)
sstrip_elf() {
  python3 - "$1" <<'PY'
import struct, sys
p = sys.argv[1]
b = bytearray(open(p, "rb").read())
e_phoff = struct.unpack_from("<Q", b, 32)[0]
e_phentsize, e_phnum = struct.unpack_from("<HH", b, 54)
end = e_phoff + e_phentsize * e_phnum
for i in range(e_phnum):
    off = e_phoff + i * e_phentsize
    p_type, p_flags, p_offset, p_vaddr, p_paddr, p_filesz = struct.unpack_from("<IIQQQQ", b, off)
    if p_offset + p_filesz > end:
        end = p_offset + p_filesz
# Zero e_shoff (40..48), e_shnum (60..62), e_shstrndx (62..64)
struct.pack_into("<Q", b, 40, 0)
struct.pack_into("<HH", b, 60, 0, 0)
open(p, "wb").write(b[:end])
PY
}

for opt in -Oz -Os; do
  $CC $opt $COMMON_FLAGS -o build/halocline_try src/main.c $LIBS
  strip -s -R .comment -R .note.gnu.property -R .note.ABI-tag -R .eh_frame -R .eh_frame_hdr build/halocline_try 2>/dev/null || true
  sstrip_elf build/halocline_try
  for bcj in "--x86" ""; do
    for lc in 0 1 2 3; do
      for lp in 0 1; do
        for pb in 0 2; do
          for nice in 128 273; do
            xz --format=raw $bcj --lzma1=preset=9e,lc=$lc,lp=$lp,pb=$pb,mf=bt4,nice=$nice,depth=1000 -c build/halocline_try > build/try.lzma
            n=$(stat -c %s build/try.lzma)
            if [ -z "$best" ] || [ "$n" -lt "$best" ]; then
              best=$n; best_lc=$lc; best_lp=$lp; best_pb=$pb; best_bcj="$bcj"; best_opt="$opt"
              mv build/try.lzma build/payload.lzma
              cp build/halocline_try build/halocline_unpacked
            fi
          done
        done
      done
    done
  done
done
rm -f build/try.lzma build/halocline_try
echo "unpacked ELF : $(stat -c %s build/halocline_unpacked) bytes (build/halocline_unpacked) [$best_opt]"

BCJ_FLAG=""
if [ -n "$best_bcj" ]; then BCJ_FLAG=" --x86"; fi
printf '#!/bin/sh\na=${XDG_RUNTIME_DIR:-/tmp}/h$$;trap "rm -f $a" 0;trap exit 1 2 15;tail -n+3 "$0"|xz -dcFraw%s --lzma1=lc=%d,lp=%d,pb=%d>$a;chmod +x $a;$a "$@"\n' "$BCJ_FLAG" "$best_lc" "$best_lp" "$best_pb" > build/halocline
cat build/payload.lzma >> build/halocline
chmod +x build/halocline
rm -f build/payload.lzma

SZ=$(stat -c %s build/halocline)
echo "LZMA dropper : $SZ bytes (build/halocline) [$best_opt bcj='$best_bcj' lc=$best_lc lp=$best_lp pb=$best_pb]"
if [ "$SZ" -gt 65536 ]; then
  echo "WARNING: over 65536 bytes by $((SZ - 65536)) bytes!"
  exit 1
else
  echo "OK: $((65536 - SZ)) bytes free under 64 KB budget!"
fi
