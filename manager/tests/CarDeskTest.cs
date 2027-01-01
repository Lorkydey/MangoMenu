// Run from the project root (or pass the directory containing the three catalogs).
using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Web.Script.Serialization;

internal static class CarDeskTest
{
    public sealed class Variant
    {
        public string key { get; set; }
        public string name { get; set; }
    }

    public sealed class Model
    {
        public string id { get; set; }
        public string[][] mods { get; set; }
        public Variant[] variants { get; set; }
        public int[] tintLevels { get; set; }
    }

    public sealed class Table
    {
        public Model[] items { get; set; }
    }

    static int checks;
    static void Check(bool test, string reason)
    {
        if (!test) throw new Exception(reason);
        ++checks;
    }

    static void Reject(Action action)
    {
        try { action(); }
        catch (InvalidDataException) { ++checks; return; }
        throw new Exception("Invalid vehicle export succeeded.");
    }

    static string Catalog(string dir)
    {
        return new JavaScriptSerializer().Serialize(CarDesk.Catalog(dir));
    }

    static void Fixtures(string temp)
    {
        Check(Catalog(temp) == "{\"items\":[],\"robbery\":\"\"}", "Empty catalog");
        string vehicles = Path.Combine(temp, "vehicles.txt"), parts = Path.Combine(temp, "vehicle_parts.txt");
        string models = Path.Combine(temp, "vehicle_model_parts.txt");
        const string model = "Super|tempesta||title=Tempesta\n";
        const string variant = "Super|tempesta|0xC5DFEB180225A12A|name=Tempesta (Black);presets=0x691E2C3B\n";
        const string kit = "K|tempesta|BADBDC96||691E2C3B\n";
        const string glass = "S|75139CD6|Windows & Interior|Window Tint (Front)\n" +
            "S|312AAB15|Windows & Interior|Window Tint (Rear)\n" +
            "P|3D6B5B2B|Window Tint F Window 2\nP|082DC138|Window Tint R Window 2\n";
        File.WriteAllText(vehicles, model + variant, new UTF8Encoding(true));
        File.WriteAllText(parts, glass);
        File.WriteAllText(models,"tempesta|3D6B5B2B\nbuffalo|82DC138\n");
        Reject(() => CarDesk.Pack(temp, "tempesta", true, false, "Robbery", "Local"));
        Reject(() => CarDesk.Pack(temp, "tempesta", false, true, "Robbery", "Local"));
        File.AppendAllText(parts, kit);
        File.WriteAllText(models,"tempesta|3D6B5B2B,82DC138\n");
        string valid = CarDesk.Pack(temp, "tempesta", true, true, "Robbery", "Local");
        Check(valid.Contains("75139CD6:3D6B5B2B,312AAB15:82DC138|\n"), "Unpadded slot format");
        File.WriteAllText(vehicles, model + variant.Replace("C5DFEB180225A12A","0000000000000001"));
        Reject(() => CarDesk.Pack(temp, "tempesta", true, false, "Robbery", "Local"));
        File.WriteAllText(parts, glass.Replace("Window Tint F Window 2","Other") + kit);
        Reject(() => CarDesk.Pack(temp, "tempesta", false, true, "Robbery", "Local"));
        File.WriteAllText(vehicles,"Super|tempesta||title=Alpha\nSuper|tempesta||title=Beta\n");
        Check(!Catalog(temp).Contains("Beta"), "Duplicate models");

        const string wrapped = "Super|tempesta||name=Wrapped;presets=0x015C91B5,0x62E1CF09\n";
        File.WriteAllText(vehicles, wrapped + model);
        File.WriteAllText(parts, "K|buffalo|F2ECAA9D||015C91B5\nK|tempesta|C26DB349||62E1CF09\n");
        Check(Catalog(temp).Contains("62E1CF09") && !Catalog(temp).Contains("015C91B5"), "Kit matched a different car");
        Reject(() => CarDesk.Pack(temp, "tempesta", false, false, "Test", "Local", "015C91B5"));
        File.AppendAllText(parts, "K|tempesta|BADBDC96||62E1CF09\n");
        Reject(() => CarDesk.Pack(temp, "tempesta", false, false, "Test", "Local", "62E1CF09"));
    }

