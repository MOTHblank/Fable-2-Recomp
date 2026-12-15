using System.Globalization;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;

namespace Fable2Launcher;

/// <summary>
/// The data model for fable2_config.toml (the recomp's own user config, separate
/// from the ReXGlue SDK cvar config fable_2.toml). Defaults mirror the C++
/// fable2::config::Values struct in src/core/fable2_config.h.
/// </summary>
public class Fable2ConfigValues
{
    /// <summary>Built-in default keyboard -> guest gamepad map (see the C++ header).</summary>
    public const string DefaultKeyboardGamepadMap =
        "LMB:X,RMB:Y,MMB:B,Shift:A,E:A," +
        "Q:LT,Tab:RB,R:RT,Z:LB,B:B," +
        "W:StickUp,S:StickDown,A:StickLeft,D:StickRight," +
        "Escape:Pause,M:Select," +
        "Up:Up,Down:Down,Left:Left,Right:Right";

    // [input]
    public string KeyboardGamepadMap { get; set; } = DefaultKeyboardGamepadMap;
    public bool MouseLook { get; set; } = true;
    public bool MouseDirectLook { get; set; } = false;
    public bool MouseDirectAim { get; set; } = false;
    public double MouseAimSens { get; set; } = 0.0007;
    public double MouseAimYRatio { get; set; } = 1.0;
    public bool MouseAimInvertY { get; set; } = false;
    public bool MouseAimRelease { get; set; } = true;
    public double MouseAimStickiness { get; set; } = 0.1;
    public double MouseAimMagnetSpeed { get; set; } = 0.35;
    public double MouseAimAssist { get; set; } = 1.0;
    public bool MouseAimWheel { get; set; } = true;
    public int MouseAimHopMs { get; set; } = 100;
    public bool MouseAimSuppressKeyboardSticks { get; set; } = true;
    public bool MouseCameraDiagnostics { get; set; } = false;
    public int MouseLookScale { get; set; } = 256;  // range 1..4096 (cvar constraint)
    public int MouseLookScaleY { get; set; } = 256;
    public bool MouseInvertY { get; set; } = false;
    public int MouseDeadzoneCompensation { get; set; } = 0;
    public int MouseFlickBufferPolls { get; set; } = 4;
    // [patches]
    public bool UnlockWebsite { get; set; } = true;
    public bool UnlockCe { get; set; } = true;
    public bool SkipIntroVideos { get; set; } = false;
    public bool HighTickRate { get; set; } = false;       // unstable
    public bool HigherHfTickRate { get; set; } = false;    // unstable
    public bool DisableMotionBlur { get; set; } = false;
    public bool RealtimeTextureMorphing { get; set; } = true;
    public bool HeroDogTextureReadback { get; set; } = false;

    // [perf]
    public int HotFuncYieldEvery { get; set; } = 1;  // 1 = original, 0 = never yield
}

/// <summary>One host-key -> guest-input binding (a "Key:Button" pair).</summary>
public class KeybindEntry
{
    public string Key { get; set; } = "";
    public string Button { get; set; } = "";
}

/// <summary>
/// Reads and writes fable2_config.toml non-destructively: it only updates the
/// managed keys (the [input] and [patches] values the launcher exposes),
/// preserving every comment, unknown key and unknown section in the file.
/// </summary>
public static class Fable2ConfigFile
{
    // Host key names understood by rex::ui::ParseVirtualKey (see
    // src/ui/keybinds.cpp) plus the mouse-button aliases from
    // src/input/keyboard_gamepad.h. Used to populate the key dropdowns.
    public static readonly string[] KeyNames =
    {
        "A","B","C","D","E","F","G","H","I","J","K","L","M",
        "N","O","P","Q","R","S","T","U","V","W","X","Y","Z",
        "0","1","2","3","4","5","6","7","8","9",
        "F1","F2","F3","F4","F5","F6","F7","F8","F9","F10","F11","F12","F13","F14",
        "F15","F16","F17","F18","F19","F20","F21","F22","F23","F24",
        "Backtick","Minus","Plus","Comma","Period","Semicolon","Slash","Backslash",
        "LBracket","RBracket","Quote",
        "Escape","Return","Space","Tab","Backspace","Delete","Insert","Home","End",
        "PageUp","PageDown","Left","Right","Up","Down","Shift","Control","Alt",
        "PrintScreen","Pause","CapsLock","NumLock","ScrollLock",
        "Numpad0","Numpad1","Numpad2","Numpad3","Numpad4","Numpad5","Numpad6",
        "Numpad7","Numpad8","Numpad9","NumpadEnter","NumpadPlus","NumpadMinus",
        "NumpadStar","NumpadSlash",
        "LMB","RMB","MMB","XMB1","XMB2",
    };

