# /// script
# requires-python = ">=3.10"
# dependencies = ["numpy"]
# ///
"""Measure what PARROT's simulator checks recorded (apps/parrot/build/host/*.wav, made by ./build.sh parrot host)
against the signals it was taught (apps/parrot/tests/wav). Prints every measurement; exits 1 if one is out.

    uv run apps/parrot/tools/check_audio.py
"""
import pathlib
import sys
import wave

import numpy as np

FS = 44100
APP = pathlib.Path(__file__).resolve().parent.parent
REC = APP / "build" / "host"
SRC = APP / "tests" / "wav"
CLICK_T = [0.0, 0.25, 0.5, 0.875, 1.25, 1.5]
CLICK_F = [500, 800, 1100, 1400, 1700, 2000]
fails = 0


def load(path):
    with wave.open(str(path), "rb") as w:
        n, ch, sw = w.getnframes(), w.getnchannels(), w.getsampwidth()
        raw = np.frombuffer(w.readframes(n), dtype=np.uint8).reshape(-1, sw)
    if sw == 2:
        v = raw.view("<i2").astype(float).reshape(-1) / 32768
    else:
        b = raw.astype(np.int32)
        v = (b[:, 0] | b[:, 1] << 8 | (b[:, 2].astype(np.int8).astype(np.int32) << 16)) / 8388608
    return v.reshape(-1, ch)[:, 0]


def rec(name):
    return load(REC / name)


def sound(x, thr=0.003):
    """the part of x from its first to its last frame above thr -> (start, end) in frames"""
    idx = np.nonzero(np.abs(x) > thr)[0]
    return (int(idx[0]), int(idx[-1]) + 1) if len(idx) else (0, 0)


def pitch(x):
    """the strongest frequency, Hz (parabolic peak of a windowed FFT)"""
    n = len(x)
    if n < 64:
        return 0.0
    s = np.abs(np.fft.rfft(x * np.hanning(n), 1 << 18))
    k = int(np.argmax(s[1:-1])) + 1
    a, b, c = s[k - 1], s[k], s[k + 1]
    k += 0.5 * (a - c) / (a - 2 * b + c)
    return k * FS / (1 << 18)


def track(x, hop=2048, win=4096):
    """the strongest frequency over time"""
    return np.array([pitch(x[i:i + win]) for i in range(0, len(x) - win, hop)])


def db(x):
    return 20 * np.log10(max(float(np.abs(x).max()), 1e-9))


def corr(a, b, lag=400):
    """the best normalised correlation of a and b over small shifts"""
    n = min(len(a), len(b)) - lag
    if n < 100:
        return 0.0
    best = 0.0
    for d in range(-lag, lag + 1, 1):
        x = a[max(d, 0):max(d, 0) + n - lag]
        y = b[max(-d, 0):max(-d, 0) + n - lag]
        m = min(len(x), len(y))
        v = float(np.dot(x[:m], y[:m]) / (np.linalg.norm(x[:m]) * np.linalg.norm(y[:m]) + 1e-12))
        best = max(best, v)
    return best


def thdn(x, f):
    """everything that is not the tone at f, against the tone, dB"""
    n = len(x)
    s = np.abs(np.fft.rfft(x * np.hanning(n))) ** 2
    k = int(round(f * n / FS))
    tone = s[k - 8:k + 9].sum()
    return 10 * np.log10((s[20:].sum() - tone) / tone)


def residue(a, b):
    """what is left of a after the best-fitting copy of b is taken away, against b, dB (aligned to the frame)"""
    n = min(len(a), len(b)) - 600
    c = np.correlate(a[:n + 600], b[300:n + 300], "valid")
    d = int(np.argmax(c))
    x, y = a[d:d + n], b[300:n + 300]
    g = np.dot(x, y) / np.dot(y, y)
    return 10 * np.log10(np.dot(x - g * y, x - g * y) / np.dot(g * y, g * y))


def check(what, got, lo, hi, unit=""):
    global fails
    ok = lo <= got <= hi
    fails += not ok
    print(f"{'  ok' if ok else 'FAIL'} {what}: {got:.3f}{unit} (wanted {lo:g} .. {hi:g})")


