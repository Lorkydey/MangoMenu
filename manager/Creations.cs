using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

// Only the public metadata and opaque identifiers cross the bridge. Resolve the id again against
// the saves before exporting, so a deleted or changed slot is never shared.
internal sealed class MangoCreation
{
    public readonly string id, type, title, description, character;
    readonly string payload;
    internal readonly MangoCreations.Source source;
    internal readonly string slot, ticket;
    internal int copies = 1;

    internal static string Digest(byte[] bytes)
    {
        using (var hash = SHA256.Create())
            return BitConverter.ToString(hash.ComputeHash(bytes)).Replace("-", "").ToLowerInvariant();
    }

    internal MangoCreation(MangoCreations.Source file, string key, string kind, string name, string detail, string who, string data)
    {
        type = kind;
        title = name;
        description = detail;
        character = who;
        payload = data;
        string original = Pack(name, "Local", detail);
        id = Digest(Encoding.UTF8.GetBytes(original));
        // Identical exports can live in different slots. A delete confirmation
        // belongs only to the exact file revision and row that was displayed.
        source = file;
        slot = key;
        ticket = Digest(Encoding.UTF8.GetBytes(id + "\n" + file.path + "\n" + key + "\n" + file.digest));
    }

    public string Pack(string title, string author, string description)
    {
        if (new[] {title, author, description}.Any(s => s == null || s.Length > 168 || s.Any(char.IsControl)))
            throw new InvalidDataException("Use a single line for each field.");
        title = title.Trim();
        // Vehicle imports read the name inside build, not the pack title.
        string data = type == "car" ? "build=" + title + payload.Substring(payload.IndexOf('|')) : payload;
        return MangoStore.ValidatePack("format=MANGO1\ntype=" + type + "\ntitle=" + title + "\nauthor=" + author.Trim() +
            "\ndescription=" + description.Trim() + "\n" + data + "\n");
    }
}

