using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

// A draft is a snapshot of the picker selection, never a path supplied by the
// WebView. The ASI scans Nextbots and one level of subdirectories. Publish an
// entire pair with a single rename, leaving manually installed media alone.
internal sealed class NextbotStudio
{
    const int MaxBytes = 16 * 1024 * 1024;
    // Error identifiers are rendered by the localized Nextbot Studio view.
    const string BadImage = "badImage";
    const string Marker = ".mango-nextbot";
    const string Archive = ".studio-archive";
    static readonly string[] Images = { ".png", ".jpg", ".jpeg" };
    static readonly string[] Voices = { ".wav", ".mp3", ".m4a", ".flac" };
    static readonly StringComparer IgnoreCase = StringComparer.OrdinalIgnoreCase;
    const FileAttributes Unsafe = FileAttributes.ReparsePoint | FileAttributes.Offline | FileAttributes.Device;
    readonly string folder;
    internal readonly int Session;

    internal NextbotStudio(string data, int session)
    {
        folder = Path.Combine(data, "Nextbots");
        Session = session;
    }

    static void Check(bool ok, string issue = "files")
    {
        if (!ok) throw new InvalidDataException(issue);
    }

    // Reject links along the whole chain, including the selected drive's
    // installation and each source parent. Never feed a URL to a decoder.
    static void Local(string path, bool directory)
    {
        Check(Regex.IsMatch(path, @"\A[A-Za-z]:\\[^:]*\z"));
        var drive = new DriveInfo(Path.GetPathRoot(path));
        Check(drive.DriveType == DriveType.Fixed || drive.DriveType == DriveType.Removable ||
              drive.DriveType == DriveType.Ram);
        for (string part = path; part != null; part = Path.GetDirectoryName(part))
        {
            var flags = File.GetAttributes(part);
            Check((flags & Unsafe) == 0 && flags.HasFlag(FileAttributes.Directory) == directory);
            directory = true;
        }
    }

    static bool Folder(string path, bool create)
    {
        if (!Directory.Exists(path))
        {
            if (!create) return false;
            Local(Path.GetDirectoryName(path), true);
            Directory.CreateDirectory(path);
        }
        Local(path, true);
        return true;
    }

    static int Format(string path, string[] formats)
    {
        return Array.IndexOf(formats, Path.GetExtension(path).ToLowerInvariant());
    }

    internal sealed class Media
    {
        internal readonly byte[] Bytes;
        internal readonly string Extension, Name, Url;
        internal readonly int Width, Height;

