"""RIXE - Blender modelling kit for the detailed base weapons (spec 71), used by rixe_base_weapons.py.

Every weapon is generated once per detail level from the same code, so that the model follows the graphics preset:
    level 3 Ultra, level 2 High and Very high (both hd: fine grip texture, engraving), level 1 Balanced,
    level 0 Performance. The Ultra performance model is a reduction of level 0. Units and axes are those of
rixe_blender_weapons.py: 1 unit = 1 cm, Y forward (muzzle), Z up, right-hand grip at the origin.

Unreal shows the same coordinates in a left-handed frame, so +X is the LEFT side of the gun in game (the side the
first-person camera sees) and -X is the right side (ejection port). Text is laid out for that frame.

Vertex colours read by M_RixeWeapon (white = a plain mesh without them): R = 1 - edge wear, G = ambient occlusion,
B = detail level / 3. One UV unit is 10 cm, so that the tiled grain has the same size on every weapon.
"""
import math
import os
import random
import sys

import bpy
import bmesh
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rixe_blender_weapons as rb  # noqa: E402

B, D, A, G = rb.B, rb.D, rb.A, rb.G
LEFT, RIGHT = 1, -1


def stadium(yc, zc, length, height, n=5):
    """Rounded slot outline in the (y, z) plane."""
    r = height / 2
    h = length / 2 - r
    pts = []
    for i in range(n + 1):
        a = -math.pi / 2 + math.pi * i / n
        pts.append((yc + h + r * math.cos(a), zc + r * math.sin(a)))
    for i in range(n + 1):
        a = math.pi / 2 + math.pi * i / n
        pts.append((yc - h + r * math.cos(a), zc + r * math.sin(a)))
    return pts


