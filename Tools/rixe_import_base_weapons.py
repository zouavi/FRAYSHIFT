"""RIXE - puts the models of Tools/rixe_base_weapons.py into the existing weapon assets.

    UnrealEditor-Cmd fps.uproject -ExecutePythonScript="<this file>" -unattended -nullrhi RIXEWPN=<folder without spaces>

Not -run=pythonscript: the static mesh subsystem that imports the further models does not exist there.

To update only the six alternate finishes without FBX files or a mesh import:
    UnrealEditor-Cmd fps.uproject -run=pythonscript -script="<this file>" -unattended -nullrhi -RixeFinishesOnly

The folder holds SM_<id>_LOD0..4.fbx and T_RixeWeaponGrain.png (Tools/art/bake_weapon_grain.py). Asset paths, slot
names and slot order do not change, so Blueprints, skins and attachments keep working. Each mesh gets five models, one
per graphics level: LOD0 Ultra, LOD1 High and Very high, LOD2 Balanced, LOD3 Performance, LOD4 Ultra performance
(r.StaticMesh.MinLodQualityLevel, set by URixeGraphicsSubsystem). It also builds M_RixeWeapon, with the parameter
names of M_RixeSurface, and makes it the parent of the weapon skins.
"""
import os

import unreal

MESHES = "/Game/Rixe/Weapons/Meshes"
MATS = "/Game/Rixe/Weapons/Materials"
SERIES = {"BASTION", "CARREAU", "DUET", "FLAMBERGE", "KESTREL", "KORA", "MOUCHE", "ORMEAU", "VAPEUR", "VEX3"}
# Share of the screen height under which a further player's weapon uses the next model.
SCREEN = [1.0, 0.42, 0.24, 0.12, 0.05]
L = unreal.EditorAssetLibrary
M = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log_warning("RIXE_BASE " + msg)


# Body only. Keep the standard finish and the shared luminous accents unchanged.
# Wear exposes the underlying metal on bevels. Grain controls normal and roughness variation.
FINISHES = {
    "MI_Skin1_Body": (0.12, 0.38),  # satin black
    "MI_Skin2_Body": (0.24, 0.55),  # violet
    "MI_Skin3_Body": (0.18, 0.68),  # pale ceramic
    "MI_Skin4_Body": (0.58, 1.00),  # weathered green
    "MI_Skin5_Body": (0.08, 0.22),  # polished gold
    "MI_Skin6_Body": (0.10, 0.30),  # purple metal
}


def apply_finish(mi):
    name = mi.get_name()
    parameters = dict(zip(("Wear", "Grain"), FINISHES[name]))
    for key, value in parameters.items():
        # UE 5.8 returns false even on success. Verify the values below.
        M.set_material_instance_scalar_parameter_value(mi, key, value)
    M.update_material_instance(mi)
    for key, value in parameters.items():
        if abs(M.get_material_instance_scalar_parameter_value(mi, key) - value) > 1e-5:
            raise RuntimeError("Unexpected %s on %s" % (key, name))


def update_finishes():
    parent = L.load_asset(MATS + "/M_RixeWeapon")
    instances = [L.load_asset(MATS + "/" + name) for name in FINISHES]
    if not parent or any(not mi or mi.get_editor_property("parent") != parent for mi in instances):
        raise RuntimeError("Expected six existing M_RixeWeapon skins")
    for mi in instances:
        apply_finish(mi)
        if not L.save_loaded_asset(mi, False):
            raise RuntimeError("Cannot save " + mi.get_name())
        log("FINISH " + mi.get_name())


