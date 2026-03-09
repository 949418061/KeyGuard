#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <algorithm>

namespace
{
    constexpr UINT kTrayIconId = 1;
    constexpr UINT kTrayCallbackMessage = WM_APP + 1;
    constexpr UINT kHotkeyId = 1;
    constexpr UINT kUnlockWindowMs = 2000;

    enum class Language
    {
        Auto,
        Zh,
        En,
        Ja,
        Ko
    };

    enum class StringId
    {
        AppName,
        Locked,
        Unlocked,
        MenuLock,
        MenuUnlock,
        MenuExit,
        MenuLockKeyboard,
        MenuLockMouse,
        MenuLockVolume,
        MenuLockPrintScreen,
        MenuLockCtrlAltDel,
        MenuRunAtStartup,
        MenuOpenSettings,
        MenuLanguage,
        MenuLangAuto,
        MenuLangZh,
        MenuLangEn,
        MenuLangJa,
        MenuLangKo,
        MenuHotkeyHint,
        SettingsTitle,
        SettingsLockOptions,
        SettingsHotkey,
        SettingsHotkeyLabel,
        SettingsGeneral,
        SettingsLanguage,
        SettingsStartup,
        SettingsApply,
        SettingsClose,
        SettingsOpenIni
    };

    struct Hotkey
    {
        bool ctrl = true;
        bool alt = true;
        bool shift = false;
        bool win = false;
        UINT vk = 'K';
    };

    HINSTANCE g_instance = nullptr;
    HWND g_window = nullptr;
    HWND g_overlay = nullptr;
    HHOOK g_keyboardHook = nullptr;
    HHOOK g_mouseHook = nullptr;
    HWND g_settingsWindow = nullptr;
    HWND g_settingsLockGroup = nullptr;
    HWND g_settingsHotkeyGroup = nullptr;
    HWND g_settingsGeneralGroup = nullptr;
    HWND g_settingsLockKeyboard = nullptr;
    HWND g_settingsLockMouse = nullptr;
    HWND g_settingsLockVolume = nullptr;
    HWND g_settingsLockPrintScreen = nullptr;
    HWND g_settingsStartup = nullptr;
    HWND g_settingsHotkeyLabel = nullptr;
    HWND g_settingsHotkeyEdit = nullptr;
    WNDPROC g_settingsHotkeyEditProc = nullptr;
    HWND g_settingsLanguageLabel = nullptr;
    HWND g_settingsLanguageCombo = nullptr;
    HWND g_settingsApplyButton = nullptr;
    HWND g_settingsCloseButton = nullptr;
    HWND g_settingsOpenIniButton = nullptr;
    bool g_locked = false;
    bool g_lockKeyboard = true;
    bool g_lockMouse = true;
    bool g_lockVolume = true;
    bool g_lockPrintScreen = true;
    bool g_lockCtrlAltDel = false;
    bool g_runAtStartup = false;
    bool g_captureHotkey = false;
    bool g_ctrlDown = false;
    bool g_altDown = false;
    bool g_shiftDown = false;
    bool g_winDown = false;
    bool g_pendingUnlock = false;
    DWORD g_lastHotkeyTick = 0;
    Language g_language = Language::Auto;
    Hotkey g_hotkey;
    std::wstring g_iniPath;

