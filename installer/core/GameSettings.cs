using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace SmartThrottleInstaller
{
internal enum SmartThrottleOption
{
    Unknown,
    On,
    Off,
    Mixed
}
internal static class GameSettings
{
    // Profiles may contain binary/encrypted data. Only bounded, plain config.cfg files count.
    internal static string ReadPlain(string path, int limit)
    {
        ReparseSafety.CheckLinks(path);
        using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read,
                                           FileShare.ReadWrite | FileShare.Delete))
        {
            if (stream.Length > limit)
                throw new IOException("Settings file is too large.");
            byte[] bytes = new byte[limit + 1];
            int count = 0, read;
            while (count < bytes.Length && (read = stream.Read(bytes, count, bytes.Length - count)) > 0)
                count += read;
            if (count > limit)
                throw new IOException("Settings file is too large.");
            string text = new UTF8Encoding(false, true).GetString(bytes, 0, count).TrimStart('\uFEFF');
            if (text.IndexOf('\0') >= 0)
                throw new IOException("Settings are not plain text.");
            return text;
        }
    }
    static string Value(string text, string key)
    {
        var matches = Regex.Matches(text, "^\\s*uset\\s+" + Regex.Escape(key) + "\\s+\"([^\"\\r\\n]*)\"\\s*$",
                                    RegexOptions.Multiline);
        return matches.Count == 1 ? matches[0].Groups[1].Value : null;
    }
    static SmartThrottleOption Profile(string path)
    {
        try
        {
            string value =
                Value(ReadPlain(Path.Combine(path, "config.cfg"), 1024 * 1024), "g_throttle_double_tap");
            return value == "2"                   ? SmartThrottleOption.On
                   : value == "0" || value == "1" ? SmartThrottleOption.Off
                                                  : SmartThrottleOption.Unknown;
        }
        catch (IOException)
        {
            return SmartThrottleOption.Unknown;
        }
        catch (UnauthorizedAccessException)
        {
            return SmartThrottleOption.Unknown;
        }
        catch (ArgumentException)
        {
            return SmartThrottleOption.Unknown;
        }
        catch (InvalidOperationException)
        {
            return SmartThrottleOption.Unknown;
        }
    }
    internal static SmartThrottleOption ReadSmartThrottle(string home)
    {
        return ReadWithSteamRoots(home, SteamDiscovery.DefaultSteamRoots());
    }
    static SmartThrottleOption Agreement(IEnumerable<SmartThrottleOption> options)
    {
        var values = options.ToArray();
        if (values.Length == 0 || values.Any(v => v == SmartThrottleOption.Unknown))
            return SmartThrottleOption.Unknown;
        return values.All(v => v == values[0]) ? values[0] : SmartThrottleOption.Mixed;
    }
    static SmartThrottleOption CloudProfile(string profile, IEnumerable<string> steamRoots)
    {
        // Cloud config is sometimes cached only in Steam userdata. Match this career exactly;
        // never choose an account by timestamp or read credentials/account metadata.
        string name = Path.GetFileName(profile);
        if (!Regex.IsMatch(name, "\\A[0-9a-fA-F]{2,256}\\z"))
            return SmartThrottleOption.Unknown;
        var values = new List<SmartThrottleOption>();
        int roots = 0, accounts = 0;
        foreach (string root in steamRoots.Distinct(StringComparer.OrdinalIgnoreCase))
        {
            if (++roots > 16)
                return SmartThrottleOption.Unknown;
            string users = Path.Combine(root, "userdata");
            ReparseSafety.CheckLinks(users);
            if (!Directory.Exists(users))
                continue;
            foreach (string account in Directory.EnumerateDirectories(users))
            {
                if (++accounts > 128)
                    return SmartThrottleOption.Unknown;
                if (!Regex.IsMatch(Path.GetFileName(account), "\\A[0-9]+\\z"))
                    continue;
                string cached = Path.Combine(account, "227300", "remote", "profiles", name);
                ReparseSafety.CheckLinks(cached);
                if (Directory.Exists(cached))
                    values.Add(Profile(cached));
            }
        }
        return Agreement(values);
    }
    internal static SmartThrottleOption ReadWithSteamRoots(string home, IEnumerable<string> steamRoots)
    {
        try
        {
            string last = null, rootConfig = Path.Combine(home, "config.cfg");
            if (File.Exists(rootConfig))
                last = Value(ReadPlain(rootConfig, 1024 * 1024), "g_last_profile");
            if (last != null && !Regex.IsMatch(last, "\\A[0-9a-fA-F]{2,256}\\z"))
                return SmartThrottleOption.Unknown;
            var profiles = new List<string>();
            int examined = 0;
            foreach (string group in new[] { "profiles", "steam_profiles" })
            {
                string folder = Path.Combine(home, group);
                ReparseSafety.CheckLinks(folder);
                if (!Directory.Exists(folder))
                    continue;
                if (last != null)
                {
                    string selected = Path.Combine(folder, last);
                    ReparseSafety.CheckLinks(selected);
                    if (Directory.Exists(selected) && (group != "profiles" || HasLocalCareer(selected)))
                        profiles.Add(selected);
                }
                else
                    foreach (string profile in Directory.EnumerateDirectories(folder))
                    {
                        if (++examined > 128)
                            return SmartThrottleOption.Unknown;
                        ReparseSafety.CheckLinks(profile);
                        // ETS2 can leave a local folder containing only generated gearbox layouts.
                        // A saved local career has config, profile metadata or a save directory.
                        if (group == "profiles" && !HasLocalCareer(profile))
                            continue;
                        profiles.Add(profile);
                    }
            }
            if (profiles.Count == 0)
                return SmartThrottleOption.Unknown;
            return Agreement(profiles.Select(
                profile => String.Equals(Path.GetFileName(Path.GetDirectoryName(profile)), "steam_profiles",
                                         StringComparison.OrdinalIgnoreCase) &&
                                   !File.Exists(Path.Combine(profile, "config.cfg"))
                               ? CloudProfile(profile, steamRoots)
                               : Profile(profile)));
        }
        catch (IOException)
        {
            return SmartThrottleOption.Unknown;
        }
        catch (UnauthorizedAccessException)
        {
            return SmartThrottleOption.Unknown;
        }
        catch (ArgumentException)
        {
            return SmartThrottleOption.Unknown;
        }
        catch (InvalidOperationException)
        {
            return SmartThrottleOption.Unknown;
        }
    }
    static bool HasLocalCareer(string profile)
    {
        return File.Exists(Path.Combine(profile, "config.cfg")) ||
               File.Exists(Path.Combine(profile, "profile.sii")) || HasSave(profile);
    }
    static bool HasSave(string profile)
    {
        string folder = Path.Combine(profile, "save");
        ReparseSafety.CheckLinks(folder);
        if (!Directory.Exists(folder))
            return false;
        int count = 0;
        foreach (string save in Directory.EnumerateDirectories(folder))
        {
            if (++count > 128)
                return true; // Treat excessive data as a career with unknown settings.
            ReparseSafety.CheckLinks(save);
            if (File.Exists(Path.Combine(save, "game.sii")) || File.Exists(Path.Combine(save, "info.sii")))
                return true;
        }
        return false;
    }
}
}