def body(name):
    x = rec(name)
    a, b = sound(x)
    return x[a:b]


def teach():
    print("teach.txt")
    src = load(SRC / "tone440.wav")
    x = body("tone_root.wav")
    check("root key: pitch", pitch(x[2000:40000]), 439.0, 441.0, " Hz")
    check("root key: length of the tone", sound(x, 0.05)[1] - sound(x, 0.05)[0], 0.99 * FS, 1.01 * FS, " frames")
    check("root key: level against what it heard", db(x) - db(src), -0.5, 0.5, " dB")
    check("root key: matches the tone it heard", corr(x[:FS], src), 0.99, 1.0)
    x = body("tone_oct_up.wav")
    check("an octave up: pitch", pitch(x[1000:20000]), 878.0, 882.0, " Hz")
    check("an octave up: length", sound(x, 0.05)[1] - sound(x, 0.05)[0], 0.495 * FS, 0.505 * FS, " frames")
    x = body("tone_oct_down.wav")
    check("an octave down: pitch", pitch(x[4000:80000]), 219.5, 220.5, " Hz")
    check("an octave down: length", sound(x, 0.05)[1] - sound(x, 0.05)[0], 1.98 * FS, 2.02 * FS, " frames")
    sw = load(SRC / "sweep.wav")
    up, dn = body("sweep_upright.wav"), body("sweep_upside_down.wav")
    tu, td = track(up[:int(1.45 * FS)]), track(dn[:int(1.45 * FS)])
    check("sweep upright: starts low", tu[1], 200, 300, " Hz")
    check("sweep upright: ends high", tu[-1], 1500, 2000, " Hz")
    check("sweep upright: matches what it heard", corr(up[:len(sw)], sw), 0.98, 1.0)
    check("sweep upside down: starts high", td[1], 1300, 2000, " Hz")
    check("sweep upside down: ends low", td[-1], 200, 320, " Hz")
    a, b = sound(dn, 0.05)
    check("sweep upside down: is the upright one backwards", corr(dn[a:b][::-1], sw), 0.97, 1.0)
    mid = body("sweep_middle.wav")
    tm = track(mid)
    # head at 25 % and tail at 75 % of 1.753 s: the sweep from 0.435 s to 1.312 s of the phrase
    k = np.log(10) / 1.5
    check("head to tail: length", len(mid), 0.86 * FS, 0.89 * FS, " frames")
    check("head to tail: starts at the head's pitch", tm[0], 200 * np.exp(k * 0.43), 200 * np.exp(k * 0.52), " Hz")
    check("head to tail: ends at the tail's pitch", tm[-1], 200 * np.exp(k * 1.18), 200 * np.exp(k * 1.31), " Hz")
    swg = rec("sweep_swing.wav")
    a, b = sound(swg, 0.05)
    check("swing: sounds for as long as the key is held", (b - a) / FS, 2.45, 2.56, " s")
    ts = track(swg[a + int(0.9 * FS):b - 4096])
    check("swing: never falls below the swing point", ts.min(), 200 * np.exp(k * 0.86), 2000, " Hz")
    check("swing: goes round more than once (pitch falls back)", float((np.diff(ts) < -200).sum()), 2, 99)
    old = body("tone_old.wav")
    check("old parrot (11 kHz, 8 bits): pitch", pitch(old[2000:40000]), 439.0, 441.0, " Hz")
    check("old parrot: length", sound(old, 0.05)[1] - sound(old, 0.05)[0], 0.99 * FS, 1.01 * FS, " frames")
    young = body("tone_root.wav")
    check("young parrot (22 kHz, 16 bits): noise and distortion", thdn(young[4000:36768], 440), -120, -55, " dB")
    check("old parrot: noise and distortion (it remembers worse)", thdn(old[4000:36768], 440), -55, -25, " dB")
    moved = body("tone_old_moved.wav")
    check("after forgetting the perch before it: the same, sample for sample", float(np.abs(moved[:len(old)] - old[:len(moved)]).max()), 0, 1e-9)
    ph, src = body("phrase_chick.wav"), load(SRC / "phrase.wav")
    check("chick (44.1 kHz, 16 bits): the phrase as it heard it", corr(ph[:len(src)], src), 0.995, 1.0)
    check("chick: what differs from what it heard", residue(ph, src), -200, -60, " dB")


