using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;

namespace SmartThrottleInstaller
{
internal sealed class InstallerWindow : Form
{
    readonly Label gameStatus = new Label { AutoSize = false, Text = "Looking for Euro Truck Simulator 2…" };
    readonly Label installation = new Label { AutoSize = false, Text = "Checking installation…" };
    readonly Label option = new Label { AutoSize = false, Text = "Smart Throttle Control: checking…" };
    readonly Label message = new Label { AutoSize = false, ForeColor = Color.FromArgb(80, 80, 80),
                                         Text = "Close ETS2 before installing." };
    readonly Button install = new Button { Text = "Install", Size = new Size(156, 40) };
    readonly LinkLabel more = new LinkLabel { Text = "More", AutoSize = true };
    readonly ContextMenuStrip menu = new ContextMenuStrip();
    string game = "", home = "";
    bool busy;
    readonly bool pluginOnly = BuildInfo.PluginOnly;
    readonly Icon brandIcon;

    internal InstallerWindow()
    {
        Text = pluginOnly ? "Smart Throttle Indicator - Workshop Plugin Setup"
                          : "Smart Throttle Indicator - Standalone Setup";
        using (var stream = new MemoryStream(Program.Resource("ui.icon"))) using (
            var loaded = new Icon(stream)) brandIcon = (Icon)loaded.Clone();
        Icon = brandIcon;
        Font = new Font("Segoe UI", 10F);
        AutoScaleMode = AutoScaleMode.Dpi;
        ClientSize = new Size(480, 370);
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = Color.White;
        var heading =
            new Label { Text = "Smart Throttle Indicator", Font = new Font("Segoe UI", 19F, FontStyle.Bold),
                        AutoSize = false, Location = new Point(24, 22), Size = new Size(438, 38) };
        var mode = new Label { AutoSize = false, Location = new Point(26, 64), Size = new Size(430, 38),
            Text = pluginOnly ? "Workshop plugin setup - DLL and settings only"
                              : "Standalone setup - local HUD, DLL and settings" };
        var footer = new Label { AutoSize = false, Location = new Point(26, 326), Size = new Size(430, 38),
            ForeColor = Color.FromArgb(80, 80, 80),
            Text = pluginOnly ? "Subscribe to and enable the Workshop HUD in Mod Manager."
                              : "Enable the local HUD package in your career's Mod Manager." };
        gameStatus.SetBounds(26, 110, 430, 25);
        installation.SetBounds(26, 137, 430, 25);
        option.SetBounds(26, 170, 430, 25);
        message.SetBounds(26, 209, 430, 60);
        install.Location = new Point(26, 276);
        more.Location = new Point(405, 287);
        Controls.AddRange(
            new Control[] { heading, mode, gameStatus, installation, option, message, install, more, footer });
        AddAction("Check installation", delegate { Check(true); });
        AddAction("Repair", delegate { Maintain("Repair"); });
        AddAction("Uninstall", delegate { Maintain("Uninstall"); });
        menu.Items.Add(new ToolStripSeparator());
        AddAction("Change game folder…", delegate {
            if (ChooseGame())
                Check(false);
        });
        AddAction(pluginOnly ? "Choose optional ETS2 data folder…" : "Change ETS2 data folder…", delegate {
            if (ChooseHome())
                Check(false);
        });
        AddAction("Detect folders again", Detect);
        menu.Items.Add(new ToolStripSeparator());
        AddAction("Open indicator settings", OpenSettings);
        AddAction("Readme and licenses", ShowDocuments);
        more.LinkClicked += delegate
        {
            if (!busy)
                menu.Show(more, new Point(0, more.Height));
        };
        install.Click += delegate
        {
            if (!GameFound())
            {
                if (ChooseGame())
                    Check(false);
                return;
            }
            if (!pluginOnly && !Directory.Exists(home))
            {
                if (ChooseHome())
                    Check(false);
                return;
            }
            Maintain("Install");
        };
        Shown += delegate
        {
            Detect();
        };
        FormClosing += delegate(object sender, FormClosingEventArgs args)
        {
            if (busy)
            {
                args.Cancel = true;
                message.Text = "Please wait for the current operation to finish.";
            }
        };
    }
    protected override void Dispose(bool disposing)
    {
        base.Dispose(disposing);
        if (disposing)
        {
            menu.Dispose();
            if (brandIcon != null)
                brandIcon.Dispose();
        }
    }
    void AddAction(string text, Action action)
    {
        menu.Items.Add(text, null, delegate {
            if (!busy)
                action();
        });
    }
    bool GameFound()
    {
        return !String.IsNullOrWhiteSpace(game) &&
               File.Exists(Path.Combine(game, "bin", "win_x64", "eurotrucks2.exe"));
    }
    void Busy(bool value)
    {
        busy = value;
        install.Enabled = !value;
        more.Enabled = !value;
        UseWaitCursor = value;
    }
    void Run(Func<object> work, Action<object> completed)
    {
        if (busy)
            return;
        Busy(true);
        var worker = new BackgroundWorker();
        worker.DoWork += delegate(object sender, DoWorkEventArgs args)
        {
            args.Result = work();
        };
        worker.RunWorkerCompleted += delegate(object sender, RunWorkerCompletedEventArgs args)
        {
            Busy(false);
            if (args.Error != null)
            {
                message.ForeColor = Color.Firebrick;
                message.Text = "Could not complete this step. Open More → Check installation for details.";
                MessageBox.Show(this,
                                args.Error is UnauthorizedAccessException
                                    ? "Access was denied. Close programs using the indicator files. If " +
                                          "needed, close this installer and run it as administrator."
                                    : args.Error.Message,
                                "Smart Throttle Indicator", MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }
            else
                completed(args.Result);
            worker.Dispose();
        };
        worker.RunWorkerAsync();
    }
    static string DetectHome()
    {
        var candidates = new List<string> { Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "Euro Truck Simulator 2") };
        foreach (string variable in new[] { "OneDrive", "OneDriveConsumer", "OneDriveCommercial" })
        {
            string root = Environment.GetEnvironmentVariable(variable);
            if (!String.IsNullOrWhiteSpace(root))
                candidates.Add(Path.Combine(root, "Documents", "Euro Truck Simulator 2"));
        }
        candidates.Add(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),
                                    "Documents", "Euro Truck Simulator 2"));
        return candidates.Distinct(StringComparer.OrdinalIgnoreCase).FirstOrDefault(Directory.Exists) ?? "";
    }
    InstallerService Service()
    {
        var payload = new Dictionary<string, byte[]> { { "dll", Program.Resource("payload.dll") },
                                                       { "ini", Program.Resource("payload.ini") } };
        if (!pluginOnly)
            payload.Add("scs", Program.Resource("payload.scs"));
        return new InstallerService(payload, InstallerService.IsSupported,
                                    InstallerService.IsGameRunning, null, pluginOnly);
    }
    void Detect()
    {
        message.Text = "Finding your game and ETS2 data…";
        Run(
            delegate {
                return new[] { SteamDiscovery.Detect(SteamDiscovery.DefaultSteamRoots()).FirstOrDefault() ??
                                   "",
                               DetectHome() };
            },
            delegate(object result) {
                string[] folders = (string[])result;
                game = folders[0];
                home = folders[1];
                Check(false);
            });
    }
    void Display(InstallationHealth health)
    {
        gameStatus.Text = GameFound() ? "Euro Truck Simulator 2 found" : "Euro Truck Simulator 2 not found";
        installation.Text = health.Summary;
        option.Text = "Smart Throttle Control: " +
                      (health.Option == SmartThrottleOption.Mixed     ? "varies by profile"
                       : health.Option == SmartThrottleOption.Unknown ? "check in game"
                                                                      : health.Option.ToString());
        install.Text = GameFound() && (pluginOnly || Directory.Exists(home)) ? "Install" : "Choose folder…";
    }
    void Check(bool details)
    {
        Run(delegate { return Service().Check(game, home); },
            delegate(object result) {
                var health = (InstallationHealth)result;
                Display(health);
                message.ForeColor = Color.FromArgb(80, 80, 80);
                message.Text = !GameFound() ? "Choose your ETS2 installation folder to begin."
                               : !pluginOnly && !Directory.Exists(home)
                                   ? "Choose the ETS2 data folder containing your profiles."
                                   : health.LocalHudDetected
                                       ? "Local HUD found: disable the local package in Mod Manager when using the Workshop HUD."
                                       : "Option status depends on your career. Close ETS2 before installing.";
                if (details)
                    MessageBox.Show(this, health.Details, "Check installation", MessageBoxButtons.OK,
                                    MessageBoxIcon.Information);
            });
    }
    void Maintain(string action)
    {
        if (!GameFound())
        {
            if (!ChooseGame())
                return;
        }
        if (!pluginOnly && !Directory.Exists(home))
        {
            if (!ChooseHome())
                return;
        }
        string gameRoot = game, userHome = home;
        message.ForeColor = Color.FromArgb(80, 80, 80);
        message.Text = action == "Uninstall" ? "Removing the indicator…" : "Installing the indicator…";
        Run(
            delegate {
                var service = Service();
                if (action == "Uninstall")
                    service.Remove(gameRoot, userHome);
                else if (action == "Repair")
                    service.Repair(gameRoot, userHome);
                else
                    service.Install(gameRoot, userHome);
                return service.Check(gameRoot, userHome);
            },
            delegate(object result) {
                var health = (InstallationHealth)result;
                Display(health);
                message.ForeColor = Color.FromArgb(22, 110, 55);
                message.Text =
                    action == "Uninstall"
                        ? "Uninstalled. Your indicator settings were kept."
                        : pluginOnly
                            ? "Installed. Subscribe to and enable the Workshop HUD in Mod Manager."
                            : "Installed. Enable Smart Throttle Indicator in your career's Mod Manager.";
                if (health.LocalHudDetected)
                    message.Text += " Disable the duplicate local HUD package.";
            });
    }
    bool ChooseGame()
    {
        return Choose("Choose the Euro Truck Simulator 2 installation folder (contains bin)", ref game);
    }
    bool ChooseHome()
    {
        return Choose("Choose the ETS2 data folder (contains profiles and config.cfg)", ref home);
    }
    bool Choose(string description, ref string target)
    {
        using (var picker = new FolderBrowserDialog { Description = description, ShowNewFolderButton = false,
                                                      SelectedPath = target })
        {
            if (picker.ShowDialog(this) != DialogResult.OK)
                return false;
            target = picker.SelectedPath;
            return true;
        }
    }
    void OpenSettings()
    {
        try
        {
            string path = Path.Combine(game, "bin", "win_x64", "plugins", "double_throttle_indicator.ini");
            ReparseSafety.CheckLinks(path);
            if (!File.Exists(path))
            {
                MessageBox.Show(this, "Install the indicator first to create its settings file.",
                                "Indicator settings");
                return;
            }
            if (InstallerService.IsGameRunning())
            {
                MessageBox.Show(this, "Close Euro Truck Simulator 2 before editing indicator settings.",
                                "Indicator settings");
                return;
            }
            Process.Start("notepad.exe", "\"" + path + "\"");
        }
        catch (Exception error)
        {
            MessageBox.Show(this, error.Message, "Indicator settings", MessageBoxButtons.OK,
                            MessageBoxIcon.Warning);
        }
    }
    void ShowDocuments()
    {
        using (var window = new Form { Text = "Readme and licenses", ClientSize = new Size(780, 580),
                                       StartPosition = FormStartPosition.CenterParent, Font = Font })
        {
            var tabs = new TabControl { Dock = DockStyle.Fill };
            foreach (string[] document in new[] { new[] { "Readme", "docs.readme" },
                                                  new[] { "License", "docs.license" },
                                                  new[] { "Notices", "docs.notices" },
                                                  new[] { "MinHook license", "docs.minhook" },
                                                  new[] { "SCS SDK license", "docs.scs" } })
            {
                var page = new TabPage(document[0]);
                page.Controls.Add(new TextBox { Dock = DockStyle.Fill, Multiline = true, ReadOnly = true,
                                                ScrollBars = ScrollBars.Both, WordWrap = true,
                                                Font = new Font("Consolas", 9F),
                                                Text = Encoding.UTF8.GetString(Program.Resource(document[1]))
                                                           .Replace("\n", "\r\n")
                                                           .Replace("\r\r\n", "\r\n") });
                tabs.TabPages.Add(page);
            }
            window.Controls.Add(tabs);
            window.ShowDialog(this);
        }
    }
}
}
