"""Source contracts for the host game-Lua world-thread service."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]

def read(path):
    return (ROOT / path).read_text(encoding="utf-8")

class WorldThreadLuaTests(unittest.TestCase):
    def test_world_hook_has_codegen_symbol_and_scope(self):
        manifest = read("fable2_switch_tables.toml")
        self.assertIn('[functions."0x821D43D8"]\nname = "GameWorldState_Update_821D43D8"', manifest)
        console = read("src/core/fable2_console.h")
        hook = console.split('extern "C" void GameWorldState_Update_821D43D8', 1)[1].split('// The game Lua', 1)[0]
        self.assertLess(hook.index("ServiceScope"), hook.index("service_world_thread"))
        self.assertEqual(hook.count("__imp__GameWorldState_Update_821D43D8(ctx, base)"), 1)

    def test_render_hook_cannot_start_game_script(self):
        fps = read("src/diagnostics/fps_meter.h")
        self.assertNotIn("poll_world(", fps)
        self.assertNotIn("poll_mainloop(", fps)
        self.assertNotIn("run_external(", fps)
        console = read("src/core/fable2_console.h")
        poll = console.split("inline void poll(PPCContext& ctx", 1)[1].split("}  // namespace fable2::console", 1)[0]
        self.assertNotIn("run_external(", poll)
        self.assertNotIn("run_world_script(", poll)

    def test_run_external_guard_precedes_guest_calls(self):
        f5 = read("src/core/fable2_f5_lua.h")
        runner = f5.split("inline bool run_external(", 1)[1].split("inline void poll_world(", 1)[0]
        self.assertLess(runner.index("!worldthread::InService()"), runner.index("REX_CALL_INDIRECT_FUNC(0x8222CF18)"))

    def test_one_shot_scripts_do_not_register_persistent_coroutines(self):
        for script in ("console_pump.lua", "console_step.lua"):
            body = read("src/lua/" + script)
            self.assertNotIn("GeneralScriptManager.AddScript(", body)
        self.assertIn('rawget(_G, "__f2_last") == seq', read("src/lua/console_step.lua"))
        self.assertIn("st.registered = false", read("src/lua/F5.lua"))

    def test_legacy_replies_cannot_acknowledge_new_requests(self):
        console = read("src/core/fable2_console.h")
        self.assertIn('body == "__f2 world ready"', console)
        self.assertIn('kDone = "__f2 world done "', console)
        self.assertIn("seq == s.step_inflight.load()", console)
        self.assertIn("step_wanted.compare_exchange_strong", console)
        self.assertIn("previous world-thread Lua command has not acknowledged", console)
        self.assertIn("s.step_epoch.load() != worldthread::LoadEpoch()", console)
        self.assertIn('body == "__f2 world init failed"', console)

    def test_photo_environment_restored_before_guest_dispatch(self):
        console = read("src/core/fable2_console.h")
        script = console.split("inline ScriptResult run_world_script(", 1)[1].split("inline void service_world_thread(", 1)[0]
        self.assertLess(script.index("RestorePhotoEnvironment"), script.index("f5lua::run_external"))
        hook = console.split('extern "C" void GameWorldState_Update_821D43D8', 1)[1].split("// The game Lua", 1)[0]
        self.assertLess(hook.rindex("RestorePhotoEnvironment"), hook.index("__imp__GameWorldState_Update"))
        f5 = read("src/core/fable2_f5_lua.h").split("inline void poll_world(", 1)[1]
        self.assertLess(f5.index("g_f5_pending.exchange"), f5.index("before_dispatch(ctx,base)"))
        self.assertLess(f5.index("before_dispatch(ctx,base)"), f5.index("run_external(ctx, base)"))
        self.assertEqual(console.count("f5lua::poll_world(ctx, base, &fable2::photomode::RestorePhotoEnvironment)"), 2)

    def test_photo_camera_dispatch_guards_and_neutral_theme_fields(self):
        photo = read("src/core/fable2_photo_freeze.h")
        freeze = photo.split("inline bool TryFreezeWorld(", 1)[1]
        for address in ("0x821F8760u", "0x821B9320u"):
            self.assertLess(freeze.index("Mapped(base," + address + ")"), freeze.index("Call(scratch, base, " + address + ")"))
        first = freeze.split("Call(scratch, base, 0x821F8760u)", 1)[1]
        self.assertLess(first.index("LoadEpoch()"), first.index("Field(*mem, scratch.r3.u32"))
        self.assertLess(first.index("memory_ref().load"), first.index("Field(*mem, scratch.r3.u32"))
        self.assertLess(first.index("latest.generation"), first.index("Call(scratch, base, 0x821B9320u)"))
        self.assertIn("if (!NeedsThemeField(word.owned,factor)) continue;", photo)

    def test_photo_time_codegen_hints(self):
        hints = read("fable2_switch_tables.toml")
        for address in ("8249A790", "822BD510", "8218EB30"):
            self.assertEqual(hints.count('[functions."0x' + address + '"]'), 1)

    def test_load_notification_independent_of_logging(self):
        fit = read("src/core/fable2_fit_window_ui.h").split("inline void OnGamefaceMessage(", 1)[1]
        self.assertLess(fit.index("NotifyLoadComplete"), fit.index("if (!detail::LogLayout())"))

if __name__ == "__main__":
    unittest.main()