def import_file(path, folder, name, options=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = path, folder, name
    t.automated, t.replace_existing, t.save = True, True, False
    if options:
        t.options = options
    TOOLS.import_asset_tasks([t])
    return L.load_asset("%s/%s" % (folder, name))


def mesh_options():
    o = unreal.FbxImportUI()
    o.import_mesh, o.import_as_skeletal, o.import_materials, o.import_textures, o.import_animations = True, False, False, False, False
    o.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    d = o.static_mesh_import_data
    d.combine_meshes = True
    d.auto_generate_collision = False
    d.generate_lightmap_u_vs = False
    d.remove_degenerates = True
    d.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
    d.vertex_color_import_option = unreal.VertexColorImportOption.REPLACE
    return o


def build_material(folder):
    """Weapon finish: worn bevels, baked occlusion, fine grain. Parameters as in M_RixeSurface, plus Wear and Grain."""
    grain = import_file(os.path.join(folder, "T_RixeWeaponGrain.png"), MATS, "T_RixeWeaponGrain")
    grain.set_editor_property("srgb", False)
    grain.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    L.save_loaded_asset(grain, False)

    path = MATS + "/M_RixeWeapon"
    mat = L.load_asset(path) if L.does_asset_exist(path) else TOOLS.create_asset("M_RixeWeapon", MATS, unreal.Material, unreal.MaterialFactoryNew())
    M.delete_all_material_expressions(mat)
    E = unreal

    def node(cls, x, y, **props):
        n = M.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def wire(a, b, pin="", out=""):
        if not M.connect_material_expressions(a, out, b, pin):
            raise RuntimeError("no pin %r -> %r on %s" % (out, pin, b.get_name()))
        return b

    def op(cls, a, b, x, y, oa="", ob=""):
        n = node(cls, x, y)
        wire(a, n, "A", oa)
        wire(b, n, "B", ob)
        return n

    def num(v, x, y):
        return node(E.MaterialExpressionConstant, x, y, r=v)

    def scalar(name, v, x, y):
        return node(E.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v)

    def colour(name, v, x, y):
        return node(E.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=E.LinearColor(*v))

    def mix(a, b, t, x, y):
        n = node(E.MaterialExpressionLinearInterpolate, x, y)
        wire(a, n, "A")
        wire(b, n, "B")
        wire(t, n, "Alpha")
        return n

    mul, add, sub = E.MaterialExpressionMultiply, E.MaterialExpressionAdd, E.MaterialExpressionSubtract
    vc = node(E.MaterialExpressionVertexColor, -1700, 0)

    def sample(tiling, y):
        uv = node(E.MaterialExpressionTextureCoordinate, -1900, y, u_tiling=tiling, v_tiling=tiling)
        s = node(E.MaterialExpressionTextureSample, -1650, y, texture=grain, sampler_type=E.MaterialSamplerType.SAMPLERTYPE_MASKS)
        return wire(uv, s, "UVs")
    fine, broad = sample(3.0, 500), sample(0.43, 800)

    # edge wear, broken up by the broad clouds
    edge = node(E.MaterialExpressionOneMinus, -1450, 0)
    wire(vc, edge, "", "R")
    patch = op(add, op(mul, broad, num(1.6, -1450, 900), -1300, 800, "B"), num(-0.1, -1300, 950), -1150, 800)
    wear = node(E.MaterialExpressionSaturate, -800, 100)
    wire(op(mul, op(mul, edge, scalar("Wear", 0.45, -1450, 120), -1250, 0), patch, -1000, 100), wear)

    base = colour("BaseColor", (0.035, 0.04, 0.05, 1), -1250, -500)
    tone = op(add, op(mul, broad, num(0.24, -1300, -250), -1100, -300, "B"), num(0.88, -1100, -180), -950, -300)
    tinted = op(mul, base, tone, -800, -450)
    worn = mix(tinted, colour("WearColor", (0.30, 0.31, 0.33, 1), -1000, -600), wear, -550, -450)
    ao = node(E.MaterialExpressionLinearInterpolate, -550, -250)
    wire(num(0.4, -750, -260), ao, "A")
    wire(num(1.0, -750, -200), ao, "B")
    wire(vc, ao, "Alpha", "G")
    M.connect_material_property(op(mul, worn, ao, -300, -400), "", E.MaterialProperty.MP_BASE_COLOR)
    M.connect_material_property(vc, "G", E.MaterialProperty.MP_AMBIENT_OCCLUSION)

    M.connect_material_property(mix(scalar("Metallic", 0.4, -600, -50), num(1.0, -600, 20), wear, -300, -50), "", E.MaterialProperty.MP_METALLIC)

    amount = scalar("Grain", 1.0, -1250, 400)
    vary = op(mul, op(mul, op(sub, fine, num(0.5, -1250, 620), -1100, 550, "B"), num(0.22, -1100, 650), -950, 550), amount, -800, 500)
    rough = op(add, scalar("Roughness", 0.45, -800, 350), vary, -600, 400)
    rough = op(sub, rough, op(mul, wear, num(0.12, -600, 250), -450, 250), -400, 400)
    sat = node(E.MaterialExpressionClamp, -250, 400, min_default=0.08, max_default=1.0)
    wire(rough, sat)
    M.connect_material_property(sat, "", E.MaterialProperty.MP_ROUGHNESS)

    # normal: the grain gets stronger with the detail level of the model (vertex blue)
    xy = node(E.MaterialExpressionAppendVector, -1350, 1100)
    wire(fine, xy, "A", "R")
    wire(fine, xy, "B", "G")
    centred = op(sub, op(mul, xy, num(2.0, -1350, 1200), -1200, 1100), num(1.0, -1200, 1200), -1050, 1100)
    level = op(mul, op(add, op(mul, vc, num(0.5, -1350, 1350), -1200, 1300, "B"), num(0.2, -1200, 1400), -1050, 1300), amount, -900, 1300)
    tangent = node(E.MaterialExpressionAppendVector, -600, 1100)
    wire(op(mul, centred, level, -750, 1100), tangent, "A")
    wire(num(1.0, -750, 1250), tangent, "B")
    M.connect_material_property(tangent, "", E.MaterialProperty.MP_NORMAL)

    glow = op(mul, colour("Emissive", (0, 0, 0, 1), -600, 650), scalar("EmissiveStrength", 0.0, -600, 850), -350, 700)
    M.connect_material_property(glow, "", E.MaterialProperty.MP_EMISSIVE_COLOR)
    M.layout_material_expressions(mat)
    M.recompile_material(mat)
    L.save_loaded_asset(mat, False)

    for path in L.list_assets(MATS):
        mi = L.load_asset(path)
        name = mi.get_name()
        if not isinstance(mi, unreal.MaterialInstanceConstant) or mi.get_editor_property("parent").get_name() not in ("M_RixeSurface", "M_RixeWeapon"):
            continue
        before = [M.get_material_instance_scalar_parameter_value(mi, p) for p in ("Metallic", "Roughness", "EmissiveStrength")]
        M.set_material_instance_parent(mi, mat)
        if name.endswith("_Accent"):
            M.set_material_instance_scalar_parameter_value(mi, "Wear", 0.0)
            M.set_material_instance_scalar_parameter_value(mi, "Grain", 0.0)
        elif name == "MI_Wpn_Detail":
            M.set_material_instance_scalar_parameter_value(mi, "Wear", 0.7)
            M.set_material_instance_scalar_parameter_value(mi, "Grain", 0.55)
        if name in FINISHES:
            apply_finish(mi)
        else:
            M.update_material_instance(mi)
        after = [M.get_material_instance_scalar_parameter_value(mi, p) for p in ("Metallic", "Roughness", "EmissiveStrength")]
        L.save_loaded_asset(mi, False)
        log("MATERIAL %s %s %s" % (name, "kept" if before == after else "CHANGED", after))


def field_finish():
    """Muted enamel and graphite on the standard skin. Leave unlocked palettes intact."""
    for name, colour, metal, rough, wear, grain in [
        ("MI_Skin0_Body", (0.079, 0.091, 0.077), .56, .42, .62, .83),
        ("MI_Wpn_Detail", (.033, .037, .042), .78, .35, .68, .68),
        ("MI_Skin0_Accent", (.165, .143, .095), .73, .4, .38, .44),
    ]:
        mi = L.load_asset(MATS + "/" + name)
        M.set_material_instance_vector_parameter_value(mi, "BaseColor", unreal.LinearColor(*colour, 1.0))
        for key, value in (("Metallic", metal), ("Roughness", rough), ("Wear", wear), ("Grain", grain)):
            M.set_material_instance_scalar_parameter_value(mi, key, value)
        if name.endswith("_Accent"):
            M.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", 0.0)
        M.update_material_instance(mi)
        L.save_loaded_asset(mi, False)


def import_mesh(gid, folder):
    SM = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    name = "SM_" + gid
    where = MESHES + ("/Series1" if gid.replace("Wpn_", "") in SERIES else "")
    old = L.load_asset("%s/%s" % (where, name))
    if not old:
        log("MISSING ASSET %s" % name)
        return
    slots = [str(s.material_slot_name) for s in old.static_materials]
    anchors = [key for key in ("Muzzle", "Sight", "Under") if old.find_socket(key)]
    mesh = import_file(os.path.join(folder, name + "_LOD0.fbx"), where, name, mesh_options())
    for lod in range(1, 5):
        if SM.import_lod(mesh, lod, os.path.join(folder, "%s_LOD%d.fbx" % (name, lod))) != lod:
            log("FAILED LOD%d of %s" % (lod, name))
    finish = {"AccentMat": "MI_Skin0_Accent", "BodyMat": "MI_Skin0_Body", "DetailMat": "MI_Wpn_Detail", "GlassMat": "MI_Wpn_Glass"}
    for i, slot in enumerate(mesh.static_materials):
        key = str(slot.material_slot_name)
        mesh.set_material(i, L.load_asset("%s/%s" % (MATS, finish[key])))
    SM.remove_collisions(mesh)
    SM.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.BOX)
    if not SM.set_lod_screen_sizes(mesh, SCREEN):
        log("FAILED screen sizes of %s" % name)
    q = unreal.PerQualityLevels
    mesh.set_min_lod_for_quality_levels({q.LOW: 4, q.MEDIUM: 3, q.HIGH: 2, q.EPIC: 1, q.CINEMATIC: 0}, 1)
    if slots != [str(s.material_slot_name) for s in mesh.static_materials] or any(not mesh.find_socket(k) for k in anchors):
        raise RuntimeError("Slot or socket regression: " + name)
    if mesh.get_num_lods() != 5 or not SM.has_vertex_colors(mesh):
        raise RuntimeError("Incomplete models: " + name)
    L.save_loaded_asset(mesh, False)
    n = mesh.get_num_lods()
    log("OK %s lods=%d tris=%s slots=%s sections=%s colours=%s sockets=%s" % (
        name, n, [mesh.get_num_triangles(i) for i in range(n)], [str(s.material_slot_name) for s in mesh.static_materials],
        [[SM.get_lod_material_slot(mesh, i, k) for k in range(mesh.get_num_sections(i))] for i in range(n)],
        SM.has_vertex_colors(mesh), [k for k in ("Muzzle", "Sight", "Under") if mesh.find_socket(k)]))


def main():
    cmd = unreal.SystemLibrary.get_command_line()
    if "-RixeFinishesOnly" in cmd.split():
        update_finishes()
        return
    folder = cmd.split("RIXEWPN=")[1].split()[0].strip('"')
    only = cmd.split("RIXEONLY=")[1].split()[0].split(",") if "RIXEONLY=" in cmd else None
    if "-RixeKeepMaster" not in cmd:
        build_material(folder)
    field_finish()
    for f in sorted(os.listdir(folder)):
        if f.startswith("SM_") and f.endswith("_LOD0.fbx"):
            gid = f[3:-9]
            if not only or gid in only:
                import_mesh(gid, folder)


main()
