using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

internal sealed partial class MangoManager
{
    // Serialise reads from this installation. A newer selection invalidates queued work.
    readonly SemaphoreSlim renderGate=new SemaphoreSlim(1,1);
    int modelTicket, cardTicket;
    async void ReadStage(Dictionary<string,object> payload)
    {
        int request=(int)payload["request"],session=generation;
        bool card=request<0;
        int ticket=card?Interlocked.Increment(ref cardTicket):Interlocked.Increment(ref modelTicket);
        Func<bool> current=()=>ticket==(card?Volatile.Read(ref cardTicket):Volatile.Read(ref modelTicket));
        string game=selected.game,kind=payload["kind"] as string,id=payload["id"] as string;
        var parts=(json.Deserialize<string[]>(json.Serialize(payload["parts"])))??new string[0];
#if MANAGER_TEST
        string fixture=Environment.GetEnvironmentVariable("MANGO_STAGE_FIXTURE");
        if(!String.IsNullOrEmpty(fixture))game=fixture;
#endif
        try{
            // A thumbnail must never cancel an active selection.
            if(!card)await Task.Delay(18);
            if(!current()||session!=generation||IsDisposed)return;
            await renderGate.WaitAsync();
            string packet=null;
            try{
                if(!current()||session!=generation||IsDisposed)return;
                packet=await Task.Run(()=>{
                    object model=card && kind=="garment" && parts.Length==1 ? StageAssets.OutfitThumbnail(game,id,parts[0]):
                        card && kind=="portrait" ? StageAssets.OutfitPortrait(game,id,parts):
                        kind=="guns"?StageAssets.Weapon(game,id,parts):
                        kind=="car"?StageAssets.Car(game,id):
                        kind=="look" && (id=="Jason"||id=="Lucia") ? StageAssets.Outfit(game,id,parts) : null;
                    if(!current() || model==null)return null;
                    var data=StageAssets.FittedJson(model);
                    if(data!=null)return "{\"stage\":"+data+",\"request\":"+request.ToString(System.Globalization.CultureInfo.InvariantCulture)+",\"session\":"+session+"}";
                    return new JavaScriptSerializer{MaxJsonLength=67108864}.Serialize(new{stage=model,request,session});
                });
            }finally{renderGate.Release();}
            if(IsDisposed||!current()||generation!=session)return;
            if(packet!=null)browser.CoreWebView2.PostWebMessageAsJson(packet);
            else Send(new{stage=false,request,session});
        }catch(Exception){
            if(!IsDisposed&&generation==session&&current())Send(new{stage=false,request,session});
        }
    }

    bool Asset(string relative)
    {
        string path=data;
        try{
            foreach(var segment in relative.Split('/')){
                path=Path.Combine(path,segment);
                if((File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)return false;
            }
            return File.Exists(path)&&new FileInfo(path).Length>0;
        }catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
    }
    // Match the native Nextbot library, including one directory per profile.
    bool NextbotImage(string folder, bool nested)
    {
        try {
            string path=Path.Combine(data,folder);
            if(!Directory.Exists(path) || (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)return false;
            foreach(string item in Directory.EnumerateFileSystemEntries(path).Take(512)){
                string name=Path.GetFileName(item);
                if(name.StartsWith(".") || (File.GetAttributes(item)&FileAttributes.ReparsePoint)!=0)continue;
                if(Directory.Exists(item)){
                    if(!nested && NextbotImage(Path.Combine(folder,name),true))return true;
                }else if(new[]{".jpg",".jpeg",".png"}.Contains(Path.GetExtension(name),Paths) && new FileInfo(item).Length>0)return true;
            }
        } catch(IOException){} catch(UnauthorizedAccessException){}
        return false;
    }
    void Preflight(bool[] requested)
    {
        if(!requested.Any(v=>v))return;
        if(!Ready() || !Valid(selected))throw new IOException("Check the installation before switching Mango Menu.");
        if(Conflict(selected))throw new IOException("Resolve the menu conflict first.");
        if(audit.duplicate.Length>0 || MangoInstaller.Duplicate(selected.mods).Length>0)
            throw new IOException("Another copy of Mango Menu is active.");
        if(requested[7]){
            if(new ControllerDesigner(data,ControllerRuntime()).Validate().wheelConflict)
                throw new IOException("Favorites shortcut conflict. Open Controller Designer.");
        }
        if(requested[6]&&!Asset("characters/cj.msk"))throw new IOException("Missing resource · characters/cj.msk");
        if(requested[0]&&!Asset("mangologo.png")&& !NextbotImage("Nextbots",false))throw new IOException("Missing resource · mangologo.png");
    }
}
