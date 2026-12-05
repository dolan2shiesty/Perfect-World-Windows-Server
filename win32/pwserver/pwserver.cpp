// pwserver.exe - one-console manager for the Windows build of the PW server.
//
//   * server.properties  : the only file an operator has to edit
//   * first run          : lays out run/<daemon>/ working dirs from templates/
//   * start              : logservice -> uniquenamed -> gamedbd -> auth ->
//                          gdeliveryd -> gfactiond -> glinkd -> gs, each one
//                          waited for (port open) before the next
//   * logs               : every daemon's output merged on this console and in
//                          logs/latest.log
//   * built-in auth      : replaces gauthd (accounts.db = SQLite, commands below)
//   * stop / Ctrl+C      : reverse order, databases checkpointed first
//
// Build: part of the MinGW32 CMake project (target pwserver).

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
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

static const char *PWSERVER_VERSION = "1.0";

// ===================================================================== utils

static std::string trim(const std::string &s)
{
	size_t b = s.find_first_not_of(" \t\r\n");
	if (b == std::string::npos) return std::string();
	size_t e = s.find_last_not_of(" \t\r\n");
	return s.substr(b, e - b + 1);
}

static std::string lower(std::string s)
{
	for (char &c : s) c = (char)tolower((unsigned char)c);
	return s;
}

static std::vector<std::string> split(const std::string &s, char sep)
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

static std::vector<std::string> split_ws(const std::string &s)
{
	std::vector<std::string> v;
	std::istringstream is(s);
	std::string w;
	while (is >> w) v.push_back(w);
	return v;
}

static std::wstring widen(const std::string &s)
{
	if (s.empty()) return std::wstring();
	int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
	std::wstring w(n, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
	return w;
}

static std::string narrow(const std::wstring &w)
{
	if (w.empty()) return std::string();
	int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
	std::string s(n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, NULL, NULL);
	return s;
}

static bool valid_utf8(const std::string &s)
{
	return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), (int)s.size(), NULL, 0) > 0 || s.empty();
}

// daemons print GBK (Chinese) text; show it readable on a UTF-8 console
static std::string to_utf8_display(const std::string &s)
{
	if (valid_utf8(s)) return s;
	int n = MultiByteToWideChar(936, 0, s.data(), (int)s.size(), NULL, 0);
	if (n <= 0) return s;
	std::wstring w(n, L'\0');
	MultiByteToWideChar(936, 0, s.data(), (int)s.size(), &w[0], n);
	return narrow(w);
}