    std::map<StringId, std::map<Language, std::wstring>> g_strings = {
        { StringId::AppName, {
            { Language::Zh, L"键鼠防误触" },
            { Language::En, L"KeyGuard" },
            { Language::Ja, L"キーボード・マウスガード" },
            { Language::Ko, L"키보드·마우스 보호" }
        } },
        { StringId::Locked, {
            { Language::Zh, L"已锁定" },
            { Language::En, L"Locked" },
            { Language::Ja, L"ロック中" },
            { Language::Ko, L"잠김" }
        } },
        { StringId::Unlocked, {
            { Language::Zh, L"已解锁" },
            { Language::En, L"Unlocked" },
            { Language::Ja, L"解除" },
            { Language::Ko, L"해제" }
        } },
        { StringId::MenuLock, {
            { Language::Zh, L"锁定" },
            { Language::En, L"Lock" },
            { Language::Ja, L"ロック" },
            { Language::Ko, L"잠금" }
        } },
        { StringId::MenuUnlock, {
            { Language::Zh, L"解锁" },
            { Language::En, L"Unlock" },
            { Language::Ja, L"解除" },
            { Language::Ko, L"해제" }
        } },
        { StringId::MenuExit, {
            { Language::Zh, L"退出" },
            { Language::En, L"Exit" },
            { Language::Ja, L"終了" },
            { Language::Ko, L"종료" }
        } },
        { StringId::MenuLockKeyboard, {
            { Language::Zh, L"锁定键盘" },
            { Language::En, L"Lock keyboard" },
            { Language::Ja, L"キーボードをロック" },
            { Language::Ko, L"키보드 잠금" }
        } },
        { StringId::MenuLockMouse, {
            { Language::Zh, L"锁定鼠标" },
            { Language::En, L"Lock mouse" },
            { Language::Ja, L"マウスをロック" },
            { Language::Ko, L"마우스 잠금" }
        } },
        { StringId::MenuLockVolume, {
            { Language::Zh, L"锁定音量键" },
            { Language::En, L"Lock volume keys" },
            { Language::Ja, L"音量キーをロック" },
            { Language::Ko, L"볼륨 키 잠금" }
        } },
        { StringId::MenuLockPrintScreen, {
            { Language::Zh, L"锁定截屏键" },
            { Language::En, L"Lock PrintScreen" },
            { Language::Ja, L"PrintScreenをロック" },
            { Language::Ko, L"PrintScreen 잠금" }
        } },
        { StringId::MenuLockCtrlAltDel, {
            { Language::Zh, L"锁定Ctrl+Alt+Del(不可用)" },
            { Language::En, L"Lock Ctrl+Alt+Del (not supported)" },
            { Language::Ja, L"Ctrl+Alt+Delをロック(不可)" },
            { Language::Ko, L"Ctrl+Alt+Del 잠금(불가)" }
        } },
        { StringId::MenuRunAtStartup, {
            { Language::Zh, L"开机启动" },
            { Language::En, L"Run at startup" },
            { Language::Ja, L"スタートアップ" },
            { Language::Ko, L"시작 시 실행" }
        } },
        { StringId::MenuOpenSettings, {
            { Language::Zh, L"打开设置" },
            { Language::En, L"Open settings" },
            { Language::Ja, L"設定を開く" },
            { Language::Ko, L"설정 열기" }
        } },
        { StringId::MenuLanguage, {
            { Language::Zh, L"语言" },
            { Language::En, L"Language" },
            { Language::Ja, L"言語" },
            { Language::Ko, L"언어" }
        } },
        { StringId::MenuLangAuto, {
            { Language::Zh, L"跟随系统" },
            { Language::En, L"Auto" },
            { Language::Ja, L"自動" },
            { Language::Ko, L"자동" }
        } },
        { StringId::MenuLangZh, {
            { Language::Zh, L"中文" },
            { Language::En, L"Chinese" },
            { Language::Ja, L"中国語" },
            { Language::Ko, L"중국어" }
        } },
        { StringId::MenuLangEn, {
            { Language::Zh, L"英文" },
            { Language::En, L"English" },
            { Language::Ja, L"英語" },
            { Language::Ko, L"영어" }
        } },
        { StringId::MenuLangJa, {
            { Language::Zh, L"日文" },
            { Language::En, L"Japanese" },
            { Language::Ja, L"日本語" },
            { Language::Ko, L"일본어" }
        } },
        { StringId::MenuLangKo, {
            { Language::Zh, L"韩文" },
            { Language::En, L"Korean" },
            { Language::Ja, L"韓国語" },
            { Language::Ko, L"한국어" }
        } },
        { StringId::MenuHotkeyHint, {
            { Language::Zh, L"解锁需连续按两次" },
            { Language::En, L"Press twice to unlock" },
            { Language::Ja, L"2回で解除" },
            { Language::Ko, L"두 번 눌러 해제" }
        } },
        { StringId::SettingsTitle, {
            { Language::Zh, L"设置" },
            { Language::En, L"Settings" },
            { Language::Ja, L"設定" },
            { Language::Ko, L"설정" }
        } },
        { StringId::SettingsLockOptions, {
            { Language::Zh, L"锁定选项" },
            { Language::En, L"Lock options" },
            { Language::Ja, L"ロック設定" },
            { Language::Ko, L"잠금 옵션" }
        } },
        { StringId::SettingsHotkey, {
            { Language::Zh, L"热键" },
            { Language::En, L"Hotkey" },
            { Language::Ja, L"ホットキー" },
            { Language::Ko, L"단축키" }
        } },
        { StringId::SettingsHotkeyLabel, {
            { Language::Zh, L"组合键" },
            { Language::En, L"Shortcut" },
            { Language::Ja, L"ショートカット" },
            { Language::Ko, L"바로가기" }
        } },
        { StringId::SettingsGeneral, {
            { Language::Zh, L"常规" },
            { Language::En, L"General" },
            { Language::Ja, L"一般" },
            { Language::Ko, L"일반" }
        } },
        { StringId::SettingsLanguage, {
            { Language::Zh, L"语言" },
            { Language::En, L"Language" },
            { Language::Ja, L"言語" },
            { Language::Ko, L"언어" }
        } },
        { StringId::SettingsStartup, {
            { Language::Zh, L"开机启动" },
            { Language::En, L"Run at startup" },
            { Language::Ja, L"スタートアップ" },
            { Language::Ko, L"시작 시 실행" }
        } },
        { StringId::SettingsApply, {
            { Language::Zh, L"应用" },
            { Language::En, L"Apply" },
            { Language::Ja, L"適用" },
            { Language::Ko, L"적용" }
        } },
        { StringId::SettingsClose, {
            { Language::Zh, L"关闭" },
            { Language::En, L"Close" },
            { Language::Ja, L"閉じる" },
            { Language::Ko, L"닫기" }
        } },
        { StringId::SettingsOpenIni, {
            { Language::Zh, L"打开配置文件" },
            { Language::En, L"Open config" },
            { Language::Ja, L"設定ファイルを開く" },
            { Language::Ko, L"설정 파일 열기" }
        } }
    };

    std::wstring ToLower(std::wstring value)
    {
        std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
        return value;
    }

    Language ResolveLanguage(Language requested)
    {
        if (requested != Language::Auto)
        {
            return requested;
        }

        LANGID lang = GetUserDefaultUILanguage();
        switch (PRIMARYLANGID(lang))
        {
        case LANG_CHINESE:
            return Language::Zh;
        case LANG_JAPANESE:
            return Language::Ja;
        case LANG_KOREAN:
            return Language::Ko;
        default:
            return Language::En;
        }
    }

    std::wstring GetString(StringId id)
    {
        Language lang = ResolveLanguage(g_language);
        auto it = g_strings.find(id);
        if (it == g_strings.end())
        {
            return L"";
        }
        auto lit = it->second.find(lang);
        if (lit != it->second.end())
        {
            return lit->second;
        }
        auto fallback = it->second.find(Language::En);
        if (fallback != it->second.end())
        {
            return fallback->second;
        }
        return L"";
    }

    std::wstring GetExecutableDir()
    {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring full(path);
        size_t pos = full.find_last_of(L"\\/");
        if (pos != std::wstring::npos)
        {
            return full.substr(0, pos);
        }
        return full;
    }

