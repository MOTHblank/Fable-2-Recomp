"""Source contracts for opt-in persistent GPU uploads."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


class GpuMemoryRefreshTests(unittest.TestCase):
    def test_default_and_reader(self):
        header = (ROOT / "src/core/fable2_config.h").read_text(encoding="utf-8")
        reader = (ROOT / "src/core/fable2_config.cpp").read_text(encoding="utf-8")
        staged = (ROOT / "config/fable2_config.toml").read_text(encoding="utf-8")
        self.assertIn("bool refresh_gpu_memory_each_frame = true;", header)
        for source in (reader, staged):
            self.assertEqual(source.count("refresh_gpu_memory_each_frame = true"), 1)
            self.assertIn("refresh_gpu_memory_each_frame = true", source.split("[perf]", 1)[1])
        self.assertIn('perf_table, "perf", "refresh_gpu_memory_each_frame", "boolean",', reader)

    def test_explicit_opt_out_and_sdk_precedence(self):
        app = (ROOT / "src/core/fable_2_app.h").read_text(encoding="utf-8")
        post = app.split("void OnPostSetup() override {", 1)[1]
        self.assertIn("if (!fable2::config::Get().refresh_gpu_memory_each_frame &&", post)
        self.assertIn('rex::cvar::GetFlagSource("clear_memory_page_state") == rex::cvar::Source::kDefault', post)
        self.assertEqual(post.count('SetFlagByName("clear_memory_page_state", "false")'), 1)


if __name__ == "__main__":
    unittest.main()
