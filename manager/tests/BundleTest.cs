// Standalone test. Build with Store.cs and the same resources as StoreTest.cs.
using System;
using System.IO;
using System.Linq;
using System.Text;

internal static class BundleTest
{
    const string Title = "Robbery / Nuit";
    const string Owner = "Mango QA";
    const string Header = "format=MANGO1\nauthor=Player\n";
    static readonly string[] Native = {
        Header + "title=Blackout\ntype=look\nlook=0xFBF1DAE41545B75D|look:25,=CA00E972:00000009\n",
        Header + "title=Nuit\ntype=look\nlook=0x6B13B6B43F959856|=E088AD64:00000000\n",
        Header + "title=Silenced\ntype=guns\nguns=9B877501,5875B5DC\ndrawn=9B877501\nmod.9B877501=EE1562E6\nmod.5875B5DC=A789560F\n",
        Header + "title=Getaway\ntype=car\nbuild=Getaway|buffalo|4A107770FE63D53A|00000000|00000000|-1.00|AB:1,CD:0|1,D\n"
    };
    static int checks;
    static void Check(bool test, string reason)
    {
        if (!test) throw new Exception(reason);
        checks++;
    }

    static void Reject(Action operation, string reason)
    {
        try { operation(); }
        catch (InvalidDataException) { checks++; return; }
        catch (IOException) { checks++; return; }
        catch (DecoderFallbackException) { checks++; return; }
        throw new Exception("Accepted " + reason);
    }

    static string Id(object row) { return ((dynamic)row).id; }
    static string FileName(string dir, string raw)
    {
        return Path.Combine(dir, "manager_" + Id(MangoStore.PreviewText(raw)) + ".mango");
    }

    static void Singles(string root)
    {
        var scope = Path.Combine(root, "singles");
        var store = new MangoStore(scope);
        var source = Path.Combine(root, "input.mango");
        foreach (var single in Native)
        {
            string body = MangoStore.Combine(Title, Owner, new[] { single });
            Check(body == MangoStore.ValidatePack(single), "A single pack must remain native.");
            File.WriteAllText(source, body.Replace("\n", "\r\n"), Encoding.UTF8);
            dynamic preview = store.PreviewPack(source);
            Check(preview.id == Id(store.PreviewCollection(single)) && preview.author == "Player" &&
                preview.type != "bundle" && !preview.installed, "Single metadata or newline mismatch.");
            string id = preview.id;
            store.ImportPack(source, id);
            store.AddCollection(body, id);
            Check(store.PackText(id) == body, "Round trip changed a single.");
            Check(((dynamic)store.PreviewPack(source)).installed, "Single missing.");
        }
        Check(Directory.GetFiles(Path.Combine(scope, "Workshop")).Length == Native.Length, "Single duplicated.");
    }

