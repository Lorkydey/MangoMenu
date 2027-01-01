using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using Microsoft.Win32.SafeHandles;

internal sealed class MangoInspection
{
    public int total, present, missing, conflicts, preserved;
    public bool parked, coreMatches, canInstall, pinnedHook, sharedShader;
    public string warning = "";
    // Independent of the shortened file lists shown in the installation summary.
    public Dictionary<string,string> dependencies = new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
    public string duplicate = "";
    public string[] missingFiles = new string[0], conflictFiles = new string[0], preservedFiles = new string[0];
}

// The only source is this executable's embedded package. A selected path
// points at a local mods folder, never a package, URL or executable to run.
internal sealed class MangoInstaller
{
    const string AsI = "MangoMenu.asi", Hook = "ViceHook.dll";
    const int MB = 1024 * 1024;
    static readonly StringComparer Case = StringComparer.OrdinalIgnoreCase;
    static readonly Regex Allowed = new Regex(
        @"\A(MangoMenu\.asi|ViceHook\.dll|PhoneSDK/apps/mango_mechanic/(name\.txt|layout\.json)|MangoMenu/(" +
        @"characters/cj\.msk|Nextbots/README\.txt|nextbot-intro\.wav|(physgun|toolgun)/CREDITS\.txt|" +
        @"physgun/physgun\.mpg|toolgun/toolgun\.mpg|MangoPreviewCache\.exe|mango_breaker\.hlsl|" +
        @"banner\.png|mangologo\.png|settings\.default\.ini|themes/(mango\.ini|midnight_gold\.ini|coast\.png)|" +
        @"themes/graphite/(search|(amber-)?(player|vehicles|weapons|looks|world|fun|quick|manager|settings|group))\.png|" +
        @"(objects|locations|peds|scenarios|vehicles|vehicle_model_parts|vehicle_parts|weapons)\.txt|" +
        @"locales/[a-z]{2}-[A-Z]{2}\.ini|pricedown/metrics\.txt|(pricedown|xmas)/[A-Za-z0-9_-]+\.png))\z",
        RegexOptions.CultureInvariant);
    static readonly Regex Device = new Regex(@"\A(CON|NUL|AUX|PRN|COM[1-9]|LPT[1-9])(\.|\z)",
        RegexOptions.CultureInvariant | RegexOptions.IgnoreCase);
    readonly string folder;
    sealed class Item
    {
        public string Name, Hash;
        public int Length;
    }
    sealed class Plan
    {
        public readonly MangoInspection Result = new MangoInspection();
        public readonly List<Item> Missing = new List<Item>();
    }

    public MangoInstaller(string mods) { folder = mods; }

    static void Check(bool ok, string error)
    {
        if (!ok) throw new InvalidDataException(error);
    }

    static Stream Resource(string name)
    {
        Stream s = typeof(MangoInstaller).Assembly.GetManifestResourceStream(name);
        Check(s != null, "Missing embedded Mango package.");
        return s;
    }

    static string Digest(Stream input)
    {
        using (var h = SHA256.Create())
            return BitConverter.ToString(h.ComputeHash(input)).Replace("-", "");
    }

    static Dictionary<string,Item> Manifest()
    {
        var items = new Dictionary<string,Item>(Case);
        int size = 0;
        using (Stream stream = Resource("payload.txt"))
        using (var reader = new StreamReader(stream, new UTF8Encoding(false, true)))
        {
            Check(stream.Length <= 256 * 1024, "Invalid Mango manifest.");
            string line;
            while ((line = reader.ReadLine()) != null)
            {
                if (line.Length == 0) continue;
                string[] cells = line.Split('\t');
                int bytes;
                Check(cells.Length == 3 && Regex.IsMatch(cells[0], @"\A[0-9A-F]{64}\z")
                    && Allowed.IsMatch(cells[2]) && !Device.IsMatch(Path.GetFileName(cells[2]))
                    && !items.ContainsKey(cells[2]), "Unexpected Mango package path.");
                Check(int.TryParse(cells[1], NumberStyles.None, CultureInfo.InvariantCulture, out bytes)
                    && bytes > 0 && bytes <= 48 * MB && (size += bytes) <= 128 * MB && items.Count < 512,
                    "Invalid Mango package size.");
                items.Add(cells[2], new Item { Name = cells[2], Hash = cells[0], Length = bytes });
            }
        }
        Check(items.ContainsKey(AsI) && items.ContainsKey(Hook) && items.ContainsKey("MangoMenu/settings.default.ini"),
              "Incomplete Mango package.");
        return items;
    }

    // Only missing paths are treated as absent. Permission, link and type
    // errors must block installation rather than falling back to another path.
    static bool Regular(string path, bool directory)
    {
        try
        {
            var a = File.GetAttributes(path);
            Check((a & FileAttributes.ReparsePoint) == 0 && ((a & FileAttributes.Directory) != 0) == directory,
                  "Link or path collision: " + Path.GetFileName(path));
            return true;
        }
        catch (FileNotFoundException) { return false; }
        catch (DirectoryNotFoundException) { return false; }
    }