static bool file_exists(const std::string &p)
{
	DWORD a = GetFileAttributesW(widen(p).c_str());
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static bool dir_exists(const std::string &p)
{
	DWORD a = GetFileAttributesW(widen(p).c_str());
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static void make_dirs(const std::string &p)
{
	for (size_t i = 1; i <= p.size(); ++i)
		if (i == p.size() || p[i] == '/' || p[i] == '\\')
			CreateDirectoryW(widen(p.substr(0, i)).c_str(), NULL);
}

static bool read_file(const std::string &p, std::string &out)
{
	std::ifstream f(widen(p).c_str(), std::ios::binary);
	if (!f) return false;
	std::ostringstream ss;
	ss << f.rdbuf();
	out = ss.str();
	return true;
}

static bool write_file(const std::string &p, const std::string &data)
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

static bool copy_file(const std::string &from, const std::string &to, bool overwrite)
{
	return CopyFileW(widen(from).c_str(), widen(to).c_str(), overwrite ? FALSE : TRUE) != 0;
}

// recursive copy of a template directory; existing files are kept unless overwrite
static void copy_tree(const std::string &from, const std::string &to, bool overwrite)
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

static std::string exe_dir()
{
	wchar_t buf[MAX_PATH * 2];
	DWORD n = GetModuleFileNameW(NULL, buf, sizeof(buf) / sizeof(buf[0]));
	std::wstring p(buf, n);
	size_t i = p.find_last_of(L"\\/");
	return narrow(i == std::wstring::npos ? L"." : p.substr(0, i));
}

static std::string now_str(const char *fmt = "%H:%M:%S")
{
	time_t t = time(NULL);
	struct tm tmv;
	localtime_s(&tmv, &t);
	char b[64];
	strftime(b, sizeof(b), fmt, &tmv);
	return b;
}

static std::string hex(const unsigned char *p, size_t n)
{
	static const char *d = "0123456789abcdef";
	std::string s;
	for (size_t i = 0; i < n; ++i) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
	return s;
}

static bool unhex(const std::string &s, std::string &out)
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

static std::string md5_raw(const std::string &data)
{
	unsigned char out[EVP_MAX_MD_SIZE];
	unsigned int n = 0;
	EVP_Digest(data.data(), data.size(), out, &n, EVP_md5(), NULL);
	return std::string((char *)out, n);
}

// ===================================================================== logging

enum Color { C_DEFAULT = 7, C_GRAY = 8, C_GREEN = 10, C_CYAN = 11, C_RED = 12, C_MAGENTA = 13, C_YELLOW = 14, C_WHITE = 15 };

class Logger
{
	std::mutex m;
	FILE *file = nullptr;
	HANDLE console = INVALID_HANDLE_VALUE;
	bool is_console = false;
public:
	bool debug = false;

	void open(const std::string &dir)
	{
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

static Logger g_log;

static void logf(const char *src, int color, const char *fmt, ...)
{
	char buf[4096];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	g_log.line(src, buf, color);
}

#define INFO(...)  logf("pwserver", C_WHITE, __VA_ARGS__)
#define WARN(...)  logf("pwserver", C_YELLOW, __VA_ARGS__)
#define ERR(...)   logf("pwserver", C_RED, __VA_ARGS__)

// ===================================================================== properties

struct PropDef { const char *key, *def, *comment; };

static const PropDef PROP_DEFS[] = {
	{ "server-name",       "Perfect World",  "Nome mostrado no console" },
	{ "zone-id",           "1",              "ID da zona (numero do servidor) - preferencialmente deixe 1" },
	{ "aid",               "1",              "ID da area (grupo de servidores) - preferencialmente deixe 1" },
	{ "link-port",         "29000",          "Porta TCP onde os jogadores conectam (glinkd). Libere no firewall/roteador" },
	{ "link-bind-address", "0.0.0.0",        "Endereco em que o glinkd escuta (0.0.0.0 = todas as placas de rede)" },
	{ "max-players",       "3000",           "Limite de jogadores conectados no glinkd" },
	{ "auth-port",         "29200",          "Porta interna do auth embutido (gdeliveryd conecta aqui)" },
	{ "auto-restart",      "true",           "Reiniciar automaticamente um servico que cair" },
	{ "start-gs",          "auto",           "auto = inicia o gs se houver dados do mundo; true / false" },
	{ "gs-instances",      "gs01,is61",      "Instancias de mapa do gs (separadas por virgula); is61 = mapa inicial dos personagens novos" },
	{ "gamed-dir",         "gamed",          "Pasta com os dados do servidor de jogo (config/, world/, gs.conf ...)" },
	{ "gm-on-create",      "false",          "Contas novas ja nascem GM" },
	{ "accounts-db",       "accounts.db",    "Banco de contas (SQLite), relativo a pasta do pwserver ou caminho completo" },
	{ "debug",             "false",          "Mostrar mensagens de depuracao do auth" },
	{ "exp-rate",          "1",              "Multiplicador de EXP do servidor (1 a 10, em passos de 0.5) - use o comando exp" },
	{ "exp-rate-until",    "0",              "Fim do evento de EXP (AAAA-MM-DD HH:MM); 0 = sem fim. Depois volta para 1" },
	{ "drop-rate",         "1",              "Drop de itens: 1 = normal, 2 = em dobro - use o comando drop" },
	{ "drop-rate-until",   "0",              "Fim do evento de drop (AAAA-MM-DD HH:MM); 0 = sem fim. Depois volta para 1" },
	{ "fallback-pos",      "510 650",        "Jogador cujo mapa esta desligado entra no mundo (gs01) nesta coordenada: X Y como no mapa do jogo, e a altura opcional (sem altura = no chao). Vazio = desligado. Vale ao reiniciar gs e gdeliveryd" },
};

class Properties
{
	std::map<std::string, std::string> v;
	mutable std::recursive_mutex mu;   // the console and the exp event thread both use it
public:
	std::string path;

	bool load(const std::string &p)
	{
		path = p;
		bool existed = file_exists(p);
		std::string data;
		if (existed) read_file(p, data);
		for (const std::string &raw : split(data, '\n')) {
			std::string l = trim(raw);
			if (l.empty() || l[0] == '#' || l[0] == '!') continue;
			size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			v[trim(l.substr(0, eq))] = trim(l.substr(eq + 1));
		}
		bool missing = false;
		for (const PropDef &d : PROP_DEFS) {
			if (!v.count(d.key)) { v[d.key] = d.def; missing = true; }
			// a description changed in a new pwserver: rewrite (values are kept)
			if (data.find(std::string("# ") + d.comment + "\r\n") == std::string::npos) missing = true;
		}
		if (!existed || missing) save();
		return existed;
	}

	void set(const std::string &k, const std::string &value)
	{
		std::lock_guard<std::recursive_mutex> l(mu);
		v[k] = value;
	}

	void save()
	{
		std::lock_guard<std::recursive_mutex> l(mu);
		std::ostringstream o;
		o << "# Configuracao do servidor - edite e reinicie o pwserver\r\n";
		o << "# Gerado em " << now_str("%Y-%m-%d %H:%M:%S") << "\r\n";
		std::set<std::string> known;
		for (const PropDef &d : PROP_DEFS) {
			o << "\r\n# " << d.comment << "\r\n" << d.key << "=" << v[d.key] << "\r\n";
			known.insert(d.key);
		}
		for (auto &kv : v)
			if (!known.count(kv.first)) o << kv.first << "=" << kv.second << "\r\n";
		write_file(path, o.str());
	}

	std::string get(const std::string &k) const
	{
		std::lock_guard<std::recursive_mutex> l(mu);
		auto it = v.find(k);
		return it == v.end() ? std::string() : it->second;
	}
	int geti(const std::string &k) const { return atoi(get(k).c_str()); }
	bool getb(const std::string &k) const
	{
		std::string s = lower(get(k));
		return s == "true" || s == "1" || s == "yes" || s == "sim";
	}
};

static Properties g_props;

// ===================================================================== conf (ini) patching

// Sets "key = value" inside [section], keeping the file's own layout/encoding.
// Adds the key (or the section) when missing.
static void conf_set(std::string &text, const std::string &section, const std::string &key, const std::string &value)
{
	std::vector<std::string> lines = split(text, '\n');
	std::string cur;
	int sec_start = -1, sec_end = -1;
	for (size_t i = 0; i < lines.size(); ++i) {
		std::string l = trim(lines[i]);
		if (!l.empty() && l[0] == '[') {
			size_t e = l.find(']');
			std::string name = e == std::string::npos ? l.substr(1) : l.substr(1, e - 1);
			if (sec_start >= 0 && sec_end < 0) sec_end = (int)i;
			cur = name;
			if (name == section && sec_start < 0) sec_start = (int)i;
			continue;
		}
		if (cur != section || l.empty() || l[0] == ';' || l[0] == '#') continue;
		size_t eq = l.find('=');
		if (eq == std::string::npos) continue;
		if (trim(l.substr(0, eq)) != key) continue;
		// keep everything up to and including '=' plus the whitespace after it
		std::string &raw = lines[i];
		size_t req = raw.find('=');
		size_t vs = raw.find_first_not_of(" \t", req + 1);
		std::string cr = (!raw.empty() && raw.back() == '\r') ? "\r" : "";
		raw = raw.substr(0, vs == std::string::npos ? req + 1 : vs) + value + cr;
		text.clear();
		for (size_t j = 0; j < lines.size(); ++j) { text += lines[j]; if (j + 1 < lines.size()) text += '\n'; }
		return;
	}
	if (sec_start < 0) {
		if (!text.empty() && text.back() != '\n') text += "\n";
		text += "\n[" + section + "]\n" + key + "\t\t=\t" + value + "\n";
		return;
	}
	if (sec_end < 0) sec_end = (int)lines.size();
	// insert before trailing blank lines of the section
	int at = sec_end;
	while (at - 1 > sec_start && trim(lines[at - 1]).empty()) --at;
	lines.insert(lines.begin() + at, key + "\t\t=\t" + value);
	text.clear();
	for (size_t j = 0; j < lines.size(); ++j) { text += lines[j]; if (j + 1 < lines.size()) text += '\n'; }
}

static std::string conf_get(const std::string &text, const std::string &section, const std::string &key)
{
	std::string cur;
	for (const std::string &raw : split(text, '\n')) {
		std::string l = trim(raw);
		if (!l.empty() && l[0] == '[') {
			size_t e = l.find(']');
			cur = e == std::string::npos ? l.substr(1) : l.substr(1, e - 1);
			continue;
		}
		if (cur != section || l.empty() || l[0] == ';' || l[0] == '#') continue;
		size_t eq = l.find('=');
		if (eq != std::string::npos && trim(l.substr(0, eq)) == key) return trim(l.substr(eq + 1));
	}
	return std::string();
}

static std::vector<std::string> conf_sections(const std::string &text)
{
	std::vector<std::string> out;
	for (const std::string &raw : split(text, '\n')) {
		std::string l = trim(raw);
		if (l.empty() || l[0] != '[') continue;
		size_t e = l.find(']');
		out.push_back(e == std::string::npos ? l.substr(1) : l.substr(1, e - 1));
	}
	return out;
}

// Linux configs let clients "connect" to 0.0.0.0 (= this machine); Winsock
// refuses that, so every *Client section aimed at 0.0.0.0 gets 127.0.0.1
static void conf_fix_client_addresses(std::string &c)
{
	for (const std::string &s : conf_sections(c))
		if (s.find("Client") != std::string::npos && conf_get(c, s, "address") == "0.0.0.0")
			conf_set(c, s, "address", "127.0.0.1");
}

static bool is_number(const std::string &s)
{
	return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos;
}

// ===================================================================== accounts

struct Account
{
	int userid = 0;
	std::string name;
	std::string passkey;   // raw MD5(name + password), what the client derives too
	bool gm = false;
	long long created = 0;
	long long last_login = 0;
	std::string last_ip;
};

// Accounts live in an SQLite database (accounts.db) that other programs (a
// registration site, an admin panel) may read and write while the server
// runs: every call goes to the database, nothing is cached.
//
// Schema (PRAGMA user_version = 1):
//   accounts(userid INTEGER PRIMARY KEY, name TEXT UNIQUE, passkey TEXT
//            = hex md5(name + password), gm INTEGER 0/1, created INTEGER
//            unix time, last_login INTEGER, last_ip TEXT)
//   meta(key TEXT PRIMARY KEY, value TEXT)      next_userid
//   free_userids(userid INTEGER PRIMARY KEY, reusable INTEGER 0/1)
// New user ids: the smallest reusable free id, else next_userid (then += 16:
// PW user ids are multiples of 16). An id freed while the server runs stays
// reusable = 0 until the next start (gdeliveryd still caches it).
class Accounts
{
	std::mutex m;
	sqlite3 *db = nullptr;
	std::string path;

	struct Stmt
	{
		sqlite3_stmt *st = nullptr;
		Stmt(sqlite3 *db, const char *sql)
		{
			if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
				ERR("sqlite: %s (%s)", sqlite3_errmsg(db), sql);
		}
		~Stmt() { sqlite3_finalize(st); }
		Stmt &bind(int i, int v) { sqlite3_bind_int(st, i, v); return *this; }
		Stmt &bind(int i, long long v) { sqlite3_bind_int64(st, i, v); return *this; }
		Stmt &bind(int i, const std::string &v) { sqlite3_bind_text(st, i, v.c_str(), (int)v.size(), SQLITE_TRANSIENT); return *this; }
		bool step() { return st && sqlite3_step(st) == SQLITE_ROW; }   // true while there is a row
		bool exec() { int rc = st ? sqlite3_step(st) : SQLITE_ERROR; return rc == SQLITE_DONE || rc == SQLITE_ROW; }
		int i(int c) { return sqlite3_column_int(st, c); }
		long long ll(int c) { return sqlite3_column_int64(st, c); }
		std::string s(int c)
		{
			const unsigned char *t = sqlite3_column_text(st, c);
			return t ? std::string((const char *)t, sqlite3_column_bytes(st, c)) : std::string();
		}
	};

	bool exec(const char *sql)
	{
		char *e = nullptr;
		if (sqlite3_exec(db, sql, NULL, NULL, &e) == SQLITE_OK) return true;
		ERR("sqlite: %s", e ? e : "?");
		sqlite3_free(e);
		return false;
	}

	// copy the WAL into accounts.db after each change, so the .db file alone
	// is complete (a copy or a backup of just accounts.db loses nothing)
	void flush() { if (db) sqlite3_wal_checkpoint_v2(db, NULL, SQLITE_CHECKPOINT_PASSIVE, NULL, NULL); }

	static const char *COLS() { return "userid, name, passkey, gm, created, last_login, last_ip"; }
	static Account row(Stmt &q)
	{
		Account a;
		a.userid = q.i(0);
		a.name = q.s(1);
		unhex(q.s(2), a.passkey);
		a.gm = q.i(3) != 0;
		a.created = q.ll(4);
		a.last_login = q.ll(5);
		a.last_ip = q.s(6);
		return a;
	}

	int meta_int(const char *key, int def)
	{
		Stmt q(db, "SELECT value FROM meta WHERE key = ?");
		q.bind(1, std::string(key));
		return q.step() ? atoi(q.s(0).c_str()) : def;
	}
	void set_meta(const char *key, long long v)
	{
		Stmt(db, "INSERT INTO meta(key, value) VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value")
			.bind(1, std::string(key)).bind(2, std::to_string(v)).exec();
	}

	// the old accounts.txt (pwserver before the SQLite migration)
	void import_txt(const std::string &txt)
	{
		std::string data;
		if (!read_file(txt, data)) return;
		int next_id = 1024, n = 0;
		exec("BEGIN");
		for (const std::string &raw : split(data, '\n')) {
			std::string line = trim(raw);
			if (line.compare(0, 14, "# next_userid ") == 0) next_id = std::max(next_id, atoi(line.c_str() + 14));
			if (line.compare(0, 15, "# free_userids ") == 0)
				for (const std::string &f : split_ws(line.substr(15)))
					if (atoi(f.c_str()) > 0) Stmt(db, "INSERT OR IGNORE INTO free_userids(userid, reusable) VALUES(?, 1)").bind(1, atoi(f.c_str())).exec();
			if (line.empty() || line[0] == '#') continue;
			std::vector<std::string> f = split_ws(line);
			std::string key;
			if (f.size() < 3 || !unhex(f[2], key) || key.size() != 16) { WARN("accounts.txt: linha invalida ignorada: %s", line.c_str()); continue; }
			int userid = atoi(f[0].c_str());
			Stmt ins(db, "INSERT OR IGNORE INTO accounts(userid, name, passkey, gm, created) VALUES(?, ?, ?, ?, ?)");
			ins.bind(1, userid).bind(2, f[1]).bind(3, lower(f[2])).bind(4, f.size() > 3 && f[3] == "1" ? 1 : 0)
			   .bind(5, (long long)(f.size() > 4 ? atoll(f[4].c_str()) : 0));
			if (ins.exec()) ++n;
			next_id = std::max(next_id, (userid / 16 + 1) * 16);
		}
		set_meta("next_userid", next_id);
		exec("COMMIT");
		std::string done = txt + ".migrado";
		MoveFileExW(widen(txt).c_str(), widen(done).c_str(), MOVEFILE_REPLACE_EXISTING);
		INFO("%d conta(s) importada(s) de accounts.txt para %s (o arquivo antigo ficou como accounts.txt.migrado)", n, path.c_str());
	}

public:
	bool load(const std::string &dbpath, const std::string &old_txt)
	{
		std::lock_guard<std::mutex> l(m);
		path = dbpath;
		bool fresh = !file_exists(dbpath);
		if (sqlite3_open_v2(dbpath.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, NULL) != SQLITE_OK) {
			ERR("nao foi possivel abrir %s: %s", dbpath.c_str(), db ? sqlite3_errmsg(db) : "?");
			return false;
		}
		sqlite3_busy_timeout(db, 5000);          // a site writing at the same moment: wait instead of failing
		exec("PRAGMA journal_mode = WAL");       // readers do not block the server and vice versa
		exec("PRAGMA synchronous = NORMAL");
		exec("CREATE TABLE IF NOT EXISTS accounts("
		     " userid     INTEGER PRIMARY KEY,"
		     " name       TEXT NOT NULL UNIQUE,"
		     " passkey    TEXT NOT NULL,"            // hex md5(name + password)
		     " gm         INTEGER NOT NULL DEFAULT 0,"
		     " created    INTEGER NOT NULL DEFAULT (strftime('%s','now')),"
		     " last_login INTEGER,"
		     " last_ip    TEXT)");
		exec("CREATE TABLE IF NOT EXISTS meta(key TEXT PRIMARY KEY, value TEXT)");
		exec("CREATE TABLE IF NOT EXISTS free_userids(userid INTEGER PRIMARY KEY, reusable INTEGER NOT NULL DEFAULT 1)");
		exec("PRAGMA user_version = 1");
		if (fresh) import_txt(old_txt);
		// a new start: ids freed in the last session are safe to reuse now
		exec("UPDATE free_userids SET reusable = 1 WHERE reusable = 0");
		return true;
	}

	static bool valid_name(const std::string &n)
	{
		if (n.size() < 3 || n.size() > 32) return false;
		for (char c : n) if (!isalnum((unsigned char)c) && c != '_' && c != '-' && c != '.') return false;
		return true;
	}

	bool create(const std::string &name, const std::string &pass, bool gm, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = "banco de contas indisponivel"; return false; }
		if (!valid_name(name)) { err = "nome invalido (3-32 caracteres: letras, numeros, _ - .)"; return false; }
		if (pass.size() < 3) { err = "senha muito curta"; return false; }
		{
			Stmt q(db, "SELECT name FROM accounts WHERE name = ? COLLATE NOCASE");
			q.bind(1, name);
			if (q.step()) { err = q.s(0) == name ? "a conta ja existe" : "ja existe a conta '" + q.s(0) + "' (so muda maiuscula/minuscula)"; return false; }
		}
		exec("BEGIN IMMEDIATE");
		int userid = 0;
		{
			Stmt q(db, "SELECT userid FROM free_userids WHERE reusable = 1 AND userid NOT IN (SELECT userid FROM accounts) ORDER BY userid LIMIT 1");
			if (q.step()) userid = q.i(0);
		}
		if (userid) Stmt(db, "DELETE FROM free_userids WHERE userid = ?").bind(1, userid).exec();
		else {
			int next_id = meta_int("next_userid", 1024);
			Stmt q(db, "SELECT MAX(userid) FROM accounts");
			if (q.step()) next_id = std::max(next_id, (q.i(0) / 16 + 1) * 16);
			userid = next_id;
			set_meta("next_userid", next_id + 16);
		}
		std::string key = md5_raw(name + pass);
		Stmt ins(db, "INSERT INTO accounts(userid, name, passkey, gm, created) VALUES(?, ?, ?, ?, ?)");
		ins.bind(1, userid).bind(2, name).bind(3, hex((const unsigned char *)key.data(), key.size()))
		   .bind(4, gm ? 1 : 0).bind(5, (long long)time(NULL));
		if (!ins.exec()) { err = std::string("erro no banco: ") + sqlite3_errmsg(db); exec("ROLLBACK"); return false; }
		exec("COMMIT");
		flush();
		return true;
	}

	bool set_password(const std::string &name, const std::string &pass, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = "banco de contas indisponivel"; return false; }
		if (pass.size() < 3) { err = "senha muito curta"; return false; }
		std::string key = md5_raw(name + pass);
		Stmt(db, "UPDATE accounts SET passkey = ? WHERE name = ?")
			.bind(1, hex((const unsigned char *)key.data(), key.size())).bind(2, name).exec();
		if (sqlite3_changes(db) == 0) { err = "conta nao encontrada"; return false; }
		flush();
		return true;
	}

	bool set_gm(const std::string &name, bool gm, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = "banco de contas indisponivel"; return false; }
		Stmt(db, "UPDATE accounts SET gm = ? WHERE name = ?").bind(1, gm ? 1 : 0).bind(2, name).exec();
		if (sqlite3_changes(db) == 0) { err = "conta nao encontrada"; return false; }
		flush();
		return true;
	}

	// the deleted account's data is gone from the game databases: its id may be
	// reused, after the next server start
	void free_id(int userid)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return;
		Stmt(db, "INSERT INTO free_userids(userid, reusable) VALUES(?, 0) ON CONFLICT(userid) DO UPDATE SET reusable = 0")
			.bind(1, userid).exec();
		flush();
	}

	bool remove(const std::string &name, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = "banco de contas indisponivel"; return false; }
		Stmt(db, "DELETE FROM accounts WHERE name = ?").bind(1, name).exec();
		if (sqlite3_changes(db) == 0) { err = "conta nao encontrada"; return false; }
		flush();
		return true;
	}

	void record_login(int userid, const std::string &ip)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return;
		Stmt(db, "UPDATE accounts SET last_login = ?, last_ip = ? WHERE userid = ?")
			.bind(1, (long long)time(NULL)).bind(2, ip).bind(3, userid).exec();
		flush();
	}

	bool find(const std::string &name, Account &out)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return false;
		Stmt q(db, (std::string("SELECT ") + COLS() + " FROM accounts WHERE name = ?").c_str());
		q.bind(1, name);
		if (!q.step()) return false;
		out = row(q);
		return true;
	}

	bool find_id(int userid, Account &out)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return false;
		Stmt q(db, (std::string("SELECT ") + COLS() + " FROM accounts WHERE userid = ?").c_str());
		q.bind(1, userid);
		if (!q.step()) return false;
		out = row(q);
		return true;
	}

	std::vector<Account> all()
	{
		std::lock_guard<std::mutex> l(m);
		std::vector<Account> v;
		if (!db) return v;
		Stmt q(db, (std::string("SELECT ") + COLS() + " FROM accounts ORDER BY userid").c_str());
		while (q.step()) v.push_back(row(q));
		return v;
	}

	// consistent copy while the server runs (VACUUM INTO)
	bool backup(const std::string &to, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = "banco de contas indisponivel"; return false; }
		Stmt q(db, "VACUUM INTO ?");
		q.bind(1, to);
		if (!q.exec()) { err = sqlite3_errmsg(db); return false; }
		return true;
	}

	const std::string &file() const { return path; }

	// on shutdown: closing the last connection checkpoints and removes the
	// -wal/-shm files
	void close()
	{
		std::lock_guard<std::mutex> l(m);
		if (db) sqlite3_close_v2(db);
		db = nullptr;
	}
};

static Accounts g_accounts;

// ===================================================================== GNET wire format

// Protocol frame : CompactUINT type, CompactUINT size, payload
// Rpc payload    : uint32 xid (bit31 = request) followed by argument/result
// Integers are big endian; Octets/vectors are CompactUINT count + data.
class OStream
{
public:
	std::string b;
	OStream &u8(uint8_t v) { b += (char)v; return *this; }
	OStream &u16(uint16_t v) { u8(v >> 8); return u8(v & 0xff); }
	OStream &u32(uint32_t v) { u16(v >> 16); return u16(v & 0xffff); }
	OStream &i32(int32_t v) { return u32((uint32_t)v); }
	OStream &compact(uint32_t x)
	{
		if (x < 0x80) return u8((uint8_t)x);
		if (x < 0x4000) return u16((uint16_t)(x | 0x8000));
		if (x < 0x20000000) return u32(x | 0xc0000000);
		u8(0xe0);
		return u32(x);
	}
	OStream &octets(const std::string &s) { compact((uint32_t)s.size()); b += s; return *this; }
};

class IStream
{
	const std::string &b;
	size_t off = 0;
public:
	bool ok = true;
	explicit IStream(const std::string &s) : b(s) { }
	bool need(size_t n) { if (off + n > b.size()) ok = false; return ok; }
	uint8_t u8() { if (!need(1)) return 0; return (uint8_t)b[off++]; }
	uint16_t u16() { uint16_t h = u8(); return (uint16_t)((h << 8) | u8()); }
	uint32_t u32() { uint32_t h = u16(); return (h << 16) | u16(); }
	int32_t i32() { return (int32_t)u32(); }
	uint32_t compact()
	{
		if (!need(1)) return 0;
		uint8_t c = (uint8_t)b[off];
		switch (c & 0xe0) {
		case 0xe0: off++; return u32();
		case 0xc0: return u32() & ~0xc0000000u;
		case 0xa0:
		case 0x80: return u16() & ~0x8000u;
		default: off++; return c;
		}
	}
	std::string octets()
	{
		uint32_t n = compact();
		if (!need(n)) return std::string();
		std::string s = b.substr(off, n);
		off += n;
		return s;
	}
};

