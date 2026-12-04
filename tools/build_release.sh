#!/usr/bin/env bash
# HALOCLINE — 64k Linux release build (<= 65,536 bytes self-extracting xz dropper)
# Supports:
#   HALOCLINE_USE_NRC=1|0   (default 1: Tensor Core NRC ON; 0: Procedural GI)
#   HALOCLINE_NO_OMP=0|1    (default 0: 16-thread -fopenmp; 1: pthread par_for only)
#   EXTRA_SHIP_FLAGS="..."  (optional overrides; HALOCLINE_NO_TEX_SYNTH=1 & HALOCLINE_NO_FLUID_SIM=1 are default)
#   ALLOW_OVER_64K=0|1      (default 0: enforce <= 65536 B exit status)
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build

HALOCLINE_USE_NRC="${HALOCLINE_USE_NRC:-1}"
HALOCLINE_NO_OMP="${HALOCLINE_NO_OMP:-1}"
EXTRA_SHIP_FLAGS="${EXTRA_SHIP_FLAGS:-}"
ALLOW_OVER_64K="${ALLOW_OVER_64K:-0}"

# 1. Regenerate minified & libshaderc-verified GLSL header
HALOCLINE_USE_NRC="$HALOCLINE_USE_NRC" python3 tools/pack_shaders.py

CC="${CC:-gcc}"
OMP_FLAG="-fopenmp"
if [ "$HALOCLINE_NO_OMP" = "1" ]; then OMP_FLAG=""; fi
LIBS="-lm -lpthread -ldl $OMP_FLAG"

# Core ABI-safe size flags (never use -fshort-enums w/ Vulkan or stack-boundary < 4 w/ glibc SSE!)
CORE_FLAGS="-DHALOCLINE_SHIP -DHALOCLINE_USE_NRC=$HALOCLINE_USE_NRC $EXTRA_SHIP_FLAGS \
 -I/usr/include/freetype2 -msse4.1 $OMP_FLAG -fcf-protection=none -U_FORTIFY_SOURCE \
 -falign-functions=1 -falign-jumps=1 -falign-loops=1 -falign-labels=1 \
 -fno-math-errno -funsafe-math-optimizations -fno-associative-math -ffinite-math-only \
 -fno-trapping-math -fno-signed-zeros -mpreferred-stack-boundary=4 \
 -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-stack-protector \
 -ffile-prefix-map=$PWD=. -fno-ident -fno-plt -ffunction-sections -fdata-sections \
 -fno-pie -no-pie -Wl,--gc-sections -Wl,--as-needed -Wl,--build-id=none -Wl,-z,norelro \
 -Wl,-z,noseparate-code -Wl,--no-eh-frame-hdr -Wl,--hash-style=gnu -Wl,-O1 -s"

LZMA_PASS="-fno-inline-functions-called-once -fno-caller-saves -fno-move-loop-invariants \
 -fno-tree-loop-optimize -fno-tree-tail-merge -fira-algorithm=priority \
 -fno-ipa-pure-const -fno-tree-fre -fno-schedule-insns2 -fno-peephole2"

SIZE_COMMON="-fmerge-all-constants -fomit-frame-pointer -fno-jump-tables \
 -fno-guess-branch-probability -fno-reorder-blocks"
SIZE_NAME="$SIZE_COMMON -Wl,--sort-section=name"
SIZE_ALIGN="$SIZE_COMMON -Wl,--sort-section=alignment"

WIN_BASE="-fno-gcse -fno-tree-sra -fno-strict-aliasing -fno-cse-follow-jumps"
WIN387="-mfpmath=387 $WIN_BASE"
NOINL_EXTRA="-fno-inline-small-functions -fno-inline-functions"

PROFILES=(
  "Oz-ssea|-Oz $LZMA_PASS $SIZE_ALIGN $WIN_BASE"
  "Os-ssea|-Os $LZMA_PASS $SIZE_ALIGN $WIN_BASE"
  "Oz-ssen|-Oz $LZMA_PASS $SIZE_NAME $WIN_BASE"
  "Oz-sseni|-Oz $LZMA_PASS $SIZE_ALIGN $WIN_BASE $NOINL_EXTRA"
  "Oz-387a|-Oz $LZMA_PASS $SIZE_ALIGN $WIN387"
  "Os-387a|-Os $LZMA_PASS $SIZE_ALIGN $WIN387"
)

