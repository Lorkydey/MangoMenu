using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

// Workshop cars use the same local game tables as models.cpp and vehshop.cpp.
// Match both the preset's kit and the model-specific part lists. A part named
// "Black" alone can be a rim or an interior part, not a body-colour option.
internal static class CarDesk
{
    sealed class Car
    {
        internal string Id, Title, Group, Key;
        internal Variant Black;
        internal readonly List<Variant> Variants = new List<Variant>();
        internal readonly List<Upgrade> Upgrades = new List<Upgrade>();
        internal readonly List<Accessory> Mods = new List<Accessory>();
        // Index zero preserves the original automatic choice per window.
        internal readonly string[] Tints = new string[4];
    }

    sealed class Variant
    {
        internal string Model, Name, Preset, Kit;
    }

    // Verify both the catalog's native slot and the item's model-specific
    // availability. Never accept raw slot/part pairs from a workshop draft.
    sealed class Upgrade
    {
        internal string Slot, Id, Group;
        internal int Level;
    }

    // Display groups only. Slot IDs for these parts belong to the game, not
    // to the translated shop labels. The ASI resolves each one at spawn.
    sealed class Accessory
    {
        internal string Key, Group, Name;
    }

    static readonly HashSet<string> Excluded = new HashSet<string> {
        "00000000","FFFFFFFF","7AA9E314","BCBDA116","94B4B4BC","94DD81F3","74B1193B","BB95F893" };
    static readonly Regex AccessoryName = new Regex(
        @"\b(?:(?<canards>canards?)|(?<diffuser>diffusers?)|(?<exhaust>exhausts?|pipes|tips|mufflers?)|"+
        @"(?<skirts>skirts?|side steps)|(?<splitter>splitters?)|(?<roll>roll cages?)|"+
        @"(?<lights>headlights?|headlight tint|tail light tint|roof lights?|hood lights?)|"+
        @"(?<spoiler>spoilers?|wing(?! (?:mirrors?|vents?|flaps?|lights?|skirts?)))|"+
        @"(?<roof>roof (?:scoops?|racks?|boxes|box|rails?|bars?))|(?<hood>hoods?)|"+
        @"(?<front>front bumper)|(?<rear>rear bumper)|(?<fender>fenders?|arches)|"+
        @"(?<seat>seats?)|(?<lettering>tire lettering|tyre lettering)|(?<rimPaint>rim colorway)|"+
        @"(?<wheel>rims|open fives|multispokes?)|(?<factory>factory wheel layout)|"+
        @"(?<caliper>calipers?(?! angle))|(?<disc>brakediscs?|brake discs?)|(?<brakes>brake preset)|"+
        @"(?<plate>plate frame|plate [0-9]+)|(?<interior>interior colorway)|"+
        @"(?<tune>engine tune [0-9]+)|(?<suspension>factory suspension [0-9]+)|(?<nitrous>nitrous boost)|"+
        @"(?<wrap>livery (?:[0-9]+|layer 2)|stripes?|rally racer|race track pro|sponsor|pro-racer|"+
        @"artist [^0-9]+|speedlines|cyberlines|cybernetik|cyber runner|super-racer|competition wrap|"+
        @"viper fangs|bionic skin|mystery paint job|raceway|zenshin blade|dori jungle|venturas blvd))\b",
        RegexOptions.IgnoreCase|RegexOptions.CultureInvariant|RegexOptions.Compiled);
    static readonly string[] AccessoryGroups = AccessoryName.GetGroupNames().Skip(1).ToArray();
    static readonly Regex UnsafeName = new Regex(
        @"\b(?:restore|damaged|broken|missing|deleted?|remove|removal|stock|default|no|off|empty|tracker|destroyed|invisible|disable|reference|uninstall|dmg|paint wear|dependant|dummy|blank|placeholder|test)\b",
        RegexOptions.IgnoreCase|RegexOptions.CultureInvariant|RegexOptions.Compiled);
    static Accessory Classify(string id,string name)
    {
        if(Excluded.Contains(id)||!Label(name)||UnsafeName.IsMatch(name)||name.Contains("Sticker"))return null;
        var m=AccessoryName.Match(name);
        if(!m.Success)return null;
        var group=AccessoryGroups.First(g=>m.Groups[g].Success);
        if(group=="wheel" && Regex.IsMatch(name,@"\b(?:cap|sticker|layout|colorway|sizes?|offset|width|paint|livery|[0-9]+)$",RegexOptions.IgnoreCase))return null;
        return new Accessory {Key=id,Group=group,Name=name.Replace("~case_lower~","").Replace("~case_upper~","").Replace("~case_end~","")};
    }

