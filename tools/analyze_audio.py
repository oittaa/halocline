#!/usr/bin/env python3
"""analyze_audio.py - Pure numpy + PIL studio audio analyzer for HALOCLINE.

Measures (no scipy or pyloudnorm required):
  - ITU-R BS.1770-4 K-weighted integrated LUFS per Act & whole track
  - 4x oversampled True Peak (dBTP) using 97-tap Kaiser polyphase FIR
  - L/R stereo correlation (<150 Hz and full band) & mono fold-down delta
  - Octave-band spectral balance (31.5 Hz - 16 kHz) & tilt slope (125 Hz - 8 kHz)
  - Visual diagnostic PNG: log-frequency spectrogram, momentary/short-term LUFS,
    stereo correlation, octave spectrum, and all 12 audio_sync channels.
"""
import argparse, json, os, struct, sys
import numpy as np
from PIL import Image, ImageDraw

ACTS = [
    ("I PHOTIC",     0.0,   30.0),
    ("II PELAGIA",  30.0,   60.0),
    ("III TWILIGHT",60.0,   90.0),
    ("IV MAGMA",    90.0,  120.0),
    ("V HALOCLINE",120.0,  142.5),
    ("VI CRYOSPHERE",142.5,168.75),
    ("VII EMERGENCE",168.75,180.0),
]

SUBSECS = [
    ("I.a Photic Amb",   0.0,   15.0),
    ("I.b Photic Beat", 15.0,   30.0),
    ("II Pelagia",      30.0,   60.0),
    ("III.a Breakdown", 60.0,   75.0),
    ("III.b Build 1",   75.0,   90.0),
    ("IV.a Drop 1",     90.0,  105.0),
    ("IV.b Drop 1 Pk", 105.0,  120.0),
    ("V.a BrineMirr",  120.0,  135.0),
    ("V.b Build 2",    135.0,  142.5),
    ("VI Cryosphere",  142.5,  168.75),
    ("VII Emergence",  168.75, 180.0),
]

SYNC_NAMES = [
    "0:kick", "1:snare/clap/tom", "2:hat/ride", "3:bass/reese",
    "4:arp/pluck", "5:lead/fm", "6:pad/choir/brass", "7:glass/bell",
    "8:impact", "9:riser", "10:sub_rms<120", "11:energy"
]

OCT = [31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]


def load_wav(path):
    with open(path, "rb") as f:
        raw = f.read()
    if raw[:4] != b"RIFF" or raw[8:12] != b"WAVE":
        raise ValueError("Not a RIFF WAVE file")
    pos = 12
    fmt = None
    data = None
    while pos + 8 <= len(raw):
        cid = raw[pos:pos + 4]
        csz = struct.unpack_from("<I", raw, pos + 4)[0]
        body = raw[pos + 8:pos + 8 + csz]
        if cid == b"fmt ":
            audio_fmt, nch, sr, _, _, bps = struct.unpack_from("<HHIIHH", body, 0)
            fmt = (audio_fmt, nch, sr, bps)
        elif cid == b"data":
            data = body
        pos += 8 + csz + (csz & 1)
    audio_fmt, nch, sr, bps = fmt
    if audio_fmt == 3 and bps == 32:
        x = np.frombuffer(data, dtype="<f4").astype(np.float64)
    elif audio_fmt == 1 and bps == 16:
        x = np.frombuffer(data, dtype="<i2").astype(np.float64) / 32768.0
    else:
        raise ValueError(f"Unsupported WAV format {fmt}")
    x = x.reshape(-1, nch)
    if nch == 1:
        x = np.repeat(x, 2, axis=1)
    return sr, x