CAND_PATHS=()
for entry in "${PROFILES[@]}"; do
  pname="${entry%%|*}"
  pflags="${entry#*|}"
  out="build/halocline_cand_${pname}"
  $CC $pflags $CORE_FLAGS -o "$out" src/main.c $LIBS
  strip -s -R .comment -R .note.gnu.property -R .note.ABI-tag -R .note.gnu.build-id \
        -R .eh_frame -R .eh_frame_hdr "$out" 2>/dev/null || true
  CAND_PATHS+=("${pname}|${out}")
done

python3 - "${CAND_PATHS[@]}" <<'PY'
import os
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

def inspect_and_sstrip(path: str):
    """Parse ELF64 section offsets (.text / .rodata), locate ASCII shader run, then sstrip section headers."""
    b = bytearray(open(path, "rb").read())
    e_phoff, e_shoff = struct.unpack_from("<QQ", b, 32)
    e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx = struct.unpack_from("<HHHHH", b, 54)

    sec = {}
    if e_shoff and e_shnum and e_shstrndx < e_shnum:
        shstr_off = struct.unpack_from("<Q", b, e_shoff + e_shstrndx * e_shentsize + 24)[0]
        for i in range(e_shnum):
            off = e_shoff + i * e_shentsize
            sh_name = struct.unpack_from("<I", b, off)[0]
            sh_offset, sh_size = struct.unpack_from("<QQ", b, off + 24)
            end_s = b.find(0, shstr_off + sh_name)
            name = bytes(b[shstr_off + sh_name : end_s]).decode("ascii", errors="ignore")
            sec[name] = (sh_offset, sh_size)

    # Prune dead zero-sized PHDRs (PT_NOTE, PT_GNU_PROPERTY, PT_GNU_STACK) in-place & zero vacated slots
    live_phdrs = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_flags, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align = struct.unpack_from("<IIQQQQQQ", b, off)
        if p_filesz == 0 and p_memsz == 0 and p_type in (4, 0x6474e551, 0x6474e553):
            continue
        live_phdrs.append(bytearray(b[off : off + e_phentsize]))
    if len(live_phdrs) < e_phnum:
        new_phnum = len(live_phdrs)
        new_phsz = new_phnum * e_phentsize
        for j, ph in enumerate(live_phdrs):
            if struct.unpack_from("<I", ph, 0)[0] == 6:  # PT_PHDR
                struct.pack_into("<QQ", ph, 32, new_phsz, new_phsz)
            b[e_phoff + j * e_phentsize : e_phoff + (j + 1) * e_phentsize] = ph
        b[e_phoff + new_phsz : e_phoff + e_phnum * e_phentsize] = b"\x00" * ((e_phnum - new_phnum) * e_phentsize)
        e_phnum = new_phnum
        struct.pack_into("<H", b, 56, e_phnum)

    end = e_phoff + e_phentsize * e_phnum
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        _, _, p_offset, _, _, p_filesz = struct.unpack_from("<IIQQQQ", b, off)
        if p_offset + p_filesz > end:
            end = p_offset + p_filesz
    struct.pack_into("<Q", b, 40, 0)
    struct.pack_into("<HH", b, 60, 0, 0)
    elf = bytes(b[:end])

    text_off, text_sz = sec.get(".text", (0, 0))
    ro_off, _ = sec.get(".rodata", (0, 0))
    split_code = ro_off if (ro_off and ro_off >= text_off + text_sz and ro_off < end) else (text_off + text_sz)
    if split_code <= 0 or split_code >= end:
        split_code = 0

    # Locate exact contiguous ASCII SHADER_BLOB span inside .rodata
    str_off = 0
    str_end = 0
    if split_code:
        for needle in (b"#define A ", b"#define B ", b"#define C ", b"layout(binding=0)"):
            idx = elf.find(needle, split_code)
            if idx != -1:
                str_off = idx
                break
        if str_off >= split_code + 512 and end - str_off >= 4096:
            p = str_off
            while p < end and ((32 <= elf[p] < 127) or elf[p] in (0, 9, 10)):
                p += 1
            str_end = p
        else:
            str_off = 0

    return elf, split_code, str_off, str_end