    static void Complete(string root, string raw)
    {
        var scope = Path.Combine(root, "complete");
        var folder = Path.Combine(scope, "Workshop");
        var source = Path.Combine(root, "shared.mango");
        var store = new MangoStore(scope);
        Check(raw.Contains("format=MANGO2\n") && raw.Contains("\ncount=4\n"), "Missing collection metadata.");
        File.WriteAllText(source, raw.Replace("\n", "\r\n"), Encoding.UTF8);
        dynamic preview = store.PreviewPack(source);
        string id = preview.id;
        Check(preview.type == "bundle" && preview.title == Title && preview.author == Owner &&
            preview.count == 4 && !preview.installed && !preview.equippable && preview.children.Length == 4, "Invalid collection metadata.");
        Check(preview.children[0].character == "Jason" && preview.children[1].character == "Lucia" &&
            preview.children[2].parts == 2 && preview.children[3].model == "buffalo", "Wrong child metadata.");
        Check(id.Length == 64 && Id(store.PreviewCollection(raw)) == id, "BOM or CRLF altered the digest.");
        Check(id != Id(store.PreviewCollection(MangoStore.Combine(Title, Owner, Native.Reverse().ToArray()))),
            "Reordering failed to invalidate the review.");
        foreach (string changed in new[] {
            raw.Replace(Owner, "Other"), raw.Replace(Title, "Other"),
            raw.Replace("EE1562E6", "E08CC7D5"), raw.Replace("Player", "Another") })
        {
            Reject(() => store.AddCollection(changed, id), "changed collection");
            File.WriteAllText(source, changed);
            Reject(() => store.ImportPack(source, id), "changed file after preview");
        }
        Reject(() => store.AddCollection(raw, null), "missing digest");
        Reject(() => store.AddCollection(raw, Id(MangoStore.PreviewText(Native[1]))), "child digest");
        Check(!Directory.Exists(scope), "Review created files.");

        Directory.CreateDirectory(folder);
        string existing = Path.Combine(folder, "build_1.mango");
        File.WriteAllText(existing, Native[0]);
        dynamic partial = store.PreviewCollection(raw);
        Check(!partial.installed && partial.children[0].installed && !partial.children[0].removable &&
            !partial.children[1].installed, "Partial collection state incorrect.");
        File.WriteAllText(source, raw);
        store.ImportPack(source, id);
        store.ImportPack(source, id);
        store.AddCollection(raw, id);
        Check(((dynamic)store.PreviewPack(source)).installed, "Installed collection not recognized.");
        Check(Directory.GetFiles(folder).Length == Native.Length, "Reimport duplicated files.");
        Check(File.ReadAllText(existing) == Native[0], "Hand-written native pack changed.");
        foreach (string item in Native.Skip(1))
        {
            var path = FileName(folder, item);
            var contents = File.ReadAllText(path);
            Check(contents.Contains("format=MANGO1\n") && !contents.Contains("MANGO2") &&
                MangoStore.ValidatePack(contents) == MangoStore.ValidatePack(item), "Non-native output or changed data.");
            Check(((dynamic)store.PreviewPack(path)).removable, "Manager did not own its output.");
        }
        var fresh = new MangoStore(scope);
        fresh.RemovePack(Id(MangoStore.PreviewText(Native[2])));
        Check(!((dynamic)fresh.PreviewCollection(raw)).installed, "Removed child stayed installed.");
        fresh.AddCollection(raw, id);
        Check(Directory.GetFiles(folder).Length == 4 && ((dynamic)fresh.PreviewCollection(raw)).installed,
            "Missing child not restored.");
    }

    static string Sample(int i)
    {
        return Header + "type=theme\ntitle=Theme " + i + "\naccent=11223344\naccent2=AABBCCDD\n";
    }

    static void Kits(string root)
    {
        string scope = Path.Combine(root, "kits"), folder = Path.Combine(scope, "Workshop");
        var store = new MangoStore(scope);
        string trio = MangoStore.Combine(Title, Owner, new[]{Native[0], Native[2], Native[3]});
        string pair = MangoStore.Combine(Title, Owner, new[]{Native[2], Native[3]});
        string other = MangoStore.Combine(Title, Owner, new[]{Native[3], Native[0]});
        string changed = MangoStore.Combine("Other", Owner, new[]{Native[2], Native[0]});
        string[] groups = {trio, pair, other, changed};
        foreach (var group in groups)
            Check(((dynamic)store.PreviewCollection(group)).equippable, "Distinct categories should form a kit.");
        string id = Id(store.PreviewCollection(trio));
        string target = Path.Combine(folder, "kit_" + id + ".kit");
        string child = FileName(folder, Native[2]);
        string gunId = Id(MangoStore.PreviewText(Native[2]));
        Directory.CreateDirectory(folder);
        File.WriteAllText(target, "reserved");
        Reject(() => store.AddCollection(trio, id), "conflicting kit path");
        Check(Directory.GetFiles(folder).Length == 1 && File.ReadAllText(target) == "reserved",
            "Kit collision installed some children or overwrote a file.");
        File.Delete(target);
        foreach (var part in new[]{Native[0], Native[2], Native[3]})
            store.AddCollection(part, Id(MangoStore.PreviewText(part)));
        Check(!((dynamic)store.PreviewCollection(trio)).installed, "Only the children were installed.");
        foreach (var group in groups)
        {
            string key = Id(store.PreviewCollection(group));
            store.AddCollection(group, key);
            store.AddCollection(group, key);
            Check(((dynamic)new MangoStore(scope).PreviewCollection(group)).installed, "Missing grouped installation.");
        }
        Check(Directory.GetFiles(folder, "*.kit").Length == 4 && Directory.GetFiles(folder, "*.mango").Length == 3,
              "Kits or children duplicated.");
        Check(File.ReadAllBytes(target).SequenceEqual(Encoding.UTF8.GetBytes(trio)), "Non-canonical kit file.");
        string edited = Path.Combine(folder, "kit_" + Id(store.PreviewCollection(changed)) + ".kit");
        File.AppendAllText(edited, "# user edit\n");
        Check(!((dynamic)store.PreviewCollection(changed)).installed, "Modified .kit appeared installed.");
        string renamed = Path.Combine(folder, "kit_" + new string('a',64) + ".kit");
        File.Copy(target, renamed);
        File.Copy(child, Path.Combine(folder, "personal.mango"));
        string archive = Path.Combine(folder, "Removed");
        using (File.Open(child, FileMode.Open, FileAccess.Read, FileShare.Read))
            Reject(() => store.RemovePack(gunId), "half-removed kit when its child was locked");
        Check(File.Exists(target) && File.Exists(child) && Directory.GetFiles(folder, "*.kit").Length == 5,
              "Archiving did not roll back.");
        store.RemovePack(gunId);
        Check(File.Exists(Path.Combine(folder, "personal.mango")) && !File.Exists(child), "Duplicate child not protected.");
        Check(!File.Exists(target) && Directory.GetFiles(archive, "*.kit").Length == 2 &&
            Directory.GetFiles(archive, "*.mango").Length == 1, "Related kit archive incomplete.");
        Check(File.ReadAllText(edited).EndsWith("# user edit\n") && File.ReadAllText(renamed) == trio &&
            ((dynamic)store.PreviewCollection(other)).installed, "Edited or unrelated kit was removed.");
        Check(!((dynamic)store.PreviewCollection(trio)).installed, "A duplicate child masked a missing kit.");
        store.AddCollection(trio, id);
        Check(File.Exists(target) && !File.Exists(child) && ((dynamic)store.PreviewCollection(trio)).installed,
            "Did not restore only the missing group.");
    }

