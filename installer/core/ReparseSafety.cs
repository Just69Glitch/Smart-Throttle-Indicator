using System;
using System.ComponentModel;
using System.IO;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

namespace SmartThrottleInstaller
{
internal static class ReparseSafety
{
    internal static bool IsRedirectTag(uint tag)
    {
        return (tag & 0x20000000u) != 0;
    }
    [StructLayout(LayoutKind.Sequential)]
    struct FileAttributeTagInfo
    {
        internal uint FileAttributes, ReparseTag;
    }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern SafeFileHandle CreateFileW(string name, uint access, uint share, IntPtr security,
                                             uint disposition, uint flags, IntPtr template);
    [DllImport("kernel32.dll", SetLastError = true)]
    [return:MarshalAs(UnmanagedType.Bool)]
    static extern bool GetFileInformationByHandleEx(SafeFileHandle handle, int informationClass,
                                                    out FileAttributeTagInfo information, uint size);
    internal static uint GetReparseTag(string path)
    {
        // No content access or traversal through this node: query its own metadata.
        const uint OpenExisting = 3, ShareReadWriteDelete = 7;
        const uint OpenReparsePoint = 0x00200000, BackupSemantics = 0x02000000;
        using (SafeFileHandle handle = CreateFileW(path, 0, ShareReadWriteDelete, IntPtr.Zero, OpenExisting,
                                                   OpenReparsePoint | BackupSemantics, IntPtr.Zero))
        {
            if (handle.IsInvalid)
                throw MetadataError(path);
            FileAttributeTagInfo information;
            if (!GetFileInformationByHandleEx(handle, 9, out information,
                                              (uint)Marshal.SizeOf(typeof(FileAttributeTagInfo))))
                throw MetadataError(path);
            if ((information.FileAttributes & (uint)FileAttributes.ReparsePoint) == 0)
                return 0;
            if (information.ReparseTag == 0)
                throw new IOException("The reparse tag could not be identified safely: " + path);
            return information.ReparseTag;
        }
    }
    static IOException MetadataError(string path)
    {
        var error = new Win32Exception(Marshal.GetLastWin32Error());
        return new IOException(
            "Unable to inspect folder/file metadata safely: " + path + ". " + error.Message, error);
    }
    internal static void CheckLinks(string path)
    {
        string current = Path.GetFullPath(path);
        while (!String.IsNullOrEmpty(current))
        {
            if ((File.Exists(current) || Directory.Exists(current)) &&
                (File.GetAttributes(current) & FileAttributes.ReparsePoint) != 0 &&
                ReparseSafety.IsRedirectTag(ReparseSafety.GetReparseTag(current)))
                throw new InvalidOperationException(
                    "Choose real folders without junctions or symbolic links: " + current);
            string parent = Path.GetDirectoryName(current);
            if (parent == current)
                break;
            current = parent;
        }
    }
}
}
