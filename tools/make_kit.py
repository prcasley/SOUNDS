#!/usr/bin/env python3
"""Synthesise the BEETS beat kit, run every sound through the Monarch chain, measure the results,
and build a demo beat.

    python3 tools/make_kit.py path/to/MonarchRender

Needs numpy. Everything is generated from maths: no samples from anywhere else are used.
"""
import os, subprocess, sys, wave
import numpy as np

SR = 44100
OUT = os.path.join(os.path.dirname(__file__), "..", "kits", "beets-beat-kit")
rng = np.random.default_rng(1207)


def t(seconds):
    return np.arange(int(seconds * SR)) / SR

def env(seconds, decay, attack=0.001):
    x = t(seconds)
    return np.minimum(x / attack, 1.0) * np.exp(-x / decay)

def sweep(seconds, f_start, f_end, rate):
    """Sine whose pitch falls exponentially from f_start to f_end."""
    x = t(seconds)
    freq = f_end + (f_start - f_end) * np.exp(-x * rate)
    return np.sin(2 * np.pi * np.cumsum(freq) / SR)

def noise(seconds):
    return rng.uniform(-1, 1, int(seconds * SR))

def band(x, lo=None, hi=None, slope=4):
    """Zero-phase band filter done in the frequency domain."""
    spec = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR) + 1e-9
    gain = np.ones_like(f)
    if lo: gain *= 1 / np.sqrt(1 + (lo / f) ** (2 * slope))
    if hi: gain *= 1 / np.sqrt(1 + (f / hi) ** (2 * slope))
    return np.fft.irfft(spec * gain, len(x))

def metal(seconds, base=540.0):
    """Six detuned square waves: the classic recipe for a metallic hat."""
    x = t(seconds)
    ratios = [1.0, 1.342, 1.2312, 1.6532, 1.9523, 2.1523]
    return sum(np.sign(np.sin(2 * np.pi * base * r * x)) for r in ratios) / 6

def norm(x, peak_db=-6.0):
    return x / (np.max(np.abs(x)) + 1e-12) * 10 ** (peak_db / 20)

def fade_out(x, ms=8):
    n = int(SR * ms / 1000)
    x = x.copy(); x[-n:] *= np.linspace(1, 0, n)
    return x

C2 = 65.406  # 808s are tuned to C so they play in key from the piano roll

