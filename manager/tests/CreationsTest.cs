// Compile alongside manager\Store.cs and manager\Creations.cs, from repo root.
using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

internal static class CreationsTest
{
    static int checks;
    static void Check(bool success, string message)
    {
        if (!success) throw new Exception(message);
        ++checks;
    }

    static void Reject(Action operation)
    {
        try { operation(); }
        catch (InvalidDataException) { ++checks; return; }
        throw new Exception("Invalid metadata accepted.");
    }

    static string Export(MangoCreation item)
    {
        return item.Pack(item.title, "Example", item.description);
    }

    static void Run(string root)
    {
        string outfits = Path.Combine(root, "outfits.ini");
        string weapons = Path.Combine(root, "loadouts.txt");
        string themes = Path.Combine(root, "themes");
        string scene = Path.Combine(root, "scene_1.ini");
        string missing = Path.Combine(root, "absent");
        Check(MangoCreations.Read(missing).Count == 0 && !Directory.Exists(missing), "Created missing directory.");
        Check(MangoCreations.Read(null).Count == 0 && MangoCreations.Read(".").Count == 0, "Unsafe root.");
        File.WriteAllText(outfits, "jason_original=CA00E972\nlucia_story=look:1\nslot.namesMigrated=1\nmodel.0xA=look:2\n");
        Check(MangoCreations.Read(root).Count == 0, "Exposed automatic appearance state.");

        const string exact = "=CA00E972:00000009:11223344CA00E972:01020304:1,=000000AB:00000007";
        const string generic = "player_story000_00|look:25,-000000AB,?000000FA,=00000008:00000009";
        const string car = "Street|buffalo|4A107770FE63D53A|00000000|00000000|-1.00|AB:1,CD:0|1,D";
        File.AppendAllText(outfits, "jason_1 = CA00E972,live:000000AB,look:7," + exact +
            "\njason_1.name = Noël\nlucia_2=CA00E972\nslot.3=" + generic +
            "\nslot.3.name=Night Ride\nslot.4=wrong|not:a:key\nslot.5=player_story000_00|look:2100\n" +
            "slot.201=player_story000_01|look:1\njason_0=CA00E972\njason_2=wear:1122334455667788:1\n");
        File.WriteAllText(Path.Combine(root, "saved_npcs.ini"), "npc.1=a_m_example|look:3\nnpc.2=a_m_missing|\n");
        File.WriteAllText(Path.Combine(root, "vehicle_favorites.ini"), "favorite.1=" + car + "\nfavorite.2=broken\n");
        File.WriteAllText(Path.Combine(root, "vehicles_saved.ini"), "slot.1=" + car +
            "\nslot.2=Road|car_model|0102030405060708|00000000|00000000|3.25||\n");
        File.WriteAllText(weapons, "# Mango | name|weapons|drawn|attachments\r\n" +
            "Weekend|D1882243,5875B5DC,4969611C|D1882243|5875B5DC:1F1E807F,EF4D4D55;D1882243:7BFD7EB5;4969611C:-\r\n" +
            "Legacy|0x298d4e30\nInvalid|12345678|12345678|12345678:BADX\nOrphan|1|1|2:ABB\nBad|1|1|1:2;1:3\n",
            new UTF8Encoding(true));
        File.WriteAllText(scene, "count=1\nobject.0=00ABCDEF01234567 0.00000 0.00000 0.00000 0 0 0 0 1 1 255 0 0 0\n" +
            "object.0.path.0=1 2 3\nhiddenKey=secret\nauthor=private\n");
        File.WriteAllText(Path.Combine(root, "scene_2.ini"), "count=1\nobject.0=00ABCDEF01234567 0 0 0 0 0 0 0 1 1 255 1 0 0");
        Directory.CreateDirectory(themes);
        foreach (var name in new[] {"mango", "midnight_gold", "shared_010203FF_AB1234FF", "custom"})
            File.WriteAllText(Path.Combine(themes, name + ".ini"), "name=" + name +
                "\naccent = #ab1234\naccent2 = 1, 2, 3, 240\ntexture=private.png\n");
        var before = File.ReadAllText(outfits);
        var saved = MangoCreations.Read(root);
        Check(saved.Count == 10, "Unexpected saves: " + string.Join(", ", saved.Select(x => x.title)));
        var jason = saved.Single(x => x.title == "Noël");
        Check(jason.type == "look" && jason.character == "Jason" &&
            Export(jason).Contains("look=0xFBF1DAE41545B75D|look:7,11223344CA00E972:01020304,00000000000000AB:00000000," + exact + "\n"),
            "Lost Jason live pieces or exact records.");
        Check(saved.Any(x => x.character == "Lucia" && Export(x).Contains("look=0x6B13B6B43F959856|00000000CA00E972:00000000\n")), "Lost Lucia outfit.");
        Check(saved.Any(x => x.character == "Lucia" && x.title == "Night Ride" && Export(x).Contains("look=" + generic + "\n")), "Generic slot mismatch.");
        Check(saved.Any(x => Export(x).Contains("look=a_m_example|look:3\n")), "NPC look missing.");
        Check(saved.Count(x => x.type == "car") == 2, "Vehicle duplicate or missing.");
        Check(saved.Single(x => x.title == "Street").Pack("Renamed", "Léo", "").Contains("build=Renamed" + car.Substring(6) + "\n"), "Build name or parts lost.");
        var guns = Export(saved.Single(x => x.title == "Weekend"));
        Check(guns.Contains("guns=D1882243,5875B5DC,4969611C\n") && guns.Contains("drawn=D1882243\n") &&
            guns.Contains("mod.5875B5DC=1F1E807F,EF4D4D55\n") && guns.Contains("mod.D1882243=7BFD7EB5\n") &&
            guns.Contains("mod.4969611C=-\n"), "Weapon data lost.");
        var legacy = Export(saved.Single(x => x.title == "Legacy"));
        Check(legacy.Contains("guns=298D4E30\n") && !legacy.Contains("mod."), "Changed legacy attachment behavior.");
        Check(Export(saved.Single(x => x.type == "scene")).Contains("object.0.path.0=1 2 3\n"), "Missing waypoints.");
        string palette = Export(saved.Single(x => x.type == "theme"));
        Check(palette.Contains("accent=AB1234FF\n") && palette.Contains("accent2=010203F0\n"), "Incorrect RGBA.");

        var json = new JavaScriptSerializer().Serialize(saved);
        Check(json.Contains(jason.id) && !json.Contains("CA00E972") && !json.Contains("11223344"), "UI exposes data or omits id.");
        foreach (var item in saved)
        {
            string pack = Export(item);
            Check(!pack.Contains("private") && !pack.Contains("secret") && !pack.Contains("Manager workshop copy") &&
                  pack.Contains("author=Example\n") && Regex.IsMatch(item.id, "^[0-9a-f]{64}$"), "Leaks non-preset data.");
            Check(MangoStore.ValidatePack(pack) == pack, "Cannot read generated preset.");
        }
        Reject(() => jason.Pack("bad\ntype=scene", "Me", ""));
        Reject(() => jason.Pack("Name", "Me", "desc\r\nmod.12345678=-"));
        Reject(() => jason.Pack("Name", new string('é', 41), ""));
        Reject(() => jason.Pack("Name", "Me", new string('é', 85)));
        Check(File.ReadAllText(outfits) == before && !Directory.Exists(Path.Combine(root, "Workshop")), "Touched source.");
        Check(MangoCreations.Read(root).Select(x => x.id).SequenceEqual(saved.Select(x => x.id)), "ID instability.");
        File.WriteAllText(outfits, before.Replace("look:7", "look:8"));
        File.WriteAllBytes(weapons, new byte[] {0xff, 0xff});
        File.WriteAllText(scene, new string('x', 131073));
        var after = MangoCreations.Read(root);
        Check(after.Single(x => x.title == "Noël").id != jason.id &&
              after.All(x => x.type != "guns" && x.type != "scene"), "Stale id or damaged input accepted.");
        File.WriteAllText(outfits, "slot.1=player_story000_01|look:3\nslot.2=" + generic +
            "\nslot.2.name=New Name\nmodel.cs_example_2=look:7\njason_2=wear:1122334455667788:1," + exact);
        File.WriteAllText(Path.Combine(root, "outfit_names.ini"), "slot.1=Archive\nslot.2=Old Name\nslot.3=Empty slot\n");
        var old = MangoCreations.Read(root);
        Check(old.Any(x => x.title == "Archive" && x.character == "Jason") && old.Any(x => x.title == "New Name") &&
              old.All(x => x.title != "Empty slot" && x.title != "Old Name"), "Legacy labels not migrated.");
        Check(old.Any(x => Export(x).Contains("look=cs_example|look:7\n")), "Legacy model outfit missing.");
        Check(old.Any(x => x.description.Contains("Clothes only") && Export(x).Contains("look=0xFBF1DAE41545B75D|" + exact + "\n")),
            "Wear Their Look exact snapshot not preserved.");
        File.AppendAllText(outfits, "\nslot.namesMigrated=1\n");
        Check(!MangoCreations.Read(root).Any(x => x.title == "Archive"), "Resurrected old label.");
    }

