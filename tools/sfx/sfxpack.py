#!/usr/bin/env python3
"""Packs the sounds listed in sounds.txt into sfx.bin for XbCraft.

Usage: python sfxpack.py output\\sfx.bin
Needs: pip install numpy, and ffmpeg on the path.

Each sound becomes 22050 Hz, 16-bit, mono PCM, with silence trimmed from both
ends, a length limit, a short fade-out, and an even loudness.  Names must be
in the same order as the SND_* list in src/XBCraft/sound.h.

File: "XSFX", version, rate, count, then per sound: offset, bytes.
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


def main(out):
    sounds = []
    for line in open(os.path.join(HERE, "sounds.txt")):
        line = line.split("#")[0].split()
        if not line:
            continue
        name, src, limit, level = line[:4]
        fade = float(line[4]) if len(line) > 4 else 0.0
        s = shape(load(os.path.join(HERE, "src", src + ".mp3")), float(limit), float(level), fade)
        sounds.append((name, s.tobytes()))
        if "-v" in sys.argv:
            print("%-16s %5.2f s" % (name, len(s) / RATE))
    at = 16 + 8 * len(sounds)
    table, data = b"", b""
    for _, s in sounds:
        table += struct.pack("<II", at + len(data), len(s))
        data += s + b"\0" * (-len(s) % 16)
    with open(out, "wb") as f:
        f.write(struct.pack("<4sIII", b"XSFX", 1, RATE, len(sounds)) + table + data)
    print("%d sounds, %d KB" % (len(sounds), (at + len(data)) // 1024))


if __name__ == "__main__":
    main(sys.argv[1])
