using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

// Offline projection of the native F11 locker and its exact inventory slots.
// Weapons.txt can supply local labels, never new IDs or compatibility data.
internal static class GunDesk
{
    sealed class Part
    {
        public string id, group, name;
    }
    sealed class Weapon
    {
        public string id, group, name;
        public List<Part> parts = new List<Part>();
    }
    static readonly Dictionary<string, int> Limits = new Dictionary<string, int>
    {
        { "Long Guns", 2 }, { "Handguns", 2 }, { "Melee", 1 }, { "Throwables", 1 }
    };
    static readonly List<string[]> PresetRows = new List<string[]>();
    static readonly Dictionary<string, Weapon> Weapons = Load();

    static Dictionary<string,Weapon> Load()
    {
        var result = new Dictionary<string,Weapon>(StringComparer.Ordinal);
        using (var stream = typeof(GunDesk).Assembly.GetManifestResourceStream("gun-desk.txt"))
        using (var reader = new StreamReader(stream, Encoding.UTF8))
        {
            string line;
            while ((line = reader.ReadLine()) != null)
            {
                string[] fields = line.Split('|');
                if (fields[0] == "W")
                    result.Add(fields[1], new Weapon { id = fields[1], group = fields[2], name = fields[3] });
                else if (fields[0] == "P")
                    result[fields[1]].parts.Add(new Part { id = fields[2], group = fields[3], name = fields[4] });
                else if (fields[0] == "L" && fields.Length == 11)
                    PresetRows.Add(fields);
                else throw new InvalidDataException("Invalid equipment table.");
            }
        }
        foreach (Weapon w in result.Values)
        {
            // Different inventory IDs can use the same mounted mesh.
            foreach (var rows in w.parts.GroupBy(p => p.name).Where(g => g.Count() > 1))
            {
                int index = 0;
                foreach (Part part in rows) part.name += " " + (char)('A' + index++);
            }
        }
        return result;
    }

    static Dictionary<string,string> Labels(string dir)
    {
        var labels = Weapons.Values.ToDictionary(w => w.id, w => w.name);
        if (!String.IsNullOrEmpty(dir) && Regex.IsMatch(dir, @"\A[A-Za-z]:[\\/]") && dir.IndexOf(':', 2) < 0)
        {
            try
            {
                var file = new FileInfo(Path.Combine(dir, "weapons.txt"));
                const FileAttributes blocked = FileAttributes.ReparsePoint | FileAttributes.Offline | FileAttributes.Device;
                var parent = file.Directory;
                while (parent != null && (parent.Attributes & blocked) == 0) parent = parent.Parent;
                if (parent == null && file.Exists && (file.Attributes & blocked) == 0 && file.Length <= 262144)
                {
                    using (var input = new FileStream(file.FullName, FileMode.Open, FileAccess.Read, FileShare.Read | FileShare.Delete))
                    using (var reader = new StreamReader(input, new UTF8Encoding(false, true)))
                    {
                        if (input.Length <= 262144)
                        {
                            string line;
                            while ((line = reader.ReadLine()) != null)
                            {
                                int split = line.IndexOf('|');
                                if (split != 10 || !line.StartsWith("0x", StringComparison.OrdinalIgnoreCase)) continue;
                                string id = line.Substring(2, 8).ToUpperInvariant();
                                string name = line.Substring(split + 1).Trim();
                                if (labels.ContainsKey(id) && name.Length > 0 && name.Length <= 80 &&
                                    !name.Any(char.IsControl) && !name.Contains("|")) labels[id] = name;
                            }
                        }
                    }
                }
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
            catch (ArgumentException) { }
            catch (NotSupportedException) { }
        }
        foreach (var duplicate in labels.ToArray().GroupBy(e => e.Value, StringComparer.OrdinalIgnoreCase).Where(g => g.Count() > 1))
        {
            int index = 0;
            foreach (var entry in duplicate.OrderBy(e => e.Key, StringComparer.Ordinal))
                labels[entry.Key] += " (" + (++index) + ")";
        }
        return labels;
    }

    public static object Catalog(string dataDir)
    {
        var labels = Labels(dataDir);
        var items = Weapons.Values.OrderBy(w => w.group == "Long Guns" ? 0 : w.group == "Handguns" ? 1 :
                w.group == "Melee" ? 2 : 3)
            .ThenBy(w => labels[w.id], StringComparer.OrdinalIgnoreCase)
            .Select(w => new { w.id, name = labels[w.id], w.group,
                parts = w.parts.OrderBy(p => p.group == "Muzzle" ? "" : p.group, StringComparer.Ordinal)
                    .ThenBy(p => p.name, StringComparer.Ordinal)
                    .Select(p => new { p.id, p.name, p.group }).ToArray() }).ToArray();
        // Both parts are standard-base inventory mod IDs, not drawable IDs.
        var robbery = new[] {
            new { id = "9B877501", parts = new[] { "EE1562E6" } }, // Vom Feuer VF5
            new { id = "5875B5DC", parts = new[] { "A789560F" } }  // Klose K17
        };
        var presets = PresetRows.Select(row => new {
            id = row[2], name = row[3], fr = row[4],
            labels = row.Skip(5).ToDictionary(x => x.Substring(0,2), x => x.Substring(3)),
            weapons = row[1].Split(',').Select(id => new { id, parts = new string[0] }).ToArray()
        }).ToArray();
        return new { items, robbery, presets };
    }

    static string Header(string value)
    {
        if (value == null || value.Length > 80 || value.Any(char.IsControl) || value.Contains("|"))
            throw new InvalidDataException("Invalid loadout name or author.");
        return value.Trim();
    }

    public static string Pack(string dataDir, string[] ids, string[][] parts, string title, string author)
    {
        title = Header(title);
        author = String.IsNullOrWhiteSpace(author) ? "Local" : Header(author);
        if (ids == null || parts == null || ids.Length == 0 || ids.Length > 6 || ids.Length != parts.Length)
            throw new InvalidDataException("Choose 1 to 6 weapons and one setup per weapon.");
        var selected = new HashSet<string>();
        var remaining = new Dictionary<string,int>(Limits);
        var mods = new StringBuilder();
        for (int i = 0; i < ids.Length; i++)
        {
            Weapon w;
            if (ids[i] == null || !Weapons.TryGetValue(ids[i], out w) || !selected.Add(w.id))
                throw new InvalidDataException("Unknown or duplicate weapon.");
            if (--remaining[w.group] < 0)
                throw new InvalidDataException(w.group + " (" + Limits[w.group] + " max).");
            string[] requested = parts[i];
            if (requested == null || requested.Length > 40)
                throw new InvalidDataException("Invalid attachment list.");
            var slots = new HashSet<string>();
            foreach (string id in requested)
            {
                Part part = w.parts.Find(p => p.id == id);
                if (part == null || !slots.Add(part.group))
                    throw new InvalidDataException("Invalid or conflicting part on " + w.name + ".");
            }
            // An empty configured slot list means reset to standard. Devices
            // without any available slots must not trigger the parts worker.
            if (w.parts.Count != 0)
                mods.Append("mod.").Append(w.id).Append('=')
                    .Append(requested.Length == 0 ? "-" : String.Join(",", requested)).Append('\n');
        }
        return MangoStore.ValidatePack("format=MANGO1\ntype=guns\ntitle=" + title + "\nauthor=" + author +
            "\nguns=" + String.Join(",", ids) + "\ndrawn=" + ids[0] + "\n" + mods);
    }
}
