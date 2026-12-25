"""RIXE - arsenal serie 1 : 10 armes originales modelisees dans Blender (spec 71).

Lancer (Blender 5.x, sans interface) :
    blender --background --factory-startup --python Tools/rixe_blender_weapons.py -- <dossier_sortie> [ids...]

Sorties par arme : <id>.blend (pieces separees : corps, chargeur, culasse, detente...),
SM_Wpn_<id>.fbx (maillage unique, sockets SOCKET_*), preview_<id>.png ; plus meta.json.

Reperes (identiques a Tools/rixe_weapons.py) : 1 unite Blender = 1 cm a la modelisation,
X lateral, Y vers l'avant (canon), Z vers le haut ; poignee de la main droite a l'origine.
Armes longues : axe du canon a z = 9.9 ; pistolets : axe de la culasse vers z = 9.5.
Materiaux (emplacements Unreal BodyMat, DetailMat, AccentMat, GlassMat) : coque, metal, neon, optiques.

Designs originaux RIXE : les armes de reference (spec 71.3) ne servent qu'a la fiche de gameplay
(docs/ARSENAL_SERIE1.md). Aucun modele, texture ou plan d'un jeu tiers n'est utilise.
"""
import json
import math
import os
import sys

import bpy
import bmesh
from mathutils import Vector, Matrix

B, D, A, G = 'Body', 'Detail', 'Accent', 'Glass'
MAT_COLORS = {B: (0.08, 0.09, 0.10, 1), D: (0.30, 0.31, 0.33, 1), A: (0.0, 0.85, 0.75, 1), G: (0.2, 0.35, 0.45, 1)}


# ------------------------------------------------------------------ scene --
def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for k, c in MAT_COLORS.items():
        m = bpy.data.materials.new(k + 'Mat')  # noms de slots de SM_Wpn_AR : BodyMat, DetailMat...
        m.diffuse_color = c
        m.use_nodes = True
        bsdf = m.node_tree.nodes.get('Principled BSDF')
        if bsdf:
            bsdf.inputs['Base Color'].default_value = c
            bsdf.inputs['Metallic'].default_value = 0.9 if k == D else 0.1
            bsdf.inputs['Roughness'].default_value = 0.35 if k == D else 0.55
            if k == A:
                bsdf.inputs['Emission Color'].default_value = c
                bsdf.inputs['Emission Strength'].default_value = 3.0


