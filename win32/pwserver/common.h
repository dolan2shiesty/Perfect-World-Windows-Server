// pwserver: includes, small helpers and the console/file logger
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <io.h>
#include <fcntl.h>

#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <sqlite3.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "lang.h"

inline const char *PWSERVER_VERSION = "3.2";

// ===================================================================== utils

inline std::string trim(const std::string &s)
{
	size_t b = s.find_first_not_of(" \t\r\n");
	if (b == std::string::npos) return std::string();
	size_t e = s.find_last_not_of(" \t\r\n");
	return s.substr(b, e - b + 1);
}

inline std::string lower(std::string s)
{
	for (char &c : s) c = (char)tolower((unsigned char)c);
	return s;
}

inline std::vector<std::string> split(const std::string &s, char sep)
{
	std::vector<std::string> v;
	std::string cur;
	for (char c : s) {
		if (c == sep) { v.push_back(cur); cur.clear(); }
		else cur += c;
	}
	v.push_back(cur);
	return v;
}

inline std::vector<std::string> split_ws(const std::string &s)
{
	std::vector<std::string> v;
	std::istringstream is(s);
	std::string w;
	while (is >> w) v.push_back(w);
	return v;
}

inline std::wstring widen(const std::string &s)
{
	if (s.empty()) return std::wstring();
	int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
	std::wstring w(n, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
	return w;
}

inline std::string narrow(const std::wstring &w)
{
	if (w.empty()) return std::string();
	int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
	std::string s(n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, NULL, NULL);
	return s;
}

inline bool valid_utf8(const std::string &s)
{
	return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), NULL, 0) > 0 || s.empty();
}

// daemons print GBK (Chinese) text; show it readable on a UTF-8 console
inline std::string to_utf8_display(const std::string &s)
{
	if (valid_utf8(s)) return s;
	int n = MultiByteToWideChar(936, 0, s.data(), (int)s.size(), NULL, 0);
	if (n <= 0) return s;
	std::wstring w(n, L'\0');
	MultiByteToWideChar(936, 0, s.data(), (int)s.size(), &w[0], n);
	return narrow(w);
}

