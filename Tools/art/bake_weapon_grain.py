"""Tileable 512 px surface grain of the weapons (M_RixeWeapon), made from seeded noise; no source picture.

    blender --background --factory-startup --python Tools/art/bake_weapon_grain.py -- <T_RixeWeaponGrain.png>

R, G = normal x, y of a fine cast / stippled finish; B = roughness and colour variation (soft clouds and hairlines).
"""
import sys

import bpy
import numpy as np

SIZE = 512
rng = np.random.default_rng(5802)
fy = np.fft.fftfreq(SIZE)[:, None] * SIZE
fx = np.fft.fftfreq(SIZE)[None, :] * SIZE


def band(low, high, stretch=1.0):
    """Periodic noise whose wavelengths lie between two frequencies (cycles per tile)."""
    f = np.sqrt((fx * stretch) ** 2 + fy ** 2)
    keep = np.exp(-((np.log(np.maximum(f, 0.5)) - np.log(np.sqrt(low * high))) / np.log(high / low)) ** 2 * 2)
    keep[0, 0] = 0
    n = np.real(np.fft.ifft2(np.fft.fft2(rng.standard_normal((SIZE, SIZE))) * keep))
    return n / n.std()


height = band(45, 110) * 0.8 + band(12, 30) * 0.35
dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * 0.22
dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * 0.22
length = np.sqrt(dx ** 2 + dy ** 2 + 1)
tone = band(2, 6) * 0.11 + band(20, 60, 9.0) * 0.05 + band(60, 140) * 0.04
out = np.ones((SIZE, SIZE, 4), np.float32)
out[..., 0] = 0.5 - 0.5 * dx / length
out[..., 1] = 0.5 - 0.5 * dy / length
out[..., 2] = np.clip(0.5 + tone, 0, 1)
image = bpy.data.images.new('grain', SIZE, SIZE, alpha=False)
image.colorspace_settings.name = 'Non-Color'
image.pixels.foreach_set(out.ravel())
image.filepath_raw = sys.argv[sys.argv.index('--') + 1]
image.file_format = 'PNG'
image.save()
