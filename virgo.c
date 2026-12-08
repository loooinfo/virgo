#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winreg.h>
#include <winnls.h>
#include <shellapi.h>
#include <dwmapi.h>
#include "version.h"

#define sb_free(a) ((a) ? HeapFree(GetProcessHeap(), 0, stb__sbraw(a)), 0 : 0)
#define sb_push(a, v) (stb__sbmaybegrow(a, 1), (a)[stb__sbn(a)++] = (v))
#define sb_count(a) ((a) ? stb__sbn(a) : 0)

#define stb__sbraw(a) ((int *)(a)-2)
#define stb__sbm(a) stb__sbraw(a)[0]
#define stb__sbn(a) stb__sbraw(a)[1]

#define stb__sbneedgrow(a, n) ((a) == 0 || stb__sbn(a) + (n) >= stb__sbm(a))
#define stb__sbmaybegrow(a, n) (stb__sbneedgrow(a, (n)) ? stb__sbgrow(a, n) : 0)
#define stb__sbgrow(a, n) ((a) = stb__sbgrowf((a), (n), sizeof(*(a))))

#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif

#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 13
#endif

#define NUM_DESKTOPS 4

#define HK_GO_BASE 0	  /* 0,2,4..  : alt+n   -> go to desktop n   */
#define HK_MOVE_BASE 1  /* 1,3,5..  : ctrl+n  -> move window      */
#define HK_QUIT (NUM_DESKTOPS * 2)
#define HK_TOGGLE (NUM_DESKTOPS * 2 + 1)
#define HK_PREVIOUS (NUM_DESKTOPS * 2 + 2) /* alt+backspace -> previous desk */
#define HK_PREV_DESK (NUM_DESKTOPS * 2 + 3) /* alt+left  -> desk - 1 */
#define HK_NEXT_DESK (NUM_DESKTOPS * 2 + 4) /* alt+right -> desk + 1 */
#define HK_PIN (NUM_DESKTOPS * 2 + 5)	   /* alt+ctrl+shift+T -> pin window */
#define WM_TRAYICON (WM_APP + 1)

#define NUM_PINNED 9

#define IDM_TRAY_DESK1 1001
#define IDM_TRAY_DESK2 1002
#define IDM_TRAY_DESK3 1003
#define IDM_TRAY_DESK4 1004
#define IDM_TRAY_PREVIOUS 1009
#define IDM_TRAY_TOGGLE 1010
#define IDM_TRAY_PIN 1012
#define IDM_TRAY_ABOUT 1013
#define IDM_TRAY_EXIT 1011
#define IDM_TRAY_ICON_BASE 1020 /* 1020..1024: built-in + 4 packs */
#define IDM_TRAY_LANG_EN 1030
#define IDM_TRAY_LANG_CN 1031

/* embedded icon pack resources (see virgo.rc), pack 1..4, desktop 1..4 */
#define ICON_RES_ID(pack, desk) (200 + (pack) * 10 + (desk))

#define ICON_PACK_DRAWN 0   /* icon drawn in code (built-in) */
#define ICON_PACK_CUSTOM 5  /* 1.ico..NUM_DESKTOPS.ico from the exe directory */

typedef struct {
	HWND *windows;
	unsigned count;
} Windows;

typedef struct {
	NOTIFYICONDATA nid;
	HBITMAP hBitmap;
	HBITMAP hMaskBitmap;
	HWND hwnd;
	HDC mdc;
	HDC maskdc;
	unsigned bitmapWidth;
	UINT taskbar_msg;
} Trayicon;

typedef struct {
	unsigned current;
	unsigned previous;
	unsigned handle_hotkeys;
	unsigned failed_hotkeys;
	wchar_t hotkey_err[256];
	unsigned icon_pack; /* 0 = drawn built-in, 1..4 = embedded packs */
	unsigned lang;		/* 0 = english, 1 = chinese */
	HWND last_foreground; /* tracked for the tray menu pin/unpin target */
	Windows desktops[NUM_DESKTOPS];
	HWND focused[NUM_DESKTOPS];
	HWND pinned[NUM_PINNED];
	Trayicon trayicon;
} Virgo;

static LRESULT CALLBACK virgo_wndproc(HWND, UINT, WPARAM, LPARAM);
static unsigned virgo_is_pinned(Virgo *, HWND);
static void trayicon_set(Virgo *, unsigned);
static HWND window_root_owner(HWND);
static unsigned is_valid_window(HWND);

/* tracks the last valid foreground window so the tray menu can pin/unpin
   it; when the user right-clicks the tray icon, taskbar/explorer takes
   focus first and GetForegroundWindow() no longer sees the real window */
static Virgo *virgo_instance; /* single instance, set in __main */

static void CALLBACK foreground_hook(HWINEVENTHOOK hook, DWORD event,
									 HWND hwnd, LONG idObject, LONG idChild,
									 DWORD idThread, DWORD dwmsEventTime)
{
	HWND root;
	if (!virgo_instance || event != EVENT_SYSTEM_FOREGROUND ||
		idObject != OBJID_WINDOW || idChild != 0 || !hwnd) {
		return;
	}
	root = window_root_owner(hwnd);
	/* pinned windows are tracked too, otherwise they could never be
	   targeted for unpinning from the tray menu */
	if (root && is_valid_window(root)) {
		virgo_instance->last_foreground = root;
	}
}

