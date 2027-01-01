// Compile with Installer.cs, System.IO.Compression and the same two
// payload resources as the desktop app. No path arguments are accepted.
using System;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;

internal static class InstallerTest
{
    static int checks;
    static void Check(bool v)
    {
        if (!v) throw new Exception("Installer check " + (checks + 1) + " failed");
        checks++;
    }

    static void Reject(MangoInstaller installer)
    {
        try { installer.Install(); }
        catch (InvalidDataException) { checks++; return; }
        catch (IOException) { checks++; return; }
        throw new Exception("Unexpected installation success.");
    }

    static string Hash(string path)
    {
        using (var h = SHA256.Create())
        using (var f = File.OpenRead(path)) return BitConverter.ToString(h.ComputeHash(f)).Replace("-", "");
    }

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
    static extern bool CreateSymbolicLink(string link, string target, int flags);

    static void Run(string root)
    {
        string mods = Path.Combine(root, "mods");
        string data = Path.Combine(mods, "MangoMenu");
        string asi = Path.Combine(mods, "MangoMenu.asi");
        string hook = Path.Combine(mods, "ViceHook.dll");
        string config = Path.Combine(data, "settings.default.ini");
        string guard = Path.Combine(root, "Lancer.ps1");
        string native = Path.Combine(root, "Lancer-Natif.ps1");
        var app = new MangoInstaller(mods);
        var before = app.Inspect();
        Check(before.missing == before.total && before.total >= 5 && before.canInstall);
        Check(!before.coreMatches && before.conflicts == 0 && before.missingFiles.Length <= 10);
        Check(before.dependencies["ViceHook.dll"]=="missing" && before.dependencies["MangoMenu.asi"]=="missing");
        Check(!Directory.Exists(mods));
        Reject(new MangoInstaller(root));
        Reject(new MangoInstaller(Path.Combine(root, "x", "..", "mods")));
        Reject(new MangoInstaller(Path.Combine(root, "missing", "mods")));
        Directory.CreateDirectory(mods);
        File.WriteAllText(data, "collision");
        Reject(app);
        Check(!File.Exists(asi) && File.ReadAllText(data) == "collision");
        File.Delete(data);
        string other = Directory.CreateDirectory(Path.Combine(root, "other")).FullName;
        if (CreateSymbolicLink(data, other, 3) || CreateSymbolicLink(data, other, 1))
        {
            try
            {
                Reject(app);
                Check(!Directory.EnumerateFileSystemEntries(other).Any());
            }
            finally { Directory.Delete(data); }
        }
        app.Install();
        var full = app.Inspect();
        Check(full.total == before.total && full.present == full.total && full.coreMatches);
        Check(full.missing == 0 && full.conflicts == 0 && full.preserved == 0 && !full.canInstall);
        string[] paths = { Path.Combine(data,"settings.ini"), Path.Combine(data,"manager.ini"),
                           Path.Combine(data,"outfits.ini"), Path.Combine(mods,"Other.asi"), config };
        foreach (var path in paths) File.WriteAllText(path, "personal");
        app.Install();
        var custom = app.Inspect();
        Check(custom.preserved == 1 && custom.coreMatches && !custom.canInstall && custom.missing == 0);
        Check(custom.dependencies["ViceHook.dll"]=="verified" && custom.dependencies["MangoMenu.asi"]=="verified");
        File.WriteAllText(asi+".disabled","previous");
        Check(app.Inspect().duplicate=="MangoMenu.asi.disabled");
        Reject(app);
        File.Delete(asi+".disabled");
        string companion = Path.Combine(mods, "MangoPhone.asi");
        File.WriteAllText(companion,"fixture");
        Check(app.Inspect().duplicate=="");
        string copy = Path.Combine(mods,"MangoMenu (2).asi");
        File.Move(companion,copy);
        Check(app.Inspect().duplicate=="MangoMenu (2).asi" && !app.Inspect().canInstall);
        Reject(app);
        File.Delete(copy);
        var nested=Directory.CreateDirectory(Path.Combine(mods,"mods")).FullName;
        File.WriteAllText(Path.Combine(nested, "MangoMenu.asi"),"nested fixture");
        Check(app.Inspect().duplicate=="mods/mods");
        Reject(app);
        File.Delete(Path.Combine(nested, "MangoMenu.asi"));
        File.Move(hook,hook+".disabled");
        var pausedHook=app.Inspect();
        Check(pausedHook.dependencies["ViceHook.dll"]=="disabled" && !pausedHook.canInstall && !pausedHook.coreMatches);
        Reject(app);
        Check(File.Exists(hook+".disabled") && !File.Exists(hook));
        File.Move(hook+".disabled",hook);
        string origAsi = Hash(asi);
        string origHook = Hash(hook);
        string script = "  'mods\\MangoMenu.asi'='" + origAsi + "'\r\n    'mods\\ViceHook.dll'='" + origHook + "'\r\n";
        string shader=Path.Combine(data,"mango_breaker.hlsl");
        if(File.Exists(shader)){
            string runtime=Directory.CreateDirectory(Path.Combine(root,"TsunamiRuntime")).FullName;
            string shared=Path.Combine(runtime,"mango_breaker.hlsl");
            File.Move(shader,shared);
            File.WriteAllText(Path.Combine(runtime,"vodka.exe"),"Fixture");
            Check(!app.Inspect().sharedShader && app.Inspect().missing==1);
            File.WriteAllText(guard,script+"$tsDir = Join-Path $root 'TsunamiRuntime'\n$tsShader = Join-Path $tsDir 'mango_breaker.hlsl'\n$profile.MANGO_BREAKER_SHADER = $tsShader\n");
            Check(app.Inspect().sharedShader && app.Inspect().missing==0);
            byte[] pristine=File.ReadAllBytes(shared);
            File.AppendAllText(shared,"changed");
            Check(!app.Inspect().sharedShader && app.Inspect().missing==1);
            File.WriteAllBytes(shader,pristine);
            File.Delete(guard);
        }
        File.WriteAllText(asi, "custom");
        File.Delete(hook);
        var changed = app.Inspect();
        Check(!changed.coreMatches && !changed.canInstall && changed.conflicts == 1);
        Reject(app);
        Check(!File.Exists(hook) && File.ReadAllText(asi) == "custom");
        File.Delete(asi);
        File.WriteAllText(guard, "unknown");
        Reject(app);
        File.WriteAllText(guard, script);
        File.WriteAllText(native, script.Replace(origHook, new string('A', 64)));
        Reject(app);
        File.WriteAllText(native, script);
        Check(app.Inspect().missing == 2 && app.Inspect().canInstall);
        app.Install();
        Check(Hash(asi) == origAsi && Hash(hook) == origHook);
        File.WriteAllText(hook, "local");
        string pinned = script.Replace(origHook, Hash(hook));
        File.WriteAllText(guard, pinned);
        File.WriteAllText(native, pinned);
        var matched = app.Inspect();
        Check(matched.coreMatches && matched.pinnedHook && matched.conflicts == 0 && matched.preserved == 2);
        Check(matched.dependencies["ViceHook.dll"]=="pinned");
        File.Delete(hook);
        Check(app.Inspect().conflicts != 0 && !app.Inspect().canInstall);
        Reject(app);
        Check(!File.Exists(hook));
        foreach (var path in paths) Check(File.ReadAllText(path) == "personal");
        Check(!Directory.GetFiles(mods, "*.tmp", SearchOption.AllDirectories).Any());
    }

    static void Main(string[] args)
    {
        var root = Path.Combine(Path.GetTempPath(), "MangoInstaller-" + Guid.NewGuid().ToString("N"));
        if (Directory.Exists(root)) throw new IOException("Non-unique test root");
        Directory.CreateDirectory(root);
        try
        {
            // Optional negative fixture: pass a manifest with a deliberately
            // incorrect ASI digest, checked after all assets were published.
            if (args.SequenceEqual(new[]{"--bad-asi"}))
            {
                string mods = Path.Combine(root, "mods");
                Reject(new MangoInstaller(mods));
                Check(!Directory.Exists(mods));
            }
            else Run(root);
        }
        finally { Directory.Delete(root, true); }
        Console.WriteLine("PASS installer checks: " + checks);
    }
}
