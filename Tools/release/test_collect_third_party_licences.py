"""Portable regression tests: python -m unittest discover -s Tools/release -p test_collect_third_party_licences.py"""
import contextlib
import io
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

import collect_third_party_licences as collect

LINKER = '''/LIBPATH:"C:/VS/lib/x64"
"kernel32.lib"
"D:/repo/Intermediate/Build/Win64/x64/fps/Shipping/fps/fps.cpp.obj"
"../Intermediate/Build/Win64/x64/UnrealGame/Inc/Core.lib"
"ThirdParty/zlib/1.3/lib/zlibstatic.lib"
"../Plugins/Runtime/Codec/ThirdParty/codec.lib"
"D:/UE_5.8/Engine/Source/ThirdParty/Ogg/libogg.lib"
'''
COMPONENTS = {"components": [
    {"name": "zlib 1.3", "libs": ["Source/ThirdParty/zlib/*"], "texts": ["Licenses/zlib*.txt"]},
    {"name": "Codec", "libs": ["Plugins/Runtime/Codec/*"], "statement": "Based on Codec.",
     "texts": [{"file": "codec.h", "from": "Copyright", "to": "LIABLE"}]},
    {"name": "Ogg", "libs": ["Source/ThirdParty/Ogg/*"], "terms": "BSD"},
    {"name": "Launcher", "files": ["fps.exe"], "terms": "Epic"},
    {"name": "Shader snippets", "embedded": True, "terms": "MIT"},
    {"name": "Not in this game", "libs": ["Source/ThirdParty/Other/*"], "texts": ["absent.txt"]}]}