/* user visible strings, [0] english, [1] chinese (via the W apis) */
enum {
	MS_DESK, /* wsprintf format */
	MS_PREV,
	MS_PIN,
	MS_PAUSE,
	MS_RESUME,
	MS_EXIT,
	MS_ICONS,
	MS_ICON0,
	MS_ICON1,
	MS_ICON2,
	MS_ICON3,
	MS_ICON4,
	MS_ICON5,
	MS_LANG,
	MS_ERR_HOTKEY,
	MS_PIN_LIMIT,
	MS_ABOUT,
	MS_ABOUT_INFO,
	MS_COUNT
};

static const wchar_t *strings[MS_COUNT][2] = {
	{L"Desktop %u\tALT+%u", L"桌面 %u\tALT+%u"},
	{L"Previous desktop\tALT+BACKSPACE", L"上一个桌面\tALT+BACKSPACE"},
	{L"Pin/unpin active window\tALT+CTRL+SHIFT+T",
	 L"钉住/取消钉住活动窗口\tALT+CTRL+SHIFT+T"},
	{L"Pause hotkeys\tALT+CTRL+SHIFT+S", L"暂停快捷键\tALT+CTRL+SHIFT+S"},
	{L"Resume hotkeys\tALT+CTRL+SHIFT+S", L"恢复快捷键\tALT+CTRL+SHIFT+S"},
	{L"Exit\tALT+CTRL+SHIFT+Q", L"退出\tALT+CTRL+SHIFT+Q"},
	{L"Icons", L"图标"},
	{L"Built-in", L"内置"},
	{L"Number", L"数字"},
	{L"Number Bold", L"粗体数字"},
	{L"Circle Number", L"圆圈数字"},
	{L"Function", L"功能"},
	{L"Custom (1.ico..4.ico)", L"自定义 (1.ico..4.ico)"},
	{L"Language", L"语言"},
	{L"could not register (in use by another program?):",
	 L"无法注册以下快捷键（可能已被其他程序占用）："},
	{L"pinned windows limit reached", L"钉住窗口数量已达上限"},
	{L"About virgo", L"关于 virgo"},
	{L"virgo %u.%u.%u (%u-bit)\n\n"
	 L"Virtual Desktop Manager for Windows\n"
	 L"%u desktops, window pinning and configurable tray icons\n\n"
	 L"Maintainer: loooinfo\n"
	 L"Fork of henkman/virgo by Michael Henke\n"
	 L"License: MIT\n\n"
	 L"Project: https://github.com/loooinfo/virgo\n"
	 L"Upstream: https://github.com/henkman/virgo",
	 L"virgo %u.%u.%u（%u 位）\n\n"
	 L"Windows 虚拟桌面管理器\n"
	 L"%u 个桌面、窗口钉住与可配置托盘图标\n\n"
	 L"维护者：loooinfo\n"
	 L"复刻自 Michael Henke 的 henkman/virgo\n"
	 L"许可证：MIT\n\n"
	 L"项目：https://github.com/loooinfo/virgo\n"
	 L"上游：https://github.com/henkman/virgo"},
};

static void *stb__sbgrowf(void *arr, unsigned increment, unsigned itemsize)
{
	unsigned dbl_cur = arr ? 2 * stb__sbm(arr) : 0;
	unsigned min_needed = sb_count(arr) + increment;
	unsigned m = dbl_cur > min_needed ? dbl_cur : min_needed;
	unsigned *p;
	if (arr) {
		p = HeapReAlloc(GetProcessHeap(), 0, stb__sbraw(arr),
						itemsize * m + sizeof(unsigned) * 2);
	} else {
		p = HeapAlloc(GetProcessHeap(), 0, itemsize * m + sizeof(unsigned) * 2);
	}
	if (p) {
		if (!arr) {
			p[1] = 0;
		}
		p[0] = m;
		return p + 2;
	} else {
		ExitProcess(1);
		return (void *)(2 * sizeof(unsigned));
	}
}

