virgo
=====
Virtual Desktop Manager for Windows

Version 1.7.2

[Download here](https://github.com/loooinfo/virgo/releases/latest) — 中文说明见下方 / see the Chinese section below

Features:
- resource friendly, exe is <20kb on disk and uses <1mb memory while running
- 4 virtual desktops (more if you change a constant and recompile the code)
- shows only a tray icon with the number of the desktop you are on

Hotkeys:

        ALT + 1..4             -> changes to desktop 1..4
        CTRL + 1..4            -> moves active window to desktop 1..4
        ALT + BACKSPACE        -> switches back to the previous desktop
        ALT + LEFT / ALT + RIGHT -> switches to the previous/next desktop
        ALT + CTRL + SHIFT + T -> pins/unpins the active window (pinned
                                  windows show on every desktop)
        ALT + CTRL + SHIFT + Q -> exits the program
        ALT + CTRL + SHIFT + S -> starts/stops handling of other hotkeys

Since 1.6.0 virgo remembers the focused window of each desktop and restores
it when you switch back. the focus is also remembered across alt+backspace.

Custom tray icons: right-click the tray icon and pick a pack under
"Icons" — four packs from [enria/virgo-icon](https://github.com/enria/virgo-icon)
are built into the exe, plus "Custom" which loads 1.ico .. 4.ico (any style
you like) from virgo.exe's folder; ready-made files for that are in the
icons/ folder of this repository. if a custom ico is missing virgo falls
back to its drawn icon. the choice is remembered across restarts.

Language: the tray menu and messages can be switched between English and
中文 under "Language" (also remembered; defaults to the system ui language).

Windows 10/11 notes:
- virgo does not use the undocumented virtual desktop api, so it keeps working
  across windows updates. it emulates 4 desktops by hiding/showing windows
- windows that are currently cloaked by a native virtual desktop
  (win+ctrl+left/right) are detected via dwm and left alone. avoid using both
  desktop systems for the same windows, because virgo cannot determine a
  window's native desktop after it becomes visible
- uwp apps (settings, calculator, ...) are handled through their real
  top level window, they no longer get stuck or duplicated
- if a hotkey is already taken by another program (input methods often grab
  ctrl+1..4) virgo shows one message listing the conflicts and keeps running
  with the remaining keys. it no longer exits
- the tray icon comes back automatically after explorer crashes/restarts
- right-click the tray icon to switch desktops, pause/resume hotkeys, or exit
- on logoff/shutdown all hidden windows are restored first
- known tradeoff: ctrl+1..4 is global, browsers will not switch tabs with it
  while virgo is running. the same applies to alt+left/alt+right (they shadow
  browser back/forward). use alt+ctrl+shift+s to pause virgo temporarily
- exiting via alt+ctrl+shift+q restores all windows; killing the process from
  task manager does not (hidden windows stay hidden until logoff/reboot)

Build (msys2 on windows):

1. go to http://msys2.github.io/ and install it according to the instructions there
2. open msys2 shell and install mingw-w64-i686-gcc and mingw-w64-i686-make using pacman
3. duplicate C:\msys32\mingw32\bin\mingw32-make.exe and name it make.exe
4. cd virgo && make

Cross compile from linux (mingw-w64):

        make clean && make CC=i686-w64-mingw32-gcc \
             WINDRES=i686-w64-mingw32-windres                          # 32 bit
        make clean && make ARCH=64 CC=x86_64-w64-mingw32-gcc \
             WINDRES=x86_64-w64-mingw32-windres                       # 64 bit

---

Differences from the original [henkman/virgo](https://github.com/henkman/virgo)
----------------------------------------------------------

This project is a fork of henkman/virgo. As of 1.5.x the upstream project has
been inactive for years (last release v1.4.2, 2018) and does not work reliably
on modern Windows. This fork continues from upstream commit `17d7093` and adds:

- **Windows 10/11 compatibility**: reworked window hiding/showing logic, DWM
  cloak detection so windows on native virtual desktops (win+ctrl+left/right)
  are left alone, and proper handling of UWP apps through their real top level
  window (no more stuck/duplicated Settings, Calculator, ...)
- **Improved hotkey registration**: conflicts with other programs (e.g. input
  methods grabbing ctrl+1..4) are reported in one message and virgo keeps
  running with the remaining keys instead of exiting
- **Tray icon overhaul**: prettier icon showing the current desktop number,
  automatic recovery after explorer crashes/restarts, and a right-click menu
  to switch desktops, pause/resume hotkeys, or exit
- **Safety**: all hidden windows are restored on logoff/shutdown
- **Windows manifest**: embedded for correct DPI behavior
- **Toolchain**: builds with modern mingw-w64 from both Windows (msys2) and
  Linux (cross compile), `make clean` / `make ARCH=64` targets added
- **CI releases**: a GitHub Actions workflow builds both exes on every
  `v*.*.*` tag and attaches them to the release automatically

The executable grew from <10kb (upstream) to <20kb as a result.

### Where each feature comes from / Credits

Besides the fixes developed in this fork, several features were adopted from
other forks of the same upstream project — thanks to their authors:

- **Per-desktop focus restore** (1.6.0) — adapted from
  [jzhsiao/virgo](https://github.com/jzhsiao/virgo)
  ("remember focused window when switching desktops"); the same idea was
  merged in [kitty-panics/virgo](https://github.com/kitty-panics/virgo) (#20)
  and [wwxiaoqi/virgo](https://github.com/wwxiaoqi/virgo)
- **Alt+Backspace to switch back to the previous desktop** (1.6.0) —
  adapted from [jzhsiao/virgo](https://github.com/jzhsiao/virgo)
  ("support switch to previous windows")
- **CI-built release artifacts** (1.6.0) — workflow shape inspired by
  [FrancescElies/virgo](https://github.com/FrancescElies/virgo), rebuilt
  around this project's mingw-w64 cross compile
- **Custom .ico tray icons** (1.7.0) — mechanism from
  [enria/virgo-icon](https://github.com/enria/virgo-icon); the icon packs in
  `icons/` are from that repository
- **Window pinning** (1.7.0) — adapted from
  [kitty-panics/virgo](https://github.com/kitty-panics/virgo) (#21, also in
  [wwxiaoqi/virgo](https://github.com/wwxiaoqi/virgo)); hotkey changed to
  alt+ctrl+shift+T and integrated with the tray menu
- **Alt+Left/Alt+Right to cycle adjacent desktops** (1.7.0) — adapted from
  [wwxiaoqi/virgo](https://github.com/wwxiaoqi/virgo)
  ("move the desktop left or right")

---

中文说明
========
Windows 虚拟桌面管理器（Virgo）

当前版本 1.7.2

[点此下载](https://github.com/loooinfo/virgo/releases/latest)

特性：
- 极其轻量：exe 文件小于 20kb，运行时内存占用小于 1mb
- 4 个虚拟桌面（修改代码中的常量并重新编译即可支持更多）
- 仅显示一个托盘图标，上面显示当前所在的桌面编号

快捷键：

        ALT + 1..4             -> 切换到桌面 1..4
        CTRL + 1..4            -> 将当前活动窗口移动到桌面 1..4
        ALT + BACKSPACE        -> 切回上一个桌面
        ALT + LEFT / ALT + RIGHT -> 切换到上一个/下一个桌面（循环）
        ALT + CTRL + SHIFT + T -> 钉住/取消钉住当前活动窗口（被钉住的窗口
                                  在所有桌面都显示）
        ALT + CTRL + SHIFT + Q -> 退出程序
        ALT + CTRL + SHIFT + S -> 启用/停用上述快捷键

1.6.0 起 virgo 会记住每个桌面的焦点窗口，切回该桌面时自动恢复焦点；
通过 alt+backspace 来回切换时同样有效。

自定义托盘图标：右键点击托盘图标，在「图标」子菜单中选择即可——exe 内置
4 套图标（来自 enria/virgo-icon），另有「自定义」选项会从 virgo.exe 同目录
加载 1.ico .. 4.ico（任意风格）。仓库 icons/ 目录附带现成的图标文件可供
使用；某个 ico 缺失时 virgo 回退到代码绘制的内置图标。图标选择会被记住，
重启后依然生效。

语言：托盘菜单和提示信息可在「语言」子菜单中切换 English / 中文（同样会
记住；首次运行默认跟随系统 UI 语言）。

Windows 10/11 注意事项：
- virgo 不使用未公开的虚拟桌面 API，因此不会因 Windows 更新而失效。
  它通过隐藏/显示窗口的方式模拟 4 个桌面
- 对于当前被系统原生虚拟桌面（win+ctrl+左右方向键）遮挡（cloaked）的窗口，
  virgo 会通过 DWM 检测并放任不管。请不要对同一个窗口同时使用两套桌面系统，
  因为窗口变为可见后，virgo 无法判断它属于哪个原生桌面
- UWP 应用（设置、计算器等）通过其真正的顶层窗口处理，不会再出现卡死或
  窗口重复的问题
- 如果某个快捷键已被其他程序占用（输入法经常占用 ctrl+1..4），virgo 会弹出
  一次提示列出冲突项，并继续使用其余快捷键运行，不再直接退出
- 托盘图标在 explorer 崩溃/重启后会自动恢复
- 右键点击托盘图标可以切换桌面、暂停/恢复快捷键或退出
- 注销/关机时会先恢复所有被隐藏的窗口
- 已知取舍：ctrl+1..4 是全局快捷键，virgo 运行期间浏览器将无法用它切换
  标签页；alt+left / alt+right 同理会屏蔽浏览器的前进/后退。可以用
  alt+ctrl+shift+s 暂时暂停 virgo
- 通过 alt+ctrl+shift+q 退出会恢复所有窗口；在任务管理器中直接结束进程则
  不会（被隐藏的窗口会一直隐藏到注销/重启）

编译（Windows 上使用 msys2）：

1. 前往 http://msys2.github.io/ 并按照说明安装
2. 打开 msys2 shell，用 pacman 安装 mingw-w64-i686-gcc 和 mingw-w64-i686-make
3. 复制 C:\msys32\mingw32\bin\mingw32-make.exe 并将其命名为 make.exe
4. cd virgo && make

从 Linux 交叉编译（mingw-w64）：

        make clean && make CC=i686-w64-mingw32-gcc \
             WINDRES=i686-w64-mingw32-windres                          # 32 位
        make clean && make ARCH=64 CC=x86_64-w64-mingw32-gcc \
             WINDRES=x86_64-w64-mingw32-windres                       # 64 位

---

与原版 [henkman/virgo](https://github.com/henkman/virgo) 的区别
----------------------------------------------------------

本项目复刻自 henkman/virgo。截至 1.5.x，上游项目已多年未更新（最后一个
版本 v1.4.2 发布于 2018 年），在现代 Windows 上无法稳定工作。本复刻版
基于上游提交 `17d7093` 继续开发，主要改动：

- **Windows 10/11 兼容**：重写了窗口隐藏/显示逻辑；通过 DWM 检测窗口是否
  被原生虚拟桌面（win+ctrl+左右方向键）遮挡（cloaked），如是则放任不管；
  UWP 应用通过其真正的顶层窗口处理，不再出现卡死或窗口重复
- **快捷键注册改进**：与其他程序的快捷键冲突（如输入法占用 ctrl+1..4）时，
  弹出一次提示列出冲突项，并继续使用其余快捷键运行，不再直接退出
- **托盘图标改进**：更美观的图标并显示当前桌面编号；explorer 崩溃/重启后
  自动恢复；新增右键菜单，可切换桌面、暂停/恢复快捷键或退出
- **安全性**：注销/关机时恢复所有被隐藏的窗口
- **Windows manifest**：嵌入 manifest 以获得正确的 DPI 表现
- **工具链**：可在现代 mingw-w64 下编译，既支持 Windows（msys2）也支持
  Linux 交叉编译；新增 `make clean` 和 `make ARCH=64` 目标
- **CI 发行版**：GitHub Actions 工作流在每次打 `v*.*.*` 标签时自动构建
  32/64 位 exe 并附到发行版

相应地，exe 体积从上游的 <10kb 增加到 <20kb。

### 各功能的来源 / 致谢

除本复刻自行开发的修复外，部分功能借鉴自同一上游项目的其他复刻，
感谢这些作者：

- **每桌面焦点记忆与恢复**（1.6.0）—— 改编自
  [jzhsiao/virgo](https://github.com/jzhsiao/virgo)
  （"remember focused window when switching desktops"）；
  [kitty-panics/virgo](https://github.com/kitty-panics/virgo)（#20）和
  [wwxiaoqi/virgo](https://github.com/wwxiaoqi/virgo) 也合并了同样的思路
- **Alt+Backspace 切回上一个桌面**（1.6.0）—— 改编自
  [jzhsiao/virgo](https://github.com/jzhsiao/virgo)
  （"support switch to previous windows"）
- **CI 自动构建发行版**（1.6.0）—— 工作流形式参考
  [FrancescElies/virgo](https://github.com/FrancescElies/virgo)，
  并按本项目的 mingw-w64 交叉编译流程重新实现
- **自定义 .ico 托盘图标**（1.7.0）—— 机制来自
  [enria/virgo-icon](https://github.com/enria/virgo-icon)；`icons/` 目录的
  图标包即取自该仓库
- **窗口钉住（pinning）**（1.7.0）—— 改编自
  [kitty-panics/virgo](https://github.com/kitty-panics/virgo)（#21，
  [wwxiaoqi/virgo](https://github.com/wwxiaoqi/virgo) 同样实现）；
  快捷键改为 alt+ctrl+shift+T 并整合进托盘菜单
- **Alt+Left / Alt+Right 循环切换相邻桌面**（1.7.0）—— 改编自
  [wwxiaoqi/virgo](https://github.com/wwxiaoqi/virgo)
  （"move the desktop left or right"）