// try to cut one frame out of buf; returns false when incomplete
static bool take_frame(std::string &buf, uint32_t &type, std::string &payload, bool &bad)
{
	bad = false;
	IStream is(buf);
	type = is.compact();
	uint32_t size = is.compact();
	if (!is.ok) return false;
	size_t head = 0;
	{
		// recompute header length
		OStream h;
		h.compact(type).compact(size);
		head = h.b.size();
	}
	if (size > 16 * 1024 * 1024) { bad = true; return false; }
	if (buf.size() < head + size) return false;
	payload = buf.substr(head, size);
	buf.erase(0, head + size);
	return true;
}

static std::string frame(uint32_t type, const std::string &payload)
{
	OStream o;
	o.compact(type).octets(payload);
	return o.b;
}

// one RPC to a local service (gamedbd 29400, uniquenamed 29401, gfactiond
// 29500), the way gdeliveryd calls them; result = payload after the xid
static bool gnet_rpc(int port, uint32_t type, const std::string &arg, std::string &result, int timeout_ms = 10000,
                     const std::string &preamble = std::string())   // frames sent before the call
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (s == INVALID_SOCKET) return false;
	DWORD tmo = (DWORD)timeout_ms;
	setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tmo, sizeof(tmo));
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons((u_short)port);
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bool ok = false;
	if (connect(s, (sockaddr *)&a, sizeof(a)) == 0) {
		OStream body;
		body.u32(0x80000001u);
		body.b += arg;
		std::string req = preamble + frame(type, body.b), buf;
		::send(s, req.data(), (int)req.size(), 0);
		char tmp[8192];
		uint32_t t;
		std::string payload;
		bool bad = false;
		for (;;) {
			int n = recv(s, tmp, sizeof(tmp), 0);
			if (n <= 0) break;
			buf.append(tmp, (size_t)n);
			bool done = false;
			while (take_frame(buf, t, payload, bad)) {
				if (t != type) continue;   // gdeliveryd greets every new connection with announces
				if (payload.size() >= 4) {
					result = payload.substr(4);
					ok = true;
				}
				done = true;
				break;
			}
			if (done || bad) break;
		}
	}
	closesocket(s);
	return ok;
}

static std::string utf16_to_utf8(const std::string &raw)
{
	if (raw.size() % 2) return std::string();
	return narrow(std::wstring((const wchar_t *)raw.data(), raw.size() / 2));
}

static std::string utf8_to_utf16(const std::string &s)
{
	std::wstring w = widen(s);
	return std::string((const char *)w.data(), w.size() * 2);
}

// ===================================================================== built-in auth (gauthd)

namespace proto {
	enum {
		STATUSANNOUNCE = 6, KICKOUTUSER = 10, RPC_USERLOGIN = 15, RPC_USERLOGOUT = 33, KEEPALIVE = 90,
		RPC_GQUERYPASSWD = 502, ACCOUNTINGREQUEST = 503, QUERYUSERPRIVILEGE = 506, QUERYUSERPRIVILEGE_RE = 507,
		QUERYUSERFORBID = 508, QUERYUSERFORBID_RE = 509, ANNOUNCEZONEID3 = 527, RPC_MATRIXPASSWD = 550,
		AUTHDVERSION = 8010, RPC_MATRIXPASSWD2 = 8066, RPC_USERLOGIN2 = 8067,
		SYSSENDMAIL = 4214, SYSSENDMAIL_RE = 4215,
		ADDCASH = 515, ADDCASH_RE = 516,
	};
	enum { ERR_SUCCESS = 0, ERR_INVALID_ACCOUNT = 2, ERR_INVALID_PASSWORD = 3, ERR_LOGINFAIL = 31 };
}

// GM privileges granted to accounts marked gm (glinkd/privilege.hxx)
static std::string gm_privileges()
{
	std::string p;
	for (int i = 0; i <= 11; ++i) p += (char)i;
	for (int i = 100; i <= 105; ++i) p += (char)i;
	for (int i = 200; i <= 214; ++i) p += (char)i;
	return p;
}

class AuthServer
{
	SOCKET listener = INVALID_SOCKET;
	std::thread accept_thread;
	std::atomic<bool> running{false};

	std::mutex m;
	SOCKET delivery = INVALID_SOCKET;
	struct Online {
		std::string name; std::string ip; time_t since;
		int roleid = 0; std::string role; int line = 0;   // character in the world (from world2.formatlog)
	};
	std::map<int, Online> online;                // userid -> session
	std::map<std::string, std::string> hwids;    // account -> last hwid
	std::map<uint32_t, int> unknown_seen;
	std::map<uint32_t, int> mail_results;        // SysSendMail tid -> retcode
	std::map<long long, int> cash_results;   // (userid << 32 | sn) -> AddCash_Re retcode
	std::condition_variable mail_cv;
	uint32_t next_tid = 0x40000000u;             // >= 0x40000000: gdeliveryd answers the auth
	int delivery_generation = 0;                 // bumps on every gdeliveryd (re)connection

	void send_raw(SOCKET s, const std::string &data)
	{
		std::lock_guard<std::mutex> l(m);
		const char *p = data.data();
		size_t left = data.size();
		while (left) {
			int n = ::send(s, p, (int)left, 0);
			if (n <= 0) return;
			p += n;
			left -= (size_t)n;
		}
	}

	void reply_rpc(SOCKET s, uint32_t type, uint32_t xid, const OStream &res)
	{
		OStream o;
		o.u32(xid & 0x7fffffffu);
		o.b += res.b;
		send_raw(s, frame(type, o.b));
	}

	static std::string ip_str(int ip)
	{
		in_addr a;
		a.s_addr = (u_long)ip;
		return inet_ntoa(a);
	}

	void on_matrixpasswd(SOCKET s, uint32_t type, uint32_t xid, IStream &is)
	{
		std::string account = is.octets();
		std::string challenge = is.octets();
		int loginip = is.i32();
		std::string hwid = is.octets();
		Account a;
		int retcode = proto::ERR_SUCCESS;
		std::string response;
		if (!g_accounts.find(account, a)) {
			retcode = proto::ERR_INVALID_ACCOUNT;
			logf("auth", C_MAGENTA, "login recusado: conta '%s' nao existe (%s)", account.c_str(), ip_str(loginip).c_str());
		} else {
			// The client answers HMAC_MD5(key = MD5(name+password), challenge).
			// gdeliveryd computes that HMAC itself (CalcResponse in
			// gdeliveryd/matrixpasswd.hrp) and caches the key, so the auth
			// returns the stored key, not the HMAC.
			response = a.passkey;
			std::lock_guard<std::mutex> l(m);
			hwids[account] = hwid;
		}
		OStream res;
		res.i32(retcode).i32(a.userid).i32(0 /* algorithm */).octets(response).octets("");
		if (type == proto::RPC_MATRIXPASSWD2) {
			// seed, pin, rtime, au_curtime, forbid[], last_used_elec_number
			res.octets("").octets("").i32(0).i32((int32_t)time(NULL)).compact(0).octets("");
		}
		reply_rpc(s, type, xid, res);
		if (g_log.debug)
			logf("auth", C_MAGENTA, "matrixpasswd %s challenge=%s hwid=%s -> retcode %d userid %d response=%s", account.c_str(),
			     hex((const unsigned char *)challenge.data(), challenge.size()).c_str(),
			     hex((const unsigned char *)hwid.data(), hwid.size()).c_str(), retcode, a.userid,
			     hex((const unsigned char *)response.data(), response.size()).c_str());
	}

	void on_userlogin(SOCKET s, uint32_t type, uint32_t xid, IStream &is)
	{
		int userid = is.i32();
		uint32_t localsid = is.u32(); (void)localsid;
		is.u8();                 // blkickuser
		is.i32();                // freecreatime
		if (type == proto::RPC_USERLOGIN2) { is.i32(); is.i32(); is.i32(); }   // used_elec_number, reserved1, reserved2
		int loginip = is.i32();
		std::string account = is.octets();
		Account a;
		bool known = g_accounts.find_id(userid, a);
		std::string hwid;
		{
			std::lock_guard<std::mutex> l(m);
			hwid = hwids[account];
		}
		char retcode = known ? proto::ERR_SUCCESS : proto::ERR_LOGINFAIL;
		OStream res;
		res.u8((uint8_t)retcode).i32(0 /* remain_playtime */).i32(0 /* func */).i32(0 /* funcparm */)
		   .u8(a.gm ? 1 : 0).i32(0 /* free_time_left */).i32(0 /* free_time_end */)
		   .i32((int32_t)a.created).i32(0 /* adduppoint */).i32(0 /* soldpoint */);
		if (type == proto::RPC_USERLOGIN2) {
			// auth[], gender, remain_coupon, today_exchange_coupon, today_remain_coupon, nickname
			res.octets(a.gm ? gm_privileges() : std::string()).u8(0).i32(0).i32(0).i32(0).octets("");
		} else {
			res.octets(hwid);
		}
		reply_rpc(s, type, xid, res);
		if (known) {
			{
				std::lock_guard<std::mutex> l(m);
				Online o;
				o.name = a.name;
				o.ip = ip_str(loginip);
				o.since = time(NULL);
				online[userid] = o;
			}
			g_accounts.record_login(userid, ip_str(loginip));
			logf("auth", C_MAGENTA, "%s entrou (userid %d, %s)%s", a.name.c_str(), userid, ip_str(loginip).c_str(), a.gm ? " [GM]" : "");
		}
	}

	void on_userlogout(SOCKET s, uint32_t type, uint32_t xid, IStream &is)
	{
		int userid = is.i32();
		OStream res;
		res.u8(proto::ERR_SUCCESS);
		reply_rpc(s, type, xid, res);
		std::string name;
		{
			std::lock_guard<std::mutex> l(m);
			auto it = online.find(userid);
			if (it != online.end()) { name = it->second.name; online.erase(it); }
		}
		if (!name.empty()) logf("auth", C_MAGENTA, "%s saiu", name.c_str());
	}

	void handle(SOCKET s, uint32_t type, const std::string &payload)
	{
		if (g_log.debug)
			logf("auth", C_GRAY, "<- tipo %u (%u bytes) %s", type, (unsigned)payload.size(),
			     hex((const unsigned char *)payload.data(), std::min<size_t>(payload.size(), 48)).c_str());
		IStream is(payload);
		bool is_rpc = type == proto::RPC_MATRIXPASSWD || type == proto::RPC_MATRIXPASSWD2 || type == proto::RPC_USERLOGIN ||
		              type == proto::RPC_USERLOGIN2 || type == proto::RPC_USERLOGOUT || type == proto::RPC_GQUERYPASSWD;
		uint32_t xid = 0;
		if (is_rpc) {
			xid = is.u32();
			if (!(xid & 0x80000000u)) return;   // a response: we never call delivery
		}
		switch (type) {
		case proto::ANNOUNCEZONEID3: {
			int zoneid = is.i32(), aid = is.i32();
			logf("auth", C_MAGENTA, "gdeliveryd conectado (zona %d, aid %d)", zoneid, aid);
			break;
		}
		case proto::RPC_MATRIXPASSWD:
		case proto::RPC_MATRIXPASSWD2: on_matrixpasswd(s, type, xid, is); break;
		case proto::RPC_USERLOGIN:
		case proto::RPC_USERLOGIN2: on_userlogin(s, type, xid, is); break;
		case proto::RPC_USERLOGOUT: on_userlogout(s, type, xid, is); break;
		case proto::QUERYUSERPRIVILEGE: {
			int userid = is.i32();
			Account a;
			std::string privs;
			if (g_accounts.find_id(userid, a) && a.gm) privs = gm_privileges();
			OStream o;
			o.i32(userid).octets(privs);
			send_raw(s, frame(proto::QUERYUSERPRIVILEGE_RE, o.b));
			break;
		}
		case proto::QUERYUSERFORBID: {
			int userid = is.i32();
			OStream o;
			o.i32(userid).i32(0).compact(0);
			send_raw(s, frame(proto::QUERYUSERFORBID_RE, o.b));
			break;
		}
		case proto::ADDCASH_RE: {
			int retcode = is.i32();
			int uid = is.i32();
			is.i32();   // zoneid
			int sn = is.i32();
			{
				std::lock_guard<std::mutex> l(m);
				cash_results[((long long)uid << 32) | (uint32_t)sn] = retcode;
			}
			mail_cv.notify_all();
			break;
		}
		case proto::SYSSENDMAIL_RE: {
			int retcode = is.u16();
			uint32_t tid = is.u32();
			{
				std::lock_guard<std::mutex> l(m);
				mail_results[tid] = retcode;
			}
			mail_cv.notify_all();
			break;
		}
		case proto::STATUSANNOUNCE:
		case proto::ACCOUNTINGREQUEST:
		case proto::KEEPALIVE:
			break;
		default: {
			bool first;
			{
				std::lock_guard<std::mutex> l(m);
				first = unknown_seen[type]++ == 0;
			}
			if (first || g_log.debug)
				logf("auth", C_GRAY, "mensagem %u (%u bytes) ignorada", type, (unsigned)payload.size());
		}
		}
	}

	void serve(SOCKET s)
	{
		{
			std::lock_guard<std::mutex> l(m);
			delivery = s;
			++delivery_generation;
		}
		std::string buf;
		char tmp[65536];
		while (running) {
			int n = recv(s, tmp, sizeof(tmp), 0);
			if (n <= 0) break;
			buf.append(tmp, (size_t)n);
			uint32_t type;
			std::string payload;
			bool bad;
			while (take_frame(buf, type, payload, bad)) handle(s, type, payload);
			if (bad) { WARN("auth: frame invalido, desconectando"); break; }
		}
		{
			std::lock_guard<std::mutex> l(m);
			if (delivery == s) delivery = INVALID_SOCKET;
			online.clear();
		}
		closesocket(s);
		if (running) logf("auth", C_MAGENTA, "gdeliveryd desconectou");
	}

public:
	bool start(int port)
	{
		listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		BOOL excl = TRUE;
		setsockopt(listener, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&excl, sizeof(excl));
		sockaddr_in a = {};
		a.sin_family = AF_INET;
		a.sin_port = htons((u_short)port);
		a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		if (bind(listener, (sockaddr *)&a, sizeof(a)) != 0 || listen(listener, 8) != 0) {
			ERR("auth: nao foi possivel escutar em 127.0.0.1:%d (porta em uso?)", port);
			closesocket(listener);
			listener = INVALID_SOCKET;
			return false;
		}
		running = true;
		accept_thread = std::thread([this] {
			while (running) {
				SOCKET c = accept(listener, NULL, NULL);
				if (c == INVALID_SOCKET) break;
				std::thread(&AuthServer::serve, this, c).detach();
			}
		});
		logf("auth", C_MAGENTA, "auth embutido escutando em 127.0.0.1:%d", port);
		return true;
	}