    std::wstring GetIniPath()
    {
        return GetExecutableDir() + L"\\KeyGuard.ini";
    }

    std::wstring ReadIniString(const std::wstring& section, const std::wstring& key, const std::wstring& defaultValue)
    {
        wchar_t buffer[256] = {};
        GetPrivateProfileStringW(section.c_str(), key.c_str(), defaultValue.c_str(), buffer, 256, g_iniPath.c_str());
        return buffer;
    }

    void WriteIniString(const std::wstring& section, const std::wstring& key, const std::wstring& value)
    {
        WritePrivateProfileStringW(section.c_str(), key.c_str(), value.c_str(), g_iniPath.c_str());
    }

    bool ReadIniBool(const std::wstring& section, const std::wstring& key, bool defaultValue)
    {
        return ReadIniString(section, key, defaultValue ? L"1" : L"0") == L"1";
    }

    void WriteIniBool(const std::wstring& section, const std::wstring& key, bool value)
    {
        WriteIniString(section, key, value ? L"1" : L"0");
    }

    std::wstring HotkeyToString(const Hotkey& hotkey)
    {
        std::wstringstream ss;
        if (hotkey.ctrl)
        {
            ss << L"Ctrl+";
        }
        if (hotkey.alt)
        {
            ss << L"Alt+";
        }
        if (hotkey.shift)
        {
            ss << L"Shift+";
        }
        if (hotkey.win)
        {
            ss << L"Win+";
        }
        wchar_t name[64] = {};
        UINT scan = MapVirtualKeyW(hotkey.vk, MAPVK_VK_TO_VSC) << 16;
        GetKeyNameTextW(scan, name, 64);
        if (wcslen(name) == 0)
        {
            name[0] = static_cast<wchar_t>(hotkey.vk);
            name[1] = 0;
        }
        ss << name;
        return ss.str();
    }

    UINT StringToVk(const std::wstring& token)
    {
        if (token.empty())
        {
            return 0;
        }
        if (token.size() == 1)
        {
            return static_cast<UINT>(towupper(token[0]));
        }
        if (token == L"F1") return VK_F1;
        if (token == L"F2") return VK_F2;
        if (token == L"F3") return VK_F3;
        if (token == L"F4") return VK_F4;
        if (token == L"F5") return VK_F5;
        if (token == L"F6") return VK_F6;
        if (token == L"F7") return VK_F7;
        if (token == L"F8") return VK_F8;
        if (token == L"F9") return VK_F9;
        if (token == L"F10") return VK_F10;
        if (token == L"F11") return VK_F11;
        if (token == L"F12") return VK_F12;
        return 0;
    }

    Hotkey ParseHotkey(const std::wstring& value)
    {
        Hotkey hotkey;
        std::wstring temp = value;
        std::wstring token;
        std::wstringstream ss(temp);
        std::vector<std::wstring> tokens;
        while (std::getline(ss, token, L'+'))
        {
            tokens.push_back(ToLower(token));
        }
        hotkey.ctrl = std::find(tokens.begin(), tokens.end(), L"ctrl") != tokens.end();
        hotkey.alt = std::find(tokens.begin(), tokens.end(), L"alt") != tokens.end();
        hotkey.shift = std::find(tokens.begin(), tokens.end(), L"shift") != tokens.end();
        hotkey.win = std::find(tokens.begin(), tokens.end(), L"win") != tokens.end();

        for (const auto& item : tokens)
        {
            if (item == L"ctrl" || item == L"alt" || item == L"shift" || item == L"win")
            {
                continue;
            }
            std::wstring upper = item;
            std::transform(upper.begin(), upper.end(), upper.begin(), ::towupper);
            UINT vk = StringToVk(upper);
            if (vk != 0)
            {
                hotkey.vk = vk;
                break;
            }
        }
        return hotkey;
    }

    void LoadSettings()
    {
        g_iniPath = GetIniPath();
        g_lockKeyboard = ReadIniBool(L"Lock", L"Keyboard", true);
        g_lockMouse = ReadIniBool(L"Lock", L"Mouse", true);
        g_lockVolume = ReadIniBool(L"Lock", L"VolumeKeys", true);
        g_lockPrintScreen = ReadIniBool(L"Lock", L"PrintScreen", true);
        g_lockCtrlAltDel = ReadIniBool(L"Lock", L"CtrlAltDel", false);
        g_runAtStartup = ReadIniBool(L"General", L"RunAtStartup", false);

        std::wstring lang = ToLower(ReadIniString(L"General", L"Language", L"auto"));
        if (lang == L"zh") g_language = Language::Zh;
        else if (lang == L"en") g_language = Language::En;
        else if (lang == L"ja") g_language = Language::Ja;
        else if (lang == L"ko") g_language = Language::Ko;
        else g_language = Language::Auto;

        std::wstring hotkey = ReadIniString(L"Hotkey", L"Toggle", L"Ctrl+Alt+K");
        g_hotkey = ParseHotkey(hotkey);
    }

    void SaveSettings()
    {
        WriteIniBool(L"Lock", L"Keyboard", g_lockKeyboard);
        WriteIniBool(L"Lock", L"Mouse", g_lockMouse);
        WriteIniBool(L"Lock", L"VolumeKeys", g_lockVolume);
        WriteIniBool(L"Lock", L"PrintScreen", g_lockPrintScreen);
        WriteIniBool(L"Lock", L"CtrlAltDel", g_lockCtrlAltDel);
        WriteIniBool(L"General", L"RunAtStartup", g_runAtStartup);

        std::wstring lang;
        switch (g_language)
        {
        case Language::Zh: lang = L"zh"; break;
        case Language::En: lang = L"en"; break;
        case Language::Ja: lang = L"ja"; break;
        case Language::Ko: lang = L"ko"; break;
        default: lang = L"auto"; break;
        }
        WriteIniString(L"General", L"Language", lang);
        WriteIniString(L"Hotkey", L"Toggle", HotkeyToString(g_hotkey));
    }

