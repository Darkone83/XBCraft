#!/usr/bin/env python3
"""Packs the sounds listed in sounds.txt into sfx.bin for XbCraft.

Usage: python sfxpack.py output\\sfx.bin
Needs: pip install numpy, and ffmpeg on the path.

Each sound becomes 16-bit, mono PCM at 22050 Hz, or at 11025 Hz if it has almost
no treble, with silence trimmed from both
ends, a length limit, a short fade-out, and an even loudness.  Names must be
in the same order as the SND_* list in src/XBCraft/sound.h.

File: "XSFX", version, rate, count, then per sound: offset, bytes, rate.
"""
import os, struct, subprocess, sys
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
RATE = 22050


def load(path):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-ac", "1",
                          "-ar", str(RATE), "-f", "f32le", "-"],
                         check=True, capture_output=True).stdout
    return np.frombuffer(raw, np.float32).copy()


def shape(a, limit, level, fade=0.0):
    loud = np.flatnonzero(np.abs(a) > np.abs(a).max() * 0.02)
    a = a[max(0, loud[0] - 40):loud[-1] + 200]
    a = a[:int(limit * RATE)]
    n = min(len(a), int(RATE * min(0.15, limit * 0.3)))
    a[-n:] *= np.linspace(1, 0, n) ** 2
    a[:30] *= np.linspace(0, 1, 30)[:len(a[:30])]
    if fade:
        # Equal-power fades, for sounds that overlap their own next start
        n = int(RATE * fade)
        ramp = np.sin(np.linspace(0, np.pi / 2, n))
        a[:n] *= ramp
        a[-n:] *= ramp[::-1]
    # Loudness of the loudest 50 ms, so short knocks and long calls match
    w = max(1, int(RATE * 0.05))
    p = np.convolve(a * a, np.ones(w) / w, "same")
    a *= 0.25 * 10 ** (level / 20) / np.sqrt(p.max())
    peak = np.abs(a).max()
    if peak > 0.98:
        a = np.tanh(a / peak * 1.5) / np.tanh(1.5) * 0.98 if peak > 1.6 else a * 0.98 / peak
    return (a * 32767).astype("<i2")


def halve(s):
    """Half the rate for sounds that lose less than 1 percent of their energy."""
    a = s.astype(np.float32)
    spec = np.abs(np.fft.rfft(a)) ** 2
    if spec[int(len(spec) * 0.46):].sum() > 0.01 * spec.sum():
        return s, RATE
    t = np.arange(-31, 32)
    fir = np.sinc(t * 0.46) * np.hamming(63)
    return np.clip(np.convolve(a, fir / fir.sum(), "same")[::2], -32767, 32767).astype("<i2"), RATE // 2


def echo(a, gap, keep):
    """Repeats a sound a few times, softer and duller each time."""
    n, out = int(RATE * gap), np.zeros(len(a) + int(RATE * gap * 5), np.float32)
    g, b = 1.0, a.copy()
    for i in range(6):
        out[i * n:i * n + len(b)][:len(out) - i * n] += (b * g)[:len(out) - i * n]
        g *= keep
        b = np.convolve(b, [0.25, 0.5, 0.25], "same")
    return out


def main(out):
    sounds = []
    for line in open(os.path.join(HERE, "sounds.txt")):
        line = line.split("#")[0].split()
        if not line:
            continue
        name, src, limit, level = line[:4]
        fade = float(line[4]) if len(line) > 4 else 0.0
        a = load(os.path.join(HERE, "src", src + ".mp3"))
        if len(line) > 5:
            a = echo(a, *[float(x) for x in line[5].split(",")])
        s = shape(a, float(limit), float(level), fade)
        s, rate = halve(s)
        sounds.append((name, s.tobytes(), rate))
        if "-v" in sys.argv:
            print("%-16s %5.2f s  %d Hz" % (name, len(s) / rate, rate))
    at = 16 + 12 * len(sounds)
    table, data = b"", b""
    for _, s, rate in sounds:
        table += struct.pack("<III", at + len(data), len(s), rate)
        data += s + b"\0" * (-len(s) % 16)
    with open(out, "wb") as f:
        f.write(struct.pack("<4sIII", b"XSFX", 2, RATE, len(sounds)) + table + data)
    print("%d sounds, %d KB" % (len(sounds), (at + len(data)) // 1024))


if __name__ == "__main__":
    main(sys.argv[1])