	void stop()
	{
		if (!running) return;
		running = false;
		closesocket(listener);
		{
			std::lock_guard<std::mutex> l(m);
			if (delivery != INVALID_SOCKET) shutdown(delivery, SD_BOTH);
		}
		if (accept_thread.joinable()) accept_thread.join();
	}

	bool kick(const std::string &name)
	{
		std::lock_guard<std::mutex> l(m);
		if (delivery == INVALID_SOCKET) return false;
		for (auto &kv : online) {
			if (kv.second.name != name) continue;
			OStream o;
			o.i32(kv.first).u32(0).u8(0);
			std::string f = frame(proto::KICKOUTUSER, o.b);
			::send(delivery, f.data(), (int)f.size(), 0);
			return true;
		}
		return false;
	}

	struct OnlineInfo { int userid; std::string account, ip, role; int roleid, line; time_t since; };
	std::vector<OnlineInfo> list_online()
	{
		std::lock_guard<std::mutex> l(m);
		std::vector<OnlineInfo> v;
		for (auto &kv : online)
			v.push_back({ kv.first, kv.second.name, kv.second.ip, kv.second.role, kv.second.roleid, kv.second.line, kv.second.since });
		return v;
	}

	// ---- events from world2.formatlog (glinkd): which character each account plays

	void role_login(int userid, int roleid, int line)
	{
		std::string account;
		{
			std::lock_guard<std::mutex> l(m);
			auto it = online.find(userid);
			if (it == online.end()) return;
			it->second.roleid = roleid;
			it->second.line = line;
			it->second.role.clear();
			account = it->second.name;
		}
		// the name lives in gamedbd; ask it off the log thread
		std::thread([this, userid, roleid, account] {
			std::string name = query_role_name(roleid);
			{
				std::lock_guard<std::mutex> l(m);
				auto it = online.find(userid);
				if (it != online.end() && it->second.roleid == roleid) it->second.role = name;
			}
			logf("auth", C_MAGENTA, "%s entrou no mundo com %s (roleid %d)", account.c_str(),
			     name.empty() ? "?" : name.c_str(), roleid);
		}).detach();
	}

	void role_logout(int userid, int roleid)
	{
		std::lock_guard<std::mutex> l(m);
		auto it = online.find(userid);
		if (it != online.end() && it->second.roleid == roleid) {
			it->second.roleid = 0;
			it->second.role.clear();
			it->second.line = 0;
		}
	}

	// glinkd closed the account's connection: gdeliveryd does not always send
	// UserLogout to the auth (locked_logout), so this is the reliable signal
	void account_logout(int userid)
	{
		std::string name;
		{
			std::lock_guard<std::mutex> l(m);
			auto it = online.find(userid);
			if (it != online.end()) { name = it->second.name; online.erase(it); }
		}
		if (!name.empty()) logf("auth", C_MAGENTA, "%s saiu", name.c_str());
	}

	// RPC GetRoleBase (3013) to gamedbd, like gdeliveryd does; returns the
	// character name in UTF-8, or "" on failure
	static std::string query_role_name(int roleid)
	{
		OStream arg;
		arg.u32((uint32_t)roleid);
		std::string res;
		if (!gnet_rpc(29400, 3013, arg.b, res, 3000)) return std::string();
		IStream is(res);
		int retcode = is.i32();
		is.u8();                         // version
		is.u32();                        // id
		std::string raw = is.octets();   // UTF-16LE
		return is.ok && retcode == 0 ? utf16_to_utf8(raw) : std::string();
	}

	bool is_online(int userid)
	{
		std::lock_guard<std::mutex> l(m);
		return online.count(userid) != 0;
	}

	bool kick_id(int userid)
	{
		std::lock_guard<std::mutex> l(m);
		if (delivery == INVALID_SOCKET || !online.count(userid)) return false;
		OStream o;
		o.i32(userid).u32(0).u8(0);
		std::string f = frame(proto::KICKOUTUSER, o.b);
		::send(delivery, f.data(), (int)f.size(), 0);
		return true;
	}

	int generation()
	{
		std::lock_guard<std::mutex> l(m);
		return delivery == INVALID_SOCKET ? 0 : delivery_generation;
	}

	// system mail with one item stack, through gdeliveryd (SysSendMail, like
	// the GM web tools); the item body is filled in by the gs when the player
	// takes it. Returns the retcode (0 = delivered), -1 not connected, -2 timeout
	int send_item_mail(int roleid, const std::string &title, const std::string &text,
	                   uint32_t itemid, int count, int pile, const std::string &body = std::string(),
	                   int proctype = 0, int expire = 0, int mask = 0)
	{
		uint32_t tid;
		std::string f;
		{
			std::lock_guard<std::mutex> l(m);
			if (delivery == INVALID_SOCKET) return -1;
			tid = next_tid++;
			if (next_tid < 0x40000000u) next_tid = 0x40000000u;
		}
		OStream o;
		o.u32(tid).i32(32 /* sysid */).u8(0 /* sys_type */).i32(roleid)
		 .octets(utf8_to_utf16(title)).octets(utf8_to_utf16(text));
		// GRoleInventory: id pos count max_count data proctype expire guid1 guid2 mask
		o.u32(itemid).i32(0).i32(count).i32(pile).octets(body).i32(proctype).i32(expire).i32(0).i32(0).i32(mask);
		o.u32(0);   // attach_money
		send_raw(delivery_socket(), frame(proto::SYSSENDMAIL, o.b));
		std::unique_lock<std::mutex> l(m);
		if (!mail_cv.wait_for(l, std::chrono::seconds(10), [&] { return mail_results.count(tid) != 0; })) return -2;
		int r = mail_results[tid];
		mail_results.erase(tid);
		return r;
	}

	// shop gold (cash) for an account: the serial from gamedbd (GetAddCashSN),
	// then AddCash through gdeliveryd, which tells the gs when the player is
	// in game so the shop balance updates at once. cash is in 1/100 gold.
	// Returns the retcode (0 = ok), -1 not connected, -2 timeout, -3 no serial
	int add_cash(int userid, int cash, int zoneid)
	{
		if (!delivery_connected()) return -1;
		OStream q;
		q.i32(userid).i32(zoneid);
		std::string res;
		if (!gnet_rpc(29400, 514, q.b, res, 10000) || res.size() < 16) return -3;
		IStream r(res);
		int rc = r.i32();
		r.i32();
		r.i32();
		int sn = r.i32();
		if (rc != 0) return rc;
		OStream o;
		o.i32(userid).i32(zoneid).i32(sn).i32(cash);
		send_raw(delivery_socket(), frame(proto::ADDCASH, o.b));
		long long key = ((long long)userid << 32) | (uint32_t)sn;
		std::unique_lock<std::mutex> l(m);
		if (!mail_cv.wait_for(l, std::chrono::seconds(10), [&] { return cash_results.count(key) != 0; })) return -2;
		int ret = cash_results[key];
		cash_results.erase(key);
		return ret;
	}

	SOCKET delivery_socket()
	{
		std::lock_guard<std::mutex> l(m);
		return delivery;
	}

	bool delivery_connected()
	{
		std::lock_guard<std::mutex> l(m);
		return delivery != INVALID_SOCKET;
	}
};

static AuthServer g_auth;

// ===================================================================== services

static bool port_open(int port)
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons((u_short)port);
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bool ok = connect(s, (sockaddr *)&a, sizeof(a)) == 0;
	if (ok && port == 29100) {
		// gdeliveryd takes any connection on its link port for a glinkd and logs
		// "Disconnect from linkserver" when it closes; announce as a web tool
		// (AnnounceLinkType 372, LINK_TYPE_IWEB) so the probe is not logged
		std::string lt(1, '\0');
		std::string f = frame(372, lt);
		send(s, f.data(), (int)f.size(), 0);
		Sleep(200);   // let gdeliveryd read it before the close
	}
	closesocket(s);
	return ok;
}

static bool port_free(int port, const char *bind_addr = "0.0.0.0")
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	BOOL excl = TRUE;
	setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&excl, sizeof(excl));
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons((u_short)port);
	a.sin_addr.s_addr = inet_addr(bind_addr);
	bool ok = bind(s, (sockaddr *)&a, sizeof(a)) == 0;
	closesocket(s);
	return ok;
}

struct Service
{
	std::string name;
	std::string exe;                        // file in bin/
	std::vector<std::string> args;
	std::string workdir;                    // absolute
	int ready_port = 0;                     // 127.0.0.1 port that means "up"
	int ready_timeout = 60;                 // seconds
	std::string quit_file;                  // graceful stop: create it, wait for exit
	int quit_timeout = 0;
	int color = C_CYAN;
	bool optional = false;

	HANDLE proc = NULL;
	DWORD pid = 0;
	std::thread reader;
	bool wanted = false;                    // should be running
	std::atomic<bool> starting{false};      // start_one() is waiting for it
	std::vector<time_t> crashes;
};

class Manager
{
public:
	std::string base, bin, templates, run, gamed;
	HANDLE job = NULL;
	std::vector<std::unique_ptr<Service>> services;   // start order
	std::recursive_mutex m;
	std::atomic<bool> stopping{false};
	std::atomic<bool> quit{false};
	std::thread watchdog;
	std::thread follower;        // world2.formatlog

	std::string gsconf;          // gamed\gs.conf (instance list)
	bool gs_enabled = false;

	Service *find(const std::string &name)
	{
		std::lock_guard<std::recursive_mutex> l(m);
		for (size_t i = 0; i < services.size(); ++i)
			if (lower(services[i]->name) == lower(name)) return services[i].get();
		return nullptr;
	}

	// ---------------------------------------------------------------- maps (gs instances)

	struct MapInfo { std::string inst; int tag, index; std::string path; bool data; std::string name; };

