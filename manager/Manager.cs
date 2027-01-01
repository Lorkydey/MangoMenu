using System;
using System.Collections.Generic;
using System.IO;
using System.Drawing;
using System.Reflection;
using System.Linq;
using System.Diagnostics;
using System.Threading.Tasks;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using System.Web.Script.Serialization;
using System.Net.Http;
using System.Runtime.InteropServices;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;
using Microsoft.Win32;

internal sealed partial class MangoManager : Form
{
    string TrailerName { get {return "release-"+version+".mp4";} }
    const string AppOrigin="https://mango.localhost/";
    const string UrlKey=@"Software\Classes\mango";
    const string CommandKey=UrlKey+@"\shell\open\command";
    const string ProtocolOwner="Mango Manager protocol v1";
    static readonly Assembly AssemblyFile=typeof(MangoManager).Assembly;
    readonly JavaScriptSerializer json=new JavaScriptSerializer(){MaxJsonLength=16777216};
    readonly WebView2 browser=new WebView2(){Dock=DockStyle.Fill,DefaultBackgroundColor=Color.FromArgb(15,15,20)};
    readonly Timer timer=new Timer(){Interval=1200};
    readonly int preview;
    readonly System.Media.SoundPlayer signature = new System.Media.SoundPlayer(AssemblyFile.GetManifestResourceStream("startup.wav"));
    string stamp="";
    bool inProgress;
    DateTime lastScan=DateTime.MinValue;
    bool running;
    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr value);
    [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h,int attr,ref int value,int size);

    // The ASI supplies only the owner PID/HWND. The installation comes from this
    // executable's own directory, never from command-line text or the active desktop profile.
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out uint id);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h,out Rectangle rect);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h,ref Point point);
    [DllImport("user32.dll")] static extern uint GetDpiForWindow(IntPtr h);
    bool inGame, luciaOverlay;
    // Additional executable names supported by mango_ports.h and the offline
    // port suite. Exact names only, so launcher and updater processes are excluded.
    static readonly HashSet<string> GameAliases=new HashSet<string>(StringComparer.OrdinalIgnoreCase){
        "OceanDrive","dropitlikeitshot","larp-dilih","larp-clancy","larp-city","larp-sousa",
        "larp-jaxe","larp-gimzzy","larp-znver5","cnf","ReVIctory-RDNA3","jaxe-amd"
    };
    static bool GameName(string name){
        return Discovery.IsRuntime(name)||GameAliases.Contains(name)||name.Equals("game_scarlett_master",StringComparison.OrdinalIgnoreCase)||
               name.Equals("Americas",StringComparison.OrdinalIgnoreCase)||name.StartsWith("larp-gtx-",StringComparison.OrdinalIgnoreCase);
    }
    static bool GameArea(IntPtr h,int id,out Rectangle area){
        uint owner;
        var origin=new Point();
        area=Rectangle.Empty;
        if(GetWindowThreadProcessId(h,out owner)==0 || owner!=id || !IsWindowVisible(h)||IsIconic(h)||
           !GetClientRect(h,out area)||area.Width<320||area.Height<240||!ClientToScreen(h,ref origin))return false;
        area.Location=origin;
        return true;
    }
    // The game can briefly be foreground again while Windows is creating the
    // WebView. Only treat a sustained return after handoff as "back to game".
    internal sealed class OverlayFocus {
        internal enum Step { Wait, Activate, Dismiss, Failed }
        long gameSince=-1, nextTry;
        bool received, wasLoaded;
        internal Step Update(long ms,bool game,bool manager,bool loaded){
            if(loaded && !wasLoaded){
                wasLoaded=true;
                gameSince=-1;
                nextTry=0;
            }
            if(manager && loaded)received=true;
            if(!game){gameSince=-1;return Step.Wait;}
            if(gameSince<0)gameSince=ms;
            if(received && loaded && ms-gameSince>=420)return Step.Dismiss;
            if(loaded && !received && ms-gameSince>=4000)return Step.Failed;
            if(!received && ms>=nextTry){
                nextTry=ms+400;
                return Step.Activate;
            }
            return Step.Wait;
        }
    }
    static readonly Stopwatch boot=Stopwatch.StartNew();
    static void OverlayLog(string phase,Exception error=null){
        // Keep only local stage/timing data. No filenames or game/user data.
        try{
            string folder=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"MangoManager");
            Directory.CreateDirectory(folder);
            string path=Path.Combine(folder,"overlay.log");
            string line=DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss")+" +"+boot.ElapsedMilliseconds+"ms "+phase+
                (error==null?"":" "+error.GetType().Name+" 0x"+error.HResult.ToString("X8"))+Environment.NewLine;
            if(File.Exists(path)&&new FileInfo(path).Length>32768)File.WriteAllText(path,line);
            else File.AppendAllText(path,line);
        }catch(IOException){}catch(UnauthorizedAccessException){}catch(System.Security.SecurityException){}
    }
    static bool WaitForGame(IntPtr game,int id,out Rectangle screen){
        // Never take focus from an unrelated application, even at cold start.
        var wait=Stopwatch.StartNew();
        do {
            if(!GameArea(game,id,out screen))return false;
            var active=GetForegroundWindow();
            if(active==game)return true;
            System.Threading.Thread.Sleep(45);
        }while(wait.ElapsedMilliseconds<1800);
        return false;
    }
    bool overlayLoaded;
    Panel loading;
    void BeginLoading(){
        loading=new Panel{Dock=DockStyle.Fill,BackColor=BackColor};
        loading.Paint+=(s,e)=>{
            var panel=(Panel)s;
            int x=panel.ClientSize.Width/2,y=panel.ClientSize.Height/2;
            using(var face=new Font("Segoe UI",18f,FontStyle.Bold)){
                TextRenderer.DrawText(e.Graphics,"Mango Manager",face,new Rectangle(0,y-47,panel.Width,58),
                                      Color.White,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter);
            }
            using(var track=new SolidBrush(Color.FromArgb(52,47,45)))
            using(var accent=new SolidBrush(Color.FromArgb(255,178,68))){
                double progress=.5-.5*Math.Cos(boot.ElapsedMilliseconds*.0045);
                e.Graphics.FillRectangle(track,x-91,y+23,182,3);
                e.Graphics.FillRectangle(accent,x-91+(int)(progress*132),y+23,50,3);
            }
        };
        Controls.Add(loading);
        loading.BringToFront();
        loading.Update();
    }
    void FinishLoading(){
        if(IsDisposed||Disposing)return;
        overlayLoaded=true;
        Environment.ExitCode=0;
        if(loading!=null){loading.Dispose();loading=null;}
        if(GetForegroundWindow()==Handle && browser.CanFocus)browser.Focus();
        OverlayLog("ready");
    }
    protected override bool ProcessCmdKey(ref Message msg,Keys key){
        if(inGame && !overlayLoaded && (key==Keys.Escape||key==Keys.F11)){
            Environment.ExitCode=0;
            Close();
            return true;
        }
        return base.ProcessCmdKey(ref msg,key);
    }
    static void RunOverlay(string[] args){
        int id;long raw;
        if((args.Length!=3&&(args.Length!=4||args[3]!="Lucia"))||!Int32.TryParse(args[1],out id)||id<=0||!Int64.TryParse(args[2],out raw)||raw<=0)return;
        var h=new IntPtr(raw);
        Rectangle screen;
        if(!WaitForGame(h,id,out screen)){OverlayLog("game unavailable");return;}
        using(var game=Process.GetProcessById(id)){
            if(!GameName(game.ProcessName)){OverlayLog("wrong owner");return;}
        }
        OverlayLog("game verified");
        using(var shade=new Form{StartPosition=FormStartPosition.Manual,FormBorderStyle=FormBorderStyle.None,
                  ShowInTaskbar=false,BackColor=Color.Black,Opacity=.65,Bounds=screen})
        using(var form=new MangoManager(-1,true){luciaOverlay=args.Length==4,ShowInTaskbar=false,MinimumSize=Size.Empty,
                  Padding=Padding.Empty,Owner=shade})
        using(var follow=new Timer{Interval=80}){
            Action fit=delegate{
                double dpi=1;
                try{dpi=Math.Max(1,GetDpiForWindow(h)/96.0);}catch(EntryPointNotFoundException){}
                int w=(int)Math.Min(screen.Width*.925,1600*dpi),ht=(int)Math.Min(screen.Height*.91,990*dpi);
                shade.Bounds=screen;
                form.Bounds=new Rectangle(screen.X+(screen.Width-w)/2,screen.Y+(screen.Height-ht)/2,w,ht);
                form.browser.ZoomFactor=Math.Min(1,Math.Min(w/(1120*dpi),ht/(700*dpi)));
            };
            // Creating controls and loading assemblies can take seconds under
            // GPU/CPU load. Recheck both the owner and current screen rectangle.
            if(!WaitForGame(h,id,out screen)){OverlayLog("focus changed before show");return;}
            fit();
            var handoff=new OverlayFocus();
            var clock=Stopwatch.StartNew();
            shade.Show();
            shade.MouseDown+=delegate{
                if(!form.overlayLoaded)return;
                form.Close();
            };
            Action activate=delegate{
                var active=GetForegroundWindow();
                if(active!=h && active!=form.Handle && active!=shade.Handle)return;
                if(active!=form.Handle)SetForegroundWindow(form.Handle);
                if(GetForegroundWindow()==form.Handle){
                    form.Activate();
                    if(form.overlayLoaded)form.browser.Focus();
                }
            };
            form.Shown+=delegate{activate();OverlayLog("shown");};
            follow.Tick+=delegate{
                if(form.IsDisposed||form.Disposing)return;
                Rectangle next;
                if(!GameArea(h,id,out next)){OverlayLog("owner unavailable");form.Close();return;}
                if(next!=screen){screen=next;fit();}
                var active=GetForegroundWindow();
                if(!form.overlayLoaded){
                    if(form.loading!=null)form.loading.Invalidate(new Rectangle(0,form.loading.Height/2+20,form.loading.Width,10));
                    if(clock.ElapsedMilliseconds>60000){OverlayLog("startup timeout");form.Close();return;}
                }
                switch(handoff.Update(clock.ElapsedMilliseconds,active==h || active==shade.Handle,active==form.Handle,form.overlayLoaded)){
                    case OverlayFocus.Step.Activate: activate();break;
                    case OverlayFocus.Step.Failed: Environment.ExitCode=0x4D102;OverlayLog("activation timed out");form.Close();break;
                    case OverlayFocus.Step.Dismiss: form.Close();break;
                }
            };
            bool restore=false;
            form.FormClosing+=delegate{
                var active=GetForegroundWindow();
                restore=active==form.Handle||active==shade.Handle;
            };
            follow.Start();
            Application.Run(form);
            follow.Stop();
            shade.Hide();
            if(restore&&GameArea(h,id,out screen))SetForegroundWindow(h);
        }
    }
    async Task ScanOverlay(){
        var profile=Directory.GetParent(Application.StartupPath);
        var mods=Path.Combine(profile.FullName,"mods");
        var saved=Remembered();
        string linked=HasMods(saved)&&Paths.Equals(saved.mods,mods)?saved.game:null;
        var list=await Task.Run(()=>Discovery.Inspect(mods,linked).Where(x=>Paths.Equals(x.mods,mods)).ToList());
        if(!IsDisposed)await Activate(list,list.Count==1?list[0]:null,false);
    }

    internal static void Start(string[] args)
    {
        try{SetProcessDpiAwarenessContext(new IntPtr(-4));}catch(EntryPointNotFoundException){}
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        try{
            if(args.Length>0&&args[0]=="--overlay"){
                // Report startup failure to F11 until the actual WebView has loaded.
                Environment.ExitCode=MangoBootstrap.Startup;
                OverlayLog("opening");
                try{RunOverlay(args);}
                catch(Exception ex){OverlayLog("startup failed",ex);}
                OverlayLog("exit "+Environment.ExitCode);
                return;
            }
            int id=-1;
            if(args.Length>0){
                if(args.Length!=1)return;
                id=Array.FindIndex(MangoStore.ModuleKeys,slug=>args[0]=="mango://install/"+slug);
                if(id<0)return;
            }
            Application.Run(new MangoManager(id));
        }catch(Exception e){MangoBootstrap.Warn(args.Length>0 && args[0]=="--overlay",
                                               MangoBootstrap.IsSdkError(e)?MangoBootstrap.Files:MangoBootstrap.Startup);}
    }

    MangoManager(int previewId,bool overlay=false)
    {
        inGame=overlay;
        preview=previewId;
        using(var reader=new StreamReader(AssemblyFile.GetManifestResourceStream("version.h")))
            version=Regex.Match(reader.ReadToEnd(),"#define MANGO_VERSION \"([^\"]+)\"").Groups[1].Value;
        Text="Mango Manager";
        if(!inGame)Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        FormBorderStyle=FormBorderStyle.None;
        BackColor=Color.FromArgb(14,14,18);
        AutoScaleMode=AutoScaleMode.None;
        Padding=new Padding(5);
        var screen=Screen.FromPoint(Cursor.Position).WorkingArea;
        double scale;
        using(var g=Graphics.FromHwnd(IntPtr.Zero))scale=g.DpiX/96.0;
        StartPosition=FormStartPosition.Manual;
        MinimumSize=new Size(Math.Min(screen.Width,(int)(840*scale)),Math.Min(screen.Height,(int)(578*scale)));
        Size=new Size(Math.Min(screen.Width-28,(int)(1250*scale)), Math.Min(screen.Height-32,(int)(860*scale)));
        Location=new Point(screen.X+(screen.Width-Width)/2,screen.Y+(screen.Height-Height)/2);
        Controls.Add(browser);
        Shown+=Initialize;
        timer.Tick+=delegate{if(WindowState!=FormWindowState.Minimized&&!inProgress){RefreshData(false);ReadCreations(false);}};
        FormClosing+=(s,e)=>{if(installing)e.Cancel=true;};
        FormClosed+=delegate{timer.Dispose();signature.Stop();signature.Dispose();StageAssets.CloseOutfits();};
    }
    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        int rounded=2; DwmSetWindowAttribute(Handle,33,ref rounded,4);
    }
    protected override void WndProc(ref Message m)
    {
        if(!inGame && m.Msg==0x84 && WindowState==FormWindowState.Normal){
            var p=PointToClient(new Point(unchecked((int)m.LParam.ToInt64())));
            bool l=p.X<5,r=p.X>=Width-5,t=p.Y<5,b=p.Y>=Height-5;
            if(l||r||t||b){m.Result=(IntPtr)(t?(l?13:r?14:12):b?(l?16:r?17:15):l?10:11);return;}
        }
        base.WndProc(ref m);
    }
    async void Initialize(object sender,EventArgs args)
    {
        try{
            if(inGame){BeginLoading();OverlayLog("webview");}
            if(!inGame)try{signature.Load();}catch(Exception){/* Continue silently if the sound device is unavailable. */}
            string folder=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"MangoManager","WebView");
#if MANAGER_TEST
            folder=Path.Combine(Application.StartupPath,"TestWebView");
#endif
            var env=await CoreWebView2Environment.CreateAsync(null,folder);
            if(IsDisposed)return;
            await browser.EnsureCoreWebView2Async(env);
            if(IsDisposed)return;
            var view=browser.CoreWebView2;
            var settings=view.Settings;
            settings.IsNonClientRegionSupportEnabled=!inGame;
            settings.AreHostObjectsAllowed=false;
            settings.AreDevToolsEnabled=false;
            settings.AreDefaultContextMenusEnabled=false;
            settings.AreBrowserAcceleratorKeysEnabled=false;
            settings.IsStatusBarEnabled=false;
            settings.IsZoomControlEnabled=false;
            settings.IsPinchZoomEnabled=false;
            view.Profile.PreferredColorScheme=CoreWebView2PreferredColorScheme.Dark;
            view.NewWindowRequested+=(s,e)=>e.Handled=true;
            view.PermissionRequested+=(s,e)=>e.State=CoreWebView2PermissionState.Deny;
            view.DownloadStarting+=(s,e)=>e.Cancel=true;
            view.NavigationStarting+=(s,e)=>e.Cancel=e.Uri!=AppOrigin;
            view.AddWebResourceRequestedFilter("*",CoreWebView2WebResourceContext.All);
            view.WebResourceRequested+=(s,e)=>{
                var path=e.Request.Uri;
                string file=path==AppOrigin?"index.html":path.StartsWith(AppOrigin,StringComparison.Ordinal)?path.Substring(AppOrigin.Length):"";
                string mime=file==TrailerName?"video/mp4":file=="index.html"?"text/html; charset=utf-8":file.EndsWith(".css",StringComparison.Ordinal)?"text/css; charset=utf-8":
                    file.EndsWith(".js",StringComparison.Ordinal)?"application/javascript; charset=utf-8":file.EndsWith(".png")?"image/png":file.EndsWith(".jpg")?"image/jpeg":null;
                bool nextMedia=file.StartsWith("nextbot/",StringComparison.Ordinal);
                if(nextMedia && file.EndsWith(".bin",StringComparison.Ordinal))mime="application/octet-stream";
                var stream=mime==null?null:nextMedia?NextbotMedia(file):file.StartsWith("gallery/",StringComparison.Ordinal)?Gallery(file):AssemblyFile.GetManifestResourceStream(file);
                e.Response=stream==null?env.CreateWebResourceResponse(null,404,"Missing",""):
                    env.CreateWebResourceResponse(stream,200,"OK","Content-Type: "+mime+"\r\nCache-Control: no-store\r\nContent-Security-Policy: default-src 'none'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self'; connect-src 'self'; media-src blob:; base-uri 'none'; frame-ancestors 'none'");
            };
            view.WebMessageReceived+=MessageReceived;
            if(inGame)await view.AddScriptToExecuteOnDocumentCreatedAsync("Object.defineProperty(window,'mangoOverlay',{value:true});"+
                "Object.defineProperty(window,'mangoActor',{value:'"+(luciaOverlay?"Lucia":"Jason")+"'});");
            if(inGame){
                view.NavigationCompleted+=(s,e)=>{
                    if(!e.IsSuccess && !IsDisposed && !Disposing && !overlayLoaded){
                        OverlayLog("navigation failed "+e.WebErrorStatus);
                        Close();
                    }
                };
                OverlayLog("navigating");
            }
            if(!IsDisposed)view.Navigate(AppOrigin);
        }catch(Exception e){
            if(IsDisposed||Disposing)return;
            if(inGame)OverlayLog("webview failed",e);
            int code=e is WebView2RuntimeNotFoundException?MangoBootstrap.Runtime:
                     MangoBootstrap.IsSdkError(e)?MangoBootstrap.Files:MangoBootstrap.Runtime;
            MangoBootstrap.Warn(inGame,code);
            Close();
        }
    }

    static bool IsRunning()
    {
        bool found=false;
        foreach(var p in Process.GetProcesses()){
            using(p){
                if(found)continue;
                try{
                    var name=p.ProcessName;
                    if(GameName(name))found=true;
                }catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}
            }
        }
        return found;
    }
    static string ProtocolCommand { get{return "\""+Application.ExecutablePath+"\" \"%1\"";} }
    static int ProtocolStatus()
    {
        using(var key=Registry.CurrentUser.OpenSubKey(UrlKey)){
            if(key==null)return 0;
            using(var cmd=Registry.CurrentUser.OpenSubKey(CommandKey))
                return cmd!=null && (key.GetValue("MangoOwner","") as string)==ProtocolOwner &&
                    string.Equals(cmd.GetValue("") as string,ProtocolCommand,StringComparison.OrdinalIgnoreCase)?1:-1;
        }
    }
    static void SetProtocol(bool enable)
    {
        int state=ProtocolStatus();
        if(state<0)throw new IOException("Another app already handles mango links.");
        if(enable && state==0){
            using(var key=Registry.CurrentUser.CreateSubKey(UrlKey)){
                key.SetValue("MangoOwner",ProtocolOwner);
                key.SetValue("","URL:Mango Manager");
                key.SetValue("URL Protocol","");
                using(var cmd=key.CreateSubKey(@"shell\open\command"))cmd.SetValue("",ProtocolCommand);
            }
        }else if(!enable && state==1){
            using(var cmd=Registry.CurrentUser.OpenSubKey(CommandKey,true))cmd.DeleteValue("",false);
            foreach(var sub in new[]{@"shell\open\command",@"shell\open","shell"}){
                string path=UrlKey+"\\"+sub;
                using(var key=Registry.CurrentUser.OpenSubKey(path))
                    if(key!=null && (key.ValueCount!=0||key.SubKeyCount!=0))return;
                Registry.CurrentUser.DeleteSubKey(path,false);
            }
            using(var key=Registry.CurrentUser.OpenSubKey(UrlKey,true)){
                foreach(var name in new[]{"MangoOwner","","URL Protocol"})key.DeleteValue(name,false);
                if(key.ValueCount!=0||key.SubKeyCount!=0)return;
            }
            Registry.CurrentUser.DeleteSubKey(UrlKey,false);
        }
    }
    void Send(object message)
    {
        if(!browser.IsDisposed && browser.CoreWebView2!=null)
            browser.CoreWebView2.PostWebMessageAsJson(json.Serialize(message));
    }
    static bool IsReleaseTag(string tag)
    {
        return !string.IsNullOrEmpty(tag)&&tag.Length<=64&&Regex.IsMatch(tag,@"\Av?[0-9]+\.[0-9]+\.[0-9]+([-.][A-Za-z0-9]+)*\z");
    }
    static string ReleaseUrl(string tag)
    {
        const string home="https://github.com/Lorkydey/MangoMenu/releases";
        return IsReleaseTag(tag)?home+"/tag/"+tag:home;
    }
    static async Task<Tuple<string,string>> Latest()
    {
        using(var client=new HttpClient(new HttpClientHandler{AllowAutoRedirect=false})){
            client.Timeout=TimeSpan.FromSeconds(10);
            client.MaxResponseContentBufferSize=1024*1024;
            client.DefaultRequestHeaders.UserAgent.ParseAdd("MangoManager/1.0");
            var text=await client.GetStringAsync("https://api.github.com/repos/Lorkydey/MangoMenu/releases?per_page=10");
            var entries=new JavaScriptSerializer().Deserialize<List<Dictionary<string,object>>>(text);
            foreach(var entry in entries){
                var tag=entry["tag_name"] as string;
                if((bool)entry["draft"]||!IsReleaseTag(tag))continue;
                object value;
                var title=entry.TryGetValue("name",out value)?value as string:null;
                title=Regex.Replace(title??"",@"\s+"," ").Trim();
                title=Regex.Replace(title,@"^(?:Mango\s*Menu\s*)?v?"+Regex.Escape(tag.TrimStart('v'))+@"\s*[-–—·:|]*\s*","",RegexOptions.IgnoreCase);
                return Tuple.Create(tag,title.Length>90?title.Substring(0,89)+"…":title);
            }
            throw new IOException("No published versions found.");
        }
    }
    // Keep Windows dialog captions local to the host. A message may select
    // the language, never the dialog text, extension filter or destination.
    sealed class PickerText
    {
        internal readonly string Mods, Game, Import, Share, Filter;
        internal PickerText(string mods,string game,string import,string share,string packs){
            Mods=mods; Game=game; Import=import; Share=share;
            Filter=packs+" (*.mango)|*.mango";
        }
    }

    static PickerText Picker(Dictionary<string,object> payload)
    {
        object code,legacy;
        if(!payload.TryGetValue("lang",out code))
            code=payload.TryGetValue("fr",out legacy) && true.Equals(legacy) ? "fr" : "en";
        switch(code as string){
            case "fr": return new PickerText("Choisis le dossier de mods actif de GTA VI.", "Choisis le dossier de GTA VI ou de son profil.", "Importer .mango", "Partager la création", "Packs Mango");
            case "de": return new PickerText("Wähle den aktiven Mods-Ordner von GTA VI.", "Wähle den Spiel- oder Profilordner von GTA VI.", ".mango importieren", "Kreation teilen", "Mango-Pakete");
            case "es": return new PickerText("Elige la carpeta activa de mods de GTA VI.", "Elige la carpeta del juego o perfil de GTA VI.", "Importar .mango", "Compartir creación", "Paquetes de Mango");
            case "pt": return new PickerText("Escolha a pasta de mods ativa do GTA VI.", "Escolha a pasta do jogo ou do perfil do GTA VI.", "Importar .mango", "Compartilhar criação", "Pacotes do Mango");
            case "ru": return new PickerText("Выбери активную папку модов GTA VI.", "Выбери папку игры или профиля GTA VI.", "Импорт .mango", "Поделиться работой", "Наборы Mango");
            case "tr": return new PickerText("Etkin GTA VI mod klasörünü seç.", "GTA VI oyun veya profil klasörünü seç.", ".mango içe aktar", "Eseri paylaş", "Mango paketleri");
            case "zh": return new PickerText("请选择 GTA VI 当前使用的模组文件夹。", "请选择 GTA VI 游戏或配置档案文件夹。", "导入 .mango", "分享作品", "Mango 资源包");
            default: return new PickerText("Choose the active GTA VI mods folder.", "Choose the GTA VI game or profile folder.", "Import .mango", "Share creation", "Mango packs");
        }
    }

    ExternalMods inventory;
    int inventorySession=-1;
    bool inventoryScanning;

    void InventoryMessage(int session,string error,bool changed)
    {
        if(IsDisposed||Disposing||session!=generation)return;
        var list=inventorySession==session?inventory:null;
        Send(new{type="modsInventory",session,mods=list==null?new ExternalMods.Row[0]:list.Items,
            running=inGame||(list==null?running:list.Running),partial=list!=null&&list.Partial,error,changed});
    }

    async Task ReadExternalMods(string action,Dictionary<string,object> payload)
    {
        int session=generation;
        object raw;
        if(!payload.TryGetValue("session",out raw)||!(raw is int)||(int)raw!=session){
            InventoryMessage(session,"changed",false);return;
        }
        var target=selected;
        bool edit=action=="modToggle";
        if(inProgress||inventoryScanning){InventoryMessage(session,"busy",false);return;}
        if(!HasMods(target)){InventoryMessage(session,"unavailable",false);return;}
        if(edit&&inGame){InventoryMessage(session,"running",false);return;}
        string id=null;
        bool enable=false;
        var previous=inventorySession==session?inventory:null;
        if(edit){
            if(previous==null||!payload.TryGetValue("id",out raw)||(id=raw as string)==null||
                !payload.TryGetValue("enabled",out raw)||!(raw is bool)){
                InventoryMessage(session,"changed",false);return;
            }
            enable=(bool)raw;
            installing=inProgress=true;
        }
        inventoryScanning=true;
        string error="";
        bool changed=false;
        ExternalMods result=null;
        string[] updatedPlugins=null;
        try{
            await Task.Run(()=>{
                if(!Valid(target)){error="unavailable";return;}
                if(edit){
                    error=previous.Toggle(id,enable,IsRunning);
                    changed=error=="";
                }
                result=ExternalMods.Scan(target.mods,target.guarded,inGame||IsRunning());
                if(changed)updatedPlugins=Plugins(target);
            });
        }catch(Exception){error="unavailable";}
        finally{
            inventoryScanning=false;
            if(edit)installing=inProgress=false;
        }
        if(IsDisposed||Disposing||session!=generation)return;
        inventory=result;
        inventorySession=session;
        if(updatedPlugins!=null){plugins=updatedPlugins;RefreshData(true);}
        InventoryMessage(session,error,changed);
    }

    async void MessageReceived(object sender, CoreWebView2WebMessageReceivedEventArgs e)
    {
        if(e.Source!=AppOrigin||e.WebMessageAsJson.Length>65536)return;
        try{
            var payload=json.Deserialize<Dictionary<string,object>>(e.WebMessageAsJson);
            string action=(string)payload["action"];
            if(e.WebMessageAsJson.Length>16384 && action!="layoutSave" && action!="layoutExport")return;
            if(action=="modsScan"||action=="modToggle"){
                await ReadExternalMods(action,payload);return;
            }
            if(action=="modPage"){
                object raw;
                if(inGame||!payload.TryGetValue("slug",out raw))return;
                var url=ExternalMods.Page(raw as string);
                if(url!=null)Process.Start(new ProcessStartInfo(url){UseShellExecute=true});
                return;
            }
            if(action=="smartCatalog" || action=="layoutRead" || action=="layoutSave" || action=="layoutImport" || action=="layoutExport"){
                if(inProgress || (int)payload["session"]!=generation || !Ready() || !Valid(selected)){
                    Send(new{layoutError="Check your installation before editing."}); return;
                }
                inProgress=true;
                try{LayoutMessage(action,payload);}
                catch(Exception ex){Send(new{layoutError=ex.Message});}
                finally{inProgress=false;}
                return;
            }
            if(inGame&&(action=="min"||action=="max"||action=="sound"||action=="choose"||action=="browse"||
                action=="mods"||action=="setup"||action=="park"||action=="protocol"))return;
            switch(action){
                case "sound":
#if !MANAGER_TEST
                    try{if((bool)payload["on"]&&signature.IsLoadCompleted)signature.Play();else signature.Stop();}catch(Exception){}
#endif
                    return;
                case "min": WindowState=FormWindowState.Minimized;return;
                case "max":
                    MaximizedBounds=Screen.FromControl(this).WorkingArea;
                    WindowState=WindowState==FormWindowState.Maximized?FormWindowState.Normal:FormWindowState.Maximized;return;
                case "close": if(!installing)Close();return;
            }
            if(inProgress)return;
            if(action=="ready"||action=="scan"||action=="choose"||action=="browse"||action=="mods"||action=="setup"){
                inProgress=true;
                try{
                    Send(new{busy=action});
                    if(action!="ready" && (int)payload["session"]!=generation)throw new IOException("Location changed. Try again.");
                    switch(action){
                        case "ready":case "scan":
                            if(inGame)await ScanOverlay();else await Rescan(action=="scan");
                            break;
                        case "choose":await Activate(targets,targets[(int)payload["id"]],true);break;
                        case "browse":case "mods":await PickLocation(action=="mods",Picker(payload));break;
                        case "setup":await InstallMissing();break;
                    }
                }finally{
                    inProgress=false;Send(new{busy=""});
                }
                if(action=="ready"){
                    if(IsDisposed||Disposing)return;
                    if(inGame)FinishLoading();
                    timer.Start();
                    if(preview>=0 && Ready())Send(new{preview});
#if MANAGER_TEST
                    if(!inGame)await Smoke();
#endif
                }
                return;
            }
            switch(action){
                case "refresh": RefreshData(true);ReadCreations(true);return;
                case "watch":
                    if((int)payload["session"]==generation){
                        watchCreations=(bool)payload["enabled"];
                        if(watchCreations)ReadCreations(true);
                    }
                    return;
                case "latest":
                    bool background=payload.ContainsKey("background")&&(bool)payload["background"];
#if MANAGER_TEST
                    Send(new{latest="v"+version,background});
#else
                    try{ var result=await Latest();Send(new{latest=result.Item1,headline=result.Item2,background}); }
                    catch{ Send(new{updateFailed=true,background}); }
#endif
                    return;
                case "release":
                    Process.Start(ReleaseUrl(payload.ContainsKey("tag")?payload["tag"] as string:null));return;
                case "folder": OpenMods();return;
                case "protocol": SetProtocol((bool)payload["enabled"]);RefreshData(true);return;
                default:break;
            }
            if((int)payload["session"]!=generation || !Ready() || !Valid(selected))
                throw new IOException("Check your installation before editing.");
            if(action.StartsWith("vault",StringComparison.Ordinal) || action.StartsWith("nextbot",StringComparison.Ordinal) ||
               action.StartsWith("controller",StringComparison.Ordinal)){
                inProgress=true;
                try{
                    if(action.StartsWith("vault",StringComparison.Ordinal))StoryMessage(action,payload);
                    else if(action.StartsWith("controller",StringComparison.Ordinal))ControllerMessage(action,payload);
                    else NextbotMessage(action,payload);
                }finally{inProgress=false;}
                return;
            }
            switch(action){
                case "moduleCheck":
                    int idToCheck=(int)payload["id"];
                    if(idToCheck<0 || idToCheck>=MangoStore.ModuleKeys.Length)return;
                    string checkError="";
                    try{Preflight(MangoStore.ModuleKeys.Select((key,index)=>index==idToCheck).ToArray());}
                    catch(Exception issue){checkError=issue.Message;}
                    Send(new{type="moduleCheck",session=generation,id=idToCheck,errorText=checkError});return;
                case "studioViewer":
                    if(!inGame || Conflict(selected))throw new IOException("Check your installation before editing.");
                    int viewer=(int)payload["id"];
                    if(viewer<0||viewer>3)return;
                    Environment.ExitCode=0x4D104+viewer;
                    Close();return;
                case "studioApply":
                    if(!inGame || Conflict(selected))throw new IOException("Check your installation before editing.");
                    var selection=payload["selection"] as string;
                    if(selection!=null&&selection.Length>=3&&(selection[2]=='M'||selection[2]=='R')&&
                       !OutfitDesk.ValidModel(selection,luciaOverlay))throw new IOException("Invalid studio selection.");
                    store.QueueStudio(selection,Process.GetCurrentProcess().Id);
                    Environment.ExitCode=0x4D103;
                    Close();return;
                case "equipInstalled":case "equipKit":
                    if(!inGame || Conflict(selected))throw new IOException("Check your installation before editing.");
                    if(action=="equipInstalled")store.QueueInstalledKit((string)payload["id"],Process.GetCurrentProcess().Id);
                    else QueueGameKit((string)payload["token"],(string)payload["id"]);
                    Environment.ExitCode=0x4D101;
                    Close();return;
                case "overlayReturn":
                    if(!inGame)return;
                    int route=(int)payload["id"];
                    if(route < -1 || route>=MangoStore.ModuleKeys.Length)return;
                    Environment.ExitCode=route<0 ? 0x4D100 : 0x4D110+route;
                    Close();return;
                case "stage":ReadStage(payload);return;
                case "catalog":ReadDesk();return;
                case "park":
                    bool off=(bool)payload["disabled"];
                    if(!off && Conflict(selected))throw new IOException("Resolve the menu conflict first.");
                    installing=inProgress=true;
                    try{
                        var tool=new MangoInstaller(selected.mods);
                        await Task.Run(()=>tool.Park(off,IsRunning));
                        await Activate(targets,selected,false);
                    }finally{installing=inProgress=false;}
                    return;
                case "playDesign":case "design":
                    if(action=="playDesign"&&(!inGame||Conflict(selected)))throw new IOException("Check your installation before editing.");
                    inProgress=true;
                    try{await Design(e.WebMessageAsJson,action=="playDesign");}finally{inProgress=false;}
                    return;
                case "deliver":case "export":case "import":case "pastePack":
                    inProgress=true;
                    try{
                        if(action=="deliver")SaveDesign(payload);
                        else if(action=="export")Export(payload);
                        else PickPack(action=="pastePack",Picker(payload));
                    }finally{ inProgress=false; }
                    return;
                case "confirmImport":ConfirmImport((string)payload["token"],(string)payload["id"]);break;
                case "toggle":store.SetModule((int)payload["slot"],(int)payload["id"],(bool)payload["enabled"]);break;
                case "backup":store.Backup();break;
                case "restore":store.Restore((string)payload["id"]);break;
                case "install":store.InstallPack((string)payload["id"]);break;
                case "deleteCreation":DeleteCreation((string)payload["id"],(string)payload["ticket"]);return;
                case "remove":
                    string removedId=(string)payload["id"];
                    store.RemovePack(removedId);
                    RefreshData(true);
                    Send(new{done=action,id=removedId,session=generation});return;
                default:return;
            }
            RefreshData(true);
            Send(new{done=action});
        }catch(Exception error){
            if(IsDisposed||Disposing)return;
            if(inGame && !overlayLoaded){OverlayLog("initial scan failed",error);Close();return;}
            RefreshData(true);
            Send(new{error=error.Message});
        }
    }
}
