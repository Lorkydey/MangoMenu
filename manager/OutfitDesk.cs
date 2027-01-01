using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

// Pure desktop authoring. A look is a complete outfit, not a patch over
// whatever the recipient happens to be wearing. Never read or edit their slots.
internal static class OutfitDesk
{
    // src/game.cpp: model keys (not the persistent story character hashes).
    const string Jason = "0xFBF1DAE41545B75D", Lucia = "0x6B13B6B43F959856";
    static readonly string[] Groups = {
        "Tops", "Bottoms", "Shoes", "Jackets", "Hats", "Masks", "Glasses",
        "Headphones", "Necklaces", "Watches", "Bracelets", "Rings",
        "Hairstyles", "Hair Color", "Facial Hair", "Facial Hair Color", "Eyebrows",
        "Makeup", "Nails", "Tattoos", "Piercings", "Grills", "Chest Hair"
    };

    sealed class Garment
    {
        internal string Id, Who, Group, Subgroup, Parts, Name, French;
        internal string[] Pieces;
    }
    static readonly Encoding Utf8 = new UTF8Encoding(false, true);
    static readonly List<string[]> PresetRows = new List<string[]>();
    static readonly Dictionary<string,Garment> Table = ReadTable();

    // Classify once from the bundled English design, before localized names
    // are applied. A print or color in parentheses must never change its type.
    static string Subgroup(string group, string title)
    {
        int suffix=title.IndexOf(" (",StringComparison.Ordinal);
        string name=(suffix<0 ? title : title.Substring(0,suffix)).ToLowerInvariant();
        switch(group)
        {
            case "Tops":
                if(name.EndsWith("t-shirt"))return "T-shirts";
                if(name.EndsWith("tank")||name.EndsWith("cami"))return "Tank tops";
                if(name.EndsWith("hoodie"))return "Hoodies";
                if(name.EndsWith("sweatshirt"))return "Sweatshirts";
                if(name.EndsWith("sweater")||name.EndsWith("crew neck"))return "Sweaters & crew necks";
                if(name.EndsWith("crop top"))return "Crop tops";
                if(name.EndsWith("polo shirt"))return "Polo shirts";
                if(Regex.IsMatch(name,@"(hawaiian|cuban|resort|beach) shirt$"))return "Resort shirts";
                if(name.EndsWith("jersey")||name.EndsWith("baseball shirt"))return "Jerseys";
                if(name.EndsWith("shirt")||name.EndsWith("blouse"))return "Shirts & blouses";
                if(Regex.IsMatch(name,@"(corset|bustier|bra top|bralette)$"))return "Corsets & bras";
                return "Other tops";
            case "Jackets":
                if(name.EndsWith("blazer")||name.EndsWith("suit jacket"))return "Suit jackets & blazers";
                if(name.Contains("bomber"))return "Bombers";
                if(name.Contains("trucker")||name.Contains("denim"))return "Denim & trucker jackets";
                if(Regex.IsMatch(name,@"(biker|racer|riders|racing) "))return "Biker & racing jackets";
                if(name.Contains("windbreaker"))return "Windbreakers";
                if(Regex.IsMatch(name,@"(track|baseball|varsity|swingers|pounders|disruptors|flamingos|manatees) jacket$"))return "Sports jackets";
                if(name.EndsWith("cardigan")||name.EndsWith("gilet"))return "Cardigans & vests";
                return "Other jackets";
            case "Bottoms":
                if(name.EndsWith("jeans"))return "Jeans";
                if(name.EndsWith("cargos"))return "Cargo pants";
                if(Regex.IsMatch(name,@"(swim|beach|board) shorts$"))return "Swim shorts";
                if(name.EndsWith("shorts")||name.EndsWith("cutoffs")||name.EndsWith("hot pants"))return "Shorts";
                if(name.EndsWith("leggings"))return "Leggings";
                if(name.EndsWith("skirt")||name.EndsWith("sarong"))return "Skirts & sarongs";
                if(Regex.IsMatch(name,@"(joggers|sweatpants|track pants)$"))return "Joggers & track pants";
                return "Trousers & chinos";
            case "Shoes":
                if(name.EndsWith("boots")||name.EndsWith("ugglies"))return "Boots";
                if(name.EndsWith("sandals"))return "Sandals";
                if(name.EndsWith("slides")||name.EndsWith("flip flops"))return "Slides & flip-flops";
                if(name.EndsWith("stilettos")||name.EndsWith("court shoes"))return "Heels";
                if(Regex.IsMatch(name,@"(brogues|loafers|monk strap shoes)$"))return "Dress shoes";
                if(Regex.IsMatch(name,@"(slip-ons|espadrilles|flats)$"))return "Flats & slip-ons";
                if(name.EndsWith("high tops")||name.Contains("rook 1 high")||name.Contains("rook 5 high"))return "High-tops";
                if(name.EndsWith("low tops")||name.Contains("rise low")||name.Contains("low top "))return "Low-tops";
                if(Regex.IsMatch(name,@"(trainers|runners|running shoes|running sneakers|athletic shoes|tennis shoes)$"))return "Trainers";
                return "Sneakers";
            case "Hats":
                if(name.EndsWith("cap"))return "Caps";
                if(name.EndsWith("beanie"))return "Beanies";
                if(name.EndsWith("visor"))return "Visors";
                if(name.EndsWith("headscarf"))return "Headscarves";
                if(name.EndsWith("bucket hat"))return "Bucket hats";
                return "Brimmed hats";
            case "Masks":
                if(name.EndsWith("bandana"))return "Bandanas";
                if(name.EndsWith("gaiter"))return "Neck gaiters";
                if(name.EndsWith("ski mask"))return "Ski masks";
                return "Face masks";
            case "Glasses":
                if(name.EndsWith("aviators")||name.EndsWith("navigators"))return "Aviators";
                if(Regex.IsMatch(name,@"(cat eye|butterfly) "))return "Cat-eye & butterfly";
                if(Regex.IsMatch(name,@"(round|oval) "))return "Round & oval";
                if(Regex.IsMatch(name,@"(square|rectangle|octagonal) "))return "Angular frames";
                if(Regex.IsMatch(name,@"(sport|wrap|hunting|fishing|shooting)"))return "Sports eyewear";
                return "Other shades";
            case "Headphones":
                return name.EndsWith("earbuds")?"Earbuds":"Over-ear headphones";
            case "Necklaces":
                if(name.EndsWith("choker"))return "Chokers";
                if(name.Contains("chain"))return "Chains";
                return "Pendants & necklaces";
            case "Watches":
                if(name.EndsWith("digital watch"))return "Digital watches";
                if(name.EndsWith("chronograph watch"))return "Chronographs";
                if(name.EndsWith("analog watch"))return "Analog watches";
                return "Bangles & bracelets";
            case "Bracelets":
                if(name.EndsWith("set"))return "Bracelet sets";
                if(name.EndsWith("wristband"))return "Wristbands";
                if(name.Contains("link bracelet"))return "Link bracelets";
                return "Other bracelets";
            case "Hairstyles":
                if(Regex.IsMatch(name,@"\b(long|waist length|shoulder length)\b"))return "Long";
                if(Regex.IsMatch(name,@"\b(short|cropped)\b"))return "Short cuts";
                if(name.Contains("buzz cut")||name=="induction cut")return "Buzz cuts";
                if(name.Contains("hawk"))return "Mohawks & faux hawks";
                if(Regex.IsMatch(name,@"(cornrows|braid)"))return "Braids & cornrows";
                if(Regex.IsMatch(name,@"(bun|knot|updo|ponytail|hair tie)"))return "Tied up";
                if(Regex.IsMatch(name,@"(mullet|skullet)"))return "Mullets";
                if(Regex.IsMatch(name,@"(fade|crew cut|pixie|caesar|quiff|spik|flat top|crop)"))return "Short cuts";
                if(Regex.IsMatch(name,@"(wave|wavy|curl)"))return "Waves & curls";
                return "Other styles";
            case "Hair Color":case "Facial Hair Color":
                if(Regex.IsMatch(name,@"(ombré|balayage|highlights|variegated)"))return "Blends & highlights";
                if(Regex.IsMatch(name,@"(blue|orange|pink|lilac|green|magenta|rose|red)"))return "Vivid colors";
                if(name.Contains("blonde")||name.Contains("platinum"))return "Blondes";
                if(name.Contains("black"))return "Black shades";
                return "Browns & ash";
            case "Facial Hair":
                if(Regex.IsMatch(name,@"^(heavy|light|medium|untrimmed) growth$|stubble|shadow"))return "Stubble";
                if(Regex.IsMatch(name,@"(goatee|knocker|royale|van dyke)"))return "Goatees";
                if(Regex.IsMatch(name,@"(mustache|horseshoe|chevron)"))return "Mustaches";
                return "Beards & sideburns";
            case "Makeup":
                if(Regex.IsMatch(name,@"(eye|smok)"))return "Eyes & smoky looks";
                if(Regex.IsMatch(name,@"(neutral|everyday|fresh|natural|nude|subtle|freckles)"))return "Natural looks";
                if(Regex.IsMatch(name,@"(glam|shimmer|glow|gloss|diamond|highlights|metallic)"))return "Glam & shimmer";
                return "Other makeup";
            case "Nails":
                if(title.EndsWith(" (Long)"))return "Long nails";
                if(title.EndsWith(" (Short)"))return "Short nails";
                return "Other nails";
            case "Tattoos":
                if(title.EndsWith(" (Outline)"))return "Outlines";
                if(title.EndsWith(" (Shaded)"))return "Shaded tattoos";
                if(title.EndsWith(" (Colored)"))return "Color tattoos";
                if(name.Contains("patchwork"))return "Patchwork";
                if(Regex.IsMatch(name,@"(skull|death|reaper|devil|demon|hell|crossbones)"))return "Skulls & death";
                if(Regex.IsMatch(name,@"\b(rose|roses|flower|flowers|floral|lotus|palm|tree|leaves|chrysanthemum|blossoms)\b"))return "Flowers & plants";
                if(Regex.IsMatch(name,@"\b(butterfly|snake|dragon|spider|tiger|scorpion|eagle|fish|dog|cobra|panther|shark|swallow|crane|wolf|koi|gorilla|peacock|alligator|bulldog|dolphin|gator|hammerhead|raven|parrot|deer|lion|dragonfly)\b"))return "Animals";
                return "Other tattoos";
            case "Piercings":
                if(name.Contains("septum")||name.Contains("nose"))return "Nose";
                if(Regex.IsMatch(name,@"(brow|beauty mark|medusa)"))return "Face & brow";
                if(name.Contains("hoop"))return "Hoops";
                return "Other ear piercings";
            default:
                // Single-purpose categories (rings, eyebrows, grills, chest hair).
                return group;
        }
    }

