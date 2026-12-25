// Foobar Enhancements - accessibility-minded playback helpers for foobar2000.
// Bookmarks, jump-to, playlist snapshots, player controls panel, sleep timer,
// playback speed, and screen reader announcements.

#include <SDK/foobar2000.h>
#include <windows.h>
#include <commctrl.h>
#include <uiautomation.h>
#include <shellapi.h>
#include <atomic>
#include <string>
#include <vector>
#include "resource.h"
#include "wsola.h"
#include "subtitles.h"
#include "sound.h"
#include <mutex>
#include <commdlg.h>
#include <winhttp.h>
#include <thread>
#include <ctime>
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "version.lib")
#include <type_traits>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uiautomationcore.lib")
#pragma comment(lib, "ole32.lib")

#define COMPONENT_NAME "Foobar Enhancements"
#define COMPONENT_VERSION "1.4.7"
#define UPDATE_REPO "TheDominionProject/FooEnhancements"

DECLARE_COMPONENT_VERSION(COMPONENT_NAME, COMPONENT_VERSION,
	"Foobar Enhancements " COMPONENT_VERSION "\n\n"
	"Bookmarks, jump to time or bookmark, playlist snapshots, an accessible player controls panel,\n"
	"sleep timer, playback speed, and screen reader announcements.\n\n"
	"Default shortcuts (main window and Player controls window):\n"
	"Ctrl+B  set quick bookmark\n"
	"Ctrl+Shift+B  add custom bookmark\n"
	"Ctrl+J  jump to time or bookmark\n"
	"Ctrl+Shift+J  jump to quick bookmark\n"
	"Ctrl+T  speak current time\n"
	"Ctrl+Shift+P  player controls window\n"
	"Ctrl+Shift+S  save a copy of the current playlist\n"
	"Ctrl+Shift+U  check for updates and test YouTube\n"
	"Ctrl+Y  open YouTube search (Win+Shift+Y from anywhere)\n"
	"Ctrl+Shift+Period / Comma / Slash  faster / slower / normal speed\n");

VALIDATE_COMPONENT_FILENAME("foo_enhancements.dll");

namespace {

// ---------------------------------------------------------------- helpers

GUID mkguid(const wchar_t* s) { GUID g = {}; CLSIDFromString(s, &g); return g; }

const GUID guid_cfg_quick   = mkguid(L"{cc1851f2-3f08-43b1-bca0-5890899a868a}");
const GUID guid_cfg_custom  = mkguid(L"{f74a0b54-56ed-4765-ac6c-51766289ec37}");
// Per-playlist properties (kept with the playlist, survive renames and restarts)
const GUID guid_prop_quick     = mkguid(L"{4d2a91c3-7e1b-4f60-9a8d-1c5e3b7f2a91}");
const GUID guid_prop_custom    = mkguid(L"{9b7e5f12-3c4d-4a8e-b6f1-2d9c8e7a5b03}");
const GUID guid_prop_protected = mkguid(L"{e3c1a7b5-6d2f-48e9-8a4c-5f1b9d3e7c26}");
const GUID guid_cfg_speed   = mkguid(L"{f3fc404d-b32c-4baa-a844-b8bae8dc988b}");
const GUID guid_cfg_keys    = mkguid(L"{be6d1e8c-2029-4100-8aca-067cd13520ab}");
const GUID guid_cfg_speak   = mkguid(L"{98db8aad-414d-4ebc-992f-7775c94e804c}");
const GUID guid_dsp_speed   = mkguid(L"{f68dc8a9-19f2-48b5-a144-457c052fe810}");
const GUID guid_ui_element  = mkguid(L"{3ff5a6b8-7a3a-4c39-a8b6-87ce3bfeedca}");
const GUID guid_menu_group  = mkguid(L"{bcf97fed-594a-45d7-a018-7ae1b559c622}");
const GUID guid_cmd_base[] = {
	mkguid(L"{214ae00b-7371-44be-9dae-e1df5d8cd64c}"),
	mkguid(L"{af1001b8-4306-4a39-b953-1d0f62dc6c7d}"),
	mkguid(L"{a4bfeaa8-24a8-43f9-81d2-1b33b259cf8f}"),
	mkguid(L"{0f60fef3-17a7-42dd-a841-4aec54e90874}"),
	mkguid(L"{e611a0d9-75aa-4a10-91d2-716e289057cf}"),
	mkguid(L"{a7f9736c-cae5-4b94-8115-6383f057aa91}"),
	mkguid(L"{f285a002-2663-48fd-a6cf-2b1c067650e5}"),
	mkguid(L"{84ae6860-b35b-4707-8042-c46067f16940}"),
	mkguid(L"{2030a85e-15a7-424f-a044-bed6f9f58dd0}"),
	mkguid(L"{376a885c-e8ea-4edb-963c-969077e59869}"),
	mkguid(L"{97ee092e-7470-480d-90a1-945bd93f56a5}"),
	mkguid(L"{1cbe45d5-70a6-464e-80b5-c28b3beec599}"),
	mkguid(L"{5b0e2f61-9a4c-4d1e-8f3a-2c7d6e1b9a40}"),
	mkguid(L"{6c1f3a72-ab5d-4e2f-903b-3d8e7f2cab51}"),
	mkguid(L"{7a2e4b83-bc6e-4f30-a14c-4e9f8a3dbc62}"),
	mkguid(L"{2b8d6c94-cd7f-4a41-b25d-5fa09b4ecd73}"),
	mkguid(L"{8f3c1e27-4a6b-4d95-b0e2-6c7d9a1f3e84}"),
	mkguid(L"{3c732c1f-b00d-4e24-b803-6a912358003f}"),
	mkguid(L"{2a075b10-4cce-4ebf-8ffa-1c3b650cf6e6}"),
	mkguid(L"{a092991c-98b5-4d41-83af-30ed10d3072a}"),
	mkguid(L"{bb15389f-c238-4472-9bb1-ef0fa693058b}"),
	mkguid(L"{4b7d1e93-2a6c-4f08-9e5d-c1a8f3b62e70}"),
	mkguid(L"{e5a1c7d2-9b3f-4a6e-8c40-71d2f9b3a5c8}"),
};

cfg_int cfg_speed_permille(guid_cfg_speed, 1000);
cfg_bool cfg_keys(guid_cfg_keys, true);
cfg_bool cfg_speak(guid_cfg_speak, true);
cfg_bool cfg_subSpeak(mkguid(L"{37a35f0d-bb91-42e2-ae18-86d18ea60aaa}"), true);
cfg_bool cfg_autoUpdate(mkguid(L"{5a8f8ba0-902d-4bd3-a7a2-a8c89022a7e2}"), true);
cfg_int cfg_lastUpdateCheck(mkguid(L"{d1b7e3a4-2c9f-4e81-a6d5-0f3b8c7e9a12}"), 0);
cfg_bool cfg_global(mkguid(L"{c4e9a2d1-5b3f-4c7e-9d2a-8f1e6b4c3a59}"), true);

std::atomic<double> g_speed{ 1.0 };

std::wstring W(const char* s) { return std::wstring(pfc::stringcvt::string_wide_from_utf8(s).get_ptr()); }
pfc::string8 U(const wchar_t* s) { return pfc::string8(pfc::stringcvt::string_utf8_from_wide(s).get_ptr()); }

pfc::string8 fmtTime(double t) {
	if (t < 0) t = 0;
	unsigned s = (unsigned)(t + 0.0001);
	unsigned h = s / 3600, m = (s / 60) % 60, sec = s % 60;
	pfc::string8 out;
	if (h) out << h << ":" << pfc::format_uint(m, 2) << ":" << pfc::format_uint(sec, 2);
	else out << m << ":" << pfc::format_uint(sec, 2);
	return out;
}

pfc::string8 trimStr(const char* in) {
	std::string s = in; size_t a = s.find_first_not_of(" \t\r\n"); if (a == std::string::npos) return "";
	size_t b = s.find_last_not_of(" \t\r\n"); return pfc::string8(s.substr(a, b - a + 1).c_str());
}

// Accepts "90", "1:30", "1:02:03", "+30", "-1:00". Relative values use cur.
bool parseTime(const char* in, double cur, double& out) {
	pfc::string8 s = trimStr(in);
	if (s.is_empty()) return false;
	int sign = 0; const char* p = s.c_str();
	if (*p == '+') { sign = 1; ++p; } else if (*p == '-') { sign = -1; ++p; }
	double total = 0; double part = 0; bool any = false; double frac = 0, fracDiv = 1; bool inFrac = false;
	for (; *p; ++p) {
		if (*p >= '0' && *p <= '9') {
			any = true;
			if (inFrac) { fracDiv *= 10; frac += (*p - '0') / fracDiv; }
			else part = part * 10 + (*p - '0');
		} else if (*p == ':') { total = (total + part) * 60; part = 0; }
		else if (*p == '.' ) { inFrac = true; }
		else if (*p == ' ') {}
		else return false;
	}
	if (!any) return false;
	total += part + frac;
	out = sign == 0 ? total : cur + sign * total;
	if (out < 0) out = 0;
	return true;
}

pfc::string8 trackTitle(metadb_handle_ptr h) {
	if (!h.is_valid()) return "";
	static titleformat_object::ptr script;
	if (!script.is_valid()) titleformat_compiler::get()->compile_safe(script, "[%artist% - ]%title%");
	pfc::string8 out; h->format_title(nullptr, out, script, nullptr);
	return out;
}

// ---------------------------------------------------------------- speech

typedef unsigned long(__stdcall* nvda_speak_t)(const wchar_t*);
typedef unsigned long(__stdcall* nvda_test_t)();
nvda_test_t g_nvdaCancel = nullptr;
HMODULE g_nvdaDll = nullptr; nvda_speak_t g_nvdaSpeak = nullptr; nvda_test_t g_nvdaTest = nullptr; bool g_nvdaTried = false;

void loadNvda() {
	if (g_nvdaTried) return; g_nvdaTried = true;
	pfc::string8 dir = core_api::get_my_full_path(); dir.truncate(dir.scan_filename());
#ifdef _WIN64
	pfc::string8 path = dir; path << "nvdaControllerClient64.dll";
	pfc::string8 alt = dir; alt << "nvdaControllerClient.dll";
#else
	pfc::string8 path = dir; path << "nvdaControllerClient32.dll";
	pfc::string8 alt = dir; alt << "nvdaControllerClient.dll";
#endif
	g_nvdaDll = LoadLibraryW(W(path).c_str());
	if (!g_nvdaDll) g_nvdaDll = LoadLibraryW(W(alt).c_str());
	if (g_nvdaDll) {
		g_nvdaSpeak = (nvda_speak_t)GetProcAddress(g_nvdaDll, "nvdaController_speakText");
		g_nvdaTest = (nvda_test_t)GetProcAddress(g_nvdaDll, "nvdaController_testIfRunning");
		g_nvdaCancel = (nvda_test_t)GetProcAddress(g_nvdaDll, "nvdaController_cancelSpeech");
	}
}

void speak(const char* text) {
	FB2K_console_formatter() << "Foobar Enhancements: " << text;
	if (!cfg_speak.get()) return;
	std::wstring w = W(text);
	loadNvda();
	if (g_nvdaSpeak && g_nvdaTest && g_nvdaTest() == 0) { if (g_nvdaCancel) g_nvdaCancel(); g_nvdaSpeak(w.c_str()); return; }
	// Fallback: UI Automation notification. NVDA, JAWS and Narrator read these.
	HWND hwnd = GetForegroundWindow();
	DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
	if (!hwnd || pid != GetCurrentProcessId()) hwnd = core_api::get_main_window();
	IRawElementProviderSimple* prov = nullptr;
	if (SUCCEEDED(UiaHostProviderFromHwnd(hwnd, &prov)) && prov) {
		BSTR b = SysAllocString(w.c_str()); BSTR id = SysAllocString(L"FoobarEnhancements");
		UiaRaiseNotificationEvent(prov, NotificationKind_ActionCompleted, NotificationProcessing_ImportantMostRecent, b, id);
		SysFreeString(b); SysFreeString(id); prov->Release();
	}
}

// ---------------------------------------------------------------- input dialog

struct InputArgs { std::wstring title, prompt, value; };

INT_PTR CALLBACK InputProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_INITDIALOG: {
		auto a = (InputArgs*)lp; SetWindowLongPtrW(wnd, DWLP_USER, lp);
		SetWindowTextW(wnd, a->title.c_str());
		SetDlgItemTextW(wnd, IDC_PROMPT, a->prompt.c_str());
		SetDlgItemTextW(wnd, IDC_INPUT, a->value.c_str());
		HWND e = GetDlgItem(wnd, IDC_INPUT); SetFocus(e); SendMessageW(e, EM_SETSEL, 0, -1);
		return FALSE;
	}
	case WM_COMMAND:
		if (LOWORD(wp) == IDOK) {
			auto a = (InputArgs*)GetWindowLongPtrW(wnd, DWLP_USER);
			wchar_t buf[1024]; GetDlgItemTextW(wnd, IDC_INPUT, buf, 1024); a->value = buf;
			EndDialog(wnd, IDOK); return TRUE;
		}
		if (LOWORD(wp) == IDCANCEL) { EndDialog(wnd, IDCANCEL); return TRUE; }
	}
	return FALSE;
}

HWND dialogParent() {
	HWND a = GetActiveWindow();
	return a ? a : core_api::get_main_window();
}

bool askText(const char* title, const char* prompt, pfc::string8& value) {
	InputArgs a{ W(title), W(prompt), W(value) };
	if (DialogBoxParamW(core_api::get_my_instance(), MAKEINTRESOURCEW(IDD_INPUT), dialogParent(), InputProc, (LPARAM)&a) != IDOK) return false;
	value = U(a.value.c_str());
	return true;
}

// ---------------------------------------------------------------- bookmarks

struct Bookmark { pfc::string8 name, path; uint32_t subsong = 0; double time = 0; };

bool parseBookmark(const char* line, Bookmark& b) {
	pfc::list_t<pfc::string8> parts; pfc::splitStringSimple_toList(parts, '\t', line);
	if (parts.get_count() < 4) return false;
	b.name = parts[0]; b.path = parts[1]; b.subsong = (uint32_t)atoi(parts[2]); b.time = atof(parts[3]);
	return !b.path.is_empty();
}
pfc::string8 sanitize(const char* s) { pfc::string8 o = s; o.replace_char('\t', ' '); o.replace_char('\n', ' '); o.replace_char('\r', ' '); return o; }
pfc::string8 serialize(const Bookmark& b) {
	pfc::string8 o; o << sanitize(b.name) << "\t" << b.path << "\t" << b.subsong << "\t" << pfc::format_float(b.time, 0, 3);
	return o;
}

size_t curPlaylist() { return playlist_manager::get()->get_active_playlist(); }
pfc::string8 playlistName(size_t pl) { pfc::string8 n; if (pl != SIZE_MAX) playlist_manager::get()->playlist_get_name(pl, n); return n; }

