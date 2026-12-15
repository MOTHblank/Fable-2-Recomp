"""Source contracts for opt-in CPU memexport settings."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


class CpuMemexportConfigTests(unittest.TestCase):
    def test_defaults_and_config_reader(self):
        header = (ROOT / "src/core/fable2_config.h").read_text(encoding="utf-8")
        reader = (ROOT / "src/core/fable2_config.cpp").read_text(encoding="utf-8")
        staged = (ROOT / "config/fable2_config.toml").read_text(encoding="utf-8")
        for key in ("terrain_tess_cpu", "skinning_cpu"):
            self.assertIn(f"bool {key} = false;", header)
            for source in (reader, staged):
                self.assertEqual(source.count(f"{key} = false"), 1)
            self.assertIn(f'Read<bool>(patches_table, "patches", "{key}", "boolean",', reader)

    def test_plugin_cvars_opt_in_and_precedence(self):
        app = (ROOT / "src/core/fable_2_app.h").read_text(encoding="utf-8")
        post = app.split("void OnPostSetup() override {", 1)[1]
        for key in ("terrain_tess_cpu", "skinning_cpu"):
            self.assertIn(f'{{"{key}", cfg.{key}}}', post)
        self.assertIn("enabled && rex::cvar::GetFlagSource(name) == rex::cvar::Source::kDefault", post)
        self.assertIn('SetFlagByName(name, "true")', post)
        self.assertNotIn('SetFlagByName("readback_memexport_fast"', app)


if __name__ == "__main__":
    unittest.main()
