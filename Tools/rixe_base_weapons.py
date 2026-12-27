"""RIXE - every weapon, the separate iron sights and the attachments, modelled in detail for each preset (spec 71).

    blender --background --factory-startup --python Tools/rixe_base_weapons.py -- <output folder> [--preview] [ids...]

Writes SM_<id>_LOD0.fbx (Ultra), LOD1 (High, Very high), LOD2 (Balanced), LOD3 (Performance) and LOD4
(Ultra performance) for each id, optional previews, and meta.json. The ten series 1 models of rixe_blender_weapons.py go through the same kit. Tools/rixe_import_base_weapons.py puts them in the existing SM_Wpn_* / SM_Att_* assets.

The grip, muzzle, sight line, rail height, magazine base and fore-end of each weapon keep the positions of the first
models (Tools/rixe_weapons.py, Tools/weapons_meta.json): hands, aiming view and attachments need no change.
Original RIXE designs; no model, texture or drawing of a real or third-party weapon was used.
"""
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rixe_gunkit as gk  # noqa: E402
import rixe_blender_weapons as rb  # noqa: E402
from rixe_gunkit import A, B, D, G, LEFT, RIGHT, stadium  # noqa: E402


# ------------------------------------------------------------ shared blocks --
def arc(y, z, ye, ze, bow, n, t0=0.0, t1=0.0):
    """Magazine path from (y, z) to (ye, ze), bowed forward, tilt from t0 to t1."""
    out = []
    for i in range(n):
        t = i / (n - 1)
        out.append((y + (ye - y) * t + bow * math.sin(math.pi * t) * -1, z + (ze - z) * t, t0 + (t1 - t0) * t))
    return out


def ejection(g, rec, w, y, z, length=6.6, height=1.9):
    """Port, bolt carrier with its extractor and hinged cover on the right side."""
    g.cuts(rec, [('side', stadium(y, z, length, height, 3), -w - 2, -w + 1.3)])
    g.lathe([(y - length / 2 + 0.3, 1.0), (y + length * 0.2, 1.0), (y + length * 0.2 + 0.1, 0.8), (y + length / 2 - 0.2, 0.8)], D, -w + 1.15, z, 'Bolt', 0.04)
    g.box((-w - 0.06, y, z - height / 2 - 0.45), (0.22, length - 0.4, 0.75), D, 0.05, 'Cover')
    g.sweep([(y - length / 2 + 0.1, z - height / 2 - 0.05), (y + length / 2 - 0.1, z - height / 2 - 0.05)], w + 0.12, 0.2, D, 'Cover', 0.0) if g.hd else None


def controls(g, w, y_sel=0.6, z_sel=4.6, y_rel=7.2, z_rel=4.2):
    """Selector, bolt catch, magazine release, take-down pins (left side of the gun, the one the player sees)."""
    for s in (LEFT, RIGHT):
        g.pin(s * w, y_sel, z_sel, 0.62, D, 0.22, s, False)
        g.profile([(y_sel - 0.3, z_sel - 0.32), (y_sel + 2.1, z_sel - 0.2), (y_sel + 2.2, z_sel + 0.2), (y_sel - 0.3, z_sel + 0.32)],
                  *sorted((s * (w + 0.16), s * (w + 0.42))), D, 0.06, 'Selector')
        g.pin(s * w, -4.2, 7.9, 0.42, D, 0.12, s, True)
        g.pin(s * w, 17.6, 6.9, 0.42, D, 0.12, s, True)
    g.box((LEFT * (w + 0.12), y_rel, z_rel + 2.2), (0.4, 0.9, 2.0), D, 0.12, 'BoltCatch')
    g.box((LEFT * (w + 0.22), y_rel, z_rel + 3.2), (0.5, 1.4, 0.8), D, 0.14, 'BoltCatch')
    g.pin(RIGHT * w, y_rel, z_rel, 0.55, D, 0.3, RIGHT, False)


def stock_tube(g, y0, y1, z=10.2, r=1.25):
    g.lathe([(y1, r), (y0 - 1.2, r), (y0 - 1.2, r * 1.28), (y0 - 0.5, r * 1.28), (y0 - 0.5, r * 1.12), (y0, r * 1.12)], D, 0, z, 'StockTube', 0.06)


def buttpad(g, y, z0, z1, hw):
    secs = [(y + 0.5, hw), (y - 0.5, hw + 0.1), (y - 0.95, hw - 0.1)]
    n = 7 if g.hd else 4
    ob = g.profile([(y + 0.6, z0 + 0.2), (y + 0.6, z1), (y - 0.2, z1 + 0.15), (y - 0.75, z1 - 1.0), (y - 0.95, (z0 + z1) / 2), (y - 0.7, z0 + 0.7), (y - 0.1, z0)],
                   -hw, hw, D, 0.22, 'Pad')
    step = (z1 - z0 - 2.4) / n
    g.cuts(ob, [('box', (0, y - 0.95, z0 + 1.4 + (i + 0.5) * step), (hw * 1.5, 0.5, step * 0.42)) for i in range(n)])
    return secs


def flash_hider(g, y0, y1, r=1.15, z=9.9, slots=3, bore=0.45):
    """Muzzle device with cut ports, ending at y1."""
    ob = g.lathe([(y0, r * 0.86), (y0 + 0.5, r * 0.86), (y0 + 0.55, r), (y0 + 0.9, r), (y0 + 1.0, r * 0.9), (y0 + 1.15, r),
                  (y1 - 0.25, r), (y1, r * 0.86)], D, 0, z, 'Muzzle', 0.05, None, bore, (y1 - y0) * 0.8)
    shapes = []
    a0, a1 = y0 + 1.5, y1 - 0.6
    for i in range(slots):
        y = a0 + (a1 - a0) * (i + 0.5) / slots
        w = (a1 - a0) / slots * 0.55
        shapes += [('box', (0, y, z + r * 0.25), (r * 3, w, r * 0.62))]
    g.cuts(ob, shapes)
    g.cuts(ob, [('box', (0, (a0 + a1) / 2, z + r), (r * 0.35, (a1 - a0) * 0.9, r * 1.1))]) if g.hd else None


def sling(g, y, z, side=LEFT, x=2.2):
    g.pin(side * x, y, z, 0.55, D, 0.18, side, False)
    g.pin(side * (x + 0.02), y, z, 0.28, D, 0.24, side, True)


