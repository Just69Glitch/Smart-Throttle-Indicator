using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Reflection;
using SmartThrottleInstaller;

internal static class InstallerTests
{
    static int failures;
    static string root;
    static int fixtureCount;
    static void Main()
    {
        // Keep fixture paths below legacy .NET limits, even in a deeply nested source checkout.
        root = Path.Combine(Path.GetTempPath(), "dti-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        Test("VDF handles escaped paths, spaces and multiple libraries", VdfLibraries);
        Test("Steam detection requires manifest and real executable", SteamDetection);
        Test("install creates only expected files and preserves existing configuration",
             InstallsPreservingConfig);
        Test("new install creates default configuration", CreatesConfig);
        Test("unsupported executable stops before any writes", UnsupportedStops);
        Test("running game stops before any writes", RunningStops);
        Test("invalid and overlapping roots stop before any writes", InvalidRoots);
        Test("partial publish failure restores replaced files", Rollback);
        Test("update keeps bounded previous file backups", Backups);
        Test("OneDrive CLOUD and CLOUD_n tags do not redirect paths", CloudTags);
        Test("symlink junction and other name-surrogate tags redirect paths", RedirectTags);
        Test("native metadata inspection reads ordinary files and directories", MetadataInspection);
        Test("Smart Throttle Control distinguishes exact on off and invalid values", SettingValues);
        Test("Smart Throttle Control profiles must agree before reporting on", SettingAgreement);
        Test("last-used profile takes precedence and invalid selection stays unknown", LastUsedProfile);
        Test("Smart Throttle Control bounded reads reject oversized and excessive profiles", SettingBounds);
        Test("Steam Cloud cache is matched by profile and all accounts must agree", CloudSettings);
        Test("layout-only local folders are not treated as careers", NonCareerFolder);
        Test("health check detects payload corruption and bad configuration", Health);
        Test("repair restores payloads and preserves custom configuration", Repair);
        Test("uninstall removes only owned files after unsupported game update", Uninstall);
        Test("running game refuses repair and uninstall without writes", MaintenanceRunning);
        Test("uninstall delete failure restores every original owned file", UninstallRollback);
        Test("game starting during uninstall restores every original owned file", UninstallRunningRollback);
        Test("Workshop plugin installs checks repairs removes without an ETS2 data folder", PluginNoHome);
        Test("Workshop operations leave all local HUD and career files untouched", PluginScope);
        Test("Workshop repair restores DLL and preserves settings", PluginRepair);
        Test("Workshop publish failure rolls back DLL without touching local HUD", PluginRollback);
        Test("Workshop maintenance refuses a running game and unsupported install", PluginSafety);
        Test("Workshop uninstall rollback restores plugin files", PluginRemoveRollback);
        Console.WriteLine(failures == 0 ? "All installer tests passed."
                                        : failures + " installer test(s) failed.");
        Environment.ExitCode = failures == 0 ? 0 : 1;
    }
    static void Test(string name, Action test)
    {
        try
        {
            test();
            Console.WriteLine("PASS " + name);
        }
        catch (Exception e)
        {
            failures++;
            Console.WriteLine("FAIL " + name + ": " + e.Message);
        }
    }
    static void Assert(bool value, string message)
    {
        if (!value)
            throw new Exception(message);
    }
    static string Fixture()
    {
        string path = Path.Combine(
            root, (++fixtureCount).ToString("D3", System.Globalization.CultureInfo.InvariantCulture));
        Directory.CreateDirectory(path);
        return path;
    }
    static string Game(string baseDir)
    {
        string path = Path.Combine(baseDir, "game");
        Directory.CreateDirectory(Path.Combine(path, "bin", "win_x64"));
        File.WriteAllText(Path.Combine(path, "bin", "win_x64", "eurotrucks2.exe"), "fixture game");
        return path;
    }
    static string Home(string baseDir)
    {
        string path = Path.Combine(baseDir, "Euro Truck Simulator 2");
        Directory.CreateDirectory(path);
        return path;
    }
    static string Plugin(string game, string ext)
    {
        return Path.Combine(game, "bin", "win_x64", "plugins", "double_throttle_indicator." + ext);
    }
    static string Mod(string home)
    {
        return Path.Combine(home, "mod", "double_throttle_indicator.scs");
    }
    static Dictionary<string, byte[]> Payload()
    {
        return new Dictionary<string, byte[]> { { "dll", System.Text.Encoding.UTF8.GetBytes("new dll") },
                                                { "scs", System.Text.Encoding.UTF8.GetBytes("new scs") },
                                                { "ini",
                                                  System.Text.Encoding.UTF8.GetBytes("default ini") } };
    }
    static InstallerService Service(bool supported, bool running, Action<string, string> publish)
    {
        return new InstallerService(Payload(), delegate(string path) { return supported; },
                                    delegate { return running; }, publish);
    }
    static InstallerService Service()
    {
        return Service(true, false, null);
    }
    static void Fails(Action action)
    {
        bool failed = false;
        try
        {
            action();
        }
        catch (InvalidOperationException)
        {
            failed = true;
        }
        Assert(failed, "unsafe install was accepted");
    }
    static string[] Snapshot(string path)
    {
        return Directory.GetFiles(path, "*", SearchOption.AllDirectories)
            .Select(p => p.Substring(path.Length) + "=" + Convert.ToBase64String(File.ReadAllBytes(p)))
            .OrderBy(p => p)
            .ToArray();
    }
    static void Same(string[] a, string[] b)
    {
        Assert(a.SequenceEqual(b), "files changed despite refused operation");
    }
    static void VdfLibraries()
    {
        string vdf = "\"libraryfolders\" { // comment\n \"0\" { \"path\" \"C:\\\\Program Files " +
                     "(x86)\\\\Steam\" \"apps\" { \"227300\" \"123\" } } \"1\" { \"path\" \"F:\\\\Steam " +
                     "Library\" } \"2\" \"D:\\\\Legacy Steam\" }";
        string[] paths = SteamDiscovery.LibraryPaths(vdf).ToArray();
        Assert(paths.SequenceEqual(
                   new[] { @"C:\Program Files (x86)\Steam", @"F:\Steam Library", @"D:\Legacy Steam" }),
               "VDF paths were not parsed correctly");
    }
    static void SteamDetection()
    {
        string f = Fixture(), steam = Path.Combine(f, "Steam"), lib = Path.Combine(f, "Steam Library");
        Directory.CreateDirectory(Path.Combine(steam, "steamapps"));
        Directory.CreateDirectory(Path.Combine(lib, "steamapps", "common"));
        string game = Path.Combine(lib, "steamapps", "common", "Euro Truck Simulator 2");
        Directory.CreateDirectory(Path.Combine(game, "bin", "win_x64"));
        File.WriteAllText(Path.Combine(steam, "steamapps", "libraryfolders.vdf"),
                          "\"libraryfolders\" { \"1\" { \"path\" \"" + lib.Replace("\\", "\\\\") + "\" } }");
        File.WriteAllText(Path.Combine(lib, "steamapps", "appmanifest_227300.acf"),
                          "\"AppState\" { \"appid\" \"227300\" \"installdir\" \"Euro Truck Simulator 2\" }");
        Assert(!SteamDiscovery.Detect(new[] { steam }).Any(), "random folder accepted without executable");
        File.WriteAllText(Path.Combine(game, "bin", "win_x64", "eurotrucks2.exe"), "game");
        Assert(SteamDiscovery.Detect(new[] { steam }).SequenceEqual(new[] { game }),
               "installed game was not discovered in second library");
        File.WriteAllText(Path.Combine(lib, "steamapps", "appmanifest_227300.acf"),
                          "\"AppState\" { \"appid\" \"999\" \"installdir\" \"Euro Truck Simulator 2\" }");
        Assert(!SteamDiscovery.Detect(new[] { steam }).Any(), "unrelated manifest accepted");
    }
    static void InstallsPreservingConfig()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Directory.CreateDirectory(Path.GetDirectoryName(Plugin(game, "ini")));
        File.WriteAllText(Plugin(game, "ini"), "custom settings");
        Service().Install(game, home);
        Assert(File.ReadAllText(Plugin(game, "dll")) == "new dll", "DLL missing");
        Assert(File.ReadAllText(Mod(home)) == "new scs", "SCS missing");
        Assert(File.ReadAllText(Plugin(game, "ini")) == "custom settings", "existing config overwritten");
        Assert(Directory.GetFiles(f, "*", SearchOption.AllDirectories).Length == 4,
               "installer wrote unexpected files");
    }
    static void CreatesConfig()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Service().Install(game, home);
        Assert(File.ReadAllText(Plugin(game, "ini")) == "default ini", "default config missing");
    }
    static void UnsupportedStops()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        string[] before = Snapshot(f);
        Fails(delegate { Service(false, false, null).Install(game, home); });
        Same(before, Snapshot(f));
        Assert(!Directory.Exists(Path.GetDirectoryName(Plugin(game, "dll"))),
               "created plugin directory before validation");
    }
    static void RunningStops()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        string[] before = Snapshot(f);
        Fails(delegate { Service(true, true, null).Install(game, home); });
        Same(before, Snapshot(f));
    }
    static void InvalidRoots()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Fails(delegate { Service().Install(f, home); });
        Fails(delegate { Service().Install(game, Path.Combine(game, "userdata")); });
    }
    static void Rollback()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Directory.CreateDirectory(Path.GetDirectoryName(Plugin(game, "dll")));
        Directory.CreateDirectory(Path.GetDirectoryName(Mod(home)));
        File.WriteAllText(Plugin(game, "dll"), "old dll");
        File.WriteAllText(Mod(home), "old scs");
        File.WriteAllText(Plugin(game, "ini"), "my config");
        int copies = 0;
        bool failed = false;
        try
        {
            Service(true, false, delegate(string source, string dest) {
                copies++;
                if (copies == 2)
                    throw new IOException("injected publish failure");
                File.Copy(source, dest, true);
            }).Install(game, home);
        }
        catch (IOException)
        {
            failed = true;
        }
        Assert(failed, "injected write failure did not occur");
        Assert(File.ReadAllText(Plugin(game, "dll")) == "old dll", "DLL was not rolled back");
        Assert(File.ReadAllText(Mod(home)) == "old scs", "SCS was not rolled back");
        Assert(File.ReadAllText(Plugin(game, "ini")) == "my config", "configuration was changed");
        Assert(!Directory.GetFiles(f, "*.stage-*", SearchOption.AllDirectories).Any(),
               "temporary payload leaked");
    }
    static void MetadataInspection()
    {
        string folder = Fixture(), file = Path.Combine(folder, "metadata-only.txt");
        File.WriteAllText(file, "unchanged content");
        Assert(ReparseSafety.GetReparseTag(folder) == 0, "ordinary folder reported a reparse tag");
        Assert(ReparseSafety.GetReparseTag(file) == 0, "ordinary file reported a reparse tag");
        Assert(File.ReadAllText(file) == "unchanged content", "metadata query changed file content");
    }
    static void CloudTags()
    {
        for (uint variant = 0; variant < 16; variant++)
            Assert(!ReparseSafety.IsRedirectTag(0x9000001Au + (variant << 12)),
                   "OneDrive cloud placeholder was rejected");
        Assert(!ReparseSafety.IsRedirectTag(0x80000015u), "file placeholder was rejected");
        Assert(!ReparseSafety.IsRedirectTag(0x80000021u), "OneDrive placeholder was rejected");
    }
    static void RedirectTags()
    {
        Assert(ReparseSafety.IsRedirectTag(0xA0000003u), "directory junction was allowed");
        Assert(ReparseSafety.IsRedirectTag(0xA000000Cu), "symbolic link was allowed");
        Assert(ReparseSafety.IsRedirectTag(0xA0001234u), "unknown name-surrogate tag was allowed");
    }
    static void Backups()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Service().Install(game, home);
        File.WriteAllText(Plugin(game, "dll"), "old dll");
        File.WriteAllText(Mod(home), "old scs");
        Service().Install(game, home);
        Assert(File.ReadAllText(Plugin(game, "dll") + ".previous") == "old dll", "DLL backup missing");
        Assert(File.ReadAllText(Mod(home) + ".previous") == "old scs", "SCS backup missing");
        Service().Install(game, home);
        Assert(Directory.GetFiles(f, "*.previous", SearchOption.AllDirectories).Length == 2,
               "backups grew without bound");
    }
    static object Api(string type, string method, object target, params object[] args)
    {
        Type found = typeof(InstallerService).Assembly.GetType("SmartThrottleInstaller." + type);
        Assert(found != null, "missing " + type + " behavior");
        MethodInfo call =
            found.GetMethod(method, BindingFlags.Static | BindingFlags.Instance | BindingFlags.NonPublic);
        Assert(call != null, "missing " + method + " behavior");
        try
        {
            return call.Invoke(target, args);
        }
        catch (TargetInvocationException error)
        {
            throw error.InnerException;
        }
    }
    static string Setting(string home)
    {
        return Api("GameSettings", "ReadSmartThrottle", null, home).ToString();
    }
    static void Profile(string home, string group, string name, string value)
    {
        string folder = Path.Combine(home, group, name);
        Directory.CreateDirectory(folder);
        File.WriteAllText(Path.Combine(folder, "config.cfg"),
                          "uset g_throttle_double_tap \"" + value + "\"\n");
    }
    static void SettingValues()
    {
        string home = Home(Fixture());
        Assert(Setting(home) == "Unknown", "missing profile reported a value");
        foreach (string[] pair in new[] { new[] { "2", "On" }, new[] { "0", "Off" }, new[] { "1", "Off" },
                                          new[] { "3", "Unknown" }, new[] { "true", "Unknown" },
                                          new[] { "2.0", "Unknown" } })
        {
            Profile(home, "profiles", "4141", pair[0]);
            Assert(Setting(home) == pair[1], "wrong interpretation for " + pair[0]);
        }
        File.WriteAllText(Path.Combine(home, "profiles", "4141", "config.cfg"),
                          "uset g_throttle_double_tap_extra \"2\"\n");
        Assert(Setting(home) == "Unknown", "similar key accepted");
    }
    static void SettingAgreement()
    {
        string home = Home(Fixture());
        Profile(home, "profiles", "4141", "2");
        Profile(home, "steam_profiles", "4242", "2");
        Assert(Setting(home) == "On", "agreeing profiles not on");
        Profile(home, "steam_profiles", "4242", "0");
        Assert(Setting(home) == "Mixed", "conflicting profiles reported a global value");
        Profile(home, "steam_profiles", "4242", "broken");
        Assert(Setting(home) == "Unknown", "unreadable profile ignored");
    }
    static void LastUsedProfile()
    {
        string home = Home(Fixture());
        Profile(home, "profiles", "4141", "2");
        Profile(home, "steam_profiles", "4242", "0");
        File.WriteAllText(Path.Combine(home, "config.cfg"), "uset g_last_profile \"4242\"\n");
        Assert(Setting(home) == "Off", "last-used profile did not take precedence");
        File.WriteAllText(Path.Combine(home, "config.cfg"), "uset g_last_profile \"../4141\"\n");
        Assert(Setting(home) == "Unknown", "invalid last-used profile accepted");
        File.WriteAllText(Path.Combine(home, "config.cfg"), "uset g_last_profile \"9999\"\n");
        Assert(Setting(home) == "Unknown", "missing last-used profile guessed from others");
    }
    static void SettingBounds()
    {
        string home = Home(Fixture());
        Profile(home, "profiles", "4141", "2");
        File.AppendAllText(Path.Combine(home, "profiles", "4141", "config.cfg"),
                           new string('x', 1024 * 1024));
        Assert(Setting(home) == "Unknown", "oversized config read as reliable");
        home = Home(Fixture());
        for (int i = 0; i < 129; i++)
            Profile(home, "profiles", i.ToString("X4"), "2");
        Assert(Setting(home) == "Unknown", "unbounded profile set accepted");
    }
    static void CloudSettings()
    {
        string fixture = Fixture(), home = Home(fixture), steam = Path.Combine(fixture, "steam");
        Directory.CreateDirectory(Path.Combine(home, "steam_profiles", "4141"));
        string account1 = Path.Combine(steam, "userdata", "123", "227300", "remote");
        string account2 = Path.Combine(steam, "userdata", "456", "227300", "remote");
        Profile(account1, "profiles", "9999", "2");
        Func<string> status = delegate
        {
            return Api("GameSettings", "ReadWithSteamRoots", null, home, new[] { steam }).ToString();
        };
        Assert(status() == "Unknown", "unrelated cached career used");
        Profile(account1, "profiles", "4141", "2");
        Assert(status() == "On", "matching cached career missed");
        Profile(account2, "profiles", "4141", "0");
        Assert(status() == "Mixed", "conflicting accounts guessed");
        Profile(account2, "profiles", "4141", "broken");
        Assert(status() == "Unknown", "invalid cached config ignored");
        Profile(home, "steam_profiles", "4141", "0");
        Assert(status() == "Off", "local cloud config should take precedence");
        Directory.CreateDirectory(Path.Combine(home, "profiles", "4141", "save"));
        File.WriteAllText(Path.Combine(home, "config.cfg"), "uset g_last_profile \"4141\"\n");
        Assert(status() == "Off", "selected layout-only local stub masked reliable cloud settings");
    }
    static void NonCareerFolder()
    {
        string home = Home(Fixture());
        Profile(home, "profiles", "4141", "2");
        Directory.CreateDirectory(Path.Combine(home, "profiles", "4242"));
        Directory.CreateDirectory(Path.Combine(home, "profiles", "4242", "save"));
        Assert(Setting(home) == "On", "empty generated folder counted as a career");
        File.WriteAllText(Path.Combine(home, "profiles", "4242", "profile.sii"), "encrypted career");
        Assert(Setting(home) == "Unknown", "career with missing config ignored");
    }
    static string Check(InstallerService service, string game, string home)
    {
        return Api("InstallerService", "Check", service, game, home).ToString();
    }
    static void Health()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Service().Install(game, home);
        File.WriteAllText(Plugin(game, "ini"),
                          "[Indicator]\nenabled=true\ninactive=hide\nactive_color=#FFB400\ninactive_color=#" +
                              "919191\nopacity=100\n[Diagnostics]\nverbose_logging=false\n");
        Assert(Check(Service(), game, home).StartsWith("Installed"), "healthy install not recognized");
        File.WriteAllText(Plugin(game, "dll"), "corrupt");
        Assert(Check(Service(), game, home).Contains("repair"), "corrupt DLL not detected");
        Service().Install(game, home);
        File.AppendAllText(Plugin(game, "ini"), "[Indicator]\nopacity=101\n");
        Assert(Check(Service(), game, home).Contains("settings"), "invalid settings not detected");
        Assert(Check(Service(false, false, null), game, home).Contains("unsupported"),
               "unsupported game not detected");
    }
    static void Repair()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Service().Install(game, home);
        File.WriteAllText(Plugin(game, "ini"), "custom settings");
        File.WriteAllText(Mod(home), "corrupt");
        Api("InstallerService", "Repair", Service(), game, home);
        Assert(File.ReadAllText(Mod(home)) == "new scs", "repair did not restore payload");
        Assert(File.ReadAllText(Plugin(game, "ini")) == "custom settings", "repair overwrote config");
    }
    static void Uninstall()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Service().Install(game, home);
        Service().Install(game, home);
        string other = Path.Combine(home, "mod", "another.scs");
        File.WriteAllText(other, "other mod");
        string save = Path.Combine(home, "profiles", "career", "save.sii");
        Directory.CreateDirectory(Path.GetDirectoryName(save));
        File.WriteAllText(save, "career save");
        File.WriteAllText(Plugin(game, "log"), "own log");
        Api("InstallerService", "Remove", Service(false, false, null), game, home);
        Assert(!File.Exists(Plugin(game, "dll")) && !File.Exists(Mod(home)), "owned payload remained");
        Assert(!File.Exists(Plugin(game, "dll") + ".previous") && !File.Exists(Mod(home) + ".previous"),
               "owned backups remained");
        Assert(!File.Exists(Plugin(game, "log")), "own log remained");
        Assert(File.ReadAllText(Plugin(game, "ini")) == "default ini", "config removed");
        Assert(File.ReadAllText(other) == "other mod" && File.ReadAllText(save) == "career save",
               "unrelated files changed");
    }
    static void MaintenanceRunning()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Service().Install(game, home);
        string[] before = Snapshot(f);
        Fails(delegate { Api("InstallerService", "Repair", Service(true, true, null), game, home); });
        Same(before, Snapshot(f));
        Fails(delegate { Api("InstallerService", "Remove", Service(false, true, null), game, home); });
        Same(before, Snapshot(f));
    }
    static void UninstallRollback()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Service().Install(game, home);
        Service().Install(game, home);
        string other = Path.Combine(home, "mod", "unrelated.scs");
        File.WriteAllText(other, "keep other mod");
        File.WriteAllText(Plugin(game, "ini"), "keep my settings");
        File.SetAttributes(Mod(home), File.GetAttributes(Mod(home)) | FileAttributes.ReadOnly);
        string[] before = Snapshot(f);
        bool failed = false;
        try
        {
            Service(false, false, null).Remove(game, home);
        }
        catch (IOException)
        {
            failed = true;
        }
        catch (UnauthorizedAccessException)
        {
            failed = true;
        }
        Assert(failed, "read-only SCS did not trigger the fixture failure");
        Same(before, Snapshot(f));
        Assert((File.GetAttributes(Mod(home)) & FileAttributes.ReadOnly) != 0,
               "original SCS attributes changed");
    }

    static InstallerService PluginService(Func<bool> running, Action<string, string> publish)
    {
        var payload = Payload();
        payload.Remove("scs");
        return new InstallerService(payload, delegate { return true; }, running, publish, true);
    }
    static InstallerService PluginService()
    {
        return PluginService(delegate { return false; }, null);
    }
    static void PluginNoHome()
    {
        foreach (string home in new[] { "", (string)null, Path.Combine(Fixture(), "missing") })
        {
            string f = Fixture(), game = Game(f);
            var service = PluginService();
            service.Install(game, home);
            Assert(File.ReadAllText(Plugin(game, "dll")) == "new dll", "plugin DLL missing");
            Assert(File.ReadAllText(Plugin(game, "ini")) == "default ini", "plugin INI missing");
            Assert(Directory.GetFiles(f, "*", SearchOption.AllDirectories).Length == 3,
                   "plugin install wrote files beyond DLL and INI");
            var health = service.Check(game, home);
            Assert(health.Summary == "Installed and up to date", "plugin health requires local HUD or data folder");
            Assert(health.Option == SmartThrottleOption.Unknown, "missing home guessed option status");
            service.Repair(game, home);
            service.Remove(game, home);
            Assert(!File.Exists(Plugin(game, "dll")), "plugin uninstall requires data folder");
            Assert(File.Exists(Plugin(game, "ini")), "uninstall removed settings");
            Assert(home == null || home.Length == 0 || !Directory.Exists(home), "plugin operation created data folder");
        }
    }
    static void PluginScope()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Directory.CreateDirectory(Path.GetDirectoryName(Mod(home)));
        File.WriteAllText(Mod(home), "local HUD must stay");
        File.WriteAllText(Mod(home) + ".previous", "local HUD backup must stay");
        Profile(home, "profiles", "4141", "2");
        string save = Path.Combine(home, "profiles", "4141", "save", "game.sii");
        Directory.CreateDirectory(Path.GetDirectoryName(save));
        File.WriteAllText(save, "career save must stay");
        string[] before = Snapshot(home);
        var service = PluginService();
        service.Install(game, home);
        service.Repair(game, home);
        var health = service.Check(game, home);
        Assert(health.Summary == "Installed and up to date", "local HUD mismatch affects plugin health");
        Assert(health.Option == SmartThrottleOption.On, "optional home option status was not read");
        Assert(health.Details.IndexOf("disable", StringComparison.OrdinalIgnoreCase) >= 0 &&
               health.Details.IndexOf("local", StringComparison.OrdinalIgnoreCase) >= 0,
               "duplicate local HUD guidance missing");
        service.Remove(game, home);
        Same(before, Snapshot(home));
    }
    static void PluginRepair()
    {
        string game = Game(Fixture());
        var service = PluginService();
        service.Install(game, "");
        File.WriteAllText(Plugin(game, "dll"), "damaged");
        File.WriteAllText(Plugin(game, "ini"), "[Indicator]\nopacity=42\n");
        Assert(service.Check(game, "").Summary.Contains("repair"), "damaged plugin not detected");
        service.Repair(game, "");
        Assert(File.ReadAllText(Plugin(game, "dll")) == "new dll", "plugin repair failed");
        Assert(File.ReadAllText(Plugin(game, "ini")) == "[Indicator]\nopacity=42\n", "plugin repair changed settings");
        Assert(File.ReadAllText(Plugin(game, "dll") + ".previous") == "damaged", "plugin backup missing");
        service.Remove(game, "");
        Assert(!File.Exists(Plugin(game, "dll") + ".previous"), "plugin backup remained after removal");
    }
    static void PluginRollback()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Directory.CreateDirectory(Path.GetDirectoryName(Plugin(game, "dll")));
        File.WriteAllText(Plugin(game, "dll"), "old plugin");
        File.WriteAllText(Plugin(game, "ini"), "my settings");
        Directory.CreateDirectory(Path.GetDirectoryName(Mod(home)));
        File.WriteAllText(Mod(home), "keep local HUD");
        string[] before = Snapshot(home);
        bool failed = false;
        try
        {
            PluginService(delegate { return false; }, delegate(string source, string destination) {
                File.Copy(source, destination, true);
                throw new IOException("injected partial publish failure");
            }).Install(game, home);
        }
        catch (IOException) { failed = true; }
        Assert(failed, "plugin publish failure was not exercised");
        Assert(File.ReadAllText(Plugin(game, "dll")) == "old plugin", "plugin DLL not rolled back");
        Assert(File.ReadAllText(Plugin(game, "ini")) == "my settings", "plugin rollback changed INI");
        Same(before, Snapshot(home));
        Assert(!Directory.GetFiles(f, "*.stage-*", SearchOption.AllDirectories).Any(), "plugin stage leaked");
    }
    static void PluginSafety()
    {
        string f = Fixture(), game = Game(f);
        PluginService().Install(game, "");
        string[] before = Snapshot(f);
        var running = PluginService(delegate { return true; }, null);
        Fails(delegate { running.Install(game, ""); });
        Fails(delegate { running.Repair(game, ""); });
        Fails(delegate { running.Remove(game, ""); });
        Same(before, Snapshot(f));
        var unsupported = new InstallerService(Payload(), delegate { return false; },
                                               delegate { return false; }, null, true);
        Fails(delegate { unsupported.Install(game, ""); });
        Fails(delegate { unsupported.Repair(game, ""); });
        Assert(unsupported.Check(game, "").Summary.Contains("unsupported"), "unsupported plugin game not detected");
        Same(before, Snapshot(f));
        unsupported.Remove(game, "");
        Assert(!File.Exists(Plugin(game, "dll")), "unsupported update prevented plugin removal");
        File.Delete(Path.Combine(game, "bin", "win_x64", "eurotrucks2.exe"));
        Fails(delegate { PluginService().Install(game, ""); });
    }
    static void PluginRemoveRollback()
    {
        string f = Fixture(), game = Game(f);
        PluginService().Install(game, "");
        PluginService().Install(game, "");
        string[] before = Snapshot(f);
        int checks = 0;
        var service = PluginService(delegate { return ++checks >= 3; }, null);
        Fails(delegate { service.Remove(game, ""); });
        Same(before, Snapshot(f));
        Assert(checks >= 3, "plugin removal did not exercise late game-start rollback");
    }

    static void UninstallRunningRollback()
    {
        string f = Fixture(), game = Game(f), home = Home(f);
        Service().Install(game, home);
        Service().Install(game, home);
        string other = Path.Combine(home, "mod", "unrelated.scs");
        File.WriteAllText(other, "keep other mod");
        File.WriteAllText(Plugin(game, "ini"), "keep my settings");
        string[] before = Snapshot(f);
        int runningChecks = 0;
        var service = new InstallerService(
            Payload(),
            delegate(string path) { throw new Exception("uninstall checked supported game hash"); },
            delegate { return ++runningChecks >= 3; }, null);
        Fails(delegate { service.Remove(game, home); });
        Same(before, Snapshot(f));
        Assert(runningChecks >= 3, "fixture did not start the game after the first affected file");
    }
}