    static void Main(string[] args)
    {
        string dir = Path.GetFullPath(args.Length > 0 ? args[0] : "resources");
        Check(CarDesk.ModelKey("Buffalo") == "4A107770FE63D53A", "Short model key");
        Check(CarDesk.ModelKey("player_story000_00") == "6B13B6B43F959856", "Long model key");
        Check(CarDesk.ModelKey("player_story000_01") == "FBF1DAE41545B75D", "Story model key");
        string before = Catalog(dir);
        Check(before.Contains("\"robbery\":\"tempesta\""),"Robbery preset");
        Check(before.Contains("\"name\":\"Tempesta\",\"group\":\"Super\",\"black\":true,\"tint\":true"),"Tempesta options");
        Check(before.Split(new[]{"\"id\":"},StringSplitOptions.None).Length == 328,"Vehicle count");
        var cars = new JavaScriptSerializer().Deserialize<Table>(before).items.ToDictionary(x => x.id);
        var emerus=cars["emerus"].mods;
        foreach (var group in new[]{"tune","suspension","nitrous"}) {
            var candidate=cars.Values.First(c=>c.mods.Any(p=>p[1]==group));
            string key=candidate.mods.First(p=>p[1]==group)[0];
            string tuned=CarDesk.Pack(dir,candidate.id,false,false,"Tune","Local",null,0,new[]{key});
            Check(tuned.Contains("|G1:-:-:"+key+"\n") && MangoStore.ValidatePack(tuned)==tuned,"Performance part "+group);
        }
        Check(new[]{"wheel","wrap","diffuser","canards","exhaust","roof","skirts","splitter","brakes"}
            .All(g=>emerus.Any(m=>m[1]==g)), "Emerus garage groups");
        Check(cars["tempesta"].mods.Any(m=>m[1]=="spoiler"&&m[0]=="61D173C8"),"Tempesta race wing missing");
        Check(!cars.Values.SelectMany(c=>c.mods).Any(m=>m[2].StartsWith("Restore")||m[0]=="7AA9E314"),"Unsafe wheel commands");
        string custom=CarDesk.Pack(dir,"emerus",false,true,"Street","Local","",0,
            new[]{"143472DB","DD92B772","E013A66D","11EDCF6B"},5,"ff434a","377beb");
        Check(custom.Contains("|5.00|")&&custom.Contains("1324C9DA:11EDCF6B")&&
            custom.Contains("|G1:FF434A:377BEB:143472DB,DD92B772,E013A66D\n")&&
            MangoStore.ValidatePack(custom)==custom,"Custom garage roundtrip");
        Check(CarDesk.Pack(dir,"emerus",false,false,"Street","Local","",0,null,-1,"000000").Contains("|||G1:000000:-:\n"),"Black nearest paint");
        Reject(()=>CarDesk.Pack(dir,"emerus",false,false,"Test","Local",null,0,new[]{"61D173C8"}));
        Reject(()=>CarDesk.Pack(dir,"emerus",false,false,"Test","Local",null,0,new[]{"143472DB","FC2E2BCA"}));
        Reject(()=>CarDesk.Pack(dir,"emerus",false,false,"Test","Local",null,0,new[]{"143472DB",emerus.First(m=>m[1]=="factory")[0]}));
        Reject(()=>CarDesk.Pack(dir,"emerus",false,false,"Test","Local",null,0,new[]{"7AA9E314"}));
        Reject(()=>CarDesk.Pack(dir,"emerus",false,false,"Test","Local",null,0,null,0,"#336699"));
        Reject(()=>MangoStore.ValidatePack(custom.Replace("FF434A","wrong")));
        Reject(()=>MangoStore.ValidatePack(custom.Replace("143472DB","7AA9E314")));
        Reject(()=>MangoStore.ValidatePack(custom.Replace("143472DB","DD92B772")));
        Reject(()=>MangoStore.ValidatePack(custom.Replace("|G1:","|G0:")));
        Check(cars.Values.Sum(c => c.variants.Length) == 60 &&
            cars.Values.All(c => c.variants.Select(v => v.name).Distinct().Count() == c.variants.Length),
            "Missing or ambiguous verified variants");
        Check(cars["tempesta"].variants.Select(v => v.key).SequenceEqual(new[] {"015C91B5","62E1CF09","AA5C6802"}),
            "Tempesta variants or duplicate Black preset");
        Check(cars["coquette4"].variants.Length == 3 && cars["apc"].variants.Length == 0,
            "Variant preceding base model or missing kit");
        Check(cars["tempesta"].tintLevels.SequenceEqual(new[] {2}) &&
            cars["buffalo"].tintLevels.SequenceEqual(new[] {1,2}) &&
            cars["buccaneer"].tintLevels.SequenceEqual(new[] {2,3}) &&
            cars["bmx"].tintLevels.Length == 0, "Incompatible tint levels");
        foreach (var line in File.ReadLines(Path.Combine(dir,"vehicles.txt")).Where(x => !x.StartsWith("#") && x.Contains("|0x")))
        {
            string[] fields = line.Split('|');
            Check(fields[2] == "0x" + CarDesk.ModelKey(fields[1]), "Catalog model key for " + fields[1]);
        }
        string raw=CarDesk.Pack(dir,"tempesta",true,true,"Robbery","Local");
        Check(raw.Contains("build=Robbery|tempesta|C5DFEB180225A12A|BADBDC96|691E2C3B|-1.00|" +
            "75139CD6:3D6B5B2B,312AAB15:DE6C6DB6,40C38113:83F17461|\n"), "Black Tempesta and matching window glass");
        Check(raw == MangoStore.ValidatePack(raw), "Roundtrip");
        Check(CarDesk.Pack(dir,"tempesta",false,false,"Stock","Local").Contains("|00000000|00000000|-1.00||\n"),"Stock car");
        Check(CarDesk.Pack(dir,"granger",false,true,"Test","Local").Contains("|00000000|00000000|-1.00|75139CD6:"),"Tint only");
        Check(CarDesk.Pack(dir,"tempesta",true,false,"Black","Local").Contains("|691E2C3B|-1.00||\n"),"Black only");
        Check(CarDesk.Pack(dir,"tempesta",true,true,"Robbery","Local","",0) == raw, "Legacy automatic tint changed");
        string wrapped = CarDesk.Pack(dir,"tempesta",false,true,"Wrap","Local","62E1CF09",2);
        Check(wrapped.Contains("description=Tempesta (Wrapped) 2 · Tinted windows 2\n") &&
            wrapped.Contains("|C26DB349|62E1CF09|-1.00|75139CD6:3D6B5B2B,312AAB15:82DC138,40C38113:83F17461|\n"),
            "Matching wrapped kit and exact level 2 tint");
        Check(CarDesk.Pack(dir,"buffalo",false,true,"Test","Local","1FD2CC6C",1).Contains(
            "|F2ECAA9D|1FD2CC6C|-1.00|75139CD6:2B1C3691,312AAB15:FCDFAA9C,40C38113:689DBDBA|\n"),
            "Police kit and level 1 tint");
        Check(CarDesk.Pack(dir,"buccaneer",false,true,"Test","Local",null,3).Contains(
            "|75139CD6:2FA4BF9E,312AAB15:DE6C6DB6|\n"), "Level 3 tint selected unsupported glass");
        Reject(() => CarDesk.Pack(dir,"tempesta",true,false,"Test","Local","62E1CF09"));
        Reject(() => CarDesk.Pack(dir,"tempesta",false,false,"Test","Local","691E2C3B"));
        Reject(() => CarDesk.Pack(dir,"tempesta",false,false,"Test","Local","1FD2CC6C"));
        Reject(() => CarDesk.Pack(dir,"tempesta",false,false,"Test","Local","DEADBEEF"));
        Reject(() => CarDesk.Pack(dir,"tempesta",false,false,"Test","Local","",2));
        foreach (int bad in new[] {-1,1,3,4})
            Reject(() => CarDesk.Pack(dir,"tempesta",false,true,"Test","Local","",bad));
        Reject(() => CarDesk.Pack(dir,"buffalo",true,true,"Test","Local"));
        Reject(() => CarDesk.Pack(dir,"bmx",false,true,"Test","Local"));
        Reject(() => CarDesk.Pack(dir,"../vehicles",false,false,"Test","Local"));
        Reject(() => CarDesk.Pack(dir,"tempesta",false,false,"Test|name","Local"));
        Reject(() => CarDesk.Pack(dir,"tempesta",false,false,"Test","Local\nfile=x"));
        Check(Catalog(dir)==before,"Changed catalog");
        string tmp=Path.Combine(Path.GetTempPath(), "MangoCarDesk-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(tmp);
        try { Fixtures(tmp); }
        finally {
            foreach(var file in new[]{"vehicles.txt","vehicle_parts.txt","vehicle_model_parts.txt"})
                File.Delete(Path.Combine(tmp,file));
            Directory.Delete(tmp);
        }
        Console.WriteLine("PASS CarDesk: "+checks+" checks.");
    }
}