# ------------------------------------------------------------------ weapons --
def ar(g):
    # lower receiver and magazine well
    low = g.profile([(-6, 4.4), (-4.6, 2.7), (7.0, 2.7), (7.5, 1.6), (7.5, -2.0), (15.9, -2.3), (16.3, 1.6), (17.2, 2.9), (21.8, 3.4), (21.8, 9.2), (-6, 9.2)],
                    -2.05, 2.05, B, 0.26, 'Lower')
    g.cuts(low, g.both([(8.4, -0.9), (14.9, -1.1), (15.2, 1.4), (14.4, 2.4), (9.2, 2.4), (8.4, 1.5)], 2.05, 0.22)
           + g.both([(-4.6, 5.4), (5.2, 5.4), (5.2, 8.1), (-3.4, 8.1)], 2.05, 0.12))
    g.loft([(11.7, -1.5, 2.2, 4.25, -2, 7), (11.75, -2.7, 2.35, 4.45, -2, 7)], D, 'Lower', 0.1)
    # upper receiver
    up = g.profile([(-6, 9.35), (22, 9.35), (22, 13.0), (20.4, 15.2), (-3.2, 15.2), (-6, 12.9)], -2.5, 2.5, B, 0.55, 'Upper')
    g.cuts(up, g.both([(-1.5, 10.2), (19.5, 10.2), (20.4, 11.2), (19.5, 12.2), (-1.5, 12.2)], 2.5, 0.14)[:1]
           + [('box', (0, y, 15.3), (9, 0.35, 0.5)) for y in (4.0, 14.5)])
    ejection(g, up, 2.5, 10.4, 11.6)
    g.lathe([(-4.6, 0.75), (-3.0, 0.75), (-2.9, 0.95), (-2.2, 0.95), (1.4, 0.55)], D, -2.55, 11.4, 'Assist', 0.06)
    controls(g, 2.05)
    g.wedge_strip(-0.6, 18.6, 11.2, 0.5, 2.42)
    # charging handle
    g.box((0, -5.6, 14.4), (1.7, 3.2, 0.7), D, 0.12, 'ChargingHandle')
    g.top([(-2.3, -7.2), (2.3, -7.2), (2.5, -6.3), (0.9, -5.6), (-0.9, -5.6), (-2.5, -6.3)], 14.05, 14.8, D, 0.12, 'ChargingHandle')
    # handguard: eight-sided, vented, hollow enough to show the barrel and gas tube
    hg = g.octo(22.15, 42, 2.65, 3.6, 13.5, 1.5, B, 0.16, 'Handguard', 4.5, 13.2, 2.45)
    g.cuts(hg, g.vents(25.2, 39.0, 4, 8.6, 3.4, 1.35) + g.vents(27.5, 36.8, 3, 11.4, 3.0, 0.9)
           + [('box', (0, y, 4.0), (1.0, 3.0, 1.6)) for y in (25.5, 38.5)])
    g.cuts(hg, [('cyl', (0, 32, 9.4), 1.9, 30, 'y')])
    g.lathe([(22, 2.9), (22.2, 3.05), (23.2, 3.05), (23.4, 2.9)], D, 0, 8.9, 'Nut', 0.06, 8)
    for s in (LEFT, RIGHT):
        for y in (24.0, 40.8):
            g.pin(s * 2.55, y, 6.3, 0.36, D, 0.14, s)
        g.wedge_strip(24.6, 40.0, 6.1, 0.42, 2.46) if s == LEFT else None
    g.lathe([(20, 1.05), (41.5, 1.0), (41.5, 1.5), (43.6, 1.5), (43.7, 0.95), (47.4, 0.9)], D, 0, 9.9, 'Barrel', 0.05)
    g.lathe([(20, 0.35), (42, 0.35)], D, 0, 12.1, 'GasTube', 0.0, 12)
    g.box((0, 42.6, 11.6), (1.3, 1.9, 1.6), D, 0.2, 'GasBlock')
    flash_hider(g, 46.6, 51.5, 1.3)
    g.picatinny(-2, 20, 16.9, 2.1, base=14.9)
    g.picatinny(23.4, 41.4, 14.1, 2.0, base=13.0)
    # stock on its tube
    stock_tube(g, -6, -22)
    st = g.profile([(-11.5, 12.2), (-27, 12.6), (-27, 2.6), (-24.6, 2.4), (-21.5, 4.8), (-15.0, 7.4), (-11.5, 8.3)], -1.95, 1.95, B, 0.5, 'Stock')
    g.cuts(st, [('side', [(-16.5, 8.2), (-24.6, 8.2), (-24.6, 4.6), (-22.2, 6.3)], -5, 5)] + g.both(stadium(-18.5, 10.6, 9, 1.2), 1.95, 0.18))
    g.loft([(-12.6, 12.6, 1.55, 0.5, 90, 4), (-18.5, 13.2, 1.7, 0.6, 90, 4), (-25.6, 13.0, 1.6, 0.5, 90, 4)], B, 'Cheek', 0.06)
    buttpad(g, -27.0, 2.4, 12.4, 2.0)
    g.box((0, -14.4, 7.4), (1.1, 2.6, 0.8), D, 0.15, 'StockLever')
    sling(g, -13.0, 10.2, LEFT, 1.95)
    g.pistol_grip(-4.0, 3.0)
    g.trigger(2.2)
    g.magazine(arc(11.7, 1.8, 12.5, -15.2, -0.9, (5, 9, 12, 16)[g.level], -3, 8), 1.65, 3.0, D, 5)
    g.text('FRAYSHIFT', 11.8, 0.7, 1.15, 1.84)
    g.text('AR-01  5.8', 1.0, 7.4, 0.75, 1.94)


def irons(g, rear_y, front_y, line, base_rear, base_front):
    """Protected aperture and post; line = height of the aiming line. Openings are not smaller than the first models'."""
    rb_, fb = base_rear - 0.3, base_front - 0.3
    g.profile([(rear_y - 1.2, rb_), (rear_y + 1.2, rb_), (rear_y + 0.8, line - 1.1), (rear_y - 0.8, line - 1.1)], -1.15, 1.15, D, 0.14, 'Sights')
    seg = (12, 20, 28, 40)[g.level]
    ring = []
    for y, r in ((rear_y - 0.3, 0.78), (rear_y + 0.3, 0.78), (rear_y + 0.3, 0.5), (rear_y - 0.3, 0.5)):
        ring.append([(r * math.cos(2 * math.pi * k / seg), y, line + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)])
    g.rings(ring, D, 0.03, 'Sights', False, True)
    for s in (1, -1):
        g.profile([(rear_y - 0.8, line - 1.4), (rear_y + 0.8, line - 1.4), (rear_y + 0.55, line + 1.1), (rear_y - 0.35, line + 1.1)],
                  *sorted((s * 0.98, s * 1.3)), D, 0.08, 'Sights')
        g.pin(s * 1.15, rear_y, (rb_ + line - 1.2) / 2, 0.42, D, 0.3, s, g.hd)
        g.profile([(front_y - 0.9, line - 2.4), (front_y + 0.9, line - 2.4), (front_y + 0.5, line + 0.7), (front_y - 0.3, line + 0.7)],
                  *sorted((s * 1.0, s * 1.32)), D, 0.08, 'Sights')
    web = g.profile([(front_y - 1.5, fb), (front_y + 1.3, fb), (front_y + 0.8, line - 1.9), (front_y - 0.8, line - 1.9)], -1.05, 1.05, D, 0.14, 'Sights')
    if line - base_front > 7:       # tall post of the LMG: lightened
        g.cuts(web, [('side', stadium(front_y, (fb + line - 1.9) / 2, 1.1, 1.0), -5, 5)])
    g.box((0, front_y, line - 1.0), (0.3, 0.34, 2.0), D, 0.03, 'Sights')
    g.box((0, front_y - 0.19, line - 0.2), (0.2, 0.06, 0.2), A, 0.0, 'Sights')


def ar_irons(g):
    irons(g, 1.5, 40, 19.0, 16.9, 14.1)


