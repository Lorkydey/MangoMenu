using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

internal static partial class StageAssets
{
    [DefaultDllImportSearchPaths(DllImportSearchPath.AssemblyDirectory|DllImportSearchPath.System32)]
    [DllImport("MangoStage.dll", CharSet=CharSet.Unicode, ExactSpelling=true)]
    static extern IntPtr MangoStageCar(string game, string car, out int size);

    public static object Car(string gameDir, string id)
    {
        if(string.IsNullOrEmpty(gameDir)||gameDir.IndexOf('\0')>=0||id==null||
           !Regex.IsMatch(id,@"\A[a-z0-9_]{1,64}\z"))return null;
        try{
            int size;
            if(PreviewStatus("MangoStage.dll")!="verified")return null;
            IntPtr packet=MangoStageCar(gameDir,id,out size);
            return Decode(packet,size,new List<Part>(),new Dictionary<string,Part>());
        }catch(DllNotFoundException){return null;}
        catch(EntryPointNotFoundException){return null;}
        catch(BadImageFormatException){return null;}
    }
}