static HICON trayicon_draw(Trayicon *t, char *text, unsigned len)
{
	ICONINFO iconInfo;
	HBITMAP hOldBitmap, hOldMask;
	HFONT hOldBoldFont;
	HBRUSH brush, oldBrush;
	HPEN pen, oldPen;
	unsigned w, r;
	RECT rc;
	w = t->bitmapWidth;
	r = w / 5;
	/* mask: opaque rounded square, transparent corners */
	hOldMask = (HBITMAP)SelectObject(t->maskdc, t->hMaskBitmap);
	rc.left = rc.top = 0;
	rc.right = rc.bottom = w;
	/* ICONINFO uses mask bit 1 for transparent pixels. */
	SetBkColor(t->maskdc, RGB(255, 255, 255));
	SetTextColor(t->maskdc, RGB(255, 255, 255));
	ExtTextOut(t->maskdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
	brush = CreateSolidBrush(RGB(0, 0, 0));
	pen = CreatePen(PS_NULL, 0, 0);
	oldBrush = (HBRUSH)SelectObject(t->maskdc, brush);
	oldPen = (HPEN)SelectObject(t->maskdc, pen);
	RoundRect(t->maskdc, 0, 0, w, w, r * 2, r * 2);
	SelectObject(t->maskdc, oldBrush);
	SelectObject(t->maskdc, oldPen);
	DeleteObject(brush);
	DeleteObject(pen);
	SelectObject(t->maskdc, hOldMask);
	/* color: windows accent blue rounded square on transparent background */
	hOldBitmap = (HBITMAP)SelectObject(t->mdc, t->hBitmap);
	SetBkColor(t->mdc, RGB(0, 0, 0));
	ExtTextOut(t->mdc, 0, 0, ETO_OPAQUE, &rc, NULL, 0, NULL);
	SetBkMode(t->mdc, TRANSPARENT);
	brush = CreateSolidBrush(RGB(0x00, 0x63, 0xB4));
	pen = CreatePen(PS_NULL, 0, 0);
	oldBrush = (HBRUSH)SelectObject(t->mdc, brush);
	oldPen = (HPEN)SelectObject(t->mdc, pen);
	RoundRect(t->mdc, 0, 0, w, w, r * 2, r * 2);
	SelectObject(t->mdc, oldBrush);
	SelectObject(t->mdc, oldPen);
	DeleteObject(brush);
	DeleteObject(pen);
	/* bold white number, centered */
	hOldBoldFont = (HFONT)SelectObject(t->mdc, CreateFont(-(int)(w * 2 / 3), 0,
														 0, 0, FW_BOLD, 0, 0,
														 0, 0, 0, 0, 0, 0,
														 TEXT("Segoe UI")));
	SetTextColor(t->mdc, RGB(255, 255, 255));
	rc.left = 0;
	rc.top = 0;
	rc.right = w;
	rc.bottom = w;
	DrawText(t->mdc, text, len, &rc,
			 DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	DeleteObject(SelectObject(t->mdc, hOldBoldFont));
	SelectObject(t->mdc, hOldBitmap);
	iconInfo.fIcon = TRUE;
	iconInfo.xHotspot = iconInfo.yHotspot = 0;
	iconInfo.hbmMask = t->hMaskBitmap;
	iconInfo.hbmColor = t->hBitmap;
	return CreateIconIndirect(&iconInfo);
}

static void trayicon_add(Trayicon *t)
{
	Shell_NotifyIcon(NIM_ADD, &t->nid);
}

/* icon for "number" on "pack": pack ICON_PACK_DRAWN returns NULL (the icon
   is drawn in code), packs 1..4 are embedded resources (see virgo.rc), pack
   ICON_PACK_CUSTOM loads 1.ico..NUM_DESKTOPS.ico from the exe directory
   (see enria/virgo-icon); returns NULL when a custom ico file is missing */
static HICON trayicon_get_icon(Virgo *v, unsigned pack, unsigned number)
{
	char path[MAX_PATH];
	char *cut;
	unsigned len;
	if (pack == ICON_PACK_DRAWN) {
		return NULL; /* drawn by trayicon_set */
	}
	if (pack == ICON_PACK_CUSTOM) {
		len = GetModuleFileNameA(NULL, path, MAX_PATH);
		if (!len || len >= MAX_PATH - 8) {
			return NULL;
		}
		cut = path + len;
		while (cut > path && *(cut - 1) != '\\') {
			cut--;
		}
		wsprintfA(cut, "%u.ico", number);
		return (HICON)LoadImageA(NULL, path, IMAGE_ICON, 0, 0,
								 LR_LOADFROMFILE | LR_DEFAULTSIZE);
	}
	return (HICON)LoadImageA(GetModuleHandleA(NULL),
							 MAKEINTRESOURCEA(ICON_RES_ID(pack, number)),
							 IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
}

/* switch the tray icon to "number" of the current pack; NULL from
   trayicon_get_icon (built-in pack, or custom ico missing) means draw */
static void trayicon_set(Virgo *v, unsigned number)
{
	Trayicon *t;
	HICON icon, old;
	char snumber[2];
	t = &v->trayicon;
	if (number > 9) {
		return;
	}
	icon = trayicon_get_icon(v, v->icon_pack, number);
	if (!icon) {
		snumber[0] = number + '0';
		snumber[1] = 0;
		icon = trayicon_draw(t, snumber, 1);
	}
	if (!icon) {
		return; /* Keep the existing icon if allocation failed. */
	}
	/* LoadImage without LR_SHARED and CreateIconIndirect both return owned
	   icons. Release the previous one after giving the shell its copy. */
	old = t->nid.hIcon;
	t->nid.hIcon = icon;
	Shell_NotifyIcon(NIM_MODIFY, &t->nid);
	if (old) {
		DestroyIcon(old);
	}
}

static void trayicon_deinit(Virgo *v)
{
	Trayicon *t;
	t = &v->trayicon;
	Shell_NotifyIcon(NIM_DELETE, &t->nid);
	if (t->nid.hIcon) {
		DestroyIcon(t->nid.hIcon);
	}
	DeleteObject(t->hBitmap);
	DeleteObject(t->hMaskBitmap);
	DeleteDC(t->mdc);
	DeleteDC(t->maskdc);
	DestroyWindow(t->hwnd);
}

static void trayicon_init(Virgo *v)
{
	HDC hdc;
	WNDCLASSA wc;
	Trayicon *t;
	static char clsname[] = "virgotray";
	t = &v->trayicon;
	wc.style = 0;
	wc.lpfnWndProc = virgo_wndproc;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = GetModuleHandleA(NULL);
	wc.hIcon = NULL;
	wc.hCursor = NULL;
	wc.hbrBackground = NULL;
	wc.lpszMenuName = NULL;
	wc.lpszClassName = clsname;
	RegisterClassA(&wc);
	t->taskbar_msg = RegisterWindowMessageA("TaskbarCreated");
	t->hwnd = CreateWindowExA(0, clsname, "virgo", WS_OVERLAPPED, 0, 0, 0, 0,
							  NULL, NULL, wc.hInstance, NULL);
	SetWindowLongPtr(t->hwnd, GWLP_USERDATA, (LONG_PTR)v);
	t->bitmapWidth = GetSystemMetrics(SM_CXSMICON);
	t->nid.cbSize = sizeof(t->nid);
	t->nid.hWnd = t->hwnd;
	t->nid.uID = 100;
	t->nid.uFlags = NIF_ICON | NIF_MESSAGE;
	t->nid.uCallbackMessage = WM_TRAYICON;
	hdc = GetDC(t->hwnd);
	t->hBitmap = CreateCompatibleBitmap(hdc, t->bitmapWidth, t->bitmapWidth);
	t->hMaskBitmap = CreateBitmap(t->bitmapWidth, t->bitmapWidth, 1, 1, NULL);
	t->mdc = CreateCompatibleDC(hdc);
	t->maskdc = CreateCompatibleDC(hdc);
	ReleaseDC(t->hwnd, hdc);
	SetBkColor(t->mdc, RGB(0x00, 0x00, 0x00));
	SetTextColor(t->mdc, RGB(0x00, 0xFF, 0x00));
	t->nid.hIcon = NULL;
	trayicon_add(t);
	trayicon_set(v, 1);
}

static void windows_mod(Windows *wins, unsigned state)
{
	unsigned i;
	for (i = 0; i < wins->count; i++) {
		ShowWindow(wins->windows[i], state);
	}
}

static void windows_show(Windows *wins) { windows_mod(wins, SW_SHOW); }

static void windows_show_except_pinned(Virgo *v, Windows *wins)
{
	unsigned i;
	for (i = 0; i < wins->count; i++) {
		if (!virgo_is_pinned(v, wins->windows[i])) {
			ShowWindow(wins->windows[i], SW_SHOW);
		}
	}
}

static void windows_hide_except_pinned(Virgo *v, Windows *wins)
{
	unsigned i;
	for (i = 0; i < wins->count; i++) {
		if (!virgo_is_pinned(v, wins->windows[i])) {
			ShowWindow(wins->windows[i], SW_HIDE);
		}
	}
}

static void windows_add(Windows *wins, HWND hwnd)
{
	if (wins->count >= sb_count(wins->windows)) {
		sb_push(wins->windows, hwnd);
	} else {
		wins->windows[wins->count] = hwnd;
	}
	wins->count++;
}

static void windows_del(Windows *wins, HWND hwnd)
{
	unsigned i, e;
	for (i = 0; i < wins->count; i++) {
		if (wins->windows[i] != hwnd) {
			continue;
		}
		if (i != wins->count - 1) {
			for (e = i; e < wins->count - 1; e++) {
				wins->windows[e] = wins->windows[e + 1];
			}
		}
		wins->count--;
		break;
	}
}

static unsigned is_uwp_core_window(HWND hwnd)
{
	char cls[64];
	if (!GetClassNameA(hwnd, cls, sizeof(cls))) {
		return 0;
	}
	return lstrcmpiA(cls, "Windows.UI.Core.CoreWindow") == 0;
}

static unsigned is_shell_window(HWND hwnd)
{
	char cls[64];
	HWND root;
	/* Identify the shell host through parents, separately from the owner
	   grouping used to manage application windows and their dialogs. */
	root = GetAncestor(hwnd, GA_ROOT);
	if (!GetClassNameA(root ? root : hwnd, cls, sizeof(cls))) {
		return 0;
	}
	return lstrcmpiA(cls, "Shell_TrayWnd") == 0 ||
		   lstrcmpiA(cls, "Shell_SecondaryTrayWnd") == 0 ||
		   lstrcmpiA(cls, "Progman") == 0 ||
		   lstrcmpiA(cls, "WorkerW") == 0 ||
		   lstrcmpiA(cls, "NotifyIconOverflowWindow") == 0 ||
		   lstrcmpiA(cls, "TopLevelWindowForOverflowXamlIsland") == 0;
}

static HWND window_root_owner(HWND hwnd)
{
	HWND root;
	root = GetAncestor(hwnd, GA_ROOTOWNER);
	return root ? root : hwnd;
}

static unsigned is_valid_window(HWND hwnd)
{
	WINDOWINFO wi;
	int cloaked;
	wi.cbSize = sizeof(wi);
	if (!GetWindowInfo(hwnd, &wi)) {
		return 0;
	}
	if (!(wi.dwStyle & WS_VISIBLE) || (wi.dwStyle & WS_CHILD) ||
		(wi.dwExStyle & WS_EX_TOOLWINDOW) ||
		(wi.dwExStyle & WS_EX_NOACTIVATE)) {
		return 0;
	}
	/* Shell surfaces and embedded monitors stay on every Virgo desktop,
	   regardless of their extended styles on a particular Windows build. */
	if (is_shell_window(hwnd)) {
		return 0;
	}
	/* windows cloaked by dwm live on another native virtual desktop or are
	   suspended uwp apps; leave them alone */
	if (DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked,
							  sizeof(cloaked)) == S_OK &&
		cloaked != 0) {
		return 0;
	}
	/* uwp host frame is the real top level window, its core window child
	   follows automatically */
	if (is_uwp_core_window(hwnd)) {
		return 0;
	}
	return 1;
}

static void hotkey_name(Virgo *v, unsigned id, wchar_t *buf)
{
	if (id < NUM_DESKTOPS * 2) {
		wsprintfW(buf, L"%ls+%u ", (id % 2) ? L"CTRL" : L"ALT", id / 2 + 1);
	} else if (id == HK_QUIT) {
		lstrcpyW(buf, L"ALT+CTRL+SHIFT+Q ");
	} else if (id == HK_PREVIOUS) {
		lstrcpyW(buf, L"ALT+BACKSPACE ");
	} else if (id == HK_PREV_DESK) {
		lstrcpyW(buf, L"ALT+LEFT ");
	} else if (id == HK_NEXT_DESK) {
		lstrcpyW(buf, L"ALT+RIGHT ");
	} else if (id == HK_PIN) {
		lstrcpyW(buf, L"ALT+CTRL+SHIFT+T ");
	} else {
		lstrcpyW(buf, L"ALT+CTRL+SHIFT+S ");
	}
}

static void register_hotkey(Virgo *v, unsigned id, unsigned mod, unsigned vk)
{
	wchar_t name[32];
	if (RegisterHotKey(NULL, id, mod, vk)) {
		return;
	}
	v->failed_hotkeys++;
	if (!v->hotkey_err[0]) {
		lstrcpyW(v->hotkey_err, strings[MS_ERR_HOTKEY][v->lang]);
	}
	hotkey_name(v, id, name);
	lstrcatW(v->hotkey_err, name);
}

static void virgo_report_hotkey_failures(Virgo *v)
{
	if (!v->failed_hotkeys) {
		return;
	}
	MessageBoxW(NULL, v->hotkey_err, L"virgo", MB_ICONEXCLAMATION);
	v->failed_hotkeys = 0;
	v->hotkey_err[0] = 0;
}

static BOOL CALLBACK enum_func(HWND hwnd, LPARAM lParam)
{
	unsigned i, e;
	Virgo *v;
	Windows *desk;
	v = (Virgo *)lParam;
	/* Do this before resolving owners: an embedded component must not
	   cause its host (or a different owner) to enter a desktop list. */
	if ((GetWindowLongPtr(hwnd, GWL_STYLE) & WS_CHILD) ||
		is_shell_window(hwnd)) {
		return 1;
	}
	/* Manage each owned-window group by its root owner. */
	hwnd = window_root_owner(hwnd);
	if (!is_valid_window(hwnd) || virgo_is_pinned(v, hwnd)) {
		return 1;
	}
	for (i = 0; i < NUM_DESKTOPS; i++) {
		desk = &(v->desktops[i]);
		for (e = 0; e < desk->count; e++) {
			if (desk->windows[e] == hwnd) {
				return 1;
			}
		}
	}
	windows_add(&(v->desktops[v->current]), hwnd);
	return 1;
}

static void virgo_prune_pinned(Virgo *v)
{
	unsigned i;
	for (i = 0; i < NUM_PINNED; i++) {
		if (v->pinned[i] && !IsWindow(v->pinned[i])) {
			v->pinned[i] = NULL;
		}
	}
}

static void virgo_update(Virgo *v)
{
	unsigned i, e;
	Windows *desk;
	HWND hwnd;
	/* iterate backwards: windows_del shifts the tail, walking down keeps
	   unvisited elements in place */
	for (i = 0; i < NUM_DESKTOPS; i++) {
		desk = &(v->desktops[i]);
		for (e = desk->count; e-- > 0;) {
			hwnd = desk->windows[e];
			if (!GetWindowThreadProcessId(hwnd, NULL) ||
				(GetWindowLongPtr(hwnd, GWL_STYLE) & WS_CHILD) ||
				is_shell_window(hwnd)) {
				windows_del(desk, hwnd);
			}
		}
	}
	desk = &v->desktops[v->current];
	for (i = desk->count; i-- > 0;) {
		hwnd = desk->windows[i];
		if (!IsWindowVisible(hwnd) || !is_valid_window(hwnd)) {
			windows_del(desk, hwnd);
		}
	}
	virgo_prune_pinned(v);
	EnumWindows(enum_func, (LPARAM)v);
}

/* pinned windows show on every desktop (adapted from kitty-panics/virgo) */
static unsigned virgo_is_pinned(Virgo *v, HWND hwnd)
{
	unsigned i;
	for (i = 0; i < NUM_PINNED; i++) {
		if (v->pinned[i] == hwnd && hwnd) {
			return 1;
		}
	}
	return 0;
}

static void virgo_toggle_pin(Virgo *v, HWND target)
{
	HWND hwnd;
	unsigned i;
	virgo_prune_pinned(v);
	hwnd = target ? window_root_owner(target) : NULL;
	if (!hwnd || !is_valid_window(hwnd)) {
		return;
	}
	for (i = 0; i < NUM_PINNED; i++) {
		if (v->pinned[i] == hwnd) {
			/* unpinned: the window was kept out of every desktop list while
			   pinned (enum_func skips pinned windows), so put it back on the
			   current desktop */
			v->pinned[i] = NULL;
			windows_add(&v->desktops[v->current], hwnd);
			ShowWindow(hwnd, SW_SHOW);
			return;
		}
	}
	for (i = 0; i < NUM_PINNED; i++) {
		if (!v->pinned[i]) {
			/* it lives on every desktop from now on, so keep it out of the
			   desktop lists (enum_func skips pinned windows from here on) */
			windows_del(&v->desktops[v->current], hwnd);
			v->pinned[i] = hwnd;
			ShowWindow(hwnd, SW_SHOW);
			return;
		}
	}
	MessageBoxW(NULL, strings[MS_PIN_LIMIT][v->lang], L"virgo",
			   MB_ICONEXCLAMATION);
}

/* hotkeys that pause/resume switches: everything except HK_TOGGLE and
   HK_QUIT, which stay registered so virgo can always be resumed or exited */
static void hotkeys_pause(Virgo *v, unsigned pause)
{
	unsigned i;
	for (i = 0; i < NUM_DESKTOPS; i++) {
		if (pause) {
			UnregisterHotKey(NULL, i * 2);
			UnregisterHotKey(NULL, i * 2 + 1);
		} else {
			register_hotkey(v, i * 2, MOD_ALT | MOD_NOREPEAT, i + 1 + '0');
			register_hotkey(v, i * 2 + 1, MOD_CONTROL | MOD_NOREPEAT,
							i + 1 + '0');
		}
	}
	if (pause) {
		UnregisterHotKey(NULL, HK_PREVIOUS);
		UnregisterHotKey(NULL, HK_PREV_DESK);
		UnregisterHotKey(NULL, HK_NEXT_DESK);
		UnregisterHotKey(NULL, HK_PIN);
	} else {
		register_hotkey(v, HK_PREVIOUS, MOD_ALT | MOD_NOREPEAT, VK_BACK);
		register_hotkey(v, HK_PREV_DESK, MOD_ALT | MOD_NOREPEAT, VK_LEFT);
		register_hotkey(v, HK_NEXT_DESK, MOD_ALT | MOD_NOREPEAT, VK_RIGHT);
		register_hotkey(v, HK_PIN,
						MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, 'T');
	}
}

static void virgo_toggle_hotkeys(Virgo *v)
{
	v->handle_hotkeys = !v->handle_hotkeys;
	hotkeys_pause(v, !v->handle_hotkeys);
	virgo_report_hotkey_failures(v);
}

/* settings persist in the registry so icon pack and language survive
   restarts; missing values fall back to defaults (chinese is picked when
   the system ui language is chinese) */
#define VIRGO_REG_KEY "Software\\virgo"

static void virgo_load_settings(Virgo *v)
{
	HKEY key;
	DWORD type;
	DWORD data;
	DWORD size;
	LANGID langid;
	v->icon_pack = 0;
	langid = GetUserDefaultUILanguage();
	v->lang = (PRIMARYLANGID(langid) == LANG_CHINESE) ? 1 : 0;
	if (RegOpenKeyExA(HKEY_CURRENT_USER, VIRGO_REG_KEY, 0, KEY_QUERY_VALUE,
					  &key) != ERROR_SUCCESS) {
		return;
	}
	size = sizeof(data);
	if (RegQueryValueExA(key, "icon_pack", NULL, &type, (BYTE *)&data,
						 &size) == ERROR_SUCCESS &&
		type == REG_DWORD && data <= ICON_PACK_CUSTOM) {
		v->icon_pack = data;
	}
	size = sizeof(data);
	if (RegQueryValueExA(key, "lang", NULL, &type, (BYTE *)&data, &size) ==
			ERROR_SUCCESS &&
		type == REG_DWORD && data <= 1) {
		v->lang = data;
	}
	RegCloseKey(key);
}

static void virgo_save_settings(Virgo *v)
{
	HKEY key;
	DWORD data;
	if (RegCreateKeyExA(HKEY_CURRENT_USER, VIRGO_REG_KEY, 0, NULL, 0,
						KEY_SET_VALUE, NULL, &key, NULL) != ERROR_SUCCESS) {
		return;
	}
	data = v->icon_pack;
	RegSetValueExA(key, "icon_pack", 0, REG_DWORD, (BYTE *)&data, sizeof(data));
	data = v->lang;
	RegSetValueExA(key, "lang", 0, REG_DWORD, (BYTE *)&data, sizeof(data));
	RegCloseKey(key);
}

static void virgo_set_icon_pack(Virgo *v, unsigned pack)
{
	v->icon_pack = pack;
	virgo_save_settings(v);
	trayicon_set(v, v->current + 1);
}

static void virgo_init(Virgo *v)
{
	unsigned i;
	v->handle_hotkeys = 1;
	virgo_load_settings(v);
	virgo_instance = v;
	SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, NULL,
					foreground_hook, 0, 0, WINEVENT_OUTOFCONTEXT);
	for (i = 0; i < NUM_DESKTOPS; i++) {
		register_hotkey(v, i * 2, MOD_ALT | MOD_NOREPEAT, i + 1 + '0');
		register_hotkey(v, i * 2 + 1, MOD_CONTROL | MOD_NOREPEAT, i + 1 + '0');
	}
	register_hotkey(v, HK_QUIT, MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT,
					'Q');
	register_hotkey(v, HK_TOGGLE,
					MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, 'S');
	register_hotkey(v, HK_PREVIOUS, MOD_ALT | MOD_NOREPEAT, VK_BACK);
	register_hotkey(v, HK_PREV_DESK, MOD_ALT | MOD_NOREPEAT, VK_LEFT);
	register_hotkey(v, HK_NEXT_DESK, MOD_ALT | MOD_NOREPEAT, VK_RIGHT);
	register_hotkey(v, HK_PIN,
					MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, 'T');
	trayicon_init(v);
}

static void virgo_deinit(Virgo *v)
{
	unsigned i;
	for (i = 0; i < NUM_DESKTOPS; i++) {
		windows_show(&v->desktops[i]);
		sb_free(v->desktops[i].windows);
	}
	trayicon_deinit(v);
}

static void virgo_move_to_desk(Virgo *v, unsigned desk)
{
	HWND hwnd;
	if (desk >= NUM_DESKTOPS || v->current == desk) {
		return;
	}
	virgo_update(v);
	hwnd = window_root_owner(GetForegroundWindow());
	if (!hwnd || !is_valid_window(hwnd) || virgo_is_pinned(v, hwnd)) {
		return; /* pinned windows live on every desktop, nothing to move */
	}
	windows_del(&v->desktops[v->current], hwnd);
	windows_add(&v->desktops[desk], hwnd);
	ShowWindow(hwnd, SW_HIDE);
}

static void virgo_go_to_desk(Virgo *v, unsigned desk)
{
	HWND focus;
	if (desk >= NUM_DESKTOPS || v->current == desk) {
		return;
	}
	v->previous = v->current;
	virgo_update(v);
	/* remember focus on the way out, restore it on the way back */
	focus = GetForegroundWindow();
	if (focus && is_valid_window(window_root_owner(focus))) {
		v->focused[v->current] = window_root_owner(focus);
	}
	windows_hide_except_pinned(v, &v->desktops[v->current]);
	windows_show_except_pinned(v, &v->desktops[desk]);
	v->current = desk;
	if (v->focused[desk] && IsWindow(v->focused[desk]) &&
		IsWindowVisible(v->focused[desk])) {
		SetForegroundWindow(v->focused[desk]);
	}
	trayicon_set(v, v->current + 1);
}

static void virgo_go_to_previous_desk(Virgo *v)
{
	virgo_go_to_desk(v, v->previous);
}

static void virgo_about(Virgo *v)
{
	wchar_t info[1024];
	wsprintfW(info, strings[MS_ABOUT_INFO][v->lang], VIRGO_VERSION_MAJOR,
			  VIRGO_VERSION_MINOR, VIRGO_VERSION_PATCH,
			  (unsigned)(sizeof(void *) * 8), NUM_DESKTOPS);
	MessageBoxW(v->trayicon.hwnd, info, strings[MS_ABOUT][v->lang],
				MB_OK | MB_ICONINFORMATION);
}

static void trayicon_menu(Virgo *v)
{
	HMENU menu;
	HMENU icons_menu;
	HMENU lang_menu;
	POINT pt;
	unsigned i;
	UINT command;
	UINT flags;
	wchar_t label[32];
	HWND active; /* pin/unpin target: the last real foreground window */

	/* the tray click itself hands focus to explorer, so the foreground
	   window we want is the one tracked by the hook */
	active = v->last_foreground;
	if (!active) {
		active = GetForegroundWindow(); /* fallback: hook not fired yet */
	}
	menu = CreatePopupMenu();
	if (!menu) {
		return;
	}
	for (i = 0; i < NUM_DESKTOPS; i++) {
		wsprintfW(label, strings[MS_DESK][v->lang], i + 1, i + 1);
		flags = MF_STRING;
		if (i == v->current) {
			flags |= MF_CHECKED;
		}
		AppendMenuW(menu, flags, IDM_TRAY_DESK1 + i, label);
	}
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	AppendMenuW(menu, MF_STRING, IDM_TRAY_PREVIOUS, strings[MS_PREV][v->lang]);
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	{
		unsigned pin_flags = MF_STRING;
		if (active && virgo_is_pinned(v, window_root_owner(active))) {
			pin_flags |= MF_CHECKED;
		}
		if (!active) {
			pin_flags |= MF_GRAYED; /* nothing to pin yet */
		}
		AppendMenuW(menu, pin_flags, IDM_TRAY_PIN, strings[MS_PIN][v->lang]);
	}
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	if (v->handle_hotkeys) {
		AppendMenuW(menu, MF_STRING, IDM_TRAY_TOGGLE,
					strings[MS_PAUSE][v->lang]);
	} else {
		AppendMenuW(menu, MF_STRING, IDM_TRAY_TOGGLE,
					strings[MS_RESUME][v->lang]);
	}
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);

	icons_menu = CreatePopupMenu();
	AppendMenuW(icons_menu, MF_STRING, IDM_TRAY_ICON_BASE + ICON_PACK_DRAWN,
				strings[MS_ICON0][v->lang]);
	for (i = 1; i <= 4; i++) {
		AppendMenuW(icons_menu, MF_STRING, IDM_TRAY_ICON_BASE + i,
					strings[MS_ICON0 + i][v->lang]);
	}
	AppendMenuW(icons_menu, MF_STRING, IDM_TRAY_ICON_BASE + ICON_PACK_CUSTOM,
				strings[MS_ICON5][v->lang]);
	CheckMenuRadioItem(icons_menu, IDM_TRAY_ICON_BASE,
					   IDM_TRAY_ICON_BASE + ICON_PACK_CUSTOM,
					   IDM_TRAY_ICON_BASE + v->icon_pack, MF_BYCOMMAND);
	AppendMenuW(menu, MF_POPUP, (UINT_PTR)icons_menu,
				strings[MS_ICONS][v->lang]);

	lang_menu = CreatePopupMenu();
	AppendMenuW(lang_menu, MF_STRING, IDM_TRAY_LANG_EN, L"English");
	AppendMenuW(lang_menu, MF_STRING, IDM_TRAY_LANG_CN, L"中文");
	CheckMenuRadioItem(lang_menu, IDM_TRAY_LANG_EN, IDM_TRAY_LANG_CN,
					   v->lang ? IDM_TRAY_LANG_CN : IDM_TRAY_LANG_EN,
					   MF_BYCOMMAND);
	AppendMenuW(menu, MF_POPUP, (UINT_PTR)lang_menu,
				strings[MS_LANG][v->lang]);

	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	AppendMenuW(menu, MF_STRING, IDM_TRAY_ABOUT, strings[MS_ABOUT][v->lang]);
	AppendMenuW(menu, MF_STRING, IDM_TRAY_EXIT, strings[MS_EXIT][v->lang]);

	GetCursorPos(&pt);
	SetForegroundWindow(v->trayicon.hwnd);
	command = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD,
							 pt.x, pt.y, 0, v->trayicon.hwnd, NULL);
	DestroyMenu(menu);
	/* Required for the menu to dismiss correctly when it has no selection. */
	PostMessage(v->trayicon.hwnd, WM_NULL, 0, 0);

	if (command >= IDM_TRAY_DESK1 && command <= IDM_TRAY_DESK4) {
		virgo_go_to_desk(v, command - IDM_TRAY_DESK1);
	} else if (command == IDM_TRAY_PREVIOUS) {
		virgo_go_to_previous_desk(v);
	} else if (command == IDM_TRAY_PIN) {
		virgo_toggle_pin(v, active);
	} else if (command == IDM_TRAY_TOGGLE) {
		virgo_toggle_hotkeys(v);
	} else if (command >= IDM_TRAY_ICON_BASE &&
			   command <= IDM_TRAY_ICON_BASE + ICON_PACK_CUSTOM) {
		virgo_set_icon_pack(v, command - IDM_TRAY_ICON_BASE);
	} else if (command == IDM_TRAY_LANG_EN && v->lang != 0) {
		v->lang = 0;
		virgo_save_settings(v);
	} else if (command == IDM_TRAY_LANG_CN && v->lang != 1) {
		v->lang = 1;
		virgo_save_settings(v);
	} else if (command == IDM_TRAY_ABOUT) {
		virgo_about(v);
	} else if (command == IDM_TRAY_EXIT) {
		PostQuitMessage(0);
	}
}