class Gun:
    """Collection de pieces ; chaque piece est un objet nomme (pieces mobiles separees)."""

    def __init__(self, gid):
        self.gid = gid
        self.col = bpy.data.collections.new(gid)
        bpy.context.scene.collection.children.link(self.col)
        self.parts = {}      # part name -> list of objects
        self.sockets = {}
        self.n = 0

    # -- creation ---------------------------------------------------------
    def _obj(self, bm, mat, part, bevel, segs=2):
        self.n += 1
        me = bpy.data.meshes.new('%s_%s_%d' % (self.gid, part, self.n))
        bm.to_mesh(me)
        bm.free()
        ob = bpy.data.objects.new(me.name, me)
        self.col.objects.link(ob)
        me.materials.append(bpy.data.materials[mat + 'Mat'])
        if bevel > 0:
            md = ob.modifiers.new('bev', 'BEVEL')
            md.width = bevel
            md.segments = segs
            md.limit_method = 'ANGLE'
            md.angle_limit = math.radians(40)
            md.harden_normals = True
            md.miter_outer = 'MITER_ARC'
        self.parts.setdefault(part, []).append(ob)
        return ob

    def profile(self, pts, x0, x1, mat=B, bev=0.35, part='Body', segs=2):
        """Profil lateral (y, z) extrude en X de x0 a x1."""
        bm = bmesh.new()
        vs = [bm.verts.new((x0, y, z)) for y, z in pts]
        f = bm.faces.new(vs)
        bmesh.ops.recalc_face_normals(bm, faces=[f])
        r = bmesh.ops.extrude_face_region(bm, geom=[f])
        nv = [e for e in r['geom'] if isinstance(e, bmesh.types.BMVert)]
        bmesh.ops.translate(bm, vec=(x1 - x0, 0, 0), verts=nv)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        return self._obj(bm, mat, part, bev, segs)

    def top(self, pts, z0, z1, mat=B, bev=0.3, part='Body', segs=2):
        """Profil vu de dessus (x, y) extrude en Z de z0 a z1."""
        bm = bmesh.new()
        vs = [bm.verts.new((x, y, z0)) for x, y in pts]
        f = bm.faces.new(vs)
        r = bmesh.ops.extrude_face_region(bm, geom=[f])
        nv = [e for e in r['geom'] if isinstance(e, bmesh.types.BMVert)]
        bmesh.ops.translate(bm, vec=(0, 0, z1 - z0), verts=nv)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        return self._obj(bm, mat, part, bev, segs)

    def box(self, c, s, mat=D, bev=0.2, part='Body', segs=2):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=s, verts=bm.verts)
        bmesh.ops.translate(bm, vec=c, verts=bm.verts)
        return self._obj(bm, mat, part, bev, segs)

    def cyl(self, c, r, length, mat=D, bev=0.1, part='Body', segs=24, axis='y', r2=None):
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=segs, radius1=r, radius2=r if r2 is None else r2, depth=length)
        rot = {'y': Matrix.Rotation(math.radians(-90), 4, 'X'), 'x': Matrix.Rotation(math.radians(90), 4, 'Y'), 'z': Matrix.Identity(4)}[axis]
        bmesh.ops.transform(bm, matrix=rot, verts=bm.verts)
        bmesh.ops.translate(bm, vec=c, verts=bm.verts)
        return self._obj(bm, mat, part, bev, 2)

    def tube(self, c, r_out, r_in, length, mat=D, part='Body', segs=24, axis='y'):
        ob = self.cyl(c, r_out, length, mat, 0.08, part, segs, axis)
        cut = self.cyl(c, r_in, length + 2, mat, 0, '_cut', segs, axis)
        self.boolean(ob, cut)
        return ob

    def boolean(self, ob, cutter):
        """Soustrait cutter de ob (avant le chanfrein)."""
        md = ob.modifiers.new('cut', 'BOOLEAN')
        md.operation = 'DIFFERENCE'
        md.object = cutter
        md.solver = 'EXACT'
        # le booleen passe avant le chanfrein
        while ob.modifiers[0].name != 'cut':
            bpy.context.view_layer.objects.active = ob
            with bpy.context.temp_override(object=ob):
                bpy.ops.object.modifier_move_up(modifier='cut')
        cutter.hide_render = True
        cutter.hide_set(True)
        for lst in self.parts.values():
            if cutter in lst:
                lst.remove(cutter)
        self.parts.setdefault('_cut', []).append(cutter)

    def slots(self, ob, y0, y1, n, z, h, w=0.9, x=0.0, depth=20.0, axis='x'):
        """Rangee de lumieres (ouvertures) dans ob, traversant selon axis."""
        step = (y1 - y0) / max(n - 1, 1)
        for i in range(n):
            y = y0 + i * step
            s = (depth, w, h) if axis == 'x' else (w, h, depth) if axis == 'z' else (w, depth, h)
            c = self.box((x, y, z), s, D, 0.0, '_cut')
            self.boolean(ob, c)

    def socket(self, name, loc):
        self.sockets[name] = tuple(loc)

    # -- briques communes -------------------------------------------------
    def grip(self, y0=-4.0, w=3.6, ang=0.0, part='Grip', mat=B, top=2.5):
        pts = [(y0, top), (y0 + 6.2, top), (y0 + 3.8 - ang, -10.5), (y0 - 2.4 - ang, -9.8), (y0 - 1.2, 0.5)]
        g = self.profile(pts, -w / 2, w / 2, mat, 0.6, part, 3)
        for k in range(5):  # stries horizontales le long de la poignee
            t = k / 4.0
            z = -1.0 - t * 7.5
            yc = y0 + 2.4 - (1.4 + ang) * (t * 7.5 + 1.0) / 11.0
            self.box((0, yc, z), (w + 0.1, 3.6, 0.3), D, 0.06, part)
        return g

    def grip_mag(self, y0, ang, w, base=A):
        """Chargeur de pistolet loge dans la poignee : corps cache + semelle visible."""
        self.profile([(y0 + 0.9, 1.5), (y0 + 4.6, 1.5), (y0 + 3.1 - ang, -10.4), (y0 - 1.3 - ang, -10.0)],
                     -w / 2 + 0.35, w / 2 - 0.35, D, 0.1, 'Mag')
        self.box((0, y0 + 0.7 - ang, -10.75), (w - 0.2, 6.6, 0.7), base, 0.15, 'Mag')

    def trigger_group(self, y=2.2, z=0.2):
        self.profile([(y - 2.6, 2.6), (y + 4.8, 2.6), (y + 4.8, 1.8), (y + 4.2, -1.6), (y - 1.8, -1.6), (y - 2.6, 0.4)],
                     -0.45, 0.45, D, 0.2, 'TriggerGuard')
        tg_cut = self.profile([(y - 1.8, 1.8), (y + 4.0, 1.8), (y + 3.5, -0.9), (y - 1.1, -0.9)], -2, 2, D, 0, '_cut')
        self.boolean(self.parts['TriggerGuard'][-1], tg_cut)
        self.profile([(y + 0.6, 2.4), (y + 1.4, 2.4), (y + 1.2, 0.6), (y + 0.4, -0.4), (y + 0.0, 0.2), (y + 0.7, 0.9)],
                     -0.3, 0.3, D, 0.08, 'Trigger')

    def rail(self, y0, y1, z, w=2.4):
        self.box((0, (y0 + y1) / 2, z - 0.55), (w, y1 - y0, 1.1), D, 0.15, 'Rail')
        y = y0 + 0.8
        while y < y1 - 0.4:
            self.box((0, y, z + 0.25), (w, 0.55, 0.5), D, 0.08, 'Rail')
            y += 1.0

    def irons(self, rear_y, front_y, line_z, base_z, fold=False):
        self.box((0, rear_y, (base_z + line_z - 0.8) / 2), (2.4, 1.6, line_z - 0.8 - base_z), D, 0.25, 'Sights')
        self.tube((0, rear_y, line_z), 0.9, 0.45, 0.6, D, 'Sights', 16)
        for s in (1, -1):
            self.box((s * 1.0, rear_y, line_z + 0.2), (0.4, 1.2, 2.0), D, 0.1, 'Sights')
        self.box((0, front_y, (base_z + line_z - 1.8) / 2), (2.0, 1.6, line_z - 1.8 - base_z), D, 0.25, 'Sights')
        self.box((0, front_y, line_z - 0.9), (0.3, 0.45, 1.8), D, 0.04, 'Sights')
        self.box((0, front_y, line_z + 0.05), (0.32, 0.3, 0.3), A, 0.05, 'Sights')
        for s in (1, -1):
            self.box((s * 1.05, front_y, line_z - 0.5), (0.35, 1.2, 2.4), D, 0.08, 'Sights')

    def rear_notch(self, y, z0, z1, w, ly):
        """Open rear sight: a low bar and two ears, so that the front post is seen between them."""
        bar = (z1 - z0) * 0.4
        self.box((0, y, z0 + bar / 2), (w, ly, bar), D, 0.08, 'Sights')
        for s in (1, -1):
            self.box((s * (w / 2 - 0.26), y, (z0 + z1) / 2), (0.52, ly, z1 - z0), D, 0.06, 'Sights')

    def accent_strip(self, y, z, ly, lz, x):
        for s in (1, -1):
            self.box((s * x, y, z), (0.22, ly, lz), A, 0.06, 'Accent')

    def muzzle_brake(self, y, r=1.4, length=4.5, z=9.9, ports=3):
        mb = self.cyl((0, y, z), r, length, D, 0.15, 'Muzzle', 20)
        bore = self.cyl((0, y, z), r * 0.42, length + 1, D, 0, '_cut', 16)
        self.boolean(mb, bore)
        for i in range(ports):
            c = self.box((0, y - length / 2 + 1.0 + i * (length - 2.0) / max(ports - 1, 1), z), (r * 3, 0.55, r * 1.1), D, 0, '_cut')
            self.boolean(mb, c)
        return mb

    # -- finalisation -----------------------------------------------------
    def finish(self, out_dir, meta):
        bpy.context.view_layer.update()
        # objet de travail : copies evaluees de toutes les pieces visibles
        objs = [o for p, l in self.parts.items() if not p.startswith('_') for o in l]
        dg = bpy.context.evaluated_depsgraph_get()
        bm = bmesh.new()
        mats = [B, D, A, G]
        for o in objs:
            eo = o.evaluated_get(dg)
            me = bpy.data.meshes.new_from_object(eo)
            me.transform(o.matrix_world)
            slot = mats.index(o.material_slots[0].material.name[:-3])
            for p in me.polygons:
                p.material_index = slot
            tmp = bmesh.new()
            tmp.from_mesh(me)
            tmp_me = bpy.data.meshes.new('tmp')
            tmp.to_mesh(tmp_me)
            tmp.free()
            bm.from_mesh(tmp_me)
            bpy.data.meshes.remove(tmp_me)
            bpy.data.meshes.remove(me)
        me = bpy.data.meshes.new('SM_Wpn_' + self.gid)
        bm.to_mesh(me)
        bm.free()
        for k in mats:
            me.materials.append(bpy.data.materials[k + 'Mat'])
        final = bpy.data.objects.new(me.name, me)
        bpy.context.scene.collection.objects.link(final)
        # nettoyage, normales et UV
        bpy.ops.object.select_all(action='DESELECT')
        bpy.context.view_layer.objects.active = final
        final.select_set(True)
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.mesh.remove_doubles(threshold=0.001)
        bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.003, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode='OBJECT')
        wn = final.modifiers.new('wn', 'WEIGHTED_NORMAL')
        wn.keep_sharp = True
        with bpy.context.temp_override(object=final, active_object=final):
            bpy.ops.object.modifier_apply(modifier='wn')
        tris = sum(len(p.vertices) - 2 for p in me.polygons)
        bb = [final.matrix_world @ Vector(c) for c in final.bound_box]
        lo = [min(v[i] for v in bb) for i in range(3)]
        hi = [max(v[i] for v in bb) for i in range(3)]
        meta = dict(meta, tris=tris, bounds_min=[round(v, 2) for v in lo], bounds_max=[round(v, 2) for v in hi],
                    sockets={k: list(v) for k, v in self.sockets.items()},
                    parts=sorted(p for p in self.parts if not p.startswith('_')))
        # .blend source (pieces separees + maillage final)
        self.col.hide_render = True
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, '%s.blend' % self.gid), compress=True)
        render_preview(final, os.path.join(out_dir, 'preview_%s.png' % self.gid))
        export_fbx(final, self.sockets, os.path.join(out_dir, 'SM_Wpn_%s.fbx' % self.gid))
        return meta