    static void Queue(string root)
    {
        string scope = Path.Combine(root, "play"), folder = Path.Combine(scope, "Workshop");
        string file = Path.Combine(root, "request.mango");
        var store = new MangoStore(scope);
        string group = MangoStore.Combine(Title, Owner, new[]{Native[2], Native[0]});
        string id = Id(store.PreviewCollection(group));
        string request = Path.Combine(folder, "play_1234.request");
        foreach (var invalid in new[]{MangoStore.Combine(Title, Owner, Native),
            MangoStore.Combine(Title, Owner, new[]{Native[1], Native[0]}),
            MangoStore.Combine(Title, Owner, new[]{Native[0], Sample(1)})})
        {
            dynamic row = store.PreviewCollection(invalid);
            Check(!row.equippable, "Invalid kit reported as equippable.");
            string key = row.id;
            Reject(() => store.QueueKit(invalid, key, 1234), "non-equippable group");
        }
        Reject(() => store.QueueKit(Native[0], Id(MangoStore.PreviewText(Native[0])), 1234), "single preset request");
        Reject(() => store.QueueKit(group, id, 0), "zero pid");
        Reject(() => store.QueueKit(group, id, -1234), "negative pid");
        Reject(() => store.QueueKit(group, null, 1234), "no preview digest");
        Reject(() => store.QueueKit(group.Replace(Title, "changed"), id, 1234), "changed kit");
        Reject(() => store.QueueKit(group + "#" + new string('\u00e9',65536), id, 1234), "too many UTF-8 bytes");
        Reject(() => store.QueueKitFile(file + ":stream", id, 1234), "alternate stream");
        File.WriteAllText(file, group);
        string reviewed = Id(store.PreviewPack(file));
        File.WriteAllText(file, group.Replace("Blackout", "Whiteout"));
        Reject(() => store.QueueKitFile(file, reviewed, 1234), "changed file after preview");
        File.WriteAllBytes(file, new byte[131073]);
        Reject(() => store.QueueKitFile(file, reviewed, 1234), "oversized file request");
        Check(!Directory.Exists(scope), "Invalid kit request created files.");
        File.WriteAllText(file, group.Replace("\n", "\r\n"), Encoding.UTF8);
        store.QueueKitFile(file, reviewed, 1234);
        Check(File.ReadAllBytes(request).SequenceEqual(Encoding.UTF8.GetBytes(group)), "Request was not canonical.");
        Reject(() => store.QueueKit(group, id, 1234), "duplicate request");
        File.WriteAllText(request, "user file");
        Reject(() => store.QueueKitFile(file, reviewed, 1234), "overwrite on session collision");
        store.QueueKit(group, id, 4321);
        Check(File.ReadAllText(Path.Combine(folder, "play_4321.request")) == group && File.ReadAllText(request) == "user file",
            "Requests were not isolated.");
        Check(Directory.GetFiles(folder).Length == 2 && !((dynamic)store.PreviewCollection(group)).installed,
            "Play installed presets or left temporary files.");
        store.QueueDesign(group, 2222);
        Check(File.ReadAllText(Path.Combine(folder,"play_2222.request"))==group,"Draft changed during handoff.");
        Reject(()=>store.QueueDesign(Native[0], 2222),"single draft request");
        store.AddCollection(group,id);
        Check(((dynamic)store.State()).kits.Length==1,"Installed kit was split in the UI.");
        Reject(()=>store.QueueInstalledKit("../" + id, 7654),"invalid kit name");
        store.QueueInstalledKit(id,7654);
        Check(File.ReadAllText(Path.Combine(folder,"play_7654.request"))==group,"Installed kit changed during handoff.");
        File.WriteAllText(Path.Combine(folder,"kit_"+id+".kit"),group.Replace("Blackout","Whiteout"));
        Reject(()=>store.QueueInstalledKit(id,7655),"edited kit");
        Check(((dynamic)store.State()).kits.Length==0,"Edited kit remained listed.");
    }