pfc::string8 getProp(size_t pl, const GUID& g) {
	pfc::array_t<uint8_t> d;
	if (pl == SIZE_MAX || pl >= playlist_manager::get()->get_playlist_count()) return "";
	if (!playlist_manager_v2::get()->playlist_get_property(pl, g, d)) return "";
	pfc::string8 out; out.set_string((const char*)d.get_ptr(), d.get_size()); return out;
}
void setProp(size_t pl, const GUID& g, const char* v) {
	if (pl == SIZE_MAX) return;
	pfc::array_t<uint8_t> d; d.set_data_fromptr((const uint8_t*)v, strlen(v));
	playlist_manager_v2::get()->playlist_set_property(pl, g, d);
}

std::vector<Bookmark> loadCustom(size_t pl) {
	std::vector<Bookmark> v; pfc::string8 all = getProp(pl, guid_prop_custom);
	pfc::list_t<pfc::string8> lines; pfc::splitStringSimple_toList(lines, '\n', all);
	for (size_t i = 0; i < lines.get_count(); ++i) { Bookmark b; if (parseBookmark(lines[i], b)) v.push_back(b); }
	return v;
}
void saveCustom(const std::vector<Bookmark>& v, size_t pl) {
	pfc::string8 all; for (auto& b : v) all << serialize(b) << "\n";
	setProp(pl, guid_prop_custom, all);
}
bool loadQuick(Bookmark& b) { return parseBookmark(getProp(curPlaylist(), guid_prop_quick), b); }

// "track 3 of 12" for a track in a playlist, or "" when it isn't there.
pfc::string8 trackNumber(size_t pl, metadb_handle_ptr h) {
	pfc::string8 out; auto pm = playlist_manager::get();
	if (pl == SIZE_MAX || pl >= pm->get_playlist_count() || !h.is_valid()) return out;
	const size_t n = pm->playlist_get_item_count(pl);
	size_t playPl, playItem;
	if (pm->get_playing_item_location(&playPl, &playItem) && playPl == pl && playItem < n && pm->playlist_get_item_handle(pl, playItem) == h) {
		out << "track " << (playItem + 1) << " of " << n; return out;
	}
	for (size_t i = 0; i < n; ++i) if (pm->playlist_get_item_handle(pl, i) == h) { out << "track " << (i + 1) << " of " << n; break; }
	return out;
}
// "track 3 of 12, Artist - Title, at 1:23"
pfc::string8 whereText(size_t pl, metadb_handle_ptr h, double t) {
	pfc::string8 out = trackNumber(pl, h);
	if (!out.is_empty()) out << ", ";
	out << trackTitle(h) << ", at " << fmtTime(t);
	return out;
}
pfc::string8 bookmarkWhere(const Bookmark& b) { return whereText(curPlaylist(), metadb::get()->handle_create(b.path, b.subsong), b.time); }

bool currentPosition(Bookmark& b) {
	auto pc = playback_control::get(); metadb_handle_ptr np;
	if (!pc->get_now_playing(np)) return false;
	b.path = np->get_path(); b.subsong = np->get_subsong_index(); b.time = pc->playback_get_position();
	return true;
}

pfc::string8 bookmarkTrackTitle(const Bookmark& b) {
	return trackTitle(metadb::get()->handle_create(b.path, b.subsong));
}

void setQuickBookmark() {
	Bookmark b; b.name = "Quick bookmark";
	if (!currentPosition(b)) { speak("Nothing is playing"); return; }
	size_t pl = curPlaylist(); if (pl == SIZE_MAX) { speak("No playlist selected"); return; }
	setProp(pl, guid_prop_quick, serialize(b));
	pfc::string8 msg; msg << "Bookmark set, " << bookmarkWhere(b); speak(msg);
}

void addCustomBookmark() {
	Bookmark b;
	if (!currentPosition(b)) { speak("Nothing is playing"); return; }
	pfc::string8 name; name << bookmarkTrackTitle(b) << " at " << fmtTime(b.time);
	if (!askText("Add custom bookmark", "Bookmark name:", name)) return;
	b.name = name.is_empty() ? fmtTime(b.time) : name;
	size_t pl = curPlaylist(); if (pl == SIZE_MAX) { speak("No playlist selected"); return; }
	auto v = loadCustom(pl); v.push_back(b); saveCustom(v, pl);
	pfc::string8 msg; msg << "Bookmark " << b.name << " added, " << bookmarkWhere(b); speak(msg);
}

// Pending seek applied when a requested track starts.
metadb_handle_ptr g_pendingTrack; double g_pendingTime = 0; bool g_pendingPause = false;

void seekTo(metadb_handle_ptr h, double t) {
	auto pc = playback_control::get(); metadb_handle_ptr np;
	if (pc->get_now_playing(np) && np == h) {
		pc->playback_seek(t);
		if (pc->is_paused()) pc->pause(false);
		return;
	}
	g_pendingTrack = h; g_pendingTime = t; g_pendingPause = false;
	auto pm = playlist_manager::get();
	const size_t plCount = pm->get_playlist_count();
	// Prefer the active playlist, then the others.
	size_t active = pm->get_active_playlist();
	for (size_t k = 0; k <= plCount; ++k) {
		size_t pl = (k == 0) ? active : k - 1;
		if (pl == SIZE_MAX || pl >= plCount || (k > 0 && pl == active)) continue;
		const size_t n = pm->playlist_get_item_count(pl);
		for (size_t i = 0; i < n; ++i) {
			if (pm->playlist_get_item_handle(pl, i) == h) {
				pm->playlist_set_focus_item(pl, i);
				pm->playlist_execute_default_action(pl, i);
				return;
			}
		}
	}
	// Not in any playlist: add to the active playlist and play it.
	if (active == SIZE_MAX) { active = pm->create_playlist("Bookmarks", SIZE_MAX, SIZE_MAX); pm->set_active_playlist(active); }
	metadb_handle_list l; l.add_item(h);
	size_t idx = pm->playlist_get_item_count(active);
	pm->playlist_add_items(active, l, pfc::bit_array_false());
	pm->playlist_set_focus_item(active, idx);
	pm->playlist_execute_default_action(active, idx);
}

void jumpToBookmark(const Bookmark& b) {
	seekTo(metadb::get()->handle_create(b.path, b.subsong), b.time);
	pfc::string8 msg; msg << "Jumped to " << b.name << ", " << bookmarkWhere(b); speak(msg);
}

void jumpToQuick() {
	Bookmark b; if (!loadQuick(b)) { speak("No quick bookmark in this playlist"); return; }
	b.name = "bookmark"; jumpToBookmark(b);
}

// ---------------------------------------------------------------- subtitles

std::vector<SubCue> g_subCues; std::wstring g_subName; metadb_handle_ptr g_subTrack;
int g_subIdx = -1; std::wstring g_subText;
std::wstring g_subAvailPath; std::vector<SubCue> g_subAvailTag; // what the playing track offers
void notifySubs();

std::wstring fileNameOf(const std::wstring& p) { size_t s = p.find_last_of(L"\\/"); return s == std::wstring::npos ? p : p.substr(s + 1); }

bool nativePath(metadb_handle_ptr h, std::wstring& out) {
	if (!h.is_valid()) return false;
	pfc::string8 np;
	if (!filesystem::g_get_native_path(h->get_path(), np)) return false;
	out = W(np); return !out.empty() && out.find(L"://") == std::wstring::npos;
}

// Looks for "track.srt", "track.en.srt" and so on next to the file, then synced lyrics tags.
void scanTrackSubs(metadb_handle_ptr h) {
	g_subAvailPath.clear(); g_subAvailTag.clear();
	std::wstring path;
	if (nativePath(h, path)) {
		size_t dot = path.find_last_of(L'.'), slash = path.find_last_of(L"\\/");
		std::wstring base = (dot != std::wstring::npos && (slash == std::wstring::npos || dot > slash)) ? path.substr(0, dot) : path;
		for (auto ext : { L".srt", L".vtt", L".lrc" }) {
			if (GetFileAttributesW((base + ext).c_str()) != INVALID_FILE_ATTRIBUTES) { g_subAvailPath = base + ext; break; }
		}
		if (g_subAvailPath.empty()) {
			for (auto ext : { L".srt", L".vtt", L".lrc" }) {
				WIN32_FIND_DATAW fd; HANDLE f = FindFirstFileW((base + L".*" + ext).c_str(), &fd);
				if (f != INVALID_HANDLE_VALUE) { FindClose(f); g_subAvailPath = path.substr(0, slash + 1) + fd.cFileName; break; }
			}
		}
	}
	if (g_subAvailPath.empty() && h.is_valid()) {
		auto info = h->get_info_ref();
		if (info.is_valid()) {
			for (auto field : { "SYNCEDLYRICS", "LYRICS", "UNSYNCEDLYRICS", "UNSYNCED LYRICS" }) {
				const char* v = info->info().meta_get(field, 0);
				if (v) { auto c = subs::parseAny(W(v)); if (!c.empty()) { g_subAvailTag = std::move(c); break; } }
			}
		}
	}
}

void setSubCues(std::vector<SubCue> cues, const std::wstring& name, metadb_handle_ptr track) {
	g_subCues = std::move(cues); g_subName = name; g_subTrack = track; g_subIdx = -1; g_subText.clear();
	notifySubs();
}

void subsOff(bool announce) {
	bool had = !g_subCues.empty();
	g_subCues.clear(); g_subName.clear(); g_subTrack.release(); g_subIdx = -1; g_subText.clear();
	notifySubs();
	if (announce && had) speak("Subtitles off");
}

bool useTrackSubs(bool announce) {
	metadb_handle_ptr np; if (!playback_control::get()->get_now_playing(np)) { if (announce) speak("Nothing is playing"); return false; }
	if (!g_subAvailPath.empty()) {
		std::wstring text; auto cues = subs::readFile(g_subAvailPath, text) ? subs::parseAny(text) : std::vector<SubCue>();
		if (!cues.empty()) {
			setSubCues(std::move(cues), fileNameOf(g_subAvailPath), np);
			if (announce) { pfc::string8 m; m << "Subtitles on, " << U(g_subName.c_str()); speak(m); }
			return true;
		}
	}
	if (!g_subAvailTag.empty()) {
		setSubCues(g_subAvailTag, L"lyrics in the track", np);
		if (announce) speak("Subtitles on, from the track's lyrics");
		return true;
	}
	if (announce) speak("This track has no subtitles. Use Load subtitle file.");
	return false;
}

void loadSubtitleFile() {
	metadb_handle_ptr np; if (!playback_control::get()->get_now_playing(np)) { speak("Play the track first, then load its subtitles"); return; }
	wchar_t file[MAX_PATH] = L"";
	std::wstring dir; if (nativePath(np, dir)) dir = dir.substr(0, dir.find_last_of(L"\\/"));
	OPENFILENAMEW of = { sizeof(of) };
	of.hwndOwner = dialogParent();
	of.lpstrFilter = L"Subtitles and lyrics (*.srt;*.vtt;*.lrc;*.txt)\0*.srt;*.vtt;*.lrc;*.txt\0All files\0*.*\0";
	of.lpstrFile = file; of.nMaxFile = MAX_PATH; of.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
	of.lpstrTitle = L"Load subtitle file"; of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
	if (!GetOpenFileNameW(&of)) return;
	std::wstring text;
	if (!subs::readFile(file, text)) { speak("Could not read that file"); return; }
	auto cues = subs::parseAny(text);
	if (cues.empty()) { speak("No timed lines were found in that file"); return; }
	setSubCues(std::move(cues), fileNameOf(file), np);
	pfc::string8 m; m << "Subtitles on, " << U(g_subName.c_str()) << ", " << (unsigned)g_subCues.size() << " lines"; speak(m);
}

pfc::string8 subButtonLabel() {
	pfc::string8 s = "Subtitles: ";
	if (!g_subCues.empty()) s << "on";
	else if (!g_subAvailPath.empty() || !g_subAvailTag.empty()) s << "off, available";
	else s << "off";
	return s;
}

void CALLBACK SubTick(HWND, UINT, UINT_PTR, DWORD) {
	if (g_subCues.empty()) return;
	auto pc = playback_control::get(); metadb_handle_ptr np;
	if (!pc->get_now_playing(np) || np != g_subTrack) return;
	int idx = subs::find(g_subCues, pc->playback_get_position());
	if (idx == g_subIdx) return;
	g_subIdx = idx;
	std::wstring t = idx >= 0 ? g_subCues[idx].text : L"";
	if (t == g_subText) return;
	g_subText = t; notifySubs();
	if (!t.empty() && cfg_subSpeak.get() && !pc->is_paused()) speak(U(t.c_str()));
}

void onNewTrackSubs(metadb_handle_ptr t) {
	scanTrackSubs(t);
	if (g_subTrack.is_valid() && g_subTrack != t) subsOff(false);
	if (g_subCues.empty() && (!g_subAvailPath.empty() || !g_subAvailTag.empty())) useTrackSubs(false);
	notifySubs();
}

class PlayCb : public play_callback_static {
public:
	unsigned get_flags() override { return flag_on_playback_new_track | flag_on_playback_stop; }
	void on_playback_new_track(metadb_handle_ptr t) override {
		fb2k::inMainThread([t] { onNewTrackSubs(t); });
		if (g_pendingTrack.is_valid() && t == g_pendingTrack) {
			double tm = g_pendingTime; bool pause = g_pendingPause; g_pendingTrack.release(); g_pendingPause = false;
			fb2k::inMainThread([tm, pause] {
				auto pc = playback_control::get();
				if (tm > 0) pc->playback_seek(tm);
				if (pause) pc->pause(true);
			});
		}
	}
	void on_playback_starting(play_control::t_track_command, bool) override {}
	void on_playback_stop(play_control::t_stop_reason r) override { if (r != play_control::stop_reason_starting_another) fb2k::inMainThread([] { g_subText.clear(); g_subIdx = -1; notifySubs(); }); }
	void on_playback_seek(double) override {}
	void on_playback_pause(bool) override {}
	void on_playback_edited(metadb_handle_ptr) override {}
	void on_playback_dynamic_info(const file_info&) override {}
	void on_playback_dynamic_info_track(const file_info&) override {}
	void on_playback_time(double) override {}
	void on_volume_change(float) override {}
};
static play_callback_static_factory_t<PlayCb> g_playcb;

// ---------------------------------------------------------------- jump dialog

struct JumpState { std::vector<Bookmark> bms; size_t pl = SIZE_MAX; };