def export_fbx(final, sockets, path):
    """Export en cm (echelle 0.01) ; sockets FBX SOCKET_<nom> enfants du maillage.

    L'import FBX d'Unreal (repere main gauche) inverse Y : le maillage est exporte en miroir Y
    pour retrouver dans Unreal exactement les coordonnees de modelisation (bouche vers +Y).
    """
    bpy.ops.object.select_all(action='DESELECT')
    final.data.transform(Matrix.Diagonal((1, -1, 1, 1)))
    final.data.flip_normals()
    empties = []
    for k, loc in sockets.items():
        e = bpy.data.objects.new('SOCKET_' + k, None)
        bpy.context.scene.collection.objects.link(e)
        e.parent = final
        e.location = (loc[0], -loc[1], loc[2])
        empties.append(e)
    final.select_set(True)
    for e in empties:
        e.select_set(True)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, global_scale=0.01, apply_unit_scale=True,
                             apply_scale_options='FBX_SCALE_ALL', axis_forward='-Z', axis_up='Y',
                             object_types={'MESH', 'EMPTY'}, mesh_smooth_type='FACE', use_mesh_modifiers=True,
                             add_leaf_bones=False, bake_anim=False, path_mode='STRIP')
    for e in empties:
        bpy.data.objects.remove(e)


def render_preview(final, path):
    sc = bpy.context.scene
    for o in sc.objects:
        o.hide_render = o is not final
    bb = [final.matrix_world @ Vector(c) for c in final.bound_box]
    ctr = sum(bb, Vector()) / 8
    ly = bb[6][1] - bb[0][1]
    lz = bb[6][2] - bb[0][2]
    cam_d = bpy.data.cameras.new('cam')
    cam_d.type = 'ORTHO'
    cam_d.ortho_scale = max(ly * 0.92, lz * 2.0) * 1.12
    cam_d.clip_end = 10000
    cam = bpy.data.objects.new('cam', cam_d)
    sc.collection.objects.link(cam)
    d = Vector((1.0, 0.35, 0.28)).normalized()
    cam.location = ctr + d * 300
    cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
    sc.camera = cam
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'
    sc.display.shading.color_type = 'MATERIAL'
    sc.display.shading.show_cavity = True
    sc.display.shading.cavity_type = 'BOTH'
    sc.display.shading.show_specular_highlight = True
    sc.render.resolution_x, sc.render.resolution_y = 1400, 700
    sc.render.film_transparent = False
    sc.world = sc.world or bpy.data.worlds.new('w')
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)


