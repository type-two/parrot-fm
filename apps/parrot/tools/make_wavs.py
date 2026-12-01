# /// script
# requires-python = ">=3.10"
# dependencies = ["numpy"]
# ///
"""PARROT's test signals: stereo 16-bit WAVs at 44.1 kHz in apps/parrot/tests/wav, for the simulator's usb_play.

    uv run apps/parrot/tools/make_wavs.py

  tone440.wav   1.0 s of 440 Hz at -6 dBFS (pitch and length at the root key and an octave up)
  sweep.wav     1.5 s rising from 200 Hz to 2 kHz at -6 dBFS (forwards against upside down)
  clicks.wav    six 60 ms pings at CLICK_T seconds, each at its own pitch CLICK_F (the seeds: where and which)
  phrase.wav    a spoken-like phrase of five syllables made from a pulse train through three formants
"""
import pathlib
import wave

import numpy as np

FS = 44100
OUT = pathlib.Path(__file__).resolve().parent.parent / "tests" / "wav"
CLICK_T = [0.0, 0.25, 0.5, 0.875, 1.25, 1.5]
CLICK_F = [500, 800, 1100, 1400, 1700, 2000]


def write(name, x):
    x = np.clip(x, -1, 1)
    pcm = (x * 32767).astype("<i2")
    with wave.open(str(OUT / name), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(FS)
        w.writeframes(np.repeat(pcm, 2).tobytes())
    print(f"{name}: {len(x) / FS:.3f} s, peak {20 * np.log10(np.abs(x).max()):.1f} dBFS")


def edges(x, ms=3):
    n = int(FS * ms / 1000)
    x[:n] *= np.linspace(0, 1, n)
    x[-n:] *= np.linspace(1, 0, n)
    return x


def resonator(x, f, bw):
    r = np.exp(-np.pi * bw / FS)
    a1, a2 = -2 * r * np.cos(2 * np.pi * f / FS), r * r
    y = np.zeros_like(x)
    y1 = y2 = 0.0
    for i, v in enumerate(x):
        y0 = v - a1 * y1 - a2 * y2
        y[i] = y0
        y2, y1 = y1, y0
    return y * (1 - r)


def phrase():
    # five syllables, "pol-ly wants a crack-er" in outline: start, length, pitch from..to, formants F1 F2 F3
    syl = [(0.00, 0.20, 190, 230, (560, 900, 2500)), (0.24, 0.17, 230, 200, (310, 2200, 2900)),
           (0.52, 0.24, 210, 180, (700, 1200, 2600)), (0.84, 0.10, 180, 185, (520, 1500, 2500)),
           (1.02, 0.20, 200, 250, (760, 1700, 2500)), (1.26, 0.22, 240, 150, (480, 1400, 2400))]
    out = np.zeros(int(FS * 1.55))
    for t0, dur, f0, f1, fm in syl:
        n = int(FS * dur)
        f = np.linspace(f0, f1, n)
        ph = np.cumsum(f) / FS
        src = (ph % 1.0 < 0.08).astype(float) - 0.08          # a narrow pulse train: the voice
        y = sum(resonator(src, fr, bw) * g for fr, bw, g in zip(fm, (80, 110, 160), (1.0, 0.7, 0.35)))
        env = np.minimum(np.linspace(0, 1, n) * n / (0.012 * FS), 1) * np.minimum(np.linspace(1, 0, n) * n / (0.05 * FS), 1)
        a = int(FS * t0)
        out[a:a + n] += y * env
    return out / np.abs(out).max() * 0.6


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    t = np.arange(FS) / FS
    write("tone440.wav", edges(0.5 * np.sin(2 * np.pi * 440 * t)))
    n = int(FS * 1.5)
    t = np.arange(n) / FS
    k = np.log(2000 / 200) / 1.5
    write("sweep.wav", edges(0.5 * np.sin(2 * np.pi * 200 * (np.exp(k * t) - 1) / k)))
    x = np.zeros(int(FS * 1.75))
    m = int(FS * 0.06)
    tt = np.arange(m) / FS
    for t0, f in zip(CLICK_T, CLICK_F):
        a = int(FS * t0)
        x[a:a + m] += 0.7 * np.sin(2 * np.pi * f * tt) * np.exp(-tt / 0.012)
    write("clicks.wav", x)
    write("phrase.wav", phrase())


if __name__ == "__main__":
    main()
