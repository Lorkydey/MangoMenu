// Runtime checks only. When ViceHook itself is absent the OS cannot load the
// ASI, so its independent desktop companion handles pre-launch file checks.
#pragma once
#include <cstdint>
#include <string_view>

namespace mango_health {
enum class Issue { None, Build, Natives, ManagerFiles, WebView, Framework, Startup };

template<class Exists>
Issue checkGame(uint32_t build, uint32_t supportedBuild, Exists exists) {
    if(build != supportedBuild) return Issue::Build;
    // Minimal per-frame dependencies only. Optional modules check their own
    // natives on demand. This runs on the script thread after hook startup.
    return exists(0x6471F11FF69D8A77ull) &&   // PLAYER_PED_ID
           exists(0xD1F0E9882BD42914ull) &&   // DOES_ENTITY_EXIST
           exists(0x18AFB44582A4E077ull) &&   // IS_ENTITY_DEAD
           exists(0xB7CB1BED799F158Eull)      // IS_GAMEPLAY_CAM_RENDERING
        ? Issue::None : Issue::Natives;
}

// Manager exit codes are separate from studio, pack and module actions.
constexpr Issue overlayExit(uint32_t code) {
    switch(code){
    case 0x4D102u: return Issue::Startup;
    case 0x4D1E3u: return Issue::ManagerFiles;
    case 0x4D1E4u: return Issue::WebView;
    case 0x4D1E5u:
    case 0x80131700u: return Issue::Framework;
    default: return Issue::None;
    }
}

// Also used before the menu and its locale files are initialized.
inline const char* message(Issue issue, std::string_view code) {
    struct Translation {
        std::string_view code;
        const char* build;
        const char* natives;
        const char* files;
        const char* webview;
        const char* framework;
        const char* startup;
    };
    static constexpr Translation copy[] = {
        {"en-US", "Mango Menu is off. Use story build 1.0.2.1.",
         "Mango Menu is off. Check the game version and ViceHook in Mango Manager.",
         "Extract the full Mango Manager folder beside mods.",
         "Install or repair Microsoft Edge WebView2 Runtime to open Mango Manager.",
         "Install or repair .NET Framework 4.8 to open Mango Manager.",
         "Mango Manager could not start. Open MangoManager.exe in Windows for details."},
        {"fr-FR", "Mango Menu désactivé. Utilise la version 1.0.2.1 du mode histoire.",
         "Mango Menu désactivé. Vérifie le jeu et ViceHook dans Mango Manager.",
         "Extrais le dossier Mango Manager en entier à côté de mods.",
         "Installe ou répare Microsoft Edge WebView2 Runtime pour ouvrir Mango Manager.",
         "Installe ou répare .NET Framework 4.8 pour ouvrir Mango Manager.",
         "Mango Manager ne démarre pas. Ouvre MangoManager.exe sous Windows pour en savoir plus."},
        {"de-DE", "Mango Menu deaktiviert. Verwende den Story-Modus in Version 1.0.2.1.",
         "Mango Menu deaktiviert. Prüfe Spiel und ViceHook in Mango Manager.",
         "Entpacke den ganzen Ordner Mango Manager neben mods.",
         "Installiere oder repariere Microsoft Edge WebView2 Runtime für Mango Manager.",
         "Installiere oder repariere .NET Framework 4.8 für Mango Manager.",
         "Mango Manager startet nicht. Öffne MangoManager.exe unter Windows für Details."},
        {"zh-CN", "Mango Menu 已停用。请使用 1.0.2.1 版故事模式。",
         "Mango Menu 已停用。请在 Mango Manager 中检查游戏和 ViceHook。",
         "请将完整的 Mango Manager 文件夹解压到与 mods 同级的目录。",
         "请安装或修复 Microsoft Edge WebView2 Runtime 以打开 Mango Manager。",
         "请安装或修复 .NET Framework 4.8 以打开 Mango Manager。",
         "Mango Manager 启动失败。请在 Windows 中打开 MangoManager.exe 查看详情。"},
        {"es-MX", "Mango Menu desactivado. Usa el modo historia 1.0.2.1.",
         "Mango Menu desactivado. Revisa el juego y ViceHook en Mango Manager.",
         "Extrae toda la carpeta Mango Manager junto a mods.",
         "Instala o repara Microsoft Edge WebView2 Runtime para abrir Mango Manager.",
         "Instala o repara .NET Framework 4.8 para abrir Mango Manager.",
         "Mango Manager no se inició. Abre MangoManager.exe en Windows para ver los detalles."},
        {"pt-BR", "Mango Menu desativado. Use o modo história 1.0.2.1.",
         "Mango Menu desativado. Verifique o jogo e o ViceHook no Mango Manager.",
         "Extraia a pasta Mango Manager completa ao lado de mods.",
         "Instale ou repare o Microsoft Edge WebView2 Runtime para abrir o Mango Manager.",
         "Instale ou repare o .NET Framework 4.8 para abrir o Mango Manager.",
         "O Mango Manager não iniciou. Abra MangoManager.exe no Windows para ver os detalhes."},
        {"ru-RU", "Mango Menu отключено. Нужна версия 1.0.2.1 сюжетного режима.",
         "Mango Menu отключено. Проверьте игру и ViceHook в Mango Manager.",
         "Извлеките всю папку Mango Manager рядом с mods.",
         "Для Mango Manager установите или восстановите Microsoft Edge WebView2 Runtime.",
         "Для Mango Manager установите или восстановите .NET Framework 4.8.",
         "Не удалось запустить Mango Manager. Откройте MangoManager.exe в Windows для подробностей."},
        {"tr-TR", "Mango Menu kapalı. Hikâye modunun 1.0.2.1 sürümünü kullan.",
         "Mango Menu kapalı. Oyunu ve ViceHook'u Mango Manager ile kontrol et.",
         "Mango Manager klasörünün tamamını mods klasörünün yanına çıkar.",
         "Mango Manager için Microsoft Edge WebView2 Runtime'ı yükle veya onar.",
         "Mango Manager için .NET Framework 4.8'i yükle veya onar.",
         "Mango Manager başlatılamadı. Ayrıntılar için Windows'ta MangoManager.exe dosyasını aç."}
    };
    auto row = &copy[0];
    for(const auto& item : copy) if(item.code == code) { row = &item; break; }
    switch(issue){
    case Issue::Build: return row->build;
    case Issue::Natives: return row->natives;
    case Issue::ManagerFiles: return row->files;
    case Issue::WebView: return row->webview;
    case Issue::Framework: return row->framework;
    case Issue::Startup: return row->startup;
    default: return "";
    }
}
} // namespace mango_health
