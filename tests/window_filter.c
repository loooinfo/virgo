/* Exercise Virgo's real window management with native Win32 windows.
   Rename its application entry point so this harness can use the CRT. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winreg.h>
#include <winnls.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <winver.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
static unsigned destroyed_icons, message_boxes;
static wchar_t last_message[1024];
static BOOL WINAPI record_destroy_icon(HICON);
static int WINAPI record_message_box(HWND, LPCWSTR, LPCWSTR, UINT);
#define DestroyIcon record_destroy_icon
#define MessageBoxW record_message_box
#define __main virgo_application_entry
#define __asm__(entry_name)
#ifndef VIRGO_SOURCE
#define VIRGO_SOURCE "../virgo.c"
#endif
#include VIRGO_SOURCE
#undef __asm__
#undef __main
#undef DestroyIcon
#undef MessageBoxW

static BOOL WINAPI record_destroy_icon(HICON icon)
{
	if (icon) {
		destroyed_icons++;
	}
	return DestroyIcon(icon);
}

static int WINAPI record_message_box(HWND owner, LPCWSTR text,
									LPCWSTR title, UINT flags)
{
	message_boxes++;
	lstrcpynW(last_message, text, sizeof(last_message) / sizeof(*last_message));
	return IDOK;
}

static unsigned failures;

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %u: %s\n", (unsigned)__LINE__, #condition); \
		failures++; \
	} \
} while (0)

static HWND create_window(const char *cls, DWORD style, DWORD exstyle,
						  HWND parent)
{
	WNDCLASSA wc = {0};
	HWND hwnd;
	wc.lpfnWndProc = DefWindowProcA;
	wc.hInstance = GetModuleHandleA(NULL);
	wc.lpszClassName = cls;
	RegisterClassA(&wc);
	hwnd = CreateWindowExA(exstyle, cls, "Virgo window filter test", style,
						   0, 0, 300, 48, parent, NULL, wc.hInstance, NULL);
	if (!hwnd) {
		fprintf(stderr, "could not create %s: %lu\n", cls, GetLastError());
		ExitProcess(2);
	}
	return hwnd;
}

static void free_desktops(Virgo *v)
{
	unsigned i;
	for (i = 0; i < NUM_DESKTOPS; i++) {
		sb_free(v->desktops[i].windows);
	}
}

static void check_shell(const char *cls)
{
	Virgo v = {0};
	HWND host, content, monitor;
	/* No TOOLWINDOW/NOACTIVATE flags: exclusion must not depend on the
	   shell's extended styles in a particular Windows version. */
	host = create_window(cls, WS_POPUP | WS_VISIBLE, 0, NULL);
	content = create_window("Windows.UI.Composition.DesktopWindowContentBridge",
							WS_CHILD | WS_VISIBLE, 0, host);
	monitor = create_window("ArgusTaskbarMonitor", WS_CHILD | WS_VISIBLE,
							WS_EX_LAYERED | WS_EX_NOPARENTNOTIFY, host);
	CHECK(!is_valid_window(host));
	CHECK(!is_valid_window(content));
	CHECK(!is_valid_window(monitor));
	enum_func(host, (LPARAM)&v);
	enum_func(content, (LPARAM)&v);
	enum_func(monitor, (LPARAM)&v);
	CHECK(v.desktops[0].count == 0);
	/* Exercise the same outgoing/incoming operations as desktop switching. */
	windows_hide_except_pinned(&v, &v.desktops[0]);
	windows_show_except_pinned(&v, &v.desktops[1]);
	CHECK(IsWindowVisible(host));
	CHECK(IsWindowVisible(content));
	CHECK(IsWindowVisible(monitor));
	windows_show(&v.desktops[0]);
	free_desktops(&v);
	DestroyWindow(host);
}

