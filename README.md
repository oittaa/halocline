# HALOCLINE

A 64k intro for Linux — **61,566 bytes** (`build/halocline`).  
Vulkan 1.4 hardware ray tracing (`VK_KHR_ray_query`, `VK_KHR_acceleration_structure`), online-trained Tensor Core Neural Radiance Cache (`VK_NV_cooperative_vector`), live GPU photon-splatted spectral caustics, volumetric hydrothermal plumes, translucent bioluminescent organisms, and a 3-minute 128 BPM cinematic melodic techno procedural soundtrack.

## Requirements

- Ubuntu 26.04 x86-64 with X11 / XWayland and ALSA / PipeWire
- NVIDIA RTX GPU with Vulkan 1.3/1.4 (`VK_KHR_ray_query`, `VK_KHR_acceleration_structure`, `VK_NV_cooperative_vector`) — calibrated for **RTX 4080 SUPER** + **Ryzen 7 9800X3D**
- Standard Ubuntu runtime libraries: `libvulkan1`, `libshaderc1`, `libfreetype6`, `libx11-6`, `libasound2`, `xz-utils`

## Run

```bash
./build/halocline
```

Preload takes ~7.5 seconds (parallel GLSL->SPIR-V compilation via `libshaderc.so.1`, 16-thread OpenMP soundtrack synthesis, Palatino SDF atlas rasterization via `libfreetype.so.6`, procedural mesh/BLAS/TLAS construction, 3D volume bakes, Tensor Core NRC warm-up, and per-act GPU timing probe).  
`Esc` / `Q` quits, `Space` pauses.

### Real-time Performance (RTX 4080 SUPER @ 1920×1080)

All seven acts stay comfortably below the 16.7 ms 60 fps budget at native 1080p:
- **Act I PHOTIC (0–30 s)**: mean 10.22 ms / max 13.06 ms
- **Act II PELAGIA (30–60 s)**: mean 10.70 ms / max 13.40 ms
- **Act III TWILIGHT (60–90 s)**: mean 8.61 ms / max 9.15 ms
- **Act IV MAGMA (90–120 s)**: mean 7.49 ms / max 8.10 ms
- **Act V HALOCLINE (120–142.5 s)**: mean 5.68 ms / max 5.90 ms
- **Act VI CRYOSPHERE (142.5–168.75 s)**: mean 9.31 ms / max 9.97 ms
- **Act VII EMERGENCE (168.75–180 s)**: mean 4.68 ms / max 4.72 ms

At startup, `probe_acts()` measures each act and automatically spends GPU headroom on supersampling (up to `1.75×` on lighter acts) so the GPU stays productively loaded while maintaining smooth 60+ fps.

## Build

```bash
make dev        # build/halocline_dev (full CLI, export, diagnostics)
make release    # build/halocline (packed <= 65,536-byte xz shell dropper)
make synth_test # build/synth_test (standalone soundtrack WAV renderer & report)
```

## Dev Build & Diagnostics

```bash
./build/halocline_dev -w                         # windowed 1920x1080
./build/halocline_dev -w --act 3 --loop          # loop Act IV (Magma)
./build/halocline_dev -w --from 120 --to 142.5   # play custom time range (Left/Right arrows seek +-5s)
./build/halocline_dev --sweep --size 1920x1080   # full 180s GPU timing sweep
./build/halocline_dev --nancheck 0 180           # GPU NaN/Inf check across all 10,800 frames
./build/halocline_dev --lumacheck 0 180          # GPU flash/strobe check across all 10,800 frames
./build/halocline_dev --shot 7 --shot 128        # render 1080p PNG stills
./build/halocline_dev -w --nrc-dream             # visualize raw Tensor Core NRC indirect radiance
```

## 4K60 YouTube Video Export

```bash
# Export 4K60 16-bit PNGs (32 spp jittered) + 48 kHz 32-bit float WAV and encode SVT-AV1 4K60 + x264 1080p60:
./make_video.sh export_4k60

# Or invoke the dev exporter directly (resumable: existing frames are skipped unless --redo):
./build/halocline_dev --export out_4k --size 3840x2160 --fps 60 --spp 32 --bits 16
./build/halocline_dev --export out_4k --act 4 --spp 32 --nowav
./build/halocline_dev --export out_4k --first 7680 --last 7920
```
