"""RIXE - import of the Blender series-1 weapon meshes (Tools/rixe_blender_weapons.py) into Unreal.

    UnrealEditor-Cmd fps.uproject -run=pythonscript -script="<this file> <dir with SM_Wpn_*.fbx>" -unattended -nosplash

Creates /Game/Rixe/Weapons/Meshes/Series1/SM_Wpn_<ID> (static meshes, FBX sockets kept), assigns the existing
weapon materials to the Body / Detail / Accent / Glass slots (the skin system swaps Body and Accent like for
SM_Wpn_AR), adds a simple box collision, and logs bounds, triangle count and sockets for each mesh.
"""
import glob
import os
import sys

import unreal

DEST = "/Game/Rixe/Weapons/Meshes/Series1"
REF = "/Game/Rixe/Weapons/Meshes/SM_Wpn_AR.SM_Wpn_AR"
GLASS = "/Game/Rixe/Weapons/Materials/MI_Wpn_Glass.MI_Wpn_Glass"


def log(msg):
    unreal.log_warning("RIXE_IMPORT " + msg)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    src = args[0] if args else ""
    files = sorted(glob.glob(os.path.join(src, "SM_Wpn_*.fbx")))
    log("files=%d from %s" % (len(files), src))
    ref = unreal.EditorAssetLibrary.load_asset(REF)
    ref_mats = {str(m.material_slot_name): m.material_interface for m in ref.static_materials}
    ref_mats["GlassMat"] = unreal.EditorAssetLibrary.load_asset(GLASS)
    log("reference slots " + ", ".join("%s=%s" % (k, v.get_path_name() if v else None) for k, v in ref_mats.items()))

    tasks = []
    for f in files:
        t = unreal.AssetImportTask()
        t.filename = f
        t.destination_path = DEST
        t.destination_name = os.path.splitext(os.path.basename(f))[0]
        t.automated = True
        t.replace_existing = True
        t.save = False
        opt = unreal.FbxImportUI()
        opt.import_mesh = True
        opt.import_as_skeletal = False
        opt.import_materials = False
        opt.import_textures = False
        opt.import_animations = False
        opt.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
        sm = opt.static_mesh_import_data
        sm.combine_meshes = True
        sm.auto_generate_collision = False
        sm.generate_lightmap_u_vs = True
        sm.remove_degenerates = True
        sm.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
        sm.import_uniform_scale = 1.0
        t.options = opt
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

    lib = unreal.EditorStaticMeshLibrary  # the editor subsystem is not available in -run=pythonscript
    for t in tasks:
        path = "%s/%s" % (DEST, t.destination_name)
        mesh = unreal.EditorAssetLibrary.load_asset(path)
        if not mesh:
            log("FAILED %s" % path)
            continue
        mats = mesh.static_materials
        for i, m in enumerate(mats):
            name = str(m.material_slot_name)
            key = next((k for k in ref_mats if k.lower() == name.lower()), None)
            if key:
                mesh.set_material(i, ref_mats[key])
        lib.remove_collisions(mesh)
        shape = getattr(unreal, "ScriptingCollisionShapeType", None) or unreal.ScriptingCollisionShapeType_Deprecated
        lib.add_simple_collisions(mesh, shape.BOX)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, only_if_is_dirty=False)
        b = mesh.get_bounding_box()
        sockets = ["%s@(%.1f,%.1f,%.1f)" % (s.socket_name, s.relative_location.x, s.relative_location.y, s.relative_location.z)
                   for s in (mesh.find_socket(n) for n in ("Muzzle", "Sight", "Under")) if s]
        log("OK %s tris=%d min=(%.1f,%.1f,%.1f) max=(%.1f,%.1f,%.1f) slots=[%s] sockets=[%s]" % (
            path, mesh.get_num_triangles(0),
            b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z,
            ", ".join("%s=%s" % (m.material_slot_name, m.material_interface.get_name() if m.material_interface else None)
                      for m in mesh.static_materials),
            ", ".join(sockets)))


main()
