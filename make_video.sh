#!/usr/bin/env bash
# HALOCLINE — 4K60 archival / YouTube + 1080p60 social video pipeline
# 1) Renders 4K60 16-bit PNG frames (32 spp jittered super-quality) + 48 kHz WAV
# 2) Encodes 4K60 10-bit SVT-AV1 YouTube master
# 3) Encodes 1080p60 x264 shareable master
# Resumable: if interrupted, rerun and already-written frames are skipped.
set -euo pipefail
cd "$(dirname "$0")"
OUT=${1:-export_4k60}

./build/halocline_dev --export "$OUT" --size 3840x2160 --fps 60 --spp 32 --bits 16
cd "$OUT"

ffmpeg -y -framerate 60 -i frame_%06d.png -i halocline_48k.wav \
  -vf "zscale=matrixin=input:matrix=709:rangein=full:range=limited,format=yuv420p10le" \
  -c:v libsvtav1 -preset 4 -crf 18 -g 120 \
  -color_primaries bt709 -color_trc bt709 -colorspace bt709 -color_range tv \
  -c:a aac -b:a 384k -shortest -movflags +faststart \
  halocline_4k60.mp4

ffmpeg -y -framerate 60 -i frame_%06d.png -i halocline_48k.wav \
  -vf "zscale=w=1920:h=1080:matrixin=input:matrix=709:rangein=full:range=limited,format=yuv420p" \
  -c:v libx264 -preset slow -crf 17 \
  -x264-params "colorprim=bt709:transfer=bt709:colormatrix=bt709:range=tv" \
  -c:a aac -b:a 256k -shortest -movflags +faststart \
  halocline_1080p60.mp4

echo "Done: $OUT/halocline_4k60.mp4 and $OUT/halocline_1080p60.mp4"