static void check_applications(void)
{
	Virgo v = {0};
	HWND app, dialog, child, tool, noactivate, other;
	app = create_window("VirgoTestApp", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
						0, NULL);
	dialog = create_window("VirgoTestDialog", WS_POPUP | WS_VISIBLE, 0, app);
	child = create_window("VirgoTestChild", WS_CHILD | WS_VISIBLE, 0, app);
	tool = create_window("VirgoTestTool", WS_POPUP | WS_VISIBLE,
						 WS_EX_TOOLWINDOW, NULL);
	noactivate = create_window("VirgoTestNoActivate", WS_POPUP | WS_VISIBLE,
								  WS_EX_NOACTIVATE, NULL);
	CHECK(is_valid_window(app));
	CHECK(is_valid_window(dialog));
	CHECK(!is_valid_window(child));
	CHECK(!is_valid_window(tool));
	CHECK(!is_valid_window(noactivate));
	CHECK(window_root_owner(dialog) == app);
	/* A child must not register its otherwise valid application host. */
	enum_func(child, (LPARAM)&v);
	CHECK(v.desktops[0].count == 0);
	enum_func(app, (LPARAM)&v);
	enum_func(dialog, (LPARAM)&v);
	CHECK(v.desktops[0].count == 1);
	windows_hide_except_pinned(&v, &v.desktops[0]);
	CHECK(!IsWindowVisible(app));
	windows_show_except_pinned(&v, &v.desktops[0]);
	CHECK(IsWindowVisible(app));
	virgo_toggle_pin(&v, app);
	CHECK(virgo_is_pinned(&v, app));
	CHECK(v.desktops[0].count == 0);
	virgo_toggle_pin(&v, app);
	CHECK(!virgo_is_pinned(&v, app));
	CHECK(v.desktops[0].count == 1);
	/* A window already recorded on an inactive desktop can later be
	   embedded into another host. It must leave the old desktop list. */
	other = create_window("VirgoTestDocked", WS_POPUP | WS_VISIBLE, 0, NULL);
	windows_add(&v.desktops[1], other);
	SetWindowLongPtr(other, GWL_STYLE, WS_CHILD | WS_VISIBLE);
	SetParent(other, app);
	virgo_update(&v);
	CHECK(v.desktops[1].count == 0);
	CHECK(IsWindowVisible(other));
	free_desktops(&v);
	DestroyWindow(tool);
	DestroyWindow(noactivate);
	DestroyWindow(app);
}

static void check_pin_slots(void)
{
	Virgo v = {0};
	HWND windows[NUM_PINNED], replacement;
	unsigned i, boxes;
	for (i = 0; i < NUM_PINNED; i++) {
		windows[i] = create_window("VirgoTestPinned", WS_POPUP | WS_VISIBLE,
								   0, NULL);
		virgo_toggle_pin(&v, windows[i]);
		CHECK(virgo_is_pinned(&v, windows[i]));
	}
	/* Allocate the replacement first so this test does not reuse the
	   destroyed window's handle. No desktop switch occurs between pins. */
	replacement = create_window("VirgoTestReplacement", WS_POPUP | WS_VISIBLE,
								0, NULL);
	DestroyWindow(windows[0]);
	boxes = message_boxes;
	virgo_toggle_pin(&v, replacement);
	CHECK(virgo_is_pinned(&v, replacement));
	CHECK(message_boxes == boxes);
	for (i = 1; i < NUM_PINNED; i++) {
		DestroyWindow(windows[i]);
	}
	DestroyWindow(replacement);
	free_desktops(&v);
}

static void check_icons(void)
{
	Virgo v = {0};
	unsigned pack, number, before;
	HICON old;
	char custom[MAX_PATH], *cut;
	GetModuleFileNameA(NULL, custom, sizeof(custom));
	cut = custom + lstrlenA(custom);
	while (cut > custom && *(cut - 1) != '\\') {
		cut--;
	}
	lstrcpyA(cut, "1.ico");
	/* The make target runs from the repo root; never overwrite a fixture. */
	if (!CopyFileA("icons/number/1.ico", custom, TRUE)) {
		fprintf(stderr, "could not create custom icon fixture: %lu\n",
				GetLastError());
		ExitProcess(2);
	}
	trayicon_init(&v);
	CHECK(v.trayicon.nid.hIcon != NULL);
	for (pack = ICON_PACK_DRAWN; pack <= ICON_PACK_CUSTOM; pack++) {
		v.icon_pack = pack;
		for (number = 1; number <= NUM_DESKTOPS; number++) {
			old = v.trayicon.nid.hIcon;
			before = destroyed_icons;
			trayicon_set(&v, number);
			CHECK(v.trayicon.nid.hIcon != NULL);
			CHECK(v.trayicon.nid.hIcon != old);
			CHECK(destroyed_icons == before + 1);
		}
	}
	/* Exit while a loaded icon is active, rather than the drawn fallback. */
	trayicon_set(&v, 1);
	before = destroyed_icons;
	trayicon_deinit(&v);
	CHECK(destroyed_icons == before + 1);
	DeleteFileA(custom);
}