def smg(g):
    rec = g.profile([(-4, 4.2), (-2.8, 3.0), (7.6, 3.0), (8.2, 0.2), (15.2, 0.2), (15.8, 3.0), (20, 3.4), (20, 12.6), (16.5, 14.3), (-1.2, 14.3), (-4, 12)],
                    -2.2, 2.2, B, 0.45, 'Receiver')
    g.cuts(rec, g.both([(-2.4, 9.9), (18.4, 9.9), (18.4, 10.15), (-2.4, 10.15)], 2.2, 0.12)
           + g.both([(8.9, 0.9), (14.5, 0.9), (14.9, 3.4), (8.6, 3.4)], 2.2, 0.18)
           + g.both(stadium(1.0, 8.2, 5.5, 1.5), 2.2, 0.14))
    ejection(g, rec, 2.2, 8.4, 12.0, 5.4, 1.7)
    controls(g, 2.2, 0.4, 4.9, 6.6, 3.8)
    g.wedge_strip(0.5, 17.5, 11.5, 0.45, 2.2)
    # reciprocating handle on the left
    g.cuts(rec, [('side', stadium(13.0, 13.2, 6.0, 0.5), 1.2, 4)])
    g.lathe([(15.2, 0.42), (16.4, 0.42)], D, 2.9, 13.1, 'ChargingHandle', 0.08)
    g.box((2.35, 15.8, 13.1), (1.1, 0.7, 0.45), D, 0.08, 'ChargingHandle')
    # tubular shroud: a hollow sleeve with three rows of vents
    sl = g.lathe([(20.0, 2.45), (20.4, 2.6), (21.4, 2.6), (21.6, 2.25), (44.6, 2.2), (45.0, 2.4), (46.0, 2.4), (46.2, 2.2)], B, 0, 9.9, 'Shroud', 0.08)
    holes = []
    for k in range(7):
        y = 24.2 + k * 2.9
        holes.append(('side', stadium(y, 9.9, 1.9, 1.1, 5), -9, 9))
        holes.append(('cyl', (0, y + 1.45, 9.9), 0.62, 9, 'z')) if k < 6 else None
    g.cuts(sl, holes)
    g.cuts(sl, [('cyl', (0, 34, 9.9), 1.65, 30, 'y')])
    g.lathe([(19, 1.0), (46.0, 0.9), (46.6, 0.9)], D, 0, 9.9, 'Barrel', 0.03)
    for y in (22.6, 44.0):
        g.lathe([(y - 0.18, 2.34), (y + 0.18, 2.34)], A, 0, 9.9, 'Accent', 0.0)
    flash_hider(g, 46.0, 51.2, 1.45, 9.9, 4)
    # integrated fore-grip
    g.box((0, 28.5, 7.6), (2.3, 7.4, 1.4), D, 0.2, 'ForeGrip')
    g.loft([(28.5, 7.0, 1.3, 3.0, 0, 4), (28.5, 5.6, 1.35, 2.7, 0, 3.2), (28.4, 3.0, 1.45, 2.3, 0, 2.8), (28.4, 0, 1.5, 2.1, 0, 2.8),
            (28.4, -3.5, 1.42, 2.0, 0, 2.8), (28.4, -6.4, 1.5, 2.15, 0, 2.8), (28.4, -7.0, 1.35, 2.0, 0, 2.8)], B, 'ForeGrip', 0.08)
    for k in range(6 if g.hd else 4):
        z = 2.6 - k * (1.45 if g.hd else 2.2)
        g.loft([(28.4, z, 1.56, 2.34, 0, 2.8), (28.4, z - 0.5, 1.56, 2.3, 0, 2.8)], D, 'ForeGrip', 0.04)
    g.pistol_grip(-3.5, 3.2, -9.8, 1.7, 2.85)
    g.trigger(2.4, 3.1)
    g.magazine([(11.6, 2.0, 0), (11.75, -8.0, 0), (11.9, -17.0, 0)], 1.45, 2.4, D, 6)
    # folding wire stock
    g.box((0, -4.6, 8.4), (2.9, 1.6, 8.8), D, 0.25, 'Hinge')
    for z in (12.0, 5.0):
        g.lathe([(-23.6, 0.52), (-5.0, 0.52)], D, 0, z, 'Stock', 0.04, 16)
        for y in (-8.2, -20.5):
            g.lathe([(y - 0.5, 0.7), (y + 0.5, 0.7)], D, 0, z, 'Stock', 0.08, 16)
    g.pin(LEFT * 1.45, -4.6, 8.4, 0.7, D, 0.25, LEFT)
    g.box((0, -14.5, 12.65), (1.7, 8.0, 0.6), B, 0.22, 'Cheek')
    buttpad(g, -24.0, 4.0, 13.0, 1.6)
    g.picatinny(-1, 17, 16.0, 2.1, base=13.9)
    g.text('SMG-02', 12.0, 2.1, 0.95, 2.03)
    g.text('FRAYSHIFT', 1.0, 8.2, 0.72, 2.08)


def smg_irons(g):
    irons(g, 0.0, 44, 17.6, 16.0, 12.3)