def xz_compress(data: bytes, fmt: str, bcj: str, lc: int, lp: int, pb: int, nice: int, delta: int = 0, mf: str = "bt4") -> bytes:
    cmd = ["xz", f"--format={fmt}"]
    if fmt == "xz":
        cmd.append("--check=none")
    if bcj:
        cmd.append(bcj)
    if delta:
        cmd.append(f"--delta=dist={delta}")
    lz = "lzma1" if fmt == "raw" else "lzma2"
    cmd.append(f"--{lz}=preset=9e,dict=4MiB,lc={lc},lp={lp},pb={pb},mf={mf},nice={nice},depth=1000")
    return subprocess.run(cmd, input=data, stdout=subprocess.PIPE, check=True).stdout

def lzma1_dec_flag(lc: int, lp: int, pb: int) -> str:
    parts = []
    if lc != 3: parts.append(f"lc={lc}")
    if lp != 0: parts.append(f"lp={lp}")
    if pb != 2: parts.append(f"pb={pb}")
    return "--lzma1" + ("=" + ",".join(parts) if parts else "")

def sweep_chunk(pool: ThreadPoolExecutor, data: bytes, fmt: str, bcjs, lcs, lps, pbs, nices, deltas=(0,), mfs=("bt4",)):
    jobs = []
    for bcj in bcjs:
        for delta in deltas:
            if bcj and delta:
                continue
            for mf in mfs:
                for lc in lcs:
                    for lp in lps:
                        if lc + lp > 4:  # XZ/LZMA hard invariant: lc + lp <= 4
                            continue
                        for pb in pbs:
                            for nice in nices:
                                cfg = (bcj, delta, lc, lp, pb, nice, mf)
                                jobs.append((cfg, pool.submit(xz_compress, data, fmt, bcj, lc, lp, pb, nice, delta, mf)))
    best_cfg, best_bytes = None, None
    for cfg, fut in jobs:
        out = fut.result()
        if best_bytes is None or len(out) < len(best_bytes):
            best_cfg, best_bytes = cfg, out
    return best_cfg, best_bytes

def build_dual_raw_dropper(p1: bytes, cfg1, p2: bytes, cfg2):
    bcj1, _, lc1, lp1, pb1, _, _ = cfg1
    _,    _, lc2, lp2, pb2, _, _ = cfg2
    b1 = f" {bcj1}" if bcj1 else ""
    f1 = lzma1_dec_flag(lc1, lp1, pb1)
    f2 = lzma1_dec_flag(lc2, lp2, pb2)
    n1 = len(p1)
    s1 = 160
    for _ in range(5):
        s2 = s1 + n1
        extract = f'(tail -c+{s1} "$0"|head -c{n1}|xz -dFraw{b1} {f1};tail -c+{s2} "$0"|xz -dFraw {f2})'
        stub = f'#!/bin/sh\na=/tmp/h$$;{extract}>$a;chmod +x $a;$a "$@";rm $a\n'.encode("ascii")
        if len(stub) + 1 == s1:
            break
        s1 = len(stub) + 1
    return stub + p1 + p2, len(stub), extract

def build_uni_raw_dropper(p: bytes, cfg):
    bcj, _, lc, lp, pb, _, _ = cfg
    b = f" {bcj}" if bcj else ""
    f = lzma1_dec_flag(lc, lp, pb)
    extract = f'tail -n+3 "$0"|xz -dFraw{b} {f}'
    stub = f'#!/bin/sh\na=/tmp/h;{extract}>$a;chmod +x $a;$a "$@";rm $a\n'.encode("ascii")
    return stub + p, len(stub), extract

def build_xz_dropper(payload: bytes):
    extract = 'tail -n+3 "$0"|xz -d'
    stub = f'#!/bin/sh\na=/tmp/h;{extract}>$a;chmod +x $a;$a "$@";rm $a\n'.encode("ascii")
    return stub + payload, len(stub), extract

cands = []
for arg in sys.argv[1:]:
    pname, path = arg.split("|", 1)
    elf, split_code, str_off, str_end = inspect_and_sstrip(path)
    cands.append((pname, path, elf, split_code, str_off, str_end))

with ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 4)) as pool:
    # Fast probe across all compiler profiles (unified, dual-split, and tri-split estimate)
    probe_scores = []
    for pname, path, elf, sc, so, se in cands:
        fu = pool.submit(xz_compress, elf, "raw", "--x86", 3, 0, 0, 128)
        if sc:
            f1 = pool.submit(xz_compress, elf[:sc], "raw", "--x86", 1, 0, 0, 128)
            f2 = pool.submit(xz_compress, elf[sc:], "raw", "",      3, 0, 0, 128)
            u_est = len(fu.result())
            s_est = len(f1.result()) + len(f2.result())
            est = min(u_est, s_est)
        else:
            u_est = s_est = est = len(fu.result())
        probe_scores.append((est, pname, path, elf, sc, so, se))
        print(f"  profile {pname:8s}: unpacked {len(elf):7d} B | uni ~{u_est:6d} B | split ~{s_est:6d} B (sc={sc}, so={so}, se={se})")

    probe_scores.sort(key=lambda x: x[0])
    best_total = None
    best_info = None

    # Exhaustive multi-strategy sweep on top-2 compiler profiles
    for _, pname, _, elf, sc, so, se in probe_scores[:2]:
        # Strategy 1: Unified raw LZMA1 (full lc=0..4, lp=0..1, pb=0..2, nice=48..273, mf=bt4|bt2 sweep)
        u_cfg, u_bytes = sweep_chunk(pool, elf, "raw", ("--x86", ""), (0, 1, 2, 3, 4), (0, 1), (0, 1, 2), (48, 64, 128, 273), (0,), ("bt4", "bt2"))
        u_drop, u_stub, u_ext = build_uni_raw_dropper(u_bytes, u_cfg)
        cand_list = [("uni-raw", u_drop, u_stub, u_ext, f"bcj='{u_cfg[0]}' lc={u_cfg[2]} lp={u_cfg[3]} pb={u_cfg[4]} nice={u_cfg[5]} mf={u_cfg[6]}")]

        # Strategy 1b: Unified .xz (69B stub)
        ux_cfg, ux_bytes = sweep_chunk(pool, elf, "xz", ("--x86", ""), (0, 1, 2, 3, 4), (0, 1), (0, 1, 2), (128, 273), (0,), ("bt4", "bt2"))
        ux_drop, ux_stub, ux_ext = build_xz_dropper(ux_bytes)
        cand_list.append(("uni-xz", ux_drop, ux_stub, ux_ext, f"bcj='{ux_cfg[0]}' lc={ux_cfg[2]} lp={ux_cfg[3]} pb={ux_cfg[4]} mf={ux_cfg[6]}"))

        if sc:
            p1_raw, p2_raw = elf[:sc], elf[sc:]
            # Strategy 2: Dual-stream raw LZMA1 (code w/ --x86 + rodata w/o --x86)
            c1, b1 = sweep_chunk(pool, p1_raw, "raw", ("--x86", ""), (0, 1, 2, 3), (0, 1), (0, 2), (128, 273))
            c2, b2 = sweep_chunk(pool, p2_raw, "raw", ("",),         (0, 1, 2, 3), (0, 1, 2), (0, 2), (128, 273))
            d_drop, d_stub, d_ext = build_dual_raw_dropper(b1, c1, b2, c2)
            cand_list.append((
                "dual-raw", d_drop, d_stub, d_ext,
                f"code={len(b1)}B({c1[0]} lc={c1[2]},lp={c1[3]},pb={c1[4]}) + data={len(b2)}B(lc={c2[2]},lp={c2[3]},pb={c2[4]})"
            ))

            # Strategy 3a: Dual-stream concatenated .xz (--check=none, 71B stub!)
            x1_cfg, x1 = sweep_chunk(pool, p1_raw, "xz", ("--x86", ""), (0, 1, 2, 3), (0, 1), (0, 2), (273,))
            x2_cfg, x2 = sweep_chunk(pool, p2_raw, "xz", ("",),         (0, 1, 2, 3), (0, 1, 2), (0, 2), (273,))
            x2_drop, x2_stub, x2_ext = build_xz_dropper(x1 + x2)
            cand_list.append((
                "dual-xz", x2_drop, x2_stub, x2_ext,
                f"code={len(x1)}B({x1_cfg[0]} lc={x1_cfg[2]},lp={x1_cfg[3]},pb={x1_cfg[4]}) + data={len(x2)}B(lc={x2_cfg[2]},lp={x2_cfg[3]},pb={x2_cfg[4]})"
            ))

            # Strategy 3b: Triple-stream concatenated .xz (code + binary rodata + ASCII shaders, 71B stub!)
            if so:
                m_cfg, xm = sweep_chunk(pool, elf[sc:so], "xz", ("",), (0, 1, 2, 3), (0, 1, 2), (0, 2), (273,), (0, 4))
                s_cfg, xs = sweep_chunk(pool, elf[so:],   "xz", ("",), (2, 3),       (0, 1),    (0, 2), (273,))
                x3_drop, x3_stub, x3_ext = build_xz_dropper(x1 + xm + xs)
                cand_list.append((
                    "tri-xz", x3_drop, x3_stub, x3_ext,
                    f"code={len(x1)}B + bin={len(xm)}B(d={m_cfg[1]},lc={m_cfg[2]},lp={m_cfg[3]},pb={m_cfg[4]}) + ascii={len(xs)}B(lc={s_cfg[2]},pb={s_cfg[4]})"
                ))
                # Strategy 3c: Quad-stream concatenated .xz if binary tables trail SHADER_BLOB
                if se > so + 4096 and len(elf) - se >= 1024:
                    sa_cfg, xsa = sweep_chunk(pool, elf[so:se], "xz", ("",), (2, 3),       (0, 1),    (0, 2), (273,))
                    t_cfg,  xt  = sweep_chunk(pool, elf[se:],   "xz", ("",), (0, 1, 2, 3), (0, 1, 2), (0, 2), (273,), (0, 4))
                    x4_drop, x4_stub, x4_ext = build_xz_dropper(x1 + xm + xsa + xt)
                    cand_list.append((
                        "quad-xz", x4_drop, x4_stub, x4_ext,
                        f"code={len(x1)}B + bin={len(xm)}B + sh={len(xsa)}B(lc={sa_cfg[2]},pb={sa_cfg[4]}) + tail={len(xt)}B(d={t_cfg[1]},lp={t_cfg[3]})"
                    ))

        for mode, drop, stub_sz, ext_cmd, desc in cand_list:
            print(f"    [{pname:8s}] {mode:8s}: {len(drop):6d} B (stub={stub_sz}B | {desc})")
            if best_total is None or len(drop) < best_total:
                best_total = len(drop)
                best_info = (pname, elf, mode, drop, stub_sz, ext_cmd, desc)