class Kit(rb.Gun):
    def __init__(self, gid, level):
        super().__init__(gid)
        self.level = level
        self.hd = level >= 2
        self.seg = (12, 22, 28, 44)[level]

    # -- objects -----------------------------------------------------------
    def _obj(self, bm, mat, part, bevel, segs=2):
        if self.level == 0 and bevel < 0.1:
            bevel = 0
        ob = super()._obj(bm, mat, part, bevel, (1, 1, 2, 3)[self.level])
        ob.data.materials.append(bpy.data.materials['Edge'])
        md = ob.modifiers.get('bev')
        if md:
            md.material = 1          # the bevel faces are the worn edges
            md.angle_limit = math.radians(34)
            md.harden_normals = False
            md.miter_outer = 'MITER_SHARP'
        for p in ob.data.polygons:
            p.use_smooth = True
        return ob

    def raw(self, verts, faces, mat=D, bev=0.0, part='Body', recalc=True):
        bm = bmesh.new()
        vs = [bm.verts.new(v) for v in verts]
        for f in faces:
            bm.faces.new([vs[i] for i in f])
        if recalc:
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        return self._obj(bm, mat, part, bev)

    def rings(self, rings, mat, bev=0.0, part='Body', cap=True, closed=False):
        """Skin between rings of the same number of points."""
        n = len(rings[0])
        verts = [p for r in rings for p in r]
        faces = []
        count = len(rings)
        for i in range(count if closed else count - 1):
            j = (i + 1) % count
            for k in range(n):
                m = (k + 1) % n
                faces.append((i * n + k, i * n + m, j * n + m, j * n + k))
        if cap and not closed:
            faces.append(tuple(range(n)))
            faces.append(tuple((count - 1) * n + k for k in range(n)))
        return self.raw(verts, faces, mat, bev, part)

    def lathe(self, prof, mat=D, x=0.0, z=9.9, part='Barrel', bev=0.05, seg=None, bore=None, depth=2.0):
        """Turned part around a Y axis: prof = [(y, r), ...] from back to front; bore = radius of the muzzle hole."""
        seg = seg or self.seg
        prof = list(prof)
        if bore:
            y = prof[-1][0]
            prof += [(y, bore), (y - depth, bore)]
        rings = []
        for y, r in prof:
            rings.append([(x + r * math.cos(2 * math.pi * k / seg), y, z + r * math.sin(2 * math.pi * k / seg)) for k in range(seg)])
        return self.rings(rings, mat, bev, part)

    def pin(self, x, y, z, r, mat=D, h=0.18, side=LEFT, hexa=True, part='Pins'):
        """Screw head with a hexagonal recess (or a plain pin) on a side face."""
        n = (6, 12, 18, 24)[self.level]
        hexa = hexa and self.level > 0
        out = []

        def ring(rad, dx, six=False):
            pts = []
            for k in range(n):
                a = 2 * math.pi * k / n
                rr = rad
                if six:
                    q = (a % (math.pi / 3)) - math.pi / 6
                    rr = rad * math.cos(math.pi / 6) / math.cos(q)
                pts.append((x + side * dx, y + rr * math.cos(a), z + rr * math.sin(a)))
            return pts
        out += [ring(r, -0.15), ring(r, h * 0.6), ring(r * 0.86, h)]
        if hexa:
            out += [ring(r * 0.56, h, True), ring(r * 0.52, h * 0.15, True)]
        else:
            out += [ring(r * 0.35, h * 1.1)]
        return self.rings(out, mat, 0.0, part)

    def section(self, secs, mat, bev=0.2, part='Body'):
        """Prism between cross-sections: secs = [(y, [(x, z), ...]), ...]."""
        return self.rings([[(x, y, z) for x, z in pts] for y, pts in secs], mat, bev, part)

    def octo(self, y0, y1, hw, z0, z1, c=1.0, mat=B, bev=0.18, part='Handguard', z0b=None, z1b=None, hwb=None):
        """Eight-sided tube around the barrel, optionally tapered towards the front."""
        def ring(w, lo, hi):
            return [(w, lo + c), (w, hi - c), (w - c, hi), (c - w, hi), (-w, hi - c), (-w, lo + c), (c - w, lo), (w - c, lo)]
        return self.section([(y0, ring(hw, z0, z1)), (y1, ring(hwb or hw, z0 if z0b is None else z0b, z1 if z1b is None else z1b))], mat, bev, part)

    def loft(self, secs, mat=B, part='Grip', bev=0.12, n=None):
        """Organic shape. Each section: (y, z, half width, half depth, tilt in degrees, squareness)."""
        n = n or (14, 24, 32, 48)[self.level]
        rings = []
        for y, z, hw, hd, tilt, e in secs:
            rings.append([self._loft_point(y, z, hw, hd, tilt, e, 2 * math.pi * k / n) for k in range(n)])
        return self.rings(rings, mat, bev, part)

    @staticmethod
    def _loft_point(y, z, hw, hd, tilt, e, a):
        c, s = math.cos(a), math.sin(a)
        u = math.copysign(abs(c) ** (2 / e), c) * hd
        x = math.copysign(abs(s) ** (2 / e), s) * hw
        t = math.radians(tilt)
        return (x, y + u * math.cos(t), z + u * math.sin(t))

    # -- cuts --------------------------------------------------------------
    def boolean(self, ob, cutter):
        """All the cuts go before the bevel, so that every opening gets worn edges."""
        super().boolean(ob, cutter)
        bevel = ob.modifiers.find('bev')
        if bevel >= 0:
            ob.modifiers.move(bevel, len(ob.modifiers) - 1)

    def _evaluated(self, ob):
        """Mesh with its modifiers. The boolean solver sometimes loses the whole part; then the cutters move a hair."""
        cuts = [m for m in ob.modifiers if m.type == 'BOOLEAN']
        raw = [max(v.co[a] for v in ob.data.vertices) - min(v.co[a] for v in ob.data.vertices) for a in range(3)]
        for attempt in range(8):
            bpy.context.view_layer.update()
            me = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
            if not cuts:
                return me
            if me.vertices:
                got = [max(v.co[a] for v in me.vertices) - min(v.co[a] for v in me.vertices) for a in range(3)]
                if all(g > 0.75 * w for g, w in zip(got, raw)):
                    return me
            bpy.data.meshes.remove(me)
            for k, m in enumerate(cuts):
                m.object.location = [0.004 * (attempt + 1) * math.sin(k * 5 + a * 2 + attempt) for a in range(3)]
                m.solver = 'EXACT' if attempt < 4 else 'MANIFOLD'
        raise RuntimeError('boolean lost the part ' + ob.name)

    def cuts(self, ob, shapes):
        """One boolean for many disjoint closed shapes: [('box', centre, size) | ('side', outline, x0, x1) | ('cyl', c, r, l, axis)]."""
        bm = bmesh.new()
        for s in shapes:
            first = len(bm.verts)
            if s[0] == 'box':
                r = bmesh.ops.create_cube(bm, size=1.0)
                bmesh.ops.scale(bm, vec=s[2], verts=r['verts'])
                bmesh.ops.translate(bm, vec=s[1], verts=r['verts'])
            elif s[0] == 'cyl':
                _, c, rad, length, axis = s
                r = bmesh.ops.create_cone(bm, cap_ends=True, segments=self.seg, radius1=rad, radius2=rad, depth=length)
                rot = {'y': Matrix.Rotation(math.radians(-90), 4, 'X'), 'x': Matrix.Rotation(math.radians(90), 4, 'Y'),
                       'z': Matrix.Identity(4)}[axis]
                bmesh.ops.transform(bm, matrix=rot, verts=r['verts'])
                bmesh.ops.translate(bm, vec=c, verts=r['verts'])
            else:
                _, outline, x0, x1 = s
                a = [bm.verts.new((x0, y, z)) for y, z in outline]
                b = [bm.verts.new((x1, y, z)) for y, z in outline]
                bm.faces.new(a)
                bm.faces.new(b)
                for k in range(len(a)):
                    m = (k + 1) % len(a)
                    bm.faces.new((a[k], a[m], b[m], b[k]))
            assert len(bm.verts) > first
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        cut = self._obj(bm, D, '_cut', 0)
        self.boolean(ob, cut)

    def both(self, outline, w, depth):
        """The same shallow pocket on both side faces at x = +-w."""
        return [('side', outline, w - depth, w + 2.0), ('side', outline, -w - 2.0, -w + depth)]

    # -- shared gun parts ----------------------------------------------------
    def picatinny(self, y0, y1, z, w=2.1, part='Rail', base=None):
        """Rail with undercut sides; z is the height attachments sit on."""
        h = w / 2
        low = z - 1.25 if base is None else base
        sec = [(-h + 0.3, low), (h - 0.3, low), (h - 0.3, z - 0.85), (h, z - 0.55), (h, z - 0.42), (h - 0.12, z - 0.3),
               (-h + 0.12, z - 0.3), (-h, z - 0.42), (-h, z - 0.55), (-h + 0.3, z - 0.85)]
        self.section([(y0, sec), (y1, sec)], D, 0.04, part)
        tooth = [(-h, z - 0.5), (h, z - 0.5), (h, z - 0.3), (h - 0.3, z), (-h + 0.3, z), (-h, z - 0.3)]
        n = max(2, int(round((y1 - y0) / 1.0)))
        step = (y1 - y0) / n
        for i in range(n):
            y = y0 + i * step + step * 0.22
            self.section([(y, tooth), (y + step * 0.56, tooth)], D, 0.035, part)

    def pistol_grip(self, y0=-4.0, top=2.6, bottom=-10.0, hw=1.75, depth=3.0, lean=2.4, fingers=True, part='Grip', z_lean=8.0):
        """Ergonomic grip: palm swell, finger grooves, textured side panels, base plate."""
        rows = (8, 13, 18, 24)[self.level]
        secs = []
        for i in range(rows):
            t = i / (rows - 1)
            z = top + (bottom - top) * t
            y = y0 + depth - lean * t
            swell = math.sin(math.pi * min(1, t * 1.15)) if t < 0.87 else 0
            d = depth * (1 - 0.10 * t) + 0.12 * swell
            if fingers:
                d += 0.13 * math.cos(t * 2 * math.pi * 3.1) * (1 if 0.12 < t < 0.95 else 0)
            secs.append((y, z, hw * (0.94 + 0.12 * swell), d, -z_lean, 2.9))
        ob = self.loft(secs, B, part, 0.1)
        # texture: rows of small pyramids on the two side panels
        ny, nz = ((0, 0), (7, 14), (11, 22), (14, 28))[self.level]
        verts, faces = [], []
        for side in (0, 1):
            for j in range(nz):
                t = 0.2 + 0.62 * j / (nz - 1)
                k = t * (rows - 1)
                i0 = int(k)
                f = k - i0
                s0, s1 = secs[i0], secs[min(i0 + 1, rows - 1)]
                s = [p + (q - p) * f for p, q in zip(s0, s1)]
                for i in range(ny):
                    u = (i + (0.5 if j % 2 else 0.0)) / ny
                    a = math.radians(48 + 84 * u) + side * math.pi
                    if side:
                        a = 2 * math.pi - math.radians(48 + 84 * u)
                    p = Vector(self._loft_point(*s, a))
                    p.x *= 1.02      # clear of the chords of the lofted surface
                    q = Vector(self._loft_point(*s, a + 0.02))
                    tan = (q - p).normalized()
                    nrm = tan.cross(Vector((0, 0, 1)))
                    if nrm.x * p.x < 0:
                        nrm.negate()
                    r = 0.15 if self.hd else 0.26
                    b = len(verts)
                    up = Vector((0, 0, 1))
                    base = p - nrm * 0.02
                    verts += [base + tan * r, base + up * r, base - tan * r, base - up * r, p + nrm * (0.09 if self.hd else 0.14)]
                    faces += [(b, b + 1, b + 4), (b + 1, b + 2, b + 4), (b + 2, b + 3, b + 4), (b + 3, b, b + 4)]
        if verts:
            self._outward(self.raw(verts, faces, D, 0, part, recalc=False))
        y, z, w, d, tilt, e = secs[-1]
        self.loft([(y, z + 0.25, w + 0.1, d + 0.12, tilt, e), (y - 0.05, z - 0.3, w + 0.1, d + 0.12, tilt, e),
                   (y - 0.08, z - 0.45, w - 0.1, d - 0.1, tilt, e)], D, part, 0.0)
        return ob

    @staticmethod
    def _outward(ob):
        """Small pyramids: make each face look away from the gun's centre plane."""
        me = ob.data
        bm = bmesh.new()
        bm.from_mesh(me)
        flip = [f for f in bm.faces if f.normal.x * f.calc_center_median().x < 0]
        bmesh.ops.reverse_faces(bm, faces=flip)
        bm.to_mesh(me)
        bm.free()

    def sweep(self, path, hw, t, mat=D, part='TriggerGuard', bev=0.06):
        """Flat strip along a (y, z) path."""
        rings = []
        for i, (y, z) in enumerate(path):
            a = Vector(path[max(0, i - 1)])
            b = Vector(path[min(len(path) - 1, i + 1)])
            d = (b - a).normalized()
            n = Vector((-d.y, d.x)) * t / 2
            rings.append([(-hw, y + n.x, z + n.y), (hw, y + n.x, z + n.y), (hw, y - n.x, z - n.y), (-hw, y - n.x, z - n.y)])
        return self.rings(rings, mat, bev, part)

    def trigger(self, y=2.2, top=2.8, length=6.2, drop=3.7, up=0.0):
        """Guard with a round front, curved trigger with a safety blade."""
        n = 9 if self.hd else 5
        path = [(y - 2.2, top + up), (y - 2.1, top - drop * 0.7)]
        y1 = y - 2.2 + length
        r = 1.3
        for i in range(n):
            a = math.pi + math.pi / 2 * i / (n - 1)
            path.append((y - 2.1 + r + r * math.cos(a), top - drop + r + r * math.sin(a)))
        for i in range(n):
            a = -math.pi / 2 + math.pi / 2 * i / (n - 1)
            path.append((y1 - r + r * math.cos(a), top - drop + r + r * math.sin(a)))
        path.append((y1, top + up))
        self.sweep(path, 0.55, 0.32)
        m = 10 if self.hd else 6
        blade = [(y + 0.75, top + up)] if up else []
        for i in range(m):
            t = i / (m - 1)
            blade.append((y + 0.75 - 0.55 * math.sin(t * math.pi * 0.8) + 0.35 * t * t, top - 0.1 - 2.5 * t))
        self.sweep(blade, 0.34, 0.5, D, 'Trigger', 0.08)
        self.sweep([(p[0] + 0.12, p[1]) for p in blade[-m + 1:-1]], 0.12, 0.5, A, 'Trigger', 0.0)

    def magazine(self, path, hw, depth, mat=D, ribs=4, e=6.5, part='Mag', plate=A):
        """Box or curved magazine along a path [(y, z, tilt), ...], with stamped ribs and a base plate."""
        secs = [(y, z, hw, depth, tilt, e) for y, z, tilt in path]
        self.loft(secs, mat, part, 0.06)

        def at(t):
            k = t * (len(path) - 1)
            i = min(int(k), len(path) - 2)
            f = k - i
            return [p + (q - p) * f for p, q in zip(path[i], path[i + 1])]
        for i in range(ribs):
            t = 0.34 + 0.5 * i / max(1, ribs - 1)
            (y, z, tilt), (yb, zb, tb) = at(t), at(t + 0.035)
            self.loft([(y, z, hw + 0.11, depth + 0.11, tilt, e), (yb, zb, hw + 0.11, depth + 0.11, tb, e)], mat, part, 0.05)
        # front and rear spines
        y, z, tilt = path[-1]
        c, s = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))
        self.loft([(y, z + 0.1, hw + 0.2, depth + 0.28, tilt, e), (y + 0.55 * s, z - 0.55 * c, hw + 0.2, depth + 0.28, tilt, e)], plate, part, 0.1)

    def accent_strip(self, y, z, ly, lz, x):
        self.wedge_strip(y - ly / 2, y + ly / 2, z, lz, x)

    def wedge_strip(self, y0, y1, z, h, x, mat=A, part='Accent'):
        """Inset enamel, a chamfered dark surround and two stepped end caps."""
        def plate(start, end, half, inner, outer, finish, bevel):
            cut = min(half * 0.62, (end - start) * 0.2)
            profile = [(start, z - half + cut), (start + cut, z - half),
                       (end - cut * 2, z - half), (end, z - half + cut * 2),
                       (end, z + half - cut), (end - cut, z + half),
                       (start + cut * 2, z + half), (start, z + half - cut * 2)]
            for side in (LEFT, RIGHT):
                self.profile(profile, *sorted((side * (x + inner), side * (x + outer))), finish, bevel, part)

        plate(y0, y1, h * 0.93, -0.32, 0.09, D, 0.055)
        margin = 0.83 if self.level else 0.36
        plate(y0 + margin, y1 - margin, h * 0.28, 0.04, 0.115, mat, 0.018)
        if self.level:
            for start in (y0 + 0.09, y1 - 0.77):
                plate(start, start + 0.68, h * 0.8, 0.05, 0.16, B, 0.04)
                if self.hd:
                    for side in (LEFT, RIGHT):
                        self.pin(side * (x + 0.16), start + 0.34, z, h * 0.39, D, 0.055, side)
        if self.level == 3:
            for i in range(3):
                y = y0 + 1.12 + i * 0.31
                plate(y, y + 0.13, h * 0.53, 0.07, 0.145, B, 0.016)

    def text(self, string, y, z, size, x, side=LEFT, mat=D, always=False):
        """Raised lettering, readable in Unreal (left-handed frame). Ultra model only unless always."""
        if not (self.hd or always):
            return
        cu = bpy.data.curves.new('txt', 'FONT')
        cu.body = string
        cu.size = size
        cu.extrude = 0.03
        cu.align_x, cu.align_y = 'CENTER', 'CENTER'
        cu.resolution_u = 2
        tmp = bpy.data.objects.new('txt', cu)
        self.col.objects.link(tmp)
        bpy.context.view_layer.update()
        me = bpy.data.meshes.new_from_object(tmp.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        bpy.data.objects.remove(tmp)
        bm = bmesh.new()
        bm.from_mesh(me)
        bpy.data.meshes.remove(me)
        for v in bm.verts:
            u, w, n = v.co
            v.co = (side * (x + n), y - side * u, z + w)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        self._obj(bm, mat, 'Text', 0)

    def vents(self, y0, y1, n, z, length, height):
        step = (y1 - y0) / max(1, n - 1)
        return [('side', stadium(y0 + i * step, z, length, height, 6 if self.hd else 4), -9, 9) for i in range(n)]

    def serrations(self, y0, n, pitch, z, h, w, width=0.28, depth=0.16, lean=0.0):
        out = []
        for i in range(n):
            y = y0 + i * pitch
            o = [(y - lean, z - h / 2), (y - lean + width, z - h / 2), (y + lean + width, z + h / 2), (y + lean, z + h / 2)]
            out += self.both(o, w, depth)
        return out

    def optic(self, cy, cz, r, length, bell, base_z):
        """Scope with the lens positions of the first models (the aiming view depends on them)."""
        f, b = cy + length / 2 + 4.0, cy - length / 2 - 2.5
        self.lathe([(b, r * 1.22), (b + 0.15, r * 1.3), (b + 1.5, r * 1.3), (b + 1.65, r * 1.22), (b + 2.5, r * 1.22), (b + 3.3, r),
                    (cy - 2.0, r), (cy - 1.8, r * 1.12), (cy + 1.8, r * 1.12), (cy + 2.0, r),
                    (f - 5.2, r), (f - 3.0, bell * 0.96), (f - 1.2, bell), (f - 1.0, bell * 0.95), (f - 0.8, bell), (f, bell)],
                   B, 0, cz, 'Scope', 0.06)
        for y in (b + 0.5, b + 0.85, b + 1.2):
            self.lathe([(y - 0.1, r * 1.34), (y + 0.1, r * 1.34)], D, 0, cz, 'Scope', 0.0)
        self.cyl((0, f + 0.05, cz), bell - 0.25, 0.12, G, 0.0, 'Scope', self.seg)
        self.cyl((0, b - 0.05, cz), r * 1.15, 0.12, G, 0.0, 'Scope', self.seg)
        self.lathe([(f - 2.3, bell + 0.03), (f - 2.0, bell + 0.03)], A, 0, cz, 'Scope', 0.0)
        # turrets: top and left, knurled
        for axis in ('z', 'x'):
            n = (12, 18, 28, 40)[self.level]
            rings = []
            for h, rad, knurl in ((r * 0.9, 0.95, 0), (r + 0.35, 0.95, 0), (r + 0.4, 0.82, 1), (r + 1.35, 0.82, 1), (r + 1.45, 0.7, 0)):
                ring = []
                for k in range(n):
                    a = 2 * math.pi * k / n
                    rr = rad * (1.07 if knurl and k % 2 else 1)
                    u, w = rr * math.cos(a), rr * math.sin(a)
                    ring.append((u, cy + w, cz + h) if axis == 'z' else (h, cy + w, cz + u))
                rings.append(ring)
            self.rings(rings, D, 0.0, 'Scope')
        for dy in (-length * 0.3, length * 0.3):
            self.lathe([(cy + dy - 0.8, r + 0.32), (cy + dy + 0.8, r + 0.32)], D, 0, cz, 'Mount', 0.08)
            self.profile([(cy + dy - 0.8, base_z), (cy + dy + 0.8, base_z), (cy + dy + 0.6, cz - r * 0.5), (cy + dy - 0.6, cz - r * 0.5)],
                         -1.15, 1.15, D, 0.12, 'Mount')
            for s in (LEFT, RIGHT):
                self.box((s * (r + 0.4), cy + dy, cz), (0.5, 1.2, 0.7), D, 0.08, 'Mount')
                self.pin(s * 1.15, cy + dy, (base_z + cz - r) / 2, 0.32, D, 0.2, s)

    # -- the series 1 models (rixe_blender_weapons.py) with the parts of this kit --
    def cyl(self, c, r, length, mat=D, bev=0.1, part='Body', segs=24, axis='y', r2=None):
        if segs > 8:
            segs = max(8, int(segs * (0.5, 1.0, 1.3, 1.8)[self.level]))
        return super().cyl(c, r, length, mat, bev, part, segs, axis, r2)

    def grip(self, y0=-4.0, w=3.6, ang=0.0, part='Grip', mat=B, top=2.5):
        return self.pistol_grip(y0, top + 1.8, -9.6, w / 2, 3.0, 2.0 + ang)

    def rail(self, y0, y1, z, w=2.4):
        self.picatinny(y0, y1, z + 0.1, w)

    def irons(self, rear_y, front_y, line_z, base_z, fold=False):
        super().irons(rear_y, front_y, line_z, base_z, fold)
        # the handguard is lower than the receiver rail: carry the front sight down to it
        self.profile([(front_y - 1.3, base_z - 2.6), (front_y + 1.3, base_z - 2.6), (front_y + 0.8, base_z + 0.2), (front_y - 0.8, base_z + 0.2)],
                     -0.9, 0.9, D, 0.15, 'Sights')

    def trigger_group(self, y=2.2, z=0.2):
        self.trigger(y, 2.8, 6.6, 4.2, 1.6)      # some receivers start higher than others

    # -- final mesh --------------------------------------------------------
    def bake(self):
        """Joins the evaluated parts into one mesh with UVs, sharp edges, weighted normals and the wear / occlusion colours."""
        bpy.context.view_layer.update()
        # alphabetical and only those in use: the skins and attachments are applied by slot index in the Blueprints
        used = {o.material_slots[0].material.name[:-3] for n, l in self.parts.items() if not n.startswith('_') for o in l}
        mats = sorted(used)
        joined = []
        for part, objs in self.parts.items():
            if part.startswith('_'):
                continue
            for o in objs:
                me = self._evaluated(o)
                me.transform(o.matrix_world)
                slot = mats.index(o.material_slots[0].material.name[:-3])
                col = me.color_attributes.new('Col', 'FLOAT_COLOR', 'CORNER')
                for p in me.polygons:
                    edge = 1.0 if p.material_index == 1 else 0.0
                    for li in p.loop_indices:
                        col.data[li].color = (1 - edge, 1, self.level / 3, 1)
                me.materials.clear()
                for k in mats:
                    me.materials.append(bpy.data.materials[k + 'Mat'])
                for p in me.polygons:
                    p.material_index = slot
                    p.use_smooth = True
                ob = bpy.data.objects.new('j', me)
                bpy.context.scene.collection.objects.link(ob)
                joined.append(ob)
        bpy.ops.object.select_all(action='DESELECT')
        for o in joined:
            o.select_set(True)
        final = joined[0]
        bpy.context.view_layer.objects.active = final
        bpy.ops.object.join()
        final.name = final.data.name = self.gid
        me = final.data
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.dissolve_degenerate(bm, dist=0.0005, edges=bm.edges[:])
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
        bm.to_mesh(me)
        bm.free()
        me.set_sharp_from_angle(angle=math.radians(38))
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.002, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode='OBJECT')
        uv = me.uv_layers.active.data
        flat = 0.0
        for p in me.polygons:
            q = [uv[i].uv for i in p.loop_indices]
            flat += abs(sum(q[i - 1].x * q[i].y - q[i].x * q[i - 1].y for i in range(len(q)))) / 2
        scale = math.sqrt(sum(p.area for p in me.polygons) / max(flat, 1e-6)) / 10
        for d in uv:
            d.uv = d.uv * scale
        self._occlusion(me)
        wn = final.modifiers.new('wn', 'WEIGHTED_NORMAL')
        wn.keep_sharp = True
        bpy.ops.object.modifier_apply(modifier='wn')
        me.color_attributes.active_color = me.color_attributes['Col']
        self.col.hide_render = True
        return final

    def _occlusion(self, me):
        tree = BVHTree.FromPolygons([v.co[:] for v in me.vertices], [p.vertices[:] for p in me.polygons])
        rng = random.Random(7)
        dirs = []
        while len(dirs) < 20:
            v = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)))
            if 0.2 < v.length < 1:
                dirs.append(v.normalized())
        reach = 3.0
        cache = {}
        col = me.color_attributes['Col']
        for p in me.polygons:
            n = p.normal
            for li in p.loop_indices:
                vi = me.loops[li].vertex_index
                key = (vi, round(n.x * 3), round(n.y * 3), round(n.z * 3))
                ao = cache.get(key)
                if ao is None:
                    # a little inside the face, so that a corner does not sample its neighbour
                    start = me.vertices[vi].co.lerp(p.center, 0.04) + n * 0.03
                    blocked = 0.0
                    for d in dirs:
                        dd = d if d.dot(n) > 0 else -d
                        hit = tree.ray_cast(start, (dd + n * 0.35).normalized(), reach)
                        # a back face means the corner is buried in another part and never seen
                        if hit[0] is not None and hit[1].dot(dd) < 0:
                            blocked += 1 - hit[3] / reach * 0.7
                    ao = max(0.12, 1 - blocked / len(dirs))
                    cache[key] = ao
                c = col.data[li].color
                col.data[li].color = (c[0], ao, c[2], 1)