void fillBookmarkList(HWND wnd, JumpState* s) {
	HWND l = GetDlgItem(wnd, IDC_BM_LIST);
	SendMessageW(l, LB_RESETCONTENT, 0, 0);
	for (auto& b : s->bms) {
		pfc::string8 t; t << b.name << ", "; pfc::string8 num = trackNumber(s->pl, metadb::get()->handle_create(b.path, b.subsong)); if (!num.is_empty()) t << num << ", "; t << fmtTime(b.time);
		SendMessageW(l, LB_ADDSTRING, 0, (LPARAM)W(t).c_str());
	}
	if (!s->bms.empty()) SendMessageW(l, LB_SETCURSEL, 0, 0);
	Bookmark q; pfc::string8 qt = "Jump to &quick bookmark";
	if (loadQuick(q)) qt << " (" << bookmarkWhere(q) << ")";
	else qt << " (none set in this playlist)";
	SetDlgItemTextW(wnd, IDC_JUMP_QUICK, W(qt).c_str());
}

int selectedBookmark(HWND wnd) { return (int)SendDlgItemMessageW(wnd, IDC_BM_LIST, LB_GETCURSEL, 0, 0); }

INT_PTR CALLBACK JumpProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
	auto s = (JumpState*)GetWindowLongPtrW(wnd, DWLP_USER);
	switch (msg) {
	case WM_INITDIALOG: {
		SetWindowLongPtrW(wnd, DWLP_USER, lp); s = (JumpState*)lp;
		s->pl = curPlaylist(); s->bms = loadCustom(s->pl); fillBookmarkList(wnd, s);
		{ pfc::string8 t; t << "Jump to, playlist " << playlistName(s->pl); SetWindowTextW(wnd, W(t).c_str()); }
		auto pc = playback_control::get();
		if (pc->is_playing()) SetDlgItemTextW(wnd, IDC_TIME_EDIT, W(fmtTime(pc->playback_get_position())).c_str());
		HWND e = GetDlgItem(wnd, IDC_TIME_EDIT); SetFocus(e); SendMessageW(e, EM_SETSEL, 0, -1);
		return FALSE;
	}
	case WM_COMMAND: {
		int id = LOWORD(wp);
		if (id == IDOK) id = (GetFocus() == GetDlgItem(wnd, IDC_BM_LIST)) ? IDC_BM_JUMP : IDC_JUMP_TIME;
		if (id == IDC_BM_LIST && HIWORD(wp) == LBN_DBLCLK) id = IDC_BM_JUMP;
		switch (id) {
		case IDC_JUMP_TIME: {
			auto pc = playback_control::get();
			if (!pc->is_playing()) { speak("Nothing is playing"); return TRUE; }
			wchar_t buf[64]; GetDlgItemTextW(wnd, IDC_TIME_EDIT, buf, 64);
			double t;
			if (!parseTime(U(buf), pc->playback_get_position(), t)) { speak("Invalid time. Use minutes colon seconds, like 1:23"); return TRUE; }
			double len = pc->playback_get_length();
			if (len > 0 && t > len) t = len - 1;
			pc->playback_seek(t);
			pfc::string8 m; m << "Jumped to " << fmtTime(t); speak(m);
			EndDialog(wnd, IDOK); return TRUE;
		}
		case IDC_JUMP_QUICK: EndDialog(wnd, IDOK); jumpToQuick(); return TRUE;
		case IDC_BM_JUMP: {
			int i = selectedBookmark(wnd);
			if (i < 0 || i >= (int)s->bms.size()) { speak("No bookmark selected"); return TRUE; }
			Bookmark b = s->bms[i]; EndDialog(wnd, IDOK); jumpToBookmark(b); return TRUE;
		}
		case IDC_BM_RENAME: {
			int i = selectedBookmark(wnd); if (i < 0 || i >= (int)s->bms.size()) return TRUE;
			pfc::string8 n = s->bms[i].name;
			if (askText("Rename bookmark", "New name:", n) && !n.is_empty()) {
				s->bms[i].name = n; saveCustom(s->bms, s->pl); fillBookmarkList(wnd, s);
				SendDlgItemMessageW(wnd, IDC_BM_LIST, LB_SETCURSEL, i, 0);
			}
			SetFocus(GetDlgItem(wnd, IDC_BM_LIST));
			return TRUE;
		}
		case IDC_BM_DELETE: {
			int i = selectedBookmark(wnd); if (i < 0 || i >= (int)s->bms.size()) return TRUE;
			pfc::string8 m; m << "Deleted " << s->bms[i].name;
			s->bms.erase(s->bms.begin() + i); saveCustom(s->bms, s->pl); fillBookmarkList(wnd, s);
			if (!s->bms.empty()) SendDlgItemMessageW(wnd, IDC_BM_LIST, LB_SETCURSEL, (WPARAM)(i < (int)s->bms.size() ? i : i - 1), 0);
			SetFocus(GetDlgItem(wnd, IDC_BM_LIST));
			speak(m); return TRUE;
		}
		case IDC_BM_ADD: addCustomBookmark(); s->bms = loadCustom(s->pl); fillBookmarkList(wnd, s);
			SendDlgItemMessageW(wnd, IDC_BM_LIST, LB_SETCURSEL, s->bms.size() - 1, 0); return TRUE;
		case IDCANCEL: EndDialog(wnd, IDCANCEL); return TRUE;
		}
		break;
	}
	}
	return FALSE;
}

bool g_jumpOpen = false;
void showJumpDialog() {
	if (g_jumpOpen) return; g_jumpOpen = true;
	JumpState s;
	DialogBoxParamW(core_api::get_my_instance(), MAKEINTRESOURCEW(IDD_JUMP), dialogParent(), JumpProc, (LPARAM)&s);
	g_jumpOpen = false;
}

// ---------------------------------------------------------------- misc commands

void speakTime() {
	auto pc = playback_control::get(); metadb_handle_ptr np;
	if (!pc->get_now_playing(np)) { speak("Stopped"); return; }
	pfc::string8 m; m << fmtTime(pc->playback_get_position());
	double len = pc->playback_get_length();
	if (len > 0) m << " of " << fmtTime(len);
	if (pc->is_paused()) m << ", paused";
	if (g_speed.load() != 1.0) m << ", speed " << pfc::format_float(g_speed.load(), 0, 2) << "x";
	m << ", " << trackTitle(np);
	{ size_t pp, pi; pfc::string8 num; if (playlist_manager::get()->get_playing_item_location(&pp, &pi)) num = trackNumber(pp, np); if (!num.is_empty()) m << ", " << num; }
	speak(m);
}

// ---- protected playlists: warn before a load clears them

bool isProtected(size_t pl) { return getProp(pl, guid_prop_protected) == "1"; }