    static IEnumerable<string> Parents(string path)
    {
        var parts = new Stack<string>();
        for (var d = new DirectoryInfo(path); d != null; d = d.Parent) parts.Push(d.FullName);
        return parts;
    }

    void ValidateFolder()
    {
        Check(!string.IsNullOrEmpty(folder) && Regex.IsMatch(folder, @"\A[A-Za-z]:[\\/]") &&
              Case.Equals(Path.GetFullPath(folder), folder.Replace('/', '\\')) &&
              Case.Equals(Path.GetFileName(folder), "mods"), "Choose a local mods folder.");
        string root = Path.GetPathRoot(folder);
        var type = new DriveInfo(root).DriveType;
        Check((type == DriveType.Fixed || type == DriveType.Removable) && !Case.Equals(root, Path.GetDirectoryName(folder)),
              "Select a game profile on a local disk.");
        foreach (var dir in Parents(Path.GetDirectoryName(folder)))
            Check(Regular(dir, true), "The game profile no longer exists.");
        Regular(folder, true);
    }

    static bool HasPath(string dir, HashSet<string> checkedDirs)
    {
        if (checkedDirs.Contains(dir)) return true;
        string parent = Path.GetDirectoryName(dir);
        if (parent != null && !HasPath(parent, checkedDirs)) return false;
        if (!Regular(dir, true)) return false;
        checkedDirs.Add(dir);
        return true;
    }

    string At(Item item)
    {
        return Path.Combine(folder, item.Name.Replace('/', '\\'));
    }