pname, elf, mode, drop, stub_sz, ext_cmd, desc = best_info
open("build/halocline_unpacked", "wb").write(elf)
os.chmod("build/halocline_unpacked", 0o755)
open("build/halocline", "wb").write(drop)
os.chmod("build/halocline", 0o755)

for _, path, _, _, _, _ in cands:
    try:
        os.remove(path)
    except OSError:
        pass

# Byte-for-byte extraction self-verification using exact dropper shell command!
verify_path = "build/halocline_verify"
res = subprocess.run(
    ["/bin/sh", "-c", ext_cmd + ' > "$1"', "build/halocline", verify_path],
    stderr=subprocess.PIPE
)
if res.returncode != 0:
    raise RuntimeError(f"Dropper extraction self-verify failed (rc={res.returncode}): {res.stderr.decode(errors='replace')}")
got = open(verify_path, "rb").read()
os.remove(verify_path)
if got != elf:
    raise RuntimeError(f"Dropper extraction mismatch! expected {len(elf)} B, got {len(got)} B")

print(f"unpacked ELF : {len(elf)} bytes (build/halocline_unpacked) [{pname}]")
print(f"LZMA dropper : {len(drop)} bytes (build/halocline) [{pname} {mode} stub={stub_sz}B | {desc}] (self-verify OK)")
PY

SZ=$(stat -c %s build/halocline)
if [ "$SZ" -gt 65536 ]; then
  echo "WARNING: over 65536 bytes by $((SZ - 65536)) bytes!"
  if [ "$ALLOW_OVER_64K" != "1" ]; then
    exit 1
  fi
else
  echo "OK: $((65536 - SZ)) bytes free under 64 KB budget!"
fi