class ProtectLock : public playlist_lock {
public:
	size_t m_index = SIZE_MAX;
	ULONGLONG m_denyAddUntil = 0;
	bool query_items_add(t_size, const pfc::list_base_const_t<metadb_handle_ptr>&, const bit_array&) override {
		// After the user says No to clearing, also refuse the load that follows it.
		return GetTickCount64() >= m_denyAddUntil;
	}
	bool query_items_reorder(const t_size*, t_size) override { return true; }
	bool query_items_remove(const bit_array& mask, bool force) override {
		if (force) return true;
		auto pm = playlist_manager::get();
		size_t n = pm->playlist_get_item_count(m_index);
		if (n == 0) return true;
		for (size_t i = 0; i < n; ++i) if (!mask.get(i)) return true; // only partly removing: fine
		pfc::string8 msg;
		msg << "Warning: you're about to load into a saved playlist, which will clear the existing playlist ("
			<< n << (n == 1 ? " track" : " tracks") << "). Proceed?\n\nCurrent playlist is " << playlistName(m_index) << ".";
		speak("Warning");
		int r = MessageBoxW(dialogParent(), W(msg).c_str(), L"Foobar Enhancements", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
		if (r == IDYES) return true;
		m_denyAddUntil = GetTickCount64() + 2000;
		speak("Cancelled. Playlist kept.");
		return false;
	}
	bool query_item_replace(t_size, const metadb_handle_ptr&, const metadb_handle_ptr&) override { return true; }
	bool query_playlist_rename(const char*, t_size) override { return true; }
	bool query_playlist_remove() override { return true; }
	bool execute_default_action(t_size) override { return false; }
	void on_playlist_index_change(t_size i) override { m_index = i; }
	void on_playlist_remove() override;
	void get_lock_name(pfc::string_base& out) override { out = "Protected (Foobar Enhancements)"; }
	void show_ui() override {}
	t_uint32 get_filter_mask() override { return filter_add | filter_remove; }
};

std::vector<service_ptr_t<ProtectLock>> g_locks;

void ProtectLock::on_playlist_remove() {
	for (size_t i = 0; i < g_locks.size(); ++i) if (g_locks[i].get_ptr() == this) { g_locks.erase(g_locks.begin() + i); break; }
}

service_ptr_t<ProtectLock> findLock(size_t pl) {
	for (auto& l : g_locks) if (l->m_index == pl) return l;
	return nullptr;
}

bool installLock(size_t pl) {
	if (findLock(pl).is_valid()) return true;
	auto l = fb2k::service_new<ProtectLock>(); l->m_index = pl;
	if (!playlist_manager::get()->playlist_lock_install(pl, l)) return false;
	g_locks.push_back(l); return true;
}

void setProtected(size_t pl, bool on) {
	if (pl == SIZE_MAX) return;
	setProp(pl, guid_prop_protected, on ? "1" : "0");
	if (on) installLock(pl);
	else if (auto l = findLock(pl); l.is_valid()) {
		playlist_manager::get()->playlist_lock_uninstall(pl, l);
		for (size_t i = 0; i < g_locks.size(); ++i) if (g_locks[i] == l) { g_locks.erase(g_locks.begin() + i); break; }
	}
}

void toggleProtectCurrent() {
	size_t pl = curPlaylist(); if (pl == SIZE_MAX) { speak("No playlist selected"); return; }
	bool on = !isProtected(pl);
	if (on && playlist_manager::get()->playlist_lock_is_present(pl) && !findLock(pl).is_valid()) {
		speak("This playlist is already locked by something else, such as an autoplaylist"); return;
	}
	setProtected(pl, on);
	pfc::string8 m; m << playlistName(pl) << (on ? " is now protected" : " is no longer protected"); speak(m);
}

void installAllLocks() {
	auto pm = playlist_manager::get();
	for (size_t i = 0, n = pm->get_playlist_count(); i < n; ++i) if (isProtected(i)) installLock(i);
}

void savePlaylistCopy() {
	auto pm = playlist_manager::get();
	size_t active = pm->get_active_playlist();
	if (active == SIZE_MAX) { speak("No active playlist"); return; }
	pfc::string8 cur; pm->playlist_get_name(active, cur);
	pfc::string8 name; name << cur << " copy";
	if (!askText("Save playlist copy", "Name for the saved playlist:", name) || name.is_empty()) return;
	// Remember where we are before making the copy.
	auto pc = playback_control::get();
	metadb_handle_ptr np; bool playing = pc->get_now_playing(np);
	double pos = playing ? pc->playback_get_position() : 0; bool paused = playing && pc->is_paused();
	size_t playPl = SIZE_MAX, playItem = SIZE_MAX;
	if (playing) pm->get_playing_item_location(&playPl, &playItem);
	size_t focus = pm->playlist_get_focus_item(active);

	metadb_handle_list items; pm->playlist_get_all_items(active, items);
	size_t idx = pm->create_playlist(name, SIZE_MAX, SIZE_MAX);
	pm->playlist_add_items(idx, items, pfc::bit_array_false());
	setProtected(idx, true);
	pm->set_active_playlist(idx);

	// Find the playing track in the copy: same position if it played from the original, else search.
	size_t target = SIZE_MAX;
	if (playing) {
		if (playPl == active && playItem < items.get_count() && items[playItem] == np) target = playItem;
		else for (size_t i = 0; i < items.get_count(); ++i) if (items[i] == np) { target = i; break; }
	}
	pfc::string8 m; m << "Saved playlist " << name << " with " << items.get_count() << (items.get_count() == 1 ? " track" : " tracks") << ", protected";
	if (target != SIZE_MAX) {
		pm->playlist_set_focus_item(idx, target);
		pm->playlist_set_selection_single(idx, target, true);
		g_pendingTrack = np; g_pendingTime = pos; g_pendingPause = paused;
		pm->playlist_execute_default_action(idx, target);
		m << ". Now playing from it at " << fmtTime(pos);
	} else {
		if (focus < items.get_count()) pm->playlist_set_focus_item(idx, focus);
		m << ". Switched to it";
	}
	speak(m);
}

// ---- playback speed (keeps pitch: WSOLA time stretching)

class SpeedDsp : public dsp_impl_base {
public:
	SpeedDsp(const dsp_preset&) {}
	static GUID g_get_guid() { return guid_dsp_speed; }
	static void g_get_name(pfc::string_base& p) { p = "Playback speed (Foobar Enhancements)"; }
	static bool g_get_default_preset(dsp_preset& p) { p.set_owner(guid_dsp_speed); p.set_data(nullptr, 0); return true; }
	static bool g_have_config_popup() { return false; }
	static void g_show_config_popup(const dsp_preset&, HWND, dsp_preset_edit_callback&) {}
	bool on_chunk(audio_chunk* c, abort_callback&) override {
		double s = g_speed.load();
		if (s == 1.0 && !m_ws.started()) return true; // untouched at normal speed
		unsigned nch = c->get_channels(), rate = c->get_sample_rate();
		if (nch != m_ws.channels() || rate != m_ws.rate()) {
			if (m_ws.started()) emitDrain();
			m_ws.setup(nch, rate); m_cfg = c->get_channel_config();
		}
		m_out.clear();
		const audio_sample* src = c->get_data(); size_t frames = c->get_sample_count();
		m_tmp.assign(src, src + frames * nch); m_ws.process(m_tmp.data(), frames, s, m_out);
		if (m_out.empty()) return false;
		setChunk(c, m_out);
		return true;
	}
	void on_endofplayback(abort_callback&) override { emitDrain(); }
	void on_endoftrack(abort_callback&) override {}
	void flush() override { if (m_ws.channels()) m_ws.reset(); }
	double get_latency() override { return m_ws.started() ? m_ws.latencySeconds() : 0; }
	bool need_track_change_mark() override { return false; }
private:
	void setChunk(audio_chunk* c, const std::vector<float>& d) {
		size_t frames = d.size() / m_ws.channels();
		m_conv.assign(d.begin(), d.end()); c->set_data(m_conv.data(), frames, m_ws.channels(), m_ws.rate(), m_cfg);
	}
	void emitDrain() {
		m_out.clear(); m_ws.drain(m_out);
		if (!m_out.empty()) setChunk(insert_chunk(m_out.size()), m_out);
	}
	Wsola m_ws; unsigned m_cfg = 0;
	std::vector<float> m_out, m_tmp;
	std::vector<audio_sample> m_conv;
};
static dsp_factory_t<SpeedDsp> g_speeddsp;

const double kSpeeds[] = { 0.5, 0.6, 0.7, 0.75, 0.8, 0.9, 1.0, 1.1, 1.2, 1.25, 1.3, 1.4, 1.5, 1.75, 2.0, 2.5, 3.0 };
const int kSpeedCount = sizeof(kSpeeds) / sizeof(kSpeeds[0]);

void notifyPanels();

void setSpeed(double v, bool announce = true) {
	if (v < 0.25) v = 0.25; if (v > 3.0) v = 3.0;
	g_speed = v; cfg_speed_permille = (int64_t)(v * 1000 + 0.5);
	if (v != 1.0) {
		dsp_preset_impl p; SpeedDsp::g_get_default_preset(p);
		dsp_preset_impl existing;
		if (!dsp_config_manager::get()->core_query_dsp(guid_dsp_speed, existing))
			dsp_config_manager::get()->core_enable_dsp(p, dsp_config_manager::default_insert_last);
	}
	if (announce) { pfc::string8 m; m << "Speed " << pfc::format_float(v, 0, 2) << "x"; speak(m); }
	notifyPanels();
}
void stepSpeed(int dir) {
	double cur = g_speed.load(); int best = 6;
	for (int i = 0; i < kSpeedCount; ++i) if (kSpeeds[i] <= cur + 1e-6) best = i;
	if (dir > 0 && kSpeeds[best] < cur - 1e-6) {} // between steps: next up is best+1
	int n = best + dir; if (dir > 0 && kSpeeds[best] < cur - 1e-6) n = best + 1;
	if (n < 0) n = 0; if (n >= kSpeedCount) n = kSpeedCount - 1;
	setSpeed(kSpeeds[n]);
}

// ---- sleep timer

ULONGLONG g_sleepEnd = 0; bool g_sleepEndOfTrack = false;

pfc::string8 sleepLabel() {
	pfc::string8 s = "Sleep timer: ";
	if (g_sleepEndOfTrack) s << "end of track";
	else if (g_sleepEnd) { ULONGLONG now = GetTickCount64(); s << fmtTime(g_sleepEnd > now ? (g_sleepEnd - now) / 1000.0 : 0) << " left"; }
	else s << "off";
	return s;
}

void sleepTimerDialog() {
	pfc::string8 v = g_sleepEnd ? "0" : "30";
	if (!askText("Sleep timer",
		"Stop playback after how many minutes? Type 0 to turn the timer off, or E to stop at the end of the current track.", v)) return;
	pfc::string8 t = trimStr(v);
	auto pc = playback_control::get();
	if (t == "e" || t == "E") {
		g_sleepEnd = 0; g_sleepEndOfTrack = true; pc->set_stop_after_current(true);
		speak("Playback will stop at the end of this track"); notifyPanels(); return;
	}
	double mins = atof(t);
	if (g_sleepEndOfTrack) { pc->set_stop_after_current(false); g_sleepEndOfTrack = false; }
	if (mins <= 0) { g_sleepEnd = 0; speak("Sleep timer off"); }
	else {
		g_sleepEnd = GetTickCount64() + (ULONGLONG)(mins * 60000);
		pfc::string8 m; m << "Sleep timer set for " << pfc::format_float(mins, 0, mins == (int)mins ? 0 : 1) << " minutes"; speak(m);
	}
	notifyPanels();
}

void CALLBACK SleepTick(HWND, UINT, UINT_PTR, DWORD) {
	if (g_sleepEndOfTrack && !playback_control::get()->get_stop_after_current()) { g_sleepEndOfTrack = false; notifyPanels(); }
	if (g_sleepEnd && GetTickCount64() >= g_sleepEnd) {
		g_sleepEnd = 0; playback_control::get()->stop(); speak("Sleep timer: playback stopped"); notifyPanels();
	}
}

// ---------------------------------------------------------------- surround sound and EQ

const GUID guid_dsp_sound = mkguid(L"{9c4e2b7a-3d1f-4e86-a5b9-0f7c6d2e8a41}");
cfg_string cfg_sound(mkguid(L"{1f8a6c3e-7b2d-4c95-8e04-b3d9a7f1c526}"), "");
cfg_string cfg_speakers(mkguid(L"{7a3e9d15-4c2b-4f8e-a6d1-2b9c8e7f0a43}"), "");
std::mutex g_soundLock; snd::Settings g_sound; std::atomic<int> g_soundVer{ 0 };
const char* kModeNames[] = { "Off (normal stereo)", "Headphone surround (virtual 7.1.4)", "Cinema (wide, with room, for speakers)", "5.1 surround", "7.1 surround", "7.1.4 surround (with height)" };
const char* kModeShort[] = { "off", "headphone surround", "cinema", "5.1", "7.1", "7.1.4" };
const int kXovers[] = { 60, 80, 100, 120, 150 };

snd::Settings soundSettings() { std::lock_guard<std::mutex> l(g_soundLock); return g_sound; }
bool soundActive(const snd::Settings& s) { return s.mode != snd::ModeOff || s.bass || s.mid || s.treble || s.voice; }
void loadSoundSettings() {
	snd::Settings s; pfc::string8 v = cfg_sound.get();
	double a[8]; int n = sscanf_s(v.c_str(), "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], &a[6], &a[7]);
	if (n == 8) { s.mode = (int)a[0]; s.bass = a[1]; s.mid = a[2]; s.treble = a[3]; s.voice = a[4]; s.amount = a[5]; s.bassManagement = a[6] != 0; s.crossover = a[7]; }
	if (s.mode < 0 || s.mode >= snd::ModeCount) s.mode = 0;
	{ std::string sp = cfg_speakers.get().c_str(); size_t pos = 0;
	  for (int k = 0; k < snd::NSPK; ++k) { double a, h, d, l; if (sscanf_s(sp.c_str() + pos, "%lf,%lf,%lf,%lf", &a, &h, &d, &l) != 4) break;
		s.angle[k] = a; s.height[k] = h; s.delayMs[k] = d; s.levelDb[k] = l; pos = sp.find(';', pos); if (pos == std::string::npos) break; ++pos; } }
	std::lock_guard<std::mutex> l(g_soundLock); g_sound = s; ++g_soundVer;
}

class SoundDsp : public dsp_impl_base {
public:
	SoundDsp(const dsp_preset&) {}
	static GUID g_get_guid() { return guid_dsp_sound; }
	static void g_get_name(pfc::string_base& p) { p = "Surround and EQ (Foobar Enhancements)"; }
	static bool g_get_default_preset(dsp_preset& p) { p.set_owner(guid_dsp_sound); p.set_data(nullptr, 0); return true; }
	static bool g_have_config_popup() { return false; }
	static void g_show_config_popup(const dsp_preset&, HWND, dsp_preset_edit_callback&) {}
	bool on_chunk(audio_chunk* c, abort_callback&) override {
		int ver = g_soundVer.load();
		unsigned nch = c->get_channels(), rate = c->get_sample_rate(), cfg = c->get_channel_config();
		if (ver != m_ver || nch != m_ch || rate != m_rate || cfg != m_cfg) {
			m_ver = ver; m_ch = nch; m_rate = rate; m_cfg = cfg; m_set = soundSettings();
			m_active = soundActive(m_set);
			if (m_active) {
				std::vector<int> map(nch, -1);
				static const struct { unsigned flag; int spk; } fm[] = {
					{ audio_chunk::channel_front_left, snd::FL }, { audio_chunk::channel_front_right, snd::FR }, { audio_chunk::channel_front_center, snd::C },
					{ audio_chunk::channel_lfe, snd::LFE }, { audio_chunk::channel_back_left, snd::BL }, { audio_chunk::channel_back_right, snd::BR },
					{ audio_chunk::channel_back_center, snd::BL }, { audio_chunk::channel_side_left, snd::SL }, { audio_chunk::channel_side_right, snd::SR },
					{ audio_chunk::channel_front_center_left, snd::FL }, { audio_chunk::channel_front_center_right, snd::FR },
					{ audio_chunk::channel_top_front_left, snd::TFL }, { audio_chunk::channel_top_front_right, snd::TFR },
					{ audio_chunk::channel_top_back_left, snd::TBL }, { audio_chunk::channel_top_back_right, snd::TBR },
					{ audio_chunk::channel_top_center, snd::TFL }, { audio_chunk::channel_top_front_center, snd::TFR }, { audio_chunk::channel_top_back_center, snd::TBL } };
				for (unsigned i = 0; i < nch; ++i) {
					unsigned f = audio_chunk::g_extract_channel_flag(cfg, i);
					for (auto& e : fm) if (e.flag == f) { map[i] = e.spk; break; }
					if (nch == 1) map[i] = snd::FL;
				}
				m_proc.configure(m_set, rate, map);
				m_outCfg = cfg;
				size_t oc = m_proc.outChannels();
				if (m_set.mode == snd::ModeHeadphones || m_set.mode == snd::ModeCinema) m_outCfg = audio_chunk::channel_config_stereo;
				else if (m_set.mode != snd::ModeOff) {
					static const unsigned flagOf[snd::NSPK] = { audio_chunk::channel_front_left, audio_chunk::channel_front_right, audio_chunk::channel_front_center, audio_chunk::channel_lfe,
						audio_chunk::channel_side_left, audio_chunk::channel_side_right, audio_chunk::channel_back_left, audio_chunk::channel_back_right,
						audio_chunk::channel_top_front_left, audio_chunk::channel_top_front_right, audio_chunk::channel_top_back_left, audio_chunk::channel_top_back_right };
					m_outCfg = 0; for (int k : m_proc.outLayout()) m_outCfg |= flagOf[k];
				}
				m_outCh = (unsigned)oc;
			}
		}
		if (!m_active) return true;
		size_t frames = c->get_sample_count();
		m_in.assign(c->get_data(), c->get_data() + frames * nch);
		m_proc.process(m_in.data(), frames, m_out);
		m_conv.assign(m_out.begin(), m_out.end());
		c->set_data(m_conv.data(), frames, m_outCh, rate, m_outCfg);
		return true;
	}
	void on_endofplayback(abort_callback&) override {}
	void on_endoftrack(abort_callback&) override {}
	void flush() override { m_ver = -1; }
	double get_latency() override { return 0; }
	bool need_track_change_mark() override { return false; }
private:
	snd::Processor m_proc; snd::Settings m_set; bool m_active = false;
	int m_ver = -1; unsigned m_ch = 0, m_rate = 0, m_cfg = 0, m_outCh = 2, m_outCfg = 0;
	std::vector<float> m_in, m_out; std::vector<audio_sample> m_conv;
};
static dsp_factory_t<SoundDsp> g_sounddsp;

void notifyPanels();
void applySound(const snd::Settings& s) {
	{ std::lock_guard<std::mutex> l(g_soundLock); g_sound = s; }
	++g_soundVer;
	char buf[200]; sprintf_s(buf, "%d,%g,%g,%g,%g,%g,%d,%g", s.mode, s.bass, s.mid, s.treble, s.voice, s.amount, s.bassManagement ? 1 : 0, s.crossover);
	cfg_sound = buf;
	std::string sp; for (int k = 0; k < snd::NSPK; ++k) { char b[80]; sprintf_s(b, "%g,%g,%g,%g;", s.angle[k], s.height[k], s.delayMs[k], s.levelDb[k]); sp += b; }
	cfg_speakers = sp.c_str();
	if (soundActive(s)) {
		dsp_preset_impl existing;
		if (!dsp_config_manager::get()->core_query_dsp(guid_dsp_sound, existing)) {
			dsp_preset_impl p; SoundDsp::g_get_default_preset(p);
			dsp_config_manager::get()->core_enable_dsp(p, dsp_config_manager::default_insert_last);
		}
	}
	notifyPanels();
}

pfc::string8 soundLabel() { auto s = soundSettings(); pfc::string8 o = "Sound: "; o << kModeShort[s.mode]; if (s.bass || s.mid || s.treble || s.voice) o << ", EQ on"; return o; }

const char* modeInfo(int m) {
	switch (m) {
	case snd::ModeHeadphones: return "Places sound around your head on headphones: front, sides, behind and above.";
	case snd::ModeCinema: return "Wider sound with a sense of room, for ordinary stereo speakers.";
	case snd::Mode51: case snd::Mode71: case snd::Mode714: return "Real multichannel output. Set your sound device to this layout in Windows, or Windows will fold it back to stereo.";
	default: return "Normal stereo. The EQ below still works.";
	}
}

void setSlider(HWND w, int id, int lo, int hi, int v) { HWND t = GetDlgItem(w, id); SendMessageW(t, TBM_SETRANGE, TRUE, MAKELPARAM(lo, hi)); SendMessageW(t, TBM_SETPOS, TRUE, v); SendMessageW(t, TBM_SETLINESIZE, 0, 1); SendMessageW(t, TBM_SETPAGESIZE, 0, 3); }
int slider(HWND w, int id) { return (int)SendDlgItemMessageW(w, id, TBM_GETPOS, 0, 0); }

void soundToDialog(HWND w, const snd::Settings& s) {
	SendDlgItemMessageW(w, IDC_SND_MODE, CB_SETCURSEL, s.mode, 0);
	SetDlgItemTextW(w, IDC_SND_INFO, W(modeInfo(s.mode)).c_str());
	setSlider(w, IDC_SND_BASS, -12, 12, (int)s.bass); setSlider(w, IDC_SND_MID, -12, 12, (int)s.mid);
	setSlider(w, IDC_SND_TREBLE, -12, 12, (int)s.treble); setSlider(w, IDC_SND_VOICE, 0, 12, (int)s.voice);
	setSlider(w, IDC_SND_AMOUNT, 0, 10, (int)(s.amount * 10 + 0.5));
	CheckDlgButton(w, IDC_SND_BM, s.bassManagement ? BST_CHECKED : BST_UNCHECKED);
	int xi = 1; for (int i = 0; i < 5; ++i) if ((int)s.crossover == kXovers[i]) xi = i;
	SendDlgItemMessageW(w, IDC_SND_XO, CB_SETCURSEL, xi, 0);
	bool multi = s.mode >= snd::Mode51;
	EnableWindow(GetDlgItem(w, IDC_SND_BM), multi); EnableWindow(GetDlgItem(w, IDC_SND_XO), multi && s.bassManagement);
}

snd::Settings soundFromDialog(HWND w) {
	snd::Settings s = soundSettings();
	s.mode = (int)SendDlgItemMessageW(w, IDC_SND_MODE, CB_GETCURSEL, 0, 0); if (s.mode < 0) s.mode = 0;
	s.bass = slider(w, IDC_SND_BASS); s.mid = slider(w, IDC_SND_MID); s.treble = slider(w, IDC_SND_TREBLE); s.voice = slider(w, IDC_SND_VOICE);
	s.amount = slider(w, IDC_SND_AMOUNT) / 10.0;
	s.bassManagement = IsDlgButtonChecked(w, IDC_SND_BM) == BST_CHECKED;
	int xi = (int)SendDlgItemMessageW(w, IDC_SND_XO, CB_GETCURSEL, 0, 0); s.crossover = kXovers[xi >= 0 && xi < 5 ? xi : 1];
	return s;
}

pfc::string8 dbText(int v) { pfc::string8 o; if (v > 0) o << "plus " << v; else if (v < 0) o << "minus " << -v; else o << "0"; o << " decibels"; return o; }


const char* kSpkNames[snd::NSPK] = { "Front left", "Front right", "Centre", "Subwoofer", "Side left", "Side right", "Back left", "Back right", "Top front left", "Top front right", "Top back left", "Top back right" };
int g_spkSel = 0;
void spkToDialog(HWND w) {
	auto s = soundSettings(); int k = g_spkSel;
	setSlider(w, IDC_SPK_ANGLE, -36, 36, (int)lround(s.angle[k] / 5)); setSlider(w, IDC_SPK_HEIGHT, -6, 18, (int)lround(s.height[k] / 5));
	setSlider(w, IDC_SPK_DELAY, 0, 100, (int)lround(s.delayMs[k] * 2)); setSlider(w, IDC_SPK_LEVEL, -24, 12, (int)lround(s.levelDb[k]));
}
pfc::string8 angleText(int deg) { pfc::string8 o; if (deg == 0) o = "straight ahead"; else if (abs(deg) == 180) o = "directly behind"; else { o << abs(deg) << " degrees " << (deg < 0 ? "left" : "right"); } return o; }
INT_PTR CALLBACK SpeakersProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_INITDIALOG:
		for (auto n : kSpkNames) SendDlgItemMessageW(w, IDC_SPK_WHICH, CB_ADDSTRING, 0, (LPARAM)W(n).c_str());
		SendDlgItemMessageW(w, IDC_SPK_WHICH, CB_SETCURSEL, g_spkSel, 0); spkToDialog(w);
		SetFocus(GetDlgItem(w, IDC_SPK_WHICH)); return FALSE;
	case WM_HSCROLL: {
		if (LOWORD(wp) == TB_THUMBTRACK || LOWORD(wp) == TB_ENDTRACK) return TRUE;
		int id = GetDlgCtrlID((HWND)lp), v = slider(w, id); auto s = soundSettings(); int k = g_spkSel; pfc::string8 m;
		if (id == IDC_SPK_ANGLE) { s.angle[k] = v * 5; m = angleText(v * 5); }
		else if (id == IDC_SPK_HEIGHT) { s.height[k] = v * 5; m << v * 5 << " degrees " << (v < 0 ? "below" : "up"); }
		else if (id == IDC_SPK_DELAY) { s.delayMs[k] = v / 2.0; char b[32]; sprintf_s(b, "%g milliseconds", v / 2.0); m = b; }
		else if (id == IDC_SPK_LEVEL) { s.levelDb[k] = v; m = dbText(v); }
		applySound(s); speak(m); return TRUE;
	}
	case WM_COMMAND:
		switch (LOWORD(wp)) {
		case IDC_SPK_WHICH: if (HIWORD(wp) == CBN_SELCHANGE) { g_spkSel = (int)SendDlgItemMessageW(w, IDC_SPK_WHICH, CB_GETCURSEL, 0, 0); if (g_spkSel < 0) g_spkSel = 0; spkToDialog(w); } return TRUE;
		case IDC_SPK_RESET: { auto s = soundSettings(); snd::Settings d; s.angle = d.angle; s.height = d.height; s.delayMs = d.delayMs; s.levelDb = d.levelDb; applySound(s); spkToDialog(w); speak("Speakers reset"); return TRUE; }
		case IDOK: case IDCANCEL: EndDialog(w, IDOK); return TRUE;
		}
	}
	return FALSE;
}