	// gamed\maps.txt: "instance=name", editable by the admin
	std::map<std::string, std::string> map_names()
	{
		std::map<std::string, std::string> names;
		std::string text;
		if (!read_file(gamed + "\\maps.txt", text)) return names;
		if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);   // UTF-8 BOM
		for (const std::string &raw : split(text, '\n')) {
			std::string l = trim(raw);
			if (l.empty() || l[0] == '#' || l[0] == ';') continue;
			size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			std::string v = trim(l.substr(eq + 1));
			names[lower(trim(l.substr(0, eq)))] = valid_utf8(v) ? v : to_utf8_display(v);
		}
		return names;
	}

	std::string map_label(const std::string &inst)
	{
		for (const MapInfo &mi : maps())
			if (mi.inst == inst) return mi.name.empty() ? inst : inst + " (" + mi.name + ")";
		return inst;
	}

	bool instance_exists(const std::string &inst)
	{
		return !conf_get(gsconf, "World_" + inst, "tag").empty() || !conf_get(gsconf, "Instance_" + inst, "tag").empty();
	}

	std::vector<MapInfo> maps()
	{
		std::vector<MapInfo> v;
		std::map<std::string, std::string> names = map_names();
		for (const std::string &sec : conf_sections(gsconf)) {
			std::string inst;
			if (sec.compare(0, 6, "World_") == 0) inst = sec.substr(6);
			else if (sec.compare(0, 9, "Instance_") == 0) inst = sec.substr(9);
			else continue;
			std::string tag = conf_get(gsconf, sec, "tag");
			if (tag.empty()) continue;
			MapInfo mi;
			mi.inst = inst;
			mi.tag = atoi(tag.c_str());
			mi.index = atoi(conf_get(gsconf, sec, "index").c_str());
			mi.path = conf_get(gsconf, sec, "base_path");
			std::string p = mi.path;
			while (!p.empty() && (p.back() == '/' || p.back() == '\\')) p.pop_back();
			mi.data = !p.empty() && dir_exists(gamed + "\\config\\" + p);
			auto nm = names.find(lower(inst));
			if (nm != names.end()) mi.name = nm->second;
			v.push_back(mi);
		}
		return v;
	}

	static std::string gs_service_name(const std::string &inst) { return inst == "gs01" ? "gs" : "gs-" + inst; }

	// "gs", "gs01", "is61", "gs-is61", or a world tag ("161") -> instance name
	std::string resolve_instance(const std::string &arg)
	{
		std::string a = lower(arg);
		if (a == "gs") return "gs01";
		if (a.compare(0, 3, "gs-") == 0) a = a.substr(3);
		for (const MapInfo &mi : maps()) {
			if (lower(mi.inst) == a) return mi.inst;
			if (is_number(a) && mi.tag == atoi(a.c_str())) return mi.inst;
		}
		return std::string();
	}

	Service *add_gs(const std::string &inst)
	{
		std::lock_guard<std::recursive_mutex> l(m);
		if (Service *s = find(gs_service_name(inst))) return s;
		std::unique_ptr<Service> s(new Service);
		s->name = gs_service_name(inst);
		s->exe = "gs.exe";
		s->args = { inst, "gs.conf", "gmserver.conf", "gsalias.conf" };
		s->workdir = gamed;
		s->ready_port = 0;
		s->color = C_WHITE;
		services.push_back(std::move(s));
		return services.back().get();
	}

	// map name for a gs id (glinkd lineid = gs.conf index)
	std::string map_of_line(int line)
	{
		for (const MapInfo &mi : maps()) if (mi.index == line) return mi.inst;
		return std::string();
	}

	// ---------------------------------------------------------------- world2.formatlog

	// glinkd logs rolelogin/rolelogout/logout through the logservice; follow
	// the file to know which character each account is playing
	void follow_formatlog()
	{
		std::string conf, path = "./logs/world2.formatlog";
		if (read_file(run + "\\logservice\\logservice.conf", conf)) {
			std::string p = conf_get(conf, "logservice", "fd_formatlog");
			if (!p.empty()) path = p;
		}
		for (char &c : path) if (c == '/') c = '\\';
		if (!(path.size() > 1 && path[1] == ':')) path = run + "\\logservice\\" + path;
		long long pos = -1;   // -1: start at the current end (old sessions are history)
		std::string partial;
		while (!quit) {
			Sleep(500);
			HANDLE h = CreateFileW(widen(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			                       NULL, OPEN_EXISTING, 0, NULL);
			if (h == INVALID_HANDLE_VALUE) { if (pos < 0) pos = 0; continue; }
			LARGE_INTEGER size;
			GetFileSizeEx(h, &size);
			if (pos < 0 || size.QuadPart < pos) pos = pos < 0 ? size.QuadPart : 0;
			if (size.QuadPart > pos) {
				LARGE_INTEGER off;
				off.QuadPart = pos;
				SetFilePointerEx(h, off, NULL, FILE_BEGIN);
				std::string data((size_t)std::min<long long>(size.QuadPart - pos, 4 << 20), '\0');
				DWORD n = 0;
				ReadFile(h, &data[0], (DWORD)data.size(), &n, NULL);
				data.resize(n);
				pos += n;
				partial += data;
				size_t nl;
				while ((nl = partial.find('\n')) != std::string::npos) {
					formatlog_line(partial.substr(0, nl));
					partial.erase(0, nl + 1);
				}
			}
			CloseHandle(h);
		}
	}

	static int field(const std::string &line, const char *key)
	{
		std::string k = std::string(":") + key + "=";
		size_t p = line.find(k);
		return p == std::string::npos ? 0 : atoi(line.c_str() + p + k.size());
	}

	void formatlog_line(const std::string &line)
	{
		size_t p = line.find("formatlog:");
		if (p == std::string::npos) return;
		std::string rest = line.substr(p + 10);
		std::string kind = rest.substr(0, rest.find(':'));
		std::string args = rest.substr(kind.size());   // ":k=v:k=v..."
		if (kind == "rolelogin") g_auth.role_login(field(args, "userid"), field(args, "roleid"), field(args, "lineid"));
		else if (kind == "rolelogout") g_auth.role_logout(field(args, "userid"), field(args, "roleid"));
		else if (kind == "logout") g_auth.account_logout(field(args, "userid"));
	}

	// ---------------------------------------------------------------- setup

	bool setup()
	{
		services.reserve(512);   // maps are added at runtime: keep pointers/iterators stable
		bin = base + "\\bin";
		templates = base + "\\templates";
		run = base + "\\run";
		gamed = g_props.get("gamed-dir");
		if (gamed.empty()) gamed = "gamed";
		if (!(gamed.size() > 1 && (gamed[1] == ':' || gamed[0] == '\\' || gamed[0] == '/'))) gamed = base + "\\" + gamed;

		if (!dir_exists(bin) || !dir_exists(templates)) {
			ERR("pastas bin\\ e templates\\ nao encontradas ao lado do pwserver.exe");
			ERR("use a pasta gerada pelo build (build-win32\\dist)");
			return false;
		}

		job = CreateJobObjectW(NULL, NULL);
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
		li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));

		auto add = [&](const std::string &name, std::vector<std::string> args, int port, int color) -> Service * {
			std::unique_ptr<Service> s(new Service);
			s->name = name;
			s->exe = name + ".exe";
			s->args = args;
			s->workdir = run + "\\" + name;
			s->ready_port = port;
			s->color = color;
			services.push_back(std::move(s));
			return services.back().get();
		};

		// lay out the working directories (templates are copied only once,
		// so databases and edited files survive; gamesys.conf is regenerated
		// from templates + server.properties on every start)
		for (const char *d : { "logservice", "uniquenamed", "gamedbd", "gdeliveryd", "gfactiond", "glinkd" }) {
			std::string dst = run + "\\" + d;
			bool fresh = !dir_exists(dst);
			copy_tree(templates + "\\" + d, dst, false);
			if (fresh) INFO("criado run\\%s", d);
		}

		int zone = g_props.geti("zone-id"), aid = g_props.geti("aid");
		int link_port = g_props.geti("link-port"), auth_port = g_props.geti("auth-port");

		// ---- logservice
		{
			Service *s = add("logservice", { "logservice.conf" }, 11101, C_GRAY);
			patch(s, "logservice.conf", [&](std::string &c) { (void)c; });
			make_dirs(s->workdir + "\\logs");   // fd_log & co point into ./logs/
		}
		// ---- uniquenamed
		{
			Service *s = add("uniquenamed", { "gamesys.conf" }, 29401, C_CYAN);
			s->quit_file = s->workdir + "\\.quit";
			s->quit_timeout = 30;
			patch(s, "gamesys.conf", [&](std::string &c) {
				std::string t = conf_get(c, "storagewdb", "tables");
				for (const char *need : { "logicuid", "unamefamily" })
					if (("," + t + ",").find(std::string(",") + need + ",") == std::string::npos) t += std::string(",") + need;
				conf_set(c, "storagewdb", "tables", t);
				db_paths(c, "uniquenamed");
			});
		}
		// ---- gamedbd
		{
			Service *s = add("gamedbd", { "gamesys.conf" }, 29400, C_GREEN);
			s->quit_file = s->workdir + "\\.quit";
			s->quit_timeout = 30;
			patch(s, "gamesys.conf", [&](std::string &c) {
				conf_set(c, "GameDBServer", "zoneid", std::to_string(zone));
				conf_set(c, "GameDBServer", "aid", std::to_string(aid));
				conf_set(c, "GameDBServer", "accepted_zone_list", std::to_string(zone));
				db_paths(c, "gamedbd");
			});
		}
		// ---- gdeliveryd
		{
			Service *s = add("gdeliveryd", { "gamesys.conf" }, 29100, C_YELLOW);
			patch(s, "gamesys.conf", [&](std::string &c) {
				conf_set(c, "GDeliveryServer", "zoneid", std::to_string(zone));
				conf_set(c, "GDeliveryServer", "aid", std::to_string(aid));
				if (!is_number(conf_get(c, "GDeliveryServer", "district_id")))   // "districtzone" placeholder
					conf_set(c, "GDeliveryServer", "district_id", std::to_string(aid));
				conf_set(c, "GAuthClient", "address", "127.0.0.1");
				conf_set(c, "GAuthClient", "port", std::to_string(auth_port));
				if (conf_get(c, "SNSClient", "address") == "SNSCLIENTADDRESS") {
					conf_set(c, "SNSClient", "address", "127.0.0.1");
					conf_set(c, "SNSClient", "port", "29900");
				}
			});
		}
		// ---- gfactiond
		{
			Service *s = add("gfactiond", { "gamesys.conf" }, 29500, C_CYAN);
			patch(s, "gamesys.conf", [&](std::string &c) { (void)c; });
		}
		// ---- glinkd
		{
			Service *s = add("glinkd", { "gamesys.conf", "1" }, link_port, C_GREEN);
			patch(s, "gamesys.conf", [&](std::string &c) {
				conf_set(c, "GLinkServer1", "port", std::to_string(link_port));
				conf_set(c, "GLinkServer1", "address", g_props.get("link-bind-address"));
				conf_set(c, "GLinkServer1", "max_users", g_props.get("max-players"));
			});
		}
		// ---- gs
		std::string start_gs = lower(g_props.get("start-gs"));
		bool have_world = file_exists(gamed + "\\config\\elements.data") || file_exists(gamed + "\\config\\npcgen.data");
		if (start_gs == "true" || (start_gs != "false" && have_world)) {
			if (!dir_exists(gamed)) make_dirs(gamed);
			copy_tree(templates + "\\gamed", gamed, false);   // gs.conf & co only when missing
			patch_gamed(zone);
			read_file(gamed + "\\gs.conf", gsconf);
			gs_enabled = true;
			for (const std::string &inst : split(g_props.get("gs-instances"), ',')) {
				std::string i = trim(inst);
				if (i.empty()) continue;
				if (!gsconf.empty() && !instance_exists(i)) {
					WARN("instancia %s nao existe no gs.conf - ignorada", i.c_str());
					continue;
				}
				add_gs(i);
			}
			if (!have_world) WARN("start-gs=true mas %s\\config\\ nao tem os dados do mundo; o gs deve falhar", gamed.c_str());
		} else if (start_gs != "false") {
			WARN("dados do mundo nao encontrados em %s\\config\\ - o gs (servidor de mapas) nao sera iniciado", gamed.c_str());
			WARN("coloque a pasta gamed do servidor (config\\, world\\, mapas, gs.conf...) em %s", gamed.c_str());
		}
		return true;
	}

	// gs.conf / gsalias.conf from a Linux server point at /PWServer/gamed/config
	// and carry the DS_ZONE_LIST placeholder: fix them in place (the original
	// is kept once as *.linux)
	void patch_gamed(int zone)
	{
		std::string root = gamed + "\\config";
		for (char &c : root) if (c == '\\') c = '/';
		auto fix = [&](const std::string &file, std::function<void(std::string &)> edit) {
			std::string path = gamed + "\\" + file, c;
			if (!read_file(path, c)) return;
			std::string before = c;
			edit(c);
			if (c == before) return;
			if (!file_exists(path + ".linux")) write_file(path + ".linux", before);
			write_file(path, c);
			INFO("ajustado gamed\\%s para o Windows", file.c_str());
		};
		fix("gs.conf", [&](std::string &c) {
			conf_set(c, "Template", "Root", root);
			std::string z = conf_get(c, "General", "accepted_zone_list");
			if (z.empty() || z == "DS_ZONE_LIST") conf_set(c, "General", "accepted_zone_list", std::to_string(zone));
		});
		fix("gsalias.conf", [&](std::string &c) {
			if (!conf_get(c, "Template", "Root").empty()) conf_set(c, "Template", "Root", root + "/");
		});
	}

	// Absolute Linux storage paths (/PWStorage/gamedbd ...) -> relative to the
	// working dir, keeping their layout: datadir/logdir are resolved by the
	// storage code against homedir when relative (share/storage/storagewdb.h).
	// /tmp lock files -> inside the working dir; quicker checkpoints so a
	// graceful stop does not take a minute
	void db_paths(std::string &c, const std::string &name)
	{
		(void)name;
		std::string first_home_abs;
		for (const char *sec : { "storage", "storagewdb" }) {
			std::string home = conf_get(c, sec, "homedir");
			if (home.empty()) continue;
			if (home[0] == '/') {
				while (home.size() > 1 && home.back() == '/') home.pop_back();
				bool shared = first_home_abs.empty() || first_home_abs == home;
				if (first_home_abs.empty()) first_home_abs = home;
				conf_set(c, sec, "homedir", shared ? "./dbhome" : "./dbhome" + std::string(sec + 7));
				std::string parent = home.substr(0, home.rfind('/'));
				for (const char *k : { "datadir", "logdir" }) {
					std::string v = conf_get(c, sec, k);
					if (v.empty() || v[0] != '/') continue;
					if (v.compare(0, home.size() + 1, home + "/") == 0) v = v.substr(home.size() + 1);
					else if (!parent.empty() && v.compare(0, parent.size() + 1, parent + "/") == 0) v = "../" + v.substr(parent.size() + 1);
					else v = v.substr(v.rfind('/') + 1);
					conf_set(c, sec, k, v);
				}
			}
			std::string b = conf_get(c, sec, "backupdir");
			if (!b.empty() && b[0] == '/') conf_set(c, sec, "backupdir", "./backup");
			conf_set(c, sec, "backup_lockfile", "./.backup");
			conf_set(c, sec, "quit_lockfile", "./.quit");
			conf_set(c, sec, "checkpoint_interval", "10");
		}
	}

	// template conf + edits -> working dir (regenerated each start); generic
	// Linux->Windows fixes first, then the service's own edits
	void patch(Service *s, const std::string &file, std::function<void(std::string &)> edit)
	{
		std::string c;
		if (!read_file(templates + "\\" + s->name + "\\" + file, c)) {
			ERR("template %s\\%s nao encontrado", s->name.c_str(), file.c_str());
			return;
		}
		conf_fix_client_addresses(c);
		for (const std::string &sec : conf_sections(c))
			if (conf_get(c, sec, "accepted_zone_list") == "DS_ZONE_LIST")
				conf_set(c, sec, "accepted_zone_list", std::to_string(g_props.geti("zone-id")));
		edit(c);
		write_file(s->workdir + "\\" + file, c);
	}

	// ---------------------------------------------------------------- processes

	static std::string quote(const std::string &a)
	{
		if (!a.empty() && a.find_first_of(" \t\"") == std::string::npos) return a;
		std::string r = "\"";
		for (char c : a) { if (c == '"') r += '\\'; r += c; }
		return r + "\"";
	}

	// lines the gs prints by the thousand while loading; kept in latest.log only
	static bool noisy(const std::string &line)
	{
		static const char *const pat[] = {
			"substance name ", "Loading Good ID:", " register a operater",
			"OnAbortSession",
			"GameDBServer::OnAddSession", "GameDBServer::OnDelSession",   // pwserver's own queries (list, account delete)
			"\xce\xaa\xca\xb1\xd0\xa7\xce\xef\xc6\xb7",   // GBK "timed item" list
			"\xc1\xac\xbd\xd3\xd4\xb6\xb3\xcc\xd3\xce\xcf\xb7",   // GBK "connect remote game server" list
		};
		for (const char *p : pat) if (line.find(p) != std::string::npos) return true;
		return false;
	}

	void reader_loop(Service *s, HANDLE rd)
	{
		std::string buf;
		char tmp[4096];
		DWORD n;
		while (ReadFile(rd, tmp, sizeof(tmp), &n, NULL) && n > 0) {
			buf.append(tmp, n);
			size_t nl;
			while ((nl = buf.find('\n')) != std::string::npos) {
				std::string line = buf.substr(0, nl);
				buf.erase(0, nl + 1);
				while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
				if (line.empty()) continue;
				std::string l = lower(line);
				int col = s->color;
				if (l.compare(0, 3, "err") == 0 || l.find("error") != std::string::npos || l.find("fail") != std::string::npos) col = C_RED;
				else if (l.compare(0, 4, "warn") == 0) col = C_YELLOW;
				g_log.line(s->name, line, col, g_log.debug || !noisy(line));
			}
		}
		if (!buf.empty()) g_log.line(s->name, buf, s->color);
		CloseHandle(rd);
	}

	// fallback-pos "X Y [altura]" (in-game map coordinates) -> PW_FALLBACK_POS
	// "x y z" in world units for gdeliveryd and the gs (0 height = ground)
	static void set_fallback_env()
	{
		double X, Y, H = 0;
		std::string v = g_props.get("fallback-pos");
		for (char &ch : v) if (ch == ',' || ch == ';') ch = ' ';
		int n = sscanf(v.c_str(), "%lf %lf %lf", &X, &Y, &H);
		if (n < 2) { SetEnvironmentVariableW(L"PW_FALLBACK_POS", NULL); return; }
		char buf[96];
		snprintf(buf, sizeof(buf), "%.1f %.1f %.1f", (X - 400) * 10, n >= 3 ? H : 0.0, (Y - 550) * 10);
		SetEnvironmentVariableW(L"PW_FALLBACK_POS", widen(buf).c_str());
	}

	bool spawn(Service *s)
	{
		set_fallback_env();
		std::string exe = bin + "\\" + s->exe;
		if (!file_exists(exe)) { ERR("%s nao encontrado", exe.c_str()); return false; }
		std::string cmd = quote(exe);
		for (auto &a : s->args) cmd += " " + quote(a);

		SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
		HANDLE rd, wr;
		if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
		SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
		HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);

		STARTUPINFOW si = {};
		si.cb = sizeof(si);
		si.dwFlags = STARTF_USESTDHANDLES;
		si.hStdInput = nul;
		si.hStdOutput = wr;
		si.hStdError = wr;
		PROCESS_INFORMATION pi = {};
		std::wstring wcmd = widen(cmd);
		std::wstring wdir = widen(s->workdir);
		BOOL ok = CreateProcessW(NULL, &wcmd[0], NULL, NULL, TRUE, CREATE_SUSPENDED | CREATE_NO_WINDOW,
		                         NULL, wdir.c_str(), &si, &pi);
		CloseHandle(wr);
		CloseHandle(nul);
		if (!ok) {
			CloseHandle(rd);
			ERR("falha ao iniciar %s (erro %lu)", s->name.c_str(), GetLastError());
			return false;
		}
		AssignProcessToJobObject(job, pi.hProcess);
		ResumeThread(pi.hThread);
		CloseHandle(pi.hThread);
		if (s->reader.joinable()) s->reader.join();
		s->proc = pi.hProcess;
		s->pid = pi.dwProcessId;
		s->reader = std::thread(&Manager::reader_loop, this, s, rd);
		return true;
	}

	bool alive(Service *s)
	{
		return s->proc && WaitForSingleObject(s->proc, 0) == WAIT_TIMEOUT;
	}

	bool start_one(Service *s)
	{
		struct Flag { std::atomic<bool> &f; Flag(std::atomic<bool> &x) : f(x) { f = true; } ~Flag() { f = false; } } flag(s->starting);
		{
			std::lock_guard<std::recursive_mutex> l(m);
			if (quit) return false;
			if (alive(s)) return true;
			if (!s->quit_file.empty()) DeleteFileW(widen(s->quit_file).c_str());
			if (s->ready_port && port_open(s->ready_port)) {
				ERR("a porta %d ja esta em uso - outro servidor rodando? (%s nao iniciado)", s->ready_port, s->name.c_str());
				return false;
			}
			INFO("iniciando %s...", s->name.c_str());
			if (!spawn(s)) return false;
			s->wanted = true;
		}
		if (!s->ready_port) {
			Sleep(1500);
			if (!alive(s)) { ERR("%s terminou logo ao iniciar", s->name.c_str()); return false; }
			return true;
		}
		for (int i = 0; i < s->ready_timeout * 10; ++i) {
			if (port_open(s->ready_port)) {
				INFO("%s pronto (porta %d)", s->name.c_str(), s->ready_port);
				return true;
			}
			if (!alive(s)) {
				DWORD code = 0;
				GetExitCodeProcess(s->proc, &code);
				ERR("%s terminou ao iniciar (codigo %lu) - veja as mensagens acima", s->name.c_str(), code);
				s->wanted = false;
				return false;
			}
			if (quit) return false;
			Sleep(100);
		}
		ERR("%s nao abriu a porta %d em %d s", s->name.c_str(), s->ready_port, s->ready_timeout);
		return false;
	}

	void stop_one(Service *s)
	{
		std::lock_guard<std::recursive_mutex> l(m);
		s->wanted = false;
		if (!alive(s)) { cleanup(s); return; }
		INFO("parando %s...", s->name.c_str());
		bool done = false;
		if (!s->quit_file.empty()) {
			// the storage thread quits right after its next checkpoint
			HANDLE h = CreateFileW(widen(s->quit_file).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
			if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
			done = WaitForSingleObject(s->proc, s->quit_timeout * 1000) == WAIT_OBJECT_0;
			if (!done) WARN("%s nao salvou a tempo, encerrando a forca", s->name.c_str());
		}
		if (!done) {
			TerminateProcess(s->proc, 0);
			WaitForSingleObject(s->proc, 5000);
		}
		cleanup(s);
	}

	void cleanup(Service *s)
	{
		if (s->proc) { CloseHandle(s->proc); s->proc = NULL; }
		s->pid = 0;
		if (s->reader.joinable()) s->reader.join();
		if (!s->quit_file.empty()) DeleteFileW(widen(s->quit_file).c_str());
	}

	bool start_all()
	{
		stopping = false;
		for (auto &s : services) {
			if (quit) return false;
			if (!start_one(s.get())) {
				if (s->optional) continue;
				ERR("inicializacao interrompida em %s", s->name.c_str());
				return false;
			}
		}
		INFO("servidor iniciado - jogadores conectam na porta %d", g_props.geti("link-port"));
		return true;
	}

	void stop_all()
	{
		stopping = true;
		for (auto it = services.rbegin(); it != services.rend(); ++it) stop_one(it->get());
	}

	void watch()
	{
		while (!quit) {
			Sleep(1000);
			if (stopping) continue;
			std::lock_guard<std::recursive_mutex> l(m);
			for (auto &sp : services) {
				Service *s = sp.get();
				if (!s->wanted || s->starting || alive(s) || !s->proc) continue;
				DWORD code = 0;
				GetExitCodeProcess(s->proc, &code);
				cleanup(s);
				ERR("%s parou inesperadamente (codigo 0x%lx)", s->name.c_str(), code);
				time_t now = time(NULL);
				s->crashes.push_back(now);
				while (!s->crashes.empty() && now - s->crashes.front() > 300) s->crashes.erase(s->crashes.begin());
				if (!g_props.getb("auto-restart")) { s->wanted = false; continue; }
				if (s->crashes.size() > 3) {
					ERR("%s caiu %d vezes em 5 minutos - reinicio automatico desativado (use: restart %s)",
					    s->name.c_str(), (int)s->crashes.size(), s->name.c_str());
					s->wanted = false;
					continue;
				}
				WARN("reiniciando %s...", s->name.c_str());
				start_one(s);
			}
		}
	}

	void status()
	{
		std::lock_guard<std::recursive_mutex> l(m);
		for (auto &s : services) {
			bool a = alive(s.get());
			logf("status", a ? C_GREEN : C_RED, "%-12s %-8s pid %-6lu %s", s->name.c_str(), a ? "rodando" : "parado",
			     a ? s->pid : 0, s->ready_port ? ("porta " + std::to_string(s->ready_port)).c_str() : "");
		}
		logf("status", g_auth.delivery_connected() ? C_GREEN : C_RED, "%-12s %-8s", "auth", g_auth.delivery_connected() ? "conectado" : "aguardando");
	}
};

