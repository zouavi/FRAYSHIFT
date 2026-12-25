"""RIXE - original tileable textures of the Depot railway hall, computed from noise: no photo, scan or third-party source.

    blender -b --factory-startup --python Tools/rixe_hall_textures.py -- <output folder>      (only numpy is used)

Each surface gives three images: _C base colour (sRGB), _N normal (DirectX green), _M masks
(R occlusion, G roughness, B auxiliary: paint chips on metal, height on floor slabs). T_Hall_Sky holds the cloud cover
(R) and its light (G), T_Hall_Macro two broad world-space noises.
"""
import os
import struct
import sys
import zlib

import numpy as np


def rng(seed):
    return np.random.default_rng(seed)


def noise(n, beta, seed, stretch=(1.0, 1.0), low=1.0):
    """Periodic fractal noise in 0..1 with spectrum 1/f^beta; stretch > 1 lengthens the grain on that axis (y, x)."""
    fy = np.fft.fftfreq(n)[:, None] * n * stretch[0]
    fx = np.fft.fftfreq(n)[None, :] * n * stretch[1]
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = np.where(f < low, 0.0, f ** (-beta / 2.0))
    amp[0, 0] = 0.0
    out = np.fft.ifft2(np.fft.fft2(rng(seed).standard_normal((n, n))) * amp).real
    lo, hi = np.percentile(out, (0.5, 99.5))
    return np.clip((out - lo) / (hi - lo), 0, 1)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    t = t[..., None] if np.ndim(t) == 2 else t
    return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t


def blur(h, sigma):
    n = h.shape[0]
    f = np.fft.fftfreq(n)
    g = np.exp(-2 * (np.pi * sigma) ** 2 * (f[:, None] ** 2 + f[None, :] ** 2))
    return np.fft.ifft2(np.fft.fft2(h) * g).real


def normal(h, strength):
    """Height (0..1, pixels of relief = strength) to a tangent-space normal, green pointing down as Unreal expects."""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    v = np.stack([-dx, -dy, np.ones_like(h)], -1)
    return (v / np.linalg.norm(v, axis=-1, keepdims=True)) * 0.5 + 0.5


def occlusion(h, sigma=6, k=2.2):
    return np.clip(1 - k * np.clip(blur(h, sigma) - h, 0, 1), 0.15, 1)


def png(path, img):
    a = np.clip(np.asarray(img) * 255 + 0.5, 0, 255).astype(np.uint8)
    h, w = a.shape[:2]
    raw = np.concatenate([np.full((h, 1), 1, np.uint8),
                          (a.reshape(h, w * 3).astype(np.int16) - np.pad(a, ((0, 0), (1, 0), (0, 0)))[:, :w].reshape(h, w * 3)).astype(np.uint8)], 1)
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw.tobytes(), 9)) + chunk(b"IEND", b""))


def save(folder, name, colour, height, relief, rough, aux, ao=None):
    ao = occlusion(height) if ao is None else ao
    png("%s/T_Hall_%s_C.png" % (folder, name), np.clip(colour, 0, 1))
    png("%s/T_Hall_%s_N.png" % (folder, name), normal(height, relief))
    png("%s/T_Hall_%s_M.png" % (folder, name), np.stack([ao, np.clip(rough, 0.03, 1), np.clip(aux, 0, 1)], -1))


def blocks(n, cols, rows, joint, wobble, seed, offset=0.5):
    """Running-bond layout: distance to the nearest joint (pixels, warped), block id."""
    y, x = np.mgrid[0:n, 0:n].astype(float)
    x = (x + (noise(n, 2.4, seed) - 0.5) * wobble) % n
    y = (y + (noise(n, 2.4, seed + 1) - 0.5) * wobble) % n
    h, w = n / rows, n / cols
    r = np.floor(y / h).astype(int) % rows
    xs = (x + (r % 2) * w * offset) % n
    c = np.floor(xs / w).astype(int) % cols
    d = np.minimum(np.minimum(xs % w, w - xs % w), np.minimum(y % h, h - y % h)) - joint / 2
    return d, r * cols + c