inline bool file_exists(const std::string &p)
{
	DWORD a = GetFileAttributesW(widen(p).c_str());
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

inline bool dir_exists(const std::string &p)
{
	DWORD a = GetFileAttributesW(widen(p).c_str());
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

inline void make_dirs(const std::string &p)
{
	for (size_t i = 1; i <= p.size(); ++i)
		if (i == p.size() || p[i] == '/' || p[i] == '\\')
			CreateDirectoryW(widen(p.substr(0, i)).c_str(), NULL);
}

inline bool read_file(const std::string &p, std::string &out)
{
	std::ifstream f(widen(p).c_str(), std::ios::binary);
	if (!f) return false;
	std::ostringstream ss;
	ss << f.rdbuf();
	out = ss.str();
	return true;
}

inline bool write_file(const std::string &p, const std::string &data)
{
	std::string tmp = p + ".tmp";
	{
		std::ofstream f(widen(tmp).c_str(), std::ios::binary | std::ios::trunc);
		if (!f) return false;
		f << data;
		if (!f) return false;
	}
	return MoveFileExW(widen(tmp).c_str(), widen(p).c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

inline bool copy_file(const std::string &from, const std::string &to, bool overwrite)
{
	return CopyFileW(widen(from).c_str(), widen(to).c_str(), overwrite ? FALSE : TRUE) != 0;
}

// recursive copy of a template directory; existing files are kept unless overwrite
inline void copy_tree(const std::string &from, const std::string &to, bool overwrite)
{
	make_dirs(to);
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(widen(from + "\\*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		std::string name = narrow(fd.cFileName);
		if (name == "." || name == "..") continue;
		std::string src = from + "\\" + name, dst = to + "\\" + name;
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) copy_tree(src, dst, overwrite);
		else copy_file(src, dst, overwrite);
	} while (FindNextFileW(h, &fd));
	FindClose(h);
}

inline void remove_tree(const std::string &dir)
{
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(widen(dir + "\\*").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE) {
		do {
			std::string name = narrow(fd.cFileName);
			if (name == "." || name == "..") continue;
			std::string p = dir + "\\" + name;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) remove_tree(p);
			else { SetFileAttributesW(widen(p).c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(widen(p).c_str()); }
		} while (FindNextFileW(h, &fd));
		FindClose(h);
	}
	RemoveDirectoryW(widen(dir).c_str());
}

// "90m", "2h", "1d", "1h30m" -> seconds (0 = invalid)
inline long long parse_duration(const std::string &s)
{
	long long total = 0, num = 0;
	bool have = false;
	for (char ch : lower(s)) {
		if (isdigit((unsigned char)ch)) { num = num * 10 + (ch - '0'); have = true; continue; }
		long long unit = ch == 'd' ? 86400 : ch == 'h' ? 3600 : ch == 'm' ? 60 : ch == 's' ? 1 : 0;
		if (!unit || !have) return 0;
		total += num * unit;
		num = 0;
		have = false;
	}
	if (have) total += num * 60;   // bare number = minutes
	return total;
}

inline std::string exe_dir()
{
	wchar_t buf[MAX_PATH * 2];
	DWORD n = GetModuleFileNameW(NULL, buf, sizeof(buf) / sizeof(buf[0]));
	std::wstring p(buf, n);
	size_t i = p.find_last_of(L"\\/");
	return narrow(i == std::wstring::npos ? L"." : p.substr(0, i));
}

inline std::string now_str(const char *fmt = "%H:%M:%S")
{
	time_t t = time(NULL);
	struct tm tmv;
	localtime_s(&tmv, &t);
	char b[64];
	strftime(b, sizeof(b), fmt, &tmv);
	return b;
}

inline std::string hex(const unsigned char *p, size_t n)
{
	static const char *d = "0123456789abcdef";
	std::string s;
	for (size_t i = 0; i < n; ++i) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
	return s;
}

inline bool unhex(const std::string &s, std::string &out)
{
	if (s.size() % 2) return false;
	out.clear();
	for (size_t i = 0; i < s.size(); i += 2) {
		auto v = [](char c) -> int {
			if (c >= '0' && c <= '9') return c - '0';
			c = (char)tolower((unsigned char)c);
			if (c >= 'a' && c <= 'f') return c - 'a' + 10;
			return -1;
		};
		int a = v(s[i]), b = v(s[i + 1]);
		if (a < 0 || b < 0) return false;
		out += (char)(a * 16 + b);
	}
	return true;
}

inline std::string md5_raw(const std::string &data)
{
	unsigned char out[EVP_MAX_MD_SIZE];
	unsigned int n = 0;
	EVP_Digest(data.data(), data.size(), out, &n, EVP_md5(), NULL);
	return std::string((char *)out, n);
}

// Held from CreatePipe until our copy of the write end is closed: a program
// started meanwhile by another thread would inherit it, and whoever reads the
// pipe would wait until that program (a service) ends
inline std::mutex g_spawn_m;

// ===================================================================== logging

enum Color { C_DEFAULT = 7, C_GRAY = 8, C_GREEN = 10, C_CYAN = 11, C_RED = 12, C_MAGENTA = 13, C_YELLOW = 14, C_WHITE = 15 };

class Logger
{
	std::mutex m;
	FILE *file = nullptr;
	HANDLE console = INVALID_HANDLE_VALUE;
	bool is_console = false;
	std::string dir;
	// logs\<folder>\<YYYY-MM-DD>.log, one open file per folder (mapas\is155, servicos\glinkd...)
	struct Daily { FILE *f = nullptr; std::string day; };
	std::map<std::string, Daily> daily;
	std::string cleaned_day;

	// delete the .log files under dir older than keep_days (by last write); recursive
	void cleanup_dir(const std::string &d, const FILETIME &limit)
	{
		WIN32_FIND_DATAW fd;
		HANDLE h = FindFirstFileW(widen(d + "\\*").c_str(), &fd);
		if (h == INVALID_HANDLE_VALUE) return;
		do {
			std::string name = narrow(fd.cFileName);
			if (name == "." || name == "..") continue;
			std::string p = d + "\\" + name;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { cleanup_dir(p, limit); continue; }
			if (name == "latest.log" || name.size() < 4 || name.compare(name.size() - 4, 4, ".log") != 0) continue;
			if (CompareFileTime(&fd.ftLastWriteTime, &limit) < 0) DeleteFileW(widen(p).c_str());
		} while (FindNextFileW(h, &fd));
		FindClose(h);
	}

	void cleanup_old()   // with m held
	{
		std::string today = now_str("%Y-%m-%d");
		if (keep_days <= 0 || dir.empty() || today == cleaned_day) return;
		cleaned_day = today;
		FILETIME now;
		GetSystemTimeAsFileTime(&now);
		ULARGE_INTEGER u;
		u.LowPart = now.dwLowDateTime; u.HighPart = now.dwHighDateTime;
		u.QuadPart -= (ULONGLONG)keep_days * 24ULL * 3600ULL * 10000000ULL;
		FILETIME limit;
		limit.dwLowDateTime = u.LowPart; limit.dwHighDateTime = u.HighPart;
		cleanup_dir(dir, limit);
	}

	void write_daily(const std::string &folder, const std::string &msg)   // with m held
	{
		std::string day = now_str("%Y-%m-%d");
		Daily &d = daily[folder];
		if (!d.f || d.day != day) {
			if (d.f) fclose(d.f);
			make_dirs(dir + "\\" + folder);
			d.f = _wfopen(widen(dir + "\\" + folder + "\\" + day + ".log").c_str(), L"ab");
			d.day = day;
			cleanup_old();
		}
		if (!d.f) return;
		std::string s = "[" + now_str() + "] " + msg + "\n";
		fwrite(s.data(), 1, s.size(), d.f);
		fflush(d.f);
	}

public:
	bool debug = false;
	int keep_days = 0;    // server.properties log-keep-days (0 = keep everything)

	// a line of a service's output: always to logs\<folder>\<day>.log; to the
	// console and latest.log too when it matters (errors, status, summaries)
	void service_line(const std::string &source, const std::string &folder, const std::string &text, int color, bool to_main)
	{
		{
			std::lock_guard<std::mutex> l(m);
			write_daily(folder, to_utf8_display(text));
		}
		if (to_main) line(source, text, color);
	}

	void start_cleanup()
	{
		std::lock_guard<std::mutex> l(m);
		cleanup_old();
	}

	void open(const std::string &d)
	{
		dir = d;
		make_dirs(dir);
		std::string latest = dir + "\\latest.log";
		if (file_exists(latest)) {
			// keep the previous run, like Minecraft does
			WIN32_FILE_ATTRIBUTE_DATA a;
			std::string stamp = now_str("%Y-%m-%d_%H-%M-%S");
			if (GetFileAttributesExW(widen(latest).c_str(), GetFileExInfoStandard, &a)) {
				SYSTEMTIME st;
				FILETIME lt;
				FileTimeToLocalFileTime(&a.ftLastWriteTime, &lt);
				FileTimeToSystemTime(&lt, &st);
				char b[64];
				snprintf(b, sizeof(b), "%04d-%02d-%02d_%02d-%02d-%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
				stamp = b;
			}
			MoveFileExW(widen(latest).c_str(), widen(dir + "\\" + stamp + ".log").c_str(), MOVEFILE_REPLACE_EXISTING);
		}
		file = _wfopen(widen(latest).c_str(), L"ab");
		console = GetStdHandle(STD_OUTPUT_HANDLE);
		DWORD mode;
		is_console = GetConsoleMode(console, &mode) != 0;
	}

	// to_console=false: only logs/latest.log (used for chatty startup output)
	void line(const std::string &source, const std::string &text, int color, bool to_console = true)
	{
		std::lock_guard<std::mutex> l(m);
		std::string ts = now_str();
		std::string msg = to_utf8_display(text);
		if (!to_console) {
		} else if (is_console) {
			SetConsoleTextAttribute(console, C_GRAY);
			std::string head = "[" + ts + "] ";
			fwrite(head.data(), 1, head.size(), stdout);
			SetConsoleTextAttribute(console, (WORD)color);
			std::string src = "[" + source + "] ";
			fwrite(src.data(), 1, src.size(), stdout);
			SetConsoleTextAttribute(console, (WORD)(color == C_RED || color == C_YELLOW ? color : C_DEFAULT));
			fwrite(msg.data(), 1, msg.size(), stdout);
			fputc('\n', stdout);
			SetConsoleTextAttribute(console, C_DEFAULT);
		} else {
			std::string s = "[" + ts + "] [" + source + "] " + msg + "\n";
			fwrite(s.data(), 1, s.size(), stdout);
		}
		fflush(stdout);
		if (file) {
			std::string s = "[" + now_str("%Y-%m-%d %H:%M:%S") + "] [" + source + "] " + msg + "\n";
			fwrite(s.data(), 1, s.size(), file);
			fflush(file);
		}
	}
};

inline Logger g_log;

inline void logf(const char *src, int color, const char *fmt, ...)
{
	char buf[4096];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), T(fmt), ap);   // lang.cpp: in the server's language
	va_end(ap);
	g_log.line(T(src), buf, color);
}

#define INFO(...)  logf("pwserver", C_WHITE, __VA_ARGS__)
#define WARN(...)  logf("pwserver", C_YELLOW, __VA_ARGS__)
#define ERR(...)   logf("pwserver", C_RED, __VA_ARGS__)
