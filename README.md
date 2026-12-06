# HALOCLINE

A 64k intro for Linux — **65,520 bytes** (`build/halocline`, 16 bytes free under 64 KiB).  
Vulkan 1.4 hardware ray tracing (`VK_KHR_ray_query`, `VK_KHR_acceleration_structure`), online-trained Tensor Core Neural Radiance Cache (`VK_NV_cooperative_vector`), high-RAM procedural world precomputation (hydraulically eroded terrains, L3-SDF hero sculptures, Catmull-Clark Arctic Terns, 4K PBR material atlas, 2K live GPU photon-splatted spectral caustics, and fluid/physics bakes), volumetric hydrothermal plumes, bioluminescent abyssal fauna, and a 3-minute 25-track 128 BPM procedural psychill / psy-dub / orchestral soundtrack (*Shpongle Reef*).

[![Watch HALOCLINE in 4K60 on YouTube](https://img.youtube.com/vi/5XBXN8E_e1s/maxresdefault.jpg)](https://youtu.be/5XBXN8E_e1s)

**[Watch the 4K60 master on YouTube →](https://youtu.be/5XBXN8E_e1s)**

## Requirements

- **OS**: Built and tested for **Ubuntu 26.04 LTS (x86-64)** with X11 / XWayland and ALSA / PipeWire.
- **GPU**: **Recent NVIDIA RTX GPU required** with up-to-date proprietary NVIDIA Vulkan 1.4 drivers supporting hardware ray tracing (`VK_KHR_ray_query`, `VK_KHR_acceleration_structure`) and Tensor Core cooperative vectors (`VK_NV_cooperative_vector`). Won't run on non-NVIDIA GPUs or older pre-RTX cards; calibrated for 60 fps @ 1080p on an **RTX 4080 SUPER** + **Ryzen 7 9800X3D** (automatic per-act render scaling helps keep other RTX cards smooth).
- **No external asset or texture packs**: Everything — all 3D geometry, 4K PBR textures, caustics, volumetric plumes, shaders, and the full 3-minute soundtrack — is 100% procedurally synthesized at startup from the single 64 KiB executable.
- **Standard Ubuntu system libraries only**: Only links against `libc` and dynamically loads standard Ubuntu packages (`libvulkan1`, `libshaderc1`, `libfreetype6`, `libx11-6`, `libasound2t64`, `xz-utils`, and the standard `fonts-urw-base35` Palatino font `P052-Roman.otf` for the title overlay). Nothing exotic needs to be installed beyond a normal Ubuntu desktop with NVIDIA Vulkan drivers and `libshaderc1`.

## Run

```bash
./build/halocline
```

Preload takes ~40 seconds:
- Parallel GLSL → SPIR-V compilation via `libshaderc.so.1`
- 16-thread OpenMP synthesis of the 180 s 48 kHz stereo soundtrack (`score.h` / `synth.h`)
- Palatino SDF font atlas rasterization via `libfreetype.so.6`
- Procedural mesh, BLAS, and TLAS generation (768²/640² eroded terrains, 272³–320³ L3-SDF arches & icebergs, Level-2 Catmull-Clark Arctic Terns, high-resolution hero manta rays & narwhals)
- 4096×4096 PBR material texture array synthesis, 2048×2048 spectral caustic photon splatting, 3D volume/plume bakes, and 48-frame fluid/physics loops
- Tensor Core NRC per-act pre-warm and GPU timing probe

Playback runs 180.0 s followed by a 2.0 s black hold and clean exit.  
`Esc` / `Q` quits, `Space` pauses.

### Real-time Performance (RTX 4080 SUPER @ 1920×1080, `-s 1.0`)

All seven acts stay below the 16.67 ms 60 fps budget at native 1080p (`0/10,800` NaN/Inf, `0` flash spikes):
- **Act I PHOTIC (0–30 s)**: mean 13.06 ms / max 13.40 ms
- **Act II PELAGIA (30–60 s)**: mean 11.97 ms / max 13.28 ms
- **Act III TWILIGHT (60–90 s)**: mean 12.20 ms / max 13.31 ms
- **Act IV MAGMA (90–120 s)**: mean 11.98 ms / max 12.83 ms
- **Act V HALOCLINE (120–142.5 s)**: mean 13.12 ms / max 14.10 ms
- **Act VI CRYOSPHERE (142.5–168.75 s)**: mean 13.93 ms / max 15.50 ms
- **Act VII EMERGENCE (168.75–180 s)**: mean 12.36 ms / max 12.45 ms

At startup, the per-act GPU timing probe adjusts render scale (`0.75×`–`1.25×`, with live EMA fallback down to `0.625×`) so different GPUs maintain smooth 60+ fps.

## Build

Install build & runtime dependencies on Ubuntu 26.04 LTS:

```bash
sudo apt install gcc make python3 xz-utils libx11-dev libasound2-dev libfreetype-dev libvulkan-dev libshaderc1 fonts-urw-base35
```

Then build:

```bash
make dev        # build/halocline_dev (full CLI, export, diagnostics)
make release    # build/halocline (<= 65,536-byte raw LZMA1 + x86 BCJ xz shell dropper)
make synth_test # build/synth_test (standalone soundtrack WAV renderer & report)
make test       # build dev and run full 180s 1080p GPU timing sweep
```

## Dev Build & Diagnostics

```bash
./build/halocline_dev -w                                 # windowed 1920x1080
./build/halocline_dev -w --act 3 --loop                  # loop Act IV (Magma)
./build/halocline_dev -w --from 120 --to 142.5           # play custom time range (Left/Right seek +-5s)
./build/halocline_dev --sweep --size 1920x1080 -s 1.0    # full 180s native 1080p GPU timing sweep
./build/halocline_dev --nancheck 0 180 --lumacheck 0 180 # NaN/Inf & flash check across all 10,800 frames
./build/halocline_dev --shot 42 --shot 158               # render 1080p PNG stills
./build/halocline_dev -w --nrc-dream                     # visualize raw Tensor Core NRC indirect radiance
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

## License

[MIT](LICENSE)
