// Inspect only metadata, IL and embedded resources. Installer code never executes.
using System;
using System.IO;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;

internal static class InspectInstaller
{
    static string Attribute(Assembly assembly, string name)
    {
        foreach (CustomAttributeData attribute in CustomAttributeData.GetCustomAttributes(assembly))
            if (attribute.Constructor.DeclaringType.FullName == name)
                return (string)attribute.ConstructorArguments[0].Value;
        throw new InvalidDataException("Missing assembly attribute: " + name);
    }

    static int Main(string[] args)
    {
        try
        {
            if (args.Length != 1)
                throw new ArgumentException("Expected one installer path");
            AppDomain.CurrentDomain.ReflectionOnlyAssemblyResolve +=
                delegate(object sender, ResolveEventArgs eventArgs) {
                    return Assembly.ReflectionOnlyLoad(eventArgs.Name);
                };
            Assembly assembly = Assembly.ReflectionOnlyLoadFrom(Path.GetFullPath(args[0]));
            Type build = assembly.GetType("SmartThrottleInstaller.BuildInfo", true);
            FieldInfo mode = build.GetField("PluginOnly", BindingFlags.Static | BindingFlags.NonPublic);
            if (mode == null || mode.FieldType != typeof(bool) || !mode.IsInitOnly)
                throw new InvalidDataException("Missing fixed installer mode");
            // Fixed bool: ldc.i4.0/1; stsfld PluginOnly; ret (or ret for optimized default false).
            // Reading this IL avoids invoking the static initializer or any installer code.
            byte[] il = build.TypeInitializer.GetMethodBody().GetILAsByteArray();
            bool defaultFalse = il.Length == 1 && il[0] == 0x2a;
            bool assigned = il.Length == 7 && (il[0] == 0x16 || il[0] == 0x17) &&
                il[1] == 0x80 && BitConverter.ToInt32(il, 2) == mode.MetadataToken && il[6] == 0x2a;
            if (!defaultFalse && !assigned)
                throw new InvalidDataException("Unexpected installer mode initializer");
            Console.OutputEncoding = new UTF8Encoding(false);
            Console.WriteLine("mode\t" + (!defaultFalse && il[0] == 0x17 ? "true" : "false"));
            Console.WriteLine("version\t" + assembly.GetName().Version);
            Console.WriteLine("file_version\t" + Attribute(assembly, "System.Reflection.AssemblyFileVersionAttribute"));
            Console.WriteLine("company\t" + Attribute(assembly, "System.Reflection.AssemblyCompanyAttribute"));
            Console.WriteLine("copyright\t" + Attribute(assembly, "System.Reflection.AssemblyCopyrightAttribute"));
            Console.WriteLine("product\t" + Attribute(assembly, "System.Reflection.AssemblyProductAttribute"));
            foreach (string name in assembly.GetManifestResourceNames())
                using (Stream stream = assembly.GetManifestResourceStream(name))
                using (SHA256 hash = SHA256.Create())
                    Console.WriteLine("resource\t" + name + "\t" +
                        BitConverter.ToString(hash.ComputeHash(stream)).Replace("-", "").ToLowerInvariant());
            return 0;
        }
        catch (Exception error)
        {
            Console.Error.WriteLine(error.Message);
            return 1;
        }
    }
}