def bursts(x, thr=0.05, gap=0.12):
    """where sounds begin in x, frames"""
    out, last = [], -10 ** 9
    for i in np.nonzero(np.abs(x) > thr)[0]:
        if i - last > gap * FS:
            out.append(int(i))
        last = i
    return out


def burst_pitches(name):
    x = rec(name)
    return [pitch(x[b:b + 1800]) for b in bursts(x)], x


def chop():
    print("chop.txt")
    got, _ = burst_pitches("seeds_ear.wav")
    check("by ear: six white keys said six seeds", len(got), 6, 6)
    for k, f in enumerate(got[:6]):
        check(f"by ear: seed {k + 1} is the ping heard at {CLICK_T[k]} s", f, CLICK_F[k] - 25, CLICK_F[k] + 25, " Hz")
    got, _ = burst_pitches("seeds_keys.wav")
    check("the FM-1's second white key: seed 2", got[0], 775, 825, " Hz")
    check("the seventh white key wraps to seed 1", got[1], 475, 525, " Hz")
    got, _ = burst_pitches("seeds_black.wav")
    check("a black key: the seed to its left, an octave up", got[0], 970, 1030, " Hz")
    got, _ = burst_pitches("seeds_4.wav")
    want = [500, 800, 1100, 2000]        # quarter 1 holds two pings, quarter 2 starts on the third, quarter 4 holds the last
    check("4 seeds: the pings in quarters 1, 2 and 4", len(got), 4, 4)
    for g, w in zip(got, want):
        check(f"4 seeds: the ping at {w} Hz", g, w - 25, w + 25, " Hz")
    got, x = burst_pitches("seeds_whole.wav")
    a, b = sound(x, 0.01)
    check("breath whole: a 20 ms tap says the seed", got[0], 775, 825, " Hz")
    check("breath whole: ... for longer than the tap", (b - a) / FS * 1000, 35, 260, " ms")


def mirror():
    print("mirror.txt")
    said, gen = body("said_1.wav"), body("gen_2.wav")
    check("generation 2 (22 kHz, 8 bits) says what was played to it", corr(gen, said), 0.99, 1.0)
    check("generation 2: what differs", residue(gen, said), -80, -25, " dB")
    said, gen3 = body("said_2.wav"), body("gen_3.wav")
    check("generation 3 (11 kHz, 8 bits; an octave down, upside down, cheek 20) says what was played to it",
          corr(gen3, said), 0.95, 1.0)
    check("generation 3 is an octave down: twice as long as generation 2", len(gen3) / len(gen), 1.9, 2.25)
    check("under the cage cover nothing is heard outside", db(rec("said_3_covered.wav")), -200, -80, " dB")
    gen4 = body("gen_4.wav")
    check("generation 4, taught under the cover, says generation 3", corr(gen4, gen3), 0.97, 1.0)


def cheek():
    print("cheek.txt")
    src = load(SRC / "tone440.wav")
    for c in (0, 20, 50, 80, 100):
        x = body(f"cheek_{c:03d}.wav")
        seg = x[4000:36768] if len(x) > 36768 else x
        print(f"     cheek {c:3d}: pitch {pitch(seg):7.1f} Hz, noise and distortion {thdn(seg, pitch(seg)):6.1f} dB, "
              f"like the tone it heard {corr(x[:FS], src):.3f}, peak {db(x):.1f} dBFS, {len(bursts(x, 0.02, 0.3))} burst(s)")
    x0, x20, x50 = body("cheek_000.wav"), body("cheek_020.wav"), body("cheek_050.wav")
    x80, x100 = body("cheek_080.wav"), body("cheek_100.wav")
    check("cheek 0: faithful", corr(x0[:FS], src), 0.999, 1.0)
    check("cheek 0: noise and distortion", thdn(x0[4000:36768], 440), -120, -55, " dB")
    check("cheek 20: nearly the right pitch", pitch(x20[4000:36768]), 425, 455, " Hz")
    check("cheek 20: no longer the same wave (its pitch drifts)", corr(x20[:FS], src), 0.0, 0.99)
    check("cheek 50: bits dropped, 15 dB worse than faithful", thdn(x50[4000:36768], pitch(x50[4000:36768])), -52, 0, " dB")
    check("cheek 80: further from the tone than cheek 50", corr(x50[:FS], src) - corr(x80[:FS], src), -0.05, 2.0)
    check("cheek 80: noise and distortion", thdn(x80[4000:36768], pitch(x80[4000:36768])), -25, 20, " dB")
    check("cheek 100: barely the tone it heard", corr(x100[:FS], src), -1.0, 0.6)
    check("cheek 100: louder than the tone alone (a squawk is mixed in)", db(x100) - db(x0), 1.0, 6.2, " dB")