class CollectTest(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.write("engine/Licenses/zlib_1.3.txt", "Licence of zlib \u00e9".encode("utf-16"))
        self.write("engine/codec.h", b"#pragma once\n// Copyright Codec \xa9\n// NOT LIABLE\nint code;\n")
        self.write("package/fps.exe", b"x")
        self.write("package/Engine/readme.txt", b"x")
        self.write("game.rsp", LINKER.encode())

    def write(self, name, data):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def run_tool(self):
        self.write("components.json", json.dumps(COMPONENTS).encode())
        errors = io.StringIO()
        with mock.patch.object(collect, "COMPONENTS", self.root / "components.json"), \
                contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(errors):
            code = collect.main(["--engine", str(self.root / "engine"), "--package", str(self.root / "package"),
                                 "--linker-file", str(self.root / "game.rsp"), "--out", str(self.root / "out")])
        return code, errors.getvalue()

    def test_only_third_party_libraries_are_read(self):
        self.assertEqual(collect.linked_libraries(LINKER),
                         {"Source/ThirdParty/zlib/1.3/lib/zlibstatic.lib", "Source/ThirdParty/Ogg/libogg.lib",
                          "Plugins/Runtime/Codec/ThirdParty/codec.lib"})

    def test_texts_of_the_parts_present(self):
        self.assertEqual(self.run_tool(), (0, ""))
        out = self.root / "out"
        self.assertEqual({p.name for p in out.iterdir()},
                         {"INDEX.txt", "zlib-1-3.txt", "codec.txt", "ogg.txt", "launcher.txt", "shader-snippets.txt"})
        self.assertIn("Licence of zlib \u00e9", (out / "zlib-1-3.txt").read_text(encoding="utf-8"))
        codec = (out / "codec.txt").read_text(encoding="utf-8")
        self.assertIn("Based on Codec.", codec)
        self.assertIn("Copyright Codec \u00a9", codec)
        self.assertNotIn("int code", codec)
        self.assertNotIn("Not in this game", (out / "INDEX.txt").read_text(encoding="utf-8"))

    def test_unknown_parts_stop(self):
        self.write("package/Engine/New.dll", b"x")
        self.write("game.rsp", (LINKER + '"ThirdParty/New/new.lib"\n').encode())
        code, errors = self.run_tool()
        self.assertEqual(code, 1)
        self.assertIn("Engine/New.dll, Source/ThirdParty/New/new.lib", errors)
        self.assertFalse((self.root / "out").exists())

    def test_missing_text_or_lines_stop(self):
        for name, data in (("engine/Licenses/zlib_1.3.txt", b" "), ("engine/codec.h", b"// Copyright only\n")):
            with self.subTest(name=name):
                self.setUp()
                self.write(name, data)
                self.assertEqual(self.run_tool()[0], 1)

    def test_developer_and_editor_modules_stop_a_shipping_program(self):
        self.write("engine/Source/Developer/Tool/Tool.Build.cs", b"x")
        self.write("engine/Source/Editor/Group/Panel/Panel.Build.cs", b"x")
        lines = {"Tool": "../Intermediate/Build/Win64/x64/UnrealGame/Shipping/Tool/Module.Tool.cpp.obj",
                 "Panel": "D:/UE_5.8/Engine/Intermediate/Build/Win64/x64/UnrealGame/Shipping/Panel/Panel.cpp.obj",
                 "Sharing": "../Plugins/Developer/Pack/Intermediate/Build/Win64/x64/UnrealGame/Shipping/Sharing/a.obj",
                 "Face": "../Plugins/Editor/Face/Intermediate/Build/Win64/x64/UnrealGame/Shipping/Face/a.obj"}
        for module, line in lines.items():
            with self.subTest(module=module):
                self.write("game.rsp", (LINKER + f'"{line}"\n').encode())
                code, errors = self.run_tool()
                self.assertEqual(code, 1)
                self.assertIn("Shipping program: " + module, errors)
                self.assertFalse((self.root / "out").exists())
        allowed = [line.replace("/Shipping/", "/Development/") for line in lines.values()]
        allowed.append("D:/repo/Intermediate/Build/Win64/x64/fps/Shipping/Tool/a.obj")  # the game's own module
        self.write("game.rsp", (LINKER + "".join(f'"{line}"\n' for line in allowed)).encode())
        self.assertEqual(self.run_tool(), (0, ""))

    def test_wrong_linker_file_stops(self):
        self.write("game.rsp", b"")
        self.assertEqual(self.run_tool()[0], 1)

    def test_gpu_notices(self):
        components = json.loads(collect.COMPONENTS.read_text(encoding="utf-8"))["components"]
        present, unknown = collect.select(components, {
            "Source/D:/repo/Plugins/XeSS/Source/XeSSSDK/lib/libxell.lib",
            "Source/D:/repo/Plugins/FSR/Source/fidelityfx-sdk/Kits/FidelityFX/signedbin/amd_fidelityfx_loader_dx12.lib",
        }, {"fps/Plugins/XeSS/Binaries/ThirdParty/Win64/libxess.dll",
            "fps/Plugins/FSR/Binaries/Win64/amd_fidelityfx_upscaler_dx12.dll"})
        self.assertEqual(unknown, [])
        providers = [c for c in present if "plugin_texts" in c]
        self.assertEqual(len(providers), 2)
        with mock.patch.object(collect, "COMPONENTS", self.root / "Tools/release/manifest.json"):
            for provider in providers:
                with self.assertRaises(ValueError):
                    collect.render(self.root, provider)
                for source in provider["plugin_texts"]:
                    self.write("Plugins/" + source, source.encode())
                page = collect.render(self.root, provider)
                for source in provider["plugin_texts"]:
                    self.assertIn(source, page)

    def test_shipped_component_list(self):
        components = json.loads(collect.COMPONENTS.read_text(encoding="utf-8"))["components"]
        names = [c["name"] for c in components]
        self.assertEqual(len(names), len(set(names)))
        for component in components:
            with self.subTest(name=component["name"]):
                self.assertTrue(component.get("texts") or component.get("terms"))
                self.assertTrue(component.get("libs") or component.get("files") or component.get("embedded"))

    def test_shipped_list_keeps_the_audited_facts(self):
        components = {c["name"]: c for c in
                      json.loads(collect.COMPONENTS.read_text(encoding="utf-8"))["components"]}
        websockets = components["libwebsockets 3.0.0"]["statement"]
        self.assertIn("modified by Epic Games", websockets)  # LGPL 2.1: say it, and say where the changes are
        self.assertIn("https://github.com/EpicGames/ThirdParty/tree/master/libwebsockets-3.0", websockets)
        self.assertIn("https://gitlab.com/libeigen/eigen", components["Eigen"]["statement"])  # MPL 2.0: where the source is
        for name in ("Memory.h", "Macros.h", "SparseMatrix.h", "WaitingQueue.h"):  # and the changed files themselves
            with self.subTest(name=name):
                self.assertTrue(any(str(t).endswith("/" + name) for t in components["Eigen"]["texts"]))
        for name in ("Intel Open Image Denoise 2.3 model weights", "ufbx", "webgl-noise",
                     "Geometric Tools functions and FAAArrayQueue"):
            with self.subTest(name=name):
                self.assertTrue(components[name]["embedded"])
                self.assertTrue(components[name]["texts"])


if __name__ == "__main__":
    unittest.main()
