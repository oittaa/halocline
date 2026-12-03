#!/usr/bin/env python3
"""analyze_opt.py - Pure numpy + PIL studio audio analyzer for HALOCLINE 45s auditions.
Adapted directly from tools/analyze_audio.py with configurable drop window & sections.
"""
import argparse, json, struct
import numpy as np
from PIL import Image, ImageDraw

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
    NT = 97
    OS = 4
    fc = 22000.0 / (48000.0 * OS)
    i = np.arange(NT)
    xx = i - (NT - 1) * 0.5
    s = np.where(xx == 0.0, 2.0 * fc, np.sin(2.0 * np.pi * fc * np.where(xx == 0, 1.0, xx)) / (np.pi * np.where(xx == 0, 1.0, xx)))
    r = 2.0 * i / (NT - 1) - 1.0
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


def stft_mag(mono, sr, nfft=4096, hop=512):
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


def render_png(out_png, x, xk, sr, stats, sections, drop, title):
    W = 1480
    Hs, Hl, Hc, Hb = 400, 160, 100, 210
    Ht = 36 + Hs + 12 + Hl + 12 + Hc + 12 + Hb + 12
    img = Image.new("RGB", (W, Ht), (14, 15, 20))
    dr = ImageDraw.Draw(img)
    L0, R0 = 64, W - 20
    PW = R0 - L0
    dur = len(x) / sr

    def tx(t):
        return L0 + int(np.clip(t / dur, 0.0, 1.0) * PW)

    hdr = (f"{title} | Whole {stats['lufs_i_whole']:.2f} LUFS | Drop {stats['lufs_i_drop']:.2f} LUFS | "
           f"TP {stats['true_peak_dbtp']:.2f} dBTP | LowCorr {stats['corr_lt150']:.3f} | Slope {stats['slope_125_8k']:.2f} dB/oct")
    dr.text((12, 10), hdr, fill=(235, 240, 248))

    # 1. Log-frequency Spectrogram
    y0 = 36
    f, S = stft_mag(x.mean(axis=1), sr, nfft=4096, hop=512)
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
    for name, t0, t1 in sections:
        xx = tx(t0)
        dr.line([(xx, y0), (xx, y0 + Hs)], fill=(255, 255, 255))
        dr.text((xx + 4, y0 + 4), name, fill=(255, 255, 255))
        dr.text((xx + 4, y0 + 18), f"{stats['sections'][name]:.1f} LU", fill=(180, 245, 200))
    dr.rectangle([tx(drop[0]), y0 + Hs - 5, tx(drop[1]), y0 + Hs - 1], fill=(80, 235, 130))

    # 2. Loudness Curves
    y1 = y0 + Hs + 12
    mom = block_ms(xk, sr, 0.4, 0.05)
    sht = block_ms(xk, sr, 3.0, 0.05)
    def ly(v):
        return y1 + Hl - 1 - int(np.clip((v + 38.0) / 38.0, 0.0, 1.0) * (Hl - 1))
    for lv in [-35, -25, -18, -14, -10, -5, 0]:
        dr.line([(L0, ly(lv)), (R0, ly(lv))], fill=(40, 44, 56))
        dr.text((14, ly(lv) - 6), f"{lv}", fill=(160, 165, 175))
    dr.line([(L0, ly(-9.7)), (R0, ly(-9.7))], fill=(70, 175, 95))
    for name, t0, _ in sections:
        dr.line([(tx(t0), y1), (tx(t0), y1 + Hl)], fill=(55, 60, 75))
    for arrv, colr, win in [(mom, (100, 145, 255), 0.4), (sht, (255, 195, 75), 3.0)]:
        if len(arrv) == 0: continue
        lv = -0.691 + 10.0 * np.log10(arrv + 1e-20)
        pts = [(tx(i * 0.05 + win * 0.5), ly(v)) for i, v in enumerate(lv)]
        if len(pts) > 1: dr.line(pts, fill=colr, width=2 if win > 1 else 1)
    dr.text((L0 + 6, y1 + 3), "LUFS: momentary 0.4s (blue), short-term 3s (orange), target -9.7 (green)", fill=(215, 220, 230))

    # 3. Stereo Correlation
    y2 = y1 + Hl + 12
    lowb = band_filter_fft(x, sr, 0.0, 150.0)
    hop = sr // 2
    dr.line([(L0, y2 + Hc // 2), (R0, y2 + Hc // 2)], fill=(55, 60, 72))
    for name, t0, _ in sections:
        dr.line([(tx(t0), y2), (tx(t0), y2 + Hc)], fill=(45, 50, 62))
    for sig, colr in [(lowb, (255, 110, 110)), (x, (110, 220, 255))]:
        pts = []
        for i in range(0, len(x) - hop, hop):
            seg = sig[i:i + hop]
            c = corr(seg) if np.std(seg) > 1e-5 else 1.0
            pts.append((tx(i / sr + 0.25), y2 + Hc - 1 - int((c + 1.0) * 0.5 * (Hc - 1))))
        if len(pts) > 1: dr.line(pts, fill=colr, width=2)
    dr.text((L0 + 6, y2 + Hc - 15), "L/R Correlation (+1 top, 0 mid, -1 bottom): <150 Hz (red), full band (cyan)", fill=(215, 220, 230))

    # 4. Drop vs Intro Octave Balance
    y3 = y2 + Hc + 12
    ob_d = np.array([stats["octave_drop_db"][f"{fc:g}"] for fc in OCT])
    ob_i = np.array([stats["octave_intro_db"][f"{fc:g}"] for fc in OCT])
    k1 = OCT.index(1000)
    ref = [ob_d[k1] - 4.0 * np.log2(fc / 1000.0) if fc >= 125 else ob_d[k1] - 4.0 * np.log2(125.0 / 1000.0) for fc in OCT]
    slot = PW // len(OCT)
    bw = (slot - 16) // 2
    for i, fc in enumerate(OCT):
        xx = L0 + i * slot + 8
        hd = int(np.clip((ob_d[i] + 42.0) / 42.0, 0.0, 1.0) * (Hb - 52))
        hi = int(np.clip((ob_i[i] + 42.0) / 42.0, 0.0, 1.0) * (Hb - 52))
        dr.rectangle([xx, y3 + Hb - 18 - hd, xx + bw, y3 + Hb - 18], fill=(210, 115, 225))
        dr.rectangle([xx + bw + 2, y3 + Hb - 18 - hi, xx + 2 * bw + 2, y3 + Hb - 18], fill=(95, 195, 245))
        rh = int(np.clip((ref[i] + 42.0) / 42.0, 0.0, 1.0) * (Hb - 52))
        dr.line([(xx, y3 + Hb - 18 - rh), (xx + 2 * bw + 2, y3 + Hb - 18 - rh)], fill=(110, 250, 130), width=2)
        dr.text((xx + 4, y3 + Hb - 15), f"{fc:g}Hz", fill=(205, 210, 220))
        dr.text((xx + 2, y3 + Hb - 32 - max(hd, hi)), f"{ob_d[i]:.0f}/{ob_i[i]:.0f}", fill=(245, 245, 255))
    dr.text((L0 + 6, y3 + 3),
            f"Octave Balance (dB re max): Drop (purple, slope {stats['slope_125_8k']:.2f} dB/oct) | "
            f"Intro (cyan) | ref -4.0 dB/oct (green)",
            fill=(215, 220, 230))
    img.save(out_png)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("wav")
    ap.add_argument("--drop", nargs=2, type=float, required=True)
    ap.add_argument("--sections", required=True, help="Name:t0:t1,Name:t0:t1,...")
    ap.add_argument("--title", default="Audition")
    ap.add_argument("--png", required=True)
    ap.add_argument("--json", required=True)
    args = ap.parse_args()

    sr, x = load_wav(args.wav)
    xk = kweight_fft(x, sr)
    sections = []
    for item in args.sections.split(","):
        nm, a, b = item.split(":")
        sections.append((nm, float(a), float(b)))

    st = {}
    st["file"] = args.wav
    st["duration_s"] = round(len(x) / sr, 3)
    st["lufs_i_whole"] = round(lufs_from_kw(xk, sr), 2)
    d0, d1 = int(args.drop[0] * sr), min(len(x), int(args.drop[1] * sr))
    st["lufs_i_drop"] = round(lufs_from_kw(xk[d0:d1], sr), 2)
    st["sections"] = {}
    for name, t0, t1 in sections:
        s0, s1 = int(t0 * sr), min(len(x), int(t1 * sr))
        st["sections"][name] = round(lufs_from_kw(xk[s0:s1], sr), 2)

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

    seg_d = x[d0:d1]
    i0, i1 = int(sections[0][1] * sr), min(len(x), int(sections[0][2] * sr))
    seg_i = x[i0:i1]
    low150 = band_filter_fft(seg_d, sr, 0.0, 150.0)
    low60 = band_filter_fft(seg_d, sr, 0.0, 60.0)
    st["corr_lt60"] = round(corr(low60), 4)
    st["corr_lt150"] = round(corr(low150), 4)
    st["corr_full_drop"] = round(corr(seg_d), 4)
    st["mono_compat_drop_db"] = round(mono_compat_db(seg_d), 2)

    ob_d = octave_bands(seg_d, sr)
    ob_i = octave_bands(seg_i, sr)
    st["octave_drop_db"] = {f"{fc:g}": round(float(v), 1) for fc, v in zip(OCT, ob_d)}
    st["octave_intro_db"] = {f"{fc:g}": round(float(v), 1) for fc, v in zip(OCT, ob_i)}
    sel = [i for i, fc in enumerate(OCT) if 125 <= fc <= 8000]
    st["slope_125_8k"] = round(float(np.polyfit(np.log2(np.array(OCT)[sel]), ob_d[sel], 1)[0]), 2)

    render_png(args.png, x, xk, sr, st, sections, args.drop, args.title)
    with open(args.json, "w") as f:
        json.dump(st, f, indent=2)
    print(json.dumps(st, indent=2))


if __name__ == "__main__":
    main()
