using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using System.Windows.Forms;

// The manager and the game share a small declarative file. IDs always come
// from the application catalog, never from a template or an executable command.
internal sealed class MangoLayoutStore
{
    const int MaxBytes = 16384;
    const string Header = "MANGO-LAYOUT/1";
    const string Missing = "missing";
    const string Invalid = "Invalid menu layout.";
    const string Changed = "Menu layout changed. Reopen the editor.";
    static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);
    // Both child pages remain in the v1 file, so an older installation can
    // still read every layout and custom groups keep their original IDs.
    static readonly string[] LegacyDefault = {
        "quick", "player", "police", "vehicles", "weapons", "money",
        "appearance", "world", "fun", "manager", "settings"
    };
    static readonly string[] BuiltIn = {
        "player", "police", "money", "vehicles", "weapons", "appearance",
        "world", "fun", "quick", "manager", "settings"
    };
    static bool HasActions(string category)
    {
        return BuiltIn.Contains(category) && category != "quick" &&
               category != "manager" && category != "settings";
    }
    readonly string folder, file;
    readonly HashSet<string> ids = new HashSet<string>(StringComparer.Ordinal);
    readonly Entry[] entries;

    internal sealed class Entry
    {
        public string id, category, label;
    }

    internal sealed class Group
    {
        public string id, title;
        public string[] items;
    }

    internal sealed class Document
    {
        public string revision, mode;
        public string[] order, hidden;
        public Group[] groups;
        public Entry[] catalog;
    }

    static void Check(bool valid)
    {
        if (!valid) throw new InvalidDataException(Invalid);
    }

    internal MangoLayoutStore(string directory, Stream catalog)
    {
        folder = Path.GetFullPath(directory);
        file = Path.Combine(folder, "layout.mango");
        Check(catalog != null);
        var rows = new List<Entry>();
        // The resource is also a C++ raw string. Its first and last lines
        // delimit that string, and the final two fields are game-only keys.
        using (var reader = new StreamReader(catalog, Utf8, false))
        {
            reader.ReadLine();
            string line;
            while ((line = reader.ReadLine()) != null && reader.Peek() >= 0)
            {
                var fields = line.Split('\t');
                Check(fields.Length == 5 && HasActions(fields[0]) &&
                      Regex.IsMatch(fields[1], @"\A[a-z0-9._-]+\z") &&
                      !BuiltIn.Contains(fields[1]) && !Custom(fields[1]) &&
                      ids.Add(fields[1]) && !String.IsNullOrWhiteSpace(fields[2]));
                rows.Add(new Entry { category = fields[0], id = fields[1], label = fields[2] });
            }
        }
        Check(rows.Count > 0);
        entries = rows.ToArray();
    }

    // The catalog's English label remains available in standalone builds
    // or when a new action has not reached the translation table yet.
    internal void Localize(Stream labels, string language)
    {
        int column = 1 + Array.IndexOf(new[] { "en", "fr", "de", "es", "pt", "ru", "tr", "zh" }, language);
        if (labels == null || column == 0) return;
        var actions = entries.ToDictionary(entry => entry.id, StringComparer.Ordinal);
        using (var reader = new StreamReader(labels, Utf8, false))
        {
            string line;
            while ((line = reader.ReadLine()) != null)
            {
                var fields = line.Split('\t');
                Entry action;
                if (fields.Length > column && !String.IsNullOrWhiteSpace(fields[column]) &&
                    actions.TryGetValue(fields[0], out action))
                    action.label = fields[column];
            }
        }
    }

    static bool Custom(string id)
    {
        return id != null && id.Length == 7 && id.StartsWith("custom", StringComparison.Ordinal) &&
               id[6] >= '1' && id[6] <= '8';
    }

    static bool Unique(string[] values)
    {
        return values.Length == values.Distinct(StringComparer.Ordinal).Count();
    }

    void Validate(Document layout)
    {
        Check(layout.mode == "modern" || layout.mode == "classic");
        Check(layout.groups.Length <= 8);
        var names = new HashSet<string>(BuiltIn, StringComparer.Ordinal);
        foreach (var group in layout.groups)
        {
            Check(Custom(group.id) && names.Add(group.id));
            Check(!String.IsNullOrWhiteSpace(group.title) && group.title.Length <= 32 &&
                  !group.title.Any(c => Char.IsControl(c) || c == '<' || c == '>'));
            Check(group.items.Length <= 30 && Unique(group.items) && group.items.All(ids.Contains));
        }
        Check(layout.order.Length == names.Count && names.SetEquals(layout.order));
        Check(Unique(layout.hidden) && layout.hidden.All(id => id != "settings" &&
              (names.Contains(id) || ids.Contains(id))));
    }

    static string After(string line, string prefix)
    {
        Check(line.StartsWith(prefix, StringComparison.Ordinal));
        return line.Substring(prefix.Length);
    }

    static string[] Csv(string text)
    {
        return text.Length == 0 ? new string[0] : text.Split(',');
    }

    static string Revision(byte[] bytes)
    {
        using (var sha = SHA256.Create()) return Convert.ToBase64String(sha.ComputeHash(bytes));
    }

    Document Decode(byte[] bytes)
    {
        Check(bytes.Length > 0 && bytes.Length <= MaxBytes);
        string text;
        try { text = Utf8.GetString(bytes); }
        catch (DecoderFallbackException) { throw new InvalidDataException(Invalid); }
        if (text.EndsWith("\n", StringComparison.Ordinal)) text = text.Substring(0, text.Length - 1);
        var lines = text.Split('\n');
        Check(lines.Length >= 4 && lines.Length <= 12 && lines[0] == Header);
        var layout = new Document {
            mode = After(lines[1], "mode="), order = Csv(After(lines[2], "order=")),
            hidden = Csv(After(lines[3], "hidden=")), groups = new Group[lines.Length - 4],
            revision = Revision(bytes), catalog = entries
        };
        for (int i = 4; i < lines.Length; i++)
        {
            string line = lines[i];
            int eq = line.IndexOf('='), tab = line.IndexOf('\t');
            Check(eq > 0 && tab > eq);
            layout.groups[i - 4] = new Group {
                id = line.Substring(0, eq), title = line.Substring(eq + 1, tab - eq - 1),
                items = Csv(line.Substring(tab + 1))
            };
        }
        Validate(layout);
        // Keep the original revision for conflict detection. Reading an old
        // file does not rewrite it or change a user's custom ordering.
        if (layout.order.SequenceEqual(LegacyDefault))
            layout.order = (string[])BuiltIn.Clone();
        return layout;
    }

    // Reject extra fields and non-string values instead of coercing arbitrary
    // JSON into a document. The catalog is only supplied by the host.
    static Dictionary<string, object> Fields(object value, params string[] keys)
    {
        var row = value as Dictionary<string, object>;
        Check(row != null && row.Count == keys.Length && keys.All(row.ContainsKey));
        return row;
    }

    static object[] ListValues(object value)
    {
        var items = value as object[];
        Check(items != null);
        return items;
    }

    static string[] Strings(object value)
    {
        var items = ListValues(value);
        Check(items.All(item => item is string));
        return items.Cast<string>().ToArray();
    }

    static Document Draft(string json)
    {
        Check(!String.IsNullOrEmpty(json) && json.Length <= 65536);
        object parsed;
        try
        {
            var parser = new JavaScriptSerializer { RecursionLimit = 8, MaxJsonLength = 65536 };
            parsed = parser.DeserializeObject(json);
        }
        catch (ArgumentException) { throw new InvalidDataException(Invalid); }
        catch (InvalidOperationException) { throw new InvalidDataException(Invalid); }
        var doc = Fields(parsed, "mode", "revision", "order", "hidden", "groups");
        Check(doc["revision"] is string);
        return new Document {
            revision = (string)doc["revision"], mode = doc["mode"] as string,
            order = Strings(doc["order"]), hidden = Strings(doc["hidden"]),
            groups = ListValues(doc["groups"]).Select(value => {
                var row = Fields(value, "id", "title", "items");
                return new Group {
                    id = row["id"] as string, title = row["title"] as string, items = Strings(row["items"])
                };
            }).ToArray()
        };
    }

    byte[] Encode(Document draft)
    {
        Validate(draft);
        var text = new StringBuilder(Header);
        text.Append("\nmode=").Append(draft.mode);
        text.Append("\norder=").Append(String.Join(",", draft.order));
        text.Append("\nhidden=").Append(String.Join(",", draft.hidden)).Append('\n');
        foreach (var group in draft.groups)
            text.Append(group.id).Append('=').Append(group.title).Append('\t')
                .Append(String.Join(",", group.items)).Append('\n');
        byte[] bytes;
        try { bytes = Utf8.GetBytes(text.ToString()); }
        catch (EncoderFallbackException) { throw new InvalidDataException(Invalid); }
        Check(bytes.Length <= MaxBytes);
        return bytes;
    }

    static bool Regular(string path, bool directory)
    {
        try
        {
            var flags = File.GetAttributes(path);
            if ((flags & FileAttributes.ReparsePoint) != 0 ||
                ((flags & FileAttributes.Directory) != 0) != directory)
                throw new IOException("Expected a regular local file.");
            return true;
        }
        catch (FileNotFoundException) { return false; }
    }

    static void CheckFolder(string path)
    {
        for (var dir = new DirectoryInfo(path); dir != null; dir = dir.Parent)
            if (!Regular(dir.FullName, true)) throw new IOException("Folder unavailable.");
    }

    static void CheckPickerFile(string path)
    {
        if (!Regex.IsMatch(path, @"\A[A-Za-z]:[\\/][^:]*\z") ||
            !String.Equals(Path.GetExtension(path), ".mango", StringComparison.OrdinalIgnoreCase) ||
            new DriveInfo(Path.GetPathRoot(path)).DriveType == DriveType.Network)
            throw new IOException("Choose a local .mango file.");
        CheckFolder(Path.GetDirectoryName(path));
    }

    Document ReadFile(string path)
    {
        using (var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read | FileShare.Delete))
        {
            Check(stream.Length > 0 && stream.Length <= MaxBytes);
            var bytes = new byte[(int)stream.Length];
            for (int offset = 0; offset < bytes.Length;)
            {
                int n = stream.Read(bytes, offset, bytes.Length - offset);
                if (n == 0) throw new EndOfStreamException();
                offset += n;
            }
            return Decode(bytes);
        }
    }

    internal Document Read()
    {
        CheckFolder(folder);
        if (Regular(file, false)) return ReadFile(file);
        return new Document {
            revision = Missing, mode = "modern", order = (string[])BuiltIn.Clone(),
            hidden = new string[0], groups = new Group[0], catalog = entries
        };
    }

    internal Document Import(string path)
    {
        CheckPickerFile(path);
        if (!Regular(path, false)) throw new IOException("File unavailable. Refresh and try again.");
        var draft = ReadFile(path);
        draft.revision = Read().revision;
        return draft;
    }

    // Only the active layout may be replaced. Exports must use a fresh name.
    static void Write(string path, byte[] bytes, bool replace)
    {
        var temp = Path.Combine(Path.GetDirectoryName(path), Guid.NewGuid().ToString("N") + ".tmp");
        bool created = false;
        try
        {
            using (var stream = new FileStream(temp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                created = true;
                stream.Write(bytes, 0, bytes.Length);
                stream.Flush(true);
            }
            if (replace)
            {
                if (!Regular(path, false)) throw new IOException(Changed);
                File.Replace(temp, path, null);
            }
            else File.Move(temp, path);
            created = false;
        }
        finally { if (created) File.Delete(temp); }
    }

    internal void Export(string path, string json)
    {
        CheckPickerFile(path);
        if (String.Equals(Path.GetFullPath(path), file, StringComparison.OrdinalIgnoreCase) || Regular(path, false))
            throw new IOException("This file exists. Choose another name.");
        Write(path, Encode(Draft(json)), false);
    }

    FileStream LockFile()
    {
        CheckFolder(folder);
        var path = Path.Combine(folder, "layout.lock");
        Regular(path, false);
        try { return new FileStream(path, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None); }
        catch (IOException) { throw new IOException("Manager is busy. Please retry."); }
    }

    internal Document Save(string json)
    {
        var draft = Draft(json);
        var bytes = Encode(draft);
        using (LockFile())
        {
            // Check the actual bytes under the same lock used by F11. An
            // unreadable layout is an error, never a request to reset it.
            var current = Read();
            if (current.revision != draft.revision) throw new IOException(Changed);
            Write(file, bytes, current.revision != Missing);
        }
        draft.revision = Revision(bytes);
        draft.catalog = entries;
        return draft;
    }
}

