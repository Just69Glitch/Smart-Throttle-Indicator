using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;

// Build-time artwork source. The installed mod needs no drawing library or asset generator.
internal static class BrandAssets
{
    static readonly Color Amber = Color.FromArgb(255, 180, 0);
    static readonly Color Charcoal = Color.FromArgb(25, 30, 36);

    static GraphicsPath RoundedBox(RectangleF box, float radius)
    {
        var path = new GraphicsPath();
        float diameter = radius * 2;
        path.AddArc(box.Left, box.Top, diameter, diameter, 180, 90);
        path.AddArc(box.Right - diameter, box.Top, diameter, diameter, 270, 90);
        path.AddArc(box.Right - diameter, box.Bottom - diameter, diameter, diameter, 0, 90);
        path.AddArc(box.Left, box.Bottom - diameter, diameter, diameter, 90, 90);
        path.CloseFigure();
        return path;
    }

    static void Quality(Graphics graphics)
    {
        graphics.SmoothingMode = SmoothingMode.AntiAlias;
        graphics.InterpolationMode = InterpolationMode.HighQualityBicubic;
        graphics.PixelOffsetMode = PixelOffsetMode.HighQuality;
        graphics.CompositingQuality = CompositingQuality.HighQuality;
    }

    static void DrawMark(Graphics graphics, RectangleF target)
    {
        GraphicsState state = graphics.Save();
        graphics.TranslateTransform(target.Left, target.Top);
        graphics.ScaleTransform(target.Width / 128, target.Height / 64);
        using (var ink = new SolidBrush(Amber))
        {
            GraphicsState pedalState = graphics.Save();
            graphics.TranslateTransform(37, 32);
            graphics.RotateTransform(-9.74f);
            using (var pedal = RoundedBox(new RectangleF(-14, -24, 28, 48), 3.5f))
            {
                pedal.FillMode = FillMode.Alternate;
                foreach (float offset in new[] { -12f, -2f, 8f })
                    using (var slot = RoundedBox(new RectangleF(-9, offset - 1.75f, 18, 3.5f), 1.3f))
                        pedal.AddPath(slot, false);
                graphics.FillPath(ink, pedal);
            }
            graphics.Restore(pedalState);
            using (var pen = new Pen(
                       Amber, 7) { StartCap = LineCap.Round, EndCap = LineCap.Round,
                                   LineJoin = LineJoin.Round }) foreach (float left in new[] { 69f, 91f })
                graphics.DrawLines(
                    pen, new[] { new PointF(left, 19), new PointF(left + 14, 32), new PointF(left, 45) });
        }
        graphics.Restore(state);
    }

    static Bitmap AppIcon(int size)
    {
        using (var large = new Bitmap(512, 512, PixelFormat.Format32bppArgb))
        {
            using (var graphics = Graphics.FromImage(large))
            {
                Quality(graphics);
                using (var background = RoundedBox(new RectangleF(0, 0, 512, 512), 108)) using (
                    var fill = new SolidBrush(Charcoal)) graphics.FillPath(fill, background);
                DrawMark(graphics, new RectangleF(0, 128, 512, 256));
            }
            var image = new Bitmap(size, size, PixelFormat.Format32bppArgb);
            using (var graphics = Graphics.FromImage(image))
            {
                Quality(graphics);
                graphics.DrawImage(large, new Rectangle(0, 0, size, size));
            }
            return image;
        }
    }

    static void WriteIco(string path)
    {
        int[] sizes = { 16, 20, 24, 32, 40, 48, 64, 128, 256 };
        var images = new List<byte[]>();
        foreach (int size in sizes)
            using (var image = AppIcon(size)) using (var stream = new MemoryStream())
            {
                image.Save(stream, ImageFormat.Png);
                images.Add(stream.ToArray());
            }
        using (var writer = new BinaryWriter(File.Create(path)))
        {
            writer.Write((ushort)0);
            writer.Write((ushort)1);
            writer.Write((ushort)sizes.Length);
            int offset = 6 + sizes.Length * 16;
            for (int i = 0; i < sizes.Length; i++)
            {
                writer.Write((byte)(sizes[i] == 256 ? 0 : sizes[i]));
                writer.Write((byte)(sizes[i] == 256 ? 0 : sizes[i]));
                writer.Write((byte)0);
                writer.Write((byte)0);
                writer.Write((ushort)1);
                writer.Write((ushort)32);
                writer.Write(images[i].Length);
                writer.Write(offset);
                offset += images[i].Length;
            }
            foreach (byte[] image in images)
                writer.Write(image);
        }
    }