static Manager g_mgr;

// one shutdown, whoever asks first (Ctrl+C thread or main); others wait for it
static std::once_flag g_shutdown_once;
static void shutdown_all()
{
	std::call_once(g_shutdown_once, [] {
		g_mgr.quit = true;
		WARN("desligando (aguarde o salvamento dos bancos)...");
		g_mgr.stop_all();
		g_auth.stop();
		g_accounts.close();
		INFO("servidor desligado");
	});
}

// ===================================================================== console

static BOOL WINAPI on_ctrl(DWORD type)
{
	if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT || type == CTRL_CLOSE_EVENT || type == CTRL_SHUTDOWN_EVENT) {
		shutdown_all();
		ExitProcess(0);
		return TRUE;
	}
	return FALSE;
}

static void help()
{
	const char *lines[] = {
		"Comandos:",
		"  status                         estado de cada servico",
		"  list                           jogadores online",
		"  account create <conta> <senha> criar conta",
		"  account passwd <conta> <senha> trocar senha",
		"  account delete <conta>         apagar conta e personagens (derruba se online)",
		"  accounts                       listar contas (com ultimo login)",
		"  backup                         copia do banco de contas em backups\\ (pode rodar com o servidor ligado)",
		"  op <conta> / deop <conta>      dar / tirar GM",
		"  kick <conta>                   derrubar jogador",
		"  give <roleid> <item> [qtd]     enviar itens pelo correio (roleid: veja em list)",
		"  unstuck <roleid>               leva o jogador (online) para a cidade mais proxima",
		"  gold <conta> <quantidade>      envia gold (loja) para a conta (ex: gold dolan 1000)",
		"  exp [<mult> [duracao] | off]   evento de EXP do servidor (ex: exp 2 3h, exp 1.5 1d, exp off)",
		"  drop [on [duracao] | off]      evento de drop de itens em dobro (ex: drop on 3h, drop off)",
		"  restart <servico|mapa>         reiniciar um servico ou mapa (ex: restart gs, restart is61)",
		"  start / stop                   iniciar / parar todos os servicos",
		"  start <mapa> / stop <mapa>     iniciar / parar um mapa (ex: start is05, stop gs-is05)",
		"  maps [filtro]                  mapas (instancias do gs.conf) e quais estao rodando",
		"  exit                           parar tudo e sair",
	};
	for (const char *l : lines) logf("help", C_WHITE, "%s", l);
}

// ===================================================================== give (items by mail)

struct ItemInfo { int pile; std::string name; };
static std::map<uint32_t, ItemInfo> g_items;
static long long g_items_stamp = -1;       // elements.data write time the list was built from
static std::mutex g_items_m;