def kit():
    k = {}
    k["Kick_Abyss"] = np.tanh(1.8 * sweep(0.7, 170, 46, 28) * env(0.7, 0.22)) + 0.9 * band(noise(0.7), 1500, 6000) * env(0.7, 0.005)
    k["Kick_Dagger"] = np.tanh(2.2 * sweep(0.35, 260, 58, 45) * env(0.35, 0.09)) + 1.2 * band(noise(0.35), 2000, 8000) * env(0.35, 0.004)
    k["Kick_Gate"] = np.tanh(3.5 * sweep(0.5, 210, 52, 34) * env(0.5, 0.16)) + 0.8 * band(noise(0.5), 1000, 5000) * env(0.5, 0.006)
    k["808_Shadow_C"] = np.tanh(3.0 * sweep(2.2, C2 * 2.2, C2, 40) * env(2.2, 0.85, 0.003))
    k["808_Reaper_C"] = np.tanh(5.0 * sweep(1.4, C2 * 3.0, C2, 30) * env(1.4, 0.5, 0.002)) * env(1.4, 0.9)
    k["Snare_Fang"] = 0.8 * sweep(0.4, 330, 185, 60) * env(0.4, 0.07) + band(noise(0.4), 700, 5500, 2) * env(0.4, 0.11)
    k["Snare_Ash"] = 0.4 * sweep(0.3, 280, 210, 50) * env(0.3, 0.04) + band(noise(0.3), 1500, 7500, 2) * env(0.3, 0.07)
    clap = np.zeros(int(0.45 * SR))
    for start, amp in [(0.0, 0.7), (0.011, 0.8), (0.023, 0.9), (0.034, 1.0)]:
        burst = band(noise(0.4), 800, 3200, 3) * env(0.4, 0.012 if start < 0.03 else 0.09)
        i = int(start * SR); clap[i:i + len(burst)] += amp * burst[:len(clap) - i]
    k["Clap_Summon"] = clap
    k["Rim_Bone"] = (np.sin(2 * np.pi * 1720 * t(0.12)) + 0.6 * np.sin(2 * np.pi * 480 * t(0.12))) * env(0.12, 0.012) + 0.3 * band(noise(0.12), 3000) * env(0.12, 0.003)
    k["Hat_Closed_Needle"] = band(metal(0.09), 5500, 11000, 2) * env(0.09, 0.016)
    k["Hat_Closed_Dust"] = (0.7 * band(metal(0.12, 470), 4500, 10000, 2) + 0.4 * band(noise(0.12), 6000, 11000, 2)) * env(0.12, 0.026)
    k["Hat_Open_Veil"] = (0.7 * band(metal(0.6), 5000, 11000, 2) + 0.4 * band(noise(0.6), 6000, 11000, 2)) * env(0.6, 0.17)
    x = t(0.8)
    k["Perc_Rune"] = np.sin(2 * np.pi * 880 * x + 2.2 * np.exp(-x / 0.08) * np.sin(2 * np.pi * 880 * 2.76 * x)) * env(0.8, 0.2)
    k["Perc_Knock"] = sweep(0.25, 420, 240, 50) * env(0.25, 0.05) + 0.3 * band(noise(0.25), 1200, 4000) * env(0.25, 0.004)
    k["Crash_Rift"] = (0.5 * band(metal(2.4, 610), 3500, 10000, 2) + 0.7 * band(noise(2.4), 3500, 10000, 2)) * env(2.4, 0.62, 0.002)
    x = t(2.0)
    riser = np.zeros(len(x)); src = noise(2.0)
    for i, centre in enumerate(np.geomspace(300, 9000, 16)):  # band of noise that climbs in pitch
        seg = slice(i * len(x) // 16, (i + 1) * len(x) // 16)
        riser[seg] = band(src, centre * 0.7, centre * 1.4, 2)[seg]
    k["FX_Riser_Arise"] = riser * (x / 2.0) ** 2
    k["FX_Impact_Domain"] = sweep(2.5, 120, 34, 6) * env(2.5, 0.7, 0.002) + 0.6 * band(noise(2.5), 200, 5000, 2) * env(2.5, 0.25)
    return {name: fade_out(norm(x)) for name, x in k.items()}


def write_wav(path, x, bits=24):
    x = np.atleast_2d(x.T).T if x.ndim == 1 else x
    if x.shape[1] == 1: x = np.repeat(x, 2, axis=1)
    data = np.clip(x, -1, 1)
    ints = (data * (2 ** (bits - 1) - 1)).astype("<i4")
    raw = ints.astype("<i4").tobytes()
    frames = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 4)[:, :3].tobytes()
    with wave.open(path, "wb") as w:
        w.setnchannels(2); w.setsampwidth(3); w.setframerate(SR); w.writeframes(frames)

def read_wav(path):
    with wave.open(path, "rb") as w:
        raw = np.frombuffer(w.readframes(w.getnframes()), dtype=np.uint8).reshape(-1, 3)
        ints = (raw[:, 0].astype(np.int32) | (raw[:, 1].astype(np.int32) << 8) | (raw[:, 2].astype(np.int8).astype(np.int32) << 16))
        return ints.reshape(-1, w.getnchannels()) / float(2 ** 23)