def kweight_fft(x, sr):
    """Exact frequency-domain application of ITU-R BS.1770-4 two-stage K-weighting."""
    assert sr == 48000
    n = len(x)
    nfft = 1 << int(np.ceil(np.log2(n + 4096)))
    w = 2.0 * np.pi * np.fft.rfftfreq(nfft, 1.0)
    z1 = np.exp(-1j * w)
    z2 = z1 * z1
    b1 = [1.53512485958697, -2.69169618940638, 1.19839281085285]
    a1 = [1.0, -1.69065929318241, 0.73248077421585]
    b2 = [1.0, -2.0, 1.0]
    a2 = [1.0, -1.99004745483398, 0.99007225036621]
    H1 = (b1[0] + b1[1] * z1 + b1[2] * z2) / (a1[0] + a1[1] * z1 + a1[2] * z2)
    H2 = (b2[0] + b2[1] * z1 + b2[2] * z2) / (a2[0] + a2[1] * z1 + a2[2] * z2)
    H = H1 * H2
    out = np.empty_like(x)
    for c in range(2):
        X = np.fft.rfft(x[:, c], n=nfft)
        out[:, c] = np.fft.irfft(X * H, n=nfft)[:n]
    return out


def block_ms(xk, sr, win_s, hop_s):
    win = int(round(win_s * sr))
    hop = int(round(hop_s * sr))
    n = (len(xk) - win) // hop + 1
    if n <= 0:
        return np.array([])
    p = np.cumsum(np.vstack([np.zeros((1, 2)), xk * xk]), axis=0)
    idx = np.arange(n) * hop
    return ((p[idx + win] - p[idx]) / win).sum(axis=1)


def lufs_from_kw(xk, sr):
    ms = block_ms(xk, sr, 0.4, 0.1)
    if len(ms) == 0:
        return -99.0
    lv = -0.691 + 10.0 * np.log10(ms + 1e-20)
    g1 = ms[lv > -70.0]
    if len(g1) == 0:
        return -99.0
    rel = -0.691 + 10.0 * np.log10(g1.mean()) - 10.0
    g2 = ms[(lv > -70.0) & (lv > rel)]
    if len(g2) == 0:
        return -99.0
    return float(-0.691 + 10.0 * np.log10(g2.mean()))


def true_peak_4x(x):
    """Exact 4x oversampled true peak via 97-tap Kaiser polyphase FIR."""
    NT = 97
    OS = 4
    fc = 22000.0 / (48000.0 * OS)
    i = np.arange(NT)
    xx = i - (NT - 1) * 0.5
    s = np.where(xx == 0.0, 2.0 * fc, np.sin(2.0 * np.pi * fc * np.where(xx == 0, 1.0, xx)) / (np.pi * np.where(xx == 0, 1.0, xx)))
    r = 2.0 * i / (NT - 1) - 1.0
    # Bessel I0
    def i0(v):
        acc = np.ones_like(v); t = np.ones_like(v)
        for k in range(1, 30):
            t = t * (v / (2.0 * k)) ** 2; acc = acc + t
        return acc
    w = i0(8.0 * np.sqrt(np.maximum(0.0, 1.0 - r * r))) / i0(np.array(8.0))
    h = s * w; h /= h.sum()
    mx = float(np.max(np.abs(x)))
    for p in range(OS):
        hp = h[p::OS] * OS
        for c in range(2):
            y = np.convolve(x[:, c], hp, mode="same")
            mx = max(mx, float(np.max(np.abs(y))))
    return mx


def band_filter_fft(x, sr, lo, hi):
    """Zero-phase 4th-order Butterworth-magnitude filter in FFT domain."""
    n = len(x)
    nfft = 1 << int(np.ceil(np.log2(n)))
    f = np.fft.rfftfreq(nfft, 1.0 / sr)
    H = np.ones_like(f)
    if lo > 0:
        H *= 1.0 / np.sqrt(1.0 + (lo / np.maximum(f, 1e-6)) ** 8)
    if hi < sr * 0.5:
        H *= 1.0 / np.sqrt(1.0 + (f / hi) ** 8)
    out = np.empty_like(x)
    for c in range(2):
        out[:, c] = np.fft.irfft(np.fft.rfft(x[:, c], n=nfft) * H, n=nfft)[:n]
    return out


