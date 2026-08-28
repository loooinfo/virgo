virgo
=====
Virtual Desktop Manager for Windows

Version 1.5.1

Features:
- resource friendly, exe is <20kb on disk and uses <1mb memory while running
- 4 virtual desktops (more if you change a constant and recompile the code)
- shows only a tray icon with the number of the desktop you are on

Hotkeys:

        ALT + 1..4             -> changes to desktop 1..4
        CTRL + 1..4            -> moves active window to desktop 1..4
        ALT + CTRL + SHIFT + Q -> exits the program
        ALT + CTRL + SHIFT + S -> starts/stops handling of other hotkeys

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
  while virgo is running. use alt+ctrl+shift+s to pause virgo temporarily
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