    static Dictionary<string,Garment> ReadTable()
    {
        var result = new Dictionary<string,Garment>(StringComparer.Ordinal);
        using (var stream = typeof(OutfitDesk).Assembly.GetManifestResourceStream("mango-outfits.txt"))
        {
            if (stream == null) throw new InvalidDataException("Missing Mango outfit catalog.");
            using (var reader = new StreamReader(stream, Utf8))
            {
                string line;
                while ((line = reader.ReadLine()) != null)
                {
                    string[] parts = line.Split('\t');
                    if (parts[0] == "L" && parts.Length == 12)
                    {
                        PresetRows.Add(parts);
                        continue;
                    }
                    if ((parts.Length != 6 && parts.Length != 7) ||
                        (parts[1] != "1" && parts[1] != "2" && parts[1] != "0") ||
                        (parts.Length == 7 && !Regex.IsMatch(parts[6], @"\A[A-F0-9]{8}(,[A-F0-9]{8}){0,4}\z")) ||
                        !Groups.Contains(parts[2]) || !Regex.IsMatch(parts[0], @"\A[A-F0-9]{8}\z"))
                        throw new InvalidDataException("Invalid outfit table.");
                    result.Add(parts[0], new Garment {
                        Id = parts[0], Who = parts[1] == "1" ? "Jason" : parts[1] == "2" ? "Lucia" : "Both", Group = parts[2],
                        Subgroup = Subgroup(parts[2],parts[4]),
                        Pieces = parts.Length == 7 ? parts[6].Split(',') : new[] { parts[0] },
                        Parts = parts[3], Name = parts[4], French = parts[5].Length > 0 ? parts[5] : parts[4]
                    });
                }
            }
        }
        return result;
    }