    static void Removal(string root)
    {
        Directory.CreateDirectory(root);
        var library = new MangoStore(root);
        var weapons = Path.Combine(root, "loadouts.txt");
        var outfits = Path.Combine(root, "outfits.ini");
        var npc = Path.Combine(root, "saved_npcs.ini");
        const string prefix = "# loadouts\r\n\n \nDamaged|ZZZZ\r\n";
        const string keep = "TESTLOADOUT|2|2|2:ABB\r\nOther|1";
        File.WriteAllText(weapons, prefix + "TESTLOADOUT|1|1|1:ABC\n" + keep, new UTF8Encoding(true));
        var original = File.ReadAllBytes(weapons);
        var row = MangoCreations.Read(root).Single(x => x.title == "TESTLOADOUT" && Export(x).Contains("00000ABC"));
        Reject(() => MangoCreations.Delete(root, row.id, "../loadouts.txt"));
        Reject(() => MangoCreations.Delete(root, "../outfits.ini", row.ticket));
        File.AppendAllText(weapons, "\n# game saved");
        Reject(() => MangoCreations.Delete(root, row.id, row.ticket));
        Check(File.ReadAllText(weapons).EndsWith("# game saved"), "Concurrent save overwritten.");
        File.WriteAllBytes(weapons, original);
        using (library.LockFile()) MangoCreations.Delete(root, row.id, row.ticket);
        var bytes = File.ReadAllBytes(weapons);
        Check(bytes.Take(3).SequenceEqual(new byte[] {239,187,191}) && File.ReadAllText(weapons) == prefix + keep,
            "Deleted wrong name, changed BOM, spaces, comments, line endings or accessories.");
        var backup = Path.Combine(root, @"ManagerBackups\Creations");
        Check(File.ReadAllBytes(Directory.GetFiles(backup).Single()).SequenceEqual(original), "No recovery copy.");
        Reject(() => MangoCreations.Delete(root, row.id, row.ticket));
        File.WriteAllText(weapons, "Only|1");
        var only = MangoCreations.Read(root).Single();
        MangoCreations.Delete(root, only.id, only.ticket);
        Check(MangoCreations.Read(root).Count == 0 && File.ReadAllText(weapons) == "", "Last item resurrected.");
        const string untouched = "slot.10=player_story000_00|look:10\nslot.10.name=Ten\r\ncount.slot=20\njason_original=CA00E972\n";
        File.WriteAllText(outfits, " slot.1 = player_story000_01|look:1\r\nslot.1.name=One\n" + untouched +
            "jason_2=CA00E972\r\njason_2.name=Two\nmodel.cs_example_2=look:7\nmodel.cs_example_2.name=Three");
        File.WriteAllText(npc, "npc.1=a_m_example|look:3\nnpc.1.name=Four\r\nnpc.2=unknown|\n");
        foreach (var name in new[] {"One", "Two", "Three", "Four"})
        {
            var target = MangoCreations.Read(root).Single(x => x.title == name);
            MangoCreations.Delete(root, target.id, target.ticket);
            Check(!MangoCreations.Read(root).Any(x => x.title == name), "Old slot still listed.");
        }
        Check(File.ReadAllText(outfits) == untouched && File.ReadAllText(npc) == "npc.2=unknown|\n", "Lost another slot.");
        const string car = "Street|buffalo|4A107770FE63D53A|00000000|00000000|-1.00|AB:1,CD:0|1,D";
        var fav = Path.Combine(root, "vehicle_favorites.ini");
        var slots = Path.Combine(root, "vehicles_saved.ini");
        File.WriteAllText(fav, "favorite.1=" + car + "\nfavorite.12=broken\n");
        File.WriteAllText(slots, "slot.1=" + car + "\ncount=12\n");
        var first = MangoCreations.Read(root).Single(x => x.type == "car");
        Check(first.copies == 2, "Missing duplicate warning.");
        MangoCreations.Delete(root, first.id, first.ticket);
        var second = MangoCreations.Read(root).Single(x => x.type == "car");
        Check(second.id == first.id && first.ticket != second.ticket && File.ReadAllText(fav) == "favorite.12=broken\n",
            "Wrong duplicate deleted.");
        Reject(() => MangoCreations.Delete(root, first.id, first.ticket));
        MangoCreations.Delete(root, second.id, second.ticket);
        Check(File.ReadAllText(slots) == "count=12\n", "Lost slots.");
        var themes = Directory.CreateDirectory(Path.Combine(root, "themes")).FullName;
        var scene = Path.Combine(root, "scene_4.ini");
        File.WriteAllText(scene, "count=1\nobject.0=00ABCDEF01234567 0.00000 0.00000 0.00000 0 0 0 0 1 1 255 0 0 0\n");
        foreach (string name in new[] {"mango", "midnight_gold", "shared_abc", "Personal"})
            File.WriteAllText(Path.Combine(themes, name + ".ini"), "name=" + name + "\naccent=112233\naccent2=445566\ntexture=keep.png\n");
        File.WriteAllText(Path.Combine(themes, "keep.png"), "keep");
        foreach (var kind in new[] {"theme", "scene"})
        {
            var target = MangoCreations.Read(root).Single(x => x.type == kind);
            MangoCreations.Delete(root, target.id, target.ticket);
        }
        Check(!File.Exists(scene) && !File.Exists(Path.Combine(themes, "Personal.ini")) &&
              Directory.GetFiles(themes).Length == 4 && MangoCreations.Read(root).Single().title == "Ten", "Damaged other files.");
        Check(Directory.GetFiles(backup).Length == 10, "Missing recovery files.");
    }

    public static void Main()
    {
        string root = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "creations-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try { Run(root); Removal(Path.Combine(root,"deletion")); Console.WriteLine("Creations: {0} checks passed.", checks); }
        finally { Directory.Delete(root, true); }
    }
}
