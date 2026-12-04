#!/usr/bin/env python3
"""Minify all GLSL compute shaders in src/shaders/ into src/shaders_packed.h
for the 64k release build (compiled at preload time by libshaderc.so.1).
Performs:
  - HALOCLINE_DEV (and optional USE_NRC) preprocessor stripping
  - High-VRAM 4096^2 PBR atlas & 1024^2 caustic constant wiring
  - Safe constant #define inlining & 4-sig-fig float literal compaction
  - Frequency-optimal 1-char uppercase macros + 1-char lowercase identifier pool
  - Single contiguous NUL-separated SHADER_BLOB (zero pointer table / macro dup)
  - Live libshaderc.so.1 compilation verification across every active stage."""
import ctypes
import lzma
import os
import re
import string
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SD = os.path.join(ROOT, "src", "shaders")
OUT = os.path.join(ROOT, "src", "shaders_packed.h")

STAGES_ALL = [
    ("bake_noise.comp",   True,  False, ""),
    ("bake_caustic.comp", True,  False, ""),
    ("bake_world.comp",   True,  False, ""),
    ("bake_mats.comp",    True,  False, ""),
    ("sim_boids.comp",    True,  False, ""),
    ("scene.comp",        True,  True,  "#define USE_NRC 1\n"),
    ("taa.comp",          True,  False, ""),
    ("dof_bloom.comp",    True,  False, ""),
    ("post.comp",         True,  False, ""),
    ("nrc_train.comp",    False, False, "#extension GL_NV_cooperative_vector : require\n"),
    ("nrc_adam.comp",     False, False, ""),
]

GLSL_RESERVED = set("""
void bool int uint float double vec2 vec3 vec4 bvec2 bvec3 bvec4 ivec2 ivec3 ivec4 uvec2 uvec3 uvec4
dvec2 dvec3 dvec4 mat2 mat3 mat4 mat2x2 mat2x3 mat2x4 mat3x2 mat3x3 mat3x4 mat4x2 mat4x3 mat4x4
float16_t f16vec2 f16vec3 f16vec4 int16_t uint16_t int8_t uint8_t int64_t uint64_t
struct const uniform buffer readonly writeonly coherent volatile restrict shared in out inout layout
binding set std430 std140 push_constant offset align
local_size_x local_size_y local_size_z
rgba32f rgba16f rg32f rg16f r32f r16f rgba16 rgba8 rg16 rg8 r16 r8 rgba32i rgba16i rgba8i r32i rgba32ui rgba16ui rgba8ui r32ui
if else for while do switch case default break continue return discard true false main
sampler1D sampler2D sampler3D samplerCube sampler2DArray samplerBuffer isampler2D usampler2D
image1D image2D image3D imageCube image2DArray imageBuffer iimage2D uimage2D
accelerationStructureEXT rayQueryEXT
coopvecNV coopVecLoadNV coopVecStoreNV coopVecMatMulNV coopVecMatMulAddNV
coopVecOuterProductAccumulateNV coopVecReduceSumAccumulateNV
rayQueryInitializeEXT rayQueryProceedEXT rayQueryTerminateEXT
rayQueryGenerateIntersectionEXT rayQueryConfirmIntersectionEXT
rayQueryGetIntersectionTypeEXT rayQueryGetIntersectionTEXT rayQueryGetIntersectionInstanceCustomIndexEXT
rayQueryGetIntersectionInstanceIdEXT rayQueryGetIntersectionInstanceShaderBindingTableRecordOffsetEXT
rayQueryGetIntersectionGeometryIndexEXT rayQueryGetIntersectionPrimitiveIndexEXT
rayQueryGetIntersectionBarycentricsEXT rayQueryGetIntersectionFrontFaceEXT
rayQueryGetIntersectionCandidateAABBOpaqueEXT rayQueryGetIntersectionObjectRayDirectionEXT
rayQueryGetIntersectionObjectRayOriginEXT rayQueryGetWorldRayDirectionEXT rayQueryGetWorldRayOriginEXT
rayQueryGetIntersectionObjectToWorldEXT rayQueryGetIntersectionWorldToObjectEXT
rayQueryGetRayTMinEXT rayQueryGetRayFlagsEXT
radians degrees sin cos tan asin acos atan sinh cosh tanh asinh acosh atanh
pow exp log exp2 log2 sqrt inversesqrt
abs sign floor trunc round roundEven ceil fract mod modf min max clamp mix step smoothstep
isnan isinf floatBitsToInt floatBitsToUint intBitsToFloat uintBitsToFloat fma frexp ldexp
packUnorm2x16 packSnorm2x16 packUnorm4x8 packSnorm4x8 unpackUnorm2x16 unpackSnorm2x16 unpackUnorm4x8 unpackSnorm4x8
packHalf2x16 unpackHalf2x16 packDouble2x32 unpackDouble2x32
length distance dot cross normalize faceforward reflect refract
matrixCompMult outerProduct transpose determinant inverse
lessThan lessThanEqual greaterThan greaterThanEqual equal notEqual any all not
uaddCarry usubBorrow umulExtended imulExtended bitfieldExtract bitfieldInsert bitfieldReverse bitCount findLSB findMSB
textureSize textureQueryLod textureQueryLevels textureSamples
texture textureProj textureLod textureOffset texelFetch texelFetchOffset textureProjOffset textureLodOffset
textureProjLod textureProjLodOffset textureGrad textureGradOffset textureProjGrad textureProjGradOffset
textureGather textureGatherOffset textureGatherOffsets
imageSize imageSamples imageLoad imageStore imageAtomicAdd imageAtomicMin imageAtomicMax
imageAtomicAnd imageAtomicOr imageAtomicXor imageAtomicExchange imageAtomicCompSwap
atomicAdd atomicMin atomicMax atomicAnd atomicOr atomicXor atomicExchange atomicCompSwap
barrier memoryBarrier memoryBarrierAtomicCounter memoryBarrierBuffer memoryBarrierShared memoryBarrierImage groupMemoryBarrier
subgroupBarrier subgroupMemoryBarrier subgroupElect subgroupAll subgroupAny subgroupAllEqual
subgroupBroadcast subgroupBroadcastFirst subgroupBallot subgroupInverseBallot subgroupBallotBitExtract
subgroupBallotBitCount subgroupBallotInclusiveBitCount subgroupBallotExclusiveBitCount
subgroupBallotFindLSB subgroupBallotFindMSB subgroupShuffle subgroupShuffleXor subgroupShuffleUp subgroupShuffleDown
subgroupAdd subgroupMul subgroupMin subgroupMax subgroupAnd subgroupOr subgroupXor
subgroupInclusiveAdd subgroupInclusiveMul subgroupExclusiveAdd subgroupExclusiveMul
define undef ifdef ifndef elif endif pragma extension version require enable warn disable line error
HALOCLINE_DEV HALOCLINE_SHIP USE_NRC
""".split())