    // Read the labels installed alongside the selected copy of Mango, if
    // available. A translation may rename a garment but cannot add an ID.
    static Dictionary<string,string> Labels(string dataDir, string language)
    {
        var result = new Dictionary<string,string>(StringComparer.Ordinal);
        if (String.IsNullOrEmpty(dataDir) || !Regex.IsMatch(dataDir, @"\A[A-Za-z]:[\\/]") ||
            dataDir.IndexOf(':', 2) >= 0) return result;
        const string prefix = "name.wardrobe_item.0X";
        const FileAttributes unsupported = FileAttributes.ReparsePoint | FileAttributes.Offline | FileAttributes.Device;
        try
        {
            var file = new FileInfo(Path.Combine(dataDir,"locales",language+".ini"));
            for (var dir = file.Directory; dir != null; dir = dir.Parent)
                if (!dir.Exists || (dir.Attributes & unsupported) != 0) return result;
            if (!file.Exists || (file.Attributes & unsupported) != 0) return result;
            using (var stream = new FileStream(file.FullName, FileMode.Open, FileAccess.Read, FileShare.Read | FileShare.Delete))
            using (var reader = new StreamReader(stream, Utf8))
            {
                if (stream.Length > 4 * 1024 * 1024) return result;
                string line;
                while ((line = reader.ReadLine()) != null)
                {
                    if (!line.StartsWith(prefix,StringComparison.Ordinal) || line.Length <= prefix.Length + 9 ||
                        line[prefix.Length + 8] != '=') continue;
                    string id = line.Substring(prefix.Length, 8);
                    if (!Table.ContainsKey(id)) continue;
                    string name = line.Substring(prefix.Length + 9).Trim();
                    if (name.Length > 0 && name.Length <= 160 && !name.Any(char.IsControl)) result[id] = name;
                }
            }
        }
        catch (IOException) { result.Clear(); }
        catch (UnauthorizedAccessException) { result.Clear(); }
        catch (ArgumentException) { result.Clear(); }
        catch (NotSupportedException) { result.Clear(); }
        return result;
    }