# ================================================================ armes ====
# Pistolets ------------------------------------------------------------------
def vex3(g):
    """VEX-3 : pistolet a rafale, carcasse longue, glissiere a evidements lateraux."""
    sl = g.profile([(-5.2, 7.4), (17.5, 7.4), (18.6, 8.4), (18.6, 11.2), (17.0, 12.0), (-3.6, 12.0), (-5.2, 11.0)],
                   -1.55, 1.55, B, 0.35, 'Slide', 3)
    g.slots(sl, 9.5, 15.5, 4, 10.2, 2.2, 0.7, axis='x')
    for k in range(6):  # stries arriere
        g.box((0, -4.6 + k * 0.6, 9.7), (3.2, 0.25, 3.6), D, 0.04, 'Slide')
    g.profile([(-4.8, 4.0), (16.5, 4.0), (17.2, 5.0), (17.2, 7.4), (-4.8, 7.4)], -1.4, 1.4, D, 0.3, 'Frame')
    g.rail(8.0, 15.5, 4.0, 2.0)
    g.cyl((0, 18.9, 9.6), 0.75, 1.2, D, 0.05, 'Barrel', 20)
    g.grip(-4.2, 3.2, 0.6, top=4.2)
    g.trigger_group(1.0)
    g.grip_mag(-4.2, 0.6, 3.2)
    g.box((1.7, 3.8, 6.0), (0.5, 1.6, 0.9), D, 0.1, 'Selector')
    g.accent_strip(6.0, 7.0, 10, 0.3, 1.45)
    g.box((0, 17.4, 12.4), (0.4, 0.8, 0.9), D, 0.05, 'Sights')
    g.box((0, 17.4, 12.9), (0.42, 0.35, 0.3), A, 0.05, 'Sights')
    for s in (1, -1):
        g.box((s * 0.65, -3.8, 12.4), (0.45, 0.8, 0.9), D, 0.06, 'Sights')
    g.socket('Muzzle', (0, 19.6, 9.6))
    series_inlay(g, 1.55, 9.55, 4.2, 0.72)
    return dict(sight=(0, -3.8, 12.7), eye=18, fov=0.9, cls='Pistol')


def kora(g):
    """KORA : pistolet compact a rafale, carcasse polymere, glissiere biseautee et compensateur integre."""
    sl = g.profile([(-4.6, 7.6), (15.0, 7.6), (16.8, 8.6), (16.8, 11.0), (15.6, 12.2), (-3.0, 12.2), (-4.6, 10.6)],
                   -1.6, 1.6, D, 0.3, 'Slide', 3)
    cut = g.profile([(11.5, 13), (16.9, 13), (16.9, 11.6), (11.5, 11.6)], -0.6, 0.6, D, 0, '_cut')
    g.boolean(sl, cut)  # fenetre de compensateur
    for k in range(5):
        g.box((0, -3.9 + k * 0.65, 9.9), (3.3, 0.3, 3.4), B, 0.04, 'Slide')
    g.profile([(-4.2, 3.8), (15.6, 3.8), (16.6, 4.8), (16.6, 7.6), (-4.2, 7.6)], -1.5, 1.5, B, 0.4, 'Frame')
    g.accent_strip(9.0, 5.8, 12, 0.35, 1.52)
    g.cyl((0, 17.1, 9.7), 0.7, 0.8, D, 0.05, 'Barrel', 20)
    g.grip(-3.6, 3.4, 1.2, mat=B, top=4.0)
    g.trigger_group(1.4)
    g.grip_mag(-3.6, 1.2, 3.4, D)
    g.box((0, -3.0, -11.1), (3.5, 2.0, 0.4), A, 0.05, 'Mag')
    g.box((0, 15.6, 12.3), (1.6, 1.2, 0.5), D, 0.12, 'Sights')
    g.box((0, 15.6, 12.7), (0.4, 0.8, 0.6), D, 0.05, 'Sights')
    g.box((0, 15.6, 12.95), (0.42, 0.35, 0.3), A, 0.05, 'Sights')
    g.rear_notch(-3.2, 12.1, 13.1, 2.2, 1.0)
    g.socket('Muzzle', (0, 17.6, 9.7))
    series_inlay(g, 1.6, 9.7, 4.4, 0.65)
    return dict(sight=(0, -3.2, 13.0), eye=18, fov=0.9, cls='Pistol')


def bastion(g):
    """BASTION : pistolet lourd, glissiere massive a nervure superieure, canon carene."""
    sl = g.profile([(-5.8, 7.2), (20.5, 7.2), (21.5, 8.4), (21.5, 12.6), (20.0, 13.4), (-4.2, 13.4), (-5.8, 11.8)],
                   -1.9, 1.9, D, 0.4, 'Slide', 3)
    g.slots(sl, 3.0, 17.0, 6, 12.0, 1.1, 1.3, axis='x')
    g.box((0, 7.6, 13.8), (1.2, 25, 0.8), D, 0.2, 'Slide')  # nervure
    for k in range(7):
        g.box((0, -5.3 + k * 0.6, 10.3), (3.9, 0.28, 4.6), B, 0.04, 'Slide')
    g.profile([(-5.2, 3.6), (19.5, 3.6), (20.5, 4.8), (20.5, 7.2), (-5.2, 7.2)], -1.75, 1.75, B, 0.45, 'Frame')
    g.rail(9.0, 18.5, 3.6, 2.4)
    g.cyl((0, 21.9, 10.3), 1.05, 1.0, D, 0.08, 'Barrel', 24)
    g.grip(-4.8, 3.9, 0.4, top=3.8)
    g.trigger_group(1.0)
    g.grip_mag(-4.8, 0.4, 3.9, D)
    g.box((-1.95, 4.5, 6.0), (0.3, 3.0, 0.8), A, 0.05, 'Accent')
    g.box((1.95, 4.5, 6.0), (0.3, 3.0, 0.8), A, 0.05, 'Accent')
    g.box((0, 19.5, 14.6), (0.5, 0.9, 1.2), D, 0.06, 'Sights')
    g.box((0, 19.5, 15.25), (0.52, 0.4, 0.35), A, 0.05, 'Sights')
    for s in (1, -1):
        g.box((s * 0.8, -4.6, 14.5), (0.5, 1.0, 1.1), D, 0.06, 'Sights')
    g.box((0, -6.1, 10.5), (0.9, 1.2, 1.6), D, 0.15, 'Hammer')
    g.socket('Muzzle', (0, 22.4, 10.3))
    series_inlay(g, 1.9, 9.65, 4.8, 0.82)
    return dict(sight=(0, -4.6, 15.0), eye=18, fov=0.85, cls='Pistol')