static LRESULT CALLBACK virgo_wndproc(HWND hwnd, UINT msg, WPARAM wParam,
										  LPARAM lParam)
{
	Virgo *v;
	v = (Virgo *)GetWindowLongPtr(hwnd, GWLP_USERDATA);
	if (v && msg == v->trayicon.taskbar_msg) {
		/* explorer restarted: re-add the tray icon */
		trayicon_add(&v->trayicon);
		return 0;
	}
	if (v && msg == WM_TRAYICON &&
		(lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU)) {
		trayicon_menu(v);
		return 0;
	}
	if (v && msg == WM_ENDSESSION && wParam) {
		/* logoff/shutdown: unhide every window before we die */
		virgo_deinit(v);
		ExitProcess(0);
	}
	return DefWindowProc(hwnd, msg, wParam, lParam);
}

void __main(void) __asm__("__main");
void __main(void)
{
	Virgo v = {0};
	MSG msg;
	virgo_init(&v);
	virgo_report_hotkey_failures(&v);
	while (GetMessage(&msg, NULL, 0, 0) > 0) {
		/* non-hotkey messages (win event hooks, posted messages) must be
		   dispatched so their callbacks run */
		if (msg.message != WM_HOTKEY) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
			continue;
		}
		if (msg.wParam == HK_QUIT) {
			break;
		}
		/* A switch message may already be queued when hotkeys are paused. */
		if (!v.handle_hotkeys && msg.wParam != HK_TOGGLE) {
			continue;
		}
		if (msg.wParam == HK_TOGGLE) {
			virgo_toggle_hotkeys(&v);
		} else if (msg.wParam == HK_PREVIOUS) {
			virgo_go_to_previous_desk(&v);
		} else if (msg.wParam == HK_PREV_DESK) {
			virgo_go_to_desk(&v,
							 (v.current + NUM_DESKTOPS - 1) % NUM_DESKTOPS);
		} else if (msg.wParam == HK_NEXT_DESK) {
			virgo_go_to_desk(&v, (v.current + 1) % NUM_DESKTOPS);
		} else if (msg.wParam == HK_PIN) {
			virgo_toggle_pin(&v, GetForegroundWindow());
		} else if (msg.wParam < NUM_DESKTOPS * 2 && msg.wParam % 2 == 0) {
			virgo_go_to_desk(&v, msg.wParam / 2);
		} else if (msg.wParam < NUM_DESKTOPS * 2) {
			virgo_move_to_desk(&v, (msg.wParam - 1) / 2);
		}
	}
	virgo_deinit(&v);
	ExitProcess(0);
}
