"""RIXE - imports the railway hall of Lvl_RixeDepot: textures, materials and meshes.

Sources are produced from text by Tools/rixe_hall_textures.py and Tools/rixe_hall_models.py (run in Blender). Then, in
the full editor:
    UnrealEditor fps.uproject -ExecCmds="py <folder>/rixe_hall_import.py" -RenderOffscreen -nosplash RIXEHALL=<folder>
RIXEONLY=Engine,Crane limits the meshes (RIXEONLY=none: textures and materials only). Everything lands in
/Game/Rixe/Maps/Depot/Hall. The meshes have no collision on purpose: the boxes of Tools/rixe_mapgen.py stay the only
gameplay geometry, so the look can change without touching cover, navigation or sightlines.

One master material, M_HallSurface: UV0 is in metres, "Tile" is the size of the texture in metres, vertex colour is the
square root of the paint colour.
"""
import os

import unreal

DEST = "/Game/Rixe/Maps/Depot/Hall"
L = unreal.EditorAssetLibrary
M = unreal.MaterialEditingLibrary
SM = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
E = unreal
SCREEN = [1.0, 0.38, 0.14]
# URixeGraphicsSubsystem drives r.StaticMesh.MinLodQualityLevel from Shading.
# Fine silhouettes stay available at close range. Screen size can still simplify at distance.
DETAIL = (2, 2, 1, 0, 0)

# name -> texture set, metres per repeat, scalar parameters
SURFACES = {
    "Brick": ("Brick", 2.0, {"NormalStrength": 1.2, "Grime": 0.5}),
    "Stone": ("Stone", 2.0, {"Grime": 0.45}),
    "Slabs": ("Slabs", 4.0, {"Wet": 1.0, "Damp": 0.65, "WaterLevel": 0.61, "Macro": 0.46, "NormalStrength": 0.74}),
    "Wood": ("Wood", 1.5, {"Macro": 0.3}),
    "Metal": ("Metal", 2.0, {"Chips": 1.0, "Macro": 0.25, "Roughness": 0.78, "Metallic": 0.26, "NormalStrength": 0.62}),
    "Glass": ("Glass", 2.0, {"Macro": 0.1, "Roughness": 0.5, "Emissive": 0.55}),
    "Lamp": ("Glass", 2.0, {"Macro": 0.0, "Emissive": 9.0}),
}
EMISSIVE_TINT = {"Glass": (0.62, 0.78, 0.95, 1), "Lamp": (1.0, 0.62, 0.28, 1)}


def log(msg):
    unreal.log_warning("RIXE hall: " + msg)


def import_file(path, name, options=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = path, DEST, name
    t.automated, t.replace_existing, t.save = True, True, False
    if options:
        t.options = options
    TOOLS.import_asset_tasks([t])
    return L.load_asset("%s/%s" % (DEST, name))


def textures(folder):
    for f in sorted(os.listdir(folder)):
        if not (f.startswith("T_Hall_") and f.endswith(".png")):
            continue
        name = f[:-4]
        tex = import_file(os.path.join(folder, f), name)
        colour, bump = name.endswith("_C"), name.endswith("_N")
        tex.set_editor_property("srgb", colour)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if bump else
                                unreal.TextureCompressionSettings.TC_DEFAULT if colour else unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if bump else unreal.TextureGroup.TEXTUREGROUP_WORLD)
        L.save_loaded_asset(tex, False)
        log("texture " + name)