# Fusils d'assaut -------------------------------------------------------------
def receiver_ar(g, y0, y1, w=2.6, top=13.6, bot=3.0, mat=B):
    r = g.profile([(y0, bot + 1.2), (y0 + 2, bot), (y1, bot), (y1, top - 0.8), (y1 - 1.5, top), (y0 + 1, top), (y0, top - 1.5)],
                  -w, w, mat, 0.5, 'Receiver', 3)
    return r


def series_inlay(g, width, height, center=0.0, scale=1.0):
    """Layered enamel badge with a satin border and three inset chevrons."""
    for side in (-1, 1):
        def plate(points, near, far, finish):
            left, right = sorted((side * (width + near), side * (width + far)))
            g.profile([(center + y * scale, height + z * scale) for y, z in points], left, right,
                      finish, 0.035, 'Enamel')

        plate([(-4, 0), (-3.4, -1.05), (2, -1.05), (3.4, 1.05), (-3.4, 1.05)], -0.12, 0.14, D)
        plate([(-3.7, 0), (-3.2, -0.84), (1.9, -0.84), (3, 0.84), (-3.2, 0.84)], 0.11, 0.21, B)
        for index in range(3):
            y = -2.75 + index * 0.86
            plate([(y, -0.52), (y + 0.43, -0.52), (y + 1.08, 0.52), (y + 0.65, 0.52)],
                  0.19, 0.25, A if index == 0 else D)
        for z in (-0.32, 0.05, 0.42):
            g.box((side * (width + 0.24), center + 1.25 * scale, height + z * scale),
                  (0.08, (1.12 + z) * scale, 0.09 * scale), D, 0.025, 'Enamel')


def duet(g):
    """DUET : fusil d'assaut a rafale de deux, corps compact, crosse squelette, garde-main a events."""
    rc = receiver_ar(g, -6, 20, 2.6)
    series_inlay(g, 2.6, 11.35)
    g.slots(rc, 2, 14, 4, 11.4, 1.0, 1.2, axis='x')  # fenetre d'ejection stylisee
    g.box((2.75, 8.5, 10.5), (0.3, 7, 2.6), D, 0.1, 'Bolt')
    g.box((0, -1, 14.3), (1.4, 3.0, 1.2), D, 0.2, 'ChargingHandle')
    hg = g.profile([(20, 4.0), (40, 5.0), (41.5, 6.5), (41.5, 13.0), (40, 13.6), (20, 13.8)], -2.5, 2.5, B, 0.6, 'Handguard', 3)
    g.slots(hg, 24, 37, 6, 10.4, 2.0, 1.1, axis='x')
    g.slots(hg, 24, 37, 6, 6.4, 1.6, 1.1, axis='x')
    g.cyl((0, 46.0, 9.9), 0.95, 9.5, D, 0.08, 'Barrel', 20)
    g.muzzle_brake(50.5, 1.35, 3.8)
    g.cyl((0, 33, 14.9), 0.7, 14, D, 0.08, 'GasTube', 16)
    # crosse squelette
    st = g.profile([(-6, 13.0), (-26, 12.0), (-28, 11.5), (-28, 2.0), (-25, 0.8), (-21, 2.5), (-8, 4.5), (-6, 4.5)], -1.7, 1.7, B, 0.5, 'Stock', 3)
    c = g.profile([(-10, 10.8), (-24.5, 10.2), (-24.5, 4.2), (-21, 3.8), (-10, 6.0)], -3, 3, B, 0, '_cut')
    g.boolean(st, c)
    g.box((0, -28.2, 6.8), (3.8, 1.2, 9.6), D, 0.4, 'Stock')
    g.grip(-4.0, 3.6, 0.8)
    g.trigger_group(2.0)
    # chargeur courbe
    g.profile([(8.6, 3.0), (14.2, 3.0), (15.6, -8.0), (17.6, -16.0), (12.0, -17.2), (10.0, -8.5)], -1.5, 1.5, D, 0.35, 'Mag', 3)
    g.box((0, 14.8, -16.9), (3.4, 6.0, 0.6), A, 0.12, 'Mag')
    g.accent_strip(8, 9.0, 18, 0.45, 2.62)
    g.rail(-3, 19, 14.6)
    g.rail(23, 39, 14.4)
    g.irons(0.0, 39.5, 17.8, 14.6)
    for s, x in ((1, 2.55), (-1, -2.55)):
        g.box((x, 30, 9.0), (0.2, 6, 0.4), A, 0.05, 'Accent')
    g.socket('Muzzle', (0, 52.5, 9.9))
    g.socket('Sight', (0, 8, 14.6))
    g.socket('Under', (0, 32, 4.5))
    return dict(sight=(0, 0.0, 17.8), eye=14, fov=0.85, cls='AR')