EXT_PROTECTED = {"USE_NRC", "HALOCLINE_DEV", "HALOCLINE_SHIP"}

# Candidate GLSL built-ins & keywords for compact uppercase macro aliasing
MACRO_CANDIDATES = [
    "gl_CooperativeVectorMatrixLayoutTrainingOptimalNV",
    "gl_RayQueryCommittedIntersectionNoneEXT",
    "rayQueryGetIntersectionInstanceCustomIndexEXT",
    "rayQueryGetIntersectionPrimitiveIndexEXT",
    "rayQueryGetIntersectionBarycentricsEXT",
    "rayQueryGetIntersectionObjectToWorldEXT",
    "coopVecOuterProductAccumulateNV",
    "coopVecReduceSumAccumulateNV",
    "rayQueryGetIntersectionTypeEXT",
    "rayQueryGetIntersectionTEXT",
    "gl_ComponentTypeFloat16NV",
    "gl_ComponentTypeFloat32NV",
    "accelerationStructureEXT",
    "rayQueryInitializeEXT",
    "gl_GlobalInvocationID",
    "rayQueryProceedEXT",
    "coopVecMatMulAddNV",
    "greaterThanEqual",
    "coopVecMatMulNV",
    "uintBitsToFloat",
    "coopVecLoadNV",
    "sampler2DArray",
    "image2DArray",
    "rayQueryEXT",
    "inversesqrt",
    "smoothstep",
    "textureLod",
    "imageStore",
    "imageLoad",
    "imageSize",
    "normalize",
    "float16_t",
    "coopvecNV",
    "atomicAdd",
    "local_size_x",
    "readonly",
    "uniform",
    "sampler2D",
    "sampler3D",
    "rgba16f",
    "image2D",
    "image3D",
    "refract",
    "reflect",
    "binding",
    "layout",
    "std430",
    "buffer",
    "return",
    "length",
    "float",
    "clamp",
    "fract",
    "const",
    "rgba8",
    "false",
    "ivec2",
    "ivec3",
    "uvec2",
    "uvec3",
    "uvec4",
    "cross",
    "floor",
    "true",
    "void",
    "bool",
    "else",
    "vec3",
    "vec2",
    "vec4",
    "uint",
    "sqrt",
    "int",
    "for",
    "mix",
    "dot",
    "max",
    "min",
    "sin",
    "cos",
    "abs",
    "exp",
    "pow",
    "if",
]