    // A selector only. Confirming a model or restoring it is an overlay
    // request, never part of a shared outfit or a save file.
    static readonly Lazy<string[][]> StoryRows=new Lazy<string[][]>(ReadModels);
    static string[][] ReadModels()
    {
        var rows=new List<string[]>();
        var seen=new HashSet<string>(StringComparer.Ordinal);
        using(var stream=typeof(OutfitDesk).Assembly.GetManifestResourceStream("story-models.tsv"))
        using(var reader=new StreamReader(stream,Utf8)){
            string line;
            while((line=reader.ReadLine())!=null){
                if(line.StartsWith("#",StringComparison.Ordinal))continue;
                var row=line.Split('\t');
                int count;
                if(row.Length!=4||!Regex.IsMatch(row[0],@"\A[a-z0-9_]{1,96}\z")||!seen.Add(row[0])||
                    (row[1]!="0"&&row[1]!="1")||!Regex.IsMatch(row[2],@"\A[0-6]\z")||
                    !Int32.TryParse(row[3],out count)||count<1||count>128)
                    throw new InvalidDataException("Invalid model catalogue.");
                rows.Add(row);
            }
        }
        return rows.ToArray();
    }
    internal static string[][] StoryModels { get { return StoryRows.Value; } }
    internal static bool ValidModel(string command,bool lucia)
    {
        if(String.IsNullOrEmpty(command)||command.Length>110)return false;
        string lead=lucia?"1":"0";
        if(command==lead+" R")return true;
        var parts=command.Split(' ');
        int index;
        return parts.Length==4&&parts[0]==lead&&parts[1]=="M"&&
            Int32.TryParse(parts[3],out index)&&index>=0&&parts[3]==index.ToString(System.Globalization.CultureInfo.InvariantCulture)&&
            StoryModels.Any(row=>row[0]==parts[2]&&row[1]==lead&&index<Int32.Parse(row[3],System.Globalization.CultureInfo.InvariantCulture));
    }