def kestrel(g):
    """KESTREL : fusil d'assaut a corps superieur plat, crosse fixe pleine, garde-main octogonal."""
    rc = receiver_ar(g, -5, 21, 2.7, 13.0, 3.2)
    series_inlay(g, 2.7, 9.1)
    g.box((0, 8, 13.6), (5.2, 26, 1.2), D, 0.3, 'Receiver')
    g.box((2.85, 9, 9.8), (0.3, 6.5, 2.4), D, 0.1, 'Bolt')
    g.cyl((0, 33, 9.9), 2.9, 23, B, 0.3, 'Handguard', 8)  # octogonal
    hg = g.parts['Handguard'][-1]
    for k in range(5):
        c = g.cyl((0, 25 + k * 4, 9.9), 3.2, 1.2, D, 0, '_cut', 8)
        g.boolean(hg, c)
        g.cyl((0, 25 + k * 4, 9.9), 2.75, 1.2, D, 0.0, 'Handguard', 8)
    g.cyl((0, 47.0, 9.9), 1.0, 8, D, 0.08, 'Barrel', 20)
    g.muzzle_brake(52.0, 1.25, 3.2, ports=2)
    st = g.profile([(-5, 12.8), (-27, 12.2), (-29, 11.0), (-29, 1.5), (-26.5, 0.5), (-12, 3.0), (-5, 4.0)], -2.0, 2.0, B, 0.6, 'Stock', 3)
    g.slots(st, -23, -12, 3, 8.5, 3.0, 2.2, axis='x')
    g.box((0, -29.3, 6.2), (4.2, 0.9, 10.8), D, 0.35, 'Stock')
    g.accent_strip(-18, 11.5, 12, 0.35, 2.02)
    g.grip(-3.6, 3.7, 0.0)
    g.trigger_group(2.2)
    g.profile([(9.0, 3.2), (14.6, 3.2), (15.4, -7.0), (16.4, -16.2), (11.0, -16.8), (10.0, -7.0)], -1.55, 1.55, D, 0.35, 'Mag', 3)
    g.box((0, 13.7, -16.8), (3.5, 5.8, 0.6), A, 0.12, 'Mag')
    g.box((0, 0, 14.8), (1.6, 2.4, 1.4), D, 0.2, 'ChargingHandle')
    g.rail(-3, 20, 14.2 + 0.0)
    g.irons(0.5, 42.0, 17.4, 14.2)
    g.box((0, 42.0, 13.2), (2.2, 2.0, 1.6), D, 0.25, 'Sights')
    g.accent_strip(9, 6.0, 20, 0.4, 2.72)
    g.socket('Muzzle', (0, 53.6, 9.9))
    g.socket('Sight', (0, 8, 14.2))
    g.socket('Under', (0, 30, 6.5))
    return dict(sight=(0, 0.5, 17.4), eye=14, fov=0.85, cls='AR')


def ormeau(g):
    """ORMEAU : fusil modulaire, corps superieur haut, garde-main a rails quadruples, crosse reglable."""
    rc = g.profile([(-6, 4.0), (-4, 2.8), (22, 2.8), (22, 14.8), (-6, 14.8)], -2.8, 2.8, B, 0.55, 'Receiver', 3)
    g.box((0, 8, 7.2), (5.9, 18, 0.5), A, 0.05, 'Accent')
    g.box((2.95, 10, 11.2), (0.3, 7.5, 2.6), D, 0.1, 'Bolt')
    g.box((-3.0, 3, 13.0), (0.8, 2.6, 1.4), D, 0.2, 'ChargingHandle')
    hg = g.box((0, 31.5, 9.4), (5.4, 19, 9.0), B, 0.5, 'Handguard')
    g.slots(hg, 25, 38, 5, 9.4, 4.0, 1.3, axis='x')
    for s in (1, -1):
        g.box((s * 2.95, 31.5, 9.4), (0.8, 18, 1.8), D, 0.12, 'Rail')
    g.rail(-4, 41, 15.4)
    g.box((0, 31.5, 4.6), (2.4, 18, 0.8), D, 0.15, 'Rail')
    g.cyl((0, 46.0, 9.9), 1.0, 9, D, 0.08, 'Barrel', 20)
    g.muzzle_brake(51.5, 1.4, 4.2, ports=4)
    # crosse reglable sur tube
    g.cyl((0, -12, 10.0), 1.4, 14, D, 0.1, 'Stock', 20)
    st = g.profile([(-14, 13.6), (-27.5, 13.0), (-28.5, 12.0), (-28.5, 2.2), (-26, 1.2), (-19, 4.5), (-14, 7.6)], -2.1, 2.1, B, 0.6, 'Stock', 3)
    g.box((0, -24, 14.0), (2.6, 5, 1.0), D, 0.2, 'Stock')
    g.box((0, -28.8, 7.4), (4.4, 0.9, 10.6), D, 0.35, 'Stock')
    g.grip(-3.8, 3.8, 0.4)
    g.trigger_group(2.2)
    g.profile([(9.2, 2.8), (14.8, 2.8), (15.2, -8.0), (15.6, -16.2), (10.2, -16.4), (9.8, -8.0)], -1.6, 1.6, B, 0.35, 'Mag', 3)
    for k in range(3):
        g.box((0, 12.5, -4 - k * 4), (3.4, 4.6, 0.4), D, 0.08, 'Mag')
    g.box((0, 13.0, -16.5), (3.6, 6.2, 0.5), A, 0.1, 'Mag')
    g.socket('Muzzle', (0, 53.6, 9.9))
    g.socket('Sight', (0, 8, 15.4))
    g.socket('Under', (0, 31.5, 4.2))
    series_inlay(g, 2.8, 10.1, 0.6)
    return dict(sight=(0, 0.0, 18.6), eye=14, fov=0.85, cls='AR', needs_optic=True)