INT_PTR CALLBACK SoundProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {
	case WM_INITDIALOG: {
		for (auto n : kModeNames) SendDlgItemMessageW(w, IDC_SND_MODE, CB_ADDSTRING, 0, (LPARAM)W(n).c_str());
		for (int x : kXovers) { wchar_t b[16]; swprintf_s(b, L"%d Hz", x); SendDlgItemMessageW(w, IDC_SND_XO, CB_ADDSTRING, 0, (LPARAM)b); }
		soundToDialog(w, soundSettings());
		SetFocus(GetDlgItem(w, IDC_SND_MODE));
		return FALSE;
	}
	case WM_HSCROLL: {
		int id = GetDlgCtrlID((HWND)lp), code = LOWORD(wp);
		if (code == TB_THUMBTRACK || code == TB_ENDTRACK) return TRUE;
		snd::Settings s = soundFromDialog(w); applySound(s);
		int v = slider(w, id); pfc::string8 m;
		if (id == IDC_SND_AMOUNT) m << v * 10 << " percent"; else m = dbText(v);
		speak(m);
		return TRUE;
	}
	case WM_COMMAND:
		switch (LOWORD(wp)) {
		case IDC_SND_MODE: if (HIWORD(wp) == CBN_SELCHANGE) { auto s = soundFromDialog(w); applySound(s); soundToDialog(w, s); } return TRUE;
		case IDC_SND_XO: if (HIWORD(wp) == CBN_SELCHANGE) applySound(soundFromDialog(w)); return TRUE;
		case IDC_SND_BM: { auto s = soundFromDialog(w); applySound(s); soundToDialog(w, s); return TRUE; }
		case IDC_SND_SPK: DialogBoxParamW(core_api::get_my_instance(), MAKEINTRESOURCEW(IDD_SPEAKERS), w, SpeakersProc, 0); return TRUE;
		case IDC_SND_RESET: { snd::Settings s; applySound(s); soundToDialog(w, s); speak("Sound reset to normal"); return TRUE; }
		case IDOK: case IDCANCEL: EndDialog(w, IDOK); return TRUE;
		}
	}
	return FALSE;
}

bool g_soundOpen = false;
void showSoundDialog() {
	if (g_soundOpen) return; g_soundOpen = true;
	DialogBoxParamW(core_api::get_my_instance(), MAKEINTRESOURCEW(IDD_SOUND), dialogParent(), SoundProc, 0);
	g_soundOpen = false;
}

// ---------------------------------------------------------------- player controls panel

struct Panel { HWND wnd = nullptr; bool popup = false; pfc::string8 lastNp; int lastLen = -1; int lastPos = -1; };
std::vector<Panel*> g_panels;
HWND g_popup = nullptr;

void setTextIfChanged(HWND c, const wchar_t* t) {
	wchar_t buf[512]; GetWindowTextW(c, buf, 512);
	if (wcscmp(buf, t) != 0) SetWindowTextW(c, t);
}

void updatePanel(Panel* p) {
	HWND w = p->wnd; auto pc = playback_control::get(); metadb_handle_ptr np;
	bool playing = pc->get_now_playing(np);
	double pos = playing ? pc->playback_get_position() : 0, len = playing ? pc->playback_get_length() : 0;
	pfc::string8 txt;
	if (playing) {
		txt << fmtTime(pos); if (len > 0) txt << " of " << fmtTime(len);
		if (pc->is_paused()) txt << ", paused";
		txt << ", " << trackTitle(np);
	} else txt = "Stopped";
	if (txt != p->lastNp) { p->lastNp = txt; SetDlgItemTextW(w, IDC_NOWPLAYING, W(txt).c_str()); }

	HWND seek = GetDlgItem(w, IDC_SEEK);
	int ilen = len > 0 ? (int)len : 0;
	if (ilen != p->lastLen) { p->lastLen = ilen; SendMessageW(seek, TBM_SETRANGEMAX, TRUE, ilen); }
	EnableWindow(seek, playing && pc->playback_can_seek());
	// Don't move the slider under the user's focus: that would make the screen reader chatter.
	if (GetFocus() != seek && (int)pos != p->lastPos) { p->lastPos = (int)pos; SendMessageW(seek, TBM_SETPOS, TRUE, (int)pos); }

	setTextIfChanged(GetDlgItem(w, IDC_PLAYPAUSE), (playing && !pc->is_paused()) ? L"Pause" : L"Play");
	setTextIfChanged(GetDlgItem(w, IDC_SLEEP), W(sleepLabel()).c_str());
	setTextIfChanged(GetDlgItem(w, IDC_SOUND), W(soundLabel()).c_str());

	HWND cb = GetDlgItem(w, IDC_SPEED);
	if (GetFocus() != cb) {
		int sel = -1; for (int i = 0; i < kSpeedCount; ++i) if (fabs(kSpeeds[i] - g_speed.load()) < 1e-6) sel = i;
		if ((int)SendMessageW(cb, CB_GETCURSEL, 0, 0) != sel) SendMessageW(cb, CB_SETCURSEL, sel, 0);
	}
}

void notifyPanels() { for (auto p : g_panels) updatePanel(p); }
void notifySubs() {
	for (auto p : g_panels) {
		setTextIfChanged(GetDlgItem(p->wnd, IDC_SUBTEXT), g_subText.c_str());
		setTextIfChanged(GetDlgItem(p->wnd, IDC_SUBS), W(subButtonLabel()).c_str());
	}
}

void subtitleMenu(HWND owner, HWND button) {
	enum { m_load = 1, m_track, m_speak, m_off };
	HMENU m = CreatePopupMenu();
	AppendMenuW(m, MF_STRING, m_load, L"&Load subtitle file...");
	std::wstring tl = L"Use this track's &subtitles";
	if (!g_subAvailPath.empty()) tl += L" (" + fileNameOf(g_subAvailPath) + L")"; else if (!g_subAvailTag.empty()) tl += L" (lyrics in the track)"; else tl += L" (none found)";
	AppendMenuW(m, MF_STRING | ((g_subAvailPath.empty() && g_subAvailTag.empty()) ? MF_GRAYED : 0), m_track, tl.c_str());
	AppendMenuW(m, MF_STRING | (cfg_subSpeak.get() ? MF_CHECKED : 0), m_speak, L"S&peak subtitle lines");
	AppendMenuW(m, MF_STRING | (g_subCues.empty() ? MF_GRAYED : 0), m_off, L"&Turn subtitles off");
	RECT r = {}; if (button) GetWindowRect(button, &r); else { POINT pt; GetCursorPos(&pt); r.left = pt.x; r.bottom = pt.y; }
	int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, r.left, r.bottom, 0, owner, nullptr);
	DestroyMenu(m);
	switch (c) {
	case m_load: loadSubtitleFile(); break;
	case m_track: useTrackSubs(true); break;
	case m_speak: cfg_subSpeak = !cfg_subSpeak.get(); speak(cfg_subSpeak.get() ? "Subtitle lines will be spoken" : "Subtitle lines will not be spoken"); break;
	case m_off: subsOff(true); break;
	}
}

void checkForUpdates(bool manual);
void openYoutubeSearch();
void doLater(std::function<void()> f) { fb2k::inMainThread(f); }

INT_PTR CALLBACK PanelProc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
	auto p = (Panel*)GetWindowLongPtrW(wnd, DWLP_USER);
	switch (msg) {
	case WM_INITDIALOG: {
		p = (Panel*)lp; p->wnd = wnd; SetWindowLongPtrW(wnd, DWLP_USER, lp); g_panels.push_back(p);
		HWND cb = GetDlgItem(wnd, IDC_SPEED);
		for (int i = 0; i < kSpeedCount; ++i) {
			pfc::string8 s; s << pfc::format_float(kSpeeds[i], 0, 2) << "x"; if (kSpeeds[i] == 1.0) s << " (normal)";
			SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)W(s).c_str());
		}
		HWND seek = GetDlgItem(wnd, IDC_SEEK);
		SendMessageW(seek, TBM_SETLINESIZE, 0, 5); SendMessageW(seek, TBM_SETPAGESIZE, 0, 30);
		SetTimer(wnd, 1, 500, nullptr);
		updatePanel(p); notifySubs();
		return p->popup ? TRUE : FALSE;
	}
	case WM_TIMER: if (p) updatePanel(p); return TRUE;
	case WM_HSCROLL:
		if ((HWND)lp == GetDlgItem(wnd, IDC_SEEK)) {
			int code = LOWORD(wp);
			if (code != TB_THUMBTRACK && code != TB_ENDTRACK) {
				int pos = (int)SendMessageW((HWND)lp, TBM_GETPOS, 0, 0);
				p->lastPos = pos;
				playback_control::get()->playback_seek(pos);
			}
			return TRUE;
		}
		break;
	case WM_COMMAND: {
		auto pc = playback_control::get();
		switch (LOWORD(wp)) {
		case IDC_PREV: pc->start(playback_control::track_command_prev); break;
		case IDC_NEXT: pc->start(playback_control::track_command_next); break;
		case IDC_REW: pc->playback_seek_delta(-10); break;
		case IDC_FF: pc->playback_seek_delta(10); break;
		case IDC_PLAYPAUSE: pc->play_or_pause(); break;
		case IDC_STOP: pc->stop(); break;
		case IDC_SLEEP: doLater(sleepTimerDialog); break;
		case IDC_ADDBM: setQuickBookmark(); break;
		case IDC_JUMPDLG: doLater(showJumpDialog); break;
		case IDC_SAVEPL: doLater(savePlaylistCopy); break;
		case IDC_UPDATES: doLater([] { checkForUpdates(true); }); break;
		case IDC_SOUND: doLater(showSoundDialog); break;
		case IDC_SUBS: { HWND b = GetDlgItem(wnd, IDC_SUBS); doLater([wnd, b] { if (IsWindow(wnd)) subtitleMenu(wnd, b); }); break; }
		case IDC_SPEED:
			if (HIWORD(wp) == CBN_SELCHANGE) {
				int sel = (int)SendDlgItemMessageW(wnd, IDC_SPEED, CB_GETCURSEL, 0, 0);
				if (sel >= 0 && sel < kSpeedCount) setSpeed(kSpeeds[sel], false);
			}
			break;
		case IDCANCEL: if (p && p->popup) DestroyWindow(wnd); break;
		default: return FALSE;
		}
		if (p) updatePanel(p);
		return TRUE;
	}
	case WM_CLOSE: if (p && p->popup) { DestroyWindow(wnd); return TRUE; } break;
	case WM_DESTROY:
		KillTimer(wnd, 1);
		if (p) {
			for (size_t i = 0; i < g_panels.size(); ++i) if (g_panels[i] == p) { g_panels.erase(g_panels.begin() + i); break; }
			if (p->popup) g_popup = nullptr;
			SetWindowLongPtrW(wnd, DWLP_USER, 0);
			delete p;
		}
		return TRUE;
	}
	return FALSE;
}

void showPopupPanel() {
	if (g_popup) { ShowWindow(g_popup, SW_RESTORE); SetForegroundWindow(g_popup); return; }
	auto p = new Panel; p->popup = true;
	g_popup = CreateDialogParamW(core_api::get_my_instance(), MAKEINTRESOURCEW(IDD_PANEL_POPUP), core_api::get_main_window(), PanelProc, (LPARAM)p);
	if (g_popup) { ShowWindow(g_popup, SW_SHOW); SetForegroundWindow(g_popup); SetFocus(GetDlgItem(g_popup, IDC_PLAYPAUSE)); }
}

// ---- Default UI element