# Internal sound -> (folder, file name) in the finished kit.
NAMES = {
    "Kick_Abyss": ("Kicks", "BEETS_Kick_Fifth"), "Kick_Dagger": ("Kicks", "BEETS_Kick_Root"), "Kick_Gate": ("Kicks", "BEETS_Kick_Borscht"),
    "808_Shadow_C": ("808s", "BEETS_808_Ludwig_C"), "808_Reaper_C": ("808s", "BEETS_808_Moonlight_C"),
    "Snare_Fang": ("Snares_Claps", "BEETS_Snare_Fate"), "Snare_Ash": ("Snares_Claps", "BEETS_Snare_Sonata"),
    "Clap_Summon": ("Snares_Claps", "BEETS_Clap_Encore"),
    "Hat_Closed_Needle": ("Hats", "BEETS_Hat_Staccato"), "Hat_Closed_Dust": ("Hats", "BEETS_Hat_Pizzicato"),
    "Hat_Open_Veil": ("Hats", "BEETS_Hat_Open_Fermata"),
    "Rim_Bone": ("Percs", "BEETS_Rim_Baton"), "Perc_Rune": ("Percs", "BEETS_Perc_Elise_A"), "Perc_Knock": ("Percs", "BEETS_Perc_Woodblock"),
    "Crash_Rift": ("FX", "BEETS_Crash_Crescendo"), "FX_Riser_Arise": ("FX", "BEETS_Riser_Ode"), "FX_Impact_Domain": ("FX", "BEETS_Impact_Eroica"),
}

# Monarch settings per family: how hard each kind of sound is pushed.
SETTINGS = {
    "Kick": "power=20 glue=35 aura=30 tilt=-0.5", "808": "power=20 glue=25 aura=45 tilt=-1.0",
    "Snare": "power=20 glue=40 aura=25 tilt=1.0", "Clap": "power=20 glue=40 aura=20 tilt=1.0",
    "Rim": "power=20 glue=20 aura=15", "Hat": "power=20 glue=15 aura=8 tilt=1.5",
    "Perc": "power=20 glue=25 aura=20", "Crash": "power=20 glue=20 aura=10 tilt=1.0",
    "FX": "power=20 glue=30 aura=25",
}

def flat_run(ch):
    """Longest run of consecutive samples stuck at the peak value: a run of 3+ means clipping."""
    stuck = np.abs(ch) >= np.max(np.abs(ch)) - 2e-6
    best = run = 0
    for v in stuck:
        run = run + 1 if v else 0
        best = max(best, run)
    return best

def analyse(name, x):
    mono = x.mean(axis=1)
    spec = np.abs(np.fft.rfft(mono * np.hanning(len(mono))))
    f = np.fft.rfftfreq(len(mono), 1 / SR)
    peak_db = 20 * np.log10(np.max(np.abs(x)) + 1e-12)
    return {"name": name, "seconds": len(mono) / SR, "peak_db": peak_db,
            "loudest_hz": f[np.argmax(spec[1:]) + 1], "centre_hz": float((f * spec).sum() / spec.sum()),
            "dc": abs(float(mono.mean())), "flat": flat_run(x[:, 0]), "tail_db": 20 * np.log10(np.max(np.abs(x[-64:])) + 1e-12)}

def demo_beat(samples, bpm=140, bars=8):
    """Trap pattern: one row per sound, 16 steps per bar."""
    step = 60 / bpm / 4
    mix = np.zeros((int(bars * 16 * step * SR) + SR * 3, 2))
    def hit(name, steps, gain=1.0, pan=0.0, offset=0.0, pitch=1.0):
        s = samples[name]
        if pitch != 1.0:   # repitch by resampling
            idx = np.arange(0, len(s) - 1, pitch)
            s = np.stack([np.interp(idx, np.arange(len(s)), s[:, c]) for c in range(2)], axis=1)
        for st in steps:
            i = int((st + offset) * step * SR)
            seg = s[: len(mix) - i]
            mix[i:i + len(seg), 0] += seg[:, 0] * gain * (1 - max(pan, 0))
            mix[i:i + len(seg), 1] += seg[:, 1] * gain * (1 + min(pan, 0))
    for bar in range(bars):
        b = bar * 16
        late = bar >= 2
        hit("808_Shadow_C" if bar % 4 != 3 else "808_Reaper_C", [b, b + 10] if bar % 2 == 0 else [b, b + 6, b + 11], 0.62)
        hit("Kick_Dagger", [b, b + 10] if bar % 2 == 0 else [b, b + 6, b + 11], 0.7)
        if late:
            hit("Snare_Fang", [b + 4, b + 12], 0.6)
            hit("Clap_Summon", [b + 4, b + 12], 0.45, pan=0.15)
        hit("Hat_Closed_Needle", [b + s for s in range(0, 16, 2)], 0.28, pan=-0.2)
        if late and bar % 2 == 1:
            hit("Hat_Closed_Dust", [b + 13, b + 13.33, b + 13.66, b + 14, b + 14.5, b + 15, b + 15.5], 0.22, pan=0.25)
        if late: hit("Hat_Open_Veil", [b + 6], 0.2, pan=0.3)
        if bar >= 4: hit("Perc_Rune", [b + 3, b + 9] if bar % 2 == 0 else [b + 7], 0.16, pan=-0.35)
        if bar in (3, 7): hit("Rim_Bone", [b + 14, b + 15], 0.3, pan=0.2)
    # Opening nod to the Fifth Symphony on the bell (which sits at A): G G G Eb, then F F F D.
    for bar, short, long in [(0, 784.0, 622.25), (1, 698.46, 587.33)]:
        hit("Perc_Rune", [bar * 16 + 2, bar * 16 + 4, bar * 16 + 6], 0.2, pan=-0.2, pitch=short / 880.0)
        hit("Perc_Rune", [bar * 16 + 8], 0.26, pan=-0.2, pitch=long / 880.0)
    hit("FX_Riser_Arise", [16 * 2 - 2 / step], 0.3)            # ends where the snare comes in
    hit("Crash_Rift", [32, 64], 0.25); hit("FX_Impact_Domain", [bars * 16], 0.6)
    return mix * 0.15


