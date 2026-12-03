# HALOCLINE — Technical Design & Architecture

**HALOCLINE** is a 3-minute (96 bars @ 128 BPM = 180.0 s) Abyssal Odyssey 64k intro for Linux x86-64 / Vulkan 1.4.

## Seven-Act Visual & Musical Timeline

| Act | Bars | Time (s) | Visual World | Musical Arc |
|---|---|---|---|---|
| **I. PHOTIC** | 0–16 | 0.0–30.0 | Snell's Window upward reveal -> sunlit reef canyon -> Volcanic Sea-Arch, Acropora/table/brain corals, live photon-splatted chromatic caustics | Deep D1 sub-drone, underwater modal glass chimes, Dm9 pad opening, 16th pluck arp (bar 4), filtered kick + sidechained rumble + rolling bass (bar 8) |
| **II. PELAGIA** | 16–32 | 30.0–60.0 | Giant Kelp Cathedral nave, volumetric RT-shadowed god rays, 10,000-fish silver baitball tornado + 6 pelagic manta rays -> continental shelf drop-off | Full melodic techno groove, punchy club kick + rumble, layered claps, swing 808 hats, FM acid tease, first soaring lead statement + brass swells |
| **III. TWILIGHT** | 32–48 | 60.0–90.0 | Abyssal obsidian-basalt rift canyon, 5 Venetian-glass translucent jellyfish, 2 iridescent rainbow comb-jellies, beaded siphonophore ribbon | Emotional breakdown: formant choir (`oo->ah`), modal glass arps, Lead Part 1 -> Build 1: gliding Reese bass, accelerating snare/taiko roll, HPF sweep, unison riser, half-beat silence gap |
| **IV. MAGMA** | 48–64 | 90.0–120.0 | Fractured pillow-basalt volcanic rift with per-pixel 2200 K ropy molten lava rivers, clustered black-smoker sulfide spires, 60-step 3D volumetric smoke plumes, 2,048 rising embers, Tensor Core NRC warm bounce GI | **DROP 1** (`-9.31 LUFS`, peak `-9.17`): sub-drop impact, brass braam, roaring 9-voice supersaw lead hook, FM acid stabs, octave-doubled peak + rides |
| **V. HALOCLINE** | 64–76 | 120.0–142.5 | Abyssal brine crater ringed by grounded travertine pillars & karst arches, glowing aquamarine shoreline biofilms, glassy obsidian-teal liquid mirror reflecting twin hovering jellyfish -> plunge through halocline interface | Hypnotic brine-mirror interlude (`-15.18 LUFS`): dark gliding Reese, dub glass chimes, ghostly high choir, sparse heartbeat kick -> Build 2 harmonic pivot (`Gm9->Asus4->Csus4->C7`) + gap |
| **VI. CRYOSPHERE** | 76–90 | 142.5–168.75 | Polar sub-ice glacial cathedral: curve-aligned smooth open sunlit lead, fluted translucent sapphire-turquoise ice stalactites, 38-step volumetric Arctic sun shafts, 6,000 sparkling diamond-dust ice crystals | **EUPHORIC CLIMAX DROP 2** (`-9.01 LUFS`): harmonic lift into `Fmaj9->C/E->Dm9->Bbmaj9` anthem progression, dual-octave supersaw lead, full choir, brass, rides, crystal bells |
| **VII. EMERGENCE** | 90–96 | 168.75–180.0 | Breakthrough above Arctic ocean surface into wide panoramic golden-hour glacial fjord framed by cleaved sheer-cliff icebergs, emerald-violet polar aurora, and bevelled pearl-gold `HALOCLINE` Palatino end card | Luminous `Dadd9` impact chord, drums cease cleanly, 3.5 s Householder FDN cathedral reverb + glass chimes + choir fade to pure digital silence by 179.5 s |

## Key Engineering Techniques

1. **Runtime GLSL->SPIR-V Compilation (`libshaderc.so.1`)**: `tools/pack_shaders.py` minifies all 12 GLSL compute shaders (63.7 KB minified -> ~18.3 KB raw LZMA) into `src/shaders_packed.h`. At preload, 8 OpenMP threads compile them directly into Vulkan 1.3 SPIR-V in <0.6 s, yielding ~30× smaller shader footprint than raw SPIR-V.
2. **Zero-Byte Typography (`libfreetype.so.6`)**: Loads system Palatino (`P052-Roman.otf`) at preload and computes an exact $O(N)$ Felzenszwalb-Huttenlocher Euclidean signed-distance field atlas (`2048×1024`, 8 title bands) for razor-sharp bevelled typography up to 4K.
3. **Pure Compute Hardware RT Pipeline**: 25 procedural 3D meshes (`src/mesh_gen.h`) built into BLASes, unified static TLAS (`uTLASStatic`, ~1,350 instances spatially partitioned across 5 non-overlapping 1,000 m zones) + GPU-driven dynamic TLAS (`uTLASDyn`, up to 10,006 instances written directly into `VkAccelerationStructureInstanceKHR` structs by `sim_boids.comp` every frame).
4. **Online-Trained Tensor Core Neural Radiance Cache (`VK_NV_cooperative_vector`)**: 5-layer MLP (`64 -> 4×64 ReLU -> 16`) in `training-optimal` fp16 layout with fp32 Adam master weights and EMA inference copy. Zero stored weights; warms up across 24 poses during preload and trains continuously on sparse `16×16`-tile bounce rays with converged workgroup evaluation.
5. **Live GPU Photon-Splatted Chromatic Caustics (`bake_caustic.comp`)**: Every frame refracts 3 spectral wavelengths (`n = 1.326, 1.334, 1.344`) through a periodic 8-wave ocean heightfield and atomically splats focused RGB photon energy into a `512×512` tileable HDR caustic map (~0.2 ms).
6. **Studio-Grade Procedural Softsynth (`src/synth.h`, `src/score.h`)**: 8 focused instruments (4× oversampled 192 kHz PolyBLEP + ZDF 4-pole ladder VA, 2-stage kick/taiko + insert-FDN techno rumble, multi-tap stereo clap/snare, 6-osc 808 hats/rides/crashes, 24-mode beating modal glass/bells, 7-voice 5-formant vowel-morphing choir, wavefolded 2-op FM acid, stereo FX), 16-line Householder FDN hall reverb, dotted-eighth ping-pong delay, sidechain ducking, M/S mono-low mastering EQ, glue compressor, 4× soft clip, 4× true-peak lookahead limiter (`-1.2 dBTP`), BS.1770-4 loudness calibration, and 12 smooth 100 Hz audio-sync channels.

## Size Breakdown (`build/halocline`)

- Unpacked stripped ELF (`-Oz -DHALOCLINE_SHIP`): `162,432 bytes`
- Self-extracting `xz` LZMA1 (`--x86 --lzma1=preset=9e,lc=3,lp=0,pb=0`) dropper: **`61,566 bytes`** (**3,970 bytes free** under 65,536 B).
