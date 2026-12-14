"""Reimport the Series 1 body colour without changing UE asset references."""
from pathlib import Path
import sys
import unreal

directory = "/Game/Rixe/Materials"
asset_name = "T_FrayBrushed"
source = Path(sys.argv[1]).resolve()
if not source.is_file():
    raise FileNotFoundError(source)

task = unreal.AssetImportTask()
task.filename = str(source)
task.destination_path = directory
task.destination_name = asset_name
task.automated = True
task.replace_existing = True
task.replace_existing_settings = False
task.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
texture = unreal.load_asset(f"{directory}/{asset_name}")
if not task.imported_object_paths or texture is None:
    raise RuntimeError("The Series 1 texture did not import.")
if (texture.blueprint_get_size_x(), texture.blueprint_get_size_y()) != (256, 256):
    raise RuntimeError("The reimport did not update the texture dimensions.")
unreal.log("FRAYSHIFT_SERIES_SURFACE_IMPORTED")

