"""Source contracts for opt-in render-target extent estimation."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


class RenderTargetExtentTests(unittest.TestCase):
    def test_config_defaults_and_reader(self):
        header = read("src/core/fable2_config.h")
        config = read("src/core/fable2_config.cpp")
        staged = read("config/fable2_config.toml")
        self.assertIn("bool faster_render_targets = false;", header)
        for source in (config, staged):
            self.assertEqual(source.count("faster_render_targets = false"), 1)
            patches = source.split("[patches]", 1)[1].split("[perf]", 1)[0]
            self.assertIn("faster_render_targets = false", patches)
        self.assertIn('Read<bool>(patches_table, "patches", "faster_render_targets", "boolean",', config)

    def test_opt_in_and_cvar_precedence(self):
        app = read("src/core/fable_2_app.h")
        self.assertIn('use_default_d3d12_plugin_ = plugin == "xenos";', app)
        setup = app.split("void OnPostSetup() override {", 1)[1]
        self.assertIn("if (use_default_d3d12_plugin_ &&", setup)
        self.assertIn("fable2::config::Get().faster_render_targets &&", setup)
        self.assertIn('rex::cvar::GetFlagSource("execute_unclipped_draw_vs_on_cpu") ==\n            rex::cvar::Source::kDefault', setup)
        self.assertEqual(setup.count('SetFlagByName("execute_unclipped_draw_vs_on_cpu", "true")'), 1)
        self.assertNotIn('SetFlagByName("skip_depth_clear_transfers"', app)


if __name__ == "__main__":
    unittest.main()