    public static object Catalog(string dataDir)
    {
        var en = Labels(dataDir, "en-US");
        var fr = Labels(dataDir, "fr-FR");
        var locales=new[]{"de-DE","es-MX","pt-BR","ru-RU","tr-TR","zh-CN"}.ToDictionary(x=>x.Substring(0,2),x=>Labels(dataDir,x));
        var items = Table.Values.OrderBy(g => Array.IndexOf(Groups, g.Group))
            .ThenBy(g => g.Name, StringComparer.OrdinalIgnoreCase).ThenBy(g => g.Id, StringComparer.Ordinal)
            .Select(g => new {
                id = g.Id, group = g.Group, subgroup = g.Subgroup, who = g.Who,
                name = en.ContainsKey(g.Id) ? en[g.Id] : g.Name,
                fr = fr.ContainsKey(g.Id) ? fr[g.Id] : g.French,
                labels = locales.Where(x=>x.Value.ContainsKey(g.Id)).ToDictionary(x=>x.Key,x=>x.Value[g.Id])
            }).ToArray();
        var presets = PresetRows.Select(row => new {
            id = row[3], name = row[4], fr = row[5],
            labels = row.Skip(6).ToDictionary(x => x.Substring(0,2), x => x.Substring(3)),
            jason = row[1].Split(','), lucia = row[2].Split(',')
        }).ToArray();
        // The desktop bundle adds a black Army Cap, shades and Takio watch
        // to the game's four-piece Robbery outfit.
        var robbery = presets.Single(p => p.id == "robbery");
        return new { items, presets,
            jason = Bundle(robbery.jason, "2900AE77", "614A7A58", "CBC90BF8"),
            lucia = Bundle(robbery.lucia, "E1CD9FB3", "AA4393DC", "CF773D5A")
        };
    }

    static string[] Bundle(string[] outfit, params string[] extras)
    {
        return outfit.Concat(extras).OrderBy(id => Array.IndexOf(Groups, Table[id].Group)).ToArray();
    }

    static string Label(string value)
    {
        if (value == null || value.Length > 80 || value.Any(char.IsControl) || value.Contains("|"))
            throw new InvalidDataException("Invalid outfit name or author.");
        value = value.Trim();
        if (value.Length == 0 || value[0] == '#' || value[0] == ';' || Utf8.GetByteCount(value) > 80)
            throw new InvalidDataException("Enter a name and a creator up to 80 bytes each.");
        return value;
    }

    public static string Pack(string dataDir, string who, string[] ids, string title, string author)
    {
        if (who != "Jason" && who != "Lucia") throw new InvalidDataException("Choose Jason or Lucia.");
        if (ids == null || ids.Length > Groups.Length) throw new InvalidDataException("Invalid outfit size.");
        var selected = new Dictionary<string,Garment>(StringComparer.Ordinal);
        var slots = new HashSet<string>(StringComparer.Ordinal);
        foreach (var id in ids)
        {
            Garment item;
            if (id == null || !Table.TryGetValue(id, out item) || (item.Who != who && item.Who != "Both"))
                throw new InvalidDataException("This clothing item is unavailable for " + who + ".");
            if (selected.ContainsKey(item.Group) || !slots.Add(item.Parts))
                throw new InvalidDataException("Choose one item per clothing slot.");
            selected.Add(item.Group, item);
        }
        // dressPedIn removes unlisted clothing before the new pieces stream in.
        // Prevent empty or accessory-only looks from stripping the character.
        if (!Groups.Take(3).All(selected.ContainsKey))
            throw new InvalidDataException("Choose a top, bottoms and shoes.");
        // wardrobe.cpp capture()/keyFor(): key.hi == 0 requests the correct
        // default-pack key for the receiving model at wear time. Never emit an
        // incomplete exact snapshot, which would remove unrelated body details.
        var keys = Groups.Where(selected.ContainsKey).SelectMany(g => selected[g].Pieces)
            .Distinct(StringComparer.Ordinal).Select(id => "00000000" + id + ":00000000");
        string model = who == "Jason" ? Jason : Lucia;
        return MangoStore.ValidatePack("format=MANGO1\ntype=look\ntitle=" + Label(title) +
            "\nauthor=" + Label(String.IsNullOrWhiteSpace(author) ? "Local" : author) +
            "\ndescription=" + who + " · " + selected.Count + " pieces\nlook=" +
            model + "|" + string.Join(",", keys) + "\n");
    }
}