    void UpdateRunAtStartup()
    {
        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
        {
            return;
        }
        wchar_t exePath[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        if (g_runAtStartup)
        {
            RegSetValueExW(key, L"KeyGuard", 0, REG_SZ, reinterpret_cast<const BYTE*>(exePath), static_cast<DWORD>((wcslen(exePath) + 1) * sizeof(wchar_t)));
        }
        else
        {
            RegDeleteValueW(key, L"KeyGuard");
        }
        RegCloseKey(key);
    }

    bool IsVolumeKey(DWORD vkCode)
    {
        return vkCode == VK_VOLUME_MUTE || vkCode == VK_VOLUME_UP || vkCode == VK_VOLUME_DOWN;
    }

    bool IsPrintScreenKey(DWORD vkCode)
    {
        return vkCode == VK_SNAPSHOT;
    }

    bool IsModifierKey(UINT vk)
    {
        return vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN;
    }

    Hotkey BuildHotkeyFromState(UINT vk)
    {
        Hotkey hotkey;
        hotkey.vk = vk;
        hotkey.ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        hotkey.alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        hotkey.shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        hotkey.win = (GetAsyncKeyState(VK_LWIN) & 0x8000) != 0 || (GetAsyncKeyState(VK_RWIN) & 0x8000) != 0;
        return hotkey;
    }

    void UpdateModifierState(DWORD vkCode, bool down)
    {
        switch (vkCode)
        {
        case VK_CONTROL:
        case VK_LCONTROL:
        case VK_RCONTROL:
            g_ctrlDown = down;
            break;
        case VK_MENU:
        case VK_LMENU:
        case VK_RMENU:
            g_altDown = down;
            break;
        case VK_SHIFT:
        case VK_LSHIFT:
        case VK_RSHIFT:
            g_shiftDown = down;
            break;
        case VK_LWIN:
        case VK_RWIN:
            g_winDown = down;
            break;
        default:
            break;
        }
    }

    bool IsHotkeyPressed(DWORD vkCode)
    {
        if (vkCode != g_hotkey.vk)
        {
            return false;
        }
        if (g_hotkey.ctrl && !g_ctrlDown) return false;
        if (!g_hotkey.ctrl && g_ctrlDown) return false;
        if (g_hotkey.alt && !g_altDown) return false;
        if (!g_hotkey.alt && g_altDown) return false;
        if (g_hotkey.shift && !g_shiftDown) return false;
        if (!g_hotkey.shift && g_shiftDown) return false;
        if (g_hotkey.win && !g_winDown) return false;
        if (!g_hotkey.win && g_winDown) return false;
        return true;
    }

    void ShowOverlay(bool show)
    {
        if (!g_overlay)
        {
            return;
        }
        ShowWindow(g_overlay, show ? SW_SHOWNOACTIVATE : SW_HIDE);
    }

    void UpdateOverlayText()
    {
        if (!g_overlay)
        {
            return;
        }
        InvalidateRect(g_overlay, nullptr, TRUE);
    }

    void SetLocked(bool locked)
    {
        if (g_locked == locked)
        {
            return;
        }
        g_locked = locked;
        g_pendingUnlock = false;
        g_lastHotkeyTick = 0;
        g_ctrlDown = false;
        g_altDown = false;
        g_shiftDown = false;
        g_winDown = false;
        ShowOverlay(locked);
        UpdateOverlayText();

        if (locked)
        {
            if (!g_keyboardHook)
            {
                g_keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, [](int code, WPARAM wParam, LPARAM lParam) -> LRESULT
                {
                    if (code == HC_ACTION)
                    {
                        auto* info = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
                        if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)
                        {
                            UpdateModifierState(info->vkCode, true);
                            if (IsHotkeyPressed(info->vkCode))
                            {
                                DWORD now = GetTickCount();
                                if (g_pendingUnlock && (now - g_lastHotkeyTick <= kUnlockWindowMs))
                                {
                                    PostMessageW(g_window, WM_APP + 2, 0, 0);
                                }
                                else
                                {
                                    g_pendingUnlock = true;
                                    g_lastHotkeyTick = now;
                                }
                                return 1;
                            }
                            if (!g_lockKeyboard)
                            {
                                if (g_lockVolume && IsVolumeKey(info->vkCode))
                                {
                                    return 1;
                                }
                                if (g_lockPrintScreen && IsPrintScreenKey(info->vkCode))
                                {
                                    return 1;
                                }
                                return CallNextHookEx(g_keyboardHook, code, wParam, lParam);
                            }
                            return 1;
                        }
                        if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP)
                        {
                            UpdateModifierState(info->vkCode, false);
                            if (IsHotkeyPressed(info->vkCode))
                            {
                                return 1;
                            }
                        }
                        return g_lockKeyboard ? 1 : CallNextHookEx(g_keyboardHook, code, wParam, lParam);
                    }
                    return CallNextHookEx(g_keyboardHook, code, wParam, lParam);
                }, g_instance, 0);
            }
            if (!g_mouseHook)
            {
                g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, [](int code, WPARAM wParam, LPARAM lParam) -> LRESULT
                {
                    if (code == HC_ACTION && g_lockMouse)
                    {
                        return 1;
                    }
                    return CallNextHookEx(g_mouseHook, code, wParam, lParam);
                }, g_instance, 0);
            }
        }
        else
        {
            if (g_keyboardHook)
            {
                UnhookWindowsHookEx(g_keyboardHook);
                g_keyboardHook = nullptr;
            }
            if (g_mouseHook)
            {
                UnhookWindowsHookEx(g_mouseHook);
                g_mouseHook = nullptr;
            }
        }

        PostMessageW(g_window, WM_APP + 3, 0, 0);
    }

    void ToggleLocked()
    {
        if (!g_locked)
        {
            SetLocked(true);
            return;
        }
        DWORD now = GetTickCount();
        if (g_pendingUnlock && (now - g_lastHotkeyTick <= kUnlockWindowMs))
        {
            SetLocked(false);
        }
        else
        {
            g_pendingUnlock = true;
            g_lastHotkeyTick = now;
        }
    }

    void RegisterHotkeyIfNeeded()
    {
        UnregisterHotKey(g_window, kHotkeyId);
        if (!g_locked)
        {
            UINT modifiers = 0;
            if (g_hotkey.ctrl) modifiers |= MOD_CONTROL;
            if (g_hotkey.alt) modifiers |= MOD_ALT;
            if (g_hotkey.shift) modifiers |= MOD_SHIFT;
            if (g_hotkey.win) modifiers |= MOD_WIN;
            RegisterHotKey(g_window, kHotkeyId, modifiers, g_hotkey.vk);
        }
    }

    void UpdateTray()
    {
        NOTIFYICONDATAW data = {};
        data.cbSize = sizeof(data);
        data.hWnd = g_window;
        data.uID = kTrayIconId;
        data.uFlags = NIF_TIP | NIF_ICON;
        data.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        std::wstring tip = GetString(StringId::AppName) + L" - " + (g_locked ? GetString(StringId::Locked) : GetString(StringId::Unlocked));
        wcsncpy_s(data.szTip, tip.c_str(), _TRUNCATE);
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }

    void UpdateSettingsWindowText()
    {
        if (!g_settingsWindow)
        {
            return;
        }

        SetWindowTextW(g_settingsWindow, GetString(StringId::SettingsTitle).c_str());
        SetWindowTextW(g_settingsLockGroup, GetString(StringId::SettingsLockOptions).c_str());
        SetWindowTextW(g_settingsHotkeyGroup, GetString(StringId::SettingsHotkey).c_str());
        SetWindowTextW(g_settingsGeneralGroup, GetString(StringId::SettingsGeneral).c_str());
        SetWindowTextW(g_settingsHotkeyLabel, GetString(StringId::SettingsHotkeyLabel).c_str());
        SetWindowTextW(g_settingsLanguageLabel, GetString(StringId::SettingsLanguage).c_str());
        SetWindowTextW(g_settingsLockKeyboard, GetString(StringId::MenuLockKeyboard).c_str());
        SetWindowTextW(g_settingsLockMouse, GetString(StringId::MenuLockMouse).c_str());
        SetWindowTextW(g_settingsLockVolume, GetString(StringId::MenuLockVolume).c_str());
        SetWindowTextW(g_settingsLockPrintScreen, GetString(StringId::MenuLockPrintScreen).c_str());
        SetWindowTextW(g_settingsStartup, GetString(StringId::SettingsStartup).c_str());
        SetWindowTextW(g_settingsApplyButton, GetString(StringId::SettingsApply).c_str());
        SetWindowTextW(g_settingsCloseButton, GetString(StringId::SettingsClose).c_str());
        SetWindowTextW(g_settingsOpenIniButton, GetString(StringId::SettingsOpenIni).c_str());
    }

    void RefreshSettingsWindow()
    {
        if (!g_settingsWindow)
        {
            return;
        }

        SendMessageW(g_settingsLockKeyboard, BM_SETCHECK, g_lockKeyboard ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g_settingsLockMouse, BM_SETCHECK, g_lockMouse ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g_settingsLockVolume, BM_SETCHECK, g_lockVolume ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g_settingsLockPrintScreen, BM_SETCHECK, g_lockPrintScreen ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g_settingsStartup, BM_SETCHECK, g_runAtStartup ? BST_CHECKED : BST_UNCHECKED, 0);
        SetWindowTextW(g_settingsHotkeyEdit, HotkeyToString(g_hotkey).c_str());

        int count = static_cast<int>(SendMessageW(g_settingsLanguageCombo, CB_GETCOUNT, 0, 0));
        for (int i = 0; i < count; ++i)
        {
            auto data = static_cast<Language>(SendMessageW(g_settingsLanguageCombo, CB_GETITEMDATA, i, 0));
            if (data == g_language)
            {
                SendMessageW(g_settingsLanguageCombo, CB_SETCURSEL, i, 0);
                break;
            }
        }

        UpdateSettingsWindowText();
    }

    void ApplySettingsFromWindow()
    {
        g_lockKeyboard = SendMessageW(g_settingsLockKeyboard, BM_GETCHECK, 0, 0) == BST_CHECKED;
        g_lockMouse = SendMessageW(g_settingsLockMouse, BM_GETCHECK, 0, 0) == BST_CHECKED;
        g_lockVolume = SendMessageW(g_settingsLockVolume, BM_GETCHECK, 0, 0) == BST_CHECKED;
        g_lockPrintScreen = SendMessageW(g_settingsLockPrintScreen, BM_GETCHECK, 0, 0) == BST_CHECKED;
        g_runAtStartup = SendMessageW(g_settingsStartup, BM_GETCHECK, 0, 0) == BST_CHECKED;

        int selected = static_cast<int>(SendMessageW(g_settingsLanguageCombo, CB_GETCURSEL, 0, 0));
        if (selected >= 0)
        {
            g_language = static_cast<Language>(SendMessageW(g_settingsLanguageCombo, CB_GETITEMDATA, selected, 0));
        }

        wchar_t buffer[128] = {};
        GetWindowTextW(g_settingsHotkeyEdit, buffer, 128);
        g_hotkey = ParseHotkey(buffer);

        SaveSettings();
        UpdateRunAtStartup();
        UpdateTray();
        UpdateOverlayText();
        RegisterHotkeyIfNeeded();
        RefreshSettingsWindow();
    }

    HMENU BuildTrayMenu()
    {
        HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, 1001, g_locked ? GetString(StringId::MenuUnlock).c_str() : GetString(StringId::MenuLock).c_str());
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING | (g_lockKeyboard ? MF_CHECKED : 0), 1002, GetString(StringId::MenuLockKeyboard).c_str());
        AppendMenuW(menu, MF_STRING | (g_lockMouse ? MF_CHECKED : 0), 1003, GetString(StringId::MenuLockMouse).c_str());
        AppendMenuW(menu, MF_STRING | (g_lockVolume ? MF_CHECKED : 0), 1004, GetString(StringId::MenuLockVolume).c_str());
        AppendMenuW(menu, MF_STRING | (g_lockPrintScreen ? MF_CHECKED : 0), 1005, GetString(StringId::MenuLockPrintScreen).c_str());
        AppendMenuW(menu, MF_STRING | MF_GRAYED | (g_lockCtrlAltDel ? MF_CHECKED : 0), 1006, GetString(StringId::MenuLockCtrlAltDel).c_str());
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING | (g_runAtStartup ? MF_CHECKED : 0), 1007, GetString(StringId::MenuRunAtStartup).c_str());
        AppendMenuW(menu, MF_STRING, 1008, GetString(StringId::MenuOpenSettings).c_str());

        HMENU langMenu = CreatePopupMenu();
        AppendMenuW(langMenu, MF_STRING | (g_language == Language::Auto ? MF_CHECKED : 0), 2001, GetString(StringId::MenuLangAuto).c_str());
        AppendMenuW(langMenu, MF_STRING | (g_language == Language::Zh ? MF_CHECKED : 0), 2002, GetString(StringId::MenuLangZh).c_str());
        AppendMenuW(langMenu, MF_STRING | (g_language == Language::En ? MF_CHECKED : 0), 2003, GetString(StringId::MenuLangEn).c_str());
        AppendMenuW(langMenu, MF_STRING | (g_language == Language::Ja ? MF_CHECKED : 0), 2004, GetString(StringId::MenuLangJa).c_str());
        AppendMenuW(langMenu, MF_STRING | (g_language == Language::Ko ? MF_CHECKED : 0), 2005, GetString(StringId::MenuLangKo).c_str());
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(langMenu), GetString(StringId::MenuLanguage).c_str());

        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, 1009, GetString(StringId::MenuExit).c_str());
        return menu;
    }

    void ShowTrayMenu()
    {
        HMENU menu = BuildTrayMenu();
        POINT pt = {};
        GetCursorPos(&pt);
        SetForegroundWindow(g_window);
        TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, g_window, nullptr);
        DestroyMenu(menu);
    }

    void ShowNotification(const std::wstring& text)
    {
        NOTIFYICONDATAW data = {};
        data.cbSize = sizeof(data);
        data.hWnd = g_window;
        data.uID = kTrayIconId;
        data.uFlags = NIF_INFO;
        wcsncpy_s(data.szInfoTitle, GetString(StringId::AppName).c_str(), _TRUNCATE);
        wcsncpy_s(data.szInfo, text.c_str(), _TRUNCATE);
        data.dwInfoFlags = NIIF_INFO;
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }

    void OpenSettingsFile()
    {
        ShellExecuteW(nullptr, L"open", g_iniPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    LRESULT CALLBACK HotkeyEditProc(HWND editHwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_SETFOCUS:
            g_captureHotkey = true;
            break;
        case WM_KILLFOCUS:
            g_captureHotkey = false;
            break;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        {
            if (!g_captureHotkey)
            {
                break;
            }
            UINT vk = static_cast<UINT>(wParam);
            if (vk == VK_ESCAPE)
            {
                SetWindowTextW(editHwnd, HotkeyToString(g_hotkey).c_str());
                return 0;
            }
            if (IsModifierKey(vk))
            {
                return 0;
            }
            Hotkey captured = BuildHotkeyFromState(vk);
            if (!(captured.ctrl || captured.alt || captured.shift || captured.win))
            {
                return 0;
            }
            SetWindowTextW(editHwnd, HotkeyToString(captured).c_str());
            return 0;
        }
        default:
            break;
        }
        return CallWindowProcW(g_settingsHotkeyEditProc, editHwnd, msg, wParam, lParam);
    }

    void EnsureSettingsWindow()
    {
        if (g_settingsWindow)
        {
            return;
        }

        const wchar_t* className = L"KeyGuardSettings";
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.hInstance = g_instance;
        wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> LRESULT
        {
            switch (msg)
            {
            case WM_CREATE:
            {
                g_settingsWindow = hwnd;

                g_settingsLockGroup = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                    12, 10, 360, 120, hwnd, nullptr, g_instance, nullptr);
                g_settingsLockKeyboard = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                    24, 32, 160, 20, hwnd, reinterpret_cast<HMENU>(3001), g_instance, nullptr);
                g_settingsLockMouse = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                    24, 56, 160, 20, hwnd, reinterpret_cast<HMENU>(3002), g_instance, nullptr);
                g_settingsLockVolume = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                    24, 80, 160, 20, hwnd, reinterpret_cast<HMENU>(3003), g_instance, nullptr);
                g_settingsLockPrintScreen = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                    24, 104, 200, 20, hwnd, reinterpret_cast<HMENU>(3004), g_instance, nullptr);

                g_settingsHotkeyGroup = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                    12, 138, 360, 70, hwnd, nullptr, g_instance, nullptr);
                g_settingsHotkeyLabel = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE,
                    24, 162, 80, 20, hwnd, nullptr, g_instance, nullptr);
                g_settingsHotkeyEdit = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL | ES_READONLY,
                    110, 158, 200, 22, hwnd, reinterpret_cast<HMENU>(3005), g_instance, nullptr);
                g_settingsHotkeyEditProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
                    g_settingsHotkeyEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(HotkeyEditProc)));

                g_settingsGeneralGroup = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                    12, 216, 360, 100, hwnd, nullptr, g_instance, nullptr);
                g_settingsLanguageLabel = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE,
                    24, 242, 80, 20, hwnd, nullptr, g_instance, nullptr);
                g_settingsLanguageCombo = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                    110, 238, 200, 200, hwnd, reinterpret_cast<HMENU>(3006), g_instance, nullptr);
                g_settingsStartup = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                    24, 270, 160, 20, hwnd, reinterpret_cast<HMENU>(3007), g_instance, nullptr);

                g_settingsOpenIniButton = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE,
                    24, 320, 120, 28, hwnd, reinterpret_cast<HMENU>(3009), g_instance, nullptr);
                g_settingsApplyButton = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE,
                    210, 320, 70, 28, hwnd, reinterpret_cast<HMENU>(3008), g_instance, nullptr);
                g_settingsCloseButton = CreateWindowW(L"BUTTON", L"", WS_CHILD | WS_VISIBLE,
                    290, 320, 70, 28, hwnd, reinterpret_cast<HMENU>(3010), g_instance, nullptr);

                int index = static_cast<int>(SendMessageW(g_settingsLanguageCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(GetString(StringId::MenuLangAuto).c_str())));
                SendMessageW(g_settingsLanguageCombo, CB_SETITEMDATA, index, static_cast<LPARAM>(Language::Auto));
                index = static_cast<int>(SendMessageW(g_settingsLanguageCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(GetString(StringId::MenuLangZh).c_str())));
                SendMessageW(g_settingsLanguageCombo, CB_SETITEMDATA, index, static_cast<LPARAM>(Language::Zh));
                index = static_cast<int>(SendMessageW(g_settingsLanguageCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(GetString(StringId::MenuLangEn).c_str())));
                SendMessageW(g_settingsLanguageCombo, CB_SETITEMDATA, index, static_cast<LPARAM>(Language::En));
                index = static_cast<int>(SendMessageW(g_settingsLanguageCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(GetString(StringId::MenuLangJa).c_str())));
                SendMessageW(g_settingsLanguageCombo, CB_SETITEMDATA, index, static_cast<LPARAM>(Language::Ja));
                index = static_cast<int>(SendMessageW(g_settingsLanguageCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(GetString(StringId::MenuLangKo).c_str())));
                SendMessageW(g_settingsLanguageCombo, CB_SETITEMDATA, index, static_cast<LPARAM>(Language::Ko));

                RefreshSettingsWindow();
                return 0;
            }
            case WM_COMMAND:
            {
                switch (LOWORD(wParam))
                {
                case 3008:
                    ApplySettingsFromWindow();
                    return 0;
                case 3009:
                    OpenSettingsFile();
                    return 0;
                case 3010:
                    ShowWindow(hwnd, SW_HIDE);
                    return 0;
                default:
                    return 0;
                }
            }
            case WM_CLOSE:
                ShowWindow(hwnd, SW_HIDE);
                return 0;
            default:
                return DefWindowProcW(hwnd, msg, wParam, lParam);
            }
        };
        wc.lpszClassName = className;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        RegisterClassExW(&wc);

        g_settingsWindow = CreateWindowExW(WS_EX_DLGMODALFRAME, className, GetString(StringId::SettingsTitle).c_str(),
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 400, 400,
            g_window, nullptr, g_instance, nullptr);
    }

    void ShowSettingsWindow()
    {
        EnsureSettingsWindow();
        RefreshSettingsWindow();
        ShowWindow(g_settingsWindow, SW_SHOW);
        SetForegroundWindow(g_settingsWindow);
    }

    void EnsureOverlayWindow()
    {
        if (g_overlay)
        {
            return;
        }
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.hInstance = g_instance;
        wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> LRESULT
        {
            switch (msg)
            {
            case WM_PAINT:
            {
                PAINTSTRUCT ps = {};
                HDC hdc = BeginPaint(hwnd, &ps);
                RECT rect;
                GetClientRect(hwnd, &rect);
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, RGB(255, 255, 255));
                HFONT font = CreateFontW(18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
                HFONT oldFont = reinterpret_cast<HFONT>(SelectObject(hdc, font));
                std::wstring text = GetString(StringId::Locked) + L" | " + GetString(StringId::MenuHotkeyHint) + L" (" + HotkeyToString(g_hotkey) + L")";
                DrawTextW(hdc, text.c_str(), -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(hdc, oldFont);
                DeleteObject(font);
                EndPaint(hwnd, &ps);
                return 0;
            }
            default:
                return DefWindowProcW(hwnd, msg, wParam, lParam);
            }
        };
        wc.lpszClassName = L"KeyGuardOverlay";
        RegisterClassExW(&wc);

        int width = 420;
        int height = 40;
        RECT workArea = {};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
        int x = workArea.right - width - 10;
        int y = workArea.top + 10;
        g_overlay = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW, wc.lpszClassName,
            L"", WS_POPUP, x, y, width, height, nullptr, nullptr, g_instance, nullptr);
        SetLayeredWindowAttributes(g_overlay, RGB(0, 0, 0), 180, LWA_ALPHA);
        ShowOverlay(false);
    }

    bool SendCommandToExistingInstance(const std::wstring& command)
    {
        HWND hwnd = FindWindowW(L"KeyGuardMain", nullptr);
        if (!hwnd)
        {
            return false;
        }
        COPYDATASTRUCT cds = {};
        cds.dwData = 1;
        cds.cbData = static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t));
        cds.lpData = const_cast<wchar_t*>(command.c_str());
        SendMessageW(hwnd, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cds));
        return true;
    }

    void ApplyCommand(const std::wstring& command)
    {
        std::wstring cmd = ToLower(command);
        if (cmd == L"lock")
        {
            SetLocked(true);
            ShowNotification(GetString(StringId::Locked));
        }
        else if (cmd == L"unlock")
        {
            SetLocked(false);
            ShowNotification(GetString(StringId::Unlocked));
        }
        else if (cmd == L"toggle")
        {
            ToggleLocked();
        }
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_CREATE:
        {
            NOTIFYICONDATAW data = {};
            data.cbSize = sizeof(data);
            data.hWnd = hwnd;
            data.uID = kTrayIconId;
            data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
            data.uCallbackMessage = kTrayCallbackMessage;
            data.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
            std::wstring tip = GetString(StringId::AppName);
            wcsncpy_s(data.szTip, tip.c_str(), _TRUNCATE);
            Shell_NotifyIconW(NIM_ADD, &data);
            UpdateTray();
            EnsureOverlayWindow();
            RegisterHotkeyIfNeeded();
            return 0;
        }
        case WM_DESTROY:
        {
            NOTIFYICONDATAW data = {};
            data.cbSize = sizeof(data);
            data.hWnd = hwnd;
            data.uID = kTrayIconId;
            Shell_NotifyIconW(NIM_DELETE, &data);
            PostQuitMessage(0);
            return 0;
        }
        case WM_APP + 2:
            SetLocked(false);
            ShowNotification(GetString(StringId::Unlocked));
            return 0;
        case WM_APP + 3:
            UpdateTray();
            RegisterHotkeyIfNeeded();
            return 0;
        case WM_COPYDATA:
        {
            auto* cds = reinterpret_cast<COPYDATASTRUCT*>(lParam);
            if (cds && cds->dwData == 1 && cds->lpData)
            {
                ApplyCommand(reinterpret_cast<wchar_t*>(cds->lpData));
            }
            return 0;
        }
        case WM_HOTKEY:
            if (wParam == kHotkeyId)
            {
                ToggleLocked();
            }
            return 0;
        case WM_COMMAND:
        {
            switch (LOWORD(wParam))
            {
            case 1001:
                if (g_locked)
                {
                    SetLocked(false);
                    ShowNotification(GetString(StringId::Unlocked));
                }
                else
                {
                    SetLocked(true);
                    ShowNotification(GetString(StringId::Locked));
                }
                break;
            case 1002:
                g_lockKeyboard = !g_lockKeyboard;
                SaveSettings();
                break;
            case 1003:
                g_lockMouse = !g_lockMouse;
                SaveSettings();
                break;
            case 1004:
                g_lockVolume = !g_lockVolume;
                SaveSettings();
                break;
            case 1005:
                g_lockPrintScreen = !g_lockPrintScreen;
                SaveSettings();
                break;
            case 1006:
                break;
            case 1007:
                g_runAtStartup = !g_runAtStartup;
                SaveSettings();
                UpdateRunAtStartup();
                break;
            case 1008:
                ShowSettingsWindow();
                break;
            case 2001:
                g_language = Language::Auto;
                SaveSettings();
                UpdateTray();
                UpdateOverlayText();
                RefreshSettingsWindow();
                break;
            case 2002:
                g_language = Language::Zh;
                SaveSettings();
                UpdateTray();
                UpdateOverlayText();
                RefreshSettingsWindow();
                break;
            case 2003:
                g_language = Language::En;
                SaveSettings();
                UpdateTray();
                UpdateOverlayText();
                RefreshSettingsWindow();
                break;
            case 2004:
                g_language = Language::Ja;
                SaveSettings();
                UpdateTray();
                UpdateOverlayText();
                RefreshSettingsWindow();
                break;
            case 2005:
                g_language = Language::Ko;
                SaveSettings();
                UpdateTray();
                UpdateOverlayText();
                RefreshSettingsWindow();
                break;
            case 1009:
                DestroyWindow(hwnd);
                break;
            default:
                break;
            }
            return 0;
        }
        case kTrayCallbackMessage:
            if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU)
            {
                ShowTrayMenu();
            }
            else if (lParam == WM_LBUTTONDBLCLK)
            {
                ToggleLocked();
            }
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int)
{
    g_instance = instance;
    LoadSettings();

    std::wstring commandLine = GetCommandLineW();
    if (commandLine.find(L"--") != std::wstring::npos)
    {
        std::wstring args = commandLine;
        if (args.find(L"--lock") != std::wstring::npos)
        {
            if (SendCommandToExistingInstance(L"lock"))
            {
                return 0;
            }
        }
        else if (args.find(L"--unlock") != std::wstring::npos)
        {
            if (SendCommandToExistingInstance(L"unlock"))
            {
                return 0;
            }
        }
        else if (args.find(L"--toggle") != std::wstring::npos)
        {
            if (SendCommandToExistingInstance(L"toggle"))
            {
                return 0;
            }
        }
    }

    const wchar_t* className = L"KeyGuardMain";
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.hInstance = instance;
    wc.lpfnWndProc = WindowProc;
    wc.lpszClassName = className;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);

    g_window = CreateWindowExW(0, className, L"", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 300, 200, nullptr, nullptr, instance, nullptr);

    ShowWindow(g_window, SW_HIDE);
    UpdateWindow(g_window);

    if (g_runAtStartup)
    {
        UpdateRunAtStartup();
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return 0;
}
