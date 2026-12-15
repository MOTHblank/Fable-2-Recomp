using System.IO;
using System.Security.Cryptography;
using Fable2Launcher.Constants;

namespace Fable2Launcher;

public sealed record GameCompatibility(string Label, string Message, bool Supported, string? Profile = null);

public static class GameCompatibilityInspector
{
    public static GameCompatibility Inspect(string directory) =>
        InspectCore(directory, null, CancellationToken.None);

    public static Task<GameCompatibility> InspectAsync(string directory,
        IProgress<int>? progress = null, CancellationToken cancellationToken = default) =>
        Task.Run(() => InspectCore(directory, progress, cancellationToken), cancellationToken);

    private static GameCompatibility InspectCore(string directory,
        IProgress<int>? progress, CancellationToken cancellationToken)
    {
        cancellationToken.ThrowIfCancellationRequested();
        string xex = Path.Combine(directory, "default.xex");
        if (!File.Exists(xex))
            return new("Content missing", "default.xex is missing here. Use Extract from ISO to add your game disc.", false);

        using FileStream input = File.OpenRead(xex);
        using IncrementalHash sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        byte[] buffer = new byte[1024 * 1024];
        long length = input.Length;
        long processed = 0;
        int lastPercent = 0;
        progress?.Report(0);
        while (true)
        {
            cancellationToken.ThrowIfCancellationRequested();
            int read = input.Read(buffer, 0, buffer.Length);
            if (read == 0) break;
            sha.AppendData(buffer, 0, read);
            processed += read;
            // Reserve 100% for successful completion of the full hash.
            int percent = length == 0 ? 0 : (int)Math.Min(99, processed * 100.0 / length);
            if (percent != lastPercent)
            {
                progress?.Report(percent);
                lastPercent = percent;
            }
        }
        cancellationToken.ThrowIfCancellationRequested();
        string hash = Convert.ToHexString(sha.GetHashAndReset()).ToLowerInvariant();
        GameCompatibility result = Classify(hash,
            path => File.Exists(Path.Combine(directory, path)),
            path => Directory.Exists(Path.Combine(directory, path)));
        cancellationToken.ThrowIfCancellationRequested();
        progress?.Report(100);
        return result;
    }

    /// <summary>
    /// Hash-only gate for disc extraction: is this default.xex a build this
    /// recompile supports? Only the XEX hash is known before extraction, so
    /// content markers are not checked here — Inspect() verifies them once
    /// the files exist.
    /// </summary>
    public static (bool Ok, string Message) CheckHash(string hash)
    {
        foreach (GameVersion version in GameVersions.All)
        {
            if (!string.Equals(hash, version.Hash, StringComparison.OrdinalIgnoreCase)) continue;
            if (!version.Compatible)
                return (false, version.Reason);
            if (version.CodeGroup != GameVersions.CodeGroup)
                return (false, version.Name + " detected, but this executable's guest-code group is not compiled into this build.");
            return (true, version.Name);
        }
        return (false, "Unknown default.xex SHA-256: " + hash +
            " This project only accepts validated builds, so nothing was extracted.");
    }

    // Pure, catalogue-driven classification; tests supply marker predicates.
    // Adding a validated locale does not require a new hash/locale if-branch.
    public static GameCompatibility Classify(string hash, Func<string, bool> hasFile,
        Func<string, bool> hasDirectory, IReadOnlyList<GameVersion>? versions = null)
    {
        foreach (GameVersion version in versions ?? GameVersions.All)
        {
            if (!string.Equals(hash, version.Hash, StringComparison.OrdinalIgnoreCase)) continue;
            if (!version.Compatible)
                return new(version.Name + " detected", version.Reason, false);
            if (version.CodeGroup != GameVersions.CodeGroup)
                return new(version.Name + " detected",
                    "This executable's guest-code group is not compiled into this build.", false);
            bool hasRejectionRule = version.RejectFiles.Length + version.RejectDirectories.Length > 0;
            if (hasRejectionRule && version.RejectFiles.All(hasFile) &&
                version.RejectDirectories.All(hasDirectory))
                return new("Mixed files detected",
                    "This XEX is paired with incompatible retail/TU1 content. Use a complete matching dump.", false);
            if (!version.RequiredFiles.All(hasFile))
                return new("Incomplete " + version.Name + " files",
                    "Required content or localization is missing. Re-extract a complete matching ISO.", false);
            return new(version.Name + " detected", version.Reason, true, version.Id);
        }
        return new("Unknown XEX build", $"Unknown default.xex SHA-256: {hash}", false);
    }
}