    // Guest-input names understood by FillGuestTarget (see
    // src/input/keyboard_gamepad.h). The canonical names are used when writing.
    public static readonly string[] ButtonNames =
    {
        "A","B","X","Y","LB","RB","LT","RT",
        "Up","Down","Left","Right","Pause","Select","L3","R3",
        "StickUp","StickDown","StickLeft","StickRight",
    };

    // Keep these in sync with FillGuestTarget in src/input/keyboard_gamepad.h.
    // The dropdown uses canonical labels, but existing valid aliases must retain
    // their exact spelling when loaded and saved.
    private static readonly HashSet<string> GuestTargets = new(
        ButtonNames.Concat(new[]
        {
            "LSHOULDER", "RSHOULDER", "DUP", "DDOWN", "DLEFT", "DRIGHT",
            "START", "BACK", "VIEW", "LTHUMB", "RTHUMB",
            "LTRIGGER", "RTRIGGER", "LU", "LD", "LL", "LR"
        }), StringComparer.OrdinalIgnoreCase);

    // ParseKey in the native host input also accepts these aliases.
    private static readonly HashSet<string> HostKeys = new(
        KeyNames.Concat(new[]
        {
            "LEFTMOUSE", "RIGHTMOUSE", "MIDDLEMOUSE", "XBUTTON1",
            "XBUTTON2", "SIDEBUTTON1", "SIDEBUTTON2",
            "LeftShift", "RightShift", "LeftControl", "RightControl",
            "LeftAlt", "RightAlt"
        }), StringComparer.OrdinalIgnoreCase);

    public static bool IsSupportedGuestButton(string value) =>
        GuestTargets.Contains(value.Trim());

    public static bool IsSupportedHostKey(string value) =>
        HostKeys.Contains(value.Trim());