// run a console program without a window and collect its stdout
static bool run_capture(const std::string &cmd, std::string &out)
{
	SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
	HANDLE rd, wr;
	if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
	SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
	STARTUPINFOW si = {};
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdOutput = wr;
	si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
	si.hStdInput = NULL;
	PROCESS_INFORMATION pi = {};
	std::wstring w = widen(cmd);
	BOOL ok = CreateProcessW(NULL, &w[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
	CloseHandle(wr);
	if (!ok) { CloseHandle(rd); return false; }
	char buf[65536];
	DWORD n;
	while (ReadFile(rd, buf, sizeof(buf), &n, NULL) && n > 0) out.append(buf, n);
	CloseHandle(rd);
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 1;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	return code == 0;
}

// item list of the server's elements.data (bin\itemdb.exe), rebuilt when the file changes
static bool load_items(std::string &err)
{
	std::lock_guard<std::mutex> l(g_items_m);
	std::string elements = g_mgr.gamed + "\\config\\elements.data";
	WIN32_FILE_ATTRIBUTE_DATA fa;
	if (!GetFileAttributesExW(widen(elements).c_str(), GetFileExInfoStandard, &fa)) { err = "nao encontrei " + elements; return false; }
	long long stamp = ((long long)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
	if (stamp == g_items_stamp && !g_items.empty()) return true;
	std::string out;
	if (!run_capture("\"" + g_mgr.bin + "\\itemdb.exe\" \"" + elements + "\"", out)) { err = "falha ao ler a lista de itens (bin\\itemdb.exe)"; return false; }
	g_items.clear();
	for (const std::string &line : split(out, '\n')) {
		std::vector<std::string> f = split(line, '\t');
		if (f.size() < 2) continue;
		ItemInfo ii;
		ii.pile = atoi(f[1].c_str());
		ii.name = f.size() > 2 ? trim(f[2]) : std::string();
		g_items[(uint32_t)strtoul(f[0].c_str(), NULL, 10)] = ii;
	}
	g_items_stamp = stamp;
	return !g_items.empty() || (err = "lista de itens vazia", false);
}

// the complete default body of an item (attributes included), made by the gs
// itself: "gs.exe --itembody <elements.data> <id>". Cached per item while
// elements.data does not change. false = not available (the gs then fills in
// the body when the player takes the item, as before)
struct ItemBody { std::string data; int proctype = 0, mask = 0, expire = 0; };
static std::map<uint32_t, ItemBody> g_bodies;
static long long g_bodies_stamp = 0;

static bool item_body(uint32_t itemid, ItemBody &out)
{
	std::string elements = g_mgr.gamed + "\\config\\elements.data";
	WIN32_FILE_ATTRIBUTE_DATA fa;
	if (!GetFileAttributesExW(widen(elements).c_str(), GetFileExInfoStandard, &fa)) return false;
	long long stamp = ((long long)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
	{
		std::lock_guard<std::mutex> l(g_items_m);
		if (stamp != g_bodies_stamp) { g_bodies.clear(); g_bodies_stamp = stamp; }
		auto it = g_bodies.find(itemid);
		if (it != g_bodies.end()) { out = it->second; return true; }
	}
	std::string text;
	if (!run_capture("\"" + g_mgr.bin + "\\gs.exe\" --itembody \"" + elements + "\" " + std::to_string(itemid), text)) return false;
	// the gs prints some start-up lines first: take the last "a\tb\tc\thex" line
	bool found = false;
	for (const std::string &raw : split(text, '\n')) {
		std::vector<std::string> f = split(trim(raw), '\t');
		if (f.size() < 3 || f.size() > 4 || !is_number(f[1]) || !is_number(f[2])) continue;
		ItemBody b;
		b.proctype = atoi(f[0].c_str());
		b.mask = atoi(f[1].c_str());
		b.expire = atoi(f[2].c_str());
		if (f.size() == 4 && !f[3].empty() && !unhex(f[3], b.data)) continue;
		out = b;
		found = true;
	}
	if (!found) return false;
	std::lock_guard<std::mutex> l(g_items_m);
	g_bodies[itemid] = out;
	return true;
}

static void give_item(const std::string &role_arg, const std::string &item_arg, const std::string &qty_arg)
{
	int roleid = atoi(role_arg.c_str());
	uint32_t itemid = (uint32_t)strtoul(item_arg.c_str(), NULL, 10);
	long long qty = qty_arg.empty() ? 1 : atoll(qty_arg.c_str());
	if (!is_number(role_arg) || !is_number(item_arg) || (!qty_arg.empty() && !is_number(qty_arg)) || roleid <= 0 || qty <= 0) {
		ERR("uso: give <id do personagem> <id do item> [quantidade]");
		return;
	}
	if (!g_mgr.gs_enabled) { ERR("o gs nao esta habilitado (sem dados do mundo)"); return; }
	if (!g_auth.delivery_connected()) { ERR("gdeliveryd nao esta conectado - o servidor esta rodando?"); return; }
	std::string err;
	ItemInfo item;
	{
		if (!load_items(err)) { ERR("%s", err.c_str()); return; }
		std::lock_guard<std::mutex> l(g_items_m);
		auto it = g_items.find(itemid);
		if (it == g_items.end()) { ERR("o item %u nao existe no elements.data do servidor", itemid); return; }
		item = it->second;
	}
	std::string iname = item.name.empty() ? "item " + std::to_string(itemid) : item.name + " (" + std::to_string(itemid) + ")";
	std::string role = AuthServer::query_role_name(roleid);
	if (role.empty()) { ERR("personagem %d nao encontrado (veja o roleid com: list)", roleid); return; }

	int pile = std::max(1, item.pile);
	long long mails = (qty + pile - 1) / pile;
	const int MAX_MAILS = 20;
	if (mails > MAX_MAILS) {
		ERR("%lld x %s precisaria de %lld cartas (pilha maxima %d); o limite e %d cartas por give",
		    qty, iname.c_str(), mails, pile, MAX_MAILS);
		return;
	}
	ItemBody body;
	if (!item_body(itemid, body))
		WARN("nao foi possivel gerar os atributos do item - ele vai sem eles no correio (corretos ao retirar)");
	long long sent = 0;
	for (long long i = 0; i < mails; ++i) {
		int n = (int)std::min<long long>(pile, qty - sent);
		int r = g_auth.send_item_mail(roleid, "Entrega da administracao", "Itens enviados pela administracao do servidor.", itemid, n, pile,
		                              body.data, body.proctype, body.expire, body.mask);
		if (r != 0) {
			if (r == -1) ERR("gdeliveryd desconectou");
			else if (r == -2) ERR("gdeliveryd nao respondeu");
			else ERR("o correio recusou a carta (erro %d) - caixa de correio cheia?", r);
			break;
		}
		sent += n;
	}
	if (sent) INFO("enviado(s) %lld x %s para %s (roleid %d) pelo correio", sent, iname.c_str(), role.c_str(), roleid);
	if (sent && sent < qty) WARN("faltaram %lld - tente de novo depois que o jogador esvaziar o correio", qty - sent);
}

// gold <conta|userid> <quantidade>: shop gold (cash) for an account
static void give_gold(const std::string &who, const std::string &amount_arg)
{
	std::string am = amount_arg;
	for (char &ch : am) if (ch == ',') ch = '.';
	char *end = nullptr;
	double gold = strtod(am.c_str(), &end);
	long long cash = (long long)std::llround(gold * 100);
	if (am.empty() || *end || cash <= 0) {
		ERR("uso: gold <conta ou userid> <quantidade> (ex: gold dolan 1000, gold 1024 2.5)");
		return;
	}
	if (cash > 2000000000LL) { ERR("quantidade grande demais (maximo 20000000 gold de uma vez)"); return; }
	Account acc;
	if (!g_accounts.find(who, acc) && !(is_number(who) && g_accounts.find_id(atoi(who.c_str()), acc))) {
		ERR("conta '%s' nao encontrada (veja: accounts)", who.c_str());
		return;
	}
	if (!g_auth.delivery_connected()) { ERR("gdeliveryd nao esta conectado - o servidor esta rodando?"); return; }
	int r = g_auth.add_cash(acc.userid, (int)cash, g_props.geti("zone-id"));
	if (r == 0) INFO("%g gold enviado(s) para a conta %s (userid %d)", cash / 100.0, acc.name.c_str(), acc.userid);
	else if (r == -1) ERR("gdeliveryd desconectou");
	else if (r == -2) ERR("gdeliveryd nao respondeu");
	else if (r == -3) ERR("gamedbd nao respondeu - o servidor esta rodando?");
	else if (r == -19) ERR("a conta passaria do limite de gold (ou o saldo precisa ser recalculado no proximo login)");
	else ERR("o gamedbd recusou o gold (erro %d)", r);
}

// ===================================================================== exp event

// "2026-12-05 21:00" <-> time_t (local time)
static time_t parse_when(const std::string &s)
{
	struct tm t = {};
	if (sscanf(s.c_str(), "%d-%d-%d %d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min) != 5) return 0;
	t.tm_year -= 1900;
	t.tm_mon -= 1;
	t.tm_isdst = -1;
	return mktime(&t);
}

static std::string format_when(time_t when)
{
	char b[32];
	struct tm t;
	localtime_s(&t, &when);
	strftime(b, sizeof(b), "%Y-%m-%d %H:%M", &t);
	return b;
}

// "90m", "2h", "1d", "1h30m" -> seconds (0 = invalid)
static long long parse_duration(const std::string &s)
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

static std::string format_duration(long long secs)
{
	char b[32];
	if (secs >= 86400) snprintf(b, sizeof(b), "%lldd%02lldh", secs / 86400, secs % 86400 / 3600);
	else snprintf(b, sizeof(b), "%lldh%02lldm", secs / 3600, secs % 3600 / 60);
	return b;
}

// Server-wide rate events (exp, drop): a multiplier, optionally until a time,
// kept in server.properties and pushed to gdeliveryd, which tells every gs.
struct RateEvent
{
	const char *cmd;            // console command
	const char *what;           // shown to the admin
	const char *prop_rate, *prop_until;
	uint8_t attr;               // Privilege::PRV_*
	bool switch_only;           // the server only knows on (2x) / off for it
	std::mutex m;
	int gen = 0;                // gdeliveryd connection the rate was applied to
	int applied = 10;           // factor x10 in effect there (10 = normal)
};
// EXP takes a multiplier (gs: factor x10, 1.0 .. 10.0); the item drop is the
// server's on/off "double drop" switch (gs: double_drop = 2 rolls per kill)
static RateEvent g_exp_event  = { "exp",  "EXP",            "exp-rate",  "exp-rate-until",  204 /* PRV_DOUBLEEXP */,    false };
static RateEvent g_drop_event = { "drop", "drop de itens",  "drop-rate", "drop-rate-until", 212 /* PRV_DOUBLEOBJECT */, true };

// factor x10 the server should have now; ends an expired event
static int event_wanted(RateEvent &e)
{
	int factor = (int)(atof(g_props.get(e.prop_rate).c_str()) * 10 + 0.5);
	if (factor < 10 || factor > 100 || factor % 5) factor = 10;
	if (e.switch_only && factor != 10) factor = 20;
	time_t until = parse_when(g_props.get(e.prop_until));
	if (factor != 10 && until && time(NULL) >= until) {
		g_props.set(e.prop_rate, "1");
		g_props.set(e.prop_until, "0");
		g_props.save();
		logf(e.cmd, C_YELLOW, "o evento de %s terminou - de volta ao normal (1x)", e.what);
		factor = 10;
	}
	return factor;
}

// GMSetGameAttri (377) to gdeliveryd. pwserver announces itself as a web tool
// (AnnounceLinkType 372, type 0) so gdeliveryd does not take the short
// connection for a glinkd. The value is the factor x10 (gs serverstat.cpp)
// unstuck <roleid>: the player must be in game. GMSetGameAttri with the
// pwserver-only attribute 230 (value = roleid): gdeliveryd passes it to every
// gs without storing it, and the gs that has the player sends it to the
// nearest town (else fallback-pos). The gs prints the result.
static void unstuck_command(const std::string &arg)
{
	if (!is_number(arg)) { ERR("uso: unstuck <id do personagem> (o roleid aparece em: list)"); return; }
	int roleid = atoi(arg.c_str());
	std::string who;
	for (auto &o : g_auth.list_online())
		if (o.roleid == roleid) who = o.role.empty() ? o.account : o.role + " (conta " + o.account + ")";
	if (who.empty()) { ERR("o personagem %d nao esta no jogo - o unstuck so funciona com o jogador online (veja: list)", roleid); return; }
	OStream val;
	val.i32(roleid);
	OStream arg2;
	arg2.i32(0).u32(0).u8(230).octets(val.b);
	OStream lt;
	lt.u8(0);
	std::string res;
	if (gnet_rpc(29100, 377, arg2.b, res, 5000, frame(372, lt.b)) && res.size() >= 4 && IStream(res).i32() == 0)
		INFO("unstuck enviado para %s - o mapa onde ele esta mostra o resultado", who.c_str());
	else
		ERR("gdeliveryd recusou ou nao respondeu");
}

static bool event_apply(RateEvent &e, int factor)
{
	OStream val;
	val.u8(e.switch_only ? (factor > 10 ? 1 : 0) : (uint8_t)factor);
	OStream arg;
	arg.i32(0 /* gmroleid */).u32(0 /* localsid */).u8(e.attr).octets(val.b);
	OStream lt;
	lt.u8(0);   // LINK_TYPE_IWEB
	std::string res;
	return gnet_rpc(29100, 377, arg.b, res, 5000, frame(372, lt.b)) && res.size() >= 4 && IStream(res).i32() == 0;
}

static void event_tick(RateEvent &e)
{
	std::lock_guard<std::mutex> l(e.m);
	int factor = event_wanted(e);
	int gen = g_auth.generation();
	if (!gen) return;                                    // gdeliveryd not connected
	if (gen != e.gen) { e.gen = gen; e.applied = 10; }   // a fresh gdeliveryd starts at 1x
	if (factor == e.applied) return;
	if (event_apply(e, factor)) {
		e.applied = factor;
		logf(e.cmd, C_GREEN, "%s do servidor agora: %gx", e.what, factor / 10.0);
	}
}

static void events_loop()
{
	while (!g_mgr.quit) {
		event_tick(g_exp_event);
		event_tick(g_drop_event);
		for (int i = 0; i < 20 && !g_mgr.quit; ++i) Sleep(100);
	}
}

static void event_command(RateEvent &e, const std::vector<std::string> &a)
{
	if (a.size() == 1) {
		int factor = event_wanted(e);
		time_t until = parse_when(g_props.get(e.prop_until));
		if (factor == 10) INFO("%s do servidor: 1x (normal) - para um evento: %s %s [duracao], ex: %s %s 3h", e.what, e.cmd,
		                       e.switch_only ? "on" : "<multiplicador>", e.cmd, e.switch_only ? "on" : "2");
		else if (until) INFO("%s do servidor: %gx ate %s (faltam %s)", e.what, factor / 10.0, format_when(until).c_str(),
		                     format_duration(until - time(NULL)).c_str());
		else INFO("%s do servidor: %gx (sem prazo; termine com: %s off)", e.what, factor / 10.0, e.cmd);
		if (g_auth.generation() && e.applied != factor) WARN("ainda nao aplicado no gdeliveryd");
		return;
	}
	std::string m = lower(a[1]);
	for (char &ch : m) if (ch == ',') ch = '.';
	if (!m.empty() && m.back() == 'x') m.pop_back();
	if (e.switch_only && (m == "on" || m == "2")) m = "2";
	else if (e.switch_only && m != "off" && m != "1") {
		ERR("uso: %s on [duracao] (drop em dobro) ou %s off - ex: %s on 3h", e.cmd, e.cmd, e.cmd);
		return;
	}
	double rate = m == "off" || m == "normal" ? 1.0 : atof(m.c_str());
	int factor = (int)(rate * 10 + 0.5);
	if (rate <= 0 || factor < 10 || factor > 100 || factor % 5 || std::fabs(rate * 10 - factor) > 0.01) {
		ERR("multiplicador invalido: use de 1 a 10, em passos de 0.5 (ex: 1.5, 2, 3) ou off");
		return;
	}
	long long secs = 0;
	if (a.size() >= 3) {
		secs = parse_duration(a[2]);
		if (secs <= 0) { ERR("duracao invalida: use por exemplo 30m, 2h, 1d ou 1h30m"); return; }
	}
	char rs[16];
	snprintf(rs, sizeof(rs), "%g", factor / 10.0);
	g_props.set(e.prop_rate, rs);
	g_props.set(e.prop_until, factor != 10 && secs ? format_when(time(NULL) + (time_t)secs) : "0");
	g_props.save();
	if (factor == 10) INFO("evento de %s encerrado - normal (1x)", e.what);
	else if (secs) INFO("evento de %s: %gx por %s (ate %s)", e.what, factor / 10.0, format_duration(secs).c_str(),
	                    g_props.get(e.prop_until).c_str());
	else INFO("evento de %s: %gx sem prazo (termine com: %s off)", e.what, factor / 10.0, e.cmd);
	if (!g_auth.generation()) WARN("gdeliveryd nao esta conectado - sera aplicado quando o servidor subir");
	event_tick(e);
}

// account delete: block new logins, kick the player, then delete every
// character the way gdeliveryd does (DBDeleteRole in gamedbd, name freed in
// uniquenamed, faction told to gfactiond)
static void delete_account(const std::string &name)
{
	Account acc;
	if (!g_accounts.find(name, acc)) { ERR("conta nao encontrada"); return; }

	// characters of the account (GetUserRoles 3401); also proves gamedbd is up
	std::vector<std::pair<int, std::string>> roles;
	{
		OStream arg;
		arg.i32(acc.userid);
		std::string res;
		if (!gnet_rpc(29400, 3401, arg.b, res)) {
			ERR("gamedbd nao respondeu - o servidor precisa estar rodando para apagar os personagens; nada foi apagado");
			return;
		}
		IStream is(res);
		int retcode = is.i32();
		if (retcode == 0) {
			uint32_t n = is.compact();
			for (uint32_t i = 0; i < n && is.ok; ++i) {
				int rid = is.i32();
				std::string raw = is.octets();
				if (is.ok) roles.push_back({ rid, utf16_to_utf8(raw) });
			}
		}   // otherwise the account never created a character
	}

	std::string err;
	if (!g_accounts.remove(name, err)) { ERR("%s", err.c_str()); return; }   // no new logins from here on
	INFO("conta '%s' apagada", name.c_str());

	if (g_auth.is_online(acc.userid)) {
		INFO("'%s' esta online - desconectando...", name.c_str());
		g_auth.kick_id(acc.userid);
		for (int i = 0; i < 300 && g_auth.is_online(acc.userid); ++i) Sleep(100);
		if (g_auth.is_online(acc.userid)) WARN("'%s' nao saiu em 30 s; apagando os personagens mesmo assim", name.c_str());
		Sleep(3000);   // let the gs finish saving the character before it is deleted
	}

	int zone = g_props.geti("zone-id"), ok = 0;
	for (auto &r : roles) {
		OStream arg;
		arg.i32(r.first).u8(0);   // create_rollback = false
		std::string res;
		if (!gnet_rpc(29400, 3008, arg.b, res)) { ERR("  %s (roleid %d): gamedbd nao respondeu", r.second.c_str(), r.first); continue; }
		IStream is(res);
		int retcode = is.i32();
		int userid = is.i32();
		is.u32();                               // rolelist
		uint32_t faction = is.u32();
		std::string rolename = is.octets();     // UTF-16LE, as stored
		if (!is.ok || retcode != 0) { ERR("  %s (roleid %d): erro %d no gamedbd", r.second.c_str(), r.first, retcode); continue; }
		std::string ignored;
		OStream un;
		un.i32(userid).i32(zone).i32(r.first).octets(rolename);
		if (!gnet_rpc(29401, 3039, un.b, ignored)) WARN("  %s: uniquenamed nao respondeu (o nome pode continuar reservado)", r.second.c_str());
		if (faction) {
			OStream fa;
			fa.i32(r.first).u8((uint8_t)zone).u32(faction);
			if (!gnet_rpc(29500, 4811, fa.b, ignored)) WARN("  %s: gfactiond nao respondeu (a faccao atualiza ao reiniciar)", r.second.c_str());
		}
		INFO("  personagem %s (roleid %d) apagado%s", r.second.c_str(), r.first, faction ? " e removido da faccao" : "");
		++ok;
	}
	if (roles.empty()) INFO("a conta nao tinha personagens");
	else INFO("%d de %d personagem(ns) apagado(s)", ok, (int)roles.size());

	// account record (gold, money, bans) and account warehouse (DelUser 3003):
	// only once nothing of the account is left can its userid be reused
	if (ok == (int)roles.size()) {
		OStream arg;
		arg.i32(acc.userid);
		std::string res;
		if (gnet_rpc(29400, 3003, arg.b, res) && res.size() >= 4 && IStream(res).i32() == 0) {
			g_accounts.free_id(acc.userid);
			INFO("dados da conta (gold, armazem da conta) apagados; o userid %d sera reutilizado apos reiniciar o servidor", acc.userid);
		} else WARN("nao foi possivel apagar os dados da conta no gamedbd; o userid %d nao sera reutilizado", acc.userid);
	} else WARN("algum personagem nao foi apagado; o userid %d nao sera reutilizado", acc.userid);
}

static void command(const std::string &line)
{
	std::vector<std::string> a = split_ws(line);
	if (a.empty()) return;
	std::string c = lower(a[0]);
	std::string err;
	if (c == "help" || c == "?") help();
	else if (c == "status") g_mgr.status();
	else if (c == "list") {
		auto v = g_auth.list_online();
		INFO("%d jogador(es) online", (int)v.size());
		time_t now = time(NULL);
		for (auto &p : v) {
			int mins = (int)((now - p.since) / 60);
			std::string role;
			if (p.roleid) {
				role = (p.role.empty() ? std::string("?") : p.role) + " (roleid " + std::to_string(p.roleid) + ")";
				std::string map = g_mgr.map_of_line(p.line);
				if (!map.empty()) map = g_mgr.map_label(map);
				if (!map.empty()) role += " entrou por " + map;
			} else role = "selecionando personagem";
			INFO("  %-16s userid %-6d %-15s %3dh%02d  %s", p.account.c_str(), p.userid, p.ip.c_str(), mins / 60, mins % 60, role.c_str());
		}
	}
	else if (c == "maps") {
		if (!g_mgr.gs_enabled) { ERR("o gs nao esta habilitado (sem dados do mundo em gamed\\config)"); return; }
		std::string filter = a.size() > 1 ? lower(a[1]) : std::string();
		auto all = g_mgr.maps();
		std::sort(all.begin(), all.end(), [](const Manager::MapInfo &x, const Manager::MapInfo &y) {
			// is2 < is10: letters first, then the number
			size_t i = x.inst.find_first_of("0123456789"), j = y.inst.find_first_of("0123456789");
			std::string px = x.inst.substr(0, i), py = y.inst.substr(0, j);
			if (px != py) return px < py;
			int nx = i == std::string::npos ? 0 : atoi(x.inst.c_str() + i), ny = j == std::string::npos ? 0 : atoi(y.inst.c_str() + j);
			return nx != ny ? nx < ny : x.inst < y.inst;
		});
		// "is05     105  Firecrag Grotto (19-People)", padded by characters (names may be UTF-8)
		auto cell = [](const Manager::MapInfo &mi, size_t width) {
			char head[32];
			snprintf(head, sizeof(head), "%-7s %4d  ", mi.inst.c_str(), mi.tag);
			std::wstring w = widen(head + (mi.name.empty() ? std::string("-") : mi.name));
			if (w.size() > width) w = w.substr(0, width - 1) + L"~";
			w.resize(width, L' ');
			return narrow(w);
		};
		std::vector<std::string> stopped, nodata;
		std::set<std::string> seen;
		int running = 0;
		for (auto &mi : all) {
			if (!seen.insert(mi.inst).second) continue;   // listed twice in gs.conf
			if (!filter.empty() && lower(mi.inst).find(filter) == std::string::npos && std::to_string(mi.tag) != filter &&
			    lower(mi.path).find(filter) == std::string::npos && lower(mi.name).find(filter) == std::string::npos) continue;
			Service *s = g_mgr.find(Manager::gs_service_name(mi.inst));
			bool on = s && g_mgr.alive(s);
			if (on) {
				if (!running++) logf("maps", C_GREEN, "rodando:");
				logf("maps", C_GREEN, "  %s pid %lu", cell(mi, 48).c_str(), s->pid);
			} else if (mi.data) stopped.push_back(cell(mi, 48));
			else nodata.push_back(cell(mi, 48));
		}
		auto rows = [](const char *title, int color, const std::vector<std::string> &v) {
			if (v.empty()) return;
			logf("maps", color, "%s (%d):", title, (int)v.size());
			for (size_t i = 0; i < v.size(); i += 2)
				logf("maps", color, "  %s%s", v[i].c_str(), i + 1 < v.size() ? v[i + 1].c_str() : "");
		};
		rows("parados", C_GRAY, stopped);
		if (!filter.empty()) rows("sem dados em gamed\\config (nao iniciam)", C_RED, nodata);
		INFO("%d rodando, %d parado(s) - use: start <mapa> / stop <mapa> / maps <filtro> (nomes em gamed\\maps.txt)",
		     running, (int)stopped.size());
	}
	else if (c == "accounts") {
		auto v = g_accounts.all();
		INFO("%d conta(s)", (int)v.size());
		for (auto &acc : v)
			INFO("  %-20s userid %-6d %-5s ultimo login: %s", acc.name.c_str(), acc.userid, acc.gm ? "[GM]" : "",
			     acc.last_login ? (format_when((time_t)acc.last_login) + " (" + acc.last_ip + ")").c_str() : "nunca");
	}
	else if (c == "backup") {
		CreateDirectoryW(widen(g_mgr.base + "\\backups").c_str(), NULL);
		char stamp[32];
		time_t now = time(NULL);
		strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", localtime(&now));
		std::string to = g_mgr.base + "\\backups\\accounts_" + stamp + ".db";
		if (g_accounts.backup(to, err)) INFO("backup das contas salvo em %s", to.c_str());
		else ERR("backup falhou: %s", err.c_str());
	}
	else if (c == "account" && a.size() >= 2) {
		std::string sub = lower(a[1]);
		if (sub == "create" && a.size() == 4) {
			if (g_accounts.create(a[2], a[3], g_props.getb("gm-on-create"), err)) {
				Account acc;
				g_accounts.find(a[2], acc);
				INFO("conta '%s' criada (userid %d)", a[2].c_str(), acc.userid);
			} else ERR("%s", err.c_str());
		} else if (sub == "passwd" && a.size() == 4) {
			if (g_accounts.set_password(a[2], a[3], err)) INFO("senha de '%s' alterada", a[2].c_str());
			else ERR("%s", err.c_str());
		} else if (sub == "delete" && a.size() == 3) {
			delete_account(a[2]);
		} else ERR("uso: account create|passwd <conta> <senha>  /  account delete <conta>");
	}
	else if ((c == "op" || c == "deop") && a.size() == 2) {
		if (g_accounts.set_gm(a[1], c == "op", err))
			INFO("'%s' %s GM (vale no proximo login)", a[1].c_str(), c == "op" ? "agora e" : "nao e mais");
		else ERR("%s", err.c_str());
	}
	else if (c == "give" && (a.size() == 3 || a.size() == 4)) give_item(a[1], a[2], a.size() == 4 ? a[3] : std::string());
	else if (c == "give") ERR("uso: give <id do personagem> <id do item> [quantidade]");
	else if (c == "unstuck" && a.size() == 2) unstuck_command(a[1]);
	else if (c == "unstuck") ERR("uso: unstuck <id do personagem> (o roleid aparece em: list)");
	else if (c == "gold" && a.size() == 3) give_gold(a[1], a[2]);
	else if (c == "gold") ERR("uso: gold <conta ou userid> <quantidade> (ex: gold dolan 1000)");
	else if (c == "exp") event_command(g_exp_event, a);
	else if (c == "drop") event_command(g_drop_event, a);
	else if (c == "kick" && a.size() == 2) {
		if (g_auth.kick(a[1])) INFO("'%s' derrubado", a[1].c_str());
		else ERR("'%s' nao esta online", a[1].c_str());
	}
	else if ((c == "restart" || c == "start" || c == "stop") && a.size() >= 2) {
		for (size_t i = 1; i < a.size(); ++i) {
			// a service (gdeliveryd, gs-is61...) or a map from gs.conf (is61, 161...)
			Service *s = g_mgr.find(a[i]);
			if (!s && g_mgr.gs_enabled) {
				std::string inst = g_mgr.resolve_instance(a[i]);
				if (!inst.empty()) s = c == "stop" ? g_mgr.find(Manager::gs_service_name(inst)) : g_mgr.add_gs(inst);
				else { ERR("servico ou mapa desconhecido: %s (veja: status, maps)", a[i].c_str()); continue; }
				if (!s) { ERR("o mapa %s nao esta rodando", inst.c_str()); continue; }
			}
			if (!s) { ERR("servico desconhecido: %s", a[i].c_str()); continue; }
			bool is_map = s->exe == "gs.exe" && !s->args.empty();
			std::string label = is_map ? g_mgr.map_label(s->args[0]) : s->name;   // "is05 (Firecrag Grotto ...)"
			if (c == "stop" && !g_mgr.alive(s)) { INFO("%s ja esta parado", label.c_str()); s->wanted = false; continue; }
			if (c != "start") {
				if (is_map && g_mgr.alive(s)) WARN("jogadores em %s serao desconectados", label.c_str());
				g_mgr.stop_one(s);
			}
			if (c == "stop") continue;
			if (c == "start" && g_mgr.alive(s)) { INFO("%s ja esta rodando", label.c_str()); continue; }
			if (g_mgr.start_one(s) && is_map) INFO("%s iniciado (o mapa leva alguns segundos para carregar)", label.c_str());
		}
	}
	else if (c == "start") g_mgr.start_all();
	else if (c == "stop") g_mgr.stop_all();
	else if (c == "exit" || c == "quit" || c == "end") {
		g_mgr.quit = true;
	}
	else ERR("comando desconhecido: %s (digite help)", a[0].c_str());
}

int main()
{
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleCP(CP_UTF8);
	WSADATA wsa;
	WSAStartup(MAKEWORD(2, 2), &wsa);

	g_mgr.base = exe_dir();
	SetCurrentDirectoryW(widen(g_mgr.base).c_str());
	g_log.open(g_mgr.base + "\\logs");

	bool existed = g_props.load(g_mgr.base + "\\server.properties");
	g_log.debug = g_props.getb("debug");
	SetConsoleTitleW(widen("pwserver - " + g_props.get("server-name")).c_str());
	INFO("pwserver %s - %s", PWSERVER_VERSION, g_props.get("server-name").c_str());
	if (!existed) INFO("server.properties criado com os valores padrao");

	{
		std::string dbp = g_props.get("accounts-db");
		if (dbp.empty()) dbp = "accounts.db";
		if (!(dbp.size() > 1 && (dbp[1] == ':' || dbp[0] == '\\' || dbp[0] == '/'))) dbp = g_mgr.base + "\\" + dbp;
		if (!g_accounts.load(dbp, g_mgr.base + "\\accounts.txt")) {
			ERR("sem o banco de contas o servidor nao pode autenticar; pressione Enter para sair");
			std::string dummy;
			std::getline(std::cin, dummy);
			return 1;
		}
	}
	if (g_accounts.all().empty())
		WARN("nenhuma conta cadastrada - crie uma com: account create <conta> <senha>");

	if (!g_mgr.setup()) {
		ERR("configuracao falhou; pressione Enter para sair");
		std::string dummy;
		std::getline(std::cin, dummy);
		return 1;
	}
	SetConsoleCtrlHandler(on_ctrl, TRUE);

	if (!port_free(g_props.geti("link-port"), g_props.get("link-bind-address").c_str()))
		WARN("a porta %d ja esta em uso - outro servidor esta rodando?", g_props.geti("link-port"));

	if (!g_auth.start(g_props.geti("auth-port"))) return 1;
	g_mgr.watchdog = std::thread(&Manager::watch, &g_mgr);
	g_mgr.follower = std::thread(&Manager::follow_formatlog, &g_mgr);
	std::thread(events_loop).detach();

	std::thread starter([] { g_mgr.start_all(); });
	starter.detach();
	INFO("digite help para ver os comandos");

	std::string line;
	while (!g_mgr.quit && std::getline(std::cin, line)) {
		if (g_mgr.quit) break;
		command(trim(line));
	}
	shutdown_all();
	if (g_mgr.watchdog.joinable()) g_mgr.watchdog.join();
	if (g_mgr.follower.joinable()) g_mgr.follower.join();
	return 0;
}
