using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Web.Script.Serialization;

internal static class OutfitDeskTest
{
    static int checks;
    static void Check(bool result, string failure)
    {
        if (!result) throw new Exception(failure);
        ++checks;
    }

    static void Reject(Action action)
    {
        try { action(); }
        catch (InvalidDataException) { ++checks; return; }
        throw new Exception("Invalid outfit accepted.");
    }

    static object Field(object obj, string name)
    {
        return obj.GetType().GetProperty(name).GetValue(obj, null);
    }

    static void Run(string root)
    {
        Check(OutfitDesk.StoryModels.Length==2164,"Missing story models");
        Check(OutfitDesk.ValidModel("0 M cs_cal 44",false)&&OutfitDesk.ValidModel("1 M cs_ali 2",true),"Valid model rejected");
        Check(!OutfitDesk.ValidModel("0 M cs_cal 45",false)&&!OutfitDesk.ValidModel("1 M cs_cal 0",true),"Incompatible model accepted");
        Check(!OutfitDesk.ValidModel("0 M cs_cal 0",true)&&!OutfitDesk.ValidModel("1 R",false),"Wrong actor");
        Check(OutfitDesk.ValidModel("0 R",false)&&!OutfitDesk.ValidModel("1 M foo 0",true),"Restore or whitelist error");
        var catalog = OutfitDesk.Catalog(root);
        var rows = ((object[])Field(catalog, "items")).ToDictionary(x => (string)Field(x,"id"));
        Check(rows.Count >= 5100 && rows.Values.Select(x => (string)Field(x, "group")).Distinct().Count() == 23, "Catalog incomplete");
        Check(!rows.ContainsKey("28B9713F") && !rows.ContainsKey("F31883A7"), "Body listed");
        Check(rows.Values.All(x => new[]{"Jason","Lucia","Both"}.Contains((string)Field(x,"who"))), "Unknown gender");
        Check(rows.Values.All(x => ((string)Field(x,"name")).Length > 0 && ((string)Field(x,"fr")).Length > 0), "Missing labels");
        Check(new JavaScriptSerializer().Serialize(catalog).Length < 1000000, "Catalog too big");
        Check(rows.Values.All(x=>!String.IsNullOrWhiteSpace((string)Field(x,"subgroup"))), "Missing subgroup");
        // Verify real designs, including overlaps such as sweatshirts versus
        // shirts, cargo shorts versus pants, and knee-high boots versus sneakers.
        var types = new Dictionary<string,string> {
            {"5A25A67E","T-shirts"},{"EE8FED89","T-shirts"},{"EDB94A31","Tank tops"},
            {"AB96D66C","Hoodies"},{"5842303F","Sweatshirts"},{"7B3A04FB","Resort shirts"},
            {"2B7F90FF","Crop tops"},{"918AF9F1","Cargo pants"},{"EE324574","Shorts"},
            {"07393E68","Shorts"},{"0D7BED20","Swim shorts"},{"99A87415","Skirts & sarongs"},
            {"0C6BC76F","Bombers"},{"03191311","Denim & trucker jackets"},{"9519B992","Suit jackets & blazers"},
            {"402A97EB","High-tops"},{"644087CE","Boots"},{"43ACF15D","Low-tops"},
            {"900E2E44","Heels"},{"FC570C94","Caps"},{"2C1CFB01","Bucket hats"},
            {"44F79A15","Ski masks"},{"C0A1D3CE","Angular frames"},{"2B6BA4B2","Earbuds"},
            {"2C072DCD","Chokers"},{"FD0BEE7D","Digital watches"},{"3DAB9182","Bracelet sets"},
            {"FBE074E4","Waves & curls"},{"FF092F84","Braids & cornrows"},{"1F0805BF","Blondes"},
            {"8806044F","Stubble"},{"D7286217","Glam & shimmer"},{"11CF6789","Long nails"},
            {"6C4B9D76","Short nails"},{"FE99D855","Outlines"},{"E5713183","Patchwork"},{"B31EF9E1","Nose"}
        };
        foreach(var type in types)
            Check((string)Field(rows[type.Key],"subgroup")==type.Value,"Unexpected subgroup for "+type.Key);
        foreach(var group in new[]{"Tops","Jackets","Bottoms","Shoes","Hats","Hairstyles","Tattoos"})
            Check(rows.Values.Where(x=>(string)Field(x,"group")==group).Select(x=>Field(x,"subgroup")).Distinct().Count()>=6,
                "Missing filters for "+group);
        var jason = (string[])Field(catalog, "jason");
        var lucia = (string[])Field(catalog, "lucia");
        Check((string)Field(rows["1F0805BF"], "who") == "Both", "Missing shared salon colors");
        foreach (var who in new[]{"Jason","Lucia"})
        {
            var baseLook = (who == "Jason" ? jason : lucia).Take(3);
            foreach (var option in rows.Values.Where(x => new[]{who,"Both"}.Contains((string)Field(x,"who")) &&
                Array.IndexOf(new[]{"Tops","Bottoms","Shoes"}, (string)Field(x,"group")) < 0))
            {
                string text = OutfitDesk.Pack(root,who,baseLook.Concat(new[]{(string)Field(option,"id")}).ToArray(),"Studio","Demo");
                Check(text == MangoStore.ValidatePack(text), "Invalid component export");
            }
        }
        var face = OutfitDesk.Pack(root, "Lucia", lucia.Concat(new[]{"FBE074E4","D7286217","11CF6789","2B393269","1F0805BF"}).ToArray(), "Studio", "Tester");
        Check(!face.Contains("D7286217") && new[]{"A250BA49","17401627","0EE54B75","BB0A7FD4","11CF6789","2B393269","1F0805BF"}
            .All(id=>face.Contains("00000000"+id+":00000000")), "Missing makeup components");
        var beard = OutfitDesk.Pack(root, "Jason", jason.Concat(new[]{"B54C9127","24CDC4D4","1F0805BF"}).ToArray(), "Studio", "Tester");
        Check(!beard.Contains("24CDC4D4") && new[]{"5BB615AC","6F454FAF","77C1F232"}.All(id=>beard.Contains("00000000"+id+":00000000")), "Missing beard components");
        Reject(()=> OutfitDesk.Pack(root, "Jason", jason.Concat(new[]{"D7286217"}).ToArray(),"Wrong body","Tester"));
        Reject(()=> OutfitDesk.Pack(root, "Lucia", lucia.Concat(new[]{"24CDC4D4"}).ToArray(),"Wrong body","Tester"));
        Reject(()=> OutfitDesk.Pack(root, "Jason", jason.Concat(new[]{"B54C9127","FBBF3287"}).ToArray(),"Two haircuts","Tester"));
        var presets = (object[])Field(catalog, "presets");
        Check(presets.Select(x => (string)Field(x, "name")).SequenceEqual(new[] {
            "Robbery", "Suit", "Vacation", "Night Ride", "Track Day", "Ocean Drive", "After Hours"
        }), "Missing or out-of-order wardrobe presets");
        Check((string)Field(presets[3],"fr") == "Virée nocturne" &&
            ((Dictionary<string,string>)Field(presets[0],"labels"))["zh"] == "抢劫", "Offline translations missing");
        foreach (var preset in presets)
        {
            var name = (string)Field(preset,"name");
            Check((string)Field(preset,"id") == name.ToLowerInvariant().Replace(' ', '-') &&
                ((Dictionary<string,string>)Field(preset,"labels")).Count == 6, "Invalid preset metadata");
            foreach (var who in new[] {"Jason","Lucia"})
            {
                var ids = (string[])Field(preset, who.ToLowerInvariant());
                Check(ids.Length == 4 && ids.All(id => (string)Field(rows[id],"who") == who), "Wrong preset items");
                if (name == "Robbery")
                    Check(ids.All((who == "Jason" ? jason : lucia).Contains), "Robbery bundle diverged from preset");
                var raw = OutfitDesk.Pack(root,who,ids,name,"Test");
                var preview = MangoStore.PreviewText(raw);
                Check((string)Field(preview,"character") == who && (int)Field(preview,"count") == 4 &&
                    ids.All(id => raw.Contains("00000000"+id+":00000000")), "Incomplete export of "+who+" "+name);
                Reject(() => OutfitDesk.Pack(root, who == "Jason" ? "Lucia" : "Jason", ids, name, "Test"));
            }
        }
        foreach (var who in new[] {"Jason","Lucia"})
        {
            var template = who == "Jason" ? jason : lucia;
            string model = who == "Jason" ? "0xFBF1DAE41545B75D" : "0x6B13B6B43F959856";
            Check(template.Length == 7 && template.All(id=> (string)Field(rows[id],"who")==who &&
                ((string)Field(rows[id],"name")).EndsWith("(Black)")), "Wrong Robbery clothing");
            string raw = OutfitDesk.Pack(root,who, template, "Évasion", "Tester");
            Check(raw == MangoStore.ValidatePack(raw), "Malformed outfit data");
            Check(raw == OutfitDesk.Pack(root,who, template.Reverse().ToArray(), "Évasion","Tester"), "Unstable slot order");
            Check(raw.Contains("look="+model+"|"+string.Join(",",template.Select(id=>"00000000"+id+":00000000"))+"\n"), "Unresolved model or invalid keys");
            Check(!raw.Contains(root) && !raw.Contains("original") && !raw.Contains("wear:"), "Private information leaked");
            var row = MangoStore.PreviewText(raw);
            Check((string)Field(row,"character")==who && (int)Field(row,"count")==7, "Workshop did not recognize the preset");
            Check(((string[])Field(row,"items")).Length==7, "Pieces unresolved");
            var simple = OutfitDesk.Pack(root,who,template.Take(3).ToArray(),"Minimal","");
            Check(simple.Contains("author=Local\n") && (int)Field(MangoStore.PreviewText(simple),"count")==3, "Basic outfit rejected");
            Reject(()=> OutfitDesk.Pack(root,who,template.Skip(1).ToArray(),"Partial","Test"));
            Reject(()=> OutfitDesk.Pack(root,who,template.Where(x=>x!=template[1]).ToArray(),"Partial","Test"));
            Reject(()=> OutfitDesk.Pack(root,who,template.Where(x=>x!=template[2]).ToArray(),"Partial","Test"));
        }
        Reject(()=> OutfitDesk.Pack(root,"Lucia",jason,"Mixed","Someone"));
        Reject(()=> OutfitDesk.Pack(root,"Jason",lucia,"Mixed","Someone"));
        Reject(()=> OutfitDesk.Pack(root,"Jason",jason.Concat(new[]{"FEE3C0AC"}).ToArray(),"Two tops","Someone"));
        Reject(()=> OutfitDesk.Pack(root,"Jason",jason.Concat(new[]{"28B9713F"}).ToArray(),"Body","Someone"));
        Reject(()=> OutfitDesk.Pack(root,"Jason",jason.Concat(new[]{"DEADBEEF"}).ToArray(),"Unknown","Someone"));
        Reject(()=> OutfitDesk.Pack(root,"Jason",jason,"Title\nissue=5","Someone"));
        Reject(()=> OutfitDesk.Pack(root,"Jason",jason,"Title","A\nvotes=0"));
        Reject(()=> OutfitDesk.Pack(root,"Jason",jason,new string('é',41),"Someone"));
        Reject(()=> OutfitDesk.Pack(root,"Jason",null,"Missing","Someone"));
        Reject(()=> OutfitDesk.Pack(root,"Other",jason,"Wrong character","Someone"));
        Check(!Directory.Exists(root), "Unexpected file changes");
        var locales = Path.Combine(root,"locales");
        Directory.CreateDirectory(locales);
        string en = Path.Combine(locales, "en-US.ini"), fr = Path.Combine(locales,"fr-FR.ini");
        try
        {
            File.WriteAllText(en,"name.wardrobe_item.0XAB96D66C=Game hoodie\nname.wardrobe_item.0XDEADBEEF=Spoofed\n");
            File.WriteAllText(fr,"name.wardrobe_item.0XAB96D66C=Pull en jeu\n");
            var live = ((object[])Field(OutfitDesk.Catalog(root),"items")).ToDictionary(x => (string)Field(x,"id"));
            Check((string)Field(live["AB96D66C"],"name")=="Game hoodie" && (string)Field(live["AB96D66C"],"fr")=="Pull en jeu", "Local labels ignored");
            Check(!live.ContainsKey("DEADBEEF") && rows.Count==live.Count,"Translation injected new items");
            Check((string)Field(live["AB96D66C"],"subgroup")=="Hoodies","Translated names changed the filter");
            Check(OutfitDesk.Pack(root,"Jason",jason,"Same","Demo")==OutfitDesk.Pack("","Jason",jason,"Same","Demo"), "Labels leaked");
        }
        finally
        {
            File.Delete(en); File.Delete(fr);
            Directory.Delete(locales); Directory.Delete(root);
        }
    }

    public static void Main()
    {
        Run(Path.Combine(Path.GetTempPath(),"MangoDesk-"+Guid.NewGuid().ToString("N")));
        Console.WriteLine("PASS outfit editor: {0}", checks);
    }
}