class Graph:
    """A few helpers to write a material graph as text."""

    def __init__(self, name):
        path = "%s/%s" % (DEST, name)
        self.mat = L.load_asset(path) if L.does_asset_exist(path) else TOOLS.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
        M.delete_all_material_expressions(self.mat)

    def node(self, cls, **props):
        n = M.create_material_expression(self.mat, getattr(E, "MaterialExpression" + cls), 0, 0)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def wire(self, a, b, pin=""):
        a, out = a if isinstance(a, tuple) else (a, "")
        if not M.connect_material_expressions(a, out, b, pin):
            raise RuntimeError("no pin %r -> %r on %s" % (out, pin, b.get_name()))

    def val(self, v):
        return self.node("Constant", r=float(v)) if isinstance(v, (int, float)) else v

    def op(self, cls, **pins):
        n = self.node(cls)
        for pin, v in pins.items():
            self.wire(self.val(v), n, "" if pin == "x" else pin)
        return n

    def mul(self, a, b): return self.op("Multiply", A=a, B=b)
    def add(self, a, b): return self.op("Add", A=a, B=b)
    def sub(self, a, b): return self.op("Subtract", A=a, B=b)
    def div(self, a, b): return self.op("Divide", A=a, B=b)
    def lerp(self, a, b, t): return self.op("LinearInterpolate", A=a, B=b, Alpha=t)
    def sat(self, a): return self.op("Saturate", x=a)

    def mask(self, a, ch):
        n = self.node("ComponentMask", r="r" in ch, g="g" in ch, b="b" in ch, a=False)
        self.wire(a, n)
        return n

    def scalar(self, name, v): return self.node("ScalarParameter", parameter_name=name, default_value=v)
    def colour(self, name, v): return self.node("VectorParameter", parameter_name=name, default_value=E.LinearColor(*v))

    def tex(self, name, uv, kind, param=None):
        kinds = {"C": E.MaterialSamplerType.SAMPLERTYPE_COLOR, "N": E.MaterialSamplerType.SAMPLERTYPE_NORMAL, "M": E.MaterialSamplerType.SAMPLERTYPE_MASKS}
        props = {"texture": L.load_asset("%s/%s" % (DEST, name)), "sampler_type": kinds[kind],
                 "sampler_source": E.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS}
        n = self.node("TextureSampleParameter2D", parameter_name=param, **props) if param else self.node("TextureSample", **props)
        self.wire(uv, n, "UVs")
        return n

    def out(self, a, prop):
        a, o = a if isinstance(a, tuple) else (a, "")
        if not M.connect_material_property(a, o, getattr(E.MaterialProperty, "MP_" + prop)):
            raise RuntimeError("no output " + prop)

    def done(self):
        M.layout_material_expressions(self.mat)
        M.recompile_material(self.mat)
        L.save_loaded_asset(self.mat, False)
        return self.mat