    static IEnumerable<Upgrade> Performance(Dictionary<string,string> slots, Dictionary<string,string> parts)
    {
        foreach (var item in parts)
        {
            string slot, group, label;
            int level = 1;
            if (Regex.IsMatch(item.Value, @"\AEngine Upgrade Stage [1-4]\z"))
            {
                slot = "1324C9DA"; group = "Engine"; level = item.Value.Last() - '0';
            }
            else if (Regex.IsMatch(item.Value, @"\ATransmission Upgrade Level [1-3]\z"))
            {
                slot = "03BC4FB4"; group = "Transmission"; level = item.Value.Last() - '0';
            }
            else if (item.Value == "Turbo Upgrade" || item.Value == "Supercharger Upgrade")
            {
                slot = "DA2AA669"; group = "Induction"; level = item.Value == "Turbo Upgrade" ? 1 : 2;
            }
            else if (item.Value == "Full Intake Upgrade") { slot = "BA5DEDEE"; group = "Air Intakes"; }
            else if (item.Value == "Upgraded Air Filter") { slot = "235E97C9"; group = "Air Filter"; }
            else continue;
            if (slots.TryGetValue(slot, out label) && label == group)
                yield return new Upgrade { Slot=slot, Id=item.Key, Group=group, Level=level };
        }
    }