class PanelElemInstance : public ui_element_instance {
public:
	PanelElemInstance(HWND parent, ui_element_instance_callback::ptr cb) : m_cb(cb) {
		auto p = new Panel;
		m_wnd = CreateDialogParamW(core_api::get_my_instance(), MAKEINTRESOURCEW(IDD_PANEL), parent, PanelProc, (LPARAM)p);
	}
	~PanelElemInstance() { if (m_wnd && IsWindow(m_wnd)) DestroyWindow(m_wnd); }
	fb2k::hwnd_t get_wnd() override { return m_wnd; }
	void set_configuration(ui_element_config::ptr) override {}
	ui_element_config::ptr get_configuration() override { return ui_element_config::g_create_empty(guid_ui_element); }
	GUID get_guid() override { return guid_ui_element; }
	GUID get_subclass() override { return ui_element_subclass_playback_information; }
	ui_element_min_max_info get_min_max_info() override {
		ui_element_min_max_info r; RECT rc = { 0, 0, 360, 150 };
		if (m_wnd) MapDialogRect(m_wnd, &rc);
		r.m_min_width = rc.right; r.m_min_height = rc.bottom; return r;
	}
	void set_default_focus() override { if (m_wnd) SetFocus(GetDlgItem(m_wnd, IDC_PLAYPAUSE)); }
private:
	HWND m_wnd = nullptr; ui_element_instance_callback::ptr m_cb;
};

class PanelElem : public ui_element {
public:
	GUID get_guid() override { return guid_ui_element; }
	GUID get_subclass() override { return ui_element_subclass_playback_information; }
	void get_name(pfc::string_base& out) override { out = "Player controls (Foobar Enhancements)"; }
	ui_element_instance_ptr instantiate(fb2k::hwnd_t parent, ui_element_config::ptr, ui_element_instance_callback_ptr cb) override {
		return fb2k::service_new<PanelElemInstance>(parent, cb);
	}
	ui_element_config::ptr get_default_configuration() override { return ui_element_config::g_create_empty(guid_ui_element); }
	ui_element_children_enumerator_ptr enumerate_children(ui_element_config::ptr) override { return nullptr; }
	bool get_description(pfc::string_base& out) override {
		out = "Accessible player controls: now playing, seek slider, transport buttons, speed and sleep timer."; return true;
	}
};
static service_factory_single_t<PanelElem> g_panelelem;

// ---------------------------------------------------------------- main menu

enum {
	cmd_quick, cmd_custom, cmd_jump, cmd_jumpquick, cmd_speak, cmd_panel, cmd_saveplaylist,
	cmd_sleep, cmd_faster, cmd_slower, cmd_normal, cmd_keys, cmd_speakopt, cmd_protect, cmd_global, cmd_migrate, cmd_subload, cmd_subtoggle, cmd_update, cmd_autoupdate, cmd_sound, cmd_ytsearch, cmd_total
};

void applyGlobalHotkeys();
void offerMigration(bool manual);
void checkForUpdates(bool manual);
void runCommand(unsigned i) {
	switch (i) {
	case cmd_quick: setQuickBookmark(); break;
	case cmd_custom: addCustomBookmark(); break;
	case cmd_jump: showJumpDialog(); break;
	case cmd_jumpquick: jumpToQuick(); break;
	case cmd_speak: speakTime(); break;
	case cmd_panel: showPopupPanel(); break;
	case cmd_saveplaylist: savePlaylistCopy(); break;
	case cmd_sleep: sleepTimerDialog(); break;
	case cmd_faster: stepSpeed(1); break;
	case cmd_slower: stepSpeed(-1); break;
	case cmd_normal: setSpeed(1.0); break;
	case cmd_keys: cfg_keys = !cfg_keys.get(); speak(cfg_keys.get() ? "Built-in shortcuts on" : "Built-in shortcuts off"); break;
	case cmd_protect: toggleProtectCurrent(); break;
	case cmd_migrate: offerMigration(true); break;
	case cmd_subload: loadSubtitleFile(); break;
	case cmd_subtoggle: if (!g_subCues.empty()) subsOff(true); else useTrackSubs(true); break;
	case cmd_update: checkForUpdates(true); break;
	case cmd_sound: showSoundDialog(); break;
	case cmd_ytsearch: openYoutubeSearch(); break;
	case cmd_autoupdate: cfg_autoUpdate = !cfg_autoUpdate.get(); speak(cfg_autoUpdate.get() ? "Automatic update checks on" : "Automatic update checks off"); break;
	case cmd_global: cfg_global = !cfg_global.get(); applyGlobalHotkeys(); speak(cfg_global.get() ? "Global shortcuts on" : "Global shortcuts off"); break;
	case cmd_speakopt: cfg_speak = !cfg_speak.get(); if (cfg_speak.get()) speak("Announcements on"); break;
	}
}

static mainmenu_group_popup_factory g_group(guid_menu_group, mainmenu_groups::playback, mainmenu_commands::sort_priority_last, "Enhancements");

class Menu : public mainmenu_commands {
public:
	t_uint32 get_command_count() override { return cmd_total; }
	GUID get_command(t_uint32 i) override { return guid_cmd_base[i]; }
	void get_name(t_uint32 i, pfc::string_base& out) override {
		static const char* names[] = {
			"Set quick bookmark", "Add custom bookmark...", "Jump to...", "Jump to quick bookmark",
			"Speak current time", "Player controls window", "Save copy of current playlist...",
			"Sleep timer...", "Faster", "Slower", "Normal speed",
			"Use built-in shortcuts", "Announce to screen reader", "Protect current playlist", "Use global shortcuts", "Transfer from installed foobar2000...", "Load subtitle file...", "Subtitles on or off", "Check for updates and test YouTube", "Check for updates automatically", "Sound: surround and EQ...", "Open YouTube search" };
		out = names[i];
	}
	bool get_description(t_uint32 i, pfc::string_base& out) override {
		static const char* d[] = {
			"Saves your current position as the single quick bookmark (Ctrl+B).",
			"Adds a named bookmark at your current position (Ctrl+Shift+B).",
			"Jump to a time, the quick bookmark, or a custom bookmark (Ctrl+J).",
			"Jumps to the quick bookmark (Ctrl+Shift+J).",
			"Announces position, length and track (Ctrl+T).",
			"Opens an accessible window with playback controls (Ctrl+Shift+P).",
			"Saves a copy of the active playlist under a new name (Ctrl+Shift+S).",
			"Stops playback after some minutes or at the end of the track.",
			"Plays faster (Ctrl+Shift+Period).", "Plays slower (Ctrl+Shift+Comma).", "Normal speed (Ctrl+Shift+Slash).",
			"Turns this component's own keyboard shortcuts on or off.",
			"Turns spoken announcements on or off.",
			"Warns before anything clears the current playlist, such as opening a file into it.",
			"Ctrl+Shift+Space, Ctrl+Alt+arrows and Win+Shift+Y work from any program.",
			"Copies playlists, bookmarks and settings from an installed foobar2000 into this portable copy and registers it as a player.",
			"Loads an .srt, .vtt or .lrc file for the playing track.",
			"Turns subtitles off, or on using the track's own subtitle file or synced lyrics.",
			"Checks for new versions of Foobar Enhancements and foo_youtube, updates yt-dlp and Deno, and tests YouTube playback (Ctrl+Shift+U).",
			"Checks GitHub for a new version once a day.",
			"Surround modes (headphone, cinema, 5.1, 7.1, 7.1.4) and bass, mid, treble and voice EQ (Ctrl+Shift+E).",
			"Opens foo_youtube's search (Ctrl+Y, or Win+Shift+Y from anywhere)." };
		out = d[i]; return true;
	}
	GUID get_parent() override { return guid_menu_group; }
	bool get_display(t_uint32 i, pfc::string_base& text, t_uint32& flags) override {
		get_name(i, text); flags = 0;
		if (i == cmd_keys && cfg_keys.get()) flags = flag_checked;
		if (i == cmd_speakopt && cfg_speak.get()) flags = flag_checked;
		if (i == cmd_protect && isProtected(curPlaylist())) flags = flag_checked;
		if (i == cmd_global && cfg_global.get()) flags = flag_checked;
		if (i == cmd_autoupdate && cfg_autoUpdate.get()) flags = flag_checked;
		if (i == cmd_subtoggle) { text = g_subCues.empty() ? "Turn subtitles on" : "Turn subtitles off"; if (g_subCues.empty() && g_subAvailPath.empty() && g_subAvailTag.empty()) flags |= flag_disabled; }
		if (i == cmd_sleep) { pfc::string8 s = sleepLabel(); s << "..."; text = s; }
		return true;
	}
	void execute(t_uint32 i, service_ptr_t<service_base>) override { runCommand(i); }
};
static mainmenu_commands_factory_t<Menu> g_menu;

// ---------------------------------------------------------------- keyboard filter

class KeyFilter : public message_filter {
public:
	bool pretranslate_message(MSG* m) override {
		if ((m->message == WM_KEYDOWN || m->message == WM_SYSKEYDOWN) && cfg_keys.get()) {
			HWND root = GetAncestor(m->hwnd, GA_ROOT);
			if (root && (root == core_api::get_main_window() || root == g_popup)) {
				bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0, alt = GetKeyState(VK_MENU) < 0;
				int cmd = -1;
				if (ctrl && !alt) {
					switch (m->wParam) {
					case 'B': cmd = shift ? cmd_custom : cmd_quick; break;
					case 'J': cmd = shift ? cmd_jumpquick : cmd_jump; break;
					case 'T': if (!shift) cmd = cmd_speak; break;
					case 'Y': if (!shift) cmd = cmd_ytsearch; break;
					case 'P': if (shift) cmd = cmd_panel; break;
					case 'S': if (shift) cmd = cmd_saveplaylist; break;
					case 'U': if (shift) cmd = cmd_update; break;
					case 'E': if (shift) cmd = cmd_sound; break;
					case VK_OEM_PERIOD: if (shift) cmd = cmd_faster; break;
					case VK_OEM_COMMA: if (shift) cmd = cmd_slower; break;
					case VK_OEM_2: if (shift) cmd = cmd_normal; break;
					}
				}
				if (cmd >= 0) { unsigned c = (unsigned)cmd; doLater([c] { runCommand(c); }); return true; }
			}
		}
		if (g_popup && (m->hwnd == g_popup || IsChild(g_popup, m->hwnd)) && IsDialogMessageW(g_popup, m)) return true;
		return false;
	}
};
KeyFilter g_keyfilter;

// ---------------------------------------------------------------- global hotkeys

enum { hk_playpause = 1, hk_volup, hk_voldown, hk_back, hk_fwd, hk_back_big, hk_fwd_big, hk_youtube, hk_time };
struct HotkeyDef { int id; UINT mods; UINT vk; const char* name; };
const HotkeyDef kHotkeys[] = {
	{ hk_playpause, MOD_CONTROL | MOD_SHIFT, VK_SPACE, "Ctrl+Shift+Space" },
	{ hk_volup, MOD_CONTROL | MOD_ALT, VK_UP, "Ctrl+Alt+Up" },
	{ hk_voldown, MOD_CONTROL | MOD_ALT, VK_DOWN, "Ctrl+Alt+Down" },
	{ hk_back, MOD_CONTROL | MOD_ALT, VK_LEFT, "Ctrl+Alt+Left" },
	{ hk_fwd, MOD_CONTROL | MOD_ALT, VK_RIGHT, "Ctrl+Alt+Right" },
	{ hk_back_big, MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_LEFT, "Ctrl+Alt+Shift+Left" },
	{ hk_fwd_big, MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_RIGHT, "Ctrl+Alt+Shift+Right" },
	{ hk_youtube, MOD_WIN | MOD_SHIFT, 'Y', "Win+Shift+Y" },
	{ hk_time, MOD_CONTROL | MOD_ALT | MOD_SHIFT, 'T', "Ctrl+Alt+Shift+T" },
};
HWND g_hkWnd = nullptr; bool g_hkRegistered = false;

void openYoutubeSearch();
// Runs a main menu command by its name, e.g. foo_youtube's "Search on Site".
bool runMenuCommandByName(const char* name) {
	for (auto ptr : mainmenu_commands::enumerate()) {
		for (t_uint32 i = 0, n = ptr->get_command_count(); i < n; ++i) {
			pfc::string8 nm; ptr->get_name(i, nm);
			if (pfc::stricmp_ascii(nm, name) == 0) { ptr->execute(i, nullptr); return true; }
		}
	}
	return false;
}

void seekAnnounce(double delta) {
	auto pc = playback_control::get();
	if (!pc->is_playing()) { speak("Stopped"); return; }
	pc->playback_seek_delta(delta);
	speak(fmtTime(pc->playback_get_position()));
}

void onHotkey(int id) {
	auto pc = playback_control::get();
	switch (id) {
	case hk_playpause:
		pc->play_or_pause();
		speak(!pc->is_playing() ? "Stopped" : pc->is_paused() ? "Paused" : "Playing");
		break;
	case hk_volup: case hk_voldown: {
		if (id == hk_volup) pc->volume_up(); else pc->volume_down();
		float v = pc->get_volume();
		pfc::string8 m; if (v <= -100) m = "Volume muted"; else if (v >= 0) m = "Volume full"; else m << "Volume " << pfc::format_float(v, 0, 1) << " decibels";
		speak(m); break;
	}
	case hk_back: seekAnnounce(-5); break;
	case hk_fwd: seekAnnounce(5); break;
	case hk_back_big: seekAnnounce(-30); break;
	case hk_fwd_big: seekAnnounce(30); break;
	case hk_time: speakTime(); break;
	case hk_youtube: openYoutubeSearch(); break;
	}
}

LRESULT CALLBACK HotkeyWndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
	if (msg == WM_HOTKEY) { int id = (int)wp; fb2k::inMainThread([id] { onHotkey(id); }); return 0; }
	return DefWindowProcW(w, msg, wp, lp);
}

void unregisterGlobalHotkeys() {
	if (!g_hkWnd || !g_hkRegistered) return;
	for (auto& h : kHotkeys) UnregisterHotKey(g_hkWnd, h.id);
	g_hkRegistered = false;
}