    static bool Matches(string path, Item item, string expected)
    {
        using (var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read))
        {
            if (expected == item.Hash && f.Length != item.Length) return false;
            if (f.Length > 48 * MB) return false;
            return Digest(f) == expected;
        }
    }

    // Read, never execute, this user's optional launch guards. Any ambiguous
    // or conflicting pin blocks repair, even if the script would permit it.
    Dictionary<string,string> Pinned(out bool shaderOverride)
    {
        var pins = new Dictionary<string,string>(Case);
        shaderOverride=true;
        foreach (string script in Directory.EnumerateFiles(Path.GetDirectoryName(folder), "Lancer*.ps1"))
        {
            Check(Regular(script, false) && new FileInfo(script).Length <= 1024 * 1024, "Check the profile launch guards.");
            string text = File.ReadAllText(script);
            shaderOverride &= text.Contains("$tsDir = Join-Path $root 'TsunamiRuntime'") &&
                              text.Contains("$tsShader = Join-Path $tsDir 'mango_breaker.hlsl'") &&
                              text.Contains("$profile.MANGO_BREAKER_SHADER = $tsShader");
            foreach (string name in new[] { AsI, Hook })
            {
                string key = @"(?im)^[ \t]*['""]mods[\\/]" + Regex.Escape(name) + @"['""][ \t]*=[ \t]*['""]([0-9A-F]{64})['""][ \t]*;?[ \t]*\r?$";
                var matches = Regex.Matches(text, key, RegexOptions.CultureInvariant);
                Check(matches.Count == 1, "Cannot verify the launcher hash for " + name);
                string hash = matches[0].Groups[1].Value.ToUpperInvariant();
                Check(!pins.ContainsKey(name) || pins[name] == hash, "Different launcher hashes for " + name);
                pins[name] = hash;
            }
        }
        return pins;
    }

    // Recognise copies of the trainer, not every unrelated plugin that
    // happens to contain "mango". Never load a third-party DLL to identify it.
    internal static string Duplicate(string dir)
    {
        if (!Regular(dir, true)) return "";
        foreach (var file in Directory.EnumerateFiles(dir, "*.asi"))
        {
            var name = Path.GetFileName(file);
            if (!Case.Equals(name, AsI) && Regex.IsMatch(name,
                @"^mango[ _-]?menu(?:[ ._-]+(?:copy|copie|old|backup|beta|v?\d+|\(\d+\)).*)?\.asi$",
                RegexOptions.IgnoreCase | RegexOptions.CultureInvariant)) return name;
        }
        return "";
    }

    Plan Examine(Dictionary<string,Item> items)
    {
        ValidateFolder();
        bool shaderOverride;
        var pins = Pinned(out shaderOverride);
        var plan = new Plan();
        var result = plan.Result;
        result.total = items.Count;
        var clashes = new List<string>();
        var custom = new List<string>();
        var dirs = new HashSet<string>(Case);
        result.duplicate = Duplicate(folder);
        string nested = Path.Combine(folder,"mods");
        if (Regular(nested,true) && (Regular(Path.Combine(nested,AsI),false) || Regular(Path.Combine(nested,Hook),false)))
            result.duplicate = "mods/mods";
        int core = 0;
        foreach (var item in items.Values.OrderBy(x => x.Name, Case))
        {
            string path = At(item);
            if(item.Name==AsI && Regular(path+".disabled",false)){
                if (Regular(path,false)) result.duplicate = AsI + ".disabled";
                else {
                    path+=".disabled";
                    result.parked=true;
                }
            }
            bool essential = item.Name == Hook || item.Name == AsI;
            bool report = essential || item.Name == "MangoMenu/MangoPreviewCache.exe" ||
                item.Name == "MangoMenu/characters/cj.msk" || item.Name == "MangoMenu/mango_breaker.hlsl";
            if (report) result.dependencies[item.Name] = "different";
            string pin;
            bool pinned = pins.TryGetValue(item.Name, out pin);
            if (!HasPath(Path.GetDirectoryName(path), dirs) || !Regular(path, false))
            {
                if (shaderOverride && pins.Count>0 && item.Name=="MangoMenu/mango_breaker.hlsl")
                {
                    // This local runtime explicitly sources the shader outside mods.
                    // Only accept the known literal location and exact bundled bytes.
                    string runtime=Path.Combine(Path.GetDirectoryName(folder),"TsunamiRuntime");
                    string shader=Path.Combine(runtime,"mango_breaker.hlsl");
                    if (Regular(runtime,true) && Regular(Path.Combine(runtime,"vodka.exe"),false) &&
                        Regular(shader,false) && Matches(shader,item,item.Hash))
                    {
                        result.sharedShader=true;
                        result.dependencies[item.Name]="verified";
                        result.present++;
                        continue;
                    }
                }
                if (item.Name == Hook && Regular(path+".disabled", false))
                {
                    result.dependencies[Hook] = "disabled";
                    clashes.Add(item.Name);
                }
                else if (pinned && pin != item.Hash) clashes.Add(item.Name);
                else
                {
                    if (report) result.dependencies[item.Name] = "missing";
                    plan.Missing.Add(item);
                }
                continue;
            }
            if (essential && pinned && pin != item.Hash)
            {
                if (item.Name == Hook && Matches(path, item, pin))
                {
                    result.pinnedHook = true;
                    result.dependencies[Hook] = "pinned";
                    custom.Add(item.Name);
                    core++;
                }
                else clashes.Add(item.Name);
            }
            else if (Matches(path, item, item.Hash))
            {
                result.present++;
                if (report) result.dependencies[item.Name] = item.Name == AsI && result.parked ? "paused" : "verified";
                if (essential) core++;
            }
            else if (essential) clashes.Add(item.Name);
            else custom.Add(item.Name);
        }
        result.preserved = custom.Count;
        result.preservedFiles = custom.Take(10).ToArray();
        result.missing = plan.Missing.Count;
        result.missingFiles = plan.Missing.Take(10).Select(x => x.Name).ToArray();
        result.conflicts = clashes.Count;
        result.conflictFiles = clashes.Take(10).ToArray();
        result.coreMatches = core == 2;
        result.canInstall = result.conflicts == 0 && result.duplicate.Length == 0 && result.missing != 0;
        if (result.conflicts != 0)
            result.warning = "Different core files or launcher hashes. No files will be overwritten.";
        return plan;
    }

    public void Park(bool disabled, Func<bool> running)
    {
        ValidateFolder();
        var report=Examine(Manifest()).Result;
        Check((report.duplicate.Length==0 || (disabled && report.duplicate!=AsI+".disabled")) && report.coreMatches && report.conflicts==0 && report.parked!=disabled,"Check the installation before switching Mango Menu.");
        foreach(string guard in Directory.EnumerateFiles(Path.GetDirectoryName(folder),"Lancer*.ps1"))
            Check(File.ReadAllText(guard).Contains("MangoMenu.asi.disabled"),"This profile requires Mango Menu.");
        string active=Path.Combine(folder,AsI), parked=active+".disabled";
        string before=disabled?active:parked,after=disabled?parked:active;
        Check(Regular(before,false) && !Regular(after,false),"Check the installation before switching Mango Menu.");
        Check(!running(),"Close the game before switching Mango Menu.");
        File.Move(before,after);
        try{
            var result=Examine(Manifest()).Result;
            Check(result.coreMatches && result.conflicts==0 && result.parked==disabled,"Mango Menu verification failed.");
        }catch{
            if(Regular(after,false) && !Regular(before,false)) File.Move(after,before);
            throw;
        }
    }

    public MangoInspection Inspect()
    {
        try { return Examine(Manifest()).Result; }
        catch (Exception e) { return new MangoInspection { conflicts = 1, warning = e.Message }; }
    }

    // Pin each directory while its children are committed. Open the link
    // itself and deny rename/delete sharing, then verify the name again.
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern SafeFileHandle CreateFile(string path, uint access, uint share, IntPtr security,
                                            uint creation, uint flags, IntPtr template);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool CreateDirectory(string path, IntPtr security);
    sealed class InstallScope : IDisposable
    {
        readonly Dictionary<string,SafeFileHandle> locks = new Dictionary<string,SafeFileHandle>(Case);
        readonly Stack<string> made = new Stack<string>();
        readonly Stack<KeyValuePair<string,Item>> added = new Stack<KeyValuePair<string,Item>>();
        public bool committed;
        public void Prepare(string dir)
        {
            foreach (var p in Parents(dir))
            {
                if (locks.ContainsKey(p)) continue;
                if (!Regular(p, true))
                {
                    if (!CreateDirectory(p, IntPtr.Zero)) throw new IOException("Cannot create " + p);
                    made.Push(p);
                }
                var handle = CreateFile(p, 0, 3, IntPtr.Zero, 3, 0x02200000, IntPtr.Zero);
                locks.Add(p, handle);
                Check(!handle.IsInvalid && Regular(p, true), "Cannot secure installation path: " + p);
            }
        }
        public void Publish(string dest, Item item, byte[] bytes)
        {
            string parent = Path.GetDirectoryName(dest);
            Prepare(parent);
            string temp = Path.Combine(parent, ".mango-" + Guid.NewGuid().ToString("N") + ".tmp");
            bool created = false;
            try
            {
                using (var file = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                {
                    created = true;
                    file.Write(bytes, 0, bytes.Length);
                    file.Flush(true);
                }
                // File.Move never replaces a concurrently created user file.
                File.Move(temp, dest);
                created = false;
                added.Push(new KeyValuePair<string,Item>(dest, item));
            }
            finally { if (created) File.Delete(temp); }
        }
        public void Dispose()
        {
            var failed = false;
            if (!committed)
                foreach (var pair in added)
                    try
                    {
                        if (Regular(pair.Key, false) && Matches(pair.Key, pair.Value, pair.Value.Hash))
                            File.Delete(pair.Key);
                    }
                    catch (Exception) { failed = true; }
            foreach (var h in locks.Values) h.Dispose();
            if (!committed)
                foreach (var dir in made)
                    try
                    {
                        if (Regular(dir, true) && !Directory.EnumerateFileSystemEntries(dir).Any())
                            Directory.Delete(dir, false);
                    }
                    catch (Exception) { failed = true; }
            if (failed) throw new IOException("Installation interrupted. Check the mods folder before retrying.");
        }
    }

    static byte[] Verified(ZipArchiveEntry entry, Item item)
    {
        byte[] bytes = new byte[item.Length];
        using (var input = entry.Open())
        {
            int at = 0;
            while (at < bytes.Length)
            {
                int n = input.Read(bytes, at, bytes.Length - at);
                if (n <= 0) throw new EndOfStreamException();
                at += n;
            }
            Check(input.ReadByte() == -1, "Mango file exceeds declared size.");
        }
        using (var buffer = new MemoryStream(bytes, false))
            Check(Digest(buffer) == item.Hash, "Embedded file failed verification: " + item.Name);
        return bytes;
    }

    public void Install()
    {
        var items = Manifest();
        var plan = Examine(items);
        Check(plan.Result.duplicate.Length == 0, "Another copy of Mango Menu is active.");
        Check(plan.Result.conflicts == 0, plan.Result.warning);
        if (!plan.Result.canInstall) return;
        using (Stream input = Resource("payload.zip"))
        using (var archive = new ZipArchive(input, ZipArchiveMode.Read))
        using (var transaction = new InstallScope())
        {
            var entries = new Dictionary<string,ZipArchiveEntry>(Case);
            foreach (var entry in archive.Entries)
            {
                Item item;
                Check(items.TryGetValue(entry.FullName, out item) && entry.FullName == item.Name &&
                    entry.Length == item.Length && !entries.ContainsKey(entry.FullName), "Unexpected embedded file.");
                entries.Add(entry.FullName, entry);
            }
            Check(entries.Count == items.Count, "Incomplete embedded package.");
            // Publish assets before the bridge and plugin. Any failed write
            // or final integrity mismatch rolls back only this transaction.
            foreach (var file in plan.Missing.OrderBy(x => x.Name == AsI ? 2 : x.Name == Hook ? 1 : 0))
                transaction.Publish(At(file), file, Verified(entries[file.Name], file));
            var final = Examine(items).Result;
            Check(final.missing == 0 && final.conflicts == 0 && final.duplicate.Length == 0 && final.coreMatches &&
                  final.present == plan.Result.present + plan.Result.missing,
                  "Installation changed during verification. Please scan again.");
            transaction.committed = true;
        }
    }
}