def carreau(g):
    """CARREAU : carabine compacte, corps anguleux, chargeur droit, crosse fixe a amortisseur."""
    rc = g.profile([(-5, 3.6), (4, 2.6), (19, 2.6), (21, 5.0), (21, 14.0), (17, 15.0), (-3, 15.0), (-5, 13.0)],
                   -2.7, 2.7, B, 0.55, 'Receiver', 3)
    c = g.profile([(4, 11.0), (14, 11.0), (14, 13.5), (4, 13.5)], 1.8, 4.0, B, 0, '_cut')
    g.boolean(rc, c)
    g.box((2.4, 9, 12.2), (0.4, 9.6, 2.2), D, 0.1, 'Bolt')
    g.accent_strip(-1, 6.0, 8, 0.6, 2.72)
    hg = g.profile([(21, 4.8), (37, 5.6), (38, 7.0), (38, 12.8), (37, 13.6), (21, 14.0)], -2.4, 2.4, D, 0.5, 'Handguard', 3)
    g.slots(hg, 24, 35, 4, 9.6, 3.6, 1.6, axis='x')
    g.cyl((0, 43, 9.9), 1.05, 10, D, 0.08, 'Barrel', 20)
    g.muzzle_brake(48.5, 1.5, 4.0, ports=2)
    st = g.profile([(-5, 13.6), (-25, 12.6), (-26.5, 11.6), (-26.5, 2.0), (-23, 1.2), (-10, 4.0), (-5, 4.0)], -2.0, 2.0, B, 0.6, 'Stock', 3)
    cc = g.profile([(-9, 11.0), (-21, 10.4), (-21, 4.8), (-10, 6.5)], -3, 3, B, 0, '_cut')
    g.boolean(st, cc)
    g.box((0, -26.8, 7.0), (4.2, 1.0, 10.4), A, 0.3, 'Stock')
    g.grip(-3.4, 3.6, 0.5)
    g.trigger_group(2.4)
    g.profile([(9.4, 2.6), (14.6, 2.6), (14.6, -15.0), (9.4, -15.0)], -1.55, 1.55, D, 0.35, 'Mag', 3)
    g.box((0, 12.0, -15.4), (3.6, 6.0, 0.8), B, 0.2, 'Mag')
    g.rail(-3, 37, 15.6)
    g.irons(-1.0, 35.0, 18.6, 15.6)
    g.socket('Muzzle', (0, 50.5, 9.9))
    g.socket('Sight', (0, 9, 15.6))
    g.socket('Under', (0, 29, 4.8))
    series_inlay(g, 2.7, 9.3, 0.8)
    return dict(sight=(0, -1.0, 18.6), eye=14, fov=0.85, cls='AR')


def flamberge(g):
    """FLAMBERGE : fusil lourd, corps epais a carenage avant, chargeur large tres courbe."""
    rc = g.profile([(-6, 3.4), (-3, 1.8), (22, 1.8), (24, 4.0), (24, 14.0), (20, 16.0), (-4, 16.0), (-6, 14.0)],
                   -3.0, 3.0, B, 0.6, 'Receiver', 3)
    g.slots(rc, -1, 7, 3, 13.4, 1.6, 1.1, axis='x')
    g.box((3.15, 12, 10.6), (0.35, 8, 2.8), D, 0.12, 'Bolt')
    g.cyl((-3.2, 6, 12.6), 0.55, 2.4, D, 0.08, 'ChargingHandle', 12, 'x')
    sh = g.profile([(24, 4.8), (42, 6.4), (44, 8.0), (44, 13.0), (42, 14.4), (24, 15.2)], -2.9, 2.9, B, 0.7, 'Shroud', 3)
    for z in (7.4, 12.0):
        g.slots(sh, 28, 40, 5, z, 1.4, 2.0, axis='x')
    g.accent_strip(34, 9.7, 14, 0.5, 2.92)
    g.cyl((0, 48.0, 9.9), 1.15, 9, D, 0.08, 'Barrel', 20)
    g.muzzle_brake(53.5, 1.7, 5.0, ports=3)
    st = g.profile([(-6, 14.4), (-29, 13.4), (-31, 12.0), (-31, 1.4), (-28, 0.2), (-12, 2.6), (-6, 3.6)], -2.3, 2.3, B, 0.7, 'Stock', 3)
    g.slots(st, -25, -14, 2, 8.0, 4.0, 3.0, axis='x')
    g.box((0, -31.3, 6.6), (4.8, 1.0, 11.4), D, 0.4, 'Stock')
    g.grip(-3.8, 3.9, 1.0)
    g.trigger_group(2.0)
    g.profile([(9.0, 2.0), (16.4, 2.0), (18.6, -6.0), (22.2, -14.6), (15.6, -16.6), (11.6, -7.0)], -1.8, 1.8, D, 0.4, 'Mag', 3)
    for k in range(4):
        g.box((0, 13.4 + k * 1.3, -3.0 - k * 3.0), (3.9, 3.2, 0.35), B, 0.06, 'Mag')
    g.box((0, 19.0, -15.9), (4.0, 6.6, 0.6), A, 0.12, 'Mag')
    g.rail(-3, 22, 16.6)
    g.irons(-1.0, 42.0, 19.6, 16.6 if False else 15.2)
    g.socket('Muzzle', (0, 56.0, 9.9))
    g.socket('Sight', (0, 9, 16.6))
    g.socket('Under', (0, 34, 5.6))
    series_inlay(g, 3.0, 10.3, 0.4)
    return dict(sight=(0, -1.0, 19.6), eye=14, fov=0.85, cls='AR')


