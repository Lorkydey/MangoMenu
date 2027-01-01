using System;
using System.IO;
using System.Globalization;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Security.Cryptography;
using System.Windows.Forms;
using Microsoft.Win32;

// Keep the entry type free of WebView2 fields. JIT-loading the form before
// checking its dependencies can throw before even the first line of Main.
internal static class MangoBootstrap
{
    // Private overlay exit protocol. Keep in sync with src/mango_manager.cpp.
    internal const int Startup = 0x4D102, Files = 0x4D1E3, Runtime = 0x4D1E4, Framework = 0x4D1E5;

    [STAThread] static void Main(string[] args)
    {
        bool overlay=args.Length>0 && args[0]=="--overlay";
        try {
            if(!HasFramework()){Warn(overlay,Framework);return;}
            string bad=CheckFiles(AppDomain.CurrentDomain.BaseDirectory);
            if(bad!=null){Warn(overlay,Files,bad);return;}
            if(!HasRuntime()){Warn(overlay,Runtime);return;}
            Open(args);
        } catch(Exception e) {
            Warn(overlay,IsSdkError(e)?Files:Startup);
        }
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    static void Open(string[] args) { MangoManager.Start(args); }

    static bool HasFramework()
    {
        // The CLR has already launched. Only block an identified older framework,
        // never a managed PC where the registry cannot be queried.
        try {
            using(var hklm=RegistryKey.OpenBaseKey(RegistryHive.LocalMachine,RegistryView.Registry32))
            using(var key=hklm.OpenSubKey(@"SOFTWARE\Microsoft\NET Framework Setup\NDP\v4\Full")){
                object value=key==null?null:key.GetValue("Release");
                return !(value is int) || (int)value>=528040;
            }
        } catch(UnauthorizedAccessException){} catch(System.Security.SecurityException){} catch(IOException){}
        return true;
    }

    // Only the three small WebView2 redistributables are required at startup.
    // Missing preview decoders must never block access to the rest of the app.
    internal static string CheckFiles(string folder)
    {
        using(var reader=new StreamReader(Assembly.GetExecutingAssembly().GetManifestResourceStream("webview-digests.txt")))
        using(var sha=SHA256.Create()){
            for(int i=0;i<3;i++){
                string line=reader.ReadLine();
                if(line==null||line.Length<=65||line[64]!=' ')return "WebView2";
                string file=line.Substring(65);
                try {
                    string path=Path.Combine(folder,file);
                    if(!File.Exists(path) || (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0 ||
                        new FileInfo(path).Length>16*1024*1024)return file;
                    using(var s=File.OpenRead(path)){
                        if(BitConverter.ToString(sha.ComputeHash(s)).Replace("-","")!=line.Substring(0,64))return file;
                    }
                } catch(IOException){return file;}
                  catch(UnauthorizedAccessException){return file;}
                  catch(System.Security.SecurityException){return file;}
            }
        }
        return null;
    }

    [MethodImpl(MethodImplOptions.NoInlining)]
    static bool HasRuntime()
    {
        try {
            return !String.IsNullOrEmpty(Microsoft.Web.WebView2.Core.CoreWebView2Environment.GetAvailableBrowserVersionString(null));
        } catch(Microsoft.Web.WebView2.Core.WebView2RuntimeNotFoundException) {
            return false;
        } catch(Exception e) {
            if(IsSdkError(e))throw;
            return false;
        }
    }

    internal static bool IsSdkError(Exception e)
    {
        for(;e!=null;e=e.InnerException){
            if(e is FileLoadException || e is FileNotFoundException || e is TypeLoadException ||
               e is BadImageFormatException || e is DllNotFoundException || e is EntryPointNotFoundException)return true;
        }
        return false;
    }

    // No browser, profile or language pack is guaranteed to be present yet.
    static string[] Messages(string language)
    {
        switch(language){
        case "fr": return new[]{
            "Fichier absent ou incompatible. Extrais à nouveau tout le dossier « Mango Manager » du ZIP.",
            "Installe ou répare Microsoft Edge WebView2 Runtime, puis rouvre Mango Manager.",
            "Mango Manager nécessite .NET Framework 4.8 ou une version plus récente.",
            "Impossible d’ouvrir Mango Manager. Redémarre l’application ou extrais à nouveau le dossier complet."};
        case "es": return new[]{
            "Falta un archivo o es incompatible. Vuelve a extraer la carpeta «Mango Manager» completa del ZIP.",
            "Instala o repara Microsoft Edge WebView2 Runtime y vuelve a abrir Mango Manager.",
            "Mango Manager requiere .NET Framework 4.8 o posterior.",
            "No se pudo abrir Mango Manager. Reinicia la aplicación o vuelve a extraer la carpeta completa."};
        case "de": return new[]{
            "Eine Datei fehlt oder ist inkompatibel. Entpacke den gesamten Ordner „Mango Manager“ erneut aus der ZIP-Datei.",
            "Installiere oder repariere Microsoft Edge WebView2 Runtime und starte Mango Manager erneut.",
            "Mango Manager benötigt .NET Framework 4.8 oder höher.",
            "Mango Manager konnte nicht geöffnet werden. Starte die App neu oder entpacke den gesamten Ordner erneut."};
        case "pt": return new[]{
            "Arquivo ausente ou incompatível. Extraia novamente a pasta inteira “Mango Manager” do ZIP.",
            "Instale ou repare o Microsoft Edge WebView2 Runtime e abra o Mango Manager novamente.",
            "O Mango Manager requer o .NET Framework 4.8 ou superior.",
            "Não foi possível abrir o Mango Manager. Reinicie o aplicativo ou extraia novamente a pasta completa."};
        case "ru": return new[]{
            "Файл отсутствует или несовместим. Распакуйте всю папку «Mango Manager» из ZIP-архива ещё раз.",
            "Установите или восстановите Microsoft Edge WebView2 Runtime и заново откройте Mango Manager.",
            "Для Mango Manager требуется .NET Framework 4.8 или более поздняя версия.",
            "Не удалось открыть Mango Manager. Перезапустите приложение или заново распакуйте всю папку."};
        case "tr": return new[]{
            "Dosya eksik veya uyumsuz. ZIP içindeki “Mango Manager” klasörünün tamamını yeniden çıkarın.",
            "Microsoft Edge WebView2 Runtime’ı yükleyin veya onarın ve Mango Manager’ı yeniden açın.",
            "Mango Manager için .NET Framework 4.8 veya üzeri gerekir.",
            "Mango Manager açılamadı. Uygulamayı yeniden başlatın veya klasörün tamamını yeniden çıkarın."};
        case "zh": return new[]{
            "文件缺失或不兼容。请重新从 ZIP 压缩包中解压整个“Mango Manager”文件夹。",
            "请安装或修复 Microsoft Edge WebView2 Runtime，然后重新打开 Mango Manager。",
            "Mango Manager 需要 .NET Framework 4.8 或更高版本。",
            "无法打开 Mango Manager。请重启应用或重新解压整个文件夹。"};
        default: return new[]{
            "A file is missing or incompatible. Extract the entire Mango Manager folder from the ZIP again.",
            "Install or repair Microsoft Edge WebView2 Runtime, then reopen Mango Manager.",
            "Mango Manager requires .NET Framework 4.8 or later.",
            "Mango Manager couldn’t start. Restart the app or extract the entire folder again."};
        }
    }

    internal static void Warn(bool overlay,int code,string detail=null)
    {
        Environment.ExitCode=code;
        // Never block a paused game on a desktop modal. The ASI shows its own warning.
        if(overlay)return;
        string[] m=Messages(CultureInfo.CurrentUICulture.TwoLetterISOLanguageName);
        string body=m[code==Files?0:code==Runtime?1:code==Framework?2:3];
        if(!String.IsNullOrEmpty(detail))body=detail+"\n\n"+body;
        if(code==Runtime)body+="\n\ndeveloper.microsoft.com/microsoft-edge/webview2";
        if(code==Framework)body+="\n\ndotnet.microsoft.com/download/dotnet-framework/net48";
        MessageBox.Show(body,"Mango Manager",MessageBoxButtons.OK,MessageBoxIcon.Warning);
    }
}