# Single uppercase letters excluding numeric suffixes E, F, U
MACRO_1CHAR = [c for c in string.ascii_uppercase if c not in ("E", "F", "U")]
MACRO_2CHAR = [f"_{c}" for c in string.ascii_uppercase + string.digits]

SWIZZLE_SETS = (set("xyzw"), set("rgba"), set("stpq"))
NUM_SUFFIX_CHARS = set("eEfFuU")


def is_swizzle(w: str) -> bool:
    return len(w) <= 4 and any(all(c in s for c in w) for s in SWIZZLE_SETS)


def strip_comments_and_ifdefs(s: str, strip_macros: set) -> str:
    s = re.sub(r"/\*.*?\*/", "", s, flags=re.S)
    s = re.sub(r"//[^\n]*", "", s)
    # Wire 4096^2 PBR atlas & 1024^2 live caustics seamlessly when shaders still define 2048/512u
    s = re.sub(r"#\s*define\s+CAUST_SZ\s+512u\b", "#define CAUST_SZ 1024u", s)
    s = re.sub(r"#\s*define\s+MAT_SZ\s+2048\b", "#define MAT_SZ 4096", s)
    out = []
    # Stack entries: [mode, emit] where mode in ("strip", "keep_not", "pass", "nested")
    stack = []
    for line in s.splitlines():
        st = line.strip()
        active = all(f[1] for f in stack)
        m_ifdef = re.match(r"#\s*ifdef\s+([A-Za-z_][A-Za-z0-9_]*)\b", st)
        m_ifndef = re.match(r"#\s*ifndef\s+([A-Za-z_][A-Za-z0-9_]*)\b", st)
        if m_ifdef:
            if not active:
                stack.append(["nested", False])
            elif m_ifdef.group(1) in strip_macros:
                stack.append(["strip", False])
            else:
                stack.append(["pass", True])
                out.append(line)
            continue
        if m_ifndef:
            if not active:
                stack.append(["nested", False])
            elif m_ifndef.group(1) in strip_macros:
                stack.append(["keep_not", True])
            else:
                stack.append(["pass", True])
                out.append(line)
            continue
        if re.match(r"#\s*if\b", st):
            if not active:
                stack.append(["nested", False])
            else:
                stack.append(["pass", True])
                out.append(line)
            continue
        if re.match(r"#\s*else\b", st) and stack:
            top = stack[-1]
            if top[0] == "strip":
                top[1] = True
            elif top[0] == "keep_not":
                top[1] = False
            elif top[0] == "pass" and active:
                out.append(line)
            continue
        if re.match(r"#\s*endif\b", st) and stack:
            top = stack.pop()
            if top[0] == "pass":
                out.append(line)
            continue
        if active:
            out.append(line)
    return "\n".join(out)


def inline_simple_defines(files: dict) -> dict:
    """Inline trivial atomic numeric #define NAME VAL (len(VAL) <= 3, e.g. MAT_* 0..23, NRC_IN 64)."""
    cond_refs = set()
    defs = {}
    multi = set()
    for txt in files.values():
        for line in txt.splitlines():
            st = line.strip()
            if st.startswith(("#ifdef", "#ifndef", "#if", "#elif", "#undef")):
                for m in re.finditer(r"\b([A-Za-z_][A-Za-z0-9_]*)\b", st):
                    cond_refs.add(m.group(1))
            elif st.startswith("#define"):
                parts = st.split(None, 2)
                if len(parts) == 3:
                    k, v = parts[1], parts[2].strip()
                    if k in defs and defs[k] != v:
                        multi.add(k)
                    defs[k] = v

    inline_map = {}
    for k, v in defs.items():
        if k in cond_refs or k in multi or k in EXT_PROTECTED or "(" in k:
            continue
        if (re.fullmatch(r"[0-9]+u?", v) and len(v) <= 3) or re.fullmatch(r"0\.0*", v) or re.fullmatch(r"gl_[A-Za-z0-9_]+", v):
            inline_map[k] = "0." if re.fullmatch(r"0\.0*", v) else v
    if not inline_map:
        return files

    in_re = re.compile(r"(?<!\.)\b(" + "|".join(re.escape(k) for k in sorted(inline_map, key=len, reverse=True)) + r")\b")
    out_files = {}
    for fn, txt in files.items():
        lines = []
        for line in txt.splitlines():
            st = line.strip()
            if st.startswith("#define"):
                parts = st.split(None, 2)
                if len(parts) >= 2 and parts[1] in inline_map:
                    continue
                if len(parts) == 3:
                    parts[2] = in_re.sub(lambda m: inline_map[m.group(0)], parts[2])
                    lines.append(" ".join(parts))
                    continue
            elif st.startswith("#"):
                lines.append(line)
                continue
            lines.append(in_re.sub(lambda m: inline_map[m.group(0)], line))
        out_files[fn] = "\n".join(lines)
    return out_files


