The window filter regression test creates taskbar hosts, composition
children and an Argus monitor child with native Win32 APIs. It checks
that desktop switching keeps those windows visible, while ordinary apps
still hide/show and support pinning. It also checks that a tracked window
leaves its old desktop list after becoming a child of another window.

The same harness checks icon replacement and cleanup for all embedded
packs, a custom `.ico` and the missing-file fallback; reclaiming pinned
slots without switching desktops; desktop index bounds; bilingual About
content; and the executable's numeric version resource. Compiling the
32-bit test with warnings treated as errors also checks the window
enumeration callback's calling convention. Only error and About message
boxes are intercepted; icon destruction still calls the real Win32 API.

The test creates an inactive desktop. It never calls `SwitchDesktop`,
registers global hotkeys or starts the Virgo application.

On Windows with MinGW:

```sh
make test ARCH=64
```

On Linux with MinGW, Wine and Xvfb:

```sh
WINEPREFIX=$(mktemp -d /tmp/virgo-test.XXXXXX) \
  xvfb-run -a make test ARCH=64 CC=x86_64-w64-mingw32-gcc TEST_RUNNER=wine64
```

These tests verify window management. They do not reproduce the real
Windows 11 taskbar renderer or Argus's placement and truncation logic.
For that check, enable several Argus taskbar readings on Windows 11,
switch Virgo through desktops 1–4 and back, and check that the monitor
keeps its position and readings when there is enough taskbar space.