        internal Media(string path, bool image)
        {
            Local(path, false);
            var formats = image ? Images : Voices;
            int format = Format(path, formats);
            Check(format >= 0, image ? BadImage : "badVoice");
            Extension = formats[format];
            Name = Path.GetFileName(path);
            using (var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read))
            using (var reader = new BinaryReader(file))
            {
                Check(file.Length >= 12 && file.Length <= MaxBytes, "size");
                Bytes = reader.ReadBytes((int)file.Length);
                Check(Bytes.Length == file.Length);
            }
            Url = "nextbot/" + Guid.NewGuid().ToString("N") + (image ? (format == 0 ? ".png" : ".jpg") : ".bin");
            if (!image)
            {
                string magic = Encoding.ASCII.GetString(Bytes, 0, 12);
                Check(format == 0 ? magic.StartsWith("RIFF") && magic.Substring(8) == "WAVE" :
                      format == 1 ? magic.StartsWith("ID3") || (Bytes[0] == 255 && (Bytes[1] & 224) == 224) :
                      format == 2 ? magic.Substring(4, 4) == "ftyp" : magic.StartsWith("fLaC"), "badVoice");
                return;
            }
            bool png = format == 0;
            Check(png ? Bytes[0] == 137 && Bytes[1] == 80 && Bytes[2] == 78 && Bytes[3] == 71 &&
                        Encoding.ASCII.GetString(Bytes, Bytes.Length - 8, 4) == "IEND" :
                        Bytes[0] == 255 && Bytes[1] == 216 && Bytes[Bytes.Length - 2] == 255 && Bytes.Last() == 217, BadImage);
            try
            {
                using (var stream = new MemoryStream(Bytes, false))
                using (var picture = Image.FromStream(stream, false, false))
                {
                    Width = picture.Width;
                    Height = picture.Height;
                    Check(Width > 0 && Height > 0 && Width <= 4096 && Height <= 4096 &&
                          Width * Height <= 4 * 1024 * 1024, "dimensions");
                    Check(picture.RawFormat.Guid == (png ? ImageFormat.Png : ImageFormat.Jpeg).Guid, BadImage);
                    // Force a decode and catch fully transparent sprites before the chase.
                    using (var pixels = new Bitmap(picture))
                    {
                        var bits = pixels.LockBits(new Rectangle(0, 0, Width, Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
                        try
                        {
                            var row = new int[Width];
                            for (int y = 0; y < Height; ++y)
                            {
                                Marshal.Copy(IntPtr.Add(bits.Scan0, y * bits.Stride), row, 0, Width);
                                if (row.Any(pixel => (pixel >> 24) != 0)) return;
                            }
                            throw new InvalidDataException(BadImage);
                        }
                        finally { pixels.UnlockBits(bits); }
                    }
                }
            }
            catch (ArgumentException) { throw new InvalidDataException(BadImage); }
            catch (ExternalException) { throw new InvalidDataException(BadImage); }
            catch (OutOfMemoryException) { throw new InvalidDataException(BadImage); }
        }

        internal object Info()
        {
            return new { name = Name, url = Url, ext = Extension, width = Width, height = Height };
        }
    }

    internal Media Picture, Voice;
    internal Stream Preview(string file)
    {
        foreach (var media in new[] { Picture, Voice })
            if (media != null && media.Url == file) return new MemoryStream(media.Bytes, false);
        return null;
    }

    internal sealed class Profile
    {
        public string id, name;
        public bool archived, managed;
        internal string ImagePath, VoicePath;
    }

    readonly List<Profile> profiles = new List<Profile>();
    int groups;

    static IEnumerable<FileSystemInfo> Visible(string path)
    {
        return new DirectoryInfo(path).EnumerateFileSystemInfos().Where(f => !f.Name.StartsWith(".") &&
            (f.Attributes & (Unsafe | FileAttributes.Hidden | FileAttributes.System)) == 0);
    }

    // Only folders created by this studio with their original file set may
    // move to/from the archive. An extra file makes a profile read-only.
    static bool Owned(string path, string image, string voice)
    {
        string marker = Path.Combine(path, Marker);
        var names = new[] { Marker, image, voice }.Where(s => s != null).ToArray();
        if (!File.Exists(marker) || !Directory.EnumerateFileSystemEntries(path).Take(4)
                .Select(Path.GetFileName).OrderBy(n => n).SequenceEqual(names.OrderBy(n => n))) return false;
        Local(marker, false);
        return new FileInfo(marker).Length < 100 && File.ReadAllText(marker) == "Mango Studio 1\n" + image + "\n" + voice;
    }