def surface():
    g = Graph("M_HallSurface")
    uv = g.div(g.node("TextureCoordinate"), g.scalar("Tile", 2.0))
    c, n, m = g.tex("T_Hall_Brick_C", uv, "C", "Colour"), g.tex("T_Hall_Brick_N", uv, "N", "Normal"), g.tex("T_Hall_Brick_M", uv, "M", "Mask")

    # two broad noises over the world, so that repeats and neighbouring copies do not look alike
    pos = g.node("WorldPosition")
    x, y, z = (g.mask(pos, k) for k in "rgb")
    flat = g.op("AppendVector", A=g.add(x, g.mul(z, 0.6)), B=g.add(y, g.mul(z, 0.8)))
    macro = g.tex("T_Hall_Macro", g.div(flat, 1150.0), "M")

    paint = g.node("VertexColor")
    base = g.mul(g.mul(c, g.mul(paint, paint)), g.colour("Tint", (1, 1, 1, 1)))
    base = g.mul(base, g.lerp(1.0, g.add(g.mul((macro, "R"), 1.1), 0.45), g.scalar("Macro", 0.4)))
    # splashes and dust at the foot of the walls
    foot = g.sat(g.sub(1.0, g.add(g.div(z, 130.0), g.mul((macro, "B"), 0.5))))
    base = g.mul(base, g.sub(1.0, g.mul(foot, g.scalar("Grime", 0.0))))

    chips = g.mul((m, "B"), g.scalar("Chips", 0.0))
    base = g.lerp(base, g.mul(g.colour("Rust", (0.12, 0.06, 0.035, 1)), c), chips)

    # standing water in the low places of the floor
    low = g.add(g.mul((macro, "G"), 1.0), g.mul(g.sub(0.5, (m, "B")), 0.35))
    water = g.mul(g.sat(g.mul(g.sub(low, g.scalar("WaterLevel", 0.56)), 9.0)), g.scalar("Wet", 0.0))
    damp = g.mul(g.sat(g.mul(g.sub(low, 0.40), 4.0)), g.scalar("Damp", 0.0))
    base = g.mul(base, g.sub(1.0, g.mul(g.op("Max", A=water, B=damp), 0.5)))
    g.out(g.mul(base, g.lerp(0.55, 1.0, (m, "R"))), "BASE_COLOR")

    rough = g.mul((m, "G"), g.scalar("Roughness", 1.0))
    rough = g.lerp(rough, 0.85, chips)
    rough = g.lerp(g.mul(rough, g.sub(1.0, g.mul(damp, 0.45))), 0.05, water)
    g.out(g.sat(rough), "ROUGHNESS")
    g.out(g.scalar("Metallic", 0.0), "METALLIC")
    g.out((m, "R"), "AMBIENT_OCCLUSION")

    strength = g.mul(g.scalar("NormalStrength", 1.0), g.sub(1.0, g.mul(water, 0.96)))
    xy = g.mul(g.mask(n, "rg"), strength)
    g.out(g.op("AppendVector", A=xy, B=g.mask(n, "b")), "NORMAL")
    g.out(g.mul(g.mul(g.mul(c, paint), g.colour("EmissiveTint", (1, 1, 1, 1))), g.scalar("Emissive", 0.0)), "EMISSIVE_COLOR")
    g.mat.set_editor_property("used_with_instanced_static_meshes", True)
    return g.done()


def skylight():
    """Single translucent layer on the roof only. No refraction or scene colour copy."""
    g = Graph("M_HallGlazing")
    g.mat.set_editor_property("blend_mode", E.BlendMode.BLEND_TRANSLUCENT)
    g.mat.set_editor_property("shading_model", E.MaterialShadingModel.MSM_UNLIT)
    uv = g.mul(g.node("TextureCoordinate"), 0.5)
    dirt = g.tex("T_Hall_Glass_M", uv, "M")
    g.out(g.add(g.add(0.045, g.mul((dirt, "B"), 0.09)), g.mul(g.node("Fresnel"), 0.23)), "OPACITY")
    g.out(g.mul(g.node("VertexColor"), g.colour("Daylight", (0.32, 0.51, 0.71, 1))), "EMISSIVE_COLOR")
    return g.done()


def sky():
    """Sky dome: the physical sky of the level with painted clouds lit by its sun."""
    g = Graph("M_HallSky")
    g.mat.set_editor_property("shading_model", E.MaterialShadingModel.MSM_UNLIT)
    g.mat.set_editor_property("two_sided", True)
    g.mat.set_editor_property("is_sky", True)
    view = g.mul(g.node("CameraVectorWS"), -1.0)
    up = g.mask(view, "b")
    plane = g.div(g.mask(view, "rg"), g.add(g.op("Max", A=up, B=0.0), 0.22))
    clouds = g.tex("T_Hall_Sky", g.add(g.mul(plane, 0.34), 0.17), "M")
    cover = g.mul(g.sat(g.mul((clouds, "R"), g.scalar("Cover", 1.0))), g.sat(g.mul(up, 9.0)))
    sun = g.node("SkyAtmosphereLightIlluminance")
    air = g.node("SkyAtmosphereViewLuminance")
    lit = g.add(g.mul(sun, g.mul(g.add(g.mul((clouds, "G"), 0.85), 0.15), g.scalar("CloudLight", 0.22))), g.mul(air, 0.6))
    g.out(g.add(g.lerp(air, lit, cover), g.mul(g.node("SkyAtmosphereLightDiskLuminance"), g.sub(1.0, cover))), "EMISSIVE_COLOR")
    return g.done()