// Read only explicit user saves. Never export entire INIs, preferences,
// character backups, automatic snapshots, mod files or referenced assets.
internal static class MangoCreations
{
    const string Lucia = "0x6B13B6B43F959856", Jason = "0xFBF1DAE41545B75D";
    static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);

    static bool Regular(string path, bool directory)
    {
        var attr = File.GetAttributes(path);
        return (attr & (FileAttributes.ReparsePoint | FileAttributes.Offline | FileAttributes.Device)) == 0 &&
               ((attr & FileAttributes.Directory) != 0) == directory;
    }

    internal sealed class Source
    {
        internal readonly string path;
        internal readonly int maxBytes;
        internal string digest;
        internal Source(string path, int maxBytes = 131072) { this.path = path; this.maxBytes = maxBytes; }
    }

    static string[] Lines(Source source)
    {
        string path = source.path;
        try
        {
            if (!File.Exists(path) || !Regular(path, false)) return new string[0];
            using (var file = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read | FileShare.Delete))
            {
                if (file.Length > source.maxBytes) return new string[0];
                using (var reader = new BinaryReader(file))
                {
                    int size = (int)file.Length;
                    var bytes = reader.ReadBytes(size);
                    if (bytes.Length != size) return new string[0];
                    // Bound line count before Split, even for damaged files.
                    int separators = 0;
                    foreach (byte value in bytes)
                        if ((value == '\n' || value == '\r') && ++separators > 16384) return new string[0];
                    source.digest = MangoCreation.Digest(bytes);
                    return Utf8.GetString(bytes).TrimStart('\uFEFF').Split(new[] {'\n','\r'}, StringSplitOptions.RemoveEmptyEntries);
                }
            }
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
        catch (DecoderFallbackException) { }
        return new string[0];
    }

    static Dictionary<string,string> Ini(Source source)
    {
        var result = new Dictionary<string,string>(StringComparer.Ordinal);
        foreach (var raw in Lines(source))
        {
            string line = raw.Trim();
            if (line.Length == 0 || line[0] == '#' || line[0] == ';') continue;
            int eq = line.IndexOf('=');
            if (eq < 1 || eq > 64 || line.Length > 60064) continue;
            string key = line.Substring(0, eq).Trim();
            if (result.Count >= 4096 || result.ContainsKey(key))
            {
                result.Clear();
                break;
            }
            result.Add(key, line.Substring(eq + 1).Trim());
        }
        return result;
    }

    static string Get(Dictionary<string,string> file, string key, string fallback = "")
    {
        string value;
        return file.TryGetValue(key, out value) && value.Length != 0 ? value : fallback;
    }

    static void Add(List<MangoCreation> list, Source source, string slot, string kind, string name, string detail, string data, string who = "")
    {
        try { list.Add(new MangoCreation(source, slot, kind, name, detail, who, data)); }
        catch (InvalidDataException) { } // One damaged save must not hide good ones.
    }

    static string Character(string model)
    {
        switch (model.ToUpperInvariant())
        {
            case "LUCIA": case "PLAYER_LUCIA": case "PLAYER_STORY000_00": case "0X6B13B6B43F959856": return "Lucia";
            case "JASON": case "PLAYER_JASON": case "PLAYER_STORY000_01": case "0XFBF1DAE41545B75D": return "Jason";
            default: return model;
        }
    }

    // Story slots store wardrobe item ids and a live snapshot. Workshop's
    // importLook expects the generic slot serializer in wardrobe.cpp instead.
    // Preserve all exact metadata. For unkeyed wardrobe items use the same
    // default-pack fallback as capture(), resolved for the recipient's body.
    static string StoryLook(string data)
    {
        var items = new List<string>();
        var keys = new Dictionary<string,string>();
        var exact = new List<string>();
        string look = null;
        bool transformed = false;
        foreach (string field in data.Split(','))
        {
            string word = field.Trim();
            if (word.StartsWith("=", StringComparison.Ordinal))
            {
                string[] fields = word.Substring(1).ToUpperInvariant().Split(':');
                if (fields.Length != 2 && fields.Length != 5) return null;
                if (fields.Length == 5) keys[fields[0]] = fields[2] + ":" + fields[3];
                exact.Add("=" + string.Join(":", fields));
            }
            else if (look == null && Regex.IsMatch(word, @"\Alook:[0-9]{1,4}\z"))
                look = word;
            else if (!transformed && Regex.IsMatch(word, @"\Awear:[0-9A-Fa-f]{16}:[0-9]{1,4}\z"))
                transformed = true;
            else if (Regex.IsMatch(word, @"\A(?:live:)?[0-9A-Fa-f]{8}\z"))
                items.Add(word.Substring(word.Length - 8).ToUpperInvariant());
            else return null;
        }
        // A separate Wear Their Look controller is not part of MANGO1.
        if (transformed && exact.Count == 0) return null;
        var tokens = new List<string>();
        if (look != null) tokens.Add(look);
        foreach (var item in items.Distinct())
        {
            string key;
            tokens.Add(keys.TryGetValue(item, out key) ? key : "00000000" + item + ":00000000");
        }
        tokens.AddRange(exact);
        return string.Join(",", tokens);
    }

    static void Outfit(List<MangoCreation> list, Source source, string key, string raw, string slot, string name, bool clothesOnly)
    {
        int bar = raw.IndexOf('|');
        if (bar < 1 || bar > 64) return;
        string who = Character(raw.Substring(0, bar));
        if (name.Length == 0) name = who + " outfit " + slot;
        string detail = who + " · Outfit " + slot + (clothesOnly ? " · Clothes only" : "");
        Add(list, source, key, "look", name, detail, "look=" + raw, who);
    }

    static void Outfits(List<MangoCreation> list, string root, bool npcs)
    {
        var source = new Source(Path.Combine(root, npcs ? "saved_npcs.ini" : "outfits.ini"), 12 * 1024 * 1024);
        var file = Ini(source);
        if (file.Count == 0) return;
        if (!npcs && Get(file, "slot.namesMigrated").Length == 0)
        {
            // Same precedence as wardrobe::loadOutfits, without writing migration state.
            foreach (var old in Ini(new Source(Path.Combine(root, "outfit_names.ini"))))
                if (old.Key.StartsWith("slot.", StringComparison.Ordinal) && Get(file, old.Key).Length != 0 &&
                    Get(file, old.Key + ".name").Length == 0) file[old.Key + ".name"] = old.Value;
        }
        string[] prefixes = npcs ? new[] {"npc."} : new[] {"jason_", "lucia_", "slot."};
        foreach (string prefix in prefixes)
        for (int i = 1; i <= 200; i++)
        {
            string key = prefix + i;
            string raw = Get(file, key);
            if (raw.Length == 0 || raw.Length > 16384) continue;
            bool clothesOnly = raw.Contains("wear:");
            if (prefix == "jason_" || prefix == "lucia_")
            {
                string outfit = StoryLook(raw);
                if (string.IsNullOrEmpty(outfit)) continue;
                raw = (prefix == "jason_" ? Jason : Lucia) + "|" + outfit;
            }
            Outfit(list, source, key, raw, i.ToString(CultureInfo.InvariantCulture), Get(file, key + ".name"), clothesOnly);
        }
        if (npcs) return;
        // Old per-model saves predate slot.N. Convert in memory only.
        foreach (var row in file.Where(kv => kv.Key.StartsWith("model.", StringComparison.Ordinal)).Take(200))
        {
            var old = Regex.Match(row.Key, @"\Amodel\.([a-zA-Z0-9_]{1,64})_([1-9][0-9]{0,2})\z");
            if (old.Success && int.Parse(old.Groups[2].Value, CultureInfo.InvariantCulture) <= 200)
                Outfit(list, source, row.Key, old.Groups[1].Value + "|" + row.Value, old.Groups[2].Value, Get(file, row.Key + ".name"), false);
        }
    }

    static void Cars(List<MangoCreation> list, string root, string filename, string prefix)
    {
        var source = new Source(Path.Combine(root, filename), 12 * 1024 * 1024);
        var file = Ini(source);
        for (int i = 1; i <= 200; i++)
        {
            string build = Get(file, prefix + i);
            string[] fields = build.Split('|');
            if (fields.Length != 8 && fields.Length != 9) continue;
            Add(list, source, prefix + i, "car", fields[0], fields[1] + " · Saved build", "build=" + build);
        }
    }

    static string Hex(string word)
    {
        uint n;
        word = word.Trim();
        if (word.StartsWith("0x", StringComparison.OrdinalIgnoreCase)) word = word.Substring(2);
        return word.Length <= 8 && uint.TryParse(word, NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out n)
            ? n.ToString("X8", CultureInfo.InvariantCulture) : null;
    }

    static string[] Ids(string text, int limit)
    {
        string[] fields = text.Split(',');
        if (fields.Length > limit) return null;
        var ids = fields.Select(Hex).ToArray();
        return ids.Contains(null) || ids.Contains("00000000") || ids.Distinct().Count() != ids.Length ? null : ids;
    }

    static void Guns(List<MangoCreation> list, string root)
    {
        int count = 0;
        var source = new Source(Path.Combine(root, "loadouts.txt"), 1024 * 1024);
        int row = 0;
        foreach (string raw in Lines(source))
        {
            row++;
            if (count == 256) break;
            string line = raw.Trim();
            if (line.Length == 0 || line[0] == '#' || line.Length > 4096) continue;
            string[] cols = line.Split('|');
            if (cols.Length < 2 || cols.Length > 4) continue;
            string[] guns = Ids(cols[1], 6);
            if (guns == null) continue;
            string drawn = cols.Length > 2 && cols[2].Length > 0 ? Hex(cols[2]) : "00000000";
            if (drawn != "00000000" && !guns.Contains(drawn)) continue;
            var data = new List<string> {"guns=" + string.Join(",", guns), "drawn=" + drawn};
            bool valid = true;
            int parts = 0;
            if (cols.Length == 4 && cols[3].Length > 0)
            foreach (string record in cols[3].Split(';'))
            {
                string[] pair = record.Split(':');
                string gun = Hex(pair[0]);
                if (pair.Length != 2 || !guns.Contains(gun)) { valid = false; break; }
                // Omission means leave fitted, '-' explicitly removes attachments.
                var ids = pair[1] == "-" ? new string[0] : Ids(pair[1], 40);
                if (ids == null) { valid = false; break; }
                parts += ids.Length;
                data.Add("mod." + gun + "=" + (ids.Length == 0 ? "-" : string.Join(",", ids)));
            }
            if (!valid) continue;
            string detail = guns.Length + (guns.Length == 1 ? " weapon" : " weapons");
            if (parts > 0) detail += " · " + parts + (parts == 1 ? " attachment" : " attachments");
            Add(list, source, row.ToString(CultureInfo.InvariantCulture), "guns", cols[0].Trim(), detail, string.Join("\n", data));
            count++;
        }
    }

    static void Scenes(List<MangoCreation> list, string root)
    {
        for (int i = 1; i <= 16; i++)
        {
            var source = new Source(Path.Combine(root, "scene_" + i + ".ini"));
            var file = Ini(source);
            int count;
            if (!int.TryParse(Get(file, "count"), out count) || count < 1 || count > 96) continue;
            var data = new List<string> {"count=" + count};
            foreach (var pair in file)
                if (Regex.IsMatch(pair.Key, @"\Aobject\.[0-9]{1,2}(?:\.path\.[0-9]{1,2})?\z"))
                    data.Add(pair.Key + "=" + pair.Value);
            Add(list, source, "", "scene", "Scene " + i, count + (count == 1 ? " object" : " objects"), string.Join("\n", data));
        }
    }

    static string Colour(string value)
    {
        if (Regex.IsMatch(value, @"\A#?[a-fA-F0-9]{6}(?:[a-fA-F0-9]{2})?\z"))
        {
            value = value.TrimStart('#').ToUpperInvariant();
            return value.Length == 6 ? value + "FF" : value;
        }
        var rgb = value.Split(',');
        if (rgb.Length != 3 && rgb.Length != 4) return "";
        string hex = "";
        foreach (var part in rgb)
        {
            byte n;
            if (!byte.TryParse(part.Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out n)) return "";
            hex += n.ToString("X2", CultureInfo.InvariantCulture);
        }
        return rgb.Length == 3 ? hex + "FF" : hex;
    }

    static void Themes(List<MangoCreation> list, string root)
    {
        string dir = Path.Combine(root, "themes");
        if (!Directory.Exists(dir) || !Regular(dir, true)) return;
        foreach (var path in Directory.EnumerateFiles(dir, "*.ini").Take(64).OrderBy(f => f, StringComparer.OrdinalIgnoreCase))
        {
            if (!Path.GetExtension(path).Equals(".ini", StringComparison.OrdinalIgnoreCase)) continue;
            string name = Path.GetFileNameWithoutExtension(path);
            if (name.Equals("mango", StringComparison.OrdinalIgnoreCase) || name.Equals("midnight_gold", StringComparison.OrdinalIgnoreCase)
                || name.StartsWith("shared_", StringComparison.OrdinalIgnoreCase)) continue;
            var source = new Source(path);
            var file = Ini(source);
            string a = Colour(Get(file, "accent")), b = Colour(Get(file, "accent2"));
            if (a.Length != 8 || b.Length != 8) continue;
            Add(list, source, "", "theme", Get(file, "name", name), "Accent palette", "accent=" + a + "\naccent2=" + b);
        }
    }

    const string Changed = "This save changed. Refresh and try again.";

    // Keep unrelated rows byte-for-byte, including comments, malformed saves,
    // a UTF-8 BOM, mixed line endings and an unterminated last line.
    static string WithoutRow(MangoCreation item, byte[] bytes)
    {
        string text = Utf8.GetString(bytes);
        int start = 0, row = 0, removed = 0;
        while (start < text.Length && text[start] == '\uFEFF') start++;
        var result = new StringBuilder(text.Length);
        result.Append(text, 0, start);
        var separators = new[] { '\r', '\n' };
        while (start < text.Length)
        {
            int end = text.IndexOfAny(separators, start);
            if (end < 0) end = text.Length;
            int next = end;
            if (next < text.Length && text[next] == '\r') next++;
            if (next < text.Length && text[next] == '\n') next++;
            if (end > start) row++; // Lines() skips empty lines, but counts comments.
            bool skip = false;
            if (item.type == "guns")
            {
                skip = end > start && row.ToString(CultureInfo.InvariantCulture) == item.slot;
                if (skip) removed++;
            }
            else
            {
                string line = text.Substring(start, end - start).Trim();
                int eq = line.IndexOf('=');
                if (eq > 0)
                {
                    string key = line.Substring(0, eq).Trim();
                    if (key == item.slot) { removed++; skip = true; }
                    else if (item.type == "look" && key == item.slot + ".name") skip = true;
                }
            }
            if (!skip) result.Append(text, start, next - start);
            start = next;
        }
        if (removed != 1) throw new InvalidDataException(Changed);
        return result.ToString();
    }

    static void ArchiveFolder(string path)
    {
        if (!Directory.Exists(path)) Directory.CreateDirectory(path);
        if (!Regular(path, true)) throw new IOException("Cannot create the data folder.");
    }

    // Only the native scanner supplies a path. Called while holding manager.lock.
    internal static void Delete(string dataDir, string id, string ticket)
    {
        var item = Read(dataDir).FirstOrDefault(c => c.id == id && c.ticket == ticket);
        if (item == null) throw new InvalidDataException(Changed);
        string path = item.source.path;
        string folder = Path.Combine(Path.GetFullPath(dataDir), "ManagerBackups");
        ArchiveFolder(folder);
        folder = Path.Combine(folder, "Creations");
        ArchiveFolder(folder);
        string backup = Path.Combine(folder, DateTime.UtcNow.ToString("yyyyMMdd-HHmmss", CultureInfo.InvariantCulture)
            + "-" + Guid.NewGuid().ToString("N") + "-" + Path.GetFileName(path));
        if (!Regular(path, false) || !Regular(Path.GetDirectoryName(path), true))
            throw new IOException(Changed);
        using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read | FileShare.Delete))
        using (var reader = new BinaryReader(stream))
        {
            if (stream.Length > item.source.maxBytes) throw new IOException(Changed);
            var bytes = reader.ReadBytes((int)stream.Length);
            if (MangoCreation.Digest(bytes) != item.source.digest) throw new IOException(Changed);
            if (item.type == "theme" || item.type == "scene")
            {
                File.Move(path, backup);
                return;
            }
            var body = Utf8.GetBytes(WithoutRow(item, bytes));
            string temp = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
            bool created = false;
            try
            {
                using (var output = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                {
                    created = true;
                    output.Write(body, 0, body.Length);
                    output.Flush(true);
                }
                // A game save may have atomically replaced the name while we
                // were writing. Never apply this selection to a newer file.
                if (!Regular(path, false) || new FileInfo(path).Length != bytes.Length ||
                    !File.ReadAllBytes(path).SequenceEqual(bytes)) throw new IOException(Changed);
                File.Replace(temp, path, backup);
                created = false;
            }
            finally { if (created) File.Delete(temp); }
        }
    }

    public static List<MangoCreation> Read(string dataDir)
    {
        var list = new List<MangoCreation>();
        if (string.IsNullOrEmpty(dataDir) || !Regex.IsMatch(dataDir, @"\A[A-Za-z]:[\\/]") || dataDir.IndexOf(':', 2) >= 0)
            return list;
        try
        {
            var dir = new DirectoryInfo(dataDir);
            if (dir.Parent == null || !dir.Exists) return list;
            for (var parent = dir; parent != null; parent = parent.Parent)
                if (!Regular(parent.FullName, true)) return list;
            string root = dir.FullName;
            Outfits(list, root, false);
            Outfits(list, root, true);
            Cars(list, root, "vehicle_favorites.ini", "favorite.");
            Cars(list, root, "vehicles_saved.ini", "slot.");
            Guns(list, root);
            Scenes(list, root);
            Themes(list, root);
        }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
        catch (ArgumentException) { }
        catch (NotSupportedException) { }
        return list.GroupBy(item => item.id).Select(group => {
            var first = group.First();
            first.copies = group.Count();
            return first;
        }).ToList();
    }
}
