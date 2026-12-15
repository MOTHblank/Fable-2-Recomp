"""Source contracts for optional D3D12 frame-start synchronization."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


class GpuFrameSyncTests(unittest.TestCase):
    def test_default_and_reader(self):
        header = (ROOT / "src/core/fable2_config.h").read_text(encoding="utf-8")
        reader = (ROOT / "src/core/fable2_config.cpp").read_text(encoding="utf-8")
        staged = (ROOT / "config/fable2_config.toml").read_text(encoding="utf-8")
        self.assertIn("bool gpu_frame_sync = false;", header)
        for source in (reader, staged):
            self.assertEqual(source.count("gpu_frame_sync = false"), 1)
            self.assertIn("gpu_frame_sync = false", source.split("[patches]", 1)[1].split("[perf]", 1)[0])
        self.assertIn('Read<bool>(patches_table, "patches", "gpu_frame_sync", "boolean",', reader)

    def test_d3d12_opt_in_and_precedence(self):
        app = (ROOT / "src/core/fable_2_app.h").read_text(encoding="utf-8")
        post = app.split("void OnPostSetup() override {", 1)[1]
        self.assertIn("use_default_d3d12_plugin_ && fable2::config::Get().gpu_frame_sync &&", post)
        self.assertIn('rex::cvar::GetFlagSource("gpu_sync_at_frame_start") == rex::cvar::Source::kDefault', post)
        self.assertEqual(post.count('SetFlagByName("gpu_sync_at_frame_start", "true")'), 1)


if __name__ == "__main__":
    unittest.main()