    void Scan(string path, bool top, bool archived)
    {
        if (!Folder(path, false)) return;
        var entries = Visible(path).Take(4097).ToList();
        Check(entries.Count <= 4096);
        if (!top || !archived)
        {
            // Mirror mango_next_profiles.h: PNG before JPG, WAV before MP3,
            // same stem first, and a single unmatched pair also works.
            var files = entries.OfType<FileInfo>().ToArray();
            var images = files.Where(f => Format(f.Name, Images) >= 0).Take(256)
                .GroupBy(f => Path.GetFileNameWithoutExtension(f.Name), IgnoreCase)
                .OrderBy(g => g.Key, IgnoreCase).ToArray();
            var voices = files.Where(f => Format(f.Name, Voices) >= 0).Take(256)
                .OrderBy(f => Format(f.Name, Voices)).ToArray();
            foreach (var group in images)
            {
                if (!archived && profiles.Count >= 64) break;
                var image = group.OrderBy(f => Format(f.Name, Images)).First();
                var voice = voices.FirstOrDefault(f => IgnoreCase.Equals(Path.GetFileNameWithoutExtension(f.Name), group.Key));
                if (voice == null && images.Length == 1 && voices.Length == 1) voice = voices[0];
                bool owned = !top && images.Length == 1 && Owned(path, image.Name, voice == null ? null : voice.Name);
                if (archived && !owned) continue;
                profiles.Add(new Profile {
                    id = Guid.NewGuid().ToString("N"), archived = archived, managed = owned,
                    name = top ? group.Key : Path.GetFileName(path) + (images.Length == 1 ? "" : " / " + group.Key),
                    ImagePath = image.FullName, VoicePath = voice == null ? null : voice.FullName
                });
            }
        }
        if (!top) return;
        var dirs = entries.OfType<DirectoryInfo>().Take(archived ? 4096 : 64).OrderBy(d => d.Name, StringComparer.Ordinal).ToList();
        if (!archived) groups = dirs.Count;
        foreach (var dir in dirs)
        {
            if (!archived && profiles.Count >= 64) break;
            Scan(dir.FullName, false, archived);
        }
    }

    internal Profile[] List()
    {
        var known = profiles.ToDictionary(p => p.ImagePath);
        profiles.Clear();
        groups = 0;
        if (Folder(folder, false))
        {
            Scan(folder, true, false);
            Scan(Path.Combine(folder, Archive), true, true);
        }
        // A failed save can rescan the folder before reporting a conflict.
        // Keep the existing selector valid for profiles that haven't moved.
        foreach (var item in profiles)
        {
            Profile old;
            if (known.TryGetValue(item.ImagePath, out old) && old.VoicePath == item.VoicePath &&
                old.managed == item.managed) item.id = old.id;
        }
        return profiles.ToArray();
    }

    internal Profile Find(string id)
    {
        var item = profiles.FirstOrDefault(p => p.id == id);
        Check(item != null);
        return item;
    }

    internal void Open(Profile profile)
    {
        var picture = new Media(profile.ImagePath, true);
        var voice = profile.VoicePath == null ? null : new Media(profile.VoicePath, false);
        Picture = picture;
        Voice = voice;
    }