    static void KitLimit(string root)
    {
        string scope = Path.Combine(root, "kit-limit"), folder = Path.Combine(scope, "Workshop");
        var store = new MangoStore(scope);
        string group = MangoStore.Combine(Title, Owner, new[]{Native[3], Native[2]});
        string id = Id(store.PreviewCollection(group));
        Directory.CreateDirectory(folder);
        for(int i=0;i<200;i++)File.WriteAllText(Path.Combine(folder, i+".kit"), "community");
        Reject(() => store.AddCollection(group,id), "kit capacity exceeded");
        Check(Directory.GetFiles(folder).Length == 200, "Kit limit did not prevent child writes.");
        File.Delete(Path.Combine(folder,"0.kit"));
        store.AddCollection(group,id);
        store.AddCollection(group,id);
        store.QueueKit(group,id,9012);
        Check(Directory.GetFiles(folder,"*.kit").Length == 200 && Directory.GetFiles(folder,"*.mango").Length == 2 &&
            Directory.GetFiles(folder,"*.request").Length == 1 && Directory.GetFiles(folder,"*.tmp").Length == 0,
            "Kit capacity affected other file types or idempotent install.");
    }

    static void Boundaries(string root, string raw)
    {
        var scope = Path.Combine(root, "limits");
        var store = new MangoStore(scope);
        var folder = Path.Combine(scope, "Workshop");
        var source = Path.Combine(root, "limits.mango");
        string[] dozen = Enumerable.Range(1, 12).Select(Sample).ToArray();
        string all = MangoStore.Combine(new string('\u00e9',40), Owner, dozen);
        Check(((dynamic)store.PreviewCollection(all)).count == 12, "Valid collection limit rejected.");
        Reject(() => store.PreviewCollection(null), "null bundle");
        Reject(() => store.PreviewCollection(raw + "#" + new string('x', 1048576)), "over-limit raw input");
        Reject(() => store.PreviewCollection(raw + "#" + new string('\u00e9', 524288)), "over-limit UTF-8 bytes");
        Reject(() => MangoStore.Combine(Title, Owner, new string[0]), "empty collection");
        Reject(() => MangoStore.Combine(Title, Owner, null), "null input");
        Reject(() => MangoStore.Combine(Title, Owner, dozen.Concat(new[] { Sample(13) }).ToArray()), "13 entries");
        Reject(() => MangoStore.Combine(Title, Owner, new[] { Native[0], "# comment\n" + Native[0] }), "duplicate after normalization");
        Reject(() => MangoStore.Combine(Title, Owner, new[] { Native[0], raw }), "nested collection");
        Reject(() => MangoStore.Combine(null, Owner, Native), "null title");
        foreach (string bad in new[] { "", "#comment", ";comment", "bad|name", "extra\ncount=4", "a\0b", new string('\u00e9',41) })
        {
            Reject(() => MangoStore.Combine(bad, Owner, Native), "malformed title");
            Reject(() => MangoStore.Combine(Title, bad, Native), "malformed author");
        }
        // Every child is individually legal and below 128 KiB. Together they exceed one MiB.
        var block = new StringBuilder("type=scene\ncount=96\n");
        for (int i = 0; i < 96; i++)
            block.Append("object.").Append(i).Append("=ABC").Append(' ', 1024).Append("0 0 0 0 0 0 0 1 1 255 0 0 1\n");
        var large = Enumerable.Range(1, 12).Select(i => MangoStore.ValidatePack(Header + "title=Scene " + i + "\n" + block)).ToArray();
        Reject(() => MangoStore.Combine(Title, Owner, large), "overlong collection");
        Reject(() => MangoStore.Combine(Title, Owner, new[] { Native[1], Native[0] + "#" + new string('x', 131072) }), "oversize child");
        File.WriteAllBytes(source, new byte[1048577]);
        Reject(() => store.PreviewPack(source), "file above 1 MiB");
        File.WriteAllBytes(source, new byte[] { 0xC0, 0x80 });
        Reject(() => store.PreviewPack(source), "invalid UTF-8");
        foreach (var malformed in new[] {
            raw.Replace("count=4", "count=3"), raw.Replace("count=4", "count=04"),
            raw.Replace("count=4", "count=4\npath=../escape"), raw.Replace("MANGO2", "MANGO9"),
            raw.Replace("type=car", "type=script"), raw.Replace("title=Nuit", "title=Nuit\ntitle=Second"),
            raw.Replace("mod.5875B5DC", "mod.01020304"), raw.Replace("EE1562E6", "not-an-id"),
            raw.Replace("type=car", "type=car\n../name=something"), raw + "url=https://invalid.example\n",
            raw.Replace("type=guns", "type=guns\nrun=do-not-run"), raw + "\n---\n", raw.Replace("type=look", "type=look\0"),
            raw.Replace("count=4", "count=5") + "---\n" + Native[0], all.Replace("count=12", "count=13") + "---\n" + Sample(13) })
        {
            Reject(() => store.PreviewCollection(malformed), "bad child or header");
            Reject(() => store.AddCollection(malformed, Id(store.PreviewCollection(raw))), "malformed install");
        }
        Check(!Directory.Exists(scope), "Invalid bundle created files.");

        Directory.CreateDirectory(folder);
        string collision = FileName(folder, Native.Last());
        File.WriteAllText(collision, "reserved");
        string id = Id(store.PreviewCollection(raw));
        Reject(() => store.AddCollection(raw, id), "collision with user's file");
        Check(Directory.GetFiles(folder).Length == 1 && File.ReadAllText(collision) == "reserved", "Partial writes or clobbered target.");
        File.Delete(collision);
        // Unknown community files still count towards the native 200-file cap.
        for (int i = 0; i < 197; i++) File.WriteAllText(Path.Combine(folder, i + ".mango"), "# Existing\n");
        Reject(() => store.AddCollection(raw, id), "insufficient Workshop capacity");
        Check(Directory.GetFiles(folder).Length == 197, "Partial install when full.");
        File.Delete(Path.Combine(folder, "0.mango"));
        store.AddCollection(raw, id);
        store.AddCollection(raw, id);
        Check(Directory.GetFiles(folder).Length == 200 && Directory.GetFiles(folder, "*.tmp").Length == 0,
            "Exact-capacity install or no-op failed.");
    }

    static void Main()
    {
        string root = Path.Combine(Path.GetTempPath(), "MangoBundles-" + Guid.NewGuid().ToString("N"));
        if (Directory.Exists(root)) throw new IOException("Non-unique test scope.");
        Directory.CreateDirectory(root);
        try
        {
            string body = MangoStore.Combine(Title, Owner, Native);
            Singles(root);
            Complete(root, body);
            Kits(root);
            Queue(root);
            KitLimit(root);
            Boundaries(root, body);
            Console.WriteLine("Bundles: " + checks + " checks passed.");
        }
        catch (Exception ex) { Console.Error.WriteLine(ex.ToString()); Environment.ExitCode = 1; }
        finally { Directory.Delete(root, true); }
    }
}