def keep():
    print("keep.txt")
    a, b = rec("keep_before.wav"), rec("keep_after.wav")
    n = min(len(a), len(b))
    check("after power off and on: the phrase a cracker kept, sample for sample", float(np.abs(a[:n] - b[:n]).max()), 0, 0)
    check("... and it is a phrase, not silence", db(b), -8, 0, " dBFS")


def routine():
    print("routine.txt")
    x = rec("routine.wav")
    on = bursts(x)
    check("a lap of the routine and the start of the next: three notes, then the first again", len(on), 4, 4)
    if len(on) == 4:
        check("the lap is 32 steps of 100 ms", (on[3] - on[0]) / FS * 1000, 3198, 3202, " ms")
        check("step 3 comes 300 ms after step 0", (on[1] - on[0]) / FS * 1000, 297, 303, " ms")
        check("step 8 comes 800 ms after step 0", (on[2] - on[0]) / FS * 1000, 797, 803, " ms")
        for b, w in zip(on, (500, 800, 1100)):
            check(f"its seed, the ping at {w} Hz", pitch(x[b:b + 1800]), w - 25, w + 25, " Hz")


def f0(x, lo=50.0, hi=700.0):
    """the pitch of a voice-like sound by autocorrelation, Hz (the shortest period that repeats nearly as well as any)"""
    x = x - x.mean()
    n = len(x)
    if n < 256 or np.abs(x).max() < 1e-4:
        return 0.0
    r = np.fft.irfft(np.abs(np.fft.rfft(x * np.hanning(n), 2 * n)) ** 2)[:n]
    a, b = int(FS / hi), min(int(FS / lo), n - 2)
    seg = r[a:b]
    best = seg.max()
    k = next(i for i in range(1, len(seg) - 1) if seg[i] >= 0.9 * best and seg[i] >= seg[i - 1] and seg[i] >= seg[i + 1]) + a
    y0, y1, y2 = r[k - 1], r[k], r[k + 1]
    return FS / (k + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2))


def f0_track(x, hop_ms=5, win_ms=50):
    hop, win = int(FS * hop_ms / 1000), int(FS * win_ms / 1000)
    return np.array([f0(x[i:i + win]) for i in range(0, len(x) - win, hop)]), hop_ms


def glide_ms(x, f_from, f_to, hop_ms=5, win_ms=50):
    """how long the pitch takes from a tenth to nine tenths of the way from f_from to f_to (in semitones), ms"""
    tr, hop = f0_track(x, hop_ms, win_ms)
    st = 12 * np.log2(np.maximum(tr, 1.0) / f_from) / (12 * np.log2(f_to / f_from))
    last_low = max(i for i in range(len(st)) if st[i] < 0.1 and i < len(st) - 4)
    first_high = next(i for i in range(last_low, len(st)) if st[i] > 0.9)
    return (first_high - last_low) * hop