void applyGlobalHotkeys() {
	if (!g_hkWnd) {
		WNDCLASSW wc = {}; wc.lpfnWndProc = HotkeyWndProc; wc.hInstance = core_api::get_my_instance(); wc.lpszClassName = L"FooEnhancementsHotkeys";
		RegisterClassW(&wc);
		g_hkWnd = CreateWindowW(wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
	}
	unregisterGlobalHotkeys();
	if (!cfg_global.get() || !g_hkWnd) return;
	pfc::string8 failed;
	for (auto& h : kHotkeys)
		if (!RegisterHotKey(g_hkWnd, h.id, h.mods, h.vk)) { if (!failed.is_empty()) failed << ", "; failed << h.name; }
	g_hkRegistered = true;
	if (!failed.is_empty()) FB2K_console_formatter() << "Foobar Enhancements: these global shortcuts are taken by another program or by foobar2000's own global shortcuts: " << failed;
}

// ---------------------------------------------------------------- transfer from an installed foobar2000

std::wstring envPath(const wchar_t* var, const wchar_t* rest) {
	wchar_t b[MAX_PATH] = {}; GetEnvironmentVariableW(var, b, MAX_PATH);
	std::wstring s = b; if (!s.empty()) s += rest; return s;
}
bool exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::wstring profileDir() {
	pfc::string8 p = core_api::get_profile_path();
	if (pfc::strcmp_partial(p, "file://") == 0) p.remove_chars(0, 7);
	std::wstring w = W(p); while (!w.empty() && (w.back() == L'\\' || w.back() == L'/')) w.pop_back();
	return w;
}

void writeMarker(const std::wstring& dir, const char* text) {
	HANDLE h = CreateFileW((dir + L"\\foo_enhancements-transfer.txt").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
	if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, text, (DWORD)strlen(text), &w, nullptr); CloseHandle(h); }
}

