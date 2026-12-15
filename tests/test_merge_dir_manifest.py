"""Regression tests for content staging's byte-preserving manifest merger."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("merge_dir_manifest", ROOT / "tools/merge_dir_manifest.py")
merger = importlib.util.module_from_spec(spec)
spec.loader.exec_module(merger)


class MergeDirManifestTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.source = self.root / "disc" / "dir.manifest"
        self.source.parent.mkdir()
        self.destination = self.root / "staged" / "dir.manifest"
        self.source.write_bytes(b"art\\gui\\gui.gdb\nlevels.bnk\r\n\nnames\\\xe9.bnk")

    def run_merge(self):
        return merger.main(["merge_dir_manifest.py", str(self.source), str(self.destination)])

    def test_missing_destination_and_non_utf8_names(self):
        self.assertEqual(self.run_merge(), 0)
        self.assertEqual(self.destination.read_bytes(),
                         b"art\\gui\\gui.gdb\r\nlevels.bnk\r\nnames\\\xe9.bnk\r\n")

    def test_order_duplicates_and_idempotence(self):
        self.destination.parent.mkdir()
        self.destination.write_bytes(b"levels.bnk\r\nscripts\\recomp\\F5.lua\n"
                                     b"scripts\\recomp\\F5.lua\n  \n")
        self.assertEqual(self.run_merge(), 0)
        expected = (b"art\\gui\\gui.gdb\r\nlevels.bnk\r\nnames\\\xe9.bnk\r\n"
                    b"scripts\\recomp\\F5.lua\r\n")
        self.assertEqual(self.destination.read_bytes(), expected)
        with patch.object(merger.os, "replace") as replace:
            self.assertEqual(self.run_merge(), 0)
            replace.assert_not_called()
        self.assertEqual(self.destination.read_bytes(), expected)

    def test_missing_source_preserves_destination(self):
        self.destination.parent.mkdir()
        self.destination.write_bytes(b"previous")
        self.source.unlink()
        self.assertEqual(self.run_merge(), 1)
        self.assertEqual(self.destination.read_bytes(), b"previous")

    def test_failed_replace_preserves_destination_and_cleans_temp(self):
        self.destination.parent.mkdir()
        self.destination.write_bytes(b"previous")
        with patch.object(merger.os, "replace", side_effect=PermissionError("locked")):
            self.assertEqual(self.run_merge(), 1)
        self.assertEqual(self.destination.read_bytes(), b"previous")
        self.assertEqual(list(self.destination.parent.iterdir()), [self.destination])

    def test_usage(self):
        self.assertEqual(merger.main(["merge_dir_manifest.py"]), 2)


if __name__ == "__main__":
    unittest.main()