def reduced(final, share=0.45):
    """The Ultra performance model: the Performance one with fewer triangles. The sights stay whole: a player on this
    preset must aim with the same post and aperture as the others."""
    top = max(v.co.z for v in final.data.vertices) - 2.5
    bm = bmesh.new()
    bm.from_mesh(final.data)
    seen, keep = set(), []
    for start in bm.verts:
        if start in seen:
            continue
        island, todo = [], [start]
        seen.add(start)
        while todo:
            v = todo.pop()
            island.append(v)
            for e in v.link_edges:
                o = e.other_vert(v)
                if o not in seen:
                    seen.add(o)
                    todo.append(o)
        faces = {f for v in island for f in v.link_faces}
        if max(v.co.z for v in island) > top and sum(len(f.verts) - 2 for f in faces) <= 100:
            keep += island
    kept = None
    if keep and len(keep) < len(bm.verts):
        bm.verts.index_update()
        small = bm.copy()
        inside = {v.index for v in keep}
        small.verts.ensure_lookup_table()
        bmesh.ops.delete(small, geom=[v for v in small.verts if v.index not in inside], context='VERTS')
        bmesh.ops.delete(bm, geom=keep, context='VERTS')
        kept = final.copy()
        kept.data = final.data.copy()
        bpy.context.scene.collection.objects.link(kept)
        small.to_mesh(kept.data)
        bm.to_mesh(final.data)
        small.free()
    bm.free()
    md = final.modifiers.new('dec', 'DECIMATE')
    md.ratio = share
    bpy.ops.object.select_all(action='DESELECT')
    final.select_set(True)
    bpy.context.view_layer.objects.active = final
    bpy.ops.object.modifier_apply(modifier='dec')
    if kept:
        kept.select_set(True)
        bpy.ops.object.join()
    bpy.ops.mesh.customdata_custom_splitnormals_clear()
    final.data.set_sharp_from_angle(angle=math.radians(28))
    wn = final.modifiers.new('wn', 'WEIGHTED_NORMAL')
    wn.keep_sharp = True
    bpy.ops.object.modifier_apply(modifier='wn')
    return final


