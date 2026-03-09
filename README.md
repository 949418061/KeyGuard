# KeyGuard

Windows 托盘常驻工具，用于锁定键盘/鼠标，避免误触。支持中/英/日/韩 UI，并在锁定时显示屏幕角落提示条。

Windows tray utility to lock keyboard/mouse with a global hotkey. Supports Chinese/English/Japanese/Korean UI and a corner overlay when locked.

## Build / 构建

```
cmake -S . -B build
cmake --build build --config Release
```

## Usage / 使用

- Run `KeyGuard.exe` to start the tray app.
- Hotkey (default: `Ctrl+Alt+K`) toggles lock. Unlock requires pressing the hotkey twice within 2 seconds.
- Command line:
  - `KeyGuard.exe --lock`
  - `KeyGuard.exe --unlock`
  - `KeyGuard.exe --toggle`

- 运行 `KeyGuard.exe` 启动托盘程序。
- 热键（默认 `Ctrl+Alt+K`）切换锁定，解锁需 2 秒内连续按两次热键。
- 命令行：
  - `KeyGuard.exe --lock`
  - `KeyGuard.exe --unlock`
  - `KeyGuard.exe --toggle`

## Settings / 设置

`KeyGuard.ini` 位于可执行文件同目录，可手动编辑：

A portable `KeyGuard.ini` is created next to the exe. You can edit:

```
[Hotkey]
Toggle=Ctrl+Alt+K

[Lock]
Keyboard=1
Mouse=1
VolumeKeys=1
PrintScreen=1
CtrlAltDel=0

[General]
RunAtStartup=0
Language=auto  ; auto/zh/en/ja/ko
```

## Notes / 说明

- `Ctrl+Alt+Del` cannot be blocked by normal applications on Windows. The menu item is shown as not supported.
- Windows 普通程序无法拦截 `Ctrl+Alt+Del`，界面中会标注为不可用。