def lmg(g):
    low = g.profile([(-6, 3.0), (-4.4, 1.2), (23.2, 1.2), (24, 2.2), (24, 9.4), (-6, 9.4)], -2.9, 2.9, B, 0.35, 'Lower')
    g.cuts(low, g.both([(-4, 5.2), (4.8, 5.2), (5.8, 8.2), (-4, 8.2)], 2.9, 0.16) + g.both([(18.5, 2.6), (22.6, 2.6), (22.6, 8.2), (18.5, 8.2)], 2.9, 0.2))
    up = g.profile([(-6, 9.6), (24, 9.6), (24, 13.6), (21.6, 15.4), (-3.4, 15.4), (-6, 13.0)], -3.4, 3.4, B, 0.5, 'Upper')
    ejection(g, up, 3.4, 10.5, 11.6, 7.4, 1.9)
    g.wedge_strip(-2.2, 20.6, 12.9, 0.55, 3.4)
    # feed cover with its latch, hinge and ribs
    cov = g.profile([(1.0, 15.2), (21.0, 15.2), (21.8, 16.0), (20.6, 17.1), (2.4, 17.1), (1.0, 16.2)], -2.7, 2.7, D, 0.3, 'FeedCover')
    g.cuts(cov, [('box', (x, 11.5, 17.1), (0.5, 15.0, 0.5)) for x in (-1.6, 1.6)])
    g.box((0, 0.5, 16.2), (2.4, 1.4, 0.9), D, 0.15, 'FeedCover')
    for s in (LEFT, RIGHT):
        g.pin(s * 2.7, 20.6, 16.1, 0.5, D, 0.35, s)
        g.pin(s * 2.9, -4.4, 7.0, 0.45, D, 0.14, s)
        g.pin(s * 2.9, 20.6, 5.4, 0.5, D, 0.16, s)
        g.pin(s * 2.9, 0.6, 4.4, 0.62, D, 0.22, s, False)
        g.profile([(0.3, 4.1), (2.8, 4.2), (2.9, 4.6), (0.3, 4.75)], *sorted((s * 3.05, s * 3.35)), D, 0.06, 'Selector')
    g.lathe([(13.6, 0.5), (15.4, 0.5)], D, -4.2, 13.4, 'ChargingHandle', 0.1)
    g.box((-3.6, 14.5, 13.4), (1.2, 0.8, 0.5), D, 0.08, 'ChargingHandle')
    # ammunition box
    box = g.profile([(7.2, 1.6), (17.0, 1.6), (17.2, -7.0), (16.2, -8.3), (8.0, -8.3), (7.0, -7.2)], -3.9, 3.9, D, 0.45, 'Mag')
    g.cuts(box, g.both([(8.4, -0.4), (15.8, -0.4), (15.8, -2.2), (8.4, -2.2)], 3.9, 0.22) + g.both([(8.4, -5.4), (15.8, -5.4), (15.6, -7.0), (8.6, -7.0)], 3.9, 0.22))
    g.wedge_strip(8.2, 16.0, -3.8, 0.9, 3.86, A, 'Mag')
    g.box((0, 12.1, -8.35), (6.8, 8.4, 0.5), D, 0.15, 'Mag')
    # belt rising to the feed way (left side)
    for k in range(7 if g.hd else 5):
        t = k / (6 if g.hd else 4)
        g.lathe([(8.7, 0.42), (13.2, 0.42), (14.0, 0.3), (15.0, 0.1)], D, 3.3 + 0.35 * math.sin(t * math.pi), 2.2 + t * 7.0, 'Belt', 0.03, 12)
    # heat shield and barrel
    hs = g.octo(24.1, 45.5, 2.35, 6.7, 12.6, 1.25, B, 0.16, 'Shield', 7.1, 12.3, 2.2)
    g.cuts(hs, g.vents(27.2, 42.6, 5, 9.7, 2.5, 1.3) + [('cyl', (0, 27.2 + k * 3.85, 12), 0.6, 4, 'z') for k in range(5)])
    g.cuts(hs, [('cyl', (0, 34, 9.8), 1.6, 30, 'y')])
    g.lathe([(22, 1.3), (44, 1.1), (44.5, 1.1), (44.5, 1.6), (46.6, 1.6), (46.7, 1.05), (48.4, 1.05)], D, 0, 9.9, 'Barrel', 0.05)
    flash_hider(g, 47.4, 52.2, 1.5, 9.9, 3, 0.55)
    # fore-end where the hand rests, folded bipod under it
    g.profile([(24.2, 3.4), (37.0, 4.0), (37.6, 5.0), (37.0, 6.7), (24.2, 6.7)], -2.0, 2.0, B, 0.4, 'ForeEnd')
    for k in range(6):
        g.box((0, 26.2 + k * 1.9, 3.75), (3.2, 0.6, 0.4), D, 0.08, 'ForeEnd')
    for s in (LEFT, RIGHT):
        g.lathe([(32.5, 0.42), (46.0, 0.42), (46.0, 0.58), (47.4, 0.58)], D, s * 1.75, 6.2, 'Bipod', 0.05, 16)
        g.lathe([(31.4, 0.7), (32.7, 0.7)], D, s * 1.75, 6.2, 'Bipod', 0.1, 16)
    g.box((0, 46.8, 7.0), (4.2, 1.5, 1.6), D, 0.2, 'Bipod')
    # carrying handle with the optic rail
    for y, lean in ((6.4, 0.8), (17.6, -0.8)):
        g.profile([(y - 1.1, 16.6), (y + 1.1, 16.6), (y + lean + 0.7, 21.0), (y + lean - 0.7, 21.0)], -0.85, 0.85, D, 0.2, 'Handle')
    g.picatinny(6.2, 17.8, 22.3, 2.1, 'Handle', 20.6)
    st = g.profile([(-6, 13.2), (-14, 13.6), (-27, 13.0), (-27, 2.8), (-23.5, 2.8), (-17, 5.4), (-6, 4.6)], -2.2, 2.2, B, 0.6, 'Stock')
    g.cuts(st, [('side', [(-11.0, 10.8), (-23.6, 10.6), (-23.6, 5.6), (-18.0, 7.6), (-11.0, 7.4)], -5, 5)])
    g.loft([(-8.0, 13.5, 1.9, 0.5, 90, 4), (-15, 14.3, 2.0, 0.6, 90, 4), (-25.5, 13.6, 1.9, 0.5, 90, 4)], B, 'Cheek', 0.06)
    buttpad(g, -27.2, 2.6, 13.2, 2.4)
    sling(g, -8.4, 6.0, LEFT, 2.2)
    g.pistol_grip(-4.0, 1.9, -10.0, 1.95, 3.1)
    g.trigger(2.4, 1.5, 6.4, 3.6)
    g.text('LMG-03', -0.2, 6.7, 1.1, 2.76)
    g.text('FRAYSHIFT', 12.1, -1.3, 1.1, 3.7)


def lmg_irons(g):
    irons(g, -1.0, 46, 23.4, 15.6, 12.6)


def long_stock(g, y0, y1, hw, top, bottom, riser):
    """Thumbhole marksman stock with an adjustable cheek rest and two spacers."""
    st = g.profile([(y0, top), (y1, top - 0.6), (y1, bottom), (y1 + 4, bottom + 0.3), (y0 - 8, 4.4), (y0, 4.2)], -hw, hw, B, 0.6, 'Stock')
    g.cuts(st, [('side', [(y0 - 4.4, top - 2.6), (y1 + 4.0, top - 3.0), (y1 + 3.6, bottom + 3.4), (y0 - 7.0, 6.2)], -6, 6)]
           + g.both(stadium(y1 + 5.6, top - 1.6, 7.0, 0.7), hw, 0.16))
    g.box((0, (y0 + y1) / 2 - 0.5, riser), (2 * hw - 0.6, 10.0, 1.3), D, 0.42, 'Cheek')
    for dy in (-3, 3):
        g.lathe_up(0, (y0 + y1) / 2 - 0.5 + dy, top - 1.2, riser, 0.35)
    g.box((0, y1 - 0.15, (top + bottom) / 2 - 0.2), (2 * hw + 0.1, 0.4, top - bottom - 0.8), A, 0.05, 'Pad')
    buttpad(g, y1 - 0.6, bottom, top - 0.4, hw + 0.05)


def dmr(g):
    rec = g.profile([(-6, 4.4), (-4.6, 3.0), (7.6, 3.0), (8.0, 0.4), (15.2, 0.4), (15.6, 3.0), (24, 3.5), (24, 12.2), (21.4, 14.2), (-3.4, 14.2), (-6, 12)],
                    -2.3, 2.3, B, 0.5, 'Receiver')
    g.cuts(rec, g.both([(-4.6, 9.5), (22.6, 9.5), (22.6, 9.72), (-4.6, 9.72)], 2.3, 0.12)
           + g.both([(8.8, 1.0), (14.4, 1.0), (14.7, 3.6), (8.5, 3.6)], 2.3, 0.2) + g.both(stadium(19.4, 6.6, 6.0, 1.7), 2.3, 0.16))
    ejection(g, rec, 2.3, 10.4, 11.4, 6.4, 1.8)
    controls(g, 2.3, 0.4, 5.0, 6.8, 3.8)
    g.wedge_strip(-2.0, 21.0, 11.3, 0.42, 2.3)
    hg = g.octo(24.15, 44, 2.5, 4.0, 12.8, 1.35, B, 0.16, 'Handguard', 4.6, 12.4, 2.3)
    g.cuts(hg, g.vents(27.0, 41.2, 5, 10.6, 2.2, 0.95) + g.vents(28.8, 39.4, 4, 6.5, 2.2, 0.95))
    g.cuts(hg, [('cyl', (0, 34, 9.2), 1.75, 30, 'y')])
    g.wedge_strip(26.0, 42.0, 8.5, 0.4, 2.36)
    g.picatinny(25.0, 43.0, 13.3, 2.0, base=12.3)
    prof = [(22, 1.05), (44.2, 1.0)]
    for k in range(4):
        prof += [(44.6 + k * 0.8, 1.0), (44.65 + k * 0.8, 0.84), (44.95 + k * 0.8, 0.84), (45.0 + k * 0.8, 1.0)]
    g.lathe(prof + [(48.4, 1.0)], D, 0, 9.9, 'Barrel', 0.03)
    flash_hider(g, 47.6, 52.2, 1.4, 9.9, 3)
    g.picatinny(0.5, 18.5, 15.2, 2.1, base=13.8)
    g.optic(9, 20.0, 1.6, 14, 2.4, 14.9)
    long_stock(g, -6, -26.6, 2.1, 12.8, 1.9, 13.7)
    g.magazine([(11.5, 2.0, 0), (11.5, -3.5, 0), (11.5, -8.0, 0)], 1.55, 2.45, D, 3)
    g.pistol_grip(-4.0, 3.2)
    g.trigger(2.2, 3.1)
    g.box((0, -3.8, 14.2), (2.4, 3.0, 0.8), D, 0.15, 'ChargingHandle')
    g.text('DMR-04', 19.4, 6.6, 0.95, 2.14)
    g.text('FRAYSHIFT', 1.0, 7.9, 0.75, 2.3)


