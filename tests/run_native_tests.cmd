@echo off
rem Standalone synthetic tests: no game files, GPU, SDL or audio device needed.
setlocal
set "ROOT=%~dp0.."
set "SDK=%~1"
if not defined SDK set "SDK=%ROOT%\thirdparty\rexglue-sdk"
set "OUT=%ROOT%\out\tests\runtime-unit-tests"
if not exist "%OUT%" mkdir "%OUT%"
python "%ROOT%\tools\generate_game_versions.py" --check || exit /b 1
clang++ -std=c++23 -I"%SDK%\include" "%~dp0native\test_clocked_audio_sink.cpp" -o "%OUT%\audio.exe" || exit /b 1
"%OUT%\audio.exe" || exit /b 1
clang++ -std=c++23 -I"%SDK%\include" "%~dp0native\test_frame_limiter.cpp" "%SDK%\src\graphics\frame_limiter.cpp" -o "%OUT%\limiter.exe" || exit /b 1
"%OUT%\limiter.exe" || exit /b 1
clang++ -std=c++23 -I"%SDK%\include" "%~dp0native\test_guest_frame_meter.cpp" -o "%OUT%\meter.exe" || exit /b 1
"%OUT%\meter.exe" || exit /b 1
rem Keyboard/mouse -> gamepad map parsing (links the SDK's real keybinds.cpp;
rem the extra -I dirs are the SDK's own thirdparty headers pulled in by its cvar
rem and ppc/context includes).
clang++ -std=c++23 -I"%SDK%\include" -I"%SDK%\thirdparty\fmt\include" -I"%SDK%\thirdparty\simde" -I"%SDK%\thirdparty\spdlog\include" -I"%ROOT%" "%~dp0native\test_keyboard_gamepad_map.cpp" "%SDK%\src\ui\keybinds.cpp" -o "%OUT%\map.exe" || exit /b 1
"%OUT%\map.exe" || exit /b 1
for %%P in (goty-compatible goty-us-eu goty-german) do (
  clang++ -std=c++23 -DFABLE2_BUILD_PROFILE=\"%%P\" "%~dp0native\test_xex_verify.cpp" -o "%OUT%\xex-%%P.exe" || exit /b 1
  "%OUT%\xex-%%P.exe" || exit /b 1
)
clang++ -std=c++23 "%~dp0native\test_world_thread.cpp" -o "%OUT%\world-thread.exe" || exit /b 1
"%OUT%\world-thread.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_frame_time_window.cpp" -o "%OUT%\frame-time-window.exe" || exit /b 1
"%OUT%\frame-time-window.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_performance_core_mask.cpp" -o "%OUT%\performance-core-mask.exe" || exit /b 1
"%OUT%\performance-core-mask.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_morph_release_scope.cpp" -o "%OUT%\morph-release-scope.exe" || exit /b 1
"%OUT%\morph-release-scope.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_shadow_receiver.cpp" -o "%OUT%\shadow-receiver.exe" || exit /b 1
"%OUT%\shadow-receiver.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_freeze_session.cpp" -o "%OUT%\photo-freeze.exe" || exit /b 1
"%OUT%\photo-freeze.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_camera_math.cpp" -o "%OUT%\photo-camera.exe" || exit /b 1
"%OUT%\photo-camera.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_input.cpp" -o "%OUT%\photo-input.exe" || exit /b 1
"%OUT%\photo-input.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_lens.cpp" -o "%OUT%\photo-lens.exe" || exit /b 1
"%OUT%\photo-lens.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_menu.cpp" -o "%OUT%\photo-menu.exe" || exit /b 1
"%OUT%\photo-menu.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_asset_bounds.cpp" -o "%OUT%\photo-assets.exe" || exit /b 1
"%OUT%\photo-assets.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_grade.cpp" -o "%OUT%\photo-grade.exe" || exit /b 1
"%OUT%\photo-grade.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_icon_codec.cpp" -o "%OUT%\photo-icon-codec.exe" || exit /b 1
"%OUT%\photo-icon-codec.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_shot_plan.cpp" -o "%OUT%\photo-shot-plan.exe" || exit /b 1
"%OUT%\photo-shot-plan.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_expression_plan.cpp" -o "%OUT%\photo-expression.exe" || exit /b 1
"%OUT%\photo-expression.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_environment.cpp" -o "%OUT%\photo-environment.exe" || exit /b 1
"%OUT%\photo-environment.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_preview_math.cpp" -o "%OUT%\photo-preview.exe" || exit /b 1
"%OUT%\photo-preview.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_shortcut.cpp" -o "%OUT%\photo-shortcut.exe" || exit /b 1
"%OUT%\photo-shortcut.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_photo_shortcut_store.cpp" -o "%OUT%\photo-shortcut-store.exe" || exit /b 1
"%OUT%\photo-shortcut-store.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_mouse_aim_route.cpp" -o "%OUT%\mouse-aim-route.exe" || exit /b 1
"%OUT%\mouse-aim-route.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_mouse_aim_assist.cpp" -o "%OUT%\mouse-aim-assist.exe" || exit /b 1
"%OUT%\mouse-aim-assist.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_mouse_aim_wheel.cpp" -o "%OUT%\mouse-aim-wheel.exe" || exit /b 1
"%OUT%\mouse-aim-wheel.exe" || exit /b 1
clang++ -std=c++23 "%~dp0native\test_mouse_aim_settings.cpp" -o "%OUT%\mouse-aim-settings.exe" || exit /b 1
"%OUT%\mouse-aim-settings.exe" || exit /b 1
exit /b 0