    /// <summary>Read the fable2_config.toml values. Missing file -> built-in defaults.</summary>
    public static Fable2ConfigValues Read(string path)
    {
        var values = new Fable2ConfigValues();
        if (!File.Exists(path)) return values;

        string? section = null;
        bool hasExplicitVerticalSensitivity = false;
        foreach (string rawLine in File.ReadLines(path))
        {
            string line = rawLine.TrimStart();
            if (line.StartsWith('#')) continue;
            if (line.StartsWith('['))
            {
                section = line.TrimStart('[').TrimEnd(']').Trim();
                continue;
            }
            int eq = line.IndexOf('=');
            if (eq < 0) continue;
            string key = line.Substring(0, eq).Trim();
            string rawValue = line.Substring(eq + 1).Trim();
            int comment = rawValue.IndexOf('#');
            if (comment >= 0) rawValue = rawValue.Substring(0, comment).Trim();

            switch (section)
            {
                case "input":
                    if (key == "keyboard_gamepad_map") values.KeyboardGamepadMap = Unquote(rawValue);
                    else if (key == "mouse_look") values.MouseLook = ParseBool(rawValue, values.MouseLook);
                    else if (key == "mouse_direct_look") values.MouseDirectLook = ParseBool(rawValue, values.MouseDirectLook);
                    else if (key == "mouse_direct_aim") values.MouseDirectAim = ParseBool(rawValue, values.MouseDirectAim);
                    else if (key == "mouse_aim_sens") values.MouseAimSens = ParseAimDouble(rawValue, 0.0007, 0.00001, 0.01, clamp: false);
                    else if (key == "mouse_aim_y_ratio") values.MouseAimYRatio = ParseAimDouble(rawValue, 1.0, 0.1, 4, clamp: false);
                    else if (key == "mouse_aim_invert_y") values.MouseAimInvertY = ParseBool(rawValue, values.MouseAimInvertY);
                    else if (key == "mouse_aim_release") values.MouseAimRelease = ParseBool(rawValue, values.MouseAimRelease);
                    else if (key == "mouse_aim_stickiness") values.MouseAimStickiness = ParseAimDouble(rawValue, 0.1, 0, 0.5, clamp: true);
                    else if (key == "mouse_aim_magnet_speed") values.MouseAimMagnetSpeed = ParseAimDouble(rawValue, 0.35, 0, 5, clamp: true);
                    else if (key == "mouse_aim_assist") values.MouseAimAssist = ParseAimDouble(rawValue, 1.0, 0.5, 8, clamp: true, positiveOnly: true);
                    else if (key == "mouse_aim_wheel") values.MouseAimWheel = ParseBool(rawValue, values.MouseAimWheel);
                    else if (key == "mouse_aim_hop_ms") values.MouseAimHopMs = ParseBoundedInt(rawValue, 100, 0, 1000);
                    else if (key == "mouse_aim_suppress_keyboard_sticks") values.MouseAimSuppressKeyboardSticks = ParseBool(rawValue, values.MouseAimSuppressKeyboardSticks);
                    else if (key == "mouse_look_camera_diag") values.MouseCameraDiagnostics = ParseBool(rawValue, values.MouseCameraDiagnostics);
                    else if (key == "mouse_look_scale") values.MouseLookScale = ParseInt(rawValue, values.MouseLookScale);
                    else if (key == "mouse_look_scale_y")
                    {
                        values.MouseLookScaleY = ParseInt(rawValue, values.MouseLookScaleY);
                        hasExplicitVerticalSensitivity = true;
                    }
                    else if (key == "mouse_invert_y") values.MouseInvertY = ParseBool(rawValue, values.MouseInvertY);
                    else if (key == "mouse_deadzone_compensation") values.MouseDeadzoneCompensation = ParseInt(rawValue, values.MouseDeadzoneCompensation);
                    else if (key == "mouse_flick_buffer_polls") values.MouseFlickBufferPolls = ParseInt(rawValue, values.MouseFlickBufferPolls);
                    break;
                case "patches":
                    if (key == "unlock_website") values.UnlockWebsite = ParseBool(rawValue, values.UnlockWebsite);
                    else if (key == "unlock_ce") values.UnlockCe = ParseBool(rawValue, values.UnlockCe);
                    else if (key == "skip_intro_videos") values.SkipIntroVideos = ParseBool(rawValue, values.SkipIntroVideos);
                    else if (key == "high_tick_rate") values.HighTickRate = ParseBool(rawValue, values.HighTickRate);
                    else if (key == "higher_hf_tick_rate") values.HigherHfTickRate = ParseBool(rawValue, values.HigherHfTickRate);
                    else if (key == "disable_motion_blur") values.DisableMotionBlur = ParseBool(rawValue, values.DisableMotionBlur);
                    else if (key == "realtime_texture_morphing") values.RealtimeTextureMorphing = ParseBool(rawValue, values.RealtimeTextureMorphing);
                    else if (key == "hero_dog_texture_readback") values.HeroDogTextureReadback = ParseBool(rawValue, values.HeroDogTextureReadback);
                    break;
                case "perf":
                    if (key == "hotfunc_yield_every") values.HotFuncYieldEvery = ParseInt(rawValue, values.HotFuncYieldEvery);
                    break;
            }
        }
        if (!hasExplicitVerticalSensitivity)
            values.MouseLookScaleY = values.MouseLookScale;
        return values;
    }