def compact_float_token(m: re.Match) -> str:
    raw = m.group(0)
    val = float(raw)
    if val == 0.0:
        return "0."
    # Normalize leading/trailing zeros first without rounding
    s = raw
    if "." in s:
        ip, fp = s.split(".", 1)
        fp = fp.rstrip("0")
        if ip == "0" and fp:
            norm = "." + fp
        elif ip == "0" and not fp:
            norm = "0."
        else:
            norm = ip + "." + fp
    else:
        norm = s
    # Never round numbers >= 10.0 (preserves exact timestamps 142.5, 168.75, 4294967296.0, etc.)
    if val >= 10.0:
        return norm
    # Safe 4-significant-figure compaction for 0 < val < 10.0
    cand = f"{val:.4g}"
    if "e" in cand or "E" in cand:
        cand = re.sub(r"e([+-])0+(\d)", r"e\1\2", cand.lower())
        cand = cand.replace("e+", "e")
    else:
        if "." not in cand:
            cand += "."
        else:
            ip, fp = cand.split(".", 1)
            fp = fp.rstrip("0")
            cand = ("." + fp) if (ip == "0" and fp) else (ip + "." + fp)
    return cand if len(cand) < len(norm) else norm


FLOAT_RE = re.compile(r"(?<![0-9A-Za-z_.])(?:[0-9]+\.[0-9]*|\.[0-9]+)(?![0-9A-Za-z_eE.])")
VEC_ZERO_1 = re.compile(r"\b(vec[234])\(([0-9]+)\.\)")
VEC_ZERO_2 = re.compile(r"\b(vec2)\(([0-9]+)\.,([0-9]+)\.\)")
VEC_ZERO_3 = re.compile(r"\b(vec3)\(([0-9]+)\.,([0-9]+)\.,([0-9]+)\.\)")
VEC_ZERO_4 = re.compile(r"\b(vec4)\(([0-9]+)\.,([0-9]+)\.,([0-9]+)\.,([0-9]+)\.\)")
FLT_INT_RE = re.compile(r"\bfloat\(([0-9]{1,4})\)")
INT_U_RE   = re.compile(r"\bint\(([0-9]+)u\)")


def compact_floats_line(s: str) -> str:
    s = FLOAT_RE.sub(compact_float_token, s)
    s = s.replace("(1./4294967296.)", "2.3283e-10")
    s = VEC_ZERO_1.sub(r"\1(\2)", s)
    s = VEC_ZERO_2.sub(r"\1(\2,\3)", s)
    s = VEC_ZERO_3.sub(r"\1(\2,\3,\4)", s)
    s = VEC_ZERO_4.sub(r"\1(\2,\3,\4,\5)", s)
    s = FLT_INT_RE.sub(r"\1.", s)
    s = INT_U_RE.sub(r"\1", s)
    return s


def build_macro_table(files: dict, max_macros: int = 23, min_kw_len: int = 3) -> list:
    counts = Counter()
    cand_set = {k for k in MACRO_CANDIDATES if len(k) >= min_kw_len}
    for txt in files.values():
        for line in txt.splitlines():
            st = line.strip()
            if st.startswith(("#version", "#extension", "#pragma", "#ifdef", "#ifndef", "#endif", "#else", "#if", "#elif")):
                continue
            for m in re.finditer(r"(?<!\.)\b([A-Za-z_][A-Za-z0-9_]*)\b", line):
                w = m.group(1)
                if w in cand_set:
                    counts[w] += 1

    ranked = []
    for kw, cnt in counts.items():
        if cnt < 2:
            continue
        save = cnt * (len(kw) - 1) - (len(kw) + 12)
        if save > 8:
            ranked.append((save, kw))
    ranked.sort(reverse=True)

    pool = MACRO_1CHAR + MACRO_2CHAR
    return [(kw, pool[i]) for i, (_, kw) in enumerate(ranked[:max_macros])]


def collect_tok_counts(texts: list) -> Counter:
    tok_counts = Counter()
    for txt in texts:
        for line in txt.splitlines():
            st = line.strip()
            if st.startswith(("#version", "#extension", "#pragma", "#ifdef", "#ifndef", "#endif", "#else", "#if", "#elif")):
                continue
            for m in re.finditer(r"\b([A-Za-z_][A-Za-z0-9_]*)\b", line):
                w = m.group(1)
                if w in GLSL_RESERVED or w in EXT_PROTECTED or w.startswith(("gl_", "GL_")):
                    continue
                if is_swizzle(w):
                    continue
                if len(w) == 1 and w in NUM_SUFFIX_CHARS:
                    continue
                tok_counts[w] += 1
    return tok_counts