    string Destination(string name, bool archived, bool creating = false)
    {
        Check(!String.IsNullOrWhiteSpace(name) && name.Length <= 48 && name.Trim() == name &&
              !name.StartsWith(".") && !name.EndsWith(".") && name.IndexOfAny(Path.GetInvalidFileNameChars()) < 0 &&
              !Regex.IsMatch(name, @"^(CON|PRN|AUX|NUL|COM[0-9¹²³]|LPT[0-9¹²³]) *(?:\.|$)|[\p{Cf}]",
                  RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "badName");
        List();
        Check(!profiles.Any(p => (creating || p.archived == archived) && IgnoreCase.Equals(name, p.name)), "exists");
        Check(archived || (groups < 64 && profiles.Count(p => !p.archived) < 64), "full");
        Folder(folder, true);
        string parent = archived ? Path.Combine(folder, Archive) : folder;
        Folder(parent, true);
        string path = Path.Combine(parent, name);
        Check(!File.Exists(path) && !Directory.Exists(path), "exists");
        return path;
    }

    internal void Move(Profile profile)
    {
        Check(profile.managed);
        var dest = Destination(profile.name, !profile.archived);
        Check(profiles.Any(p => p.managed && p.ImagePath == profile.ImagePath && p.VoicePath == profile.VoicePath));
        string source = Path.GetDirectoryName(profile.ImagePath);
        Local(source, true);
        Directory.Move(source, dest);
    }

    static void Write(string path, byte[] bytes)
    {
        using (var file = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            file.Write(bytes, 0, bytes.Length);
    }

    internal void Save(string name)
    {
        Check(Picture != null, BadImage);
        string dest = Destination(name, false, true);
        string temp = Path.Combine(folder, "." + Guid.NewGuid().ToString("N"));
        string image = "bot" + Picture.Extension, voice = Voice == null ? null : "bot" + Voice.Extension;
        Directory.CreateDirectory(temp);
        try
        {
            Local(temp, true);
            Write(Path.Combine(temp, image), Picture.Bytes);
            if (voice != null) Write(Path.Combine(temp, voice), Voice.Bytes);
            Write(Path.Combine(temp, Marker), Encoding.ASCII.GetBytes("Mango Studio 1\n" + image + "\n" + voice));
            Directory.Move(temp, dest);
        }
        finally
        {
            if (Directory.Exists(temp))
            {
                Local(temp, true);
                foreach (string file in new[] { image, voice, Marker })
                    if (file != null) File.Delete(Path.Combine(temp, file));
                Directory.Delete(temp);
            }
        }
    }
}

internal sealed partial class MangoManager
{
    NextbotStudio bots;
    Stream NextbotMedia(string file)
    {
        return bots != null && bots.Session == generation ? bots.Preview(file) : null;
    }

    string PickBotMedia(bool image)
    {
#if MANAGER_TEST
        return Path.Combine(root, image ? "test-nextbot.png" : "test-nextbot.wav");
#else
        string pattern = image ? "*.png;*.jpg;*.jpeg" : "*.wav;*.mp3;*.m4a;*.flac";
        using (var picker = new OpenFileDialog {
            Title = "Nextbot Studio", Filter = pattern + "|" + pattern, RestoreDirectory = true,
            CheckFileExists = true, Multiselect = false, DereferenceLinks = false
        })
            return picker.ShowDialog(this) == DialogResult.OK ? picker.FileName : null;
#endif
    }

    bool NextbotMessage(string action, Dictionary<string, object> payload)
    {
        if (!action.StartsWith("nextbot", StringComparison.Ordinal)) return false;
        try
        {
            if (bots == null || bots.Session != generation) bots = new NextbotStudio(data, generation);
            object arg;
            string id = payload.TryGetValue("id", out arg) ? arg as string : null;
            string selectedId = null, name = null;
            NextbotStudio.Profile[] list = null;
            switch (action)
            {
                case "nextbotList": list = bots.List(); break;
                case "nextbotNew": bots.Picture = bots.Voice = null; break;
                case "nextbotOpen":
                    var profile = bots.Find(id);
                    bots.Open(profile);
                    name = profile.name;
                    selectedId = profile.id;
                    break;
                case "nextbotMove":
                case "nextbotSave":
                    bool archive = false;
                    if (action == "nextbotMove")
                    {
                        var item = bots.Find(id);
                        archive = !item.archived;
                        name = item.name;
                        bots.Move(item);
                    }
                    else
                    {
                        name = (string)payload["name"];
                        bots.Save(name);
                    }
                    list = bots.List();
                    selectedId = list.First(p => p.archived == archive && p.name == name && p.managed).id;
                    break;
                case "nextbotImage":
                case "nextbotVoice":
                    bool image = action == "nextbotImage";
                    var path = PickBotMedia(image);
                    if (path == null) { Send(new { type = "nextbotCancel", session = generation }); return true; }
                    if (image) bots.Picture = new NextbotStudio.Media(path, true);
                    else bots.Voice = new NextbotStudio.Media(path, false);
                    break;
                case "nextbotSilent": bots.Voice = null; break;
                default: return false;
            }
            Send(new { type = action, session = generation, list, selectedId, name,
                image = bots.Picture == null ? null : bots.Picture.Info(),
                voice = bots.Voice == null ? null : bots.Voice.Info() });
        }
        catch (Exception ex)
        {
            Send(new { type = "nextbotError", session = generation, issue = ex is InvalidDataException ? ex.Message : "files" });
        }
        return true;
    }
}
