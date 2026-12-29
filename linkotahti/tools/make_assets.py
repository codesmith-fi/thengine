#!/usr/bin/env python3
"""Generates Linkotähti's sprites, sounds and music. All of it is original."""
import struct, wave, zlib, pathlib
import numpy as np

ROOT = pathlib.Path(__file__).resolve().parent.parent / "assets"
RATE = 22050
rng = np.random.default_rng(7)


def png(name, alpha, shade=None):
    """White sprite (tinted at run time); alpha 0..1, optional brightness."""
    h, w = alpha.shape
    rgb = np.ones((h, w)) if shade is None else shade
    px = np.stack([rgb, rgb, rgb, alpha], axis=-1)
    px = (np.clip(px, 0, 1) * 255 + 0.5).astype(np.uint8)
    raw = b"".join(b"\x00" + px[y].tobytes() for y in range(h))
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))
    (ROOT / "images" / name).write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


# 128x128 coordinates in -1..1
ys, xs = np.mgrid[0:128, 0:128]
x = (xs - 63.5) / 64.0
y = (ys - 63.5) / 64.0
r = np.hypot(x, y)


def solid(dist, glow=0.45, width=0.16):
    """Signed distance (negative inside) to a shape with a soft halo."""
    body = np.clip(0.5 - dist * 48, 0, 1)
    halo = glow * np.exp(-np.maximum(dist, 0) / width)
    edge = np.clip((0.999 - np.maximum(np.abs(x), np.abs(y))) * 12, 0, 1)
    return np.maximum(body, halo * edge)


def polygon(points):
    d = np.full(x.shape, -9.0)
    for i, (ax, ay) in enumerate(points):
        bx, by = points[(i + 1) % len(points)]
        nx, ny = by - ay, ax - bx
        n = np.hypot(nx, ny)
        d = np.maximum(d, ((x - ax) * nx + (y - ay) * ny) / n)
    return d


# Ship and dasher point along +x.
png("ship.png", solid(polygon([(0.62, 0), (-0.46, 0.44), (-0.46, -0.44)])))
png("dasher.png", solid(polygon([(0.66, 0), (-0.20, 0.34), (-0.58, 0), (-0.20, -0.34)])))
png("drifter.png", solid(np.abs(x) + np.abs(y) - 0.60))
hexagon = polygon([(0.62 * np.cos(a), 0.62 * np.sin(a)) for a in np.arange(6) * np.pi / 3])
png("shell.png", solid(hexagon), shade=np.where(np.abs(r - 0.34) < 0.07, 0.35, 1.0))
png("orb.png", solid(r - 0.52, glow=0.6, width=0.2), shade=np.clip(1.15 - r * 0.5, 0, 1))
png("dot.png", solid(r - 0.30, glow=0.55, width=0.22))
png("ring.png", solid(np.abs(r - 0.74) - 0.035, glow=0.5, width=0.07))
png("glow.png", np.clip(1 - r, 0, 1) ** 2)


def wav(name, samples):
    data = (np.clip(samples, -1, 1) * 32000).astype("<i2")
    with wave.open(str(ROOT / "audio" / name), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data.tobytes())


def t(sec):
    return np.arange(int(sec * RATE)) / RATE


def sweep(f0, f1, sec, decay, shape=np.sin):
    tt = t(sec)
    freq = f0 * (f1 / f0) ** (tt / sec)
    return shape(2 * np.pi * np.cumsum(freq) / RATE) * np.exp(-tt * decay) * np.minimum(tt * 400, 1)


def noise(sec, decay, smooth=1):
    n = rng.uniform(-1, 1, len(t(sec)))
    n = np.convolve(n, np.ones(smooth) / smooth, mode="same")
    return n * np.exp(-t(sec) * decay)


def square(p):
    return np.sign(np.sin(p)) * 0.6


wav("kill.wav", 0.5 * sweep(520, 90, 0.22, 14, square) + 0.7 * noise(0.22, 18, 4))
wav("clank.wav", 0.4 * sweep(900, 700, 0.12, 30, square) + 0.3 * sweep(1370, 1200, 0.12, 30))
wav("hurt.wav", 0.6 * sweep(300, 50, 0.5, 6, square) + 0.8 * noise(0.5, 8, 10))
wav("fling.wav", 1.6 * noise(0.25, 10, 14) + 0.25 * sweep(180, 520, 0.25, 9))
wav("dash.wav", 0.35 * sweep(200, 900, 0.18, 10))
wav("wave.wav", np.concatenate([0.4 * sweep(f, f, 0.11, 9) for f in (440, 587, 880)]))
wav("over.wav", np.concatenate([0.45 * sweep(f, f * 0.97, 0.28, 4, square) for f in (392, 311, 233, 155)]))

# Music: 8 bars at 120 bpm in A minor, loops seamlessly.
BEAT = 0.5
song = np.zeros(int(32 * BEAT * RATE))


def put(at, sound, gain):
    i = int(at * RATE)
    n = min(len(sound), len(song) - i)
    song[i:i + n] += sound[:n] * gain


def hz(midi):
    return 440 * 2 ** ((midi - 69) / 12)


chords = [(45, (57, 60, 64)), (41, (53, 57, 60)), (48, (55, 60, 64)), (43, (55, 59, 62))] * 2
for bar, (bass, notes) in enumerate(chords):
    start = bar * 4 * BEAT
    for i in range(8):
        put(start + i * BEAT / 2, sweep(hz(bass - 12 + (12 if i % 2 else 0)), hz(bass - 12 + (12 if i % 2 else 0)), 0.22, 9, square), 0.20)
    for i in range(16):
        note = notes[(i + bar) % 3] + (12 if i % 4 == 3 else 0) + (12 if bar >= 4 else 0)
        put(start + i * BEAT / 4, sweep(hz(note), hz(note), 0.2, 16), 0.11)
    for beat in range(4):
        put(start + beat * BEAT, sweep(130, 45, 0.16, 20), 0.55)
        put(start + beat * BEAT + BEAT / 2, noise(0.05, 70), 0.13)
        if beat % 2:
            put(start + beat * BEAT, noise(0.14, 24, 3), 0.28)
wav("music.wav", song * 0.8)