def collect_standalone_swizzles(texts: list) -> set:
    """Collect unrenamed standalone swizzle-like identifiers (not preceded by '.') so unused ones can be safely reused."""
    found = set()
    for txt in texts:
        for line in txt.splitlines():
            s = line.strip()
            if s.startswith(("#version", "#extension", "#pragma", "#ifdef", "#ifndef", "#endif", "#else", "#if", "#elif")):
                continue
            for m in re.finditer(r"(?<![A-Za-z0-9_.])([A-Za-z_][A-Za-z0-9_]*)\b", line):
                w = m.group(1)
                if is_swizzle(w):
                    found.add(w)
    return found


def build_ident_pool(used: set, needed: int, allow_1char: bool = True, letters_only_2c: bool = False) -> list:
    pool = []
    if allow_1char:
        # 1a. All unused 1-char lowercase letters (including swizzle letters not used standalone in this scope!)
        for c in string.ascii_lowercase:
            if c not in used:
                pool.append(c)
        # 1b. Any leftover single uppercase letters not claimed by macros!
        for c in MACRO_1CHAR:
            if c not in used:
                pool.append(c)
    # 2. Compact lowercase-only 2-char names (lowest LZMA literal entropy!)
    c2_alpha = string.ascii_lowercase if letters_only_2c else (string.ascii_lowercase + string.digits)
    for c1 in string.ascii_lowercase:
        for c2 in c2_alpha:
            s = c1 + c2
            if s not in used:
                pool.append(s)
    if letters_only_2c and len(pool) < needed:
        for c1 in string.ascii_lowercase:
            for c2 in string.digits:
                s = c1 + c2
                if s not in used:
                    pool.append(s)
    # 3. Remaining safe 2-char names (lower+upper, upper+lower/digit/upper, _+lower/digit)
    if len(pool) < needed:
        for c1 in string.ascii_lowercase:
            for c2 in string.ascii_uppercase:
                s = c1 + c2
                if s not in used:
                    pool.append(s)
        for c1 in string.ascii_uppercase:
            if c1 in NUM_SUFFIX_CHARS:
                continue
            for c2 in string.ascii_lowercase + string.digits + string.ascii_uppercase:
                s = c1 + c2
                if s not in used:
                    pool.append(s)
        for c2 in string.ascii_lowercase + string.digits:
            s = "_" + c2
            if s not in used:
                pool.append(s)
    # 4. Unlimited 3-char fallback so IndexError can never occur
    if len(pool) < needed:
        for c1 in string.ascii_lowercase:
            for c2 in string.ascii_lowercase + string.digits:
                for c3 in string.ascii_lowercase + string.digits:
                    s = c1 + c2 + c3
                    if s not in used and not is_swizzle(s):
                        pool.append(s)
                        if len(pool) >= needed:
                            return pool
    return pool


def collect_exported_shared_tokens(src: str) -> set:
    """Collect tokens in shared headers that live at top-level or inside struct/buffer/uniform blocks
    (NOT function parameters/body locals), so private locals in common.glsl don't lock out stage pools."""
    exported_parts = []
    depth = 0
    in_fn_body = False
    in_fn_params = False
    paren_depth = 0
    buf = []
    i, n = 0, len(src)
    while i < n:
        ch = src[i]
        if ch == "#" and (i == 0 or src[i - 1] == "\n"):
            end = src.find("\n", i)
            if end == -1:
                end = n
            line = src[i:end]
            if line.strip().startswith("#define"):
                exported_parts.append(line)
            i = end
            continue
        if ch == "{":
            if depth == 0:
                prev = "".join(buf).rstrip()
                in_fn_body = prev.endswith(")")
                if not in_fn_body:
                    exported_parts.append("".join(buf))
                buf = []
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                if not in_fn_body:
                    exported_parts.append("".join(buf))
                buf = []
                in_fn_body = False
        elif depth == 0:
            if ch == "(":
                if paren_depth == 0:
                    prev = "".join(buf).rstrip()
                    # Function signature if preceded by an identifier other than layout
                    in_fn_params = bool(re.search(r"\b[A-Za-z_][A-Za-z0-9_]*$", prev)) and not prev.endswith("layout")
                    if in_fn_params:
                        exported_parts.append("".join(buf))
                        buf = []
                paren_depth += 1
            elif ch == ")":
                paren_depth = max(0, paren_depth - 1)
                if paren_depth == 0 and in_fn_params:
                    in_fn_params = False
                    buf = [")"]
                    i += 1
                    continue
            if not in_fn_params:
                buf.append(ch)
        elif not in_fn_body:
            buf.append(ch)
        i += 1
    if buf:
        exported_parts.append("".join(buf))
    return set(collect_tok_counts(exported_parts).keys())


