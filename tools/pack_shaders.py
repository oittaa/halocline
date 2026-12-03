#!/usr/bin/env python3
"""Minify all GLSL compute shaders in src/shaders/ into src/shaders_packed.h
for the 64k release build (compiled at preload time by libshaderc.so.1).
Stripping comments and redundant whitespace while keeping identifiers consistent
makes xz/LZMA compress the entire multi-world RT + NRC shader suite to ~9-13 KB."""
import lzma
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SD = os.path.join(ROOT, "src", "shaders")
OUT = os.path.join(ROOT, "src", "shaders_packed.h")

STAGES = [
    "bake_noise.comp",     # 0
    "bake_caustic.comp",   # 1
    "bake_world.comp",     # 2
    "bake_mats.comp",      # 3
    "sim_boids.comp",      # 4
    "scene.comp",          # 5
    "taa.comp",            # 6
    "dof_bloom.comp",      # 7
    "post.comp",           # 8
    "nrc_train.comp",      # 9
    "nrc_adam.comp",       # 10
]

# Exact whole-word renaming map for long custom GLSL identifiers (never touches GLSL built-ins, swizzles, or main)
RENAME_MAP = [
    ("sampleTriplanarPBR", "sTP"),
    ("evalDynamicLights", "eDL"),
    ("cosineHemisphere", "cHm"),
    ("marchAtmosphere", "mAt"),
    ("marchCreatures", "mCr"),
    ("shadeHitDirect", "sHD"),
    ("getWaterOptics", "gWO"),
    ("evalWaterLife", "eWL"),
    ("sampleCaustic", "sCa"),
    ("evalCombJelly", "eCJ"),
    ("getVentMouth", "gVM"),
    ("magmaCenterX", "mCX"),
    ("worldZForAct", "wZA"),
    ("fetchRayHit", "fRH"),
    ("reefCenterX", "rCX"),
    ("traceShadow", "tSh"),
    ("uTLASStatic", "uTS"),
    ("iceCenterX", "iCX"),
    ("traceScene", "tSc"),
    ("caustAccum", "cAc"),
    ("oceanWave", "oWv"),
    ("blackbody", "bBd"),
    ("evalJelly", "eJl"),
    ("getCamera", "gCm"),
    ("uWorldMap", "uWM"),
    ("imgWorldMap", "iWM"),
    ("imgNoise3D", "iN3"),
    ("imgPlume3D", "iP3"),
    ("imgCaustic", "iCs"),
    ("imgFinal16", "iF6"),
    ("imgMatAlb", "iMA"),
    ("imgMatNrm", "iMN"),
    ("imgScene", "iSc"),
    ("imgBloom", "iBl"),
    ("imgFinal", "iFn"),
    ("uNoise3D", "uN3"),
    ("uPlume3D", "uP3"),
    ("uCaustic", "uCs"),
    ("uFontSDF", "uFS"),
    ("uTLASDyn", "uTD"),
    ("uHistory", "uHs"),
    ("uMatAlb", "uMA"),
    ("uMatNrm", "uMN"),
    ("thinFilm", "tFm"),
    ("camBasis", "cBs"),
    ("tVoronoi", "tVr"),
    ("writeInst", "wIn"),
    ("fishPath", "fPt"),
    ("syncVal", "sVl"),
    ("syncRaw", "sRw"),
    ("pcgHash", "pHs"),
    ("hgPhase", "hPh"),
    ("evalSky", "eSk"),
    ("evalMat", "eMt"),
    ("dynInst", "dIn"),
    ("tRidge", "tRg"),
    ("tHash2", "tH2"),
    ("tHash", "tHs"),
    ("tFbm", "tFb"),
    ("tVal", "tVl"),
    ("actAt", "aAt"),
    ("MAT_SULFIDE_CHIMNEY", "M10"),
    ("MAT_BRINE_CARBONATE", "M12"),
    ("MAT_CORAL_BRANCH", "M2"),
    ("MAT_ABYSS_BASALT", "M8"),
    ("MAT_GLASS_SPONGE", "M9"),
    ("MAT_MAGMA_CRUST", "M11"),
    ("MAT_GLACIAL_ICE", "M13"),
    ("MAT_ICE_CRYSTAL", "M14"),
    ("MAT_FISH_SILVER", "M6"),
    ("MAT_CORAL_BRAIN", "M3"),
    ("MAT_KELP_STALK", "M4"),
    ("MAT_KELP_BLADE", "M5"),
    ("MAT_REEF_ROCK", "M1"),
    ("MAT_MANTA", "M7"),
    ("MAT_SAND", "M0"),
    ("WZ_ABYSS", "Z1"),
    ("WZ_MAGMA", "Z2"),
    ("WZ_BRINE", "Z3"),
    ("WZ_REEF", "Z0"),
    ("WZ_ICE", "Z4"),
    ("primaryAlbedo", "pAl"),
    ("primaryRough", "pRg"),
    ("primaryNorm", "pNm"),
    ("wantNrcQuery", "wNQ"),
    ("encodedDepth", "eDp"),
    ("finalDepth", "fDp"),
    ("directLight", "dLt"),
    ("ambientCol", "aCl"),
    ("exportMode", "eMd"),
    ("histValid", "hVl"),
    ("clampedHist", "cHs"),
    ("waterline", "wLn"),
    ("snowGrain", "sGr"),
    ("crackHeat", "cHt"),
    ("mainRiver", "mRv"),
    ("crustSkin", "cSk"),
    ("riftProx", "rPx"),
    ("mouthHeat", "mHt"),
    ("underLit", "uLt"),
    ("distRift", "dRf"),
    ("riftGlow", "rGl"),
    ("marchEnd", "mEn"),
    ("sunAtHit", "sAH"),
    ("depthFade", "dFd"),
    ("shoreGlow", "sGl"),
    ("fromAbove", "fAb"),
    ("bellRad", "bRd"),
    ("rimGlow", "rGw"),
    ("rayStreak", "rSt"),
    ("sunGlint", "sGt"),
    ("iceTrans", "iTr"),
    ("shellChip", "sCh"),
    ("troughCol", "tCl"),
    ("crestCol", "cCl"),
    ("outAlbedo", "oAl"),
    ("outRough", "oRg"),
    ("outNorm", "oNm"),
    ("emissive", "eMs"),
    ("reflCol", "rCl"),
    ("refrCol", "fCl"),
    ("focDist", "fDs"),
    ("sunDir", "sDr"),
    ("sunCol", "sCl"),
    ("ambCol", "aMb"),
    ("albedo", "aLb"),
    ("nrcDream", "nDr"),
    ("nrcPos", "nPs"),
    ("nrcRad", "nRd"),
    ("nrcWo", "nWo"),
    ("evalTitleBand", "eTB"),
    ("HitInfo", "HI"),
]
RENAME_RE = re.compile(r"\b(" + "|".join(re.escape(k) for k, _ in RENAME_MAP) + r")\b")
RENAME_DICT = dict(RENAME_MAP)