    static void WriteModThumbnail(string path)
    {
        using (var image = new Bitmap(276, 162, PixelFormat.Format24bppRgb)) using (var graphics = Graphics.FromImage(image)) using (
            var white = new SolidBrush(Color.FromArgb(
                242, 244,
                246))) using (var amber =
                                  new SolidBrush(
                                      Amber)) using (var title =
                                                         new Font(
                                                             "Segoe UI", 20, FontStyle.Bold,
                                                             GraphicsUnit
                                                                 .Pixel)) using (var subtitle =
                                                                                     new Font(
                                                                                         "Segoe UI", 11,
                                                                                         FontStyle.Bold,
                                                                                         GraphicsUnit.Pixel))
        {
            Quality(graphics);
            graphics.Clear(Charcoal);
            DrawMark(graphics, new RectangleF(5, 49, 128, 64));
            graphics.DrawString("SMART", title, white, 137, 43);
            graphics.DrawString("THROTTLE", title, white, 137, 68);
            graphics.DrawString("INDICATOR", subtitle, amber, 139, 103);
            var codec = ImageCodecInfo.GetImageEncoders().First(c => c.FormatID == ImageFormat.Jpeg.Guid);
            using (var parameters = new EncoderParameters(1))
            {
                parameters.Param[0] = new EncoderParameter(Encoder.Quality, 95L);
                image.Save(path, codec, parameters);
            }
        }
    }

    static void WriteWorkshopPreview(string path)
    {
        using (var image = new Bitmap(640, 360, PixelFormat.Format24bppRgb))
        using (var graphics = Graphics.FromImage(image))
        using (var white = new SolidBrush(Color.FromArgb(242, 244, 246)))
        using (var muted = new SolidBrush(Color.FromArgb(165, 176, 188)))
        using (var amber = new SolidBrush(Amber))
        using (var title = new Font("Segoe UI", 54, FontStyle.Bold, GraphicsUnit.Pixel))
        using (var label = new Font("Segoe UI", 22, FontStyle.Regular, GraphicsUnit.Pixel))
        using (var small = new Font("Segoe UI", 17, FontStyle.Regular, GraphicsUnit.Pixel))
        {
            Quality(graphics);
            graphics.Clear(Charcoal);
            graphics.ScaleTransform(0.625f, 0.625f);
            DrawMark(graphics, new RectangleF(14, 85, 340, 170));
            graphics.DrawString("SMART THROTTLE", title, white, 340, 92);
            graphics.DrawString("INDICATOR", title, amber, 340, 157);
            graphics.DrawString("See when Smart Throttle Control is active.", label, white, 64, 316);
            graphics.DrawString("Requires a one-time native plugin installation", label, amber, 64, 363);
            graphics.DrawString("ETS2 1.62.3.3s  /  Windows x64  /  DirectX 11", small, muted, 64, 438);
            graphics.DrawString("Just69Glitch  |  Unofficial community mod", small, muted, 64, 491);
            var codec = ImageCodecInfo.GetImageEncoders().First(c => c.FormatID == ImageFormat.Jpeg.Guid);
            using (var parameters = new EncoderParameters(1))
            {
                parameters.Param[0] = new EncoderParameter(Encoder.Quality, 95L);
                image.Save(path, codec, parameters);
            }
        }
    }

    static int Main(string[] args)
    {
        if (args.Length != 1)
            return 2;
        Directory.CreateDirectory(args[0]);
        WriteWorkshopPreview(Path.Combine(args[0], "workshop-preview.jpg"));
        WriteModThumbnail(Path.Combine(args[0], "mod_icon.jpg"));
        WriteIco(Path.Combine(args[0], "installer.ico"));
        using (var preview = AppIcon(256))
            preview.Save(Path.Combine(args[0], "installer-icon.png"), ImageFormat.Png);
        Console.WriteLine("Generated Mod Manager JPEG and installer icons from the shared pedal mark.");
        return 0;
    }
}