def build_scoped_renames(files: dict, stages: list, use_nrc: bool, macro_vals: set, sh_1char_min: int = 60, letters_only_2c: bool = False):
    """Two-level scoped renaming with smart 1-char budget sharing & private-local isolation:
      1. Exported shared identifiers (top-level / struct / buffer / cross-stage tokens) get consistent
         shared names; high-frequency ones (>= sh_1char_min) get 1-char names.
      2. Private function-local identifiers inside common.glsl/nrc.glsl do NOT pollute shared_targets,
         so every stage gets a fresh compact pool (massive LZMA literal-entropy win!)."""
    used_base = set(GLSL_RESERVED) | EXT_PROTECTED | macro_vals | NUM_SUFFIX_CHARS
    shared_srcs = [files["common.glsl"]] + ([files["nrc.glsl"]] if use_nrc else [])
    shared_all_keys = set(collect_tok_counts(shared_srcs).keys())
    other_uc_texts = [files[fn] for fn, uc, _, _ in stages if uc]

    exported_decl_keys = set()
    for s in shared_srcs:
        exported_decl_keys |= collect_exported_shared_tokens(s)
    shared_exported = shared_all_keys & exported_decl_keys
    shared_private = shared_all_keys - shared_exported

    all_uc_counts = collect_tok_counts(list(shared_srcs) + other_uc_texts)
    exported_ranked = sorted(shared_exported, key=lambda w: (-all_uc_counts[w], w))
    uc_swiz = collect_standalone_swizzles(list(shared_srcs) + other_uc_texts)

    one_char_pool = [c for c in string.ascii_lowercase if c not in used_base and c not in uc_swiz] + [
        c for c in MACRO_1CHAR if c not in used_base
    ]
    two_char_pool = build_ident_pool(used_base | uc_swiz, len(exported_ranked) + 64, allow_1char=False, letters_only_2c=letters_only_2c)

    shared_rename = {}
    i1, i2 = 0, 0
    for w in exported_ranked:
        if all_uc_counts[w] >= sh_1char_min and i1 < len(one_char_pool):
            shared_rename[w] = one_char_pool[i1]
            i1 += 1
        else:
            shared_rename[w] = two_char_pool[i2]
            i2 += 1
    shared_targets = set(shared_rename.values())

    # Private locals inside common.glsl/nrc.glsl reuse compact pool without blocking stages
    sh_priv_ranked = sorted(shared_private, key=lambda w: (-all_uc_counts[w], w))
    sh_swiz = collect_standalone_swizzles(shared_srcs)
    sh_priv_pool = build_ident_pool(used_base | shared_targets | sh_swiz, len(sh_priv_ranked), allow_1char=True, letters_only_2c=letters_only_2c)
    header_rename = dict(shared_rename)
    for i, w in enumerate(sh_priv_ranked):
        header_rename[w] = sh_priv_pool[i]

    stage_renames = {}
    for fn, uc, _, _ in stages:
        st_counts = collect_tok_counts([files[fn]])
        st_swiz = collect_standalone_swizzles([files[fn]])
        if uc:
            priv_ranked = [w for w, _ in st_counts.most_common() if w not in shared_exported]
            st_pool = build_ident_pool(used_base | shared_targets | st_swiz, len(priv_ranked), allow_1char=True, letters_only_2c=letters_only_2c)
            ren = dict(shared_rename)
            for i, w in enumerate(priv_ranked):
                ren[w] = st_pool[i]
        else:
            all_ranked = [w for w, _ in st_counts.most_common()]
            st_pool = build_ident_pool(used_base | st_swiz, len(all_ranked), allow_1char=True, letters_only_2c=letters_only_2c)
            ren = {w: st_pool[i] for i, w in enumerate(all_ranked)}
        stage_renames[fn] = ren
    return header_rename, stage_renames