# Built-in GLSL / Vulkan extension long tokens -> short #define macros injected safely into headers
MACRO_MAP = [
    ("gl_CooperativeVectorMatrixLayoutTrainingOptimalNV", "_TO"),
    ("gl_RayQueryCommittedIntersectionNoneEXT", "_RN"),
    ("coopVecOuterProductAccumulateNV", "_OP"),
    ("coopVecReduceSumAccumulateNV", "_RS"),
    ("rayQueryGetIntersectionTypeEXT", "_RT"),
    ("gl_ComponentTypeFloat16NV", "_16"),
    ("gl_ComponentTypeFloat32NV", "_32"),
    ("rayQueryInitializeEXT", "_RI"),
    ("gl_GlobalInvocationID", "_GI"),
    ("coopVecMatMulAddNV", "_MA"),
    ("coopVecMatMulNV", "_MM"),
    ("uintBitsToFloat", "_UF"),
    ("smoothstep", "_S"),
    ("textureLod", "_T"),
    ("normalize", "_N"),
    ("float16_t", "_H"),
    ("coopvecNV", "_V"),
    ("imageStore", "_IS"),
    ("imageLoad", "_IL"),
]
MACRO_RE = re.compile(r"\b(" + "|".join(re.escape(k) for k, _ in MACRO_MAP) + r")\b")
MACRO_DICT = dict(MACRO_MAP)
MACRO_HDR_COMMON = "".join(f"#define {v} {k}\n" for k, v in MACRO_MAP)