    static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);

    // Same name -> model identifier conversion as util::modelKey. ASCII model
    // names, little-endian MurmurHash3 x64 128, seed zero, low word only.
    static ulong Rot(ulong x, int n) { return x << n | x >> (64 - n); }
    static ulong FinalMix(ulong x)
    {
        unchecked
        {
            x = (x ^ (x >> 33)) * 0xff51afd7ed558ccdUL;
            x = (x ^ (x >> 33)) * 0xc4ceb9fe1a85ec53UL;
            return x ^ (x >> 33);
        }
    }

    internal static string ModelKey(string model)
    {
        unchecked
        {
            const ulong a = 0x87c37b91114253d5UL, b = 0x4cf5ad432745937fUL;
            byte[] data = Encoding.ASCII.GetBytes(model.ToLowerInvariant());
            ulong x = 0, y = 0;
            int offset = 0;
            while (offset + 16 <= data.Length)
            {
                x ^= Rot(BitConverter.ToUInt64(data, offset) * a, 31) * b;
                x = (Rot(x, 27) + y) * 5 + 0x52dce729UL;
                y ^= Rot(BitConverter.ToUInt64(data, offset + 8) * b, 33) * a;
                y = (Rot(y, 31) + x) * 5 + 0x38495ab5UL;
                offset += 16;
            }
            ulong t1 = 0, t2 = 0;
            for (int i = data.Length - 1; i >= offset + 8; --i) t2 = t2 << 8 | data[i];
            for (int i = Math.Min(offset + 8, data.Length) - 1; i >= offset; --i) t1 = t1 << 8 | data[i];
            x ^= Rot(t1 * a, 31) * b;
            y ^= Rot(t2 * b, 33) * a;
            x ^= (ulong)data.Length;
            y ^= (ulong)data.Length;
            x += y;
            y += x;
            return (FinalMix(x) + FinalMix(y)).ToString("X16", CultureInfo.InvariantCulture);
        }
    }

    static IEnumerable<string[]> Rows(string dir, string name, int limit)
    {
        string file = Path.Combine(dir, name);
        if (!File.Exists(file) || (File.GetAttributes(file) &
            (FileAttributes.Directory | FileAttributes.Offline | FileAttributes.ReparsePoint | FileAttributes.Device)) != 0)
            yield break;
        using (var stream = new FileStream(file, FileMode.Open, FileAccess.Read, FileShare.Read | FileShare.Delete))
        using (var reader = new StreamReader(stream, Utf8, false))
        {
            if (stream.Length > limit) yield break;
            int n = 0;
            string line;
            while (++n <= 50000 && (line = reader.ReadLine()) != null)
            {
                if (line.Length > 65536) continue;
                line = line.TrimStart('\uFEFF').Trim();
                if (line.Length > 0 && line[0] != '#') yield return line.Split('|');
            }
        }
    }

    static bool Label(string value)
    {
        return value.Length > 0 && value.Length <= 100 && !value.Any(char.IsControl);
    }

    static string Attribute(string options, string key)
    {
        string prefix = key + "=";
        foreach (var option in options.Split(';'))
        {
            string pair = option.Trim();
            if (pair.StartsWith(prefix, StringComparison.Ordinal)) return pair.Substring(prefix.Length).Trim();
        }
        return "";
    }

    static List<Car> Read(string dataDir,string requestedModel=null)
    {
        var result = new List<Car>();
        if (String.IsNullOrEmpty(dataDir) || !Regex.IsMatch(dataDir, @"\A[A-Za-z]:[\\/]") ||
            dataDir.IndexOf(':', 2) >= 0) return result;
        try
        {
            var root = new DirectoryInfo(dataDir);
            if (root.Parent == null || !root.Exists) return result;
            for (var dir = root; dir != null; dir = dir.Parent)
                if ((dir.Attributes & FileAttributes.ReparsePoint) != 0) return result;
            var rows = new Dictionary<string,Car>(StringComparer.Ordinal);
            // Some variants precede the base model in vehicles.txt. Keep
            // their order, and resolve the kit against the same model below.
            var variants = new List<Variant>();
            var byPreset = new Dictionary<string,Variant>(StringComparer.Ordinal);
            foreach (var entry in Rows(root.FullName, "vehicles.txt", 512 * 1024))
            {
                if (entry.Length < 2 || entry.Length > 4 || !Label(entry[0]) || entry[1].Length > 64 ||
                    !Regex.IsMatch(entry[1], @"\A[A-Za-z0-9_]+\z")) continue;
                string model = entry[1].ToLowerInvariant();
                if(requestedModel!=null && model!=requestedModel)continue;
                string key = ModelKey(model);
                if (entry.Length > 2 && entry[2].Length > 0 &&
                    !String.Equals(entry[2], "0x" + key, StringComparison.OrdinalIgnoreCase)) continue;
                string options = entry.Length == 4 ? entry[3] : "";
                string presets = Attribute(options, "presets");
                if (presets != "")
                {
                    string label = Attribute(options, "name");
                    if (!Label(label) || (label.EndsWith(" (Black)", StringComparison.OrdinalIgnoreCase)
                        && presets.Contains(","))) continue;
                    foreach (var value in presets.Split(','))
                    {
                        if (!Regex.IsMatch(value, @"\A0x[A-Fa-f0-9]{8}\z") || value == "0x00000000") continue;
                        string preset = value.Substring(2).ToUpperInvariant();
                        string token = model + "|" + preset;
                        if (byPreset.ContainsKey(token)) continue;
                        var variant = new Variant { Model=model, Name=label, Preset=preset };
                        variants.Add(variant);
                        byPreset.Add(token, variant);
                    }
                    continue;
                }
                if (rows.ContainsKey(model) || rows.Count >= 2048) continue;
                string name = Attribute(options, "title");
                var car = new Car { Id = model, Title = Label(name) ? name : model, Group = entry[0], Key = key };
                rows.Add(model, car);
                result.Add(car);
            }
            if (result.Count == 0) return result;
            var slots = new Dictionary<string,string>();
            var parts = new Dictionary<string,string>();
            var accessories = new Dictionary<string,Accessory>();
            var itemNames = new Dictionary<string,string>();
            foreach (var line in Rows(root.FullName, "vehicle_parts.txt", 4 * 1024 * 1024))
            {
                if (line.Length < 3) continue;
                if (line[0] == "K" && line.Length == 5
                    && rows.ContainsKey(line[1]) && Regex.IsMatch(line[2], @"\A[0-9A-F]{8}\z") &&
                    line[2] != "00000000")
                {
                    foreach (var id in line[4].Split(','))
                    {
                        Variant variant;
                        if (!byPreset.TryGetValue(line[1] + "|" + id, out variant)) continue;
                        // A preset claimed by different kits cannot be resolved.
                        if (variant.Kit == null) variant.Kit = line[2];
                        else if (variant.Kit != line[2]) variant.Kit = "";
                    }
                }
                if (line[0] == "S" && line.Length == 4 && (line[2] == "Windows & Interior" || line[2] == "Performance"))
                    slots[line[1]] = line[3];
                if (line[0]=="P" && line.Length==3 && !Excluded.Contains(line[1]) && Regex.IsMatch(line[1], @"\A[0-9A-F]{8}\z"))
                {
                    if(line[2].Contains("Tint")||line[2].Contains("Upgrade"))parts[line[1]]=line[2];
                    itemNames[line[1]]=line[2];
                }
            }
            foreach (var variant in variants)
            {
                if (String.IsNullOrEmpty(variant.Kit)) continue;
                var car = rows[variant.Model];
                if (variant.Name.EndsWith(" (Black)", StringComparison.OrdinalIgnoreCase)) car.Black = variant;
                else car.Variants.Add(variant);
            }
            foreach (var car in result)
            {
                // In game these cycle on successive spawns. A pack saves a
                // single preset, so distinguish every choice in the picker.
                var used = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                foreach (var group in car.Variants.GroupBy(v => v.Name, StringComparer.OrdinalIgnoreCase))
                {
                    int number = 0;
                    foreach (var variant in group)
                    {
                        if (group.Count() == 1 && used.Add(variant.Name)) continue;
                        do { variant.Name = group.Key + " " + (++number); } while (!used.Add(variant.Name));
                    }
                }
            }
            var upgrades = Performance(slots, parts).OrderBy(u=>u.Level).ToArray();
            foreach (var row in Rows(root.FullName, "vehicle_model_parts.txt", 5 * 1024 * 1024))
            {
                Car car;
                if (row.Length != 2 || !rows.TryGetValue(row[0], out car)) continue;
                var ids=row[1].Split(',');
                var allowed = new HashSet<string>(ids, StringComparer.OrdinalIgnoreCase);
                var unique = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                foreach(string part in ids)
                {
                    if(part.Length>8)continue;
                    string key=part.PadLeft(8,'0').ToUpperInvariant(),name;
                    Accessory mod;
                    if(!accessories.TryGetValue(key,out mod)&&itemNames.TryGetValue(key,out name))
                        accessories[key]=mod=Classify(key,name);
                    if(mod!=null&&unique.Add(mod.Group+"|"+mod.Name))car.Mods.Add(mod);
                }
                car.Upgrades.AddRange(upgrades.Where(u => allowed.Contains(u.Id) || allowed.Contains(u.Id.TrimStart('0'))));
                var chosen = car.Tints.Select(t => new List<string>()).ToArray();
                // Use the glass-specific catalog items the game lists for this
                // model. Leave the driver's windscreen, lights and wheels alone.
                Tint(chosen, allowed, slots, parts, "75139CD6", "Window Tint (Front)",
                    "Window Tint F Window ", "2B1C3691", "3D6B5B2B", "2FA4BF9E");
                Tint(chosen, allowed, slots, parts, "312AAB15", "Window Tint (Rear)",
                    "Window Tint R Window ", "FCDFAA9C", "082DC138", "DE6C6DB6");
                Tint(chosen, allowed, slots, parts, "40C38113", "Rear Windscreen Tint",
                    "Rear Windscreen Tint ", "689DBDBA", "83F17461");
                for (int level = 0; level < chosen.Length; ++level)
                    if (chosen[level].Count >= 2) car.Tints[level] = string.Join(",", chosen[level]);
            }
        }
        catch (IOException) { return new List<Car>(); }
        catch (UnauthorizedAccessException) { return new List<Car>(); }
        catch (ArgumentException) { return new List<Car>(); }
        catch (NotSupportedException) { return new List<Car>(); }
        return result;
    }

    static void Tint(List<string>[] result, HashSet<string> allowed, Dictionary<string,string> slots,
        Dictionary<string,string> parts, string slot, string label, string prefix, params string[] levels)
    {
        string item;
        if (!slots.TryGetValue(slot, out item) || item != label) return;
        bool best = true;
        for (int level = levels.Length; level > 0; --level)
        {
            string part = levels[level - 1];
            if (!allowed.Contains(part.TrimStart('0')) && !allowed.Contains(part)) continue;
            if (!parts.TryGetValue(part, out item) || item != prefix + level) continue;
            string choice = slot + ":" + part.TrimStart('0');
            result[level].Add(choice);
            if (best) result[0].Add(choice);
            best = false;
        }
    }

    public static object Catalog(string dataDir)
    {
        var cars = Read(dataDir);
        var pick = cars.FirstOrDefault(x => x.Id == "tempesta" && x.Black != null && x.Tints[0] != null)
            ?? cars.FirstOrDefault(x => x.Black != null && x.Tints[0] != null);
        return new {
            items = cars.Select(x => new { id=x.Id, name=x.Title, group=x.Group,
                black=x.Black != null, tint=x.Tints[0] != null,
                upgrades=x.Upgrades.Select(u=>new { key=u.Id, group=u.Group, level=u.Level }).ToArray(),
                mods=x.Mods.Select(m=>new[]{m.Key,m.Group,m.Name}).ToArray(),
                variants=x.Variants.Select(v => new { key=v.Preset, name=v.Name }).ToArray(),
                tintLevels=Enumerable.Range(1,3).Where(level => x.Tints[level] != null).ToArray()
            }).ToArray(),
            robbery = pick == null ? "" : pick.Id
        };
    }

    public static string Pack(string dataDir, string id, bool black, bool tint, string title, string author,
        string variant = null, int tintLevel = 0, string[] carParts = null, int dirt = -1,
        string paintColor = null, string trimColor = null)
    {
        if (new[] {title, author}.Any(s => String.IsNullOrWhiteSpace(s) || s.Length > 80 || s.Contains("|") || s.Any(char.IsControl)))
            throw new InvalidDataException("Invalid vehicle or author name.");
        var car = Read(dataDir,id).FirstOrDefault(x => x.Id == id);
        if (car == null) throw new InvalidDataException("Vehicle missing from the installed catalog.");
        var selected = black ? car.Black : null;
        if (black && selected == null) throw new InvalidDataException("No verified black preset for this model.");
        if (!String.IsNullOrEmpty(variant))
        {
            selected = car.Variants.FirstOrDefault(v => v.Preset == variant);
            if (black || selected == null) throw new InvalidDataException("No matching variant for this model.");
        }
        if (tintLevel < 0 || tintLevel >= car.Tints.Length || (tint ? car.Tints[tintLevel] == null : tintLevel != 0))
            throw new InvalidDataException("No matching window tint for this model.");
        if (dirt != -1 && dirt != 0 && dirt != 5 && dirt != 15)
            throw new InvalidDataException("Invalid vehicle finish.");
        var choices = new List<string>();
        var requests = new List<string>();
        var shades = new[]{paintColor,trimColor}.Select(c=>String.IsNullOrEmpty(c)?"-":c.ToUpperInvariant()).ToArray();
        if(shades.Any(c=>c!="-"&&!Regex.IsMatch(c,@"\A[0-9A-F]{6}\z")) || (black&&shades[0]!="-"))
            throw new InvalidDataException("Invalid paint color.");
        var usedSlots = new HashSet<string>();
        if (tint) choices.Add(car.Tints[tintLevel]);
        foreach (var idToFit in carParts ?? new string[0])
        {
            var mod=car.Mods.FirstOrDefault(m=>m.Key==idToFit);
            if(mod!=null)
            {
                if(!usedSlots.Add(mod.Group=="factory"?"wheel":mod.Group))throw new InvalidDataException("No matching part for this vehicle.");
                requests.Add(mod.Key);
                continue;
            }
            var part = car.Upgrades.FirstOrDefault(u=>u.Id == idToFit);
            if (part == null || !usedSlots.Add(part.Slot))
                throw new InvalidDataException("No matching performance part for this vehicle.");
            choices.Add(part.Slot.TrimStart('0') + ":" + part.Id.TrimStart('0'));
        }
        string build = String.Join("|", title.Trim(), car.Id, car.Key, selected == null ? "00000000" : selected.Kit,
            selected == null ? "00000000" : selected.Preset, dirt.ToString("F2", CultureInfo.InvariantCulture), String.Join(",",choices), "");
        if(requests.Count>0||shades.Any(c=>c!="-"))
            build+="|G1:"+String.Join(":",shades)+":"+String.Join(",",requests);
        string detail = black ? car.Title + " · Black" : selected == null ? car.Title : selected.Name;
        if (tint) detail += " · Tinted windows" + (tintLevel == 0 ? "" : " " + tintLevel);
        if (Utf8.GetByteCount(detail) > 168) detail = car.Id;
        return MangoStore.ValidatePack("format=MANGO1\ntype=car\ntitle=" + title.Trim() + "\nauthor=" + author.Trim() +
            "\ndescription=" + detail + "\nbuild=" + build + "\n");
    }
}