def main():
    render = os.path.abspath(sys.argv[1])
    os.makedirs(OUT, exist_ok=True)
    tmp = os.path.join(OUT, "_raw.wav")
    rows, samples = [], {}
    for name, raw in kit().items():
        write_wav(tmp, np.concatenate([raw, np.zeros(2048)]))   # room for the limiter's look-ahead
        folder, label = NAMES[name]
        os.makedirs(os.path.join(OUT, folder), exist_ok=True)
        path = os.path.join(OUT, folder, label + ".wav")
        subprocess.run([render, tmp, path, "ceiling=-0.3", *SETTINGS[name.split("_")[0]].split()], check=True, stdout=subprocess.DEVNULL)
        x = read_wav(path)
        start = max(0, int(np.argmax(np.abs(x).max(axis=1) > 10 ** (-50 / 20))) - 16)   # trim leading silence
        x = x[start:]
        n = int(0.01 * SR); x[-n:] *= np.linspace(1, 0, n)[:, None]
        x = x / np.max(np.abs(x)) * 10 ** (-0.5 / 20)                                   # clean gain to -0.5 dBFS
        write_wav(path, x)
        samples[name] = x
        rows.append(analyse(label, x))
    write_wav(tmp, demo_beat(samples))
    demo = os.path.join(OUT, "BEETS_Demo_Beat_140bpm.wav")
    out = subprocess.run([render, tmp, demo, "glue=40", "aura=18", "width=108", "ceiling=-1", "target=-10", "--arise"], check=True, capture_output=True, text=True).stdout.strip()
    os.remove(tmp)
    d = read_wav(demo)

    print(f"{'sound':24} {'sec':>5} {'peak dB':>8} {'loudest Hz':>11} {'centre Hz':>10} {'clip run':>8}")
    ok = True
    for r in rows:
        print(f"{r['name']:24} {r['seconds']:5.2f} {r['peak_db']:8.2f} {r['loudest_hz']:11.1f} {r['centre_hz']:10.0f} {r['flat']:8d}")
        ok &= r["peak_db"] <= -0.45 and r["peak_db"] > -6 and r["dc"] < 0.01 and r["tail_db"] < -60 and r["flat"] < 3
    for name in ("BEETS_808_Ludwig_C", "BEETS_808_Moonlight_C"):
        hz = next(r["loudest_hz"] for r in rows if r["name"] == name)
        cents = 1200 * np.log2(hz / C2)
        print(f"{name}: fundamental {hz:.1f} Hz, {cents:+.0f} cents from C2")
        ok &= abs(cents) < 15
    print("demo:", out, "| clipped samples:", int((np.abs(d) >= 0.999).sum()))
    ok &= np.max(np.abs(d)) <= 10 ** (-1 / 20) * 1.001
    print("PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

if __name__ == "__main__":
    main()
