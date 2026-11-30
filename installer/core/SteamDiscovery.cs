using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using Microsoft.Win32;

namespace SmartThrottleInstaller
{
internal sealed class VdfNode
{
    internal string Key, Value;
    internal List<VdfNode> Children = new List<VdfNode>();
    internal string Get(string key)
    {
        VdfNode n =
            Children.FirstOrDefault(x => String.Equals(x.Key, key, StringComparison.OrdinalIgnoreCase));
        return n == null ? null : n.Value;
    }
}
internal static class SteamDiscovery
{
    static List<string> Tokens(string input)
    {
        var tokens = new List<string>();
        for (int i = 0; i < input.Length;)
        {
            char c = input[i];
            if (Char.IsWhiteSpace(c))
            {
                i++;
                continue;
            }
            if (c == '/' && i + 1 < input.Length && input[i + 1] == '/')
            {
                while (i < input.Length && input[i] != '\n')
                    i++;
                continue;
            }
            if (c == '{' || c == '}')
            {
                tokens.Add(c.ToString());
                i++;
                continue;
            }
            var value = new StringBuilder();
            if (c == '"')
            {
                i++;
                bool closed = false;
                while (i < input.Length)
                {
                    c = input[i++];
                    if (c == '"')
                    {
                        closed = true;
                        break;
                    }
                    if (c == '\\' && i < input.Length && (input[i] == '\\' || input[i] == '"'))
                        c = input[i++];
                    value.Append(c);
                }
                if (!closed)
                    throw new FormatException("Unterminated Steam metadata string.");
            }
            else
            {
                while (i < input.Length && !Char.IsWhiteSpace(input[i]) && input[i] != '{' && input[i] != '}')
                    value.Append(input[i++]);
            }
            tokens.Add(value.ToString());
        }
        return tokens;
    }
    static List<VdfNode> ParseNodes(List<string> tokens, ref int index, bool nested)
    {
        var nodes = new List<VdfNode>();
        while (index < tokens.Count)
        {
            string key = tokens[index++];
            if (key == "}")
            {
                if (!nested)
                    throw new FormatException("Unexpected Steam metadata brace.");
                return nodes;
            }
            if (key == "{" || index >= tokens.Count)
                throw new FormatException("Incomplete Steam metadata.");
            string value = tokens[index++];
            var node = new VdfNode { Key = key };
            if (value == "{")
                node.Children = ParseNodes(tokens, ref index, true);
            else
            {
                if (value == "}")
                    throw new FormatException("Incomplete Steam metadata value.");
                node.Value = value;
            }
            nodes.Add(node);
        }
        if (nested)
            throw new FormatException("Unclosed Steam metadata block.");
        return nodes;
    }
    static VdfNode Parse(string text, string key)
    {
        int index = 0;
        return ParseNodes(Tokens(text), ref index, false)
            .FirstOrDefault(n => String.Equals(n.Key, key, StringComparison.OrdinalIgnoreCase));
    }
    internal static IEnumerable<string> LibraryPaths(string text)
    {
        VdfNode root = Parse(text, "libraryfolders");
        if (root == null)
            return new string[0];
        return root.Children.Where(n => n.Key.All(Char.IsDigit))
            .Select(n => n.Value ?? n.Get("path"))
            .Where(p => !String.IsNullOrWhiteSpace(p))
            .ToArray();
    }
    internal static IEnumerable<string> DefaultSteamRoots()
    {
        var paths = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (RegistryHive hive in new[] { RegistryHive.CurrentUser, RegistryHive.LocalMachine })
            foreach (RegistryView view in new[] { RegistryView.Registry32, RegistryView.Registry64 })
            {
                try
                {
                    using (RegistryKey baseKey = RegistryKey.OpenBaseKey(hive, view)) using (
                        RegistryKey key = baseKey.OpenSubKey(@"Software\Valve\Steam", false))
                    {
                        if (key != null)
                            foreach (string name in new[] { "SteamPath", "InstallPath" })
                            {
                                string p = key.GetValue(name) as string;
                                if (!String.IsNullOrWhiteSpace(p))
                                    paths.Add(p);
                            }
                    }
                }
                catch (System.Security.SecurityException)
                {
                }
                catch (UnauthorizedAccessException)
                {
                }
                catch (IOException)
                {
                }
            }
        foreach (string p in new[] {
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
                                  "Steam"),
                     Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "Steam"),
                     @"C:\Steam", @"D:\Steam", @"D:\SteamLibrary", @"E:\SteamLibrary", @"F:\SteamLibrary",
                     @"F:\Steam"
                 })
            if (!String.IsNullOrWhiteSpace(p))
                paths.Add(p);
        return paths;
    }
    internal static IEnumerable<string> Detect(IEnumerable<string> steamRoots)
    {
        var libraries = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (string root in steamRoots)
        {
            if (String.IsNullOrWhiteSpace(root))
                continue;
            libraries.Add(root);
            try
            {
                string vdf = Path.Combine(root, "steamapps", "libraryfolders.vdf");
                if (File.Exists(vdf))
                    foreach (string library in LibraryPaths(File.ReadAllText(vdf)))
                        libraries.Add(library);
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
            catch (FormatException)
            {
            }
            catch (ArgumentException)
            {
            }
        }
        var games = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (string library in libraries)
        {
            try
            {
                string manifest = Path.Combine(library, "steamapps", "appmanifest_227300.acf");
                if (!File.Exists(manifest))
                    continue;
                VdfNode app = Parse(File.ReadAllText(manifest), "AppState");
                if (app == null || app.Get("appid") != "227300")
                    continue;
                string name = app.Get("installdir");
                if (String.IsNullOrWhiteSpace(name) || name == "." || name == ".." ||
                    name.IndexOfAny(new[] { '\\', '/', ':' }) >= 0)
                    continue;
                string game = Path.GetFullPath(Path.Combine(library, "steamapps", "common", name));
                if (File.Exists(Path.Combine(game, "bin", "win_x64", "eurotrucks2.exe")))
                    games.Add(game);
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
            catch (FormatException)
            {
            }
            catch (ArgumentException)
            {
            }
            catch (NotSupportedException)
            {
            }
        }
        return games.OrderBy(p => p, StringComparer.OrdinalIgnoreCase).ToArray();
    }
}
}
