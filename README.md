# DCQuestCompleter

[English](#english) · [Русский](#русский)

![screenshot](public/screenshot.png)

A fork of [Wardiusz/DCQuestCompleter](https://github.com/Wardiusz/DCQuestCompleter) (MIT) with Linux support.

---

## English

The app starts a small dummy process named like a game's executable, so Discord can show the game as running without installing it.

> **Warning.** Faking game activity to complete quests may break Discord's Terms of Service. Since April 2026 Discord has been sending warnings for quest automation, and your account may be penalised. Use at your own risk.

> **Linux status: experimental.** The build and starting/stopping the dummy process were tested on Ubuntu 24.04. Detection by a real Discord client and quest progress have **not** been tested.

### Download

Get a file from [Releases](https://github.com/Gerxok/DCQuestCompleter/releases). Installed packages start with `dcquestcompleter`.

| System | File | Command |
|---|---|---|
| Ubuntu 24.04+, Debian 13+ | `.deb` | `sudo apt install ./dcquestcompleter_*.deb` |
| Fedora | `.rpm` | `sudo dnf install ./dcquestcompleter-*.rpm` |
| Arch, Manjaro | `.pkg.tar.zst` | `sudo pacman -U dcquestcompleter-*.pkg.tar.zst` |
| Other | `.AppImage` | `chmod +x *.AppImage && ./DCQuestCompleter*.AppImage` |
| Manual, needs Qt 6 | `.tar.gz` | `tar xf dcquestcompleter-*.tar.gz` → `usr/bin/dcquestcompleter` |
| Windows 10/11 | `.zip` | unzip, run `DCQuestCompleter.exe` (needs the [VC++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe)) |

To get the source instead: `git clone -b linux-support https://github.com/Gerxok/DCQuestCompleter.git`, then build as below.

### Tutorial: Windows

1. Install [Git](https://git-scm.com/), [CMake](https://cmake.org/download/) and Qt 6 (with the MinGW or MSVC kit) from [qt.io](https://www.qt.io/download-qt-installer).
2. Open the Qt command prompt for your kit, go to the project folder and run:
   ```bat
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release
   ```
3. Run `DCQuestCompleter.exe` from `build` (MSVC: `build\Release`). `runner.exe` must be in the same folder.

To remove: delete the project folder and `%LOCALAPPDATA%\Temp\DCQuestCompleter`.

### Tutorial: Linux

1. Install the tools:
   ```bash
   # Ubuntu / Debian
   sudo apt install git cmake g++ qt6-base-dev libx11-dev
   # Fedora
   sudo dnf install git cmake gcc-c++ qt6-qtbase-devel libX11-devel
   # Arch
   sudo pacman -S git cmake gcc qt6-base libx11
   ```
2. In the project folder:
   ```bash
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   ./build/DCQuestCompleter
   ```

To remove: delete the project folder, `/tmp/DCQuestCompleter` and the app data folder in `~/.local/share/DCQuestCompleter`.

### Usage

1. Start Discord, then the app.
2. In **Games Browser**, find the game and press **Start**.
3. In **Running Apps**, press **Stop** when done, or set a timer.

### If Discord does not see the game (Linux)

- Flatpak and Snap versions of Discord are sandboxed and may not see other processes. Try the `.deb` or `.tar.gz` build from discord.com.
- Third-party clients (for example Vesktop with arRPC) may show the activity but not count quest progress.
- Check that the process is running: `pgrep -af DCQuestCompleter`.

---

## Русский

Приложение запускает маленький процесс-пустышку с именем исполняемого файла игры, чтобы Discord мог показать игру запущенной без установки.

> **Внимание.** Имитация игры ради квестов может нарушать Условия использования Discord. С апреля 2026 Discord рассылает предупреждения за автоматизацию квестов, аккаунт могут наказать. Используйте на свой риск.

> **Linux: экспериментально.** Сборка и запуск/остановка пустышки проверены на Ubuntu 24.04. Определение игры настоящим клиентом Discord и прогресс квестов **не проверялись**.

### Скачать

Возьмите файл в [Releases](https://github.com/Gerxok/DCQuestCompleter/releases). Установленный пакет запускается командой `dcquestcompleter`.

| System | File | Command |
|---|---|---|
| Ubuntu 24.04+, Debian 13+ | `.deb` | `sudo apt install ./dcquestcompleter_*.deb` |
| Fedora | `.rpm` | `sudo dnf install ./dcquestcompleter-*.rpm` |
| Arch, Manjaro | `.pkg.tar.zst` | `sudo pacman -U dcquestcompleter-*.pkg.tar.zst` |
| Other | `.AppImage` | `chmod +x *.AppImage && ./DCQuestCompleter*.AppImage` |
| Manual, needs Qt 6 | `.tar.gz` | `tar xf dcquestcompleter-*.tar.gz` → `usr/bin/dcquestcompleter` |
| Windows 10/11 | `.zip` | распаковать, запустить `DCQuestCompleter.exe` (нужен [VC++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe)) |

Если нужен исходный код: `git clone -b linux-support https://github.com/Gerxok/DCQuestCompleter.git`, затем сборка по инструкции ниже.

### Туториал: Windows

1. Установите [Git](https://git-scm.com/), [CMake](https://cmake.org/download/) и Qt 6 (с набором MinGW или MSVC) с [qt.io](https://www.qt.io/download-qt-installer).
2. Откройте командную строку Qt для своего набора, перейдите в папку проекта и выполните:
   ```bat
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release
   ```
3. Запустите `DCQuestCompleter.exe` из `build` (MSVC: `build\Release`). Рядом должен лежать `runner.exe`.

Удаление: удалите папку проекта и `%LOCALAPPDATA%\Temp\DCQuestCompleter`.

### Туториал: Linux

1. Установите инструменты:
   ```bash
   # Ubuntu / Debian
   sudo apt install git cmake g++ qt6-base-dev libx11-dev
   # Fedora
   sudo dnf install git cmake gcc-c++ qt6-qtbase-devel libX11-devel
   # Arch
   sudo pacman -S git cmake gcc qt6-base libx11
   ```
2. В папке проекта:
   ```bash
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build
   ./build/DCQuestCompleter
   ```

Удаление: удалите папку проекта, `/tmp/DCQuestCompleter` и папку данных в `~/.local/share/DCQuestCompleter`.

### Как пользоваться

1. Запустите Discord, затем приложение.
2. Во вкладке **Games Browser** найдите игру и нажмите **Start**.
3. Во вкладке **Running Apps** нажмите **Stop** или поставьте таймер.

### Если Discord не видит игру (Linux)

- Flatpak и Snap версии Discord изолированы и могут не видеть чужие процессы. Попробуйте `.deb` или `.tar.gz` с discord.com.
- Сторонние клиенты (например, Vesktop с arRPC) могут показывать активность, но не засчитывать прогресс квеста.
- Проверьте, что процесс запущен: `pgrep -af DCQuestCompleter`.

---

## License

MIT, see [LICENSE](LICENSE). Original author: [Wardiusz](https://github.com/Wardiusz).