internal sealed partial class MangoManager
{
    void LayoutMessage(string action, Dictionary<string, object> payload)
    {
        try
        {
            MangoLayoutStore layouts;
            using (var catalog = typeof(MangoManager).Assembly.GetManifestResourceStream("layout.tsv"))
                layouts = new MangoLayoutStore(data, catalog);
            object language;
            if (payload.TryGetValue("lang", out language))
                using (var labels = typeof(MangoManager).Assembly.GetManifestResourceStream("layout-labels.tsv"))
                    layouts.Localize(labels, language as string);
            if (action == "smartCatalog")
            {
                Send(new { type = "smartCatalog", session = generation, language, rows = layouts.Read().catalog });
                return;
            }
            if (action == "layoutRead")
            {
                Send(new { layoutAction = "read", layout = layouts.Read() });
                return;
            }
            object value;
            string draft = payload.TryGetValue("json", out value) ? value as string : null;
            if (action == "layoutSave")
            {
                Send(new { layoutAction = "save", layout = layouts.Save(draft) });
                return;
            }
            if (inGame || (action != "layoutImport" && action != "layoutExport"))
            {
                Send(new { layoutError = "Unavailable" });
                return;
            }
            var text = Picker(payload);
            if (action == "layoutImport")
            {
                using (var pick = new OpenFileDialog {
                    Title = text.Import, Filter = text.Filter, RestoreDirectory = true,
                    CheckFileExists = true, Multiselect = false, DereferenceLinks = false
                })
                {
                    if (pick.ShowDialog(this) != DialogResult.OK) { Send(new { layoutError = "cancel" }); return; }
                    Send(new { layoutAction = "import", layout = layouts.Import(pick.FileName) });
                }
                return;
            }
            using (var pick = new SaveFileDialog {
                Title = text.Share, Filter = text.Filter, RestoreDirectory = true,
                DefaultExt = "mango", AddExtension = true, FileName = "Mango Menu Layout.mango",
                CheckPathExists = true, CreatePrompt = false, OverwritePrompt = false, DereferenceLinks = false
            })
            {
                if (pick.ShowDialog(this) != DialogResult.OK) { Send(new { layoutError = "cancel" }); return; }
                layouts.Export(pick.FileName, draft);
                Send(new { layoutAction = "export" });
            }
        }
        catch (Exception error) { Send(new { layoutError = error.Message }); }
    }
}
