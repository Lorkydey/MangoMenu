using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Web.Script.Serialization;

internal static class GunDeskTest
{
    static int checks;
    static readonly JavaScriptSerializer Json = new JavaScriptSerializer();
    static void Check(bool valid, string message)
    {
        checks++;
        if (!valid) throw new Exception(message);
    }
    static void Reject(Action fn)
    {
        try { fn(); }
        catch (InvalidDataException) { checks++; return; }
        throw new Exception("Invalid loadout was accepted.");
    }
    public sealed class Item
    {
        public string id { get; set; }
        public string group { get; set; }
        public string name { get; set; }
        public Item[] parts { get; set; }
    }
    public sealed class Kit
    {
        public string id { get; set; }
        public string[] parts { get; set; }
    }
    public sealed class Table
    {
        public Item[] items { get; set; }
        public Kit[] robbery { get; set; }
        public Loadout[] presets { get; set; }
    }
    public sealed class Loadout
    {
        public string id { get; set; }
        public string name { get; set; }
        public string fr { get; set; }
        public Dictionary<string,string> labels { get; set; }
        public Kit[] weapons { get; set; }
    }
    static string FileText(string[] ids, string[][] parts)
    {
        return GunDesk.Pack(null, ids, parts, "Robbery", "Test");
    }
    static string Stock(params string[] ids)
    {
        return FileText(ids, ids.Select(x => new string[0]).ToArray());
    }
    static void Main()
    {
        string dir = Path.Combine(Path.GetTempPath(), "mango-desk-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        string file = Path.Combine(dir, "weapons.txt");
        try
        {
            string table = Json.Serialize(GunDesk.Catalog(dir));
            var data = Json.Deserialize<Table>(table);
            Check(data.items.Length == 92 && data.items.Sum(w => w.parts.Length) == 1002, "Catalog incomplete.");
            Check(data.items.Select(w => w.id).Distinct().Count() == data.items.Length, "Duplicate weapons.");
            Check(data.items.Select(w => w.name).Distinct().Count() == data.items.Length, "Ambiguous name.");
            Check(data.presets.Select(x => x.name).SequenceEqual(new[] {
                "Assault", "Close Quarters", "Marksman", "Heavy"
            }), "Missing or out-of-order loadouts.");
            Check(data.presets[1].fr == "Combat rapproché" && data.presets[2].labels["de"] == "Scharfschütze",
                "Offline loadout names missing.");
            foreach (var build in data.presets)
            {
                Check(build.id == build.name.ToLowerInvariant().Replace(' ', '-') && build.labels.Count == 6,
                    "Invalid loadout metadata.");
                var ids = build.weapons.Select(w => w.id).ToArray();
                Check(ids.Length == (build.id == "close-quarters" ? 5 : 6) &&
                    build.weapons.All(w => w.parts.Length == 0), "Unexpected loadout contents.");
                var pack = GunDesk.Pack(null, ids, build.weapons.Select(w => w.parts).ToArray(), build.name, "Test");
                Check(pack == MangoStore.ValidatePack(pack) && pack.Contains("guns=" + String.Join(",", ids) + "\n")
                    && pack.Contains("drawn=" + ids[0] + "\n"), "Lost loadout order.");
            }
            foreach (var item in data.items)
            {
                Check(item.parts.Select(p => p.id).Distinct().Count() == item.parts.Length &&
                    item.parts.Select(p => p.name).Distinct().Count() == item.parts.Length, "Ambiguous part on " + item.name);
                var choices = item.parts.GroupBy(p => p.group).Select(g => g.First().id).ToArray();
                string pack = FileText(new[] { item.id }, new[] { choices });
                Check(pack == MangoStore.ValidatePack(pack), "Roundtrip failed for " + item.name);
                if (choices.Length != 0)
                    Check(pack.Contains("mod." + item.id + "=" + String.Join(",", choices) + "\n"), "Parts lost.");
                else Check(!pack.Contains("mod."), "Non-configurable weapon has mod line.");
            }
            Check(data.robbery.Length == 2, "Wrong Robbery preset size.");
            foreach (var slot in data.robbery)
            {
                var item = data.items.Single(w => w.id == slot.id);
                Check(item.parts.Any(p => p.name.StartsWith("Suppressor ") && slot.parts.Contains(p.id)),
                      "Missing suppressor on " + item.name);
            }
            string preset = FileText(data.robbery.Select(p => p.id).ToArray(), data.robbery.Select(p => p.parts).ToArray());
            Check(preset.Contains("drawn=9B877501\n") && preset.Contains("mod.9B877501=EE1562E6\n") &&
                  preset.Contains("mod.5875B5DC=A789560F\n"), "Missing primary or secondary setup.");
            Check(Json.Serialize(MangoStore.PreviewText(preset)).Contains("\"parts\":2"), "Missing attachments.");
            string full = Stock("5DD5E66D", "298D4E30", "5875B5DC", "A96D4140", "4969611C", "C24E18BF");
            Check(full.Contains("mod.5875B5DC=-\n") && !full.Contains("mod.4969611C="), "Stock setup.");
            Reject(() => Stock());
            Reject(() => Stock("DEADBEEF"));
            Reject(() => Stock("298D4E30", "298D4E30"));
            Reject(() => Stock("5DD5E66D", "298D4E30", "9B877501"));
            Reject(() => Stock("5875B5DC", "A96D4140", "40C2BFB8"));
            Reject(() => Stock("4969611C", "ED6E6008"));
            Reject(() => Stock("C24E18BF", "517AB3F0"));
            Reject(() => FileText(new[] { "9B877501" }, new[] { new[] { "E08CC7D5", "EE1562E6" } }));
            Reject(() => FileText(new[] { "9B877501" }, new[] { new[] { "A789560F" } }));
            Reject(() => FileText(new[] { "5875B5DC", "9B877501" }, new[] { new[] { "A789560F" } }));
            Reject(() => GunDesk.Pack(dir, new[] { "5875B5DC" }, new[] { new string[0] }, "bad\nextra=1", "Test"));
            const string text = "0x5875B5DC|K17 Local\n0xBADABEEF|Unknown Weapon\n";
            File.WriteAllText(file, text);
            var custom = Json.Deserialize<Table>(Json.Serialize(GunDesk.Catalog(dir)));
            Check(custom.items.Single(w => w.id == "5875B5DC").name == "K17 Local", "Local name ignored.");
            Check(custom.items.Length == data.items.Length && File.ReadAllText(file) == text, "Unexpected local change.");
            Check(Json.Serialize(GunDesk.Catalog(null)) == table, "Names leaked into other profile.");
            Console.WriteLine("GunDesk: " + checks + " checks passed.");
        }
        finally
        {
            if (File.Exists(file)) File.Delete(file);
            Directory.Delete(dir);
        }
    }
}