#ifdef VIRGO_VERSION_H
static void check_about_and_version(void)
{
	Virgo v = {0};
	char path[MAX_PATH];
	char version[32];
	wchar_t wide_version[32];
	void *data;
	VS_FIXEDFILEINFO *fixed;
	DWORD size, unused;
	UINT length;
	unsigned lang, boxes;
	wsprintfA(version, "%u.%u.%u", VIRGO_VERSION_MAJOR,
			  VIRGO_VERSION_MINOR, VIRGO_VERSION_PATCH);
	wsprintfW(wide_version, L"%u.%u.%u", VIRGO_VERSION_MAJOR,
			  VIRGO_VERSION_MINOR, VIRGO_VERSION_PATCH);
	CHECK(lstrcmpA(version, VIRGO_VERSION) == 0);
	for (lang = 0; lang < 2; lang++) {
		v.lang = lang;
		boxes = message_boxes;
		virgo_about(&v);
		CHECK(message_boxes == boxes + 1);
		CHECK(wcsstr(last_message, wide_version) != NULL);
		CHECK(wcsstr(last_message, L"MIT") != NULL);
		CHECK(wcsstr(last_message, L"https://github.com/loooinfo/virgo") != NULL);
		CHECK(wcsstr(last_message, L"https://github.com/henkman/virgo") != NULL);
		CHECK(wcsstr(last_message, sizeof(void *) == 8 ? L"64" : L"32") != NULL);
	}
	GetModuleFileNameA(NULL, path, sizeof(path));
	size = GetFileVersionInfoSizeA(path, &unused);
	CHECK(size != 0);
	if (!size) {
		return;
	}
	data = HeapAlloc(GetProcessHeap(), 0, size);
	CHECK(data != NULL);
	if (!data) {
		return;
	}
	CHECK(GetFileVersionInfoA(path, 0, size, data));
	if (VerQueryValueA(data, "\\", (void **)&fixed, &length)) {
		CHECK(HIWORD(fixed->dwFileVersionMS) == VIRGO_VERSION_MAJOR);
		CHECK(LOWORD(fixed->dwFileVersionMS) == VIRGO_VERSION_MINOR);
		CHECK(HIWORD(fixed->dwFileVersionLS) == VIRGO_VERSION_PATCH);
		CHECK(LOWORD(fixed->dwFileVersionLS) == 0);
		CHECK(fixed->dwProductVersionMS == fixed->dwFileVersionMS);
		CHECK(fixed->dwProductVersionLS == fixed->dwFileVersionLS);
	} else {
		CHECK(0);
	}
	HeapFree(GetProcessHeap(), 0, data);
	/* Out-of-range desktop requests must leave state unchanged. */
	v.current = 0;
	v.previous = 0;
	virgo_go_to_desk(&v, NUM_DESKTOPS);
	virgo_move_to_desk(&v, NUM_DESKTOPS);
	CHECK(v.current == 0 && v.previous == 0);
}
#endif

int main(void)
{
	static const char *classes[] = {
		"Shell_TrayWnd", "Shell_SecondaryTrayWnd", "Progman", "WorkerW",
		"NotifyIconOverflowWindow", "TopLevelWindowForOverflowXamlIsland"
	};
	HDESK original, isolated;
	char name[64];
	unsigned i;
	/* Assignment checks CALLBACK compatibility on the 32-bit build. */
	WNDENUMPROC callback = enum_func;
	CHECK(callback != NULL);
	/* Never switch the user's visible desktop or register Virgo hotkeys. */
	original = GetThreadDesktop(GetCurrentThreadId());
	wsprintfA(name, "VirgoWindowFilterTest-%lu", GetCurrentProcessId());
	isolated = CreateDesktopA(name, NULL, NULL, 0, GENERIC_ALL, NULL);
	if (!isolated || !SetThreadDesktop(isolated)) {
		fprintf(stderr, "could not create isolated desktop: %lu\n",
				GetLastError());
		return 2;
	}
	for (i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		check_shell(classes[i]);
	}
	check_applications();
	check_pin_slots();
	check_icons();
#ifdef VIRGO_VERSION_H
	check_about_and_version();
#endif
	SetThreadDesktop(original);
	CloseDesktop(isolated);
	printf("window filter: %u failure(s)\n", failures);
	return failures ? 1 : 0;
}