def sniper(g):
    rec = g.profile([(-6, 4.6), (-4.8, 3.0), (18, 3.0), (18, 8.6), (-6, 8.6)], -2.3, 2.3, B, 0.35, 'Chassis')
    g.cuts(rec, g.both([(-3.6, 5.0), (5.4, 5.0), (6.2, 7.4), (-3.6, 7.4)], 2.3, 0.14) + g.both(stadium(14.6, 5.8, 4.6, 1.6), 2.3, 0.18))
    act = g.lathe([(-6.4, 1.75), (-6.0, 2.0), (18.2, 2.0), (18.4, 1.8)], D, 0, 10.9, 'Action', 0.1)
    g.cuts(act, [('side', stadium(9.5, 11.6, 8.0, 1.9, 4), -6, -0.6), ('box', (-2.0, 1.0, 11.2), (3.0, 1.3, 1.5))])
    g.lathe([(-8.6, 1.0), (-8.3, 1.25), (-7.0, 1.25), (-6.8, 1.0), (5.4, 1.0), (5.4, 1.15), (13.0, 1.15)], D, 0, 10.9, 'Bolt', 0.06)
    # bolt handle on the right, with a round knob
    g.profile([(0.5, 10.5), (1.5, 10.5), (1.5, 11.5), (0.5, 11.5)], -5.0, -1.2, D, 0.12, 'Bolt')
    n = 20 if g.hd else 12
    ball = []
    for i in range(n // 2 + 1):
        a = math.pi * i / (n // 2)
        ball.append([(-5.6 + 1.0 * math.cos(a) * -1, 1.0 + max(0.02, 0.95 * math.sin(a)) * math.cos(2 * math.pi * k / n),
                      10.9 + max(0.02, 0.95 * math.sin(a)) * math.sin(2 * math.pi * k / n)) for k in range(n)])
    g.rings(ball, A, 0.0, 'Bolt')
    for s in (LEFT, RIGHT):
        for y in (-4.0, 7.4, 16.8):
            g.pin(s * 2.3, y, 4.0 if y > 0 else 4.8, 0.42, D, 0.13, s)
    # fore-end
    fe = g.octo(18.15, 42, 2.45, 4.0, 9.8, 1.1, B, 0.16, 'ForeEnd', 5.0, 9.6, 2.2)
    g.cuts(fe, g.vents(22.2, 38.2, 5, 7.6, 2.6, 1.1))
    g.cuts(fe, [('cyl', (0, 32, 9.9), 1.75, 40, 'y')])
    g.wedge_strip(20.5, 40.0, 5.9, 0.36, 2.28)
    g.lathe([(16, 1.65), (20.5, 1.65), (22.5, 1.35), (46.5, 1.12)], D, 0, 9.9, 'Barrel', 0.05)
    # fluted barrel
    for k in range(6):
        a = 2 * math.pi * k / 6 + 0.3
        if math.sin(a) > -0.4:
            g.lathe([(24.0, 0.2), (44.5, 0.2)], D, 1.28 * math.cos(a), 9.9 + 1.28 * math.sin(a), 'Barrel', 0.0, 8)
    flash = g.section([(46.2, [(1.2, 8.9), (1.2, 10.9), (0.7, 11.4), (-0.7, 11.4), (-1.2, 10.9), (-1.2, 8.9), (-0.7, 8.4), (0.7, 8.4)]),
                       (47.2, [(1.75, 8.8), (1.75, 11.0), (1.1, 11.5), (-1.1, 11.5), (-1.75, 11.0), (-1.75, 8.8), (-1.1, 8.3), (1.1, 8.3)]),
                       (51.8, [(1.75, 8.8), (1.75, 11.0), (1.1, 11.5), (-1.1, 11.5), (-1.75, 11.0), (-1.75, 8.8), (-1.1, 8.3), (1.1, 8.3)])], D, 0.1, 'Muzzle')
    g.cuts(flash, [('side', [(y, 9.0), (y + 0.8, 9.0), (y + 0.5, 10.8), (y - 0.3, 10.8)], -5, 5) for y in (47.9, 49.4, 50.7)])
    g.cuts(flash, [('cyl', (0, 50, 9.9), 0.55, 8, 'y')])
    g.picatinny(-2, 18, 14.1, 2.1, base=12.5)
    g.optic(9, 20.5, 1.7, 18, 2.9, 13.8)
    long_stock(g, -6, -26.6, 2.15, 12.0, 0.6, 13.6)
    g.magazine([(10, 3.4, 0), (10, 0, 0), (10, -5.6, 0)], 1.7, 2.9, D, 3)
    g.pistol_grip(-4.0, 3.2)
    g.trigger(2.0, 3.1)
    g.text('SNIPER-05', 1.2, 6.2, 0.95, 2.16)
    g.text('FRAYSHIFT', 14.6, 5.8, 0.6, 2.12)


def shotgun(g):
    rec = g.profile([(-6, 4.6), (-4.6, 3.0), (15.2, 3.0), (16, 3.8), (16, 12.6), (14.6, 13.8), (-2.6, 13.8), (-6, 11.8)], -2.5, 2.5, B, 0.55, 'Receiver')
    g.cuts(rec, g.both([(-4.2, 5.2), (13.8, 5.2), (13.8, 5.4), (-4.2, 5.4)], 2.5, 0.12))
    ejection(g, rec, 2.5, 8.4, 10.4, 7.0, 2.2)
    g.wedge_strip(-2.4, 13.4, 12.2, 0.45, 2.5)
    for s in (LEFT, RIGHT):
        for y in (-3.6, 4.6, 13.6):
            g.pin(s * 2.5, y, 4.2, 0.42, D, 0.13, s)
    g.lathe_up(0, -2.6, 13.5, 14.3, 0.55)
    # shell carrier on the left side
    g.box((2.75, 5.4, 8.6), (0.5, 12.0, 4.4), D, 0.15, 'Carrier')
    for k in range(5):
        y = 0.6 + k * 2.4
        g.tube_up(3.7, y, 6.0, 10.6, 0.98, A, 'Shells')
        g.tube_up(3.7, y, 10.5, 11.7, 1.03, D, 'Shells')
        g.box((3.7, y, 8.6), (2.2, 2.2, 1.3), D, 0.25, 'Carrier')
    # barrel with a ventilated rib, magazine tube, clamp
    g.lathe([(15.8, 1.75), (17.6, 1.75), (18.2, 1.35), (48.6, 1.25), (48.7, 1.45), (51.4, 1.45), (51.6, 1.35)], D, 0, 9.9, 'Barrel', 0.06, None, 0.95, 5)
    g.box((0, 33.5, 11.95), (0.9, 33.0, 0.32), D, 0.05, 'Rib')
    for k in range(9):
        g.box((0, 18.5 + k * 3.75, 11.4), (0.6, 0.8, 0.9), D, 0.04, 'Rib')
    g.lathe([(15.8, 1.3), (43.6, 1.3), (43.7, 1.48), (45.6, 1.48), (46.0, 1.1), (46.1, 0.6)], D, 0, 6.6, 'Tube', 0.06)
    g.box((0, 42.4, 8.3), (2.3, 1.3, 5.2), D, 0.35, 'Clamp')
    g.pin(LEFT * 1.15, 42.4, 8.3, 0.35, D, 0.2, LEFT)
    # ribbed pump
    rings = []
    n = 34
    for i in range(n + 1 if g.hd else 18 if g.level else 9):
        t = i / (n if g.hd else 17 if g.level else 8)
        y = 21.6 + 13.0 * t
        groove = 0.16 * (0.5 + 0.5 * math.cos(t * 2 * math.pi * 8)) if 0.06 < t < 0.94 else 0.1
        rings.append((y, groove))
    pts = []
    seg = (12, 20, 28, 36)[g.level]
    for y, gr in rings:
        ring = []
        for k in range(seg):
            a = 2 * math.pi * k / seg
            c, s = math.cos(a), math.sin(a)
            r = 1 / ((abs(c) / 2.35) ** 3.2 + (abs(s) / 2.3) ** 3.2) ** (1 / 3.2) - gr
            ring.append((r * c, y, 6.1 + r * s))
        pts.append(ring)
    g.rings(pts, B, 0.0, 'Pump')
    for y in (21.5, 34.7):
        g.octo(y - 0.35, y + 0.35, 2.4, 3.7, 8.5, 1.0, D, 0.08, 'Pump')
    for s in (LEFT, RIGHT):
        g.box((s * 1.55, 18.6, 7.0), (0.3, 7.0, 0.7), D, 0.05, 'ActionBars')
    st = g.profile([(-6, 12.4), (-11, 11.8), (-26.8, 11.6), (-26.8, 1.6), (-23.6, 1.8), (-12.5, 4.6), (-6, 4.6)], -2.1, 2.1, B, 0.7, 'Stock')
    g.cuts(st, g.both([(-14.0, 6.2), (-24.4, 4.4), (-24.4, 9.6), (-14.0, 9.6)], 2.1, 0.25))
    for k in range(4):
        for s in (LEFT, RIGHT):
            g.box((s * 1.95, -16.0 - k * 2.2, 7.6), (0.3, 0.7, 3.2), D, 0.08, 'Stock')
    buttpad(g, -27.0, 1.3, 11.8, 2.2)
    sling(g, -12.0, 9.6, LEFT, 2.1)
    g.pistol_grip(-4.0, 3.2)
    g.trigger(2.0, 3.1)
    # ghost ring and bead: same line as the first model
    g.box((0, 2, 14.4), (2.4, 3.4, 1.4), D, 0.2, 'Sights')
    sg = (12, 20, 28, 40)[g.level]
    g.rings([[(r * math.cos(2 * math.pi * k / sg), y, 16.6 + r * math.sin(2 * math.pi * k / sg)) for k in range(sg)]
             for y, r in ((1.7, 0.85), (2.3, 0.85), (2.3, 0.56), (1.7, 0.56))], D, 0.03, 'Sights', False, True)
    for s in (1, -1):
        g.profile([(1.0, 14.8), (3.2, 14.8), (2.6, 17.4), (1.7, 17.4)], *sorted((s * 1.0, s * 1.3)), D, 0.08, 'Sights')
    g.profile([(46.6, 11.0), (49.4, 11.0), (48.6, 15.2), (47.6, 15.2)], -0.45, 0.45, D, 0.1, 'Sights')
    g.box((0, 48, 15.6), (0.28, 0.5, 1.0), D, 0.04, 'Sights')
    g.box((0, 47.8, 16.2), (0.34, 0.3, 0.34), A, 0.04, 'Sights')
    g.text('FRAYSHIFT 12', 4.6, 4.1, 0.75, 2.48)


def pistol(g):
    # slide
    sl = g.section([(y, [(1.5, 7.1), (1.5, 10.4), (1.05, 11.9), (-1.05, 11.9), (-1.5, 10.4), (-1.5, 7.1)]) for y in (-5.0, 19.0)], B, 0.16, 'Slide')
    ser = g.serrations(-4.3, 6, 0.62, 9.3, 3.9, 1.5, 0.3, 0.16, 0.25) + g.serrations(13.6, 5, 0.62, 9.3, 3.9, 1.5, 0.3, 0.16, 0.25)
    g.cuts(sl, ser + g.both([(3.6, 8.2), (12.4, 8.2), (12.4, 8.4), (3.6, 8.4)], 1.5, 0.1))
    g.cuts(sl, [('box', (-1.0, 6.2, 11.1), (2.0, 5.0, 2.2)), ('cyl', (0, 18, 9.5), 0.82, 8, 'y'), ('cyl', (0, 18, 7.55), 0.42, 5, 'y')])
    g.box((-0.45, 6.2, 10.7), (1.7, 4.8, 1.9), D, 0.12, 'Chamber')
    g.lathe([(9, 0.72), (19.3, 0.72), (19.5, 0.62)], D, 0, 9.5, 'Barrel', 0.04, None, 0.42, 4)
    g.lathe([(10, 0.36), (19.15, 0.36)], D, 0, 7.55, 'GuideRod', 0.04, 16)
    g.wedge_strip(4.6, 12.6, 10.0, 0.38, 1.47)
    # frame with the accessory rail
    fr = g.profile([(-5.4, 5.6), (-4.6, 3.9), (4.0, 3.9), (5.6, 4.3), (17.2, 4.5), (17.6, 5.2), (17.6, 7.0), (-5.0, 7.0)], -1.4, 1.4, D, 0.2, 'Frame')
    g.cuts(fr, g.both([(8.6, 5.3), (18.5, 5.3), (18.5, 5.75), (8.6, 5.75)], 1.4, 0.3) + [('box', (0, y, 4.3), (4, 0.5, 0.55)) for y in (11.0, 13.0, 15.0)])
    for s in (LEFT, RIGHT):
        g.pin(s * 1.4, 5.4, 6.1, 0.32, D, 0.1, s, False)
        g.pin(s * 1.4, 1.6, 5.0, 0.28, D, 0.1, s, False)
    g.profile([(-0.4, 6.3), (4.6, 6.5), (4.8, 7.0), (-0.2, 7.1), (-1.0, 6.8)], 1.35, 1.68, D, 0.06, 'SlideStop')
    g.profile([(-3.6, 6.2), (-1.8, 6.3), (-1.6, 6.9), (-3.4, 7.0)], 1.35, 1.75, D, 0.08, 'Safety')
    g.pin(LEFT * 1.4, 0.2, 2.9, 0.42, D, 0.35, LEFT, False)
    # beavertail, hammer
    g.profile([(-5.2, 5.2), (-6.6, 6.2), (-6.4, 6.9), (-4.4, 7.0), (-4.4, 5.0)], -0.9, 0.9, D, 0.18, 'Frame')
    g.profile([(-5.2, 7.2), (-4.4, 7.2), (-4.6, 10.0), (-5.6, 10.6), (-6.2, 10.2), (-5.5, 9.4)], -0.35, 0.35, D, 0.08, 'Hammer')
    g.pistol_grip(-5.2, 4.4, -5.6, 1.55, 2.9, 1.1, True, 'Grip', 10)
    g.loft([(-3.5, -5.95, 1.5, 2.6, -10, 3.4), (-3.58, -6.45, 1.58, 2.78, -10, 3.4), (-3.62, -6.7, 1.48, 2.65, -10, 3.4)], A, 'Mag', 0.05)
    g.trigger(1.6, 4.2, 5.2, 3.4)
    for s in (1, -1):
        g.profile([(-4.2, 11.7), (-3.0, 11.7), (-3.2, 12.85), (-4.0, 12.85)], *sorted((s * 0.4, s * 0.95)), D, 0.05, 'Sights')
        g.box((s * 0.66, -4.12, 12.45), (0.2, 0.08, 0.2), A, 0, 'Sights')
    g.profile([(17.0, 11.7), (18.4, 11.7), (17.9, 13.0), (17.3, 13.0)], -0.17, 0.17, D, 0.03, 'Sights')
    g.box((0, 17.2, 12.85), (0.2, 0.2, 0.2), A, 0, 'Sights')
    g.text('FRAYSHIFT', 8.2, 8.95, 0.62, 1.5)
    g.text('P-06', 13.0, 6.4, 0.5, 1.4)


def revolver(g):
    fr = g.profile([(-3.6, 4.2), (-1.0, 3.6), (8.6, 3.7), (9.2, 4.6), (9.2, 10.6), (7.8, 11.3), (-1.8, 11.3), (-3.4, 9.6), (-4.4, 6.6)], -1.3, 1.3, D, 0.24, 'Frame')
    g.cuts(fr, [('box', (0, 4.5, 7.6), (6, 5.5, 5.5))])
    # fluted cylinder with its chambers and star
    n = (24, 36, 60, 84)[g.level]
    rings = []
    for y, deep in ((2.1, 0), (2.35, 0), (3.2, 0), (3.5, 1), (6.6, 1), (6.9, 1)):
        ring = []
        for k in range(n):
            a = 2 * math.pi * k / n
            flute = max(0.0, math.cos(6 * a)) ** 1.5 * 0.5 * deep
            r = (2.35 if y in (2.1, 6.9) else 2.5) - flute
            ring.append((r * math.cos(a), y, 7.6 + r * math.sin(a)))
        rings.append(ring)
    cy = g.rings(rings, D, 0.04, 'Cylinder')
    g.cuts(cy, [('cyl', (1.6 * math.cos(math.pi / 6 + k * math.pi / 3), 6.6, 7.6 + 1.6 * math.sin(math.pi / 6 + k * math.pi / 3)), 0.46, 1.6, 'y') for k in range(6)])
    for k in range(6):
        a = math.pi / 6 + k * math.pi / 3
        g.lathe([(1.85, 0.62), (2.15, 0.62)], A, 1.6 * math.cos(a), 7.6 + 1.6 * math.sin(a), 'Rounds', 0.04, 16)
    g.lathe([(1.6, 0.4), (9.4, 0.4)], D, 0, 7.6, 'Axis', 0.0, 16)
    # heavy barrel with a ventilated rib and full underlug
    br = g.profile([(9.2, 6.0), (18.0, 6.0), (18.9, 7.0), (18.9, 10.2), (18.4, 11.1), (9.2, 11.1)], -1.1, 1.1, B, 0.35, 'Barrel')
    g.cuts(br, [('side', stadium(y, 10.45, 2.0, 0.5, 4), -3, 3) for y in (11.2, 14.0, 16.6)]
           + g.both([(10.0, 6.8), (17.4, 6.8), (17.9, 7.6), (10.0, 7.6)], 1.1, 0.16))
    g.cuts(br, [('cyl', (0, 18, 9.0), 0.72, 6, 'y')])
    g.lathe([(9.0, 0.78), (19.0, 0.78), (19.2, 0.68)], D, 0, 9.0, 'Barrel', 0.04, None, 0.48, 4)
    g.lathe([(9.3, 0.36), (16.8, 0.36), (16.8, 0.46), (17.6, 0.46)], D, 0, 6.5, 'Ejector', 0.05, 16)
    g.wedge_strip(10.2, 17.6, 8.55, 0.36, 1.06)
    for s in (LEFT, RIGHT):
        for y, z in ((-2.6, 5.4), (0.4, 4.6), (8.4, 5.2)):
            g.pin(s * 1.3, y, z, 0.3, D, 0.1, s)
    g.profile([(-1.6, 7.6), (0.2, 7.7), (0.2, 8.5), (-1.4, 8.6)], 1.25, 1.7, D, 0.1, 'Latch')
    g.profile([(-4.2, 8.0), (-2.6, 8.4), (-2.4, 10.6), (-3.0, 11.4), (-4.6, 11.9), (-4.9, 11.4), (-3.7, 10.4)], -0.42, 0.42, D, 0.1, 'Hammer')
    for k in range(5 if g.hd else 3):
        g.box((0, -4.6 + k * (0.25 if g.hd else 0.4), 11.72 - k * (0.12 if g.hd else 0.2)), (0.8, 0.1, 0.12), D, 0, 'Hammer')
    g.pistol_grip(-5.0, 4.6, -5.8, 1.5, 2.75, 1.3, True, 'Grip', 12)
    g.pin(LEFT * 1.62, -2.6, -0.4, 0.42, A, 0.12, LEFT, False)
    g.trigger(1.6, 4.0, 5.4, 3.5)
    for s in (1, -1):
        g.profile([(-1.6, 11.1), (-0.2, 11.1), (-0.5, 12.3), (-1.3, 12.3)], *sorted((s * 0.4, s * 0.9)), D, 0.05, 'Sights')
    g.profile([(16.6, 10.9), (19.0, 10.9), (18.7, 12.2), (18.2, 12.2)], -0.17, 0.17, D, 0.03, 'Sights')
    g.box((0, 18.1, 12.05), (0.2, 0.2, 0.24), A, 0, 'Sights')
    g.text('FRAYSHIFT', 13.8, 9.35, 0.6, 1.1)
    g.text('R-07', 5.0, 10.75, 0.55, 1.28)


# -------------------------------------------------------------- attachments --
def att_reddot(g):
    g.profile([(-2.0, 0), (2.0, 0), (2.2, 0.5), (1.9, 1.25), (-1.9, 1.25), (-2.2, 0.5)], -1.25, 1.25, D, 0.12, 'Mount')
    seg = (16, 28, 36, 52)[g.level]
    ring = [[(r * math.cos(2 * math.pi * k / seg), y, 3.6 + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)]
            for y, r in ((-0.95, 1.72), (-0.7, 1.82), (0.75, 1.82), (1.05, 1.72), (1.05, 1.5), (-0.95, 1.5))]
    g.rings(ring, B, 0.03, 'Ring', False, True)
    g.profile([(-1.2, 1.0), (1.2, 1.0), (0.9, 2.2), (-0.9, 2.2)], -1.0, 1.0, B, 0.12, 'Mount')
    g.cyl((0, 0, 3.6), 1.55, 0.06, G, 0, 'Lens', seg)
    g.box((0, 0.05, 3.6), (0.14, 0.05, 0.14), A, 0, 'Dot')
    for s in (LEFT, RIGHT):
        g.pin(s * 1.25, 0.9, 0.65, 0.34, D, 0.3, s)
        g.pin(s * 1.78, 0, 3.6, 0.42, D, 0.28, s, False)


def att_scope2x(g):
    g.profile([(-2.5, 0), (2.5, 0), (2.5, 0.8), (1.8, 2.2), (-1.8, 2.2), (-2.5, 0.8)], -1.15, 1.15, D, 0.14, 'Mount')
    g.lathe([(-4.7, 1.62), (-4.5, 1.72), (-3.4, 1.72), (-3.2, 1.5), (3.2, 1.5), (3.5, 1.82), (4.6, 1.82), (4.7, 1.74)], B, 0, 3.4, 'Scope', 0.05)
    g.cyl((0, 4.75, 3.4), 1.55, 0.1, G, 0, 'Lens', g.seg)
    g.cyl((0, -4.75, 3.4), 1.45, 0.1, G, 0, 'Lens', g.seg)
    g.lathe([(1.2, 1.56), (1.6, 1.56)], A, 0, 3.4, 'Accent', 0)
    for y in (-4.2, -3.9, -3.6):
        g.lathe([(y - 0.08, 1.77), (y + 0.08, 1.77)], D, 0, 3.4, 'Scope', 0)
    g.tube_up(0, -0.4, 4.6, 5.7, 0.72, D, 'Turret')
    for s in (LEFT, RIGHT):
        g.pin(s * 1.5, -0.4, 3.4, 0.6, D, 0.5, s, False)
        g.pin(s * 1.15, 1.2, 0.8, 0.34, D, 0.25, s)


def att_comp(g):
    ob = g.lathe([(0, 1.4), (0.2, 1.6), (3.4, 1.6), (3.6, 1.45)], D, 0, 0, 'Comp', 0.08, None, 0.5, 2.8)
    g.cuts(ob, [('box', (0, y, 0.9), (1.5, 0.45, 1.8)) for y in (1.1, 1.9, 2.7)] + [('side', stadium(2.0, -0.1, 1.9, 0.6), 1.3, 3), ('side', stadium(2.0, -0.1, 1.9, 0.6), -3, -1.3)])
    for s in (1, -1):
        g.box((s * 1.36, 2.0, -0.1), (0.12, 1.5, 0.35), A, 0, 'Accent')


def att_supp(g):
    prof = [(0, 1.5), (0.2, 1.7), (1.4, 1.7), (1.5, 1.8)]
    for k in range(7):
        y = 3.4 + k * 1.15
        prof += [(y, 1.8), (y + 0.06, 1.66), (y + 0.4, 1.66), (y + 0.46, 1.8)]
    g.lathe(prof + [(13.7, 1.8), (14.0, 1.6)], B, 0, 0, 'Suppressor', 0.04, None, 0.5, 3)
    for y in (2.4, 12.6):
        g.lathe([(y - 0.2, 1.86), (y + 0.2, 1.86)], A, 0, 0, 'Accent', 0)


def att_vgrip(g):
    g.box((0, 0, 0), (2.2, 4.6, 0.8), D, 0.15, 'Mount')
    g.loft([(0, 0.2, 1.3, 1.7, 0, 3.2), (0, -1.6, 1.2, 1.35, 0, 2.6), (0, -4, 1.3, 1.45, 0, 2.6), (0, -6.4, 1.2, 1.3, 0, 2.6), (0, -7, 1.3, 1.45, 0, 2.6)], B, 'Grip', 0.06)
    for k in range(7 if g.hd else 4):
        z = -1.9 - k * (0.62 if g.hd else 1.1)
        g.loft([(0, z, 1.36, 1.5, 0, 2.6), (0, z - 0.26, 1.36, 1.5, 0, 2.6)], D, 'Grip', 0.03)
    g.loft([(0, -6.95, 1.22, 1.34, 0, 2.6), (0, -7.3, 1.12, 1.24, 0, 2.6)], A, 'Base', 0.05)


def att_laser(g):
    ob = g.profile([(-2.5, -0.1), (2.2, -0.1), (2.5, -0.5), (2.5, -2.1), (2.1, -2.4), (-2.2, -2.4), (-2.5, -2.0)], -1.1, 1.1, B, 0.16, 'Laser')
    g.cuts(ob, g.both(stadium(-0.2, -1.2, 3.0, 0.8), 1.1, 0.15))
    g.lathe([(2.3, 0.62), (2.8, 0.62)], D, 0.35, -1.2, 'Laser', 0.05, None, 0.42, 0.3)
    g.lathe([(2.4, 0.4), (2.6, 0.4)], A, 0.35, -1.2, 'Laser', 0)
    g.pin(LEFT * 1.1, -1.6, -1.2, 0.3, D, 0.1, LEFT)


def att_extmag(g):
    g.loft([(0, 0.1, 1.85, 3.0, 0, 6.5), (0, -3.0, 1.85, 3.0, 0, 6.5)], D, 'Mag', 0.1)
    for z in (-0.8, -1.8):
        g.loft([(0, z, 1.95, 3.1, 0, 6.5), (0, z - 0.4, 1.95, 3.1, 0, 6.5)], D, 'Mag', 0.05)
    g.loft([(0, -2.9, 1.95, 3.15, 0, 6.5), (0, -3.5, 1.95, 3.15, 0, 6.5)], A, 'Mag', 0.08)


MODELS = dict(Wpn_AR=ar, Wpn_SMG=smg, Wpn_LMG=lmg, Wpn_DMR=dmr, Wpn_Sniper=sniper, Wpn_Shotgun=shotgun, Wpn_Pistol=pistol,
              Wpn_Revolver=revolver, Wpn_AR_Irons=ar_irons, Wpn_SMG_Irons=smg_irons, Wpn_LMG_Irons=lmg_irons, Att_RedDot=att_reddot,
              Att_Scope2x=att_scope2x, Att_Comp=att_comp, Att_Supp=att_supp, Att_VGrip=att_vgrip, Att_Laser=att_laser, Att_ExtMag=att_extmag)


def _tube_up(g, x, y, z0, z1, r, mat=D, part='Pins'):
    n = g.seg
    ring = [[(x + rr * math.cos(2 * math.pi * k / n), y + rr * math.sin(2 * math.pi * k / n), z) for k in range(n)]
            for z, rr in ((z0, r), (z1 - 0.1, r), (z1, r * 0.88))]
    return g.rings(ring, mat, 0.0, part)


SERIES = {'Wpn_' + k: f for k, f in rb.WEAPONS.items()}
gk.Kit.tube_up = _tube_up
gk.Kit.lathe_up = lambda g, x, y, z0, z1, r: _tube_up(g, x, y, z0, z1, r)


def main():
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    shots = '--preview' in argv
    argv = [a for a in argv if not a.startswith('--')]
    out = os.path.abspath(argv[0] if argv else 'Saved/RixeBaseWeapons')
    models = dict(MODELS, **SERIES)
    ids = argv[1:] or list(models)
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, 'meta.json')
    meta = json.load(open(path)) if os.path.exists(path) else {}
    for gid in ids:
        for lod in range(5):
            gk.scene()
            g = gk.Kit('SM_%s_LOD%d' % (gid, lod), max(0, 3 - lod))
            models[gid](g)
            if gid == "Wpn_BASTION":
                g.accent_strip(9, 8.7, 16, 0.38, 1.92)
            elif gid == "Wpn_ORMEAU":
                g.accent_strip(8, 7.2, 18, 0.53, 2.98)
            elif gid == "Wpn_VAPEUR":
                g.accent_strip(8, 6.4, 17, 0.45, 2.24)
            final = g.bake()
            if lod == 4:
                gk.reduced(final)
            tris = sum(len(p.vertices) - 2 for p in final.data.polygons)
            bb = [[round(f(c[i] for c in final.bound_box), 2) for i in range(3)] for f in (min, max)]
            meta.setdefault(gid, {})['lod%d' % lod] = dict(tris=tris, min=bb[0], max=bb[1])
            print('RIXE_BASE', gid, 'LOD%d' % lod, tris, bb)
            if shots:
                gk.preview(final, os.path.join(out, 'preview_%s_LOD%d.png' % (gid, lod)))
            gk.export(final, os.path.join(out, 'SM_%s_LOD%d.fbx' % (gid, lod)), g.sockets)
        json.dump(meta, open(path, 'w'), indent=1)


if __name__ == '__main__':
    main()
