"""RIXE - original models of the Depot railway hall, built from code in Blender: no third-party mesh.

    blender -b --factory-startup --python Tools/rixe_hall_models.py -- <output folder> [names...]

Coordinates are Unreal ones (centimetres, X forward, Y right, Z up, origin on the floor at the centre of the gameplay
box a model dresses). Every model is exported at three levels of detail with the same silhouette: 0 rivets and
bevels, 1 bevels, 2 plain. Vertex colour is the paint, stored with a 2.0 gamma that the material undoes.
"""
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

GREEN = (0.020, 0.058, 0.046)
GREEN_LT = (0.030, 0.085, 0.066)
LOCO = (0.016, 0.108, 0.105)
CREAM = (0.66, 0.56, 0.36)
ORANGE = (0.80, 0.235, 0.012)
YELLOW = (0.80, 0.43, 0.03)
BLACK = (0.018, 0.019, 0.021)
IRON = (0.075, 0.072, 0.068)
STEEL = (0.34, 0.33, 0.32)
WHITE = (1.0, 1.0, 1.0)
PALE = (0.86, 0.84, 0.80)
DARK = (0.45, 0.44, 0.43)
V = Vector


class Geo:
    def __init__(self, detail):
        self.d, self.faces, self.m = detail, [], Matrix()
        self.seg = (16, 12, 8)[detail]

    def at(self, x=0, y=0, z=0, yaw=0):
        self.m = Matrix.Translation((x, y, z)) @ Matrix.Rotation(math.radians(yaw), 4, "Z")
        return self

    def face(self, pts, out, mat, col=WHITE, smooth=False, swap=False):
        """One polygon, wound so that its normal points towards the side given by out."""
        p = [self.m @ V(q) for q in pts]
        n = V((0, 0, 0))
        for a, b in zip(p, p[1:] + p[:1]):
            n += V(((a.y - b.y) * (a.z + b.z), (a.z - b.z) * (a.x + b.x), (a.x - b.x) * (a.y + b.y)))
        if n.length < 1e-4:
            return
        if n.dot(self.m.to_3x3() @ V(out)) < 0:
            p.reverse()
            n = -n
        self.faces.append((p, n.normalized(), mat, col, smooth, swap))

    def rect(self, x0, z0, x1, z1, y, mat, col=WHITE, side=-1):
        self.face([(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], (0, side, 0), mat, col)

    def rect_x(self, x, y, z, w, h, mat, col=WHITE, side=1):
        self.face([(x, y - w / 2, z), (x, y + w / 2, z), (x, y + w / 2, z + h), (x, y - w / 2, z + h)], (side, 0, 0), mat, col)

    def box(self, c, s, mat, col=WHITE, bevel=0.0, rot=None, swap=False, skip=""):
        """Box by centre and size, chamfered except on the plain level; skip drops faces such as '-z'."""
        h, c = [v / 2 for v in s], V(c)
        b = 0.0 if self.d == 2 else min(bevel, min(h) * 0.45)
        r = rot or Matrix.Identity(3)

        def v(g, axis):
            return c + r @ V([g[i] * (h[i] - (b if i != axis else 0)) for i in range(3)])
        for a in range(3):
            o1, o2 = [i for i in range(3) if i != a]
            for s1 in (-1, 1):
                if ("-" if s1 < 0 else "+") + "xyz"[a] in skip:
                    continue
                q = []
                for s2, s3 in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    g = [0, 0, 0]
                    g[a], g[o1], g[o2] = s1, s2, s3
                    q.append(v(g, a))
                n = [0, 0, 0]
                n[a] = s1
                self.face(q, r @ V(n), mat, col, False, swap)
            if b:
                for s1 in (-1, 1):
                    for s2 in (-1, 1):
                        g0, g1 = [0, 0, 0], [0, 0, 0]
                        g0[a], g1[a] = -1, 1
                        g0[o1] = g1[o1] = s1
                        g0[o2] = g1[o2] = s2
                        n = [0, 0, 0]
                        n[o1], n[o2] = s1, s2
                        self.face([v(g0, o1), v(g1, o1), v(g1, o2), v(g0, o2)], r @ V(n), mat, col, False, swap)
        if b:
            for g in [(i, j, k) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)]:
                self.face([v(g, 0), v(g, 1), v(g, 2)], r @ V(g), mat, col)

    def beam(self, p0, p1, w, h, mat, col=WHITE, bevel=0.0):
        p0, p1 = V(p0), V(p1)
        d = p1 - p0
        if d.length < 1e-3:
            return
        x = d.normalized()
        side = V((0, 0, 1)).cross(x)
        side = side.normalized() if side.length > 1e-3 else V((0, 1, 0))
        up = x.cross(side)
        self.box((p0 + p1) / 2, (d.length, w, h), mat, col, bevel, Matrix((x, side, up)).transposed())

    def tube(self, pts, r, mat, col=WHITE, seg=None):
        pts = [V(p) for p in pts]
        seg = seg or max(5, self.seg // 2)
        rings, ref = [], None
        for i, p in enumerate(pts):
            t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
            a = ref - t * ref.dot(t) if ref else t.orthogonal()
            a.normalize()
            ref, b = a, t.cross(a)
            rings.append([p + (a * math.cos(math.tau * k / seg) + b * math.sin(math.tau * k / seg)) * r for k in range(seg)])
        for i in range(len(rings) - 1):
            for k in range(seg):
                q = [rings[i][k], rings[i][(k + 1) % seg], rings[i + 1][(k + 1) % seg], rings[i + 1][k]]
                self.face(q, sum(q, V((0, 0, 0))) / 4 - (pts[i] + pts[i + 1]) / 2, mat, col, True)
        self.face(rings[0], pts[0] - pts[1], mat, col)
        self.face(rings[-1], pts[-1] - pts[-2], mat, col)

    def lathe(self, c, prof, mat, col=WHITE, axis="z", seg=None, out=1):
        """Surface of revolution of [(radius, height)]. Normals are on the right of the profile's direction for out=1."""
        seg = seg or self.seg
        c = V(c)

        def turn(a, b, h):
            return V({"z": (a, b, h), "y": (a, h, b), "x": (h, a, b)}[axis])
        for (r0, h0), (r1, h1) in zip(prof, prof[1:]):
            for k in range(seg):
                a0, a1 = math.tau * k / seg, math.tau * (k + 1) / seg
                q = [c + turn(r0 * math.cos(a0), r0 * math.sin(a0), h0), c + turn(r0 * math.cos(a1), r0 * math.sin(a1), h0),
                     c + turn(r1 * math.cos(a1), r1 * math.sin(a1), h1), c + turn(r1 * math.cos(a0), r1 * math.sin(a0), h1)]
                if r0 < 1e-3:
                    q = q[1:]
                elif r1 < 1e-3:
                    q = q[:3]
                m, dr, dh = (a0 + a1) / 2, (h1 - h0) * out, (r0 - r1) * out
                self.face(q, turn(dr * math.cos(m), dr * math.sin(m), dh), mat, col, True)

    def rivets(self, p0, p1, step, n, col=GREEN_LT, r=1.7):
        if self.d:
            return
        p0, p1, n = V(p0), V(p1), V(n).normalized()
        count = max(1, int((p1 - p0).length // step))
        a = n.orthogonal()
        b = n.cross(a)
        for i in range(count + 1):
            c = p0.lerp(p1, i / count)
            ring = [c + (a * math.cos(k * math.tau / 5) + b * math.sin(k * math.tau / 5)) * r for k in range(5)]
            for k in range(5):
                self.face([ring[k], ring[(k + 1) % 5], c + n * r * 0.75], n, "Metal", col, True)


def arch(w, spring, rise, n):
    return [(-w / 2 * math.cos(math.pi * i / n), spring + rise * math.sin(math.pi * i / n)) for i in range(n + 1)]


def hazard(g, x0, x1, z0, z1, y, side, step=14):
    """Slanted black and yellow bands on a face of constant y."""
    n = max(2, int(round((x1 - x0) / step)))
    w, lean = (x1 - x0) / n, (z1 - z0) * 0.6
    for i in range(-int(lean / w) - 1, n):
        a, b = x0 + i * w, x0 + (i + 1) * w
        src = [(a, z0), (b, z0), (b + lean, z1), (a + lean, z1)]
        for edge, keep in ((x0, 1), (x1, -1)):
            poly = []
            for p, q in zip(src, src[1:] + src[:1]):
                pin, qin = (p[0] - edge) * keep >= 0, (q[0] - edge) * keep >= 0
                if pin:
                    poly.append(p)
                if pin != qin:
                    t = (edge - p[0]) / (q[0] - p[0])
                    poly.append((edge, p[1] + t * (q[1] - p[1])))
            src = poly
        if len(src) >= 3:
            g.face([(x, y, z) for x, z in src], (0, side, 0), "Metal", YELLOW if i % 2 else BLACK)


# ---------------------------------------------------------------------------------------------------- architecture

WALL_TOP = 900.0


def wall_bay(g, w):
    """Brick bay of the long walls: inner face on y = 0, looking towards -y, arched window, stone plinth and sill."""
    ww, sill, spring = (270 if w > 400 else 140), 150, 440
    rise = ww * 0.36
    n = (14, 10, 8)[g.d]
    pts = arch(ww, spring, rise, n)
    left, right, depth = -w / 2, w / 2, 26
    g.rect(left, 0, right, sill, 0, "Brick")
    g.rect(left, sill, -ww / 2, WALL_TOP, 0, "Brick")
    g.rect(ww / 2, sill, right, WALL_TOP, 0, "Brick")
    g.rect(-ww / 2, sill, ww / 2, spring, depth, "Glass")
    for (x0, z0), (x1, z1) in zip(pts, pts[1:]):
        g.face([(x0, 0, z0), (x1, 0, z1), (x1, 0, WALL_TOP), (x0, 0, WALL_TOP)], (0, -1, 0), "Brick")
        g.face([(x0, 0, z0), (x1, 0, z1), (x1, depth, z1), (x0, depth, z0)], (-(x0 + x1), 0, -20), "Brick", DARK)
        g.face([(x0, depth, z0), (x1, depth, z1), (x1, depth, spring), (x0, depth, spring)], (0, -1, 0), "Glass")
    for s in (-1, 1):
        e = s * ww / 2
        g.face([(e, 0, sill), (e, depth, sill), (e, depth, spring), (e, 0, spring)], (-s, 0, 0), "Brick", DARK)
        e = s * w / 2
        g.face([(e, 0, 0), (e, 100, 0), (e, 100, WALL_TOP), (e, 0, WALL_TOP)], (s, 0, 0), "Stone", DARK)
    g.rect(left, 0, right, WALL_TOP, 100, "Stone", DARK, side=1)                           # stops the sun behind the panes
    g.face([(left, 0, WALL_TOP), (right, 0, WALL_TOP), (right, 100, WALL_TOP), (left, 100, WALL_TOP)], (0, 0, 1), "Stone", DARK)
    # dressed plinth, sill, string courses
    blocks = max(2, round(w / 100))
    bw = w / blocks
    for i in range(blocks):
        x = left + bw * (i + 0.5)
        g.box((x, 0, 22), (bw - 0.8, 12, 44), "Stone", PALE, 2.0, skip="+y-z")
        g.box((x, 0, 57), (bw - 0.8, 8, 25), "Stone", WHITE, 2.5, skip="+y")
    g.box((0, 4, sill - 10), (ww + 36, 34, 20), "Stone", WHITE, 3)
    g.box((0, 0, 668), (w, 12, 22), "Stone", WHITE, 3, skip="+y")
    g.box((0, 0, 688), (w, 18, 12), "Stone", PALE, 2, skip="+y")
    g.box((0, 0, 842), (w, 10, 14), "Stone", DARK, 2, skip="+y")
    for i in range(int(w / 50) if g.d < 2 else 0):                                          # brick dentils
        g.box((left + 25 + i * 50, 0, 822), (22, 12, 22), "Brick", WHITE, 0, skip="+y")
    # voussoirs: brick arch with stone springers and keystone
    k = n + 1
    for i in range(k):
        a0, a1 = math.pi * i / k, math.pi * (i + 1) / k
        stone = i in (0, k - 1, k // 2)
        out, proud = (30, 5) if stone else (24, 2.5)
        e = 0.0 if g.d == 2 else 0.008
        ring = [(-(ww / 2 + o) * math.cos(a), spring + (rise + o) * math.sin(a)) for a, o in ((a0 + e, 0), (a1 - e, 0), (a1 - e, out), (a0 + e, out))]
        cx, cz = sum(p[0] for p in ring) / 4, sum(p[1] for p in ring) / 4
        mat, col = ("Stone", WHITE) if stone else ("Brick", (0.78, 0.70, 0.66))
        g.face([(x, -proud, z) for x, z in ring], (0, -1, 0), mat, col)
        for p, q in zip(ring, ring[1:] + ring[:1]):
            g.face([(p[0], -proud, p[1]), (q[0], -proud, q[1]), (q[0], 2, q[1]), (p[0], 2, p[1])],
                   ((p[0] + q[0]) / 2 - cx, 0, (p[1] + q[1]) / 2 - cz), mat, col)
    # iron window frame
    y = depth - 3
    for (x0, z0), (x1, z1) in zip(pts, pts[1:]):
        g.beam((x0, y, z0), (x1, y, z1), 8, 7, "Metal", GREEN)
    for s in (-1, 1):
        g.box((s * (ww / 2 - 3), y, (sill + spring) / 2), (7, 8, spring - sill), "Metal", GREEN)
    cols = 6 if w > 400 else 3
    for i in range(1, cols):
        x = -ww / 2 + ww * i / cols
        top = spring + rise * math.sqrt(max(0, 1 - (2 * x / ww) ** 2))
        g.box((x, y, (sill + top) / 2), (5.5 if i * 2 == cols else 3.2, 5, top - sill), "Metal", GREEN, skip="+y")
    z = sill + 48
    while z < spring + rise - 12:
        half = ww / 2 if z <= spring else ww / 2 * math.sqrt(max(0, 1 - ((z - spring) / rise) ** 2))
        g.box((0, y, z), (half * 2, 4.5, 3.2), "Metal", GREEN, skip="+y")
        z += 48


def curved(g, p0, corner, p1, w, t, col=GREEN):
    """Flat curved brace from p0 to p1, pulled towards corner."""
    n = (9, 6, 5)[g.d]
    p0, corner, p1 = V(p0), V(corner), V(p1)
    pts = [p0 * (1 - u) ** 2 + corner * 2 * u * (1 - u) + p1 * u * u for u in (i / n for i in range(n + 1))]
    for a, b in zip(pts, pts[1:]):
        g.beam(a, b, w, t, "Metal", col)
    return pts


def column(g):
    """Riveted steel column on a stone base: 60 x 40 at the floor, braces above head height. The wall is at +y."""
    g.box((0, 0, 24), (60, 40, 47.2), "Stone", WHITE, 3)
    g.box((0, 0, 74), (57, 38, 49.2), "Stone", WHITE, 3)
    g.box((0, 0, 103), (52, 37, 8), "Metal", GREEN, 1.5)
    g.box((0, 2, 500), (26, 28, 790), "Metal", GREEN, 1)
    for s in (-1, 1):
        g.box((s * 17, 0, 500), (9, 34, 788), "Metal", GREEN, 1)
        g.rivets((s * 17, -17, 118), (s * 17, -17, 880), 16, (0, -1, 0))
        g.rivets((s * 21.5, -8, 118), (s * 21.5, -8, 880), 24, (s, 0, 0))
    for z in (150, 330, 560, 740):
        g.box((0, 0, z), (48, 37, 30), "Metal", GREEN_LT, 1.5)
        for s in (-1, 1):
            g.rivets((-18, -18.5, z + s * 10), (18, -18.5, z + s * 10), 12, (0, -1, 0), GREEN)
    # Bolted feet, paired web flanges and conduit clips sit inside the buttress.
    for s in (-1,1):
        g.box((s*12, -14, 485), (3, 4, 754), "Metal", GREEN_LT)
        if g.d < 2:
            for y in (-12,12):
                g.lathe((s*20, y, 107), [(3.2,0),(3.2,4),(2,5),(0,5)], "Metal", IRON, seg=6)
    g.box((0, 0, 868), (70, 46, 14), "Metal", GREEN_LT, 2)
    for s in (-1, 1):                                                                         # longitudinal arches
        pts = curved(g, (s * 20, 2, 610), (s * 30, 2, 850), (s * 215, 2, 872), 14, 9)
        if g.d < 2:
            for i in (2, 4):
                g.beam(pts[i], (pts[i].x, 2, 876), 5, 5, "Metal", GREEN)
        g.beam((s * 22, 2, 872), (s * 250, 2, 872), 20, 14, "Metal", GREEN)
    pts = curved(g, (0, -16, 560), (0, -40, 860), (0, -330, 884), 16, 11)                     # towards the truss
    g.beam((0, -16, 884), (0, -340, 884), 16, 10, "Metal", GREEN)
    for p in pts[1:-1]:
        g.beam(p, (0, p.y, 884), 5, 5, "Metal", GREEN)


def truss(g):
    """Lattice girder across the hall (along y), 30 m, with riveted chords."""
    half, z0, z1 = 1500, 900, 1010
    for z in (z0, z1):
        g.box((0, 0, z), (26, 2 * half, 14), "Metal", GREEN, 1.5)
    n = 24
    step = 2 * half / n
    for i in range(n):
        y = -half + i * step
        up = i % 2 == 0
        g.beam((0, y, z0 + 6 if up else z1 - 6), (0, y + step, z1 - 6 if up else z0 + 6), 9, 8, "Metal", GREEN)
        g.box((0, y, (z0 + z1) / 2), (12, 7, z1 - z0), "Metal", GREEN)
        g.box((0, y, z0 + 13), (20, 30, 16), "Metal", GREEN_LT)
    for s in (-1, 1):
        g.rivets((s * 8, -half, z0 - 7), (s * 8, half, z0 - 7), 40, (0, 0, -1), r=2.2)


def roof(g, w):
    """Sawtooth glazing bars between two trusses, w along x: no pane, so sky and sun come through unfiltered."""
    half, z0, z1 = 1500, 1016, 1300
    a, b = -w / 2, w / 2
    for i in range(31):
        y = -half + i * half / 15
        big = i % 5 == 0
        g.beam((a, y, z0), (b, y, z1), 13 if big else 5, 22 if big else 6, "Metal", GREEN)
        if big:
            g.beam((b, y, z0), (b, y, z1), 13, 13, "Metal", GREEN)
            g.beam((0, y, z0 - 4), (b, y, (z0 + z1) / 2), 8, 8, "Metal", GREEN)
    for u in (0.0, 0.2, 0.4, 0.6, 0.8, 1.0):
        inner = 0 < u < 1
        g.box((a + w * u, 0, z0 + (z1 - z0) * u), (6 if inner else 16, 2 * half, 8 if inner else 14), "Metal", GREEN)
    # Slightly tinted glazing on the inclined lights. Keep the vertical vents open.
    for i in range(6):
        y = -half + 500*i
        g.face([(a,y,z0),(a,y+500,z0),(b,y+500,z1),(b,y,z1)], (1,0,-1),
               "Skylight", (0.80 + 0.03*(i%3), 0.92, 1.0))
    for z in (z0 + 95, z0 + 190):
        g.box((b, 0, z), (5, 2 * half, 6), "Metal", GREEN)
    g.box((b - 10, 0, z1 + 10), (60, 2 * half + 40, 5), "Metal", IRON)
    for s in (-1, 1):                                                                         # gutters on the walls
        g.box((0, s * (half + 20), z0 - 60), (w, 60, 120), "Metal", GREEN, 2)


def arcade(g):
    """Stone end wall, 30 m along y, five arches closed by iron railings; inner face on x = 0, outside is -x."""
    half, bays, deep = 1500, 5, 100
    span = 2 * half / bays
    pier_w, spring, rise, top = 120, 300, 215, 640
    n = (16, 12, 8)[g.d]
    op = span - pier_w
    for i in range(bays + 1):
        y = -half + i * span
        y0, y1 = max(y - pier_w / 2, -half), min(y + pier_w / 2, half)
        c, s = (y0 + y1) / 2, y1 - y0
        for k in range(5):
            in_ = 0 if k % 2 else 3
            g.box((-deep / 2, c, 66 + 47 * k), (deep - in_, s - in_, 46.2), "Stone", WHITE if k % 2 else PALE, 2.5)
        g.box((-deep / 2, c, 21), (deep + 8, s + 8, 42), "Stone", PALE, 4)
        g.box((-deep / 2, c, spring - 10), (deep + 10, s + 12, 20), "Stone", WHITE, 4)
    for i in range(bays):
        c = -half + (i + 0.5) * span
        pts = arch(op, spring, rise, n)
        for (a, z), (b, w) in zip(pts, pts[1:]):
            for x, sx in ((0, 1), (-deep, -1)):
                g.face([(x, c + a, z), (x, c + b, w), (x, c + b, top), (x, c + a, top)], (sx, 0, 0), "Stone", PALE)
            g.face([(0, c + a, z), (0, c + b, w), (-deep, c + b, w), (-deep, c + a, z)], (0, -(a + b), -20), "Stone", DARK, True)
        k = n + 1
        for j in range(k):                                                                     # archivolt blocks
            a0, a1 = math.pi * j / k + 0.006, math.pi * (j + 1) / k - 0.006
            out, proud = (44, 9) if j == k // 2 else (30, 5)
            ring = [(-(op / 2 + e) * math.cos(a), spring + (rise + e) * math.sin(a)) for a, e in ((a0, 0), (a1, 0), (a1, out), (a0, out))]
            my, mz = sum(p[0] for p in ring) / 4, sum(p[1] for p in ring) / 4
            g.face([(proud, c + y, z) for y, z in ring], (1, 0, 0), "Stone", WHITE)
            for p, q in zip(ring, ring[1:] + ring[:1]):
                g.face([(proud, c + p[0], p[1]), (proud, c + q[0], q[1]), (0, c + q[0], q[1]), (0, c + p[0], p[1])],
                       (0, (p[0] + q[0]) / 2 - my, (p[1] + q[1]) / 2 - mz), "Stone", WHITE)
        for o in (-1, 1):
            y = c + o * op / 2
            for x, sx in ((0, 1), (-deep, -1)):
                g.face([(x, y, spring), (x, y + o * pier_w / 2, spring), (x, y + o * pier_w / 2, top), (x, y, top)], (sx, 0, 0), "Stone", PALE)
        # railing: closes the arch exactly where the gameplay wall stands
        g.box((-20, c, 8), (30, op, 16), "Stone", PALE, 2)
        for z in (30, 190):
            g.box((-20, c, z), (5, op, 7), "Metal", GREEN)
        bars = 24
        for j in range(bars):
            g.box((-20, c - op / 2 + (j + 0.5) * op / bars, 118), (3.4, 3.4, 204), "Metal", GREEN)
        for j in range(-1, 2):
            g.box((-20, c + j * op / 4, 116), (9, 9, 224), "Metal", GREEN_LT, 1)
    g.box((-deep / 2, 0, top + 14), (deep + 26, 2 * half, 28), "Stone", WHITE, 5)
    g.box((-deep / 2, 0, top + 44), (deep, 2 * half, 32), "Stone", PALE, 2)
    g.box((-deep / 2, 0, top + 70), (deep + 36, 2 * half, 20), "Stone", WHITE, 5)
    for i in range(50 if g.d < 2 else 0):
        g.box((6, -half + 30 + i * 60, top + 50), (14, 24, 18), "Stone", WHITE, 0, skip="-x")


def canopy(g):
    """Plank canopy of 5 m along x, hung on the wall (the wall is y = 0, the canopy at -y): nothing below 2.7 m."""
    d, zw, ze = 250, 478, 424
    rot = Matrix.Rotation(math.atan2(zw - ze, d), 3, "X")
    c, slope = V((0, -d / 2, (zw + ze) / 2)), math.hypot(d, zw - ze)
    g.box(c, (500, slope, 5), "Wood", WHITE, 0, rot)
    g.box(c + V((0, 0, 8)), (504, slope + 8, 6), "Metal", IRON, 0, rot)
    for x in (-246, -125, 0, 125, 246):
        main = x != 125 and x != -125
        w = (14 if x == 0 else 8) if main else 8
        g.beam((x, 0, zw - 12), (x, -d, ze - 12), w, 20 if main else 12, "Metal" if main else "Wood", GREEN if main else DARK)
    for y in (-60, -125, -190):
        g.box((0, y, ze + (zw - ze) * (d + y) / d - 7), (500, 7, 9), "Wood", DARK)
    g.box((0, -d, ze - 6), (500, 9, 30), "Metal", GREEN, 1.5)
    g.rivets((-240, -d - 4.5, ze - 14), (240, -d - 4.5, ze - 14), 20, (0, -1, 0))
    g.box((0, -4, zw - 14), (500, 8, 22), "Metal", GREEN, 1)
    curved(g, (0, -5, 285), (0, -18, zw - 30), (0, -d + 12, ze - 22), 10, 8)
    g.box((0, -4, 290), (18, 8, 40), "Metal", GREEN_LT, 1)


def pendant(g, x=0, y=0, z=0):
    """Enamel hanging lamp, origin at its ceiling fixing."""
    seg = (20, 14, 10)[g.d]
    c = (x, y, z - 60)
    g.tube([(x, y, z), (x, y, z - 34)], 1.4, "Metal", BLACK)
    g.lathe(c, [(0, 34), (6, 33), (7, 22), (14, 18), (27, 5), (29, 0), (30, -2)], "Metal", (0.028, 0.045, 0.042), seg=seg, out=-1)
    g.lathe(c, [(7, 17), (14, 15), (27, 3), (30, -2)], "Metal", CREAM, seg=seg)
    g.lathe(c, [(0, -8), (6, -6), (9, 0), (8, 8), (4, 15)], "Lamp", WHITE, seg=10)
    g.lathe(c, [(26, 4), (0, 4.2)], "Lamp", (0.6, 0.6, 0.6), seg=seg, out=-1)


def floor(g):
    for i in range(-3, 3):
        for j in range(-2, 2):
            x, y = i * 700, j * 800
            g.face([(x, y, 0), (x + 700, y, 0), (x + 700, y + 800, 0), (x, y + 800, 0)], (0, 0, 1), "Slabs")
    g.box((0, 0, -20), (4200, 3200, 39.5), "Stone", DARK, skip="+z")


def track(g):
    """4.8 m of rails sunk in the floor, along x."""
    for s in (-1, 1):
        y = s * 75
        g.box((0, y, 0.4), (480, 22, 0.9), "Stone", (0.26, 0.24, 0.22), skip="-z")
        g.box((0, y, 1.0), (480, 7, 1.6), "Metal", STEEL, 0.5, skip="-z")
        g.box((0, y - s * 6, 0.9), (480, 3.5, 0.5), "Metal", BLACK, skip="-z")
        for x in range(-200, 201, 80) if g.d < 2 else ():
            g.box((x, y, 0.95), (16, 20, 0.5), "Metal", IRON, skip="-z")


def drain(g):
    """Two metres of iron grate between stone kerbs, along x, 46 wide, flush with the floor."""
    for s in (-1, 1):
        for x in (-50, 50):
            g.box((x, s * 19, 0.7), (99, 9, 1.5), "Stone", WHITE, 0.6, skip="-z")
    g.box((0, 0, 0.2), (200, 29, 0.4), "Metal", (0.006, 0.006, 0.006), skip="-z")
    for s in (-1, 0, 1):
        g.box((0, s * 13, 0.8), (200, 3, 1.0), "Metal", IRON, skip="-z")
    n = (40, 25, 12)[g.d]
    for i in range(n):
        g.box((-100 + (i + 0.5) * 200 / n, 0, 0.7), (1.9, 27, 0.8), "Metal", IRON, skip="-z")


# --------------------------------------------------------------------------------------------------------- cover

def shield(g, length):
    """Spawn shield, 100 x length x 300 along y: brick between stone piers."""
    g.box((0, 0, 150), (96, length - 4, 300), "Brick", skip="-z")
    g.box((0, 0, 28), (104, length, 56), "Stone", PALE, 4, skip="-z")
    g.box((0, 0, 62), (100, length - 1, 12), "Stone", WHITE, 2.5)
    for s in (-1, 1):
        for k in range(5):
            w = 34 if k % 2 else 26
            g.box((0, s * (length / 2 - w / 2), 92 + k * 47), (101, w, 46), "Stone", WHITE if k % 2 else PALE, 2)
    g.box((0, 0, 226), (103, length - 2, 14), "Stone", WHITE, 3)


def pier(g, size, height, band):
    """Square brick pier with stone base, quoins and cap."""
    g.box((0, 0, height / 2), (size - 8, size - 8, height), "Brick", skip="-z")
    g.box((0, 0, 24), (size, size, 48), "Stone", PALE, 4, skip="-z")
    g.box((0, 0, 54), (size - 3, size - 3, 12), "Stone", WHITE, 3)
    g.box((0, 0, height - 13), (size, size, 26), "Stone", WHITE, 4)
    for sx in (-1, 1):
        for sy in (-1, 1):
            for z in (95, 165, 235):
                g.box((sx * (size / 2 - 11), sy * (size / 2 - 11), z), (20, 20, 34), "Stone", PALE, 2.5)
    for yaw in (0, 90, 180, 270) if band else ():
        g.at(yaw=yaw)
        g.box((0, -size / 2 + 5, 75), (size - 6, 4, 20), "Metal", BLACK)
        hazard(g, -size / 2 + 4, size / 2 - 4, 66, 84, -size / 2 + 2.6, -1, 15)
    g.at()


def crate(g, size, height):
    """Framed plank crate with iron corners."""
    g.box((0, 0, height / 2), (size - 8, size - 8, height - 4), "Wood", WHITE, 0, swap=True, skip="-z")
    h = size / 2
    for yaw in (0, 90, 180, 270):
        g.at(yaw=yaw)
        for z in (8, height - 8):
            g.box((0, -h + 4, z), (size, 8, 16), "Wood", (0.80, 0.78, 0.74), 1.2, swap=True)
        for x in (-h + 8, h - 8):
            g.box((x, -h + 3.5, height / 2), (16, 7, height - 32), "Wood", (0.72, 0.70, 0.66), 1.2)
        g.beam((-h + 18, -h + 2.6, 18), (h - 18, -h + 2.6, height - 18), 5, 14, "Wood", (0.70, 0.68, 0.64))
        for z in (12, height - 12):
            g.box((-h + 5, -h + 5, z), (11, 11, 24), "Metal", IRON, 0.8)
            g.rivets((-h + 7, -h - 0.5, z - 7), (-h + 7, -h - 0.5, z + 7), 7, (0, -1, 0), STEEL, 1.2)
        g.box((0, -h + 14, height - 2), (size - 16, 22, 4), "Wood", (0.75, 0.72, 0.68), 0.8, swap=True)
    g.at()


def cabinet(g):
    """100 x 80 x 110 green steel tool chest."""
    g.box((0, 0, 57), (98, 76, 102), "Metal", (0.06, 0.10, 0.045), 3)
    g.box((0, 0, 4), (94, 72, 8), "Metal", BLACK)
    for s in (-1, 1):
        for x in (-24, 24):
            g.box((x, s * 38.4, 50), (44, 2, 78), "Metal", (0.075, 0.125, 0.055), 1)
            g.box((x - math.copysign(16, x), s * 40, 58), (3, 3, 18), "Metal", STEEL, 0.5)
        hazard(g, -46, 46, 94, 103, s * 38.6, s, 8)


def load(g, sx, sy, height):
    """Boxes strapped on a pallet, filling sx x sy x height."""
    for y in (-sy / 2 + 8, 0, sy / 2 - 8):
        g.box((0, y, 5), (sx, 14, 10), "Wood", DARK)
    g.box((0, 0, 12), (sx, sy, 4), "Wood", (0.7, 0.68, 0.64))
    rng, levels = random.Random(int(sx * 7 + sy)), 2 if height > 120 else 1
    nx, ny = (3, 2) if sx > sy else (2, 3)
    h = (height - 14) / levels
    for k in range(levels):
        for i in range(nx):
            for j in range(ny):
                c = ((i + 0.5 - nx / 2) * sx / nx, (j + 0.5 - ny / 2) * sy / ny, 14 + h * (k + 0.5))
                t = rng.uniform(0.70, 1.0)
                g.box(c, (sx / nx - 1.5, sy / ny - 1.5, h - 1), "Wood", (t, t * 0.97, t * 0.92), 1.5, swap=(i + j) % 2 == 0)
    for i in range(nx):
        x = (i + 0.5 - nx / 2) * sx / nx
        for s in (-1, 1):
            g.box((x, s * sy / 2, 14 + (height - 14) / 2), (4, 1.2, height - 14), "Metal", IRON)
        g.box((x, 0, height), (4, sy, 1.2), "Metal", IRON)


def barrel(g, col):
    g.lathe((0, 0, 0), [(27, 0), (29, 0), (29.5, 2), (28.5, 5), (28.5, 28), (30, 30), (28.5, 32), (28.5, 58), (30, 60),
                        (28.5, 62), (28.5, 85), (29.5, 88), (29, 90), (27, 87), (0, 87)], "Metal", col, seg=(24, 16, 12)[g.d])
    g.lathe((14, 0, 87), [(4, 0), (4, 2), (0, 2)], "Metal", STEEL, seg=8)


def street_lamp(g):
    """Cast-iron post, 4.5 m high, arm towards +y."""
    g.lathe((0, 0, 0), [(16, 0), (16, 22), (12, 26), (9, 60), (11, 64), (8, 68), (6.5, 300), (8.5, 304), (6, 310), (5, 450), (0, 456)], "Metal", GREEN)
    curved(g, (0, 0, 360), (0, 12, 452), (0, 112, 448), 4, 5)
    g.beam((0, 0, 446), (0, 118, 450), 4, 5, "Metal", GREEN)
    pendant(g, 0, 115, 462)


# --------------------------------------------------------------------------------------------------------- booth

def booth(g):
    """Signal platform: 400 x 400 x 150 masonry deck with slab top, kerbs and a worn yellow nosing."""
    g.box((0, 0, 154), (410, 410, 8), "Slabs", WHITE, 1.5)
    g.box((0, 0, 71), (390, 390, 142), "Brick", skip="-z+z")
    g.box((0, 0, 24), (400, 400, 48), "Stone", PALE, 4, skip="-z")
    for x in (-180, 180):
        for y in (-180, 180):
            for z in (72, 118):
                g.box((x, y, z), (40, 40, 45), "Stone", WHITE, 3)

    for yaw in (0, 90, 180, 270):
        g.at(yaw=yaw)
        for i in range(4):
            g.box((-150 + i * 100, -187, 143), (99, 27, 15), "Stone", WHITE, 2.5)
        g.box((0, -201, 153), (400, 6, 7), "Metal", YELLOW, 1)
    g.at()


def ramp(g):
    """Masonry ramp dressing the gameplay plate (500 x 200 x 20, pitch 17.46), origin at the plate's centre."""
    a = math.radians(17.46)
    run, low = 250 * math.cos(a), -250 * math.sin(a)
    lift = 10 / math.cos(a) + 0.6                                                              # top face of the plate

    def top(x):
        return x * math.tan(a) + lift
    x0, x1, base = -run - 3, run, low - 1
    for s in (-1, 1):
        g.face([(x0, s * 99, base), (x1, s * 99, base), (x1, s * 99, top(x1) - 8), (x0, s * 99, top(x0) - 8)], (0, s, 0), "Brick")
    n = 6
    for i in range(n):
        p = [(x, top(x)) for x in (x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n)]
        g.face([(p[0][0], -84, p[0][1]), (p[1][0], -84, p[1][1]), (p[1][0], 84, p[1][1]), (p[0][0], 84, p[0][1])], (0, 0, 1), "Slabs")
        for s in (-1, 1):
            g.beam((p[0][0], s * 92, p[0][1] - 6), (p[1][0] - 0.8, s * 92, p[1][1] - 6), 18, 14, "Stone", WHITE, 2)
    g.face([(x0, -99, base), (x0, 99, base), (x0, 99, top(x0)), (x0, -99, top(x0))], (-1, 0, 0), "Stone", PALE)
    strips = (22, 14, 8)[g.d]
    for i in range(strips):                                                                     # grip strips
        x = x0 + (x1 - x0) * (i + 0.5) / strips
        g.beam((x, -80, top(x)), (x, 80, top(x)), 3, 1.2, "Metal", IRON)


def parapet(g):
    """40 x 300 x 250 parapet at the edge of the platform, with a yellow hand rail."""
    g.box((0, 0, 110), (38, 298, 220), "Brick", skip="-z")
    g.box((0, 0, 24), (44, 302, 48), "Stone", PALE, 3, skip="-z")
    for i in range(3):
        g.box((0, -100 + i * 100, 226), (42, 99, 14), "Stone", WHITE, 3)
    g.tube([(0, -138, 232), (0, -138, 243), (0, -134, 247), (0, 134, 247), (0, 138, 243), (0, 138, 232)], 3.2, "Metal", YELLOW)
    for y in (-70, 0, 70):
        g.box((0, y, 239), (3.5, 3.5, 14), "Metal", GREEN)


def shelter(g):
    """Plank roof of the platform on four green columns (origin on the platform centre, floor level)."""
    for x in (-185, 185):
        for y in (-185, 185):
            g.box((x, y, 160), (22, 22, 20), "Stone", WHITE, 2)
            g.box((x, y, 290), (13, 13, 260), "Metal", GREEN, 1.5)
            g.box((x, y, 405), (20, 20, 12), "Metal", GREEN_LT, 1.5)
            for dx, dy in ((-math.copysign(1, x), 0), (0, -math.copysign(1, y))):
                curved(g, (x, y, 335), (x + dx * 8, y + dy * 8, 398), (x + dx * 95, y + dy * 95, 408), 6, 6)
    for x in (-185, 0, 185):
        g.box((x, 0, 414), (14, 452, 16), "Metal", GREEN, 1.5)
    for y in (-185, 185):
        g.box((0, y, 414), (452, 12, 14), "Metal", GREEN, 1.5)
    for i in range(7):
        g.box((0, -210 + i * 70, 423), (452, 8, 7), "Wood", DARK)
    g.box((0, 0, 428), (460, 460, 5), "Wood")
    g.box((0, 0, 433), (464, 464, 5), "Metal", IRON, 1)
    for yaw in (0, 90, 180, 270):
        g.at(yaw=yaw)
        g.box((0, -231, 424), (466, 5, 26), "Metal", GREEN, 1)
        g.rivets((-225, -233.5, 418), (225, -233.5, 418), 18, (0, -1, 0))
    g.at()


# ------------------------------------------------------------------------------------------------- crane, engine

def crane(g):
    """Orange gantry across the hall: legs inside the wall column boxes (60 x 40 up to 5 m), bridge above 6 m."""
    fine = g.d < 2
    for x in (-250, 250):
        for s in (-1, 1):
            y = s * 1480
            g.box((x, y, 40), (60, 40, 80), "Stone", WHITE, 4, skip="-z")
            g.box((x, y, 98), (58, 38, 36), "Metal", BLACK, 1)
            hazard(g, x - 28, x + 28, 81, 115, y - s * 19.4, -s, 15)
            for e in (-1, 1):
                g.rect_x(x + e * 29.4, y, 82, 34, 32, "Metal", YELLOW, e)
            secs = [(116, 27, 1463, 1497), (300, 28, 1462, 1497), (500, 34, 1458, 1497), (625, 42, 1370, 1497)]
            for (za, wa, ia, oa), (zb, wb, ib, ob) in zip(secs, secs[1:]):
                lo = [(x - wa, s * ia, za), (x + wa, s * ia, za), (x + wa, s * oa, za), (x - wa, s * oa, za)]
                hi = [(x - wb, s * ib, zb), (x + wb, s * ib, zb), (x + wb, s * ob, zb), (x - wb, s * ob, zb)]
                for k, out in enumerate(((0, -s, 0), (1, 0, 0), (0, s, 0), (-1, 0, 0))):
                    g.face([lo[k], lo[(k + 1) % 4], hi[(k + 1) % 4], hi[k]], out, "Metal", ORANGE)
                for e in (-1, 1):
                    g.rivets((x + e * (wa - 7), s * (ia - 0.5), za + 8), (x + e * (wb - 7), s * (ib - 0.5), zb - 8), 18, (0, -s, 0), ORANGE)
            for z in (300, 497):
                g.box((x, s * 1478, z), (62, 40, 10), "Metal", ORANGE, 1.5)
            rungs, pitch = (17, 24) if fine else (9, 48)
            for i in range(rungs):                                                              # ladder, out of reach
                g.box((x + 46, s * 1470, 250 + i * pitch), (3, 34, 3), "Metal", YELLOW)
            for o in (-17, 17):
                g.box((x + 46, s * 1470 + o, 440), (4, 4, 400), "Metal", YELLOW)
    for s in (-1, 1):                                                                           # end carriages
        g.box((0, s * 1435, 660), (640, 110, 80), "Metal", ORANGE, 4)
        hazard(g, -316, 316, 626, 694, s * 1379.4, -s, 30)
        for e in (-1, 1):
            curved(g, (e * 222, s * 1470, 470), (e * 205, s * 1450, 600), (e * 80, s * 1435, 622), 16, 12, ORANGE)
    for x in (-120, 120):                                                                       # box girders
        g.box((x, 0, 675), (52, 2780, 120), "Metal", ORANGE, 3)
        for z in (614, 737):
            g.box((x, 0, z), (70, 2780, 8), "Metal", ORANGE, 1.5)
        for i in range(27 if fine else 14):
            for e in (-1, 1):
                g.box((x + e * 29, -1300 + i * (100 if fine else 200), 675), (8, 6, 116), "Metal", ORANGE)
        for e in (-1, 1):
            g.rivets((x + e * 30, -1380, 609.8), (x + e * 30, 1380, 609.8), 40, (0, 0, -1), ORANGE, 2.2)
        g.box((x, 0, 744), (8, 2760, 7), "Metal", STEEL)
        o = math.copysign(52, x)
        g.box((x + o, 0, 738), (52, 2700, 4), "Metal", IRON)
        rail = x + o * 1.5
        for z in (790, 842):
            g.box((rail, 0, z), (4.5, 2700, 4.5), "Metal", YELLOW)
        for i in range(19):
            g.box((rail, -1350 + i * 150, 790), (4.5, 4.5, 104), "Metal", YELLOW)
        for y in (-900, -300, 300, 900):
            g.box((x, y, 606), (30, 74, 9), "Metal", IRON, 1)
            g.box((x, y, 601), (24, 66, 3), "Lamp", WHITE)
    # Gusset plates, service boxes and festoon cable along the maintenance walkway.
    for side in (-1, 1):
        for y in (-1150, 1150):
            g.box((side * 146, y, 790), (72, 110, 96), "Metal", ORANGE, 4)
            g.box((side * 183, y, 790), (4, 97, 82), "Metal", IRON, 1)
            g.box((side * 186, y, 790), (4, 92, 77), "Metal", ORANGE, 1)
            for s in (-1, 1):
                g.rivets((side * 188, y + s*39, 758), (side * 188, y + s*39, 820), 28, (side, 0, 0), IRON, 2)
        for y in range(-1200, 1300, 300):
            g.box((side * 154, y, 638), (5, 26, 40), "Metal", ORANGE, 1)
            g.rivets((side * 156.5, y-8, 632), (side * 156.5, y+8, 632), 14, (side, 0, 0), IRON, 2)
        if fine:
            for j in range(9):
                g.tube([(side*167, -1350+j*300+50*i, 734-30*math.sin(math.pi*i/6))
                        for i in range(7)], 1.8, "Metal", BLACK, seg=5)
    # trolley, drum, ropes and hook block
    g.box((0, 260, 768), (330, 190, 30), "Metal", ORANGE, 4)
    g.box((-60, 260, 822), (110, 120, 78), "Metal", IRON, 5)
    g.lathe((20, 260, 815), [(0, 0), (34, 0), (34, 8), (26, 8), (26, 92), (34, 92), (34, 100), (0, 100)], "Metal", STEEL, axis="x")
    for x in (-24, -10, 10, 24):
        g.box((x, 260, 600), (2.4, 2.4, 330), "Metal", BLACK)
    g.box((0, 260, 430), (64, 26, 56), "Metal", YELLOW, 5)
    for s in (-1, 1):
        hazard(g, -27, 27, 408, 452, 260 + s * 13.4, s, 12)
        g.lathe((0, 260 + s * 13, 452), [(20, 0), (20, s * 5), (0, s * 5)], "Metal", IRON, axis="y", out=s)
    g.tube([(0, 260, 404), (0, 260, 384), (9, 260, 372), (13, 260, 356), (6, 260, 342), (-8, 260, 340), (-16, 260, 350), (-15, 260, 362)], 5, "Metal", IRON)


def engine(g):
    """Short two-cab diesel shunter filling the 600 x 244 x 259 container box, along x."""
    prof = [(-119, 66), (-119, 136), (-119, 141), (-119, 200), (-112, 224), (-92, 243), (-55, 254), (0, 258),
            (55, 254), (92, 243), (112, 224), (119, 200), (119, 141), (119, 136), (119, 66)]
    cols = [LOCO, YELLOW, CREAM, CREAM, IRON, IRON, IRON, IRON, IRON, IRON, CREAM, CREAM, YELLOW, LOCO]
    secs = [(-297, 0.90, 0.93), (-284, 0.97, 0.98), (-255, 1.0, 1.0), (255, 1.0, 1.0), (284, 0.97, 0.98), (297, 0.90, 0.93)]
    rings = [[(x, y * w, 66 + (z - 66) * h) for y, z in prof] for x, w, h in secs]
    for a, b in zip(rings, rings[1:]):
        for i in range(len(prof) - 1):
            q = [a[i], a[i + 1], b[i + 1], b[i]]
            m = sum((V(p) for p in q), V((0, 0, 0))) / 4
            g.face(q, (m.x * 0.02, m.y, (m.z - 150) if 3 <= i <= 10 else 0), "Metal", cols[i], 3 <= i <= 10)
    # Raised seams follow the barrel roof rather than cutting across the vents.
    for x in (-250, -168, -116, 0, 116, 168, 250):
        g.tube([(x, y*1.005, z+0.4) for y,z in prof[3:12]], 1.25, "Metal", BLACK, seg=6)
    edge = 119 * 0.90
    for e, r in ((-1, rings[0]), (1, rings[-1])):
        x = r[0][0]
        for k in range(8):                                                                       # chevron nose
            y0, y1 = -edge + k * edge / 4, -edge + (k + 1) * edge / 4
            v0, v1 = (84 + 47 * abs(y) / edge for y in (y0, y1))
            g.face([(x, y0, 66), (x, y1, 66), (x, y1, v1), (x, y0, v0)], (e, 0, 0), "Metal", LOCO)
            g.face([(x, y0, v0), (x, y1, v1), (x, y1, v1 + 6), (x, y0, v0 + 6)], (e, 0, 0), "Metal", YELLOW)
            g.face([(x, y0, v0 + 6), (x, y1, v1 + 6), (x, y1, 180), (x, y0, 180)], (e, 0, 0), "Metal", CREAM)
        g.face([(x, -edge, 180)] + [p for p in r if p[2] > 181] + [(x, edge, 180)], (e, 0, 0), "Metal", CREAM)
        # Rolled visor, running board, centre coupling and paired hose loops.
        g.box((x, 0, 214), (11, 177, 4), "Metal", IRON, 1.5)
        g.box((x, 0, 69), (10, 227, 5), "Metal", STEEL, 1.4)
        g.box((x, 0, 48), (13, 30, 30), "Metal", IRON, 3)
        g.box((x + e*5, 0, 48), (6, 21, 17), "Metal", BLACK, 2)
        for s in (-1, 1):
            if g.d < 2:
                g.tube([(x, s*27, 55), (x+e*5, s*27, 34), (x+e*5, s*35, 21),
                        (x+e*5, s*44, 26), (x, s*50, 50)], 2.8, "Metal", BLACK)
                g.lathe((x, s*27, 55), [(5, 0), (5, e*5), (0, e*5)], "Metal", YELLOW, axis="x", out=e)
                g.rivets((x, s*12, 157), (x, s*92, 157), 14, (e, 0, 0), IRON, 1.1)
            g.box((x + e * 0.5, s * 46, 188), (4, 80, 44), "Metal", BLACK, 1)                   # windscreens
            g.box((x + e * 2, s * 46, 188), (2.4, 72, 36), "Glass")
            g.beam((x + e * 4, s * 20, 170), (x + e * 4, s * 54, 199), 1.6, 1.6, "Metal", BLACK)
            g.lathe((x, s * 72, 112), [(13, 0), (13, e * 5), (10.5, e * 5), (10, e * 2)], "Metal", STEEL, axis="x", out=e)
            g.lathe((x, s * 72, 112), [(10.5, e * 3), (0, e * 3.6)], "Lamp", WHITE, axis="x", out=e)
            g.lathe((x - e * 4, s * 80, 56), [(9, 0), (9, e * 2), (19, e * 3), (19, e * 6), (0, e * 7)], "Metal", IRON, axis="x", out=e)
            g.tube([(x, s * 99, 72), (x + e * 3, s * 99, 72), (x + e * 3, s * 99, 160), (x, s * 99, 160)], 1.7, "Metal", YELLOW)
            g.tube([(x, s * 8, 152), (x + e * 3, s * 8, 152), (x + e * 3, s * 90, 152), (x, s * 90, 152)], 1.5, "Metal", YELLOW)
        g.box((x - e * 5, 0, 56), (14, 236, 24), "Metal", BLACK, 2)
        for k in range(10):
            g.rect_x(x + e * 2.2, -104.4 + k * 23.2, 46, 23.2, 20, "Metal", YELLOW if k % 2 else BLACK, e)
    for s in (-1, 1):
        for e in (-1, 1):
            # Cab waist panels, rain gutters, step nosings and inset door hardware.
            g.box((e*212, s*119, 147), (71, 4, 3), "Metal", STEEL, 0.6)
            g.box((e*190, s*119, 201), (133, 6, 3), "Metal", IRON, 0.7)
            g.box((e*214, s*119, 104), (66, 2, 48), "Metal", BLACK, 0.9)
            g.box((e*214, s*120, 104), (63, 2, 45), "Metal", LOCO, 0.9)
            if g.d < 2:
                for z in (18, 36, 54):
                    g.box((e*144, s*119, z), (38, 2, 2), "Metal", YELLOW)
                for z in (95, 155, 192):
                    g.box((e*160, s*121, z), (5, 3, 10), "Metal", IRON, 1)
                g.tube([(e*134, s*119, 151), (e*134, s*123, 151), (e*146, s*123, 151),
                        (e*146, s*119, 151)], 1.2, "Metal", STEEL)
                for z in (86, 122):
                    g.rivets((e*188, s*121, z), (e*240, s*121, z), 13, (0,s,0), GREEN_LT, 1.2)
            g.box((e * 214, s * 119, 172), (66, 3, 44), "Metal", BLACK, 1)                      # cab windows
            for o in (-16, 16):
                g.box((e * 214 + o, s * 120.2, 172), (28, 2, 36), "Glass")
            for o in (-16, 16):
                g.box((e * 144 + o, s * 119.3, 138), (2, 1.6, 136), "Metal", BLACK)             # door seams
            g.box((e * 144, s * 119.3, 206), (32, 1.6, 2), "Metal", BLACK)
            g.box((e * 144, s * 119.6, 180), (20, 2, 28), "Glass")
            for o in (-21, 21):
                g.tube([(e * 144 + o, s * 119, 92), (e * 144 + o, s * 122, 92), (e * 144 + o, s * 122, 196), (e * 144 + o, s * 119, 196)], 1.5, "Metal", YELLOW)
                g.box((e * 144 + o, s * 117, 36), (3, 4, 60), "Metal", YELLOW)
            for z in (18, 36, 54):
                g.box((e * 144, s * 112, z), (40, 14, 3), "Metal", IRON)
        for c, w in ((-62, 92), (46, 104)):                                                     # radiator louvres
            g.box((c, s * 119, 138), (w, 3, 104), "Metal", BLACK, 1)
            n = (13, 9, 6)[g.d]
            for k in range(n):
                g.box((c, s * 120.5, 92 + (k + 0.5) * 92 / n), (w - 8, 3.4, 2.6), "Metal", IRON, 0, Matrix.Rotation(s * 0.5, 3, "X"))
            for o in (-w / 2, 0, w / 2):
                g.box((c + o, s * 120.5, 138), (4, 3.6, 106), "Metal", IRON, 0.5)
        g.rivets((-250, s * 119, 79), (250, s * 119, 79), 20, (0, s, 0), LOCO, 1.3)
        g.rivets((-250, s * 119, 209), (-95, s * 118, 209), 20, (0, s, 0), CREAM, 1.3)
        g.box((0, s * 116, 58), (580, 10, 16), "Metal", IRON, 2)
        for e in (-1, 1):                                                                        # bogies
            for x in (126, 222):
                g.lathe((e * x, s * 88, 42), [(44, -s * 4), (44, 0), (41, 0), (41, s * 9), (36, s * 9), (34, s * 5), (14, s * 6), (12, s * 9), (0, s * 8)],
                        "Metal", IRON, axis="y", seg=(24, 16, 12)[g.d], out=s)
                g.box((e * x, s * 103, 42), (26, 12, 24), "Metal", BLACK, 3)
            if g.d < 2:
                for dx in (-24, 24):
                    g.lathe((e*174+dx, s*111, 21), [(7,0), (7,27), (0,27)], "Metal", BLACK)
                    for z in range(23, 48, 5):
                        g.lathe((e*174+dx,s*111,z), [(7,0),(9,1),(9,3),(7,4)], "Metal", IRON, seg=8)
                for dx in (126, 222):
                    g.lathe((e*dx,s*109,42), [(10,0),(10,s*4),(8,s*6),(0,s*6)], "Metal", STEEL, axis="y", out=s)
            g.box((e * 174, s * 101, 46), (168, 8, 14), "Metal", BLACK, 2)
            g.box((e * 174, s * 101, 30), (46, 10, 24), "Metal", BLACK, 3)
        g.box((0, s * 92, 34), (150, 36, 44), "Metal", IRON, 6)
    g.box((0, 0, 32), (584, 168, 63), "Metal", BLACK)
    g.box((0, 0, 63), (590, 233, 9), "Metal", IRON)
    g.box((0, 0, 260), (503, 94, 7), "Metal", IRON, 2)
    for x in (-70, 50):                                                                          # roof fans and hatches
        g.lathe((x, 0, 254), [(36, 0), (36, 10), (32, 11), (30, 8), (0, 8)], "Metal", BLACK)
        blades = 8 if g.d < 2 else 4
        for k in range(blades):
            g.box((x, 0, 264), (64, 2, 1.5), "Metal", STEEL, 0, Matrix.Rotation(k * math.pi / blades, 3, "Z"))
    for x in (-190, 190):
        g.box((x, 0, 256), (70, 90, 7), "Metal", IRON, 3)


def town(g):
    """Far view through the arcades, towards -x: square, trees, houses, hills. Origin on the end wall axis."""
    rng = random.Random(7)
    g.face([(-120, -9000, -6), (-16000, -14000, -6), (-16000, 14000, -6), (-120, 9000, -6)], (0, 0, 1), "Slabs", (0.85, 0.82, 0.76))
    for k in range(5):
        g.box((-900 - k * 10, -2600 + k * 1300, 20), (60, 900, 52), "Stone", PALE, 4)
    for i in range(46):
        x, y = -rng.uniform(1700, 5200), rng.uniform(-5200, 5200)
        h, r = rng.uniform(420, 900), rng.uniform(95, 190)
        if rng.random() < 0.45:                                                                  # poplar
            r, h = r * 0.55, h * 1.35
        shade = rng.uniform(0.7, 1.25)
        green = (0.10 * shade, 0.22 * shade, 0.035 * shade)
        g.tube([(x, y, -5), (x, y, h * 0.35)], 11, "Wood", DARK, seg=6)
        seg, rows, rings = 9, 5, []                                                               # same tree on every level
        for j in range(rows + 1):
            t = j / rows
            rr = r * math.sin(math.pi * min(0.97, 0.06 + t * 0.94)) ** 0.75
            rings.append([(x + rr * math.cos(a) * rng.uniform(0.78, 1.16), y + rr * math.sin(a) * rng.uniform(0.78, 1.16),
                           h * (0.24 + 0.76 * t) + rng.uniform(-18, 18)) for a in (math.tau * k / seg for k in range(seg))])
        for a, b in zip(rings, rings[1:]):
            for k in range(seg):
                q = [a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]]
                m = sum((V(p) for p in q), V((0, 0, 0))) / 4
                g.face(q, (m.x - x, m.y - y, 20), "Stone", green, True)
        g.face(rings[-1], (0, 0, 1), "Stone", green, True)
    walls = ((0.95, 0.80, 0.60), (0.90, 0.68, 0.48), (1.0, 0.90, 0.75), (0.80, 0.55, 0.42), (0.86, 0.84, 0.78))
    for i in range(64):
        x, y = -rng.uniform(5200, 9800), -9000 + i * 285 + rng.uniform(-90, 90)
        w, d, h = rng.uniform(420, 820), rng.uniform(420, 700), rng.uniform(420, 1050) + (-x - 5200) * 0.16
        col, ridge = rng.choice(walls), h + rng.uniform(150, 260)
        tile = (0.50, rng.uniform(0.15, 0.22), 0.09)
        g.box((x, y, h / 2 - 10), (d, w, h), "Stone", col, 0, skip="-z")
        for s in (-1, 1):
            e = x + s * d * 0.56
            g.face([(e, y - w * 0.54, h - 40), (e, y + w * 0.54, h - 40), (x, y + w * 0.54, ridge), (x, y - w * 0.54, ridge)], (s, 0, 1), "Brick", tile)
            e = y + s * w * 0.5
            g.face([(x + d * 0.5, e, h - 22), (x - d * 0.5, e, h - 22), (x, e, ridge - 12)], (0, s, 0), "Stone", col)
        for a in range(int(w // 130)):
            for b in range(int(h // 190)):
                g.rect_x(x + d / 2 + 2, y - w / 2 + 70 + a * 130, 90 + b * 190, 52, 92, "Glass", (0.12, 0.13, 0.14))
        g.box((x + d * 0.2, y + w * 0.2, ridge), (45, 60, 150), "Brick", (0.8, 0.5, 0.4))
    for layer, (x, base, amp, col) in enumerate(((-11500, 900, 800, (0.20, 0.27, 0.13)), (-15500, 1700, 1300, (0.26, 0.34, 0.32)))):
        pts = [(-15000 + k * 750, base + amp * (0.5 + 0.5 * math.sin(k * 0.55 + layer * 2)) + rng.uniform(-110, 110)) for k in range(41)]
        for (y0, h0), (y1, h1) in zip(pts, pts[1:]):
            g.face([(x, y0, -50), (x, y1, -50), (x - 900, y1, h1), (x - 900, y0, h0)], (1, 0, 0.4), "Stone", col, True)


MODELS = {
    "Wall300": lambda g: wall_bay(g, 300), "Wall450": lambda g: wall_bay(g, 450), "Wall500": lambda g: wall_bay(g, 500),
    "Column": column, "Truss": truss,
    "Roof300": lambda g: roof(g, 300), "Roof450": lambda g: roof(g, 450), "Roof500": lambda g: roof(g, 500),
    "Arcade": arcade, "Canopy": canopy, "Pendant": pendant, "Floor": floor, "Track": track, "Drain": drain,
    "Shield300": lambda g: shield(g, 300), "Shield600": lambda g: shield(g, 600),
    "Pier150": lambda g: pier(g, 150, 300, True), "Pier120": lambda g: pier(g, 120, 300, False),
    "Crate200": lambda g: crate(g, 200, 160), "Crate180": lambda g: crate(g, 180, 160), "Crate140": lambda g: crate(g, 140, 110),
    "Cabinet": cabinet, "Load220": lambda g: load(g, 220, 140, 110), "Load160": lambda g: load(g, 160, 220, 160),
    "BarrelGreen": lambda g: barrel(g, (0.02, 0.10, 0.08)), "BarrelOrange": lambda g: barrel(g, (0.50, 0.13, 0.02)),
    "StreetLamp": street_lamp, "Booth": booth, "Ramp": ramp, "Parapet": parapet, "Shelter": shelter,
    "Crane": crane, "Engine": engine, "Town": town,
}


def to_mesh(name, g):
    """Unreal axes to Blender ones (Y mirrored, metres) with box-projected UVs in metres."""
    mats = sorted({f[2] for f in g.faces})
    me = bpy.data.meshes.new(name)
    verts, polys = [], []
    for f in g.faces:
        polys.append(list(range(len(verts), len(verts) + len(f[0]))))
        verts += [(q.x / 100, -q.y / 100, q.z / 100) for q in reversed(f[0])]
    me.from_pydata(verts, [], polys)
    for m in mats:
        me.materials.append(bpy.data.materials.get(m) or bpy.data.materials.new(m))
    uv = me.uv_layers.new(name="UVMap").data
    paint = me.color_attributes.new("Paint", "BYTE_COLOR", "CORNER").data
    i = 0
    for poly, (p, n, mat, col, smooth, swap) in zip(me.polygons, g.faces):
        poly.material_index = mats.index(mat)
        poly.use_smooth = smooth
        a = max(range(3), key=lambda k: abs(n[k]) + (0.001 if k == 2 else 0))
        stored = [min(1.0, c) ** 0.5 for c in col] + [1.0]
        for q in reversed(p):
            u, v = ((q.y, q.z), (q.x, q.z), (q.x, q.y))[a]
            uv[i].uv = (v / 100, u / 100) if swap else (u / 100, v / 100)
            paint[i].color_srgb = stored
            i += 1
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=list({v for f in bm.faces if f.smooth for v in f.verts}), dist=0.0002)
    bm.to_mesh(me)
    bm.free()
    me.set_sharp_from_angle(angle=math.radians(50))
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def export(ob, path):
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, global_scale=1.0, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_ALL", axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE",
                             colors_type="SRGB", use_mesh_modifiers=True, bake_anim=False, path_mode="STRIP")


def main():
    argv = sys.argv[sys.argv.index("--") + 1:]
    out = os.path.abspath(argv[0])
    os.makedirs(out, exist_ok=True)
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob)
    for name in argv[1:] or list(MODELS):
        tris = []
        for lod in range(3):
            g = Geo(lod)
            MODELS[name](g)
            ob = to_mesh("SM_Hall_%s_LOD%d" % (name, lod), g)
            tris.append(sum(len(p.vertices) - 2 for p in ob.data.polygons))
            if lod == 0:
                size = " ".join("%.0f..%.0f" % (min(q[i] for f in g.faces for q in f[0]), max(q[i] for f in g.faces for q in f[0])) for i in range(3))
            export(ob, os.path.join(out, "SM_Hall_%s_LOD%d.fbx" % (name, lod)))
            bpy.data.objects.remove(ob)
        print("HALL %-13s tris %-22s box %s" % (name, tris, size))


if __name__ == "__main__":
    main()