    /// <summary>
    /// Write the managed values to fable2_config.toml non-destructively: each
    /// managed key is updated in place (keeping its line's indentation, spacing
    /// and any inline comment); managed keys missing from the file are appended
    /// to their section (creating the section if it does not exist). Every other
    /// line (comments, unknown keys, unknown sections) is left untouched. A
    /// one-time .launcher-backup copy is made before the first write.
    /// </summary>
    public static void Write(string path, Fable2ConfigValues values)
    {
        string? directory = Path.GetDirectoryName(path);
        if (!string.IsNullOrEmpty(directory)) Directory.CreateDirectory(directory);

        string backupPath = path + ".launcher-backup";
        if (File.Exists(path) && !File.Exists(backupPath)) File.Copy(path, backupPath);

        List<string> lines = File.Exists(path)
            ? File.ReadAllLines(path).ToList()
            : new List<string> { "# fable2_config.toml - Fable 2 recomp user configuration" };

        var managed = new (string section, string key, string value)[]
        {
            // config_version is the format marker the game requires to load the file.
            ("general", "config_version", "1"),
            ("input", "keyboard_gamepad_map", Quote(values.KeyboardGamepadMap)),
            ("input", "mouse_look", values.MouseLook ? "true" : "false"),
            ("input", "mouse_direct_look", values.MouseDirectLook ? "true" : "false"),
            ("input", "mouse_direct_aim", values.MouseDirectAim ? "true" : "false"),
            ("input", "mouse_aim_sens", FormatAimDouble(values.MouseAimSens, 0.0007, 0.00001, 0.01, clamp: false)),
            ("input", "mouse_aim_y_ratio", FormatAimDouble(values.MouseAimYRatio, 1.0, 0.1, 4, clamp: false)),
            ("input", "mouse_aim_invert_y", values.MouseAimInvertY ? "true" : "false"),
            ("input", "mouse_aim_release", values.MouseAimRelease ? "true" : "false"),
            ("input", "mouse_aim_stickiness", FormatAimDouble(values.MouseAimStickiness, 0.1, 0, 0.5, clamp: true)),
            ("input", "mouse_aim_magnet_speed", FormatAimDouble(values.MouseAimMagnetSpeed, 0.35, 0, 5, clamp: true)),
            ("input", "mouse_aim_assist", FormatAimDouble(values.MouseAimAssist, 1.0, 0.5, 8, clamp: true, positiveOnly: true)),
            ("input", "mouse_aim_wheel", values.MouseAimWheel ? "true" : "false"),
            ("input", "mouse_aim_hop_ms", Math.Clamp(values.MouseAimHopMs, 0, 1000).ToString(CultureInfo.InvariantCulture)),
            ("input", "mouse_aim_suppress_keyboard_sticks", values.MouseAimSuppressKeyboardSticks ? "true" : "false"),
            ("input", "mouse_look_camera_diag", values.MouseCameraDiagnostics ? "true" : "false"),
            ("input", "mouse_look_scale", values.MouseLookScale.ToString(CultureInfo.InvariantCulture)),
            ("input", "mouse_look_scale_y", Math.Clamp(values.MouseLookScaleY, 1, 4096).ToString(CultureInfo.InvariantCulture)),
            ("input", "mouse_invert_y", values.MouseInvertY ? "true" : "false"),
            ("input", "mouse_deadzone_compensation", Math.Clamp(values.MouseDeadzoneCompensation, 0, 12000).ToString(CultureInfo.InvariantCulture)),
            ("input", "mouse_flick_buffer_polls", Math.Clamp(values.MouseFlickBufferPolls, 0, 12).ToString(CultureInfo.InvariantCulture)),
            ("patches", "unlock_website", values.UnlockWebsite ? "true" : "false"),
            ("patches", "unlock_ce", values.UnlockCe ? "true" : "false"),
            ("patches", "skip_intro_videos", values.SkipIntroVideos ? "true" : "false"),
            ("patches", "high_tick_rate", values.HighTickRate ? "true" : "false"),
            ("patches", "higher_hf_tick_rate", values.HigherHfTickRate ? "true" : "false"),
            ("patches", "disable_motion_blur", values.DisableMotionBlur ? "true" : "false"),
            ("patches", "realtime_texture_morphing", values.RealtimeTextureMorphing ? "true" : "false"),
            ("patches", "hero_dog_texture_readback", values.HeroDogTextureReadback ? "true" : "false"),
            ("perf", "hotfunc_yield_every", values.HotFuncYieldEvery.ToString(CultureInfo.InvariantCulture)),
        };

        var updated = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var (section, key, value) in managed)
            if (UpdateKeyInSection(lines, section, key, value)) updated.Add(key);
        foreach (var (section, key, value) in managed)
            if (!updated.Contains(key)) AddKeyToSection(lines, section, key, value);

