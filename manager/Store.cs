using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

// Shared with F11. Workshop packs and explicit, session-specific equip
// requests contain only preset data. Only the game can apply them.
internal sealed class MangoStore
{
    static readonly string[] Names = { "Default", "Story", "Sandbox", "Chaos" };
    internal static readonly string[] ModuleKeys = { "nextbots", "tools", "chaos", "playground", "powers", "parody", "cj", "favorites_wheel", "super_speed", "dont_stop_driving" };
    const int Wheel = 7;
    static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);
    const int MaxPack = 131072, MaxSettings = 16384, MaxFiles = 200;
    const string Marker = "# Mango Manager workshop copy\n";
    readonly string root, settings, backups, workshop;
    readonly List<Pack> catalog;
    readonly object gate = new object();

    public MangoStore(string dataDir)
    {
        root = Path.GetFullPath(dataDir);
        settings = Path.Combine(root, "manager.ini");
        backups = Path.Combine(root, "ManagerBackups");
        workshop = Path.Combine(root, "Workshop");
        catalog = Catalog();
    }

    static void Check(bool ok, string error)
    {
        if (!ok) throw new InvalidDataException(error);
    }

    static bool Regular(string path, bool directory)
    {
        try
        {
            var attr = File.GetAttributes(path);
            Check((attr & FileAttributes.ReparsePoint) == 0 &&
                  ((attr & FileAttributes.Directory) != 0) == directory,
                  "Expected a regular local " + (directory ? "folder." : "file."));
            return true;
        }
        catch (FileNotFoundException) { return false; }
        catch (DirectoryNotFoundException) { return false; }
    }

    static void EnsureDirectory(string path)
    {
        if (!Regular(path, true)) Directory.CreateDirectory(path);
        Check(Regular(path, true), "Cannot create the data folder.");
    }

    static string Read(string path, int max)
    {
        Check(Regular(path, false), "File unavailable. Refresh and try again.");
        using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read | FileShare.Delete))
        {
            Check(f.Length > 0 && f.Length <= max, "Invalid file size.");
            var bytes = new byte[(int)f.Length];
            int total = 0;
            while (total < bytes.Length)
            {
                int n = f.Read(bytes, total, bytes.Length - total);
                if (n == 0) throw new EndOfStreamException();
                total += n;
            }
            return Utf8.GetString(bytes);
        }
    }

    // Keep temporary and final names in the same directory. Only manager.ini
    // may be replaced. Existing Workshop packs and backups are never overwritten.
    static void Write(string path, string body, bool replace)
    {
        string tmp = Path.Combine(Path.GetDirectoryName(path), Guid.NewGuid().ToString("N") + ".tmp");
        byte[] bytes = Utf8.GetBytes(body);
        bool created = false;
        try
        {
            using (var f = new FileStream(tmp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                created = true;
                f.Write(bytes, 0, bytes.Length);
                f.Flush(true);
            }
            if (replace && Regular(path, false)) File.Replace(tmp, path, null);
            else File.Move(tmp, path);
            created = false;
        }
        finally { if (created) File.Delete(tmp); }
    }

    sealed class Config
    {
        internal int Profile;
        internal bool HasWheel;
        internal int Fields = ModuleKeys.Length;
        internal readonly bool[][] Rows = {
            new[] { true, true, true, true, true, true, true, false, false, false },
            new[] { false, false, false, false, false, false, false, false, false, false },
            new[] { true, true, false, true, false, false, true, false, false, false },
            new[] { true, false, true, true, true, true, true, false, false, false }
        };

        internal string Encode()
        {
            var s = new StringBuilder("[Manager]\r\nProfile=");
            s.Append(Profile).Append("\r\n");
            for (int i = 0; i < Names.Length; i++)
            {
                s.Append('[').Append(Names[i]).Append("]\r\n");
                for (int j = 0; j < ModuleKeys.Length; j++)
                    s.Append(ModuleKeys[j]).Append(Rows[i][j] ? "=1\r\n" : "=0\r\n");
            }
            return s.ToString();
        }

        internal static Config Decode(string text)
        {
            const string error = "Invalid Mango Manager settings. Restore a backup before editing.";
            var c = new Config();
            Check(!text.Contains("\0"), error);
            int row = -2;
            bool profile = false;
            var fields = new int[Names.Length];
            var sections = new HashSet<int>();
            foreach (string raw in text.Substring(text.Length > 0 && text[0] == '\uFEFF' ? 1 : 0).Split('\n'))
            {
                string line = raw.Trim(' ', '\t', '\r');
                if (line.Length == 0 || line[0] == '#' || line[0] == ';') continue;
                if (line.StartsWith("[") && line.EndsWith("]"))
                {
                    string section = line.Substring(1, line.Length - 2).Trim(' ', '\t', '\r');
                    if (section.Equals("Manager", StringComparison.OrdinalIgnoreCase)) row = -1;
                    else
                    {
                        row = Array.FindIndex(Names, n => n.Equals(section, StringComparison.OrdinalIgnoreCase));
                        Check(row >= 0, error);
                    }
                    Check(sections.Add(row), error);
                    continue;
                }
                int eq = line.IndexOf('=');
                Check(row >= -1 && eq > 0, error);
                string key = line.Substring(0, eq).Trim(' ', '\t', '\r'), value = line.Substring(eq + 1).Trim(' ', '\t', '\r');
                if (row == -1)
                {
                    Check(key.Equals("Profile", StringComparison.OrdinalIgnoreCase) && !profile &&
                          value.Length == 1 && value[0] >= '0' && value[0] < '0' + Names.Length, error);
                    profile = true;
                    c.Profile = value[0] - '0';
                }
                else
                {
                    int col = Array.FindIndex(ModuleKeys, n => n.Equals(key, StringComparison.OrdinalIgnoreCase));
                    Check(col >= 0 && (fields[row] & (1 << col)) == 0 &&
                          (value == "0" || value == "1"), error);
                    fields[row] |= 1 << col;
                    c.Rows[row][col] = value == "1";
                }
            }
            // Older complete snapshots are accepted. Never accept a partially written profile.
            c.Fields = new[] {6,7,8,ModuleKeys.Length}.FirstOrDefault(n=>fields[0]==(1<<n)-1);
            Check(profile && c.Fields>0 && fields.All(mask=>mask==fields[0]),error);
            c.HasWheel = c.Fields > Wheel;
            return c;
        }
    }

    static IEnumerable<string> Lines(string text)
    {
        foreach (var raw in text.TrimStart('\uFEFF').Split('\n'))
        {
            string line = raw.Trim();
            if (line.Length > 0 && line[0] != '#' && line[0] != ';') yield return line;
        }
    }

    internal FileStream LockFile()
    {
        EnsureDirectory(root);
        string path = Path.Combine(root, "manager.lock");
        Regular(path, false);
        for (int i = 0; ; i++)
        {
            try { return new FileStream(path, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None); }
            catch (IOException)
            {
                if (i >= 15) throw new IOException("Manager is busy. Please retry.");
                Thread.Sleep(10);
            }
        }
    }

    // Older builds stored one switch in settings.ini. Only the game can
    // validate pre-switch shortcuts against the host and other bindings.
    bool LegacyWheel()
    {
        string path = Path.Combine(root, "settings.ini");
        try
        {
            if (!Regular(path, false)) return false;
            bool enabled = false;
            foreach (var line in Lines(Read(path, 256 * 1024)))
            {
                int eq = line.IndexOf('=');
                if (eq > 0 && line.Substring(0, eq).Trim() == ModuleKeys[Wheel])
                    enabled = line.Substring(eq + 1).Trim() == "1";
            }
            return enabled;
        }
        catch (InvalidDataException) { return false; }
        catch (DecoderFallbackException) { return false; }
    }

    Config Current()
    {
        if (!Regular(root, true)) return new Config();
        Config c = Regular(settings, false) ? Config.Decode(Read(settings, MaxSettings)) : new Config();
        if (!c.HasWheel) c.Rows[c.Profile][Wheel] = LegacyWheel();
        return c;
    }

    Config Snapshot(out string warning)
    {
        warning = "";
        try { return Current(); }
        catch (InvalidDataException e) { warning = e.Message; }
        catch (DecoderFallbackException) { warning = "Invalid settings. Restore a backup."; }
        return new Config();
    }

    public bool UsesLegacyWheel { get; private set; }
    public Action<bool[]> Preflight {private get;set;}
    public void SetModule(int profile, int id, bool enabled)
    {
        Check(id >= 0 && id < ModuleKeys.Length, "Unknown module.");
        using (LockFile())
        {
            Config c = Current();
            Check(c.Profile == profile, "Module settings changed. Please retry.");
            if(enabled && Preflight!=null)Preflight(ModuleKeys.Select((key,index)=>index==id).ToArray());
            c.Rows[profile][id] = enabled;
            Write(settings, c.Encode(), true);
        }
    }

    public void Backup()
    {
        string snapshot;
        using (LockFile()) snapshot = Current().Encode();
        EnsureDirectory(backups);
        string id = Guid.NewGuid().ToString("N");
        Write(Path.Combine(backups, id + ".ini"), snapshot, false);
    }

    public void Restore(string id)
    {
        Check(id != null && Regex.IsMatch(id, @"\A[0-9a-f]{32}\z") && Regular(root, true) &&
              Regular(backups, true), "Unknown backup.");
        var saved = Config.Decode(Read(Path.Combine(backups, id + ".ini"), MaxSettings));
        using (LockFile())
        {
            // Restore only the switches that were active at backup time. Keep
            // inactive legacy sections and the currently selected section intact.
            string warning;
            var target = Snapshot(out warning);
            if (warning.Length != 0)
            {
                // A damaged file cannot be merged. Recover from the validated copy.
                target = saved;
                if (!target.HasWheel) target.Rows[target.Profile][Wheel] = LegacyWheel();
            }
            var switches = target.Rows[target.Profile];
            Array.Copy(saved.Rows[saved.Profile], switches, saved.HasWheel ? saved.Fields : Wheel);
            if (Preflight != null) Preflight(switches);
            Write(settings, target.Encode(), true);
        }
    }

    object[] BackupRows()
    {
        if (!Regular(root, true) || !Regular(backups, true)) return new object[0];
        return new DirectoryInfo(backups).EnumerateFiles("*.ini")
            .Where(f => (f.Attributes & FileAttributes.ReparsePoint) == 0 &&
                        Regex.IsMatch(f.Name, @"\A[0-9a-f]{32}\.ini\z"))
            .OrderByDescending(f => f.LastWriteTimeUtc)
            .Select(f => (object)new { id = Path.GetFileNameWithoutExtension(f.Name),
                          date = f.LastWriteTimeUtc.ToString("o", CultureInfo.InvariantCulture) }).ToArray();
    }

    // Resolve only the IDs in a validated pack against our bundled names.
    // Unknown items from other builds still round-trip intact.
    static class ItemNames
    {
        static readonly Dictionary<string,string> Names = new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);

        static ItemNames()
        {
            using (var stream = typeof(MangoStore).Assembly.GetManifestResourceStream("mango-item-names.txt"))
            {
                if (stream == null) return;
                using (var reader = new StreamReader(stream, Utf8))
                {
                    string line;
                    while ((line = reader.ReadLine()) != null)
                        if (line.Length > 10 && line[9] == '=') Names.Add(line.Substring(0, 9), line.Substring(10));
                }
            }
        }

        internal static string[] Resolve(string prefix, IEnumerable<string> ids)
        {
            var result = new List<string>();
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (string id in ids)
            {
                string label;
                if (seen.Add(id) && Names.TryGetValue(prefix + id, out label)) result.Add(label);
                if (result.Count == 128) break;
            }
            return result.ToArray();
        }
    }

    // Keep the text format and size limits in sync with mango_workshop.cpp.
    // A pack does not get to pick its file name. Titles and descriptions
    // are plain text. The game validates model/part compatibility on Apply.
    sealed class Pack
    {
        readonly SortedDictionary<string,string> data = new SortedDictionary<string,string>(StringComparer.Ordinal);
        string model = "", character = "";
        int count, parts;
        internal readonly string Id, Body;
        internal string Name { get { return "manager_" + Id + ".mango"; } }
        internal string ShareText { get { return "# Mango preset\n" + Body.Substring(Marker.Length); } }

        internal string Get(string key, string fallback = "")
        {
            string value;
            return data.TryGetValue(key, out value) ? value : fallback;
        }

        internal static bool Label(string s)
        {
            return s.Length > 0 && Utf8.GetByteCount(s) <= 80 && s[0] != '#' && s[0] != ';' && !s.Contains("|");
        }

        static bool Seconds(string s, int low, int high, int step)
        {
            int n;
            return Regex.IsMatch(s, @"^[0-9]{1,3}$") && int.TryParse(s, out n) &&
                   n >= low && n <= high && n % step == 0;
        }

        static bool Model(string id)
        {
            return Regex.IsMatch(id, @"^[A-Za-z0-9_]{1,64}$") &&
                (!id.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ||
                 (Regex.IsMatch(id, @"^0[xX][A-Fa-f0-9]{1,16}$") && id.Substring(2).Trim('0').Length != 0));
        }

        static bool Ids(string list, int limit, out string[] values)
        {
            values = list.Split(',');
            return values.Length <= limit &&
                   values.All(s => s != "00000000" && Regex.IsMatch(s, @"^[0-9A-Fa-f]{8}$")) &&
                   values.Distinct(StringComparer.OrdinalIgnoreCase).Count() == values.Length;
        }

        bool ValidGuns(HashSet<string> fields)
        {
            fields.UnionWith(new[] { "guns", "drawn" });
            string[] guns;
            if (!Ids(Get("guns"), 6, out guns)) return false;
            count = guns.Length;
            string drawn = Get("drawn", "00000000");
            if (drawn != "00000000" && !guns.Contains(drawn, StringComparer.OrdinalIgnoreCase)) return false;
            foreach (string gun in guns)
            {
                string key = "mod." + gun.ToUpperInvariant();
                fields.Add(key);
                string mods = Get(key, "-");
                if (mods == "-") continue;
                string[] attachments;
                if (!Ids(mods, 40, out attachments)) return false;
                parts += attachments.Length;
            }
            return true;
        }

        // The native importer decodes and re-encodes each build and outfit,
        // then compares the result verbatim. Keep padding and order intact.
        bool ValidCar()
        {
            string[] build = Get("build").Split('|');
            float dirt;
            if ((build.Length != 8 && build.Length != 9) || !Label(build[0]) || build[0].Trim() != build[0] || !Model(build[1]) ||
                !Regex.IsMatch(build[2], @"^[0-9A-F]{16}$") || build[2] == "0000000000000000" ||
                !Regex.IsMatch(build[3], @"^[0-9A-F]{8}$") || !Regex.IsMatch(build[4], @"^[0-9A-F]{8}$") ||
                !Regex.IsMatch(build[5], @"^-?(?:0|[1-9][0-9]{0,2})\.[0-9]{2}$") ||
                !float.TryParse(build[5], NumberStyles.Float, CultureInfo.InvariantCulture, out dirt) ||
                dirt < -1 || dirt > 100) return false;
            model = build[1];
            string[] slots = build[6].Length == 0 ? new string[0] : build[6].Split(',');
            string[] extras = build[7].Length == 0 ? new string[0] : build[7].Split(',');
            if (slots.Length > 1024 || extras.Length > 2048 ||
                slots.Any(s => !Regex.IsMatch(s, @"^[1-9A-F][0-9A-F]{0,7}:(?:0|[1-9A-F][0-9A-F]{0,7})$")) ||
                extras.Any(s => !Regex.IsMatch(s, @"^[1-9A-F][0-9A-F]{0,7}$"))) return false;
            count = parts = slots.Select(s => s.Substring(s.IndexOf(':') + 1)).Where(s => s != "0").Union(extras).Count();
            if (build.Length==9)
            {
                var g=build[8].Split(':');
                if(g.Length!=4||g[0]!="G1"||build[8]=="G1:-:-:"||
                    g.Skip(1).Take(2).Any(x=>x!="-"&&!Regex.IsMatch(x,@"\A[0-9A-F]{6}\z")))return false;
                string[] mods=g[3].Length==0?new string[0]:g[3].Split(',');
                if(mods.Length>32 || mods.Distinct().Count()!=mods.Length ||
                   mods.Any(x=>!Regex.IsMatch(x,@"\A[0-9A-F]{8}\z") ||
                     new[]{"00000000","FFFFFFFF","7AA9E314","BCBDA116","94B4B4BC","94DD81F3","74B1193B","BB95F893"}.Contains(x)))return false;
                parts+=mods.Length+(g[1]=="-"?0:1)+(g[2]=="-"?0:1);
                count=parts;
            }
            return true;
        }

        bool ValidLook()
        {
            string raw = Get("look");
            if (Utf8.GetByteCount(raw) > 16384) return false;
            string[] look = raw.Split('|');
            if (look.Length != 2 || !Model(look[0])) return false;
            model = look[0];
            switch (model.ToLowerInvariant())
            {
                case "jason": case "player_jason": case "player_story000_01": case "0xfbf1dae41545b75d":
                    character = "Jason"; break;
                case "lucia": case "player_lucia": case "player_story000_00": case "0x6b13b6b43f959856":
                    character = "Lucia"; break;
            }
            int stage = 0, exact = 0;
            foreach (string piece in look[1].Split(','))
            {
                if (piece.Length == 0) return false;
                if (stage == 0 && Regex.IsMatch(piece, @"^look:(?:0|[1-9][0-9]{0,3})$"))
                {
                    if (int.Parse(piece.Substring(5), CultureInfo.InvariantCulture) > 2048) return false;
                    stage = 1;
                    count++;
                }
                else if (stage <= 1 && Regex.IsMatch(piece, @"^[0-9A-F]{16}:[0-9A-F]{8}$"))
                {
                    if (piece.Substring(8, 8) == "00000000") return false;
                    stage = 1;
                    count++;
                }
                else if (Regex.IsMatch(piece, @"^[-?][0-9A-F]{8}$"))
                {
                    int next = piece[0] == '-' ? 2 : 3;
                    if (next < stage || piece.Substring(1) == "00000000") return false;
                    stage = next;
                }
                else if (Regex.IsMatch(piece, @"^=[0-9A-F]{8}:[0-9A-F]{8}(?::[0-9A-F]{16}:[0-9A-F]{8}:(?:0|-?[1-9]))?$"))
                {
                    if (piece.Substring(1, 8) == "00000000" || ++exact > 128 ||
                        (piece.Length > 18 && piece.Substring(19, 16) == "0000000000000000")) return false;
                    stage = 4;
                }
                else return false;
            }
            if (exact != 0) count = exact;
            parts = count;
            return count > 0;
        }

        static bool Point(string text)
        {
            float n;
            return Regex.IsMatch(text, @"^-?[0-9]{1,5}(?:\.[0-9]{1,8})?$") &&
                float.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out n) && Math.Abs(n) < 20000;
        }

        static bool Number(string text, int limit, out int n)
        {
            return int.TryParse(text, NumberStyles.None, CultureInfo.InvariantCulture, out n) && n >= 0 && n <= limit;
        }

        bool ValidScene(HashSet<string> fields)
        {
            fields.Add("count");
            if (!Number(Get("count"), 96, out count) || count == 0) return false;
            var parents = new int[count + 1];
            for (int i = 0; i < count; ++i)
            {
                string key = "object." + i.ToString(CultureInfo.InvariantCulture);
                fields.Add(key);
                string[] row = Get(key).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
                int alpha;
                if (row.Length != 14 || !Regex.IsMatch(row[0], @"^[0-9A-Fa-f]{1,16}$") || row[0].Trim('0').Length == 0 ||
                    !row.Skip(1).Take(6).All(Point) ||
                    !row.Skip(7).Take(3).Concat(row.Skip(12)).All(flag => flag == "0" || flag == "1") ||
                    !Number(row[10], 255, out alpha) || !Number(row[11], count, out parents[i + 1])) return false;
                for (int j = 0; j < 32; ++j)
                {
                    string path = key + ".path." + j.ToString(CultureInfo.InvariantCulture);
                    if (!data.ContainsKey(path)) break;
                    fields.Add(path);
                    string[] route = Get(path).Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
                    if (route.Length != 3 || !route.All(Point)) return false;
                }
            }
            for (int i = 1; i <= count; ++i)
            {
                int depth = 0;
                for (int j = i; j != 0; j = parents[j]) if (++depth > count) return false;
            }
            return true;
        }

        bool ValidPayload(HashSet<string> fields)
        {
            switch (Get("type"))
            {
                case "theme":
                    fields.UnionWith(new[] { "accent", "accent2" });
                    return Regex.IsMatch(Get("accent"), "^[0-9A-Fa-f]{8}$") &&
                           Regex.IsMatch(Get("accent2"), "^[0-9A-Fa-f]{8}$");
                case "challenge":
                    fields.UnionWith(new[] { "event", "duration", "modifiers" });
                    return new[] { "Hot Feet", "Car Roulette", "Last 50 Credits", "Survive Chaos" }.Contains(Get("event")) &&
                           Seconds(Get("duration","60"),15,600,15) && Regex.IsMatch(Get("modifiers","00"), "^[01]{2}$");
                case "chaos":
                    fields.UnionWith(new[] { "interval", "switches" });
                    return Seconds(Get("interval"),10,120,5) && Regex.IsMatch(Get("switches"), "^[01]{5}$");
                case "form":
                    fields.Add("model");
                    model = Get("model");
                    return Model(model);
                case "look":
                    fields.Add("look");
                    return ValidLook();
                case "guns":
                    return ValidGuns(fields);
                case "car":
                    fields.Add("build");
                    return ValidCar();
                case "scene":
                    return ValidScene(fields);
                default: return false;
            }
        }

        internal Pack(string text)
        {
            const string error = "Invalid .mango pack. Use a single exported Workshop preset.";
            Check(text != null && text.Length <= MaxPack && !text.Contains("\0"), error);
            try { Check(Utf8.GetByteCount(text) <= MaxPack, error); }
            catch (EncoderFallbackException) { throw new InvalidDataException("A pack must contain valid UTF-8 text."); }
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (string line in Lines(text))
            {
                int eq = line.IndexOf('=');
                Check(eq > 0 && eq <= 48 && Utf8.GetByteCount(line) <= 60000 && !line.Any(char.IsControl), error);
                string key = line.Substring(0, eq);
                Check(Regex.IsMatch(key, @"^[A-Za-z0-9_.]+$") && seen.Add(key) && data.Count < 4096, error);
                data.Add(key, line.Substring(eq + 1).Trim());
            }
            var fields = new HashSet<string>(StringComparer.Ordinal) {
                "format", "title", "author", "description", "type", "issue", "votes", "downloads"
            };
            Check(Get("format") == "MANGO1" && Label(Get("title")) && Label(Get("author")) &&
                  Utf8.GetByteCount(Get("description")) <= 168 &&
                  Regex.IsMatch(Get("issue", "1"), @"^[1-9][0-9]{0,8}$") &&
                  Regex.IsMatch(Get("votes", "0"), @"^[0-9]{1,8}$") &&
                  Regex.IsMatch(Get("downloads", "0"), @"^[0-9]{1,10}$") &&
                  ValidPayload(fields) && data.Keys.All(fields.Contains), error);
            Body = Marker + string.Concat(data.Select(pair => pair.Key + "=" + pair.Value + "\n"));
            byte[] bytes = Utf8.GetBytes(Body);
            Check(bytes.Length <= MaxPack, "Pack too large for Mango Menu.");
            using (var h = SHA256.Create())
                Id = BitConverter.ToString(h.ComputeHash(bytes)).Replace("-", "").ToLowerInvariant();
        }

        string[] Items()
        {
            if (Get("type") == "guns") return ItemNames.Resolve("G", Get("guns").Split(','));
            if (Get("type") != "look") return new string[0];
            // Exact snapshots supersede the generic keys, including when a
            // newer snapshot contains items unknown to this Manager build.
            string[] pieces = Get("look").Split('|')[1].Split(',');
            if (pieces.Any(p => p[0] == '='))
                return ItemNames.Resolve("L", pieces.Where(p => p[0] == '=').Select(p => p.Substring(1, 8)));
            return ItemNames.Resolve("L", pieces.Where(p => p.Length == 25).Select(p => p.Substring(8, 8)));
        }

        internal object Row(bool local, bool installed, bool removable)
        {
            bool theme = Get("type") == "theme";
            string primary = "";
            if(Get("type") == "guns"){
                primary=Get("drawn");
                if(primary=="" || primary=="00000000")primary=Get("guns").Split(',')[0];
                primary=primary.ToUpperInvariant();
            }
            bool factoryBlack = Get("type") == "car" && model == "tempesta" && Get("build").Split('|')[4] == "691E2C3B";
            return new { id = Id, title = Get("title"), author = Get("author"), description = Get("description"),
                type = Get("type"), installed, removable, local, character, count, model, parts, primary, factoryBlack, items = Items(),
                accent = theme ? Get("accent") : "", accent2 = theme ? Get("accent2") : "" };
        }
    }

    static List<Pack> Catalog()
    {
        var result = new List<Pack>();
        using (var stream = typeof(MangoStore).Assembly.GetManifestResourceStream("workshop.txt"))
        {
            Check(stream != null && stream.Length <= 262144, "Missing or invalid Workshop catalog.");
            using (var r = new StreamReader(stream, Utf8))
            {
                foreach (string block in Regex.Split(r.ReadToEnd(), @"(?m)^ *--- *\r?$"))
                    if (Lines(block).Any()) result.Add(new Pack(block));
            }
        }
        // The native Workshop also supplies these four packs without GitHub.
        const string header = "format=MANGO1\nauthor=Lorkydey\n";
        result.Add(new Pack(header + "type=theme\ntitle=Miami Sunset\ndescription=Warm orange and magenta.\naccent=FF9933FF\naccent2=E72B86FF"));
        result.Add(new Pack(header + "type=guns\ntitle=Street Kit\ndescription=Carbine, sidearm and knife.\nguns=298D4E30,5875B5DC,4969611C"));
        result.Add(new Pack(header + "type=challenge\ntitle=Hot Feet\ndescription=Survive 60 seconds.\nevent=Hot Feet"));
        result.Add(new Pack(header + "type=chaos\ntitle=Rush Hour\ndescription=Angry drivers and car swaps.\nswitches=10010\ninterval=15"));
        return result.GroupBy(p => p.Id).Select(g => g.First()).ToList();
    }

    sealed class LocalCopy
    {
        internal long Length;
        internal DateTime Modified;
        internal bool Owned;
        internal Pack Pack;
    }
    readonly Dictionary<string,LocalCopy> cache = new Dictionary<string,LocalCopy>(StringComparer.OrdinalIgnoreCase);

    List<LocalCopy> Installed(bool fresh, out int count)
    {
        count = 0;
        var copies = new List<LocalCopy>();
        if (!Regular(root, true) || !Regular(workshop, true)) return copies;
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var f in new DirectoryInfo(workshop).EnumerateFiles("*.mango").Take(MaxFiles))
        {
            count++;
            if (f.Length > MaxPack || !f.Extension.Equals(".mango", StringComparison.OrdinalIgnoreCase) ||
                (f.Attributes & FileAttributes.ReparsePoint) != 0) continue;
            try
            {
                LocalCopy item;
                if (fresh || !cache.TryGetValue(f.Name, out item) || item.Modified != f.LastWriteTimeUtc || item.Length != f.Length)
                {
                    string body = Read(f.FullName, MaxPack);
                    var pack = new Pack(body);
                    cache[f.Name] = item = new LocalCopy { Length = f.Length, Modified = f.LastWriteTimeUtc,
                        Owned = f.Name == pack.Name && body == pack.Body, Pack = pack };
                }
                names.Add(f.Name);
                copies.Add(item);
            }
            catch (InvalidDataException) { } // Leave invalid and newer pack formats alone.
            catch (DecoderFallbackException) { }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }
        foreach (string name in cache.Keys.Where(k => !names.Contains(k)).ToList()) cache.Remove(name);
        return copies;
    }

    public object State()
    {
        lock (gate)
        {
            string warning;
            var c = Snapshot(out warning);
            UsesLegacyWheel = warning == "" && !c.HasWheel;
            int count;
            var copies = Installed(false, out count).ToLookup(i => i.Pack.Id);
            var rows = new List<object>();
            foreach (var p in catalog)
                rows.Add(p.Row(false, copies.Contains(p.Id), copies[p.Id].Any(i => i.Owned)));
            foreach (var group in copies)
                if (!catalog.Any(p => p.Id == group.Key))
                    rows.Add(group.First().Pack.Row(true, true, group.Any(i => i.Owned)));
            var kits = copies.Count == 0 ? new object[0] : InstalledKits().Take(MaxFiles)
                .Where(k => k.Entries.All(p => copies.Contains(p.Id)))
                .Select(k => (object)new { id=k.Id, title=k.Title, author=k.Author,
                    items=k.Entries.Select(p => p.Id).ToArray() }).ToArray();
            return new { slot = c.Profile, modules = c.Rows[c.Profile], backups = BackupRows(), packs = rows, kits, warning };
        }
    }

    public void InstallPack(string id)
    {
        Pack p = catalog.FirstOrDefault(e => e.Id == id);
        Check(p != null, "Unknown Workshop pack.");
        InstallAll(new Collection("", "", new[]{p}));
    }

    public static string ValidatePack(string raw)
    {
        return new Pack(raw).ShareText;
    }

    public static object PreviewText(string raw)
    {
        return new Pack(raw).Row(true, false, false);
    }

    public string PackText(string id)
    {
        lock (gate)
        {
            int count;
            Pack p = catalog.FirstOrDefault(e => e.Id == id) ??
                     Installed(true, out count).Select(i => i.Pack).FirstOrDefault(e => e.Id == id);
            Check(p != null, "Pack unavailable. Refresh and try again.");
            return p.ShareText;
        }
    }

    static Collection ReadPack(string file, int limit = MaxCollection)
    {
        Check(file != null && Regex.IsMatch(file, @"\A[A-Za-z]:[\\/]") && file.IndexOf(':', 2) < 0 &&
              file.IndexOfAny(Path.GetInvalidPathChars()) < 0 &&
              Path.GetExtension(file).Equals(".mango", StringComparison.OrdinalIgnoreCase) &&
              !Regex.IsMatch(Path.GetFileName(file), @"^(?:CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9]) *\.",
                             RegexOptions.IgnoreCase | RegexOptions.CultureInvariant), "Choose a local .mango file.");
        file = Path.GetFullPath(file);
        DriveType drive = new DriveInfo(file.Substring(0, 3)).DriveType;
        Check(drive == DriveType.Fixed || drive == DriveType.Removable, "Choose a local .mango file.");
        var parents = new Stack<string>();
        for (var dir = Directory.GetParent(file); dir != null; dir = dir.Parent) parents.Push(dir.FullName);
        foreach (var dir in parents) Check(Regular(dir, true), "Folder unavailable.");
        return Collection.Parse(Read(file, limit));
    }

    // One transferable file, multiple independent native F11 presets. No paths,
    // scripts, compression, external assets or recursive collections.
    sealed class Collection
    {
        const string Header = "# Mango Manager collection\nformat=MANGO2\n";
        const string Bad = "Invalid Mango collection.";
        internal readonly Pack[] Entries;
        internal readonly string Title, Author, Body, Id;
        internal readonly bool Equippable;
        internal string KitName { get { return "kit_" + Id + ".kit"; } }
        internal Collection(string title, string author, Pack[] entries)
        {
            Entries = entries;
            Check(entries.Length >= 1 && entries.Length <= 12, "Choose 1 to 12 creations.");
            Check(entries.Select(p => p.Id).Distinct().Count() == entries.Length, "Remove duplicate creations.");
            if (entries.Length == 1) {
                Title = entries[0].Get("title"); Author = entries[0].Get("author");
                Body = entries[0].ShareText; Id = entries[0].Id;
                return;
            }
            Title = title.Trim(); Author = author.Trim();
            foreach (var value in new[]{Title,Author})
                Check(Pack.Label(value) && !value.Any(char.IsControl), Bad);
            Body = Header + "title=" + Title + "\nauthor=" + Author + "\ncount=" + entries.Length + "\n" +
                String.Concat(entries.Select(p => "---\n" + p.ShareText));
            var types = entries.Select(p => p.Get("type")).Distinct().ToArray();
            Equippable = types.Length == entries.Length && types.Length <= 3 &&
                types.All(t => t == "look" || t == "guns" || t == "car");
            Check(Utf8.GetByteCount(Body) <= (Equippable ? MaxPack : MaxCollection), "Collection too large.");
            using (var h = SHA256.Create())
                Id = BitConverter.ToString(h.ComputeHash(Utf8.GetBytes(Body))).Replace("-", "").ToLowerInvariant();
        }
        internal static Collection Parse(string raw)
        {
            Check(raw != null && raw.Length <= MaxCollection && Utf8.GetByteCount(raw) <= MaxCollection, Bad);
            raw = raw.TrimStart('\uFEFF').Replace("\r\n","\n");
            if (!raw.StartsWith(Header, StringComparison.Ordinal))
                return new Collection("", "", new[]{new Pack(raw)});
            string[] blocks = raw.Substring(Header.Length).Split(new[]{"\n---\n"}, 14, StringSplitOptions.None);
            Check(blocks.Length >= 3 && blocks.Length <= 13, Bad);
            var header = blocks[0].Split('\n');
            Check(header.Length == 3 && header[0].StartsWith("title=",StringComparison.Ordinal)
                  && header[1].StartsWith("author=",StringComparison.Ordinal)
                  && header[2] == "count=" + (blocks.Length-1), Bad);
            return new Collection(header[0].Substring(6), header[1].Substring(7), blocks.Skip(1).Select(s => new Pack(s)).ToArray());
        }
    }

    const int MaxCollection = 1024 * 1024;
    public static string Combine(string title, string author, string[] texts)
    {
        Check(texts != null && texts.Length <= 12 && title != null && author != null, "Invalid collection.");
        return new Collection(title, author, texts.Select(s => new Pack(s)).ToArray()).Body;
    }

    static bool Matches(string path, string body)
    {
        try { return Read(path, MaxPack) == body; }
        catch (InvalidDataException) { return false; }
        catch (DecoderFallbackException) { return false; }
        catch (IOException) { return false; }
        catch (UnauthorizedAccessException) { return false; }
    }

    object Describe(Collection group)
    {
        lock (gate)
        {
            int count;
            var copies = Installed(true, out count).ToLookup(i => i.Pack.Id);
            var rows = group.Entries.Select(p => p.Row(!catalog.Any(e => e.Id == p.Id),
                copies.Contains(p.Id), copies[p.Id].Any(i => i.Owned))).ToArray();
            if(rows.Length == 1)return rows[0];
            bool installed = group.Entries.All(p=>copies.Contains(p.Id)) &&
                (!group.Equippable || Matches(Path.Combine(workshop, group.KitName), group.Body));
            return new {id=group.Id, type="bundle",title=group.Title,author=group.Author,
                installed,equippable=group.Equippable,count=rows.Length,children=rows};
        }
    }
    void InstallAll(Collection group)
    {
        lock (gate)
        using (LockFile())
        {
            EnsureDirectory(workshop);
            int count;
            var copies = Installed(true, out count).ToLookup(i => i.Pack.Id);
            var added = new List<Pack>();
            var missing = group.Entries.Where(p=>!copies.Contains(p.Id)).ToList();
            Check(count + missing.Count <= MaxFiles, "Workshop full. Remove a pack and try again.");
            foreach(var p in missing)
                Check(!Regular(Path.Combine(workshop,p.Name),false),"Existing file changed. Review Workshop first.");
            string kit = group.Equippable ? Path.Combine(workshop, group.KitName) : null;
            if (kit != null)
            {
                if (Regular(kit, false))
                {
                    Check(Matches(kit, group.Body), "Existing kit changed. Review Workshop first.");
                    kit = null;
                }
                else Check(new DirectoryInfo(workshop).EnumerateFiles("*.kit").Take(MaxFiles).Count() < MaxFiles,
                    "Workshop full. Remove a pack and try again.");
            }
            try{
                foreach(var p in missing){
                    Write(Path.Combine(workshop, p.Name), p.Body, false);
                    added.Add(p);
                }
                // Publish the grouped entry last, after all children succeeded.
                if (kit != null) Write(kit, group.Body, false);
            }catch{
                foreach(var p in added){
                    try{
                        string path=Path.Combine(workshop,p.Name);
                        if(Matches(path,p.Body))File.Delete(path);
                    }catch(IOException){}catch(UnauthorizedAccessException){}
                }
                throw;
            }
        }
    }
    public object PreviewCollection(string raw){return Describe(Collection.Parse(raw));}
    public void AddCollection(string raw,string expectedId)
    {
        var group=Collection.Parse(raw);
        Check(group.Id==expectedId,"Pack changed. Please review again.");
        InstallAll(group);
    }
    public object PreviewPack(string file)
    {
        return Describe(ReadPack(file));
    }
    public void ImportPack(string file, string expectedId)
    {
        var group = ReadPack(file);
        Check(group.Id == expectedId, "Pack changed after preview. Please reopen it.");
        InstallAll(group);
    }

    internal void QueueStudio(string request, int pid)
    {
        const string pattern=@"\A[01] (M [a-z0-9_]{1,96} (?:[0-9]|[1-9][0-9]|1[01][0-9]|12[0-7])|R|I [0-5]|(?:A [0-4] [0-5]|E) [0-4] (?:[0-9]{1,2}|[12][0-9]{2}|300)|W [0-9A-F]{8}|[FB](?: [a-z_]{1,32}=-?[0-9]{1,3}){1,36})\z";
        Check(pid>0 && request!=null && request.Length<=4096 && Regex.IsMatch(request,pattern,RegexOptions.CultureInvariant),
              "Invalid studio selection.");
        if(request[2]=='B'||request[2]=='F'){
            var names=new HashSet<string>();
            foreach(var pair in request.Substring(4).Split(' ')){
                var field=pair.Split('=');
                int value=int.Parse(field[1],CultureInfo.InvariantCulture);
                Check(names.Add(field[0]) && value>=-100 && value<=(request[2]=='F'?100:150),"Invalid studio selection.");
            }
        }
        lock(gate)
        using(LockFile()){
            EnsureDirectory(workshop);
            string path=Path.Combine(workshop,"studio_"+pid.ToString(CultureInfo.InvariantCulture)+".request");
            Check(!Regular(path,false),"A Workshop request is already pending.");
            Write(path,request,false);
        }
    }

    internal void QueueDesign(string raw, int pid)
    {
        var group = Collection.Parse(raw);
        QueueReviewedKit(group, group.Id, pid);
    }

    internal void QueueKit(string raw, string expectedId, int pid)
    {
        Check(raw != null && raw.Length <= MaxPack && Utf8.GetByteCount(raw) <= MaxPack, "Invalid kit size.");
        QueueReviewedKit(Collection.Parse(raw), expectedId, pid);
    }

    internal void QueueKitFile(string file, string expectedId, int pid)
    {
        QueueReviewedKit(ReadPack(file, MaxPack), expectedId, pid);
    }

    void QueueReviewedKit(Collection group, string expectedId, int pid)
    {
        Check(pid > 0 && group.Equippable, "Choose an outfit, weapons or vehicle kit for the active game.");
        Check(group.Id == expectedId, "Pack changed after preview. Please reopen it.");
        lock (gate)
        using (LockFile())
        {
            EnsureDirectory(workshop);
            string path = Path.Combine(workshop, "play_" + pid.ToString(CultureInfo.InvariantCulture) + ".request");
            Check(!Regular(path, false), "A Workshop request is already pending.");
            Write(path, group.Body, false);
        }
    }

    // A filename alone does not establish ownership. Validate the complete
    // canonical content and its digest, preserving renamed and edited kits.
    Collection CheckedKit(string path)
    {
        var raw = Read(path, MaxPack);
        var group = Collection.Parse(raw);
        Check(group.Equippable && Path.GetFileName(path) == group.KitName && raw == group.Body,
              "Pack changed after preview. Please reopen it.");
        return group;
    }
    IEnumerable<Collection> InstalledKits()
    {
        foreach (var file in new DirectoryInfo(workshop).EnumerateFiles("kit_*.kit"))
        {
            if (!Regex.IsMatch(file.Name, @"\Akit_[a-f0-9]{64}\.kit\z") ||
                (file.Attributes & FileAttributes.ReparsePoint) != 0 || file.Length > MaxPack) continue;
            Collection group;
            try { group = CheckedKit(file.FullName); }
            catch (InvalidDataException) { continue; }
            catch (DecoderFallbackException) { continue; }
            catch (IOException) { continue; }
            catch (UnauthorizedAccessException) { continue; }
            yield return group;
        }
    }
    IEnumerable<KeyValuePair<string,string>> RelatedKits(string id)
    {
        foreach (var group in InstalledKits())
            if(group.Entries.Any(e => e.Id == id))
                yield return new KeyValuePair<string,string>(Path.Combine(workshop,group.KitName), group.Body);
    }
    internal void QueueInstalledKit(string id, int pid)
    {
        lock (gate)
        {
            Check(id != null && Regex.IsMatch(id, @"\A[a-f0-9]{64}\z") &&
                  Regular(root, true) && Regular(workshop, true), "Pack unavailable. Refresh and try again.");
            var group = CheckedKit(Path.Combine(workshop, "kit_" + id + ".kit"));
            QueueReviewedKit(group, id, pid);
        }
    }

    public void RemovePack(string id)
    {
        lock (gate)
        using (LockFile())
        {
            int count;
            var copy = Installed(true, out count).FirstOrDefault(i => i.Owned && i.Pack.Id == id);
            Check(copy != null, "Cannot remove a user-created or modified file.");
            string source = Path.Combine(workshop, copy.Pack.Name);
            string archive = Path.Combine(workshop, "Removed");
            EnsureDirectory(archive);
            var targets = RelatedKits(id).ToList();
            targets.Add(new KeyValuePair<string,string>(source, copy.Pack.Body));
            var moved = new Stack<KeyValuePair<string,string>>();
            try
            {
                foreach (var item in targets)
                {
                    Check(Matches(item.Key, item.Value), "This pack was modified. Refresh and retry.");
                    string dest = Path.Combine(archive, Guid.NewGuid().ToString("N") + Path.GetExtension(item.Key));
                    File.Move(item.Key, dest);
                    moved.Push(new KeyValuePair<string,string>(dest, item.Key));
                }
            }
            catch
            {
                // Restore in reverse order. A conflicting new file stays in
                // place and the original remains recoverable in Removed.
                foreach (var item in moved)
                    try { File.Move(item.Key, item.Value); }
                    catch (IOException) { } catch (UnauthorizedAccessException) { }
                throw;
            }
        }
    }
}