def corr(x):
    a = x[:, 0] - x[:, 0].mean()
    b = x[:, 1] - x[:, 1].mean()
    d = np.sqrt((a * a).sum() * (b * b).sum())
    return float((a * b).sum() / d) if d > 1e-12 else 1.0


def mono_compat_db(x):
    m = 0.5 * (x[:, 0] + x[:, 1])
    pc = 0.5 * (np.mean(x[:, 0] ** 2) + np.mean(x[:, 1] ** 2))
    return float(10.0 * np.log10((np.mean(m ** 2) + 1e-20) / (pc + 1e-20)))


def octave_bands(x, sr):
    mono = x.mean(axis=1)
    nper = 16384
    hop = nper // 2
    win = np.hanning(nper)
    w2 = (win * win).sum()
    nseg = max(1, (len(mono) - nper) // hop + 1)
    psd = np.zeros(nper // 2 + 1)
    for k in range(nseg):
        seg = mono[k * hop:k * hop + nper]
        if len(seg) < nper:
            seg = np.pad(seg, (0, nper - len(seg)))
        X = np.fft.rfft(seg * win)
        psd += (X.real ** 2 + X.imag ** 2)
    psd /= (nseg * w2 * sr)
    f = np.fft.rfftfreq(nper, 1.0 / sr)
    out = []
    for fc in OCT:
        lo, hi = fc / np.sqrt(2.0), fc * np.sqrt(2.0)
        sel = (f >= lo) & (f < hi)
        out.append(10.0 * np.log10(np.trapezoid(psd[sel], f[sel]) + 1e-20))
    out = np.array(out)
    return out - out.max()


def stft_mag(mono, sr, nfft=4096, hop=1024):
    win = np.hanning(nfft)
    nfr = (len(mono) - nfft) // hop + 1
    idx = np.arange(nfft)[None, :] + np.arange(nfr)[:, None] * hop
    frames = mono[idx] * win[None, :]
    S = np.abs(np.fft.rfft(frames, axis=1)).T
    f = np.fft.rfftfreq(nfft, 1.0 / sr)
    return f, 20.0 * np.log10(S + 1e-9)


def cmap_magma(v):
    stops = np.array([
        [0.00,   8,   6,  18],
        [0.25,  48,  14,  96],
        [0.50, 155,  36, 122],
        [0.75, 240, 120,  42],
        [1.00, 255, 248, 195],
    ], dtype=float)
    v = np.clip(v, 0.0, 1.0)
    out = np.zeros(v.shape + (3,))
    for c in range(3):
        out[..., c] = np.interp(v, stops[:, 0], stops[:, c + 1])
    return out.astype(np.uint8)


def render_png(out_png, x, xk, sr, stats, sync_arr):
    W = 1600
    Hs, Hl, Hc, Hb = 380, 160, 100, 210
    Hy = 310 if sync_arr is not None else 0
    Ht = 36 + Hs + 12 + Hl + 12 + Hc + 12 + Hb + (12 + Hy if Hy else 0) + 12
    img = Image.new("RGB", (W, Ht), (14, 15, 20))
    dr = ImageDraw.Draw(img)
    L0, R0 = 64, W - 20
    PW = R0 - L0
    dur = len(x) / sr

    def tx(t):
        return L0 + int(np.clip(t / dur, 0.0, 1.0) * PW)

    title = (f"HALOCLINE 180s Soundtrack Analysis | Whole {stats['lufs_i_whole']:.2f} LUFS | "
             f"Drop1 {stats['acts']['IV MAGMA']:.2f} | Drop2 {stats['acts']['VI CRYOSPHERE']:.2f} | "
             f"TP {stats['true_peak_dbtp']:.2f} dBTP | LowCorr {stats['corr_lt150']:.3f}")
    dr.text((12, 10), title, fill=(235, 240, 248))

    # 1. Log-frequency Spectrogram
    y0 = 36
    f, S = stft_mag(x.mean(axis=1), sr, nfft=4096, hop=1024)
    fl = np.geomspace(20.0, 20000.0, Hs)
    cols = np.linspace(0, S.shape[1] - 1, PW).astype(int)
    rows = np.clip(np.searchsorted(f, fl), 0, len(f) - 1)
    Z = S[rows][:, cols]
    top = np.percentile(S, 99.6)
    Z = (Z - (top - 88.0)) / 88.0
    img.paste(Image.fromarray(cmap_magma(Z[::-1])), (L0, y0))
    for fq in [30, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000]:
        yy = y0 + Hs - 1 - int(np.log(fq / 20.0) / np.log(1000.0) * (Hs - 1))
        dr.line([(L0 - 4, yy), (L0, yy)], fill=(190, 195, 205))
        lab = f"{fq}" if fq < 1000 else f"{fq // 1000}k"
        dr.text((6, yy - 6), lab, fill=(190, 195, 205))
    for name, t0, t1 in ACTS:
        xx = tx(t0)
        dr.line([(xx, y0), (xx, y0 + Hs)], fill=(255, 255, 255))
        dr.text((xx + 4, y0 + 4), name, fill=(255, 255, 255))
        dr.text((xx + 4, y0 + 18), f"{stats['acts'][name]:.1f} LU", fill=(180, 245, 200))
    # Highlight Drop 1 & Drop 2 bottom bars
    dr.rectangle([tx(90.0), y0 + Hs - 5, tx(120.0), y0 + Hs - 1], fill=(80, 235, 130))
    dr.rectangle([tx(142.5), y0 + Hs - 5, tx(168.75), y0 + Hs - 1], fill=(80, 210, 255))

    # 2. Loudness Curves (Momentary + 3s Short-Term)
    y1 = y0 + Hs + 12
    mom = block_ms(xk, sr, 0.4, 0.1)
    sht = block_ms(xk, sr, 3.0, 0.1)

    def ly(v):
        return y1 + Hl - 1 - int(np.clip((v + 38.0) / 38.0, 0.0, 1.0) * (Hl - 1))

    for lv in [-35, -25, -18, -14, -10, -5, 0]:
        dr.line([(L0, ly(lv)), (R0, ly(lv))], fill=(40, 44, 56))
        dr.text((14, ly(lv) - 6), f"{lv}", fill=(160, 165, 175))
    dr.line([(L0, ly(-9.2)), (R0, ly(-9.2))], fill=(70, 175, 95))
    for name, t0, _ in ACTS:
        dr.line([(tx(t0), y1), (tx(t0), y1 + Hl)], fill=(55, 60, 75))
    for arrv, colr, win in [(mom, (100, 145, 255), 0.4), (sht, (255, 195, 75), 3.0)]:
        if len(arrv) == 0:
            continue
        lv = -0.691 + 10.0 * np.log10(arrv + 1e-20)
        pts = [(tx(i * 0.1 + win * 0.5), ly(v)) for i, v in enumerate(lv)]
        if len(pts) > 1:
            dr.line(pts, fill=colr, width=2 if win > 1 else 1)
    dr.text((L0 + 6, y1 + 3), "LUFS: momentary 0.4s (blue), short-term 3s (orange), target -9.2 (green)", fill=(215, 220, 230))

    # 3. Stereo L/R Correlation
    y2 = y1 + Hl + 12
    lowb = band_filter_fft(x, sr, 0.0, 150.0)
    hop = sr // 2
    dr.line([(L0, y2 + Hc // 2), (R0, y2 + Hc // 2)], fill=(55, 60, 72))
    for name, t0, _ in ACTS:
        dr.line([(tx(t0), y2), (tx(t0), y2 + Hc)], fill=(45, 50, 62))
    for sig, colr in [(lowb, (255, 110, 110)), (x, (110, 220, 255))]:
        pts = []
        for i in range(0, len(x) - hop, hop):
            seg = sig[i:i + hop]
            c = corr(seg) if np.std(seg) > 1e-5 else 1.0
            pts.append((tx(i / sr + 0.25), y2 + Hc - 1 - int((c + 1.0) * 0.5 * (Hc - 1))))
        if len(pts) > 1:
            dr.line(pts, fill=colr, width=2)
    dr.text((L0 + 6, y2 + Hc - 15), "L/R Correlation (+1 top, 0 mid, -1 bottom): <150 Hz (red), full band (cyan)", fill=(215, 220, 230))

    # 4. Drop 1 & Drop 2 Octave Spectral Balance
    y3 = y2 + Hc + 12
    ob1 = np.array([stats["octave_drop1_db"][f"{fc:g}"] for fc in OCT])
    ob2 = np.array([stats["octave_drop2_db"][f"{fc:g}"] for fc in OCT])
    k1 = OCT.index(1000)
    ref = [ob1[k1] - 4.0 * np.log2(fc / 1000.0) if fc >= 125 else ob1[k1] - 4.0 * np.log2(125.0 / 1000.0) for fc in OCT]
    slot = PW // len(OCT)
    bw = (slot - 16) // 2
    for i, fc in enumerate(OCT):
        xx = L0 + i * slot + 8
        h1 = int(np.clip((ob1[i] + 40.0) / 40.0, 0.0, 1.0) * (Hb - 52))
        h2 = int(np.clip((ob2[i] + 40.0) / 40.0, 0.0, 1.0) * (Hb - 52))
        dr.rectangle([xx, y3 + Hb - 18 - h1, xx + bw, y3 + Hb - 18], fill=(210, 115, 225))
        dr.rectangle([xx + bw + 2, y3 + Hb - 18 - h2, xx + 2 * bw + 2, y3 + Hb - 18], fill=(95, 195, 245))
        rh = int(np.clip((ref[i] + 40.0) / 40.0, 0.0, 1.0) * (Hb - 52))
        dr.line([(xx, y3 + Hb - 18 - rh), (xx + 2 * bw + 2, y3 + Hb - 18 - rh)], fill=(110, 250, 130), width=2)
        dr.text((xx + 4, y3 + Hb - 15), f"{fc:g}Hz", fill=(205, 210, 220))
        dr.text((xx + 2, y3 + Hb - 32 - max(h1, h2)), f"{ob1[i]:.0f}/{ob2[i]:.0f}", fill=(245, 245, 255))
    dr.text((L0 + 6, y3 + 3),
            f"Octave Balance (dB re max): Drop1 (purple, slope {stats['slope_drop1']:.2f} dB/oct) | "
            f"Drop2 (cyan, slope {stats['slope_drop2']:.2f} dB/oct) | ref -4.0 dB/oct (green)",
            fill=(215, 220, 230))

    # 5. All 12 Audio Sync Channels
    if sync_arr is not None:
        y4 = y3 + Hb + 12
        lane_h = Hy // 12
        colors = [
            (255, 95, 95), (255, 165, 80), (245, 235, 95), (165, 115, 255),
            (85, 225, 245), (255, 110, 210), (110, 165, 255), (130, 255, 190),
            (255, 70, 70), (255, 210, 70), (200, 120, 255), (245, 245, 245),
        ]
        n_s = sync_arr.shape[1]
        for c in range(12):
            ly0 = y4 + c * lane_h
            ly1 = ly0 + lane_h - 3
            dr.rectangle([L0, ly0, R0, ly1], fill=(22, 24, 32))
            for _, t0, _ in ACTS:
                dr.line([(tx(t0), ly0), (tx(t0), ly1)], fill=(45, 48, 60))
            vals = sync_arr[c]
            # Downsample to PW columns using local mean for clean plot
            pts = []
            for px in range(PW):
                i0 = int(px * n_s / PW)
                i1 = max(i0 + 1, int((px + 1) * n_s / PW))
                v = float(np.clip(vals[i0:i1].max(), 0.0, 1.0))
                yy = ly1 - int(v * (lane_h - 5))
                pts.append((L0 + px, yy))
            if len(pts) > 1:
                dr.line(pts, fill=colors[c], width=1)
            dr.text((4, ly0 + 4), SYNC_NAMES[c][:11], fill=colors[c])

    img.save(out_png)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("wav", nargs="?", default="build/halocline_soundtrack.wav")
    ap.add_argument("--sync", default="build/halocline_sync.bin")
    ap.add_argument("--png", default="build/soundtrack_analysis.png")
    ap.add_argument("--json", default="build/soundtrack_analysis.json")
    args = ap.parse_args()

    sr, x = load_wav(args.wav)
    xk = kweight_fft(x, sr)

    st = {}
    st["file"] = args.wav
    st["duration_s"] = round(len(x) / sr, 3)
    st["lufs_i_whole"] = round(lufs_from_kw(xk, sr), 2)

    st["acts"] = {}
    for name, t0, t1 in ACTS:
        st["acts"][name] = round(lufs_from_kw(xk[int(t0 * sr):int(t1 * sr)], sr), 2)

    st["subsections"] = {}
    for name, t0, t1 in SUBSECS:
        st["subsections"][name] = round(lufs_from_kw(xk[int(t0 * sr):int(t1 * sr)], sr), 2)

    mom = block_ms(xk, sr, 0.4, 0.1)
    sht = block_ms(xk, sr, 3.0, 0.1)
    st["lufs_m_max"] = round(float(-0.691 + 10.0 * np.log10(mom.max() + 1e-20)), 2)
    st["lufs_s_max"] = round(float(-0.691 + 10.0 * np.log10(sht.max() + 1e-20)), 2)

    spk = float(np.max(np.abs(x)))
    tpk = true_peak_4x(x)
    st["sample_peak_dbfs"] = round(float(20.0 * np.log10(max(spk, 1e-12))), 2)
    st["true_peak_dbtp"] = round(float(20.0 * np.log10(max(tpk, 1e-12))), 2)
    st["samples_ge_0.999"] = int(np.sum(np.abs(x) >= 0.999))
    st["nan_or_inf"] = int(np.sum(~np.isfinite(x)))
    st["dc_offset"] = [float(f"{v:.2e}") for v in x.mean(axis=0)]

    d1 = x[int(90.0 * sr):int(120.0 * sr)]
    d2 = x[int(142.5 * sr):int(168.75 * sr)]
    low150 = band_filter_fft(d1, sr, 0.0, 150.0)
    st["corr_lt150"] = round(corr(low150), 4)
    st["corr_full_drop1"] = round(corr(d1), 4)
    st["corr_full_drop2"] = round(corr(d2), 4)
    st["mono_compat_drop1_db"] = round(mono_compat_db(d1), 2)
    st["mono_compat_drop2_db"] = round(mono_compat_db(d2), 2)

    ob1 = octave_bands(d1, sr)
    ob2 = octave_bands(d2, sr)
    st["octave_drop1_db"] = {f"{fc:g}": round(float(v), 1) for fc, v in zip(OCT, ob1)}
    st["octave_drop2_db"] = {f"{fc:g}": round(float(v), 1) for fc, v in zip(OCT, ob2)}
    sel = [i for i, fc in enumerate(OCT) if 125 <= fc <= 8000]
    st["slope_drop1"] = round(float(np.polyfit(np.log2(np.array(OCT)[sel]), ob1[sel], 1)[0]), 2)
    st["slope_drop2"] = round(float(np.polyfit(np.log2(np.array(OCT)[sel]), ob2[sel], 1)[0]), 2)

    sync_arr = None
    if args.sync and os.path.exists(args.sync):
        sync_arr = np.fromfile(args.sync, dtype="<f4").reshape(12, -1)
        st["sync_stats"] = {
            SYNC_NAMES[c]: {
                "min": round(float(sync_arr[c].min()), 3),
                "mean": round(float(sync_arr[c].mean()), 3),
                "max": round(float(sync_arr[c].max()), 3),
            }
            for c in range(12)
        }

    render_png(args.png, x, xk, sr, st, sync_arr)
    if args.json:
        with open(args.json, "w") as f:
            json.dump(st, f, indent=2)
    print(json.dumps(st, indent=2))


if __name__ == "__main__":
    main()
