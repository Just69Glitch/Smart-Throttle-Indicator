using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text.RegularExpressions;

namespace SmartThrottleInstaller
{
internal sealed class InstallationHealth
{
    internal string Summary, Details;
    internal SmartThrottleOption Option;
    internal bool LocalHudDetected;
    public override string ToString()
    {
        return Summary;
    }
}
internal sealed class InstallerService
{
    internal const string SupportedHash = "055ec5343d53bd427de54b06eca74937f0d348dbb0c5d71862edddcf45e2db66";
    readonly Dictionary<string, byte[]> payload;
    readonly bool pluginOnly;
    readonly Func<string, bool> supports;
    readonly Func<bool> running;
    readonly Action<string, string> publish;
    internal InstallerService(Dictionary<string, byte[]> payload, Func<string, bool> supports,
                              Func<bool> running, Action<string, string> publish, bool pluginOnly = false)
    {
        this.payload = payload;
        this.pluginOnly = pluginOnly;
        this.supports = supports;
        this.running = running;
        this.publish = publish ?? delegate(string source, string destination)
        {
            File.Copy(source, destination, true);
        };
    }
    internal static bool IsSupported(string executable)
    {
        using (var stream = File.OpenRead(executable)) using (var sha = SHA256.Create())
        {
            return String.Equals(BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", ""),
                                 SupportedHash, StringComparison.OrdinalIgnoreCase);
        }
    }
    internal static bool IsGameRunning()
    {
        foreach (Process process in Process.GetProcessesByName("eurotrucks2"))
        {
            using (process)
            {
                return true;
            }
        }
        return false;
    }
    static string CanonicalRoot(string root)
    {
        if (String.IsNullOrWhiteSpace(root))
            throw new InvalidOperationException("Choose both the game folder and ETS2 user folder.");
        return Path.GetFullPath(root.Trim())
            .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
    }
    static bool Inside(string path, string root)
    {
        return String.Equals(path, root, StringComparison.OrdinalIgnoreCase) ||
               path.StartsWith(root + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase);
    }
    sealed class Entry
    {
        internal string Destination, Stage;
        internal byte[] Before;
        internal bool Config, Attempted;
    }
    internal void Install(string gameRoot, string userHome)
    {
        string game = CanonicalRoot(gameRoot), home = pluginOnly ? null : CanonicalRoot(userHome);
        if (!pluginOnly && (Inside(game, home) || Inside(home, game)))
            throw new InvalidOperationException(
                "The game and ETS2 user folders must be separate and must not contain each other.");
        string exe = Path.Combine(game, "bin", "win_x64", "eurotrucks2.exe");
        if (!File.Exists(exe))
            throw new InvalidOperationException(
                "That game folder does not contain bin\\win_x64\\eurotrucks2.exe. Choose the Euro Truck " +
                "Simulator 2 installation folder.");
        if (!pluginOnly && !Directory.Exists(home))
            throw new InvalidOperationException(
                "The ETS2 user folder does not exist. Start the game once, or choose the existing folder " +
                "containing your ETS2 profiles and settings.");
        ReparseSafety.CheckLinks(exe);
        if (!pluginOnly)
            ReparseSafety.CheckLinks(home);
        if (running())
            throw new InvalidOperationException("Close Euro Truck Simulator 2 before installing or " +
                                                "updating. The installer will never close the game for you.");
        if (!supports(exe))
            throw new InvalidOperationException("This game version is unsupported. This release requires " +
                                                "ETS2 1.62.3.3s. No files were installed.");
        var entries = new List<Entry> {
            new Entry { Destination = Path.Combine(game, "bin", "win_x64", "plugins",
                                                   "double_throttle_indicator.dll") },
            new Entry { Destination =
                            Path.Combine(game, "bin", "win_x64", "plugins", "double_throttle_indicator.ini"),
                        Config = true }
        };
        if (!pluginOnly)
            entries.Insert(1, new Entry { Destination = Mod(home) });
        foreach (Entry entry in entries)
        {
            ReparseSafety.CheckLinks(entry.Destination);
            ReparseSafety.CheckLinks(entry.Destination + ".previous");
        }
        var createdDirs = new List<string>();
        try
        {
            foreach (Entry entry in entries)
            {
                if (entry.Config && File.Exists(entry.Destination))
                    continue;
                string directory = Path.GetDirectoryName(entry.Destination);
                if (!Directory.Exists(directory))
                {
                    Directory.CreateDirectory(directory);
                    createdDirs.Add(directory);
                }
                entry.Before = File.Exists(entry.Destination) ? File.ReadAllBytes(entry.Destination) : null;
                entry.Stage = entry.Destination + ".stage-" + Guid.NewGuid().ToString("N");
                File.WriteAllBytes(
                    entry.Stage,
                    payload[entry.Config ? "ini" : Path.GetExtension(entry.Destination).Substring(1)]);
            }
            if (running())
                throw new InvalidOperationException(
                    "Close Euro Truck Simulator 2 before installing or updating.");
            if (!supports(exe))
                throw new InvalidOperationException(
                    "The game executable changed during installation. No files were installed.");
            foreach (Entry entry in entries.Where(x => x.Stage != null && !x.Config && x.Before != null))
                File.Copy(entry.Destination, entry.Destination + ".previous", true);
            foreach (Entry entry in entries.Where(x => x.Stage != null))
            {
                if (running())
                    throw new InvalidOperationException(
                        "Euro Truck Simulator 2 started during installation. Close it, then retry.");
                ReparseSafety.CheckLinks(entry.Destination);
                if (entry.Config)
                {
                    if (File.Exists(entry.Destination))
                        continue;
                    // Move cannot overwrite a configuration created after our first check.
                    try
                    {
                        File.Move(entry.Stage, entry.Destination);
                        entry.Attempted = true;
                    }
                    catch (IOException)
                    {
                        if (!File.Exists(entry.Destination))
                            throw;
                    }
                }
                else
                {
                    entry.Attempted = true;
                    publish(entry.Stage, entry.Destination);
                }
            }
        }
        catch (Exception failure)
        {
            var rollbackErrors = new List<string>();
            foreach (Entry entry in entries.Where(x => x.Attempted).Reverse())
            {
                try
                {
                    if (entry.Before == null)
                    {
                        if (File.Exists(entry.Destination))
                            File.Delete(entry.Destination);
                    }
                    else
                        File.WriteAllBytes(entry.Destination, entry.Before);
                }
                catch (Exception rollback)
                {
                    rollbackErrors.Add(entry.Destination + ": " + rollback.Message);
                }
            }
            if (rollbackErrors.Count > 0)
                throw new IOException("Installation failed: " + failure.Message +
                                          ("\r\nSome files could not be restored. Previous DLL/SCS files " +
                                           "are saved beside them with .previous appended:\r\n") +
                                          String.Join("\r\n", rollbackErrors),
                                      failure);
            throw;
        }
        finally
        {
            foreach (Entry entry in entries)
                if (entry.Stage != null)
                {
                    try
                    {
                        if (File.Exists(entry.Stage))
                            File.Delete(entry.Stage);
                    }
                    catch (IOException)
                    {
                    }
                    catch (UnauthorizedAccessException)
                    {
                    }
                }
            foreach (string directory in createdDirs.AsEnumerable().Reverse())
            {
                try
                {
                    if (Directory.Exists(directory) && !Directory.EnumerateFileSystemEntries(directory).Any())
                        Directory.Delete(directory);
                }
                catch (IOException)
                {
                }
                catch (UnauthorizedAccessException)
                {
                }
            }
        }
    }
    static string Plugin(string game, string extension)
    {
        return Path.Combine(game, "bin", "win_x64", "plugins", "double_throttle_indicator." + extension);
    }
    static string Mod(string home)
    {
        return Path.Combine(home, "mod", "double_throttle_indicator.scs");
    }
    internal void Repair(string game, string home)
    {
        Install(game, home);
    }
    sealed class RemovalEntry
    {
        internal string Destination, Quarantine;
        internal byte[] Before;
        internal FileAttributes Attributes;
        internal bool Moved;
    }
    internal void Remove(string gameRoot, string userHome)
    {
        string game = CanonicalRoot(gameRoot), home = pluginOnly ? null : CanonicalRoot(userHome);
        if (!pluginOnly && (Inside(game, home) || Inside(home, game)))
            throw new InvalidOperationException("The game and ETS2 user folders must be separate.");
        if (!File.Exists(Path.Combine(game, "bin", "win_x64", "eurotrucks2.exe")) ||
            (!pluginOnly && !Directory.Exists(home)))
            throw new InvalidOperationException(pluginOnly ? "Choose the existing game folder first."
                : "Choose the existing game and ETS2 data folders first.");
        var owned = new List<string> { Plugin(game, "dll"), Plugin(game, "dll") + ".previous",
                                       Plugin(game, "log") };
        if (!pluginOnly)
            owned.InsertRange(2, new[] { Mod(home), Mod(home) + ".previous" });
        foreach (string path in owned)
            ReparseSafety.CheckLinks(path);
        if (running())
            throw new InvalidOperationException("Close Euro Truck Simulator 2 before uninstalling.");
        var entries = new List<RemovalEntry>();
        foreach (string path in owned)
        {
            if (!File.Exists(path))
                continue;
            // Retain original bytes and attributes until every quarantine deletion commits.
            // A late delete failure can otherwise lose files whose quarantine was deleted first.
            entries.Add(new RemovalEntry { Destination = path,
                                           Quarantine = path + ".remove-" + Guid.NewGuid().ToString("N"),
                                           Before = File.ReadAllBytes(path),
                                           Attributes = File.GetAttributes(path) });
        }
        try
        {
            foreach (RemovalEntry entry in entries)
            {
                if (running())
                    throw new InvalidOperationException(
                        "Euro Truck Simulator 2 started. Close it, then uninstall again.");
                ReparseSafety.CheckLinks(entry.Destination);
                ReparseSafety.CheckLinks(entry.Quarantine);
                File.Move(entry.Destination, entry.Quarantine);
                entry.Moved = true;
            }
            foreach (RemovalEntry entry in entries)
            {
                if (running())
                    throw new InvalidOperationException(
                        "Euro Truck Simulator 2 started. Close it, then uninstall again.");
                ReparseSafety.CheckLinks(entry.Quarantine);
                File.Delete(entry.Quarantine);
            }
        }
        catch (Exception failure)
        {
            var rollbackErrors = new List<string>();
            foreach (RemovalEntry entry in entries.Where(x => x.Moved).Reverse())
            {
                try
                {
                    ReparseSafety.CheckLinks(entry.Destination);
                    ReparseSafety.CheckLinks(entry.Quarantine);
                    if (File.Exists(entry.Quarantine))
                    {
                        if (File.Exists(entry.Destination))
                            File.Delete(entry.Destination);
                        File.Move(entry.Quarantine, entry.Destination);
                    }
                    else
                    {
                        File.WriteAllBytes(entry.Destination, entry.Before);
                        File.SetAttributes(entry.Destination, entry.Attributes);
                    }
                }
                catch (Exception rollback)
                {
                    rollbackErrors.Add(entry.Destination + ": " + rollback.Message);
                }
            }
            if (rollbackErrors.Count > 0)
                throw new IOException(
                    "Uninstall failed and some indicator files could not be restored. Remaining .remove- " +
                        "files beside the originals contain recoverable files. Close ETS2 and programs " +
                        "using " + "these files before retrying:\r\n" + String.Join("\r\n", rollbackErrors),
                    failure);
            string message =
                "Uninstall did not complete. Your indicator files were restored. " + failure.Message;
            if (failure is InvalidOperationException)
                throw new InvalidOperationException(message, failure);
            throw new IOException(message, failure);
        }
    }
    static bool ValidIni(string path)
    {
        string text = GameSettings.ReadPlain(path, 65536), section = "";
        foreach (string raw in text.Split('\n'))
        {
            string line = raw.Trim();
            if (line.Length == 0 || line[0] == ';' || line[0] == '#')
                continue;
            if (line.StartsWith("[") && line.EndsWith("]"))
            {
                section = line.Substring(1, line.Length - 2).Trim().ToLowerInvariant();
                continue;
            }
            int equal = line.IndexOf('=');
            if (equal < 0)
                continue;
            string key = line.Substring(0, equal).Trim().ToLowerInvariant(),
                   value = line.Substring(equal + 1).Trim();
            value = Regex.Replace(value, "\\s+;.*$", "").Trim();
            string lower = value.ToLowerInvariant();
            if ((section == "indicator" && key == "enabled") ||
                (section == "diagnostics" && key == "verbose_logging"))
            {
                if (lower != "true" && lower != "false" && lower != "0" && lower != "1")
                    return false;
            }
            if (section != "indicator")
                continue;
            if (key == "inactive" && lower != "hide" && lower != "gray")
                return false;
            if ((key == "active_color" || key == "inactive_color") &&
                !Regex.IsMatch(value, "\\A#[0-9a-fA-F]{6}\\z"))
                return false;
            if (key == "opacity")
            {
                int percent;
                if (!Regex.IsMatch(value, "\\A[0-9]{1,3}\\z") || !Int32.TryParse(value, out percent) ||
                    percent > 100)
                    return false;
            }
        }
        return true;
    }
    internal InstallationHealth Check(string gameRoot, string userHome)
    {
        var result = new InstallationHealth {
            Option = Directory.Exists(userHome) ? GameSettings.ReadSmartThrottle(userHome)
                                               : SmartThrottleOption.Unknown,
            LocalHudDetected = pluginOnly && Directory.Exists(userHome) && File.Exists(Mod(userHome))
        };
        var issues = new List<string>();
        try
        {
            string game = CanonicalRoot(gameRoot), home = pluginOnly ? null : CanonicalRoot(userHome),
                   exe = Path.Combine(game, "bin", "win_x64", "eurotrucks2.exe");
            ReparseSafety.CheckLinks(exe);
            if (!pluginOnly)
                ReparseSafety.CheckLinks(home);
            if (!File.Exists(exe))
                issues.Add("Game folder was not found.");
            else if (!supports(exe))
                issues.Add("Game version is unsupported.");
            int present = 0;
            var files = new List<string[]> { new[] { Plugin(game, "dll"), "dll" } };
            if (!pluginOnly)
                files.Add(new[] { Mod(home), "scs" });
            foreach (string[] pair in files)
            {
                ReparseSafety.CheckLinks(pair[0]);
                if (!File.Exists(pair[0]))
                    issues.Add("Missing " + Path.GetFileName(pair[0]) + "; repair is needed.");
                else
                {
                    present++;
                    using (var stream = File.OpenRead(pair[0])) using (
                        var sha = SHA256.Create()) if (!sha.ComputeHash(stream)
                                                            .SequenceEqual(sha.ComputeHash(payload[pair[1]])))
                        issues.Add("Changed " + Path.GetFileName(pair[0]) + "; repair is needed.");
                }
            }
            try
            {
                if (!ValidIni(Plugin(game, "ini")))
                    issues.Add("Indicator settings contain invalid values; open Settings to review them.");
            }
            catch (IOException)
            {
                issues.Add(
                    "Indicator settings are missing or unreadable; repair can create missing settings.");
            }
            catch (UnauthorizedAccessException)
            {
                issues.Add("Indicator settings are unreadable.");
            }
            if (issues.Count == 0)
                result.Summary = "Installed and up to date";
            else if (issues.Any(x => x.Contains("unsupported")))
                result.Summary = "Game version is unsupported";
            else if (present == 0)
                result.Summary = "Not installed";
            else if (issues.Any(x => x.Contains("settings")))
                result.Summary = "Installed; check settings or repair";
            else if (present == (pluginOnly ? 1 : 2))
                result.Summary = "Update or repair available";
            else
                result.Summary = "Installation needs repair";
        }
        catch (Exception error)
        {
            if (!(error is IOException || error is UnauthorizedAccessException ||
                  error is InvalidOperationException || error is ArgumentException))
                throw;
            issues.Add(error.Message);
            result.Summary = "Installation could not be checked";
        }
        result.Details = issues.Count == 0 ? "Game version, indicator files and settings are OK."
                                           : String.Join("\r\n", issues);
        if (pluginOnly)
            result.Details += "\r\nWorkshop plugin only: subscribe to and enable the Workshop HUD in your " +
                              "career's Mod Manager.";
        if (result.LocalHudDetected)
            result.Details += "\r\nA duplicate local HUD package was found. Disable the local Smart Throttle " +
                              "Indicator package in Mod Manager when using the Workshop HUD. " +
                              "This installer leaves it unchanged.";
        result.Details += "\r\nSmart Throttle Control: " + result.Option +
                          ". This is a profile setting, not the currently engaged state.";
        return result;
    }
}
}
