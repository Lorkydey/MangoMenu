using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Windows.Forms;

// Compile just the studio and this test. Never discover a real installation.
internal sealed partial class MangoManager : Form
{
    readonly int generation = 1;
    readonly string data = ".";
    void Send(object message) { throw new InvalidOperationException(); }
}

internal static class NextbotStudioTest
{
    static void Check(bool value)
    {
        if (!value) throw new Exception("Nextbot Studio assertion failed");
    }

    static void Refuses(Action operation, string reason)
    {
        try { operation(); }
        catch (InvalidDataException ex) { if (ex.Message == reason) return; throw; }
        throw new Exception("Accepted " + reason);
    }

    static void Run(string root)
    {
        string image = Path.Combine(root, "face.PNG"), audio = Path.Combine(root, "shout.wav");
        string folder = Path.Combine(root, "Nextbots");
        using (var picture = new Bitmap(32, 32))
        {
            picture.Save(image, ImageFormat.Png);
            Refuses(() => new NextbotStudio.Media(image, true), "badImage");
            picture.SetPixel(0, 0, Color.Blue);
            picture.Save(image, ImageFormat.Png);
        }
        using (var wide = new Bitmap(4097, 1))
        {
            string path = Path.Combine(root, "wide.jpg");
            wide.Save(path, ImageFormat.Jpeg);
            Refuses(() => new NextbotStudio.Media(path, true), "dimensions");
        }
        File.WriteAllText(audio, "not a sound file.");
        Refuses(() => new NextbotStudio.Media(audio, false), "badVoice");
        using (var file = File.Create(audio)) file.SetLength(16 * 1024 * 1024 + 1);
        Refuses(() => new NextbotStudio.Media(audio, false), "size");
        using (var file = new BinaryWriter(File.Create(audio)))
        {
            file.Write("RIFF".ToCharArray()); file.Write(36 + 4800);
            file.Write("WAVEfmt ".ToCharArray()); file.Write(16); file.Write((short)1);
            file.Write((short)1); file.Write(24000); file.Write(48000);
            file.Write((short)2); file.Write((short)16);
            file.Write("data".ToCharArray()); file.Write(4800); file.Write(new byte[4800]);
        }

        var studio = new NextbotStudio(root, 1);
        Check(studio.List().Length == 0 && !Directory.Exists(folder));
        studio.Picture = new NextbotStudio.Media(image, true);
        studio.Voice = new NextbotStudio.Media(audio, false);
        foreach (var name in new[] { "", "../escape", @"..\bad", "file:stream", " name", "NUL", "con.foo", ".hidden", "a.", new string('a', 49) })
            Refuses(() => studio.Save(name), "badName");
        Check(!Directory.Exists(folder));
        Check(studio.Preview(image) == null && studio.Preview("nextbot/../face.png") == null);
        var url = studio.Picture.Url;
        using (var stream = studio.Preview(url))
            Check(!stream.CanWrite && stream.Length == new FileInfo(image).Length);

        byte[] source = File.ReadAllBytes(image);
        File.WriteAllText(image, "changed after pick");
        studio.Save("Café 猫");
        var entry = studio.List().Single();
        Check(entry.name == "Café 猫" && entry.managed && !entry.archived);
        Check(File.ReadAllBytes(entry.ImagePath).SequenceEqual(source));
        Check(File.ReadAllBytes(entry.VoicePath).SequenceEqual(File.ReadAllBytes(audio)));
        Check(Path.GetFileNameWithoutExtension(entry.ImagePath) == Path.GetFileNameWithoutExtension(entry.VoicePath));
        Refuses(() => studio.Save("CAFÉ 猫"), "exists");
        Check(studio.Find(entry.id).managed);
        studio.Move(entry);
        var archived = studio.List().Single();
        Check(archived.archived && archived.managed && !File.Exists(entry.ImagePath));
        Refuses(() => studio.Save("Café 猫"), "exists");
        studio.Move(archived);
        Check(File.ReadAllBytes(entry.ImagePath).SequenceEqual(source));

        var fresh = new NextbotStudio(root, 2);
        entry = fresh.List().Single();
        Check(fresh.Preview(url) == null);
        fresh.Open(entry);
        Check(fresh.Voice != null && fresh.Picture.Width == 32);
        fresh.Voice = null;
        fresh.Save("Silent");
        Check(fresh.List().Single(p => p.name == "Silent").VoicePath == null);
        File.WriteAllText(Path.Combine(Path.GetDirectoryName(entry.ImagePath), "private.txt"), "keep");
        Refuses(() => fresh.Move(entry), "files");
        Check(File.Exists(entry.ImagePath) && !fresh.List().Single(p => p.name == entry.name).managed);

        string direct = Path.Combine(folder, "Custom.png");
        File.Copy(entry.ImagePath, direct);
        File.Copy(audio, Path.Combine(folder, "other.wav"));
        var manual = fresh.List().Single(p => p.name == "Custom");
        Check(manual.VoicePath != null && !manual.managed);
        Refuses(() => fresh.Move(manual), "files");
        File.Copy(entry.ImagePath, Path.Combine(folder, "Another.png"));
        File.Copy(entry.ImagePath, Path.Combine(folder, "Custom.JPEG"));
        manual = fresh.List().Single(p => p.name == "Custom");
        Check(manual.VoicePath == null && manual.ImagePath == direct);
        for (int i = 0; i < 62; i++) File.Copy(direct, Path.Combine(folder, "Other" + i + ".png"));
        Check(fresh.List().Length == 64);
        Refuses(() => fresh.Save("Over limit"), "full");
    }

    static int Main()
    {
        string root = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "nextbot-test-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try { Run(root); }
        finally { Directory.Delete(root, true); }
        Console.WriteLine("Nextbot Studio media, pairing, archive, safety and limits passed");
        return 0;
    }
}