def minify_glsl(src: str, ren_re, rename: dict, mac_re, mac_dict: dict) -> str:
    out_lines = []
    for line in src.splitlines():
        s = line.strip()
        if not s:
            continue
        if s.startswith(("#version", "#extension", "#pragma", "#ifdef", "#ifndef", "#endif", "#else", "#if", "#elif")):
            out_lines.append(re.sub(r"[ \t]+", " ", s))
            continue
        if s.startswith("#define"):
            parts = s.split(None, 2)
            orig_name = parts[1] if len(parts) >= 2 else ""
            if len(parts) >= 2 and parts[1] in rename:
                parts[1] = rename[parts[1]]
            if len(parts) == 3:
                v = ren_re.sub(lambda m: rename[m.group(0)], parts[2])
                if orig_name not in ("PI", "TAU"):
                    v = compact_floats_line(v)
                    if mac_re:
                        v = mac_re.sub(lambda m: mac_dict[m.group(0)], v)
                parts[2] = v
            out_lines.append(" ".join(parts))
            continue
        # 1. Rename user identifiers (clears all uppercase 1-char user vars before macros!)
        s = ren_re.sub(lambda m: rename[m.group(0)], s)
        # 2. Strip whitespace around operators/delimiters (keeping + + / - - safe)
        s = re.sub(r"[ \t]+", " ", s)
        s = re.sub(r" *([{}()\[\];,?:=*/<>!&|^%]) *", r"\1", s)
        s = re.sub(r"(?<!\+) *\+ *(?!\+)", "+", s)
        s = re.sub(r"(?<!\-) *\- *(?!\-)", "-", s)
        # 3. Safe float compaction & vec(0.) -> vec(0)
        s = compact_floats_line(s)
        # 4. Alias high-frequency GLSL keywords to 1-char uppercase macros
        if mac_re:
            s = mac_re.sub(lambda m: mac_dict[m.group(0)], s)
        s = s.replace("elseif", "else if")
        out_lines.append(s)

    result = []
    for l in out_lines:
        if l.startswith("#"):
            result.append("\n" + l + "\n")
        else:
            if result and not result[-1].endswith("\n"):
                prev_ch = result[-1][-1]
                next_ch = l[0]
                if (prev_ch.isalnum() or prev_ch == "_") and (next_ch.isalnum() or next_ch == "_"):
                    result.append(" ")
            result.append(l)
    return re.sub(r"\n+", "\n", "".join(result)).strip() + "\n"


def verify_with_shaderc(macro_hdr: str, common_min: str, nrc_min: str, stages: list, srcs: list) -> None:
    so = ctypes.CDLL("libshaderc.so.1")
    so.shaderc_compiler_initialize.restype = ctypes.c_void_p
    so.shaderc_compile_options_initialize.restype = ctypes.c_void_p
    so.shaderc_compile_into_spv.restype = ctypes.c_void_p
    so.shaderc_compile_into_spv.argtypes = [
        ctypes.c_void_p, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int,
        ctypes.c_char_p, ctypes.c_char_p, ctypes.c_void_p
    ]
    so.shaderc_result_get_compilation_status.argtypes = [ctypes.c_void_p]
    so.shaderc_result_get_error_message.restype = ctypes.c_char_p
    so.shaderc_result_get_error_message.argtypes = [ctypes.c_void_p]
    so.shaderc_compile_options_set_target_env.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_uint32]
    so.shaderc_compile_options_set_optimization_level.argtypes = [ctypes.c_void_p, ctypes.c_int]
    comp = so.shaderc_compiler_initialize()
    opts = so.shaderc_compile_options_initialize()
    so.shaderc_compile_options_set_target_env(opts, 0, (1 << 22) | (3 << 12))
    so.shaderc_compile_options_set_optimization_level(opts, 2)
    base_hdr = (
        "#version 460\n"
        "#extension GL_EXT_ray_query : require\n"
        "#extension GL_EXT_shader_explicit_arithmetic_types_float16 : require\n"
        "#extension GL_KHR_memory_scope_semantics : require\n"
    )
    for (fn, uc, un, ed), s in zip(stages, srcs):
        full = (
            base_hdr
            + ("#extension GL_NV_cooperative_vector : require\n" if un else "")
            + ed + "\n"
            + macro_hdr
            + (common_min if uc else "") + "\n"
            + (nrc_min if un else "") + "\n"
            + s
        )
        b = full.encode("utf-8")
        res = so.shaderc_compile_into_spv(comp, b, len(b), 2, fn.encode(), b"main", opts)
        if so.shaderc_result_get_compilation_status(res) != 0:
            err = so.shaderc_result_get_error_message(res).decode("utf-8", errors="replace")
            raise RuntimeError(f"Minified shader compile failed ({fn}):\n{err}")