def brick(folder, n=1024):  # 2 x 2 m: 8 x 24 bricks
    d, i = blocks(n, 8, 24, 5.5, 5.0, 11)
    per = rng(12).random((8 * 24, 4))
    fine, mid, broad = noise(n, 1.2, 13), noise(n, 2.0, 14), noise(n, 2.6, 15)
    face = smooth(-0.5, 3.0, d - (mid < 0.16) * 2.5)
    tone = per[i, 0]
    c = mix((0.60, 0.29, 0.215), (0.44, 0.195, 0.155), tone)
    c = mix(c, (0.70, 0.40, 0.29), smooth(0.80, 0.95, per[i, 1]) * 0.8)
    c = mix(c, (0.27, 0.16, 0.15), smooth(0.86, 0.96, per[i, 2]) * 0.85)
    c = c * (0.80 + 0.40 * fine[..., None]) * (0.86 + 0.26 * broad[..., None])
    c = mix(c, (0.62, 0.55, 0.48), smooth(0.80, 0.97, mid) * 0.35)                     # lime bloom
    mortar = np.array((0.50, 0.455, 0.40)) * (0.66 + 0.45 * fine[..., None]) * (0.82 + 0.3 * broad[..., None])
    c = mix(mortar, c, face)
    h = face * (0.72 + 0.14 * per[i, 3]) + 0.13 * mid + 0.10 * fine
    h -= smooth(0.90, 0.97, fine) * face * 0.22
    save(folder, "Brick", c, blur(h, 0.7), 7.0, 0.80 + 0.14 * fine - 0.12 * tone * face, broad)


def slabs(folder, n=2048):  # 4 x 4 m: 2 x 4 slabs of 2 x 1 m
    d, i = blocks(n, 2, 4, 6.0, 5.0, 21)
    per = rng(22).random((8, 3))
    fine, mid, broad, cloud = noise(n, 0.9, 23), noise(n, 1.8, 24), noise(n, 2.6, 25), noise(n, 3.2, 26)
    veins = np.abs(noise(n, 2.9, 27) - 0.5)
    crack = (1 - smooth(0.0, 0.004, veins)) * smooth(0.60, 0.75, noise(n, 3.0, 28))
    face = smooth(-1.0, 6.0, d - (mid < 0.2) * 5)
    c = mix((0.415, 0.39, 0.355), (0.335, 0.32, 0.30), per[i, 0])
    c = c * (0.80 + 0.40 * mid[..., None]) * (0.80 + 0.38 * broad[..., None]) * (0.90 + 0.20 * fine[..., None])
    c = mix(c, (0.15, 0.14, 0.13), smooth(0.58, 0.90, cloud) * 0.50)                   # oil and traffic stains
    c = mix(c, (0.56, 0.53, 0.48), smooth(0.80, 0.98, mid) * 0.35)                     # worn pale spots
    c = mix((0.10, 0.093, 0.085), c, np.minimum(face, 1 - 0.75 * crack))
    pits = smooth(0.90, 0.98, noise(n, 0.7, 29))
    h = face * (0.62 + 0.12 * per[i, 1]) + 0.22 * broad + 0.12 * mid + 0.05 * fine - 0.14 * pits * face - 0.25 * crack
    rough = 0.60 + 0.22 * fine - 0.20 * smooth(0.35, 0.85, cloud) + 0.1 * (1 - face)
    lo, hi = np.percentile(h, (1, 99))
    save(folder, "Slabs", c, blur(h, 0.7), 9.0, rough, (h - lo) / (hi - lo))


def stone(folder, n=1024):  # 2 x 2 m of dressed limestone, joints come from the models
    fine, mid, broad = noise(n, 0.8, 31), noise(n, 1.7, 32), noise(n, 2.7, 33)
    tool = noise(n, 1.0, 34, (1.0, 5.0))
    pits = smooth(0.86, 0.97, noise(n, 1.1, 35))
    c = mix((0.66, 0.61, 0.53), (0.52, 0.48, 0.42), broad) * (0.82 + 0.34 * mid[..., None]) * (0.93 + 0.14 * fine[..., None])
    c = mix(c, (0.30, 0.275, 0.24), smooth(0.62, 0.95, mid * 0.6 + broad * 0.4) * 0.45)
    c = mix(c, (0.26, 0.235, 0.205), pits * 0.6)
    h = 0.5 * mid + 0.22 * fine + 0.2 * tool - 0.45 * pits
    save(folder, "Stone", c, blur(h, 0.8), 6.0, 0.78 + 0.18 * fine, broad)


