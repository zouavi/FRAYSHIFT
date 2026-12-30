import hashlib
import json
from pathlib import Path
import tempfile
import unittest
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
if __name__=="__main__":unittest.main(verbosity=2)
