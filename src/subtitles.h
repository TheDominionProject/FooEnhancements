#pragma once
// Subtitle parsing: SubRip (.srt), WebVTT (.vtt) and LRC (.lrc / synced lyrics tags).

#include <string>
#include <vector>
#include <algorithm>
#include <windows.h>

struct SubCue { double start = 0, end = 0; std::wstring text; };

namespace subs {

inline std::wstring decode(const std::string& raw) {
	std::string s = raw;
	if (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) s.erase(0, 3);
	if (raw.size() >= 2 && (unsigned char)raw[0] == 0xFF && (unsigned char)raw[1] == 0xFE) // UTF-16 LE
		return std::wstring((const wchar_t*)(raw.data() + 2), (raw.size() - 2) / 2);
	UINT cp = CP_UTF8;
	if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), nullptr, 0) == 0) cp = CP_ACP;
	int n = MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), nullptr, 0);
	std::wstring w(n, L'\0'); MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), w.data(), n);
	return w;
}

inline std::vector<std::wstring> lines(const std::wstring& t) {
	std::vector<std::wstring> out; std::wstring cur;
	for (wchar_t c : t) { if (c == L'\n') { if (!cur.empty() && cur.back() == L'\r') cur.pop_back(); out.push_back(cur); cur.clear(); } else cur += c; }
	if (!cur.empty()) { if (cur.back() == L'\r') cur.pop_back(); out.push_back(cur); }
	return out;
}

inline std::wstring trim(const std::wstring& s) {
	size_t a = s.find_first_not_of(L" \t\r\n"); if (a == std::wstring::npos) return L"";
	size_t b = s.find_last_not_of(L" \t\r\n"); return s.substr(a, b - a + 1);
}

// Removes <i>, {\an8} and similar markup.
inline std::wstring stripTags(const std::wstring& s) {
	std::wstring o; int depthA = 0, depthB = 0;
	for (wchar_t c : s) {
		if (c == L'<') { ++depthA; continue; } if (c == L'>' && depthA) { --depthA; continue; }
		if (c == L'{') { ++depthB; continue; } if (c == L'}' && depthB) { --depthB; continue; }
		if (!depthA && !depthB) o += c;
	}
	return o;
}

// "01:02:03,456", "02:03.456", "1:02:03.4"
inline bool parseStamp(const std::wstring& s, double& out) {
	double parts[3] = { 0, 0, 0 }; int n = 0; double frac = 0, div = 1; bool inFrac = false, any = false;
	for (wchar_t c : s) {
		if (c >= L'0' && c <= L'9') { any = true; if (inFrac) { div *= 10; frac += (c - L'0') / div; } else parts[n] = parts[n] * 10 + (c - L'0'); }
		else if (c == L':') { if (inFrac || ++n > 2) return false; }
		else if (c == L',' || c == L'.') { if (inFrac) return false; inFrac = true; }
		else if (c == L' ') continue;
		else return false;
	}
	if (!any) return false;
	double t = 0; for (int i = 0; i <= n; ++i) t = t * 60 + parts[i];
	out = t + frac; return true;
}

// SRT and VTT share the "start --> end" block layout.
inline std::vector<SubCue> parseBlocks(const std::wstring& text) {
	std::vector<SubCue> cues; auto ls = lines(text);
	for (size_t i = 0; i < ls.size(); ++i) {
		size_t arrow = ls[i].find(L"-->");
		if (arrow == std::wstring::npos) continue;
		std::wstring a = trim(ls[i].substr(0, arrow)), b = trim(ls[i].substr(arrow + 3));
		size_t sp = b.find(L' '); if (sp != std::wstring::npos) b = b.substr(0, sp); // VTT cue settings
		SubCue c; if (!parseStamp(a, c.start) || !parseStamp(b, c.end)) continue;
		std::wstring body;
		for (++i; i < ls.size() && !trim(ls[i]).empty(); ++i) {
			if (ls[i].find(L"-->") != std::wstring::npos) { --i; break; }
			std::wstring l = trim(stripTags(ls[i])); if (l.empty()) continue;
			if (!body.empty()) body += L" "; body += l;
		}
		if (!body.empty()) { c.text = body; cues.push_back(c); }
	}
	return cues;
}

// LRC: "[01:23.45]text", several stamps per line allowed. Each line lasts until the next.
inline std::vector<SubCue> parseLrc(const std::wstring& text) {
	std::vector<SubCue> cues; double offset = 0;
	for (auto& raw : lines(text)) {
		std::wstring l = trim(raw); std::vector<double> stamps; size_t p = 0;
		while (p < l.size() && l[p] == L'[') {
			size_t e = l.find(L']', p); if (e == std::wstring::npos) break;
			std::wstring tag = l.substr(p + 1, e - p - 1); double t;
			if (tag.rfind(L"offset:", 0) == 0) offset = _wtof(tag.c_str() + 7) / 1000.0;
			else if (parseStamp(tag, t)) stamps.push_back(t);
			p = e + 1;
		}
		std::wstring body = trim(stripTags(l.substr(p)));
		for (double t : stamps) { SubCue c; c.start = (std::max)(0.0, t - offset); c.text = body; cues.push_back(c); }
	}
	std::sort(cues.begin(), cues.end(), [](const SubCue& a, const SubCue& b) { return a.start < b.start; });
	for (size_t i = 0; i < cues.size(); ++i) cues[i].end = i + 1 < cues.size() ? cues[i + 1].start : cues[i].start + 8;
	cues.erase(std::remove_if(cues.begin(), cues.end(), [](const SubCue& c) { return c.text.empty(); }), cues.end());
	return cues;
}

inline bool looksLikeLrc(const std::wstring& t) {
	auto ls = lines(t); int hits = 0;
	for (auto& l : ls) { double d; size_t e = l.find(L']'); if (!l.empty() && l[0] == L'[' && e != std::wstring::npos && parseStamp(l.substr(1, e - 1), d)) ++hits; }
	return hits >= 2;
}

inline std::vector<SubCue> parseAny(const std::wstring& t) {
	if (t.find(L"-->") != std::wstring::npos) { auto c = parseBlocks(t); if (!c.empty()) return c; }
	if (looksLikeLrc(t)) return parseLrc(t);
	return {};
}

inline bool readFile(const std::wstring& path, std::wstring& out) {
	HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) return false;
	LARGE_INTEGER sz; GetFileSizeEx(h, &sz);
	if (sz.QuadPart > 20 * 1024 * 1024) { CloseHandle(h); return false; }
	std::string raw((size_t)sz.QuadPart, '\0'); DWORD rd = 0;
	BOOL ok = ReadFile(h, raw.data(), (DWORD)raw.size(), &rd, nullptr); CloseHandle(h);
	if (!ok) return false; raw.resize(rd); out = decode(raw); return true;
}

// Index of the cue showing at time t, or -1.
inline int find(const std::vector<SubCue>& cues, double t) {
	auto it = std::upper_bound(cues.begin(), cues.end(), t, [](double v, const SubCue& c) { return v < c.start; });
	if (it == cues.begin()) return -1; --it;
	return t < it->end ? (int)(it - cues.begin()) : -1;
}

} // namespace subs