def visit():
    print("visit.txt (a dog visits: what the parrot says back against what the dog said)")
    A2, C3, E3 = 110.0, 130.813, 164.814
    dog, root, up = body("dog_bark.wav"), body("parrot_bark_root.wav"), body("parrot_bark_up.wav")
    n = lambda x: sound(x, 0.02)[1] - sound(x, 0.02)[0]
    pd, pr, pu = f0(dog[6000:14000]), f0(root[6000:14000]), f0(up[3000:7000])
    check("bark: the dog's pitch once it has landed on C3", pd, C3 * 0.985, C3 * 1.015, " Hz")
    check("bark: the parrot's pitch at the root key", pr, pd * 0.995, pd * 1.005, " Hz")
    check("bark: the parrot's pitch an octave up", pu, 2 * pd * 0.99, 2 * pd * 1.01, " Hz")
    check("bark: the dog's first 15 ms are higher (the bark falls on to its note)", f0(dog[:1400], 80, 900) / pd, 1.15, 2.2)
    check("bark: the parrot's first 15 ms too", f0(root[64 * 2:64 * 2 + 1400], 80, 900) / pr, 1.15, 2.2)
    check("bark: length at the root key against the dog's", n(root) / n(dog), 0.97, 1.03)
    check("bark: length an octave up against the dog's", n(up) / n(dog), 0.48, 0.52)
    check("bark: the parrot's wave against the dog's", corr(root, dog), 0.98, 1.0)
    dog, root, up = body("dog_howl.wav"), body("parrot_howl_root.wav"), body("parrot_howl_up.wav")
    td, _ = f0_track(dog)
    tr, _ = f0_track(root)
    tu, _ = f0_track(up)
    check("howl: the dog starts on A2", float(np.median(td[10:60])), A2 * 0.985, A2 * 1.015, " Hz")
    check("howl: the dog arrives on E3", float(np.median(td[230:270])), E3 * 0.985, E3 * 1.015, " Hz")
    check("howl: the parrot starts where the dog did", float(np.median(tr[10:60]) / np.median(td[10:60])), 0.995, 1.005)
    check("howl: the parrot arrives where the dog did", float(np.median(tr[230:270]) / np.median(td[230:270])), 0.995, 1.005)
    check("howl: an octave up it starts an octave up", float(np.median(tu[5:30]) / np.median(td[10:60])), 1.98, 2.02)
    check("howl: an octave up it arrives an octave up", float(np.median(tu[115:135]) / np.median(td[230:270])), 1.98, 2.02)
    gd, gr, gu = glide_ms(dog, A2, E3), glide_ms(root, A2, E3), glide_ms(up, 2 * A2, 2 * E3, 2.5, 25)   # (half the time: half the window)
    check("howl: the dog's glide from A2 to E3, a tenth to nine tenths of the way", gd, 150, 450, " ms")
    check("howl: the parrot's glide at the root key against the dog's", gr - gd, -10, 10, " ms")
    check("howl: the parrot's glide an octave up against half the dog's", gu - gd / 2, -10, 10, " ms")
    m = min(len(td), len(tr))
    cents = 1200 * np.log2(np.maximum(tr[:m], 1) / np.maximum(td[:m], 1))
    check("howl: the parrot's pitch against the dog's all the way, worst 5 ms step", float(np.abs(cents[4:m - 12]).max()), 0, 25, " cents")
    check("howl: length at the root key against the dog's", n(root) / n(dog), 0.97, 1.03)
    check("howl: length an octave up against the dog's", n(up) / n(dog), 0.48, 0.52)
    check("howl: the parrot's wave against the dog's", corr(root, dog), 0.98, 1.0)
    x = rec("parrot_barks_pecked.wav")
    want = [C3, E3, C3, C3]              # the white keys played last seed first: bark 4, 3 (on E3), 2, 1
    for k, w in enumerate(want):
        a = int((0.254 * k + 0.08) * FS)
        check(f"barks pecked: key {4 - k} says bark {4 - k}, on its note", f0(x[a:a + 3000]), w * 0.97, w * 1.03, " Hz")
    d1, d2, d3 = body("demo_1_dog_says.wav"), body("demo_2_parrot_repeats.wav"), body("demo_3_parrot_full_cheek.wav")
    print("visit_demo.txt")
    check("the dog's phrase, said back faithfully: wave against the dog's", corr(d2, d1), 0.98, 1.0)
    check("... and at full cheek: barely the same", corr(d3[:len(d2)], d1), -1.0, 0.6)


def main():
    teach()
    for name in ("chop", "mirror", "cheek", "keep", "routine", "visit"):
        if name in globals():
            globals()[name]()
    print("ALL MEASUREMENTS IN RANGE" if not fails else f"{fails} MEASUREMENTS OUT OF RANGE")
    sys.exit(1 if fails else 0)


if __name__ == "__main__":
    main()