def c_escape(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")


def main():
    use_nrc = (os.environ.get("HALOCLINE_USE_NRC", "1") != "0") and ("--no-nrc" not in sys.argv)
    stages = list(STAGES_ALL) if use_nrc else [
        (fn, uc, False, "") for (fn, uc, _, _) in STAGES_ALL[:9]
    ]
    strip_macros = {"HALOCLINE_DEV"} if use_nrc else {"HALOCLINE_DEV", "USE_NRC"}

    files = {}
    extra_inc = ["common.glsl", "nrc.glsl"] if use_nrc else ["common.glsl"]
    for fn in extra_inc + [s[0] for s in stages]:
        files[fn] = strip_comments_and_ifdefs(open(os.path.join(SD, fn)).read(), strip_macros)

    files = inline_simple_defines(files)

    def make_ren_re(ren: dict):
        return re.compile(r"\b(" + "|".join(re.escape(k) for k in sorted(ren, key=len, reverse=True)) + r")\b")

    # Sweep macro count, min keyword length, 1-char threshold & 2-char alphabet to pick strictly smallest LZMA!
    best = None
    sweep_cfgs = [(0, 3, 25, True), (0, 3, 60, False)]
    for max_mac in (12, 18, 23, 30, 34):
        for min_kl in (2, 3, 4, 5):
            for sh_min in (15, 40, 80, 999):
                for lo2 in (False, True):
                    sweep_cfgs.append((max_mac, min_kl, sh_min, lo2))
    for max_mac, min_kl, sh_min, lo2 in sweep_cfgs:
        macros = build_macro_table(files, max_mac, min_kl) if max_mac > 0 else []
        macro_vals = {v for _, v in macros}
        shared_rename, stage_renames = build_scoped_renames(files, stages, use_nrc, macro_vals, sh_1char_min=sh_min, letters_only_2c=lo2)
        sh_ren_re = make_ren_re(shared_rename)
        mac_re = re.compile(r"(?<!\.)\b(" + "|".join(re.escape(k) for k, _ in sorted(macros, key=lambda x: len(x[0]), reverse=True)) + r")\b") if macros else None
        mac_dict = dict(macros)
        macro_hdr = "".join(f"#define {v} {k}\n" for k, v in macros)
        common_min = minify_glsl(files["common.glsl"], sh_ren_re, shared_rename, mac_re, mac_dict)
        nrc_min = minify_glsl(files["nrc.glsl"], sh_ren_re, shared_rename, mac_re, mac_dict) if use_nrc else ""
        srcs = [minify_glsl(files[fn], make_ren_re(stage_renames[fn]), stage_renames[fn], mac_re, mac_dict) for fn, _, _, _ in stages]
        blob_bytes = (macro_hdr + "\0" + common_min + "\0" + nrc_min + "\0" + "\0".join(srcs) + "\0").encode("utf-8")
        xz_sz = len(lzma.compress(blob_bytes, format=lzma.FORMAT_RAW, filters=[
            {"id": lzma.FILTER_LZMA1, "preset": 9 | lzma.PRESET_EXTREME, "lc": 3, "lp": 0, "pb": 0}
        ]))
        if best is None or xz_sz < best[0]:
            total_ids = len(shared_rename) + sum(len(stage_renames[fn]) for fn, _, _, _ in stages)
            best = (xz_sz, macros, macro_hdr, common_min, nrc_min, srcs, total_ids, min_kl, sh_min, lo2)

    xz_sz, macros, macro_hdr, common_min, nrc_min, srcs, total_ids, min_kl, sh_min, lo2 = best
    verify_with_shaderc(macro_hdr, common_min, nrc_min, stages, srcs)
    raw_tot = len(macro_hdr) + len(common_min) + len(nrc_min) + sum(len(s) for s in srcs)

    # Contiguous NUL-separated SHADER_BLOB placed in its own .rodata.z_shaders section for clean LZMA splitting:
    #   [0] macro_hdr, [1] common_min, [2] nrc_min, [3..3+N-1] stages[0..N-1]
    entries = [("macros", macro_hdr), ("common.glsl", common_min), ("nrc.glsl", nrc_min)] + [
        (fn, s) for (fn, _, _, _), s in zip(stages, srcs)
    ]
    lines = [
        "/* Generated by tools/pack_shaders.py — do not edit by hand */",
        "#pragma once",
        f"#define PACKED_HAS_NRC {1 if use_nrc else 0}",
        'static const char SHADER_BLOB[] __attribute__((section(".rodata.z_shaders"), aligned(1))) =',
    ]
    for name, txt in entries:
        lines.append(f'  /* {name} ({len(txt)} B) */ "{c_escape(txt)}\\0"')
    lines[-1] += ";"

    with open(OUT, "w") as f:
        f.write("\n".join(lines) + "\n")

    print(
        f"Packed & libshaderc-verified {len(stages) + len(extra_inc)} GLSL files "
        f"(NRC={int(use_nrc)}, {len(macros)} macros [minkl={min_kl}, sh1={sh_min}, lo2={int(lo2)}]): "
        f"{raw_tot} B minified -> ~{xz_sz} B raw LZMA -> {OUT}"
    )


if __name__ == "__main__":
    main()