def instances(parent):
    for name, (tex, tile, values) in SURFACES.items():
        asset = "MI_Hall_" + name
        path = "%s/%s" % (DEST, asset)
        mi = L.load_asset(path) if L.does_asset_exist(path) else TOOLS.create_asset(asset, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        M.clear_all_material_instance_parameters(mi)
        M.set_material_instance_parent(mi, parent)
        for slot, kind in (("Colour", "C"), ("Normal", "N"), ("Mask", "M")):
            M.set_material_instance_texture_parameter_value(mi, slot, L.load_asset("%s/T_Hall_%s_%s" % (DEST, tex, kind)))
        for k, v in dict(values, Tile=tile).items():
            M.set_material_instance_scalar_parameter_value(mi, k, v)
        if name in EMISSIVE_TINT:
            M.set_material_instance_vector_parameter_value(mi, "EmissiveTint", unreal.LinearColor(*EMISSIVE_TINT[name]))
        M.update_material_instance(mi)
        L.save_loaded_asset(mi, False)


def mesh_options():
    o = unreal.FbxImportUI()
    o.import_mesh, o.import_as_skeletal, o.import_materials, o.import_textures, o.import_animations = True, False, False, False, False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    d = o.static_mesh_import_data
    d.combine_meshes, d.auto_generate_collision, d.generate_lightmap_u_vs, d.remove_degenerates = True, False, False, True
    d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    d.vertex_color_import_option = unreal.VertexColorImportOption.REPLACE
    return o


def mesh(name, folder):
    asset = "SM_Hall_" + name
    sm = import_file(os.path.join(folder, asset + "_LOD0.fbx"), asset, mesh_options())
    for lod in (1, 2):
        if SM.import_lod(sm, lod, os.path.join(folder, "%s_LOD%d.fbx" % (asset, lod))) != lod:
            raise RuntimeError("missing LOD%d of %s" % (lod, asset))
    for i, slot in enumerate(sm.static_materials):
        key = str(slot.material_slot_name).split("_")[-1]
        path = "M_HallGlazing" if key == "Skylight" else "MI_Hall_" + key
        material = L.load_asset(DEST + "/" + path)
        if not material:
            raise RuntimeError("unmapped slot %s in %s" % (key, name))
        sm.set_material(i, material)
    SM.remove_collisions(sm)
    SM.set_lod_screen_sizes(sm, SCREEN)
    q = unreal.PerQualityLevels
    levels = (q.LOW, q.MEDIUM, q.HIGH, q.EPIC, q.CINEMATIC)
    sm.set_min_lod_for_quality_levels(dict(zip(levels, DETAIL)), 0)
    L.save_loaded_asset(sm, False)
    b = sm.get_bounding_box()
    if name == "Engine" and abs(b.max.x - b.min.x - 608) > 10:
        raise RuntimeError("unexpected FBX size or orientation: %s" % b)
    log("mesh %-14s %s slots=%s box %s .. %s" % (name, [sm.get_num_triangles(i) for i in range(sm.get_num_lods())],
        [str(s.material_slot_name) for s in sm.static_materials], [round(v) for v in b.min.to_tuple()], [round(v) for v in b.max.to_tuple()]))


def main():
    cmd = unreal.SystemLibrary.get_command_line()
    folder = cmd.split("RIXEHALL=")[1].split()[0].strip('"')
    only = cmd.split("RIXEONLY=")[1].split()[0].split(",") if "RIXEONLY=" in cmd else None
    if not only or "none" in only:
        textures(folder)
    instances(surface())
    sky()
    skylight()
    for f in sorted(os.listdir(folder)):
        if f.startswith("SM_Hall_") and f.endswith("_LOD0.fbx") and (not only or f[8:-9] in only):
            mesh(f[8:-9], folder)


try:
    main()
    log("import finished")
except Exception as e:  # noqa: BLE001 - report and stop
    unreal.log_error("RIXE hall: import failed: %s" % e)