def minify_glsl(src: str, apply_macros: bool = True) -> str:
    # Remove /* ... */ block comments
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    # Remove // line comments
    src = re.sub(r"//[^\n]*", "", src)
    # Shorten known internal GLSL identifiers consistently across all stages
    src = RENAME_RE.sub(lambda m: RENAME_DICT[m.group(0)], src)
    if apply_macros:
        src = MACRO_RE.sub(lambda m: MACRO_DICT[m.group(0)], src)
    out_lines = []
    for line in src.splitlines():
        s = line.strip()
        if not s:
            continue
        if s.startswith("#"):
            # Collapse redundant spaces inside #define directives
            s = re.sub(r"[ \t]+", " ", s)
            out_lines.append(s)
            continue
        # Collapse horizontal runs of spaces/tabs
        s = re.sub(r"[ \t]+", " ", s)
        # Remove spaces around punctuation/operators safely
        s = re.sub(r" *([{}()\[\];,?:=+\-*/<>!&|^%]) *", r"\1", s)
        # Compact floating-point literals (valid GLSL 460: 0.5 -> .5, 1.0 -> 1.)
        s = re.sub(r"(?<![0-9A-Za-z_.])0\.([0-9]+)", r".\1", s)
        s = re.sub(r"(?<![0-9A-Za-z_.])([0-9]+)\.0+(?![0-9A-Za-z_])", r"\1.", s)
        # Keep space between adjacent keywords where punctuation removal could glue them
        s = s.replace("elseif", "else if")
        out_lines.append(s)
    # Join non-preprocessor lines with minimal spacing (only when two alphanumeric tokens touch)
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
    text = "".join(result)
    text = re.sub(r"\n+", "\n", text).strip() + "\n"
    return text

def c_escape(s: str) -> str:
    return (
        s.replace("\\", "\\\\")
         .replace('"', '\\"')
         .replace("\n", "\\n")
    )

def main():
    common_min = MACRO_HDR_COMMON + minify_glsl(open(os.path.join(SD, "common.glsl")).read())
    nrc_min = minify_glsl(open(os.path.join(SD, "nrc.glsl")).read())
    srcs = []
    for fn in STAGES:
        raw = open(os.path.join(SD, fn)).read()
        # Stages 9 & 10 (nrc_train/nrc_adam) do NOT prepend SHADER_COMMON, so inject NRC macros directly
        if fn in ("nrc_train.comp", "nrc_adam.comp"):
            s = minify_glsl(raw, apply_macros=True)
            used = "".join(f"#define {v} {k}\n" for k, v in MACRO_MAP if re.search(rf"\b{v}\b", s))
            srcs.append(used + s)
        else:
            srcs.append(minify_glsl(raw, apply_macros=True))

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
    for fn, s in zip(STAGES, srcs):
        lines.append(f'  /* {fn} ({len(s)} B) */ "{c_escape(s)}",')
    lines.append("};")

    with open(OUT, "w") as f:
        f.write("\n".join(lines) + "\n")

    print(f"Packed {len(STAGES)+2} GLSL files: {raw_tot} B minified -> ~{xz_sz} B raw LZMA -> {OUT}")

if __name__ == "__main__":
    main()
