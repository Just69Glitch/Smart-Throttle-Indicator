using System;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Windows.Forms;

[assembly:AssemblyTitle("Smart Throttle Indicator Installer")]
[assembly:AssemblyDescription("One-time installer for the native ETS2 HUD mod")]
[assembly:AssemblyProduct("Smart Throttle Indicator")]
[assembly:AssemblyCompany("Just69Glitch")]
[assembly:AssemblyCopyright("Copyright (c) 2026 Just69Glitch (Smart Throttle Indicator)")]
[assembly:ComVisible(false)]

namespace SmartThrottleInstaller
{
internal static class Program
{
    [STAThread]
    static void Main()
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new InstallerWindow());
    }
    internal static byte[] Resource(string name)
    {
        using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
        {
            if (stream == null)
                throw new InvalidOperationException(
                    "The installer is missing a required file. Download a fresh installer.");
            using (var output = new MemoryStream())
            {
                stream.CopyTo(output);
                return output.ToArray();
            }
        }
    }
}
}