def scene():
    rb.reset()
    bpy.data.materials.new('Edge')


def export(final, path, sockets=None):
    """Same axes and scale as rixe_blender_weapons.export_fbx, plus the vertex colours."""
    bpy.ops.object.select_all(action='DESELECT')
    final.data.transform(Matrix.Diagonal((1, -1, 1, 1)))
    final.data.flip_normals()
    for name, loc in (sockets or {}).items():
        e = bpy.data.objects.new('SOCKET_' + name, None)
        bpy.context.scene.collection.objects.link(e)
        e.parent = final
        e.location = (loc[0], -loc[1], loc[2])
        e.select_set(True)
    final.select_set(True)
    bpy.context.view_layer.objects.active = final
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, global_scale=0.01, apply_unit_scale=True,
                             apply_scale_options='FBX_SCALE_ALL', axis_forward='-Z', axis_up='Y', object_types={'MESH', 'EMPTY'},
                             mesh_smooth_type='FACE', use_mesh_modifiers=True, colors_type='LINEAR', prioritize_active_color=True,
                             add_leaf_bones=False, bake_anim=False, path_mode='STRIP')


def preview(final, path, view=(1.0, -0.55, 0.42), size=(1500, 800)):
    """Eevee render with the wear and occlusion colours, close to what M_RixeWeapon shows."""
    sc = bpy.context.scene
    for k, (c, metal, rough) in {B: ((0.035, 0.04, 0.047), 0.2, 0.5), D: ((0.13, 0.135, 0.145), 0.95, 0.34),
                                 A: ((0.0, 0.8, 0.7), 0.0, 0.4), G: ((0.02, 0.05, 0.08), 0.3, 0.05)}.items():
        m = bpy.data.materials[k + 'Mat']
        nt = m.node_tree
        nt.nodes.clear()
        out = nt.nodes.new('ShaderNodeOutputMaterial')
        p = nt.nodes.new('ShaderNodeBsdfPrincipled')
        nt.links.new(p.outputs[0], out.inputs[0])
        at = nt.nodes.new('ShaderNodeVertexColor')
        at.layer_name = 'Col'
        sep = nt.nodes.new('ShaderNodeSeparateColor')
        nt.links.new(at.outputs[0], sep.inputs[0])
        mix = nt.nodes.new('ShaderNodeMix')
        mix.data_type = 'RGBA'
        mix.inputs[6].default_value = (*c, 1)
        mix.inputs[7].default_value = (0.45, 0.46, 0.48, 1) if k in (B, D) else (*c, 1)
        scale = nt.nodes.new('ShaderNodeMath')
        scale.operation = 'MULTIPLY'
        scale.inputs[1].default_value = 0.45
        worn = nt.nodes.new('ShaderNodeMath')
        worn.operation = 'SUBTRACT'
        worn.inputs[0].default_value = 1.0
        nt.links.new(sep.outputs[0], worn.inputs[1])
        nt.links.new(worn.outputs[0], scale.inputs[0])
        nt.links.new(scale.outputs[0], mix.inputs[0])
        mul = nt.nodes.new('ShaderNodeMix')
        mul.data_type = 'RGBA'
        mul.blend_type = 'MULTIPLY'
        mul.inputs[0].default_value = 1.0
        nt.links.new(mix.outputs[2], mul.inputs[6])
        nt.links.new(sep.outputs[1], mul.inputs[7])
        nt.links.new(mul.outputs[2], p.inputs['Base Color'])
        p.inputs['Metallic'].default_value = metal
        p.inputs['Roughness'].default_value = rough
        if k == A:
            p.inputs['Emission Color'].default_value = (*c, 1)
            p.inputs['Emission Strength'].default_value = 1.5
    for o in sc.objects:
        o.hide_render = o is not final
    w = sc.world = bpy.data.worlds.new('w')
    w.use_nodes = True
    w.node_tree.nodes['Background'].inputs[0].default_value = (0.32, 0.36, 0.42, 1)
    w.node_tree.nodes['Background'].inputs[1].default_value = 0.9
    for loc, power, width in (((60, -20, 80), 160000, 60), ((-70, 30, 40), 90000, 40), ((40, 80, 10), 70000, 30)):
        ld = bpy.data.lights.new('l', 'AREA')
        ld.energy, ld.size = power, width
        lo = bpy.data.objects.new('l', ld)
        lo.location = loc
        lo.rotation_euler = (-Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        sc.collection.objects.link(lo)
    bb = [Vector(c) for c in final.bound_box]
    ctr = sum(bb, Vector()) / 8
    cd = bpy.data.cameras.new('cam')
    cd.type = 'ORTHO'
    cd.clip_end = 2000
    cam = bpy.data.objects.new('cam', cd)
    sc.collection.objects.link(cam)
    d = Vector(view).normalized()
    cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
    cam.location = ctr + d * 200
    bpy.context.view_layer.update()
    inv = cam.matrix_world.inverted()
    q = [inv @ v for v in bb]
    wx = max(v.x for v in q) - min(v.x for v in q)
    wy = max(v.y for v in q) - min(v.y for v in q)
    cd.ortho_scale = max(wx, wy * size[0] / size[1]) * 1.04
    sc.camera = cam
    sc.render.engine = 'BLENDER_EEVEE'
    sc.view_settings.view_transform = 'AgX'
    sc.render.resolution_x, sc.render.resolution_y = size
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