void offerMigration(bool manual) {
	if (!core_api::is_portable_mode_enabled()) { if (manual) speak("This only works in a portable foobar2000"); return; }
	std::wstring nw = profileDir(), old = envPath(L"APPDATA", L"\\foobar2000-v2");
	if (!manual && exists(nw + L"\\foo_enhancements-transfer.txt")) return;
	if (old.empty() || !exists(old + L"\\playlists-v2.0") || _wcsicmp(old.c_str(), nw.c_str()) == 0) {
		if (manual) speak("No installed foobar2000 settings were found"); return;
	}
	int count = 0; WIN32_FIND_DATAW fd;
	HANDLE f = FindFirstFileW((old + L"\\playlists-v2.0\\*.fplite").c_str(), &fd);
	if (f != INVALID_HANDLE_VALUE) { do ++count; while (FindNextFileW(f, &fd)); FindClose(f); }

	pfc::string8 msg;
	msg << "Foobar Enhancements found playlists and settings from another foobar2000 installation ("
		<< count << (count == 1 ? " playlist" : " playlists") << ", with their bookmarks).\n\n"
		<< "Would you like to transfer them over to this portable version and register it as your default player?\n\n"
		<< "foobar2000 will close, copy them, and open again. What's here now is kept in a backup folder, and the other installation is not changed.\n\n"
		<< "Yes: transfer.  No: don't ask again.  Cancel: ask next time.";
	speak("Transfer playlists?");
	HWND parent = core_api::get_main_window();
	int r = MessageBoxW(parent, W(msg).c_str(), L"Foobar Enhancements", MB_YESNOCANCEL | MB_ICONQUESTION);
	if (r == IDNO) { writeMarker(nw, "declined"); speak("OK, won't ask again"); return; }
	if (r != IDYES) return;

	std::wstring uninst = L"none";
	for (auto base : { L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432" }) {
		std::wstring u = envPath(base, L"\\foobar2000\\uninstall.exe");
		if (!u.empty() && exists(u)) { uninst = u; break; }
	}
	if (uninst != L"none") {
		int u = MessageBoxW(parent, L"Also uninstall the old installed foobar2000?\n\nWindows will ask for administrator permission. Your old playlists and settings are not deleted.",
			L"Foobar Enhancements", MB_YESNO | MB_ICONQUESTION);
		if (u != IDYES) uninst = L"none";
	}

	// Extract the transfer script and run it once foobar2000 has closed.
	HMODULE mod = core_api::get_my_instance();
	HRSRC rs = FindResourceW(mod, MAKEINTRESOURCEW(IDR_MIGRATE), (LPCWSTR)RT_RCDATA);
	if (!rs) { speak("Transfer script missing"); return; }
	const void* data = LockResource(LoadResource(mod, rs)); DWORD size = SizeofResource(mod, rs);
	std::wstring script = envPath(L"TEMP", L"\\foo_enhancements_transfer.ps1");
	HANDLE h = CreateFileW(script.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) { speak("Could not write the transfer script"); return; }
	DWORD wr; WriteFile(h, data, size, &wr, nullptr); CloseHandle(h);
	writeMarker(nw, "transferred");

	wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
	wchar_t pidBuf[16]; swprintf_s(pidBuf, L"%lu", GetCurrentProcessId());
	std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script + L"\" " + pidBuf +
		L" \"" + old + L"\" \"" + nw + L"\" \"" + exe + L"\" \"" + uninst + L"\"";
	SHELLEXECUTEINFOW se = { sizeof(se) }; se.lpFile = L"powershell.exe"; se.lpParameters = args.c_str(); se.nShow = SW_HIDE;
	if (!ShellExecuteExW(&se)) { speak("Could not start the transfer"); return; }
	speak("Transferring. foobar2000 will close and open again.");
	standard_commands::main_exit();
}

// ---------------------------------------------------------------- updates (GitHub releases)

bool httpGet(const std::wstring& url, std::string& body, const std::wstring& saveTo = L"") {
	URL_COMPONENTS uc = { sizeof(uc) }; wchar_t host[256], path[2048];
	uc.lpszHostName = host; uc.dwHostNameLength = 256; uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
	if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) return false;
	HINTERNET s = WinHttpOpen(L"FooEnhancements/" TEXT(COMPONENT_VERSION), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
	if (!s) return false;
	bool ok = false;
	HINTERNET c = WinHttpConnect(s, host, uc.nPort, 0);
	HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
	if (r && WinHttpSendRequest(r, L"Accept: application/vnd.github+json, application/octet-stream\r\n", (DWORD)-1, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
		DWORD status = 0, sz = sizeof(status);
		WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &sz, nullptr);
		if (status == 200) {
			char buf[16384]; DWORD rd = 0; ok = true;
			while (WinHttpReadData(r, buf, sizeof(buf), &rd) && rd) body.append(buf, rd);
			if (!saveTo.empty()) {
				HANDLE f = CreateFileW(saveTo.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
				if (f == INVALID_HANDLE_VALUE) ok = false;
				else { DWORD w; ok = WriteFile(f, body.data(), (DWORD)body.size(), &w, nullptr) && w == body.size(); CloseHandle(f); }
			}
		}
	}
	if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); WinHttpCloseHandle(s);
	return ok;
}

std::string jsonString(const std::string& j, const std::string& key, size_t from = 0, size_t* at = nullptr) {
	size_t k = j.find("\"" + key + "\"", from); if (k == std::string::npos) return "";
	size_t q = j.find('"', j.find(':', k) + 1); if (q == std::string::npos) return "";
	std::string out; for (size_t i = q + 1; i < j.size() && j[i] != '"'; ++i) { if (j[i] == '\\' && i + 1 < j.size()) ++i; out += j[i]; }
	if (at) *at = q; return out;
}

std::vector<int> versionParts(std::string v) {
	std::vector<int> p; int cur = -1;
	for (char c : v) { if (c >= '0' && c <= '9') cur = (cur < 0 ? 0 : cur) * 10 + (c - '0'); else if (cur >= 0) { p.push_back(cur); cur = -1; } }
	if (cur >= 0) p.push_back(cur); while (p.size() < 3) p.push_back(0); return p;
}

std::atomic<bool> g_updateBusy{ false };
cfg_string cfg_skipFy(mkguid(L"{6e2d9b41-8a3c-4f57-b1e0-7c4a2d9f5b38}"), "");

// foo_youtube: where it is loaded from, and its version.
std::wstring fooYoutubeDir() {
	HMODULE m = GetModuleHandleW(L"foo_youtube.dll"); if (!m) return L"";
	wchar_t p[MAX_PATH]; GetModuleFileNameW(m, p, MAX_PATH);
	std::wstring s = p; return s.substr(0, s.find_last_of(L"\\/"));
}
std::string fooYoutubeVersion() {
	std::wstring d = fooYoutubeDir(); if (d.empty()) return "";
	std::wstring f = d + L"\\foo_youtube.dll"; DWORD h = 0, n = GetFileVersionInfoSizeW(f.c_str(), &h);
	if (!n) return ""; std::vector<BYTE> buf(n);
	if (!GetFileVersionInfoW(f.c_str(), 0, n, buf.data())) return "";
	VS_FIXEDFILEINFO* fi = nullptr; UINT len = 0;
	if (!VerQueryValueW(buf.data(), L"\\", (void**)&fi, &len) || !fi) return "";
	char v[64]; sprintf_s(v, "%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS), HIWORD(fi->dwFileVersionLS));
	return v;
}

// Runs maintain.ps1 (embedded) and returns its result lines. Blocks; call from a worker thread.
std::vector<std::string> runMaintenance(bool manual) {
	std::vector<std::string> out;
	HMODULE mod = core_api::get_my_instance();
	HRSRC rs = FindResourceW(mod, MAKEINTRESOURCEW(IDR_MAINTAIN), (LPCWSTR)RT_RCDATA); if (!rs) return out;
	const void* data = LockResource(LoadResource(mod, rs)); DWORD size = SizeofResource(mod, rs);
	wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
	std::wstring script = std::wstring(tmp) + L"foo_enhancements_maintain.ps1";
	std::wstring result = std::wstring(tmp) + L"foo_enhancements_maintain_" + std::to_wstring(GetTickCount64()) + L".txt";
	HANDLE h = CreateFileW(script.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) return out;
	DWORD wr; WriteFile(h, data, size, &wr, nullptr); CloseHandle(h);
	std::wstring qjs = fooYoutubeDir(); qjs = qjs.empty() ? L"none" : qjs + L"\\quickjs\\qjs.exe";
	std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script + L"\" \"" + profileDir() + L"\" " +
		(manual ? L"manual" : L"auto") + L" \"" + qjs + L"\" \"" + result + L"\"";
	SHELLEXECUTEINFOW se = { sizeof(se) }; se.fMask = SEE_MASK_NOCLOSEPROCESS; se.lpFile = L"powershell.exe";
	se.lpParameters = args.c_str(); se.nShow = SW_HIDE;
	if (!ShellExecuteExW(&se) || !se.hProcess) return out;
	WaitForSingleObject(se.hProcess, 10 * 60 * 1000); CloseHandle(se.hProcess);
	std::wstring text; if (subs::readFile(result, text)) for (auto& l : subs::lines(text)) if (!l.empty()) out.push_back(std::string(U(l.c_str()).c_str()));
	DeleteFileW(result.c_str());
	return out;
}

// True when YouTube support still has to be downloaded (first start, or something removed it).
bool youtubeNeedsSetup() {
	if (fooYoutubeDir().empty()) return false;
	std::wstring root = profileDir() + L"\\foo_youtube\\managed\\";
	WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((root + L"*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return true;
	bool ready = false;
	do {
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.') continue;
		std::wstring d = root + fd.cFileName + L"\\";
		if (GetFileAttributesW((d + L"yt-dlp.exe").c_str()) != INVALID_FILE_ATTRIBUTES &&
			GetFileAttributesW((d + L"deno.exe").c_str()) != INVALID_FILE_ATTRIBUTES &&
			GetFileAttributesW((d + L"yt-dlp-plugins\\fooenh\\yt_dlp_plugins\\extractor\\fooenh_youtube.py").c_str()) != INVALID_FILE_ATTRIBUTES) ready = true;
	} while (FindNextFileW(h, &fd));
	FindClose(h);
	return !ready;
}

// ---- foo_youtube 3.10+ only plays YouTube once its yt-dlp source is set (Preferences > Tools >
// Youtube Source > Maintenance). Its settings file is checksummed, so we ship one saved by
// foo_youtube itself (defaults plus yt-dlp: Managed) and put it in place while foobar2000 is closed.

// The yt-dlp source entry in foo_youtube.dll.cfg: {6fd740ac-3d9b-45f5-9382-c5c3d22b3031}.
// Returns 1 = set, 0 = not set, -1 = no settings file yet.
int fooYoutubeYtdlpConfigured() {
	std::wstring path = profileDir() + L"\\configuration\\foo_youtube.dll.cfg";
	HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) return -1;
	std::vector<BYTE> b(GetFileSize(h, nullptr)); DWORD rd = 0;
	ReadFile(h, b.data(), (DWORD)b.size(), &rd, nullptr); CloseHandle(h); b.resize(rd);
	static const BYTE key[16] = { 0xac,0x40,0xd7,0x6f, 0x9b,0x3d, 0xf5,0x45, 0x93,0x82,0xc5,0xc3,0xd2,0x2b,0x30,0x31 };
	for (size_t i = 36; i + 20 <= b.size();) {
		uint32_t n = *(uint32_t*)&b[i + 16];
		if (i + 20 + n > b.size()) break;
		if (memcmp(&b[i], key, 16) == 0) return (n >= 5 && b[i + 20] == 1 && *(uint32_t*)&b[i + 21] != 0) ? 1 : 0;
		i += 20 + n;
	}
	return 0;
}

void finishYoutubeSetupIfNeeded() {
	if (fooYoutubeDir().empty()) return;
	if (fooYoutubeYtdlpConfigured() == 1) return;
	// Only try once per profile, so a failure can never cause a restart loop.
	std::wstring marker = profileDir() + L"\\foo_enhancements-youtube-configured.txt";
	if (GetFileAttributesW(marker.c_str()) != INVALID_FILE_ATTRIBUTES) return;
	HANDLE mh = CreateFileW(marker.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (mh != INVALID_HANDLE_VALUE) CloseHandle(mh);

	HMODULE mod = core_api::get_my_instance();
	HRSRC rs = FindResourceW(mod, MAKEINTRESOURCEW(IDR_YTCFG), (LPCWSTR)RT_RCDATA); if (!rs) return;
	const void* data = LockResource(LoadResource(mod, rs)); DWORD size = SizeofResource(mod, rs);
	wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
	std::wstring tmpl = std::wstring(tmp) + L"foo_enhancements_foo_youtube.cfg";
	HANDLE h = CreateFileW(tmpl.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return;
	DWORD wr; WriteFile(h, data, size, &wr, nullptr); CloseHandle(h);

	wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
	std::wstring cfg = profileDir() + L"\\configuration\\foo_youtube.dll.cfg";
	// After foobar2000 has closed (and saved its own settings), put the file in place and start it again.
	std::wstring cmd = L"$ErrorActionPreference='SilentlyContinue'; Wait-Process -Id " + std::to_wstring(GetCurrentProcessId()) +
		L" -Timeout 60; New-Item -ItemType Directory -Force (Split-Path '" + cfg + L"') | Out-Null; Copy-Item -LiteralPath '" + tmpl +
		L"' -Destination '" + cfg + L"' -Force; Start-Process -FilePath '" + exe + L"'";
	std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -Command \"" + cmd + L"\"";
	if ((INT_PTR)ShellExecuteW(nullptr, L"open", L"powershell.exe", args.c_str(), nullptr, SW_HIDE) <= 32) return;
	FB2K_console_formatter() << "Foobar Enhancements: setting foo_youtube to use yt-dlp; restarting foobar2000";
	speak("Finishing YouTube setup. foobar2000 will restart by itself in a few seconds.");
	SetTimer(nullptr, 0, 3500, [](HWND, UINT, UINT_PTR id, DWORD) { KillTimer(nullptr, id); standard_commands::main_exit(); });
}

const wchar_t* kSetupTitle = L"Foobar Enhancements: setting up YouTube";

void startMaintenanceQuietly() {
	bool setup = youtubeNeedsSetup();
	if (setup) {
		speak("Setting up YouTube support. This can take a minute or two. YouTube won't play until it's done.");
		std::thread([] {
			MessageBoxW(nullptr, L"Setting up YouTube support: downloading yt-dlp and Deno, which YouTube playback needs.\n\n"
				L"This can take a minute or two, depending on your connection. YouTube won't play until it's done.\n"
				L"This window closes by itself when it's finished. You can keep using foobar2000 meanwhile.",
				kSetupTitle, MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
		}).detach();
	}
	std::thread([setup] {
		auto r = runMaintenance(false);
		// Turn "OK|yt-dlp|updated ..." into readable lines.
		pfc::string8 done, problems;
		for (auto& l : r) {
			pfc::list_t<pfc::string8> f; pfc::splitStringSimple_toList(f, '|', l.c_str());
			if (f.get_count() < 3) continue;
			pfc::string8 line; line << f[1] << ": " << f[2];
			FB2K_console_formatter() << "Foobar Enhancements: " << line;
			if (strcmp(f[0], "FAIL") == 0 || strcmp(f[0], "WARN") == 0) problems << "- " << line << "\n"; else done << "- " << line << "\n";
		}
		bool failed = !problems.is_empty() || (setup && youtubeNeedsSetup());
		if (setup) if (HWND box = FindWindowW(L"#32770", kSetupTitle)) PostMessageW(box, WM_CLOSE, 0, 0);
		if (!setup) {
			if (done.is_empty() && problems.is_empty()) return; // nothing changed: stay quiet
			fb2k::inMainThread([done, problems] {
				pfc::string8 m; m << "Foobar Enhancements checked YouTube support when foobar2000 started.\n\n";
				if (!done.is_empty()) m << "What it did:\n" << done << "\n";
				if (!problems.is_empty()) m << "Problems:\n" << problems << "\nPress Ctrl+Shift+U to try again.\n";
				speak(problems.is_empty() ? "YouTube support was updated. Details on screen." : "YouTube support had a problem. Details on screen.");
				MessageBoxW(core_api::get_main_window(), W(m).c_str(), L"Foobar Enhancements: YouTube support",
					MB_OK | (problems.is_empty() ? MB_ICONINFORMATION : MB_ICONWARNING));
			});
			return;
		}
		fb2k::inMainThread([failed] {
			if (failed) {
				speak("YouTube setup didn't finish");
				MessageBoxW(core_api::get_main_window(), L"YouTube setup didn't finish, probably because the download failed.\n\n"
					L"Check your internet connection, then press Ctrl+Shift+U to try again. Details are in View, Console.",
					L"Foobar Enhancements", MB_OK | MB_ICONWARNING);
			} else speak("YouTube is ready");
		});
	}).detach();
}

struct UpdateItem { std::string name, have, latest, url; };

std::wstring updateResultPath() { return profileDir() + L"\\foo_enhancements-update-result.txt"; }

// Installs downloaded packages: a helper waits for foobar2000 to close, swaps the files, and opens it again.
// (Passing a .fb2k-component to foobar2000.exe doesn't install it: foobar2000 tries to play it.)
bool installUpdatesAndRestart(const std::vector<std::pair<UpdateItem, std::wstring>>& files) {
	wchar_t own[MAX_PATH]; GetModuleFileNameW(core_api::get_my_instance(), own, MAX_PATH);
	std::wstring ownDir = own; ownDir.resize(ownDir.find_last_of(L"\\/"));
	std::string list;
	for (auto& f : files) {
		std::wstring dir = f.first.name == "foo_youtube" ? fooYoutubeDir() : ownDir;
		if (dir.empty()) return false;
		list += f.first.name + "|" + f.first.latest + "|" + U(f.second.c_str()).c_str() + "|" + U(dir.c_str()).c_str() + "\r\n";
	}
	HMODULE mod = core_api::get_my_instance();
	HRSRC rs = FindResourceW(mod, MAKEINTRESOURCEW(IDR_UPDATE), (LPCWSTR)RT_RCDATA); if (!rs) return false;
	const void* data = LockResource(LoadResource(mod, rs)); DWORD size = SizeofResource(mod, rs);
	wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
	auto put = [](const std::wstring& path, const void* d, DWORD n) {
		HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false;
		DWORD w = 0; bool ok = WriteFile(h, d, n, &w, nullptr) && w == n; CloseHandle(h); return ok;
	};
	std::wstring script = std::wstring(tmp) + L"foo_enhancements_update.ps1", listFile = std::wstring(tmp) + L"foo_enhancements_update.txt";
	if (!put(script, data, size) || !put(listFile, list.data(), (DWORD)list.size())) return false;
	wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
	std::wstring args = L"-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" + script + L"\" " + std::to_wstring(GetCurrentProcessId()) +
		L" \"" + exe + L"\" " + (sizeof(void*) == 8 ? L"x64" : L"x86") + L" \"" + listFile + L"\" \"" + updateResultPath() + L"\"";
	if ((INT_PTR)ShellExecuteW(nullptr, L"open", L"powershell.exe", args.c_str(), nullptr, SW_HIDE) <= 32) return false;
	speak("Installing. foobar2000 will close and open again by itself.");
	SetTimer(nullptr, 0, 3000, [](HWND, UINT, UINT_PTR id, DWORD) { KillTimer(nullptr, id); standard_commands::main_exit(); });
	return true;
}

// After the restart: say how the update went.
void reportFinishedUpdate() {
	std::wstring path = updateResultPath(), text;
	if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return;
	bool read = subs::readFile(path, text); DeleteFileW(path.c_str()); if (!read) return;
	pfc::string8 m; bool failed = false;
	for (auto& l : subs::lines(text)) {
		pfc::list_t<pfc::string8> f; pfc::splitStringSimple_toList(f, '|', U(l.c_str()).c_str());
		if (f.get_count() < 3) continue;
		if (strcmp(f[0], "FAIL") == 0) failed = true;
		m << f[1] << " " << f[2] << ".\n";
	}
	if (m.is_empty()) return;
	FB2K_console_formatter() << "Foobar Enhancements: " << m;
	speak(m);
	if (failed) MessageBoxW(core_api::get_main_window(), W(m).c_str(), L"Foobar Enhancements updates", MB_OK | MB_ICONWARNING);
}

void checkForUpdates(bool manual) {
	if (g_updateBusy.exchange(true)) { if (manual) speak("Already checking"); return; }
	if (manual) {
		speak("Checking for updates and testing YouTube. About 15 seconds.");
		// Say "still checking" every 10 seconds so it never seems stuck.
		SetTimer(nullptr, 0, 10000, [](HWND, UINT, UINT_PTR id, DWORD) {
			if (!g_updateBusy) { KillTimer(nullptr, id); return; }
			speak("Still checking");
		});
	}
	cfg_lastUpdateCheck = (int64_t)time(nullptr);
	std::thread([manual] {
		std::vector<UpdateItem> items; std::string notes; bool online = false;
		// FooEnhancements, from GitHub releases.
		std::string j;
		if (httpGet(L"https://api.github.com/repos/" TEXT(UPDATE_REPO) L"/releases/latest", j)) {
			online = true;
			std::string tag = jsonString(j, "tag_name"), url; notes = jsonString(j, "body");
			for (size_t pos = 0;;) { size_t at; std::string u = jsonString(j, "browser_download_url", pos, &at); if (u.empty()) break; if (u.size() > 15 && u.compare(u.size() - 15, 15, ".fb2k-component") == 0) { url = u; break; } pos = at + 1; }
			if (!tag.empty() && !url.empty() && versionParts(tag) > versionParts(COMPONENT_VERSION)) items.push_back({ "Foobar Enhancements", COMPONENT_VERSION, tag, url });
		}
		// foo_youtube, from its author's site.
		std::string have = fooYoutubeVersion(), page;
		if (!have.empty() && httpGet(L"https://fy.3dyd.com/download/", page)) {
			online = true;
			size_t a = page.find("foo_youtube_");
			while (a != std::string::npos) {
				size_t e = page.find(".fb2k-component", a);
				if (e != std::string::npos && e - a < 40) {
					std::string ver = page.substr(a + 12, e - a - 12);
					if (versionParts(ver) > versionParts(have) && (manual || ver != cfg_skipFy.get().c_str()))
						items.push_back({ "foo_youtube", have, ver, "https://fy.3dyd.com/download/foo_youtube_" + ver + ".fb2k-component" });
					break;
				}
				a = page.find("foo_youtube_", a + 1);
			}
		}
		// yt-dlp and Deno: repaired and updated by the maintenance script; tested when checking by hand.
		std::vector<std::string> health = manual ? runMaintenance(true) : std::vector<std::string>();

		fb2k::inMainThread([=] {
			g_updateBusy = false;
			pfc::string8 report; int fails = 0;
			for (auto& l : health) {
				pfc::list_t<pfc::string8> f; pfc::splitStringSimple_toList(f, '|', l.c_str());
				if (f.get_count() < 3) continue;
				bool bad = strcmp(f[0], "FAIL") == 0; if (bad) ++fails;
				report << (bad ? "Problem: " : "") << f[1] << ": " << f[2] << "\n";
				FB2K_console_formatter() << "Foobar Enhancements: " << l.c_str();
			}
			if (!online) {
				if (manual) {
					speak("Couldn't check for updates");
					MessageBoxW(core_api::get_main_window(), L"Couldn't check for updates. Check your internet connection and try again.", L"Foobar Enhancements", MB_OK | MB_ICONWARNING);
				}
				return;
			}
			if (items.empty()) {
				if (manual) {
					pfc::string8 m; m << "Everything is up to date. Foobar Enhancements " << COMPONENT_VERSION;
					if (!have.empty()) m << ", foo_youtube " << have.c_str();
					m << ".\n\nYouTube check:\n" << (report.is_empty() ? "No results.\n" : report.c_str());
					speak(fails ? "Up to date, but the YouTube check found a problem" : "Everything is up to date and YouTube works");
					MessageBoxW(core_api::get_main_window(), W(m).c_str(), L"Foobar Enhancements", MB_OK | (fails ? MB_ICONWARNING : MB_ICONINFORMATION));
				}
				return;
			}
			pfc::string8 msg; msg << "Updates are available:\n\n";
			for (auto& it : items) msg << it.name.c_str() << ": " << it.latest.c_str() << " (you have " << it.have.c_str() << ")\n";
			if (!notes.empty() && items[0].name == "Foobar Enhancements") {
				std::string n = notes.substr(0, 900); for (size_t i; (i = n.find("\\r")) != std::string::npos;) n.erase(i, 2);
				for (size_t i; (i = n.find("\\n")) != std::string::npos;) n.replace(i, 2, "\n");
				msg << "\nWhat's new in Foobar Enhancements:\n" << n.c_str() << "\n";
			}
			if (!report.is_empty()) msg << "\nYouTube check:\n" << report;
			msg << "\nDownload and install now? foobar2000 will close, install them, and open again by itself.";
			speak("Updates available");
			if (MessageBoxW(core_api::get_main_window(), W(msg).c_str(), L"Foobar Enhancements updates", MB_YESNO | MB_ICONINFORMATION) != IDYES) {
				for (auto& it : items) if (it.name == "foo_youtube") cfg_skipFy = it.latest.c_str();
				return;
			}
			speak("Downloading updates");
			std::thread([items] {
				wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
				std::vector<std::pair<UpdateItem, std::wstring>> files; bool ok = true;
				for (auto& it : items) {
					std::wstring file = std::wstring(tmp) + W(it.url.substr(it.url.find_last_of('/') + 1).c_str());
					std::string body; if (!httpGet(W(it.url.c_str()), body, file)) { ok = false; break; }
					files.push_back({ it, file });
				}
				fb2k::inMainThread([ok, files] {
					if (!ok) { speak("A download failed. Try again later."); return; }
					if (!installUpdatesAndRestart(files)) {
						speak("The update couldn't be installed");
						MessageBoxW(core_api::get_main_window(), L"The update couldn't be installed. You can install it by hand from https://github.com/" TEXT(UPDATE_REPO) L"/releases/latest",
							L"Foobar Enhancements updates", MB_OK | MB_ICONWARNING);
					}
				});
			}).detach();
		});
	}).detach();
}

void openYoutubeSearch() {
	HWND mw = core_api::get_main_window();
	if (IsIconic(mw)) ShowWindow(mw, SW_RESTORE);
	ShowWindow(mw, SW_SHOW); SetForegroundWindow(mw);
	if (!runMenuCommandByName("Search on Site") && !runMenuCommandByName("Search (Integrated)"))
		speak("foo_youtube search was not found. Is foo_youtube installed?");
}

class Init : public initquit {
public:
	void on_init() override {
		INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
		InitCommonControlsEx(&icc);
		g_speed = cfg_speed_permille.get() / 1000.0;
		loadSoundSettings();
		if (g_speed.load() <= 0) g_speed = 1.0;
		message_loop::get()->add_message_filter(&g_keyfilter);
		m_timer = SetTimer(nullptr, 0, 1000, SleepTick);
		applyGlobalHotkeys();
		fb2k::inMainThread(installAllLocks);
		SetTimer(nullptr, 0, 2000, [](HWND, UINT, UINT_PTR id, DWORD) { KillTimer(nullptr, id); reportFinishedUpdate(); });
		SetTimer(nullptr, 0, 2500, [](HWND, UINT, UINT_PTR id, DWORD) { KillTimer(nullptr, id); offerMigration(false); });
		SetTimer(nullptr, 0, 15000, [](HWND, UINT, UINT_PTR id, DWORD) {
			KillTimer(nullptr, id);
			startMaintenanceQuietly();
			fb2k::inMainThread([] { finishYoutubeSetupIfNeeded(); });
			if (cfg_autoUpdate.get() && (int64_t)time(nullptr) - cfg_lastUpdateCheck.get() > 20 * 3600) checkForUpdates(false);
		});
		m_subTimer = SetTimer(nullptr, 0, 120, SubTick);
	}
	void on_quit() override {
		unregisterGlobalHotkeys(); if (g_hkWnd) { DestroyWindow(g_hkWnd); g_hkWnd = nullptr; }
		if (m_timer) KillTimer(nullptr, m_timer);
		if (m_subTimer) KillTimer(nullptr, m_subTimer);
		g_subTrack.release();
		message_loop::get()->remove_message_filter(&g_keyfilter);
		if (g_popup) DestroyWindow(g_popup);
		g_pendingTrack.release();
		g_locks.clear();
	}
private:
	UINT_PTR m_timer = 0, m_subTimer = 0;
};
static initquit_factory_t<Init> g_init;

} // namespace