# Pistolets-mitrailleurs ----------------------------------------------------------
def mouche(g):
    """MOUCHE : PM compact, chargeur dans la poignee, crosse filaire repliable, canon court a manchon."""
    rc = g.profile([(-6, 4.0), (-5, 2.6), (14, 2.6), (16, 4.0), (16, 13.0), (14, 14.0), (-4, 14.0), (-6, 12.0)],
                   -2.3, 2.3, B, 0.5, 'Receiver', 3)
    g.slots(rc, 9, 15, 3, 11.0, 1.0, 0.9, axis='x')
    g.box((2.45, 5, 10.0), (0.3, 6, 2.0), D, 0.1, 'Bolt')
    g.cyl((0, 21, 9.4), 1.9, 10, D, 0.15, 'Shroud', 20)
    sh = g.parts['Shroud'][-1]
    for k in range(4):
        c = g.box((0, 17.5 + k * 2.2, 9.4), (5, 0.9, 1.0), D, 0, '_cut')
        g.boolean(sh, c)
    g.cyl((0, 27.0, 9.4), 0.75, 2.5, D, 0.05, 'Barrel', 16)
    # poignee + chargeur dans la poignee
    g.profile([(-4.0, 2.6), (2.4, 2.6), (1.0, -9.6), (-5.0, -9.2)], -1.9, 1.9, B, 0.6, 'Grip', 3)
    g.profile([(-3.4, -9.0), (1.4, -9.0), (0.4, -20.0), (-4.2, -19.8)], -1.35, 1.35, D, 0.3, 'Mag', 3)
    g.box((0, -1.9, -20.2), (3.0, 4.8, 0.7), A, 0.1, 'Mag')
    g.trigger_group(4.2)
    # crosse filaire
    for z in (11.8, 5.0):
        g.box((0, -14, z), (0.9, 17, 0.9), D, 0.25, 'Stock')
    g.box((0, -22.6, 8.4), (3.4, 1.0, 8.6), D, 0.35, 'Stock')
    g.box((0, -22.0, 8.4), (0.4, 0.4, 8.0), A, 0.05, 'Stock')
    g.rail(-2, 14, 14.6)
    g.rear_notch(-2, 14.9, 16.8, 2.2, 1.4)
    g.box((0, 13.6, 15.7), (0.3, 0.5, 1.7), D, 0.04, 'Sights')
    g.box((0, 13.6, 16.6), (0.32, 0.3, 0.3), A, 0.04, 'Sights')
    g.accent_strip(4, 6.0, 14, 0.35, 2.32)
    g.socket('Muzzle', (0, 28.3, 9.4))
    g.socket('Sight', (0, 6, 14.6))
    series_inlay(g, 2.3, 10.25, -0.75, 0.74)
    return dict(sight=(0, -2.0, 16.7), eye=14, fov=0.85, cls='SMG')


def vapeur(g):
    """VAPEUR : PM a corps tubulaire, chargeur avant decale, poignee avant integree, crosse pliante pleine."""
    tb = g.cyl((0, 10, 10.2), 3.0, 30, B, 0.4, 'Receiver', 32)
    g.slots(tb, 0, 20, 5, 13.0, 1.4, 1.6, axis='z')
    g.box((0, 8, 6.2), (4.4, 24, 4.4), B, 0.5, 'Receiver')
    g.box((2.9, 4, 10.6), (0.4, 5.6, 1.8), D, 0.1, 'Bolt')
    g.cyl((0, 25.5, 10.2), 3.2, 1.2, A, 0.1, 'Accent', 32)
    g.cyl((0, 28.5, 10.2), 1.6, 5, D, 0.12, 'Barrel', 20)
    g.muzzle_brake(32.0, 1.6, 2.4, z=10.2, ports=2)
    g.grip(-3.8, 3.4, 0.6)
    g.trigger_group(2.2)
    g.profile([(9.0, 4.2), (13.4, 4.2), (13.8, -14.5), (9.4, -14.5)], -1.4, 1.4, D, 0.3, 'Mag', 3)
    g.box((0, 11.4, -14.9), (3.2, 5.0, 0.7), A, 0.1, 'Mag')
    g.profile([(19.0, 4.0), (22.4, 4.0), (21.4, -5.6), (19.2, -5.6)], -1.5, 1.5, B, 0.5, 'ForeGrip', 3)
    st = g.profile([(-5.5, 13.0), (-20.5, 12.0), (-21.5, 10.8), (-21.5, 3.0), (-19, 2.2), (-8, 4.2), (-5.5, 4.2)],
                   -1.6, 1.6, B, 0.5, 'Stock', 3)
    cc = g.profile([(-8.5, 10.8), (-18.6, 10.2), (-18.6, 5.0), (-9, 6.4)], -3, 3, B, 0, '_cut')
    g.boolean(st, cc)
    g.cyl((0, -5.6, 8.6), 0.7, 2.0, D, 0.05, 'Stock', 16, 'x')
    g.rail(-2, 22, 13.6)
    g.rear_notch(-1.0, 13.7, 15.6, 2.2, 1.4)
    g.box((0, 21.0, 14.5), (0.3, 0.5, 1.7), D, 0.04, 'Sights')
    g.box((0, 21.0, 15.4), (0.32, 0.3, 0.3), A, 0.04, 'Sights')
    g.socket('Muzzle', (0, 33.3, 10.2))
    g.socket('Sight', (0, 8, 13.6))
    g.socket('Under', (0, 21, 4.0))
    series_inlay(g, 2.2, 6.65, 0.3, 0.84)
    return dict(sight=(0, -1.0, 15.5), eye=14, fov=0.85, cls='SMG')


WEAPONS = dict(VEX3=vex3, KORA=kora, BASTION=bastion, DUET=duet, KESTREL=kestrel, ORMEAU=ormeau,
               CARREAU=carreau, FLAMBERGE=flamberge, MOUCHE=mouche, VAPEUR=vapeur)


def main():
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    out = os.path.abspath(argv[0] if argv else 'Saved/RixeWeapons')
    ids = argv[1:] or list(WEAPONS)
    os.makedirs(out, exist_ok=True)
    mp = os.path.join(out, 'meta.json')
    meta = json.load(open(mp)) if os.path.exists(mp) else {}
    for gid in ids:
        reset()
        g = Gun(gid)
        info = WEAPONS[gid](g)
        meta[gid] = g.finish(out, {k: (list(v) if isinstance(v, tuple) else v) for k, v in info.items()})
        print('RIXE_WPN', gid, meta[gid]['tris'], meta[gid]['bounds_min'], meta[gid]['bounds_max'])
    json.dump(meta, open(mp, 'w'), indent=1)


if __name__ == '__main__':
    main()
