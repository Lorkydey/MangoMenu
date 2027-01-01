using System;
using System.IO;
using System.Linq;
using System.Windows.Forms;
using System.Collections.Generic;

internal sealed partial class MangoManager
{
    // Only the native file chooser can supply bytes. A web message cannot
    // nominate a path, choose a destination slot, or overwrite a save.
    StoryVault.Slot pendingStory;
    string pendingTicket,pendingTitle,pendingTarget;
    int pendingGeneration;

    string StoryHome()
    {
        return StoryVault.Locate(Path.Combine(Directory.GetParent(selected.mods).FullName,"data","7952987A","saves"));
    }

    void StoryMessage(string action,Dictionary<string,object> payload)
    {
        object stamp;
        payload.TryGetValue("stamp",out stamp);
        try {
            var pending=pendingStory;
            pendingStory=null;
            if(inGame || IsRunning()){
                Send(new{type="vault",code="running",session=generation,stamp});return;
            }
            string title;
            try{title=StoryHome();}
            catch{Send(new{type="vault",code="location",session=generation,stamp});return;}
            string done=null;
            if(action=="vaultCommit"){
                if(pending==null || pendingTicket!=(string)payload["ticket"] || pendingGeneration!=generation || title!=pendingTitle)
                    throw new InvalidDataException();
                StoryVault.Install(title,pending,pendingTarget,()=>inGame || IsRunning() || !Valid(selected) || StoryHome()!=title);
                done=pendingTarget;
            }else if(action=="vaultExport"){
                var slot=StoryVault.List(title).Single(x=>x.Revision==(string)payload["revision"]);
                string filename;
#if MANAGER_TEST
                filename=Path.Combine(root,"test.mangosave");
#else
                using(var dialog=new SaveFileDialog{FileName="GTA-VI-"+slot.Name+"-"+DateTime.Now.ToString("yyyyMMdd-HHmmss")+".mangosave",
                    Filter="Mango Save (*.mangosave)|*.mangosave",DefaultExt="mangosave",AddExtension=true,OverwritePrompt=false,RestoreDirectory=true}){
                    filename=dialog.ShowDialog(this)==DialogResult.OK?dialog.FileName:null;
                }
#endif
                if(filename!=null){
                    if(File.Exists(filename)){Send(new{type="vault",code="exists",session=generation,stamp});return;}
                    if(IsRunning() || Path.GetFullPath(filename).StartsWith(new DirectoryInfo(title).Parent.Parent.FullName+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))
                        throw new InvalidDataException();
                    StoryVault.Export(slot,filename);done="export";
                }
            }else if(action=="vaultFile"||action=="vaultFolder"){
                StoryVault.Slot candidate=null;
#if MANAGER_TEST
                candidate=StoryVault.ImportFile(Path.Combine(root,"test.mangosave"));
#else
                if(action=="vaultFile"){
                    using(var dialog=new OpenFileDialog{Filter="Mango Save (*.mangosave)|*.mangosave",RestoreDirectory=true,CheckFileExists=true})
                        if(dialog.ShowDialog(this)==DialogResult.OK)candidate=StoryVault.ImportFile(dialog.FileName);
                }else{
                    using(var dialog=new FolderBrowserDialog{Description="GTA VI · SARC####~…",ShowNewFolderButton=false})
                        if(dialog.ShowDialog(this)==DialogResult.OK)candidate=StoryVault.ReadStory(dialog.SelectedPath);
                }
#endif
                if(candidate!=null){
                    string target=StoryVault.Free(title,candidate);
                    if(target==null){Send(new{type="vault",code="full",session=generation,stamp});return;}
                    pendingTarget=target;pendingTitle=title;pendingGeneration=generation;
                    pendingStory=candidate;pendingTicket=Guid.NewGuid().ToString("N");
                    Send(new{type="vault",session=generation,stamp,from=candidate.Name,size=candidate.Length,target,ticket=pendingTicket});return;
                }
            }
            var slots=StoryVault.List(title).Select(x=>new{name=x.Name,size=x.Length,date=x.Date.ToString("o"),revision=x.Revision}).ToArray();
            Send(new{type="vault",session=generation,stamp,slots,done,folder=title});
        }catch(Exception){Send(new{type="vault",code="invalid",session=generation,stamp});}
    }
}
