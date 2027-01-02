import hashlib
import json
from pathlib import Path
import tempfile
import unittest
import zipfile
from types import SimpleNamespace
from unittest.mock import patch
import private_rust_tools as m

def pin(x):return hashlib.sha256(x).hexdigest()

class BundleChecks(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.closure = patch.object(m, "required_closure", side_effect=lambda repo, tool: {"pkg@1.0"} if tool == "RixeIntegrity" else set())
        self.closure.start()
        self.root=Path(self.temp.name)
    def tearDown(self):
        self.closure.stop()
        self.temp.cleanup()
    def test_hash_refuses_wrong_pin(self):
        p=self.root/"file";p.write_bytes(b"content")
        with self.assertRaises(ValueError):m.validate_pin(p,"0"*64)
        m.validate_pin(p,pin(b"content"))
    def test_path_escape_refused(self):
        for x in ("../outside", "/absolute", "C:/outside", "abc/../../outside", "abc\\escape"):
            with self.assertRaises(ValueError):m.under(self.root,x)
        self.assertEqual(m.under(self.root,"pkg/LICENSE"),self.root/"pkg/LICENSE")
    def test_output_inside_repo_refused_before_build(self):
        with self.assertRaises(ValueError):
            m.build(SimpleNamespace(repo=self.root,notices=self.root,output=self.root/"out"))
    def test_source_mismatch_refused(self):
        with patch.object(m,"git",return_value=b"other\n"):
            with self.assertRaises(ValueError):m.require_clean_source(self.root,"wanted","wanted")
    def test_dirty_source_refused(self):
        with patch.object(m,"git",side_effect=[b"wanted\n",b"M changed\n"]):
            with self.assertRaises(ValueError):m.require_clean_source(self.root,"wanted","wanted")
    def test_changed_rust_source_refused(self):
        with patch.object(m,"git",side_effect=[b"wanted\n",b"",b"Tools/RixeIntegrity/src/lib.rs\n"]):
            with self.assertRaises(ValueError):m.require_clean_source(self.root,"wanted","old")
    def inventory(self):
        notices=self.root/"notices";notices.mkdir()
        (notices/"pkg-1.0").mkdir()
        (notices/"pkg-1.0/LICENSE").write_bytes(b"license")
        (notices/m.STD_NOTICE).write_bytes(b"stdlib")
        for tool in m.TOOLS:
            c=self.root/"Tools"/tool;c.mkdir(parents=True)
            (c/"Cargo.lock").write_text('[[package]]\nname="pkg"\nversion="1.0"\nchecksum="abc"\n' if tool=="RixeIntegrity" else '[[package]]\nname="net"\nversion="1.0"\n',encoding="utf-8")
        inv={"source_commit":"base","tools":{"RixeIntegrity":["pkg@1.0"],"RixeNetCheck":[]},"packages":[{"name":"pkg","version":"1.0","cargo_lock_checksum":"abc","tools":["RixeIntegrity"],"notice_files":[{"path":"LICENSE","bytes":7,"sha256":pin(b"license")}]}]}
        (notices/"inventory.json").write_text(json.dumps(inv))
        return notices,inv
    def test_valid_inventory(self):
        p,_=self.inventory()
        pkgs,_=m.validated_inventory(self.root,p,pin(b"stdlib"))
        self.assertEqual(len(pkgs),1)
    def test_wrong_lock_checksum_refused(self):
        p,inv=self.inventory();inv["packages"][0]["cargo_lock_checksum"]="wrong"
        (p/"inventory.json").write_text(json.dumps(inv))
        with self.assertRaises(ValueError):m.validated_inventory(self.root,p,pin(b"stdlib"))
    def test_changed_notice_refused(self):
        p,_=self.inventory();(p/"pkg-1.0/LICENSE").write_bytes(b"altered")
        with self.assertRaises(ValueError):m.validated_inventory(self.root,p,pin(b"stdlib"))
    def test_incomplete_index_refused(self):
        p,inv=self.inventory();inv["tools"]["RixeIntegrity"].append("missing@1.0")
        (p/"inventory.json").write_text(json.dumps(inv))
        with self.assertRaises(ValueError):m.validated_inventory(self.root,p,pin(b"stdlib"))
    def bundle_inputs(self, integrity=b"MZ integrity", netcheck=b"MZ netcheck"):
        repo=self.root/"repo";repo.mkdir()
        notices=self.root/"fixture-notices";notices.mkdir()
        (notices/m.STD_NOTICE).write_bytes(b"stdlib")
        index={}
        for tool,exe in zip(m.TOOLS,m.FILES):
            name=f"NOTICES-{exe.removesuffix('.exe')}.txt"
            data=exe.encode()
            (notices/name).write_bytes(data)
            index[tool]={"path":name,"sha256":pin(data),"bytes":len(data)}
        (notices/"inventory.json").write_text(json.dumps({"readable_notices":index}))
        files=[]
        for name,data in (("i.exe",integrity),("n.exe",netcheck)):
            path=self.root/name;path.write_bytes(data);files.append((path,pin(data)))
        args=SimpleNamespace(repo=repo,notices=notices,output=self.root/"out",source_commit="a"*40,
            tested_commit="a"*40,stdlib_sha256=pin(b"stdlib"),integrity=files[0][0],integrity_sha256=files[0][1],
            netcheck=files[1][0],netcheck_sha256=files[1][1])
        return args

    def build_synthetic(self,args):
        # Real bundle entry point and ZIP writes, but no real programme or Cargo is started.
        def run(exe,*argv):
            if argv[0]=="manifest":Path(argv[-1]).write_text("{}",encoding="ascii")
        with patch.object(m,"require_clean_source"),patch.object(m,"git",return_value=b"text"), \
             patch.object(m,"validated_inventory",return_value=([],"fixture")),patch.object(m,"run",run):
            return m.build(args)

    def test_pinned_user_path_refused_before_any_bundle_output(self):
        for form,payload in enumerate((b"MZ C:\\Users\\SyntheticName\\x",b"MZ\x00"+"c:/users/SyntheticName/x".encode("utf-16-le"),
                        b"MZ\x00x"+"C:\\\\Users\\\\SyntheticName".encode("utf-16-le"))):
            for name in ("integrity","netcheck"):
                with self.subTest(form=form,tool=name),tempfile.TemporaryDirectory() as isolated:
                    old=self.root;self.root=Path(isolated)
                    try:
                        args=self.bundle_inputs(**{name:payload})
                        with self.assertRaisesRegex(ValueError,"Windows user path") as error:
                            self.build_synthetic(args)
                        self.assertNotIn("SyntheticName",str(error.exception))
                        self.assertNotIn(getattr(args,name).name,str(error.exception))
                        self.assertFalse(args.output.exists())
                    finally:
                        self.root=old

    def test_remapped_synthetic_tools_bundle_with_required_readable_notices(self):
        args=self.bundle_inputs(b"MZ /home/.cargo/registry",b"MZ /rustc/abc/library/std")
        self.build_synthetic(args)
        with zipfile.ZipFile(args.output/"FRAYSHIFT-tools-private-win64.zip") as z:
            self.assertEqual(z.read(m.FILES[0]),b"MZ /home/.cargo/registry")
            self.assertIn("Notices/"+m.STD_NOTICE,z.namelist())
            for exe in m.FILES:
                self.assertEqual(z.read(f"Notices/NOTICES-{exe.removesuffix('.exe')}.txt"),exe.encode())
            self.assertIn("Visual C++",z.read("READ-ME-FIRST.txt").decode())

    def test_missing_readable_notice_blocks_before_output(self):
        args=self.bundle_inputs()
        (args.notices/"NOTICES-rixe-netcheck.txt").unlink()
        with self.assertRaises(ValueError):
            self.build_synthetic(args)
        self.assertFalse(args.output.exists())

    def test_changed_readable_notice_blocks_before_output(self):
        args=self.bundle_inputs()
        (args.notices/"NOTICES-rixe-netcheck.txt").write_bytes(b"changed")
        with self.assertRaises(ValueError):
            self.build_synthetic(args)
        self.assertFalse(args.output.exists())

    def test_missing_readable_index_blocks_before_output(self):
        args=self.bundle_inputs()
        (args.notices/"inventory.json").write_text("{}")
        with self.assertRaises(ValueError):
            self.build_synthetic(args)
        self.assertFalse(args.output.exists())
if __name__=="__main__":unittest.main(verbosity=2)