        string tempPath = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllText(tempPath, string.Join(Environment.NewLine, lines) + Environment.NewLine,
                new UTF8Encoding(encoderShouldEmitUTF8Identifier: false));
            File.Move(tempPath, path, overwrite: true);
        }
        finally
        {
            if (File.Exists(tempPath)) File.Delete(tempPath);
        }
    }

    /// <summary>
    /// Parse keybindings without losing malformed rows. Invalid syntax is an error
    /// rather than silently removing input from the user's config on the next save.
    /// Unsupported but well-formed names are kept so the editor can display them.
    /// </summary>
    public static List<KeybindEntry> ParseKeybinds(string map)
    {
        var entries = new List<KeybindEntry>();
        if (string.IsNullOrWhiteSpace(map)) return entries;
        string[] parts = map.Split(',');
        for (int i = 0; i < parts.Length; i++)
        {
            string part = parts[i].Trim();
            int colon = part.IndexOf(':');
            if (colon <= 0 || colon == part.Length - 1 ||
                part.IndexOf(':', colon + 1) >= 0)
                throw new FormatException(
                    $"Binding {i + 1} must have a host key and guest input (Key:Button).");

            entries.Add(new KeybindEntry
            {
                Key = part[..colon].Trim(),
                Button = part[(colon + 1)..].Trim(),
            });
            if (entries[^1].Key.Length == 0 || entries[^1].Button.Length == 0)
                throw new FormatException($"Binding {i + 1} is incomplete.");
        }
        return entries;
    }

    /// <summary>Build a valid map or reject the entire write, including empty UI rows.</summary>
    public static string BuildKeybinds(IEnumerable<KeybindEntry> entries)
    {
        var parts = new List<string>();
        int number = 0;
        foreach (KeybindEntry entry in entries)
        {
            number++;
            string key = entry.Key.Trim();
            string button = entry.Button.Trim();
            if (key.Length == 0 || button.Length == 0 ||
                key.Contains(':') || key.Contains(',') ||
                button.Contains(':') || button.Contains(','))
                throw new ArgumentException(
                    $"Binding {number} is incomplete or contains an invalid separator.");
            if (!IsSupportedHostKey(key))
                throw new ArgumentException($"Binding {number}: unrecognized host key '{key}'.");
            if (!IsSupportedGuestButton(button))
                throw new ArgumentException($"Binding {number}: unrecognized guest input '{button}'.");
            parts.Add($"{key}:{button}");
        }
        return string.Join(",", parts);
    }

    // ---- non-destructive write helpers ----

    private static (int start, int end) FindSectionRange(List<string> lines, string section)
    {
        int start = -1, end = lines.Count;
        for (int i = 0; i < lines.Count; i++)
        {
            string trimmed = lines[i].TrimStart();
            if (!trimmed.StartsWith('[') || trimmed.StartsWith("[#")) continue;
            string name = trimmed.TrimStart('[').TrimEnd(']').Trim();
            if (start < 0)
            {
                if (string.Equals(name, section, StringComparison.OrdinalIgnoreCase)) start = i;
            }
            else
            {
                end = i;
                break;
            }
        }
        return (start, end);
    }

    private static bool UpdateKeyInSection(List<string> lines, string section, string key, string value)
    {
        var (start, end) = FindSectionRange(lines, section);
        if (start < 0) return false;
        var pattern = new Regex(
            @"^(\s*)" + Regex.Escape(key) + @"(\s*=\s*)(.*?)(\s+#.*)?$",
            RegexOptions.Compiled);
        for (int i = start + 1; i < end; i++)
        {
            Match match = pattern.Match(lines[i]);
            if (match.Success)
            {
                // Keep indentation, spacing and any existing inline comment.
                lines[i] = match.Groups[1].Value + key + match.Groups[2].Value + value + match.Groups[4].Value;
                return true;
            }
        }
        return false;
    }

    private static void AddKeyToSection(List<string> lines, string section, string key, string value)
    {
        var (start, end) = FindSectionRange(lines, section);
        if (start < 0)
        {
            // Section does not exist: create it at the end of the file.
            if (lines.Count > 0 && !string.IsNullOrWhiteSpace(lines[^1])) lines.Add(string.Empty);
            lines.Add($"[{section}]");
            lines.Add($"{key} = {value}");
            return;
        }
        // Append at the end of the section, after the last non-blank line.
        int insertAt = end;
        while (insertAt > start + 1 && string.IsNullOrWhiteSpace(lines[insertAt - 1]))
            insertAt--;
        lines.Insert(insertAt, $"{key} = {value}");
    }

    // ---- value (de)serialization helpers ----

    private static bool ParseBool(string value, bool fallback)
    {
        value = value.Trim();
        return value.Equals("true", StringComparison.OrdinalIgnoreCase) ? true
             : value.Equals("false", StringComparison.OrdinalIgnoreCase) ? false
             : fallback;
    }

    private static int ParseInt(string value, int fallback)
    {
        return int.TryParse(value.Trim(), NumberStyles.Integer, CultureInfo.InvariantCulture,
            out int parsed) ? parsed : fallback;
    }

    // Match native aim setting normalization, including non-finite fallback.
    private static double NormalizeAimDouble(double value, double fallback,
        double min, double max, bool clamp, bool positiveOnly = false)
    {
        if (!double.IsFinite(value) || (positiveOnly && value <= 0)) return fallback;
        if (clamp) return Math.Clamp(value, min, max);
        return value >= min && value <= max ? value : fallback;
    }

    private static double ParseAimDouble(string text, double fallback, double min,
        double max, bool clamp, bool positiveOnly = false)
    {
        return double.TryParse(text.Replace("_", ""), NumberStyles.Float,
            CultureInfo.InvariantCulture, out double value)
            ? NormalizeAimDouble(value, fallback, min, max, clamp, positiveOnly)
            : fallback;
    }

    private static int ParseBoundedInt(string text, int fallback, int min, int max) =>
        long.TryParse(text.Replace("_", ""), NumberStyles.Integer, CultureInfo.InvariantCulture,
            out long value) ? (int)Math.Clamp(value, min, max) : fallback;

    private static string FormatAimDouble(double value, double fallback, double min,
        double max, bool clamp, bool positiveOnly = false)
    {
        string text = NormalizeAimDouble(value, fallback, min, max, clamp, positiveOnly)
            .ToString("R", CultureInfo.InvariantCulture);
        // Keep decimal settings unambiguously floating point in TOML.
        return text.Contains('.') || text.Contains('E') || text.Contains('e') ? text : text + ".0";
    }

    private static string Quote(string value)
    {
        return "\"" + value.Replace("\\", "\\\\").Replace("\"", "\\\"") + "\"";
    }

    private static string Unquote(string value)
    {
        value = value.Trim();
        if (value.Length >= 2 && value[0] == '"' && value[^1] == '"')
            return value.Substring(1, value.Length - 2).Replace("\\\"", "\"").Replace("\\\\", "\\");
        if (value.Length >= 2 && value[0] == '\'' && value[^1] == '\'')
            return value.Substring(1, value.Length - 2);  // TOML literal string (no escapes)
        return value;
    }
}