def metal(folder, n=1024):  # 2 x 2 m of brushed-on paint; the blue mask marks chips down to rust
    fine, mid, broad = noise(n, 0.8, 41), noise(n, 1.9, 42), noise(n, 2.7, 43)
    streak = noise(n, 1.8, 44, (1.0, 0.14))
    chips = smooth(0.74, 0.80, mid * 0.55 + broad * 0.33 + fine * 0.18)
    shade = (0.80 + 0.22 * broad) * (0.94 + 0.10 * fine) * (1 - 0.30 * smooth(0.62, 0.98, streak))
    c = np.repeat(shade[..., None], 3, -1) * (1.0, 0.985, 0.955)
    h = 0.25 * broad + 0.07 * fine + 0.10 * noise(n, 1.5, 45) + 0.55 * (1 - chips)
    save(folder, "Metal", c, blur(h, 0.7), 4.0, 0.40 + 0.18 * fine + 0.16 * streak, chips,
         np.clip(1 - 0.35 * smooth(0.6, 1, streak), 0, 1))


def wood(folder, n=1024):  # 1.5 x 1.5 m: 10 boards along V
    y, x = np.mgrid[0:n, 0:n].astype(float)
    w = n / 10
    b = (x // w).astype(int) % 10
    d = np.minimum(x % w, w - x % w) - 1.8
    per = rng(52).random((10, 3))
    grain = noise(n, 1.5, 53, (1.0, 0.07))
    grain = grain[(y + per[b, 0] * n).astype(int) % n, x.astype(int)]
    lines = 0.5 + 0.5 * np.sin(grain * 34 + noise(n, 2.5, 54) * 10)
    fine, broad = noise(n, 0.9, 55), noise(n, 2.5, 56)
    end = np.abs((y + per[b, 1] * n) % n - n / 2)                                       # one butt joint per board
    face = np.minimum(smooth(-0.5, 2.5, d), smooth(0.8, 2.8, end))
    c = mix((0.50, 0.32, 0.19), (0.34, 0.20, 0.115), per[b, 2]) * (0.72 + 0.34 * grain + 0.14 * lines)[..., None]
    c = c * (0.82 + 0.30 * broad[..., None]) * (0.95 + 0.1 * fine[..., None])
    c = mix((0.055, 0.037, 0.026), c, face)
    h = face * 0.75 + 0.16 * grain + 0.07 * lines
    save(folder, "Wood", c, blur(h, 0.6), 6.0, 0.62 + 0.22 * fine + 0.08 * lines, broad)


def glass(folder, n=512):  # 2 x 2 m of old, unevenly washed panes
    fine, broad = noise(n, 1.2, 61), noise(n, 2.4, 62)
    run = noise(n, 1.6, 63, (1.0, 0.12))
    dirt = np.clip(0.45 * broad + 0.45 * run + 0.10 * fine, 0, 1)
    c = mix((0.42, 0.50, 0.48), (0.66, 0.64, 0.54), dirt)
    save(folder, "Glass", c, blur(noise(n, 3.4, 64, low=2), 2), 5.0, 0.06 + 0.34 * smooth(0.45, 0.9, dirt), dirt,
         np.ones((n, n)))


def sky(folder, n=1024):
    """Cumulus cover seen from below: R = cover, G = light on the cloud."""
    base = noise(n, 3.1, 71, low=3)
    puff = noise(n, 2.2, 72, low=8)
    d = base * 0.74 + puff * 0.26
    cover = smooth(0.555, 0.70, d)
    toward = np.roll(np.roll(blur(d, 5), 9, 0), 9, 1)
    light = np.clip(0.74 + 2.6 * (d - toward) - 0.5 * smooth(0.64, 0.95, d), 0, 1)
    wisps = smooth(0.6, 1.0, noise(n, 2.2, 73, (1.0, 0.35), low=2)) * 0.22
    png(folder + "/T_Hall_Sky.png", np.stack([np.maximum(cover, wisps), light, cover], -1))
    png(folder + "/T_Hall_Macro.png", np.stack([noise(512, 2.6, 74, low=2), noise(512, 3.0, 75, low=3), noise(512, 1.6, 76)], -1))


if __name__ == "__main__":
    out = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    os.makedirs(out, exist_ok=True)
    for make in (brick, slabs, stone, metal, wood, glass, sky):
        make(out)
        print("HALL texture", make.__name__)
