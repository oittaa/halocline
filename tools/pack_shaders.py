#!/usr/bin/env python3
"""Minify all GLSL compute shaders in src/shaders/ into src/shaders_packed.h
for the 64k release build (compiled at preload time by libshaderc.so.1).
Performs automatic full-program identifier minification, HALOCLINE_DEV stripping,
safe float literal compaction, macro aliasing, and live libshaderc verification."""
import ctypes
import lzma
import os
import re
import string
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SD = os.path.join(ROOT, "src", "shaders")
OUT = os.path.join(ROOT, "src", "shaders_packed.h")

STAGES = [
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

EXT_PROTECTED = {"USE_NRC", "HALOCLINE_DEV", "HALOCLINE_SHIP", "NRC_IN", "NRC_H", "NRC_OUT", "NRC_FP16", "NRC_TOPT"}

MACRO_MAP = [
    ("gl_CooperativeVectorMatrixLayoutTrainingOptimalNV", "_A"),
    ("gl_RayQueryCommittedIntersectionNoneEXT", "_B"),
    ("coopVecOuterProductAccumulateNV", "_C"),
    ("coopVecReduceSumAccumulateNV", "_D"),
    ("rayQueryGetIntersectionTypeEXT", "_E"),
    ("gl_ComponentTypeFloat16NV", "_F"),
    ("gl_ComponentTypeFloat32NV", "_G"),
    ("rayQueryInitializeEXT", "_H"),
    ("gl_GlobalInvocationID", "_I"),
    ("coopVecMatMulAddNV", "_J"),
    ("coopVecMatMulNV", "_K"),
    ("uintBitsToFloat", "_L"),
    ("smoothstep", "_S"),
    ("textureLod", "_T"),
    ("normalize", "_N"),
    ("float16_t", "_Q"),
    ("coopvecNV", "_V"),
    ("imageStore", "_W"),
    ("imageLoad", "_R"),
    ("float", "_f"),
    ("vec3", "_3"),
    ("vec2", "_2"),
    ("vec4", "_4"),
    ("clamp", "_c"),
    ("fract", "_r"),
    ("return", "_t"),
]

def strip_comments_and_dev(s: str) -> str:
    s = re.sub(r"/\*.*?\*/", "", s, flags=re.S)
    s = re.sub(r"//[^\n]*", "", s)
    out, skip, depth = [], False, 0
    for line in s.splitlines():
        st = line.strip()
        if not skip and re.match(r"#\s*ifdef\s+HALOCLINE_DEV\b", st):
            skip = True
            depth = 1
            continue
        if skip:
            if re.match(r"#\s*if", st):
                depth += 1
            elif re.match(r"#\s*else\b", st) and depth == 1:
                skip = False
            elif re.match(r"#\s*endif\b", st):
                depth -= 1
                if depth == 0:
                    skip = False
            continue
        out.append(line)
    return "\n".join(out)

def build_rename_table(files: dict) -> dict:
    existing_short = set()
    tok_counts = Counter()
    for txt in files.values():
        for line in txt.splitlines():
            st = line.strip()
            if st.startswith(("#version", "#extension", "#pragma", "#ifdef", "#ifndef", "#endif", "#else", "#if", "#elif")):
                continue
            for m in re.finditer(r"\b([A-Za-z_][A-Za-z0-9_]*)\b", line):
                w = m.group(1)
                if len(w) <= 2:
                    existing_short.add(w)
                elif w not in GLSL_RESERVED and w not in EXT_PROTECTED and not w.startswith(("gl_", "GL_", "NRC_")):
                    if not (all(c in "xyzw" for c in w) or all(c in "rgba" for c in w) or all(c in "stpq" for c in w)):
                        tok_counts[w] += 1

    used = set(existing_short) | GLSL_RESERVED | EXT_PROTECTED | {v for _, v in MACRO_MAP}
    pool = []
    for c in string.ascii_letters:
        if c not in used and c not in ("e", "E", "f", "F", "u", "U"):
            pool.append(c)
    for c1 in string.ascii_letters:
        for c2 in string.ascii_letters + string.digits:
            s = c1 + c2
            if s in used:
                continue
            if all(ch in "xyzw" for ch in s) or all(ch in "rgba" for ch in s) or all(ch in "stpq" for ch in s):
                continue
            pool.append(s)

    rename = {}
    for i, (w, _) in enumerate(tok_counts.most_common()):
        rename[w] = pool[i]
    return rename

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
            if len(parts) >= 2 and parts[1] in rename:
                parts[1] = rename[parts[1]]
            if len(parts) == 3:
                parts[2] = ren_re.sub(lambda m: rename[m.group(0)], parts[2])
                parts[2] = mac_re.sub(lambda m: mac_dict[m.group(0)], parts[2])
            out_lines.append(" ".join(parts))
            continue
        s = ren_re.sub(lambda m: rename[m.group(0)], s)
        s = mac_re.sub(lambda m: mac_dict[m.group(0)], s)
        s = re.sub(r"[ \t]+", " ", s)
        s = re.sub(r" *([{}()\[\];,?:=+\-*/<>!&|^%]) *", r"\1", s)
        s = re.sub(r"(?<![0-9A-Za-z_.])0\.([0-9]+)", r".\1", s)
        s = re.sub(r"(?<![0-9A-Za-z_.])([0-9]+)\.0+(?![0-9A-Za-z_])", r"\1.", s)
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

def verify_with_shaderc(common_min: str, nrc_min: str, srcs: list) -> None:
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
    for (fn, uc, un, ed), s in zip(STAGES, srcs):
        full = (
            base_hdr
            + ("#extension GL_NV_cooperative_vector : require\n" if un else "")
            + ed + "\n"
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
    files = {}
    for fn in ["common.glsl", "nrc.glsl"] + [s[0] for s in STAGES]:
        files[fn] = strip_comments_and_dev(open(os.path.join(SD, fn)).read())

    rename = build_rename_table(files)
    ren_re = re.compile(r"\b(" + "|".join(re.escape(k) for k in sorted(rename, key=len, reverse=True)) + r")\b")
    mac_re = re.compile(r"\b(" + "|".join(re.escape(k) for k, _ in MACRO_MAP) + r")\b")
    mac_dict = dict(MACRO_MAP)

    macro_hdr = "".join(f"#define {v} {k}\n" for k, v in MACRO_MAP)
    common_min = macro_hdr + minify_glsl(files["common.glsl"], ren_re, rename, mac_re, mac_dict)
    nrc_min = minify_glsl(files["nrc.glsl"], ren_re, rename, mac_re, mac_dict)

    srcs = []
    for fn, uc, un, _ in STAGES:
        s = minify_glsl(files[fn], ren_re, rename, mac_re, mac_dict)
        if not uc:
            # Stages without SHADER_COMMON (nrc_train/nrc_adam) need only their own used macros
            extra = "".join(
                f"#define {v} {k}\n"
                for k, v in MACRO_MAP if re.search(rf"\b{v}\b", s)
            )
            s = extra + s
        srcs.append(s)

    verify_with_shaderc(common_min, nrc_min, srcs)

    raw_tot = len(common_min) + len(nrc_min) + sum(len(s) for s in srcs)
    blob = (common_min + nrc_min + "".join(srcs)).encode("utf-8")
    xz_sz = len(lzma.compress(blob, format=lzma.FORMAT_RAW, filters=[
        {"id": lzma.FILTER_LZMA1, "preset": 9 | lzma.PRESET_EXTREME, "lc": 3, "lp": 0, "pb": 0}
    ]))

    lines = [
        "/* Generated by tools/pack_shaders.py — do not edit by hand */",
        "#pragma once",
        f'static const char SHADER_COMMON[] = "{c_escape(common_min)}";',
        f'static const char SHADER_NRC[] = "{c_escape(nrc_min)}";',
        f"static const char *const SHADER_SRCS[{len(STAGES)}] = {{",
    ]
    for (fn, _, _, _), s in zip(STAGES, srcs):
        lines.append(f'  /* {fn} ({len(s)} B) */ "{c_escape(s)}",')
    lines.append("};")

    with open(OUT, "w") as f:
        f.write("\n".join(lines) + "\n")

    print(f"Packed & libshaderc-verified {len(STAGES)+2} GLSL files ({len(rename)} renamed ids): {raw_tot} B minified -> ~{xz_sz} B raw LZMA -> {OUT}")

if __name__ == "__main__":
    main()
