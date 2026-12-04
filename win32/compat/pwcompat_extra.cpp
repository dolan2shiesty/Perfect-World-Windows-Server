/*
 * pwcompat_extra.cpp - syslog, PCRE1-on-PCRE2, getrusage/rlimit and pwd shims
 */
#include "pwcompat.h"
#include "../include/syslog.h"
#include "../include/pcre.h"
#include "../include/sys/resource.h"
#include "../include/pwd.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define PCRE2_CODE_UNIT_WIDTH 8
#define PCRE2_STATIC
#include <pcre2.h>

extern "C" {

/* ---------------------------------------------------------------- syslog */
static char g_ident[64] = "pwserver";
static int g_logmask = 0xff;
static int g_logopt = 0;
static SRWLOCK g_loglock = SRWLOCK_INIT;

void openlog(const char *ident, int option, int facility)
{
	(void)facility;
	if (ident) { strncpy(g_ident, ident, sizeof(g_ident) - 1); g_ident[sizeof(g_ident) - 1] = 0; }
	g_logopt = option;
}

void closelog(void) {}
int setlogmask(int mask) { int old = g_logmask; if (mask) g_logmask = mask; return old; }

void vsyslog(int priority, const char *fmt, va_list ap)
{
	if (!(g_logmask & LOG_MASK(LOG_PRI(priority)))) return;
	static const char *lv[] = { "EMERG", "ALERT", "CRIT", "ERR", "WARN", "NOTICE", "INFO", "DEBUG" };
	char msg[8192];
	vsnprintf(msg, sizeof(msg), fmt, ap);
	size_t l = strlen(msg);
	while (l && (msg[l - 1] == '\n' || msg[l - 1] == '\r')) msg[--l] = 0;
	time_t t = time(NULL);
	struct tm tmv;
	localtime_s(&tmv, &t);
	AcquireSRWLockExclusive(&g_loglock);
	fprintf(stderr, "%04d-%02d-%02d %02d:%02d:%02d [%s] %s: %s\n",
		tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec,
		lv[LOG_PRI(priority)], g_ident, msg);
	fflush(stderr);
	ReleaseSRWLockExclusive(&g_loglock);
}

void syslog(int priority, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vsyslog(priority, fmt, ap);
	va_end(ap);
}

/* ------------------------------------------------------------------ pcre */
struct pw_pcre { pcre2_code *code; };

pcre *pcre_compile(const char *pattern, int options, const char **errptr, int *erroffset, const unsigned char *tableptr)
{
	(void)tableptr;
	uint32_t o = 0;
	if (options & PCRE_CASELESS)  o |= PCRE2_CASELESS;
	if (options & PCRE_MULTILINE) o |= PCRE2_MULTILINE;
	if (options & PCRE_DOTALL)    o |= PCRE2_DOTALL;
	if (options & PCRE_EXTENDED)  o |= PCRE2_EXTENDED;
	if (options & PCRE_ANCHORED)  o |= PCRE2_ANCHORED;
	if (options & PCRE_UTF8)      o |= PCRE2_UTF;
	if (options & PCRE_NO_UTF8_CHECK) o |= PCRE2_NO_UTF_CHECK;
	int ec = 0;
	PCRE2_SIZE eo = 0;
	pcre2_code *c = pcre2_compile((PCRE2_SPTR)pattern, PCRE2_ZERO_TERMINATED, o, &ec, &eo, NULL);
	if (!c) {
		static thread_local char buf[256];
		pcre2_get_error_message(ec, (PCRE2_UCHAR *)buf, sizeof(buf));
		if (errptr) *errptr = buf;
		if (erroffset) *erroffset = (int)eo;
		return NULL;
	}
	pw_pcre *p = new pw_pcre;
	p->code = c;
	return p;
}

int pcre_exec(const pcre *code, const pcre_extra *extra, const char *subject, int length, int startoffset, int options, int *ovector, int ovecsize)
{
	(void)extra;
	if (!code) return -2;
	uint32_t o = 0;
	if (options & PCRE_NO_UTF8_CHECK) o |= PCRE2_NO_UTF_CHECK;
	if (options & PCRE_ANCHORED) o |= PCRE2_ANCHORED;
	pcre2_match_data *md = pcre2_match_data_create_from_pattern(code->code, NULL);
	int rc = pcre2_match(code->code, (PCRE2_SPTR)subject, (PCRE2_SIZE)length, (PCRE2_SIZE)startoffset, o, md, NULL);
	if (rc > 0 && ovector && ovecsize > 0) {
		PCRE2_SIZE *ov = pcre2_get_ovector_pointer(md);
		int pairs = ovecsize / 3;
		if (rc < pairs) pairs = rc;
		for (int i = 0; i < pairs; ++i) { ovector[2 * i] = (int)ov[2 * i]; ovector[2 * i + 1] = (int)ov[2 * i + 1]; }
	}
	pcre2_match_data_free(md);
	if (rc == PCRE2_ERROR_NOMATCH) return PCRE_ERROR_NOMATCH;
	return rc;
}

void pcre_free_pw(void *p)
{
	pw_pcre *c = (pw_pcre *)p;
	if (!c) return;
	pcre2_code_free(c->code);
	delete c;
}

/* --------------------------------------------------------------- rlimit */
int getrlimit(int resource, struct rlimit *rlim)
{
	switch (resource) {
	case RLIMIT_NOFILE: rlim->rlim_cur = rlim->rlim_max = 8192; break;
	case RLIMIT_STACK:  rlim->rlim_cur = rlim->rlim_max = 8 * 1024 * 1024; break;
	default:            rlim->rlim_cur = rlim->rlim_max = RLIM_INFINITY; break;
	}
	return 0;
}
int setrlimit(int resource, const struct rlimit *rlim) { (void)resource; (void)rlim; return 0; }

static void ft2tv(const FILETIME &ft, struct timeval *tv)
{
	unsigned long long v = ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime; /* 100ns */
	tv->tv_sec = (long)(v / 10000000ULL);
	tv->tv_usec = (long)((v % 10000000ULL) / 10);
}

int getrusage(int who, struct rusage *u)
{
	memset(u, 0, sizeof(*u));
	FILETIME c, e, k, us;
	BOOL ok = (who == RUSAGE_THREAD) ? GetThreadTimes(GetCurrentThread(), &c, &e, &k, &us)
	                                 : GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &us);
	if (!ok) return -1;
	ft2tv(us, &u->ru_utime);
	ft2tv(k, &u->ru_stime);
	PROCESS_MEMORY_COUNTERS pmc;
	if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
		u->ru_maxrss = (long)(pmc.PeakWorkingSetSize / 1024);
	return 0;
}
int getpriority(int which, int who) { (void)which; (void)who; return 0; }
int setpriority(int which, int who, int prio) { (void)which; (void)who; (void)prio; return 0; }

/* ------------------------------------------------------------------ pwd */
static struct passwd g_pw = { (char *)"pwserver", (char *)"x", 0, 0, (char *)"", (char *)".", (char *)"" };
struct passwd *getpwnam(const char *name) { (void)name; return &g_pw; }
struct passwd *getpwuid(int uid) { (void)uid; return &g_pw; }

} /* extern "C" */


/* ------------------------------------------------------------ iconv names */
/* glibc aliases used by the server -> GNU libiconv names. glibc's unsuffixed
 * UCS2/UCS4 are host byte order, i.e. little endian on x86. */
static const char *pw_iconv_name(const char *n, char *buf, size_t bufsz)
{
	static const struct { const char *glibc, *libiconv; } map[] = {
		{ "UTF8", "UTF-8" },   { "UTF16", "UTF-16LE" }, { "UTF-16", "UTF-16LE" },
		{ "UCS2", "UCS-2LE" }, { "UCS-2", "UCS-2LE" },
		{ "UCS4", "UCS-4LE" }, { "UCS-4", "UCS-4LE" },
		{ "UTF32", "UTF-32LE" }, { "UTF-32", "UTF-32LE" },
	};
	if (!n) return n;
	/* keep any //TRANSLIT or //IGNORE suffix */
	const char *suffix = strstr(n, "//");
	size_t len = suffix ? (size_t)(suffix - n) : strlen(n);
	for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); ++i) {
		if (strlen(map[i].glibc) == len && strncasecmp(n, map[i].glibc, len) == 0) {
			snprintf(buf, bufsz, "%s%s", map[i].libiconv, suffix ? suffix : "");
			return buf;
		}
	}
	return n;
}

extern "C" iconv_t pw_iconv_open(const char *tocode, const char *fromcode)
{
	char tb[64], fb[64];
	return libiconv_open(pw_iconv_name(tocode, tb, sizeof(tb)), pw_iconv_name(fromcode, fb, sizeof(fb)));
}


/* ------------------------------------------------------------ system() */
#include <string>
#include <vector>

static std::vector<std::string> pw_split_args(const char *s)
{
	std::vector<std::string> v;
	std::string cur; bool in = false; char q = 0;
	for (; *s; ++s) {
		char c = *s;
		if (q) { if (c == q) q = 0; else cur += c; continue; }
		if (c == '\'' || c == '"') { q = c; in = true; continue; }
		if (c == ' ' || c == '\t') { if (in) { v.push_back(cur); cur.clear(); in = false; } continue; }
		cur += c; in = true;
	}
	if (in) v.push_back(cur);
	return v;
}

static bool pw_is_dir(const std::string &p)
{
	DWORD a = GetFileAttributesA(p.c_str());
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static std::string pw_base(const std::string &p)
{
	size_t i = p.find_last_of("/\\");
	return i == std::string::npos ? p : p.substr(i + 1);
}

static std::string pw_dir(const std::string &p)
{
	size_t i = p.find_last_of("/\\");
	return i == std::string::npos ? std::string() : p.substr(0, i + 1);
}

static void pw_mkdirs(const std::string &p)
{
	for (size_t i = 1; i <= p.size(); ++i)
		if (i == p.size() || p[i] == '/' || p[i] == '\\')
			CreateDirectoryA(p.substr(0, i).c_str(), NULL);
}

/* returns -1 when the command is not one we handle natively */
static int pw_native_command(const char *command)
{
	std::vector<std::string> a = pw_split_args(command);
	if (a.empty()) return -1;
	/* shell syntax we do not emulate */
	if (strpbrk(command, "|;&<>`$")) return -1;
	std::string prog = a[0];
	if (prog.compare(0, 5, "/bin/") == 0) prog = prog.substr(5);
	else if (prog.compare(0, 9, "/usr/bin/") == 0) prog = prog.substr(9);
	std::vector<std::string> args;
	bool parents = false;
	for (size_t i = 1; i < a.size(); ++i) {
		if (a[i].size() > 1 && a[i][0] == '-') { if (a[i].find('p') != std::string::npos) parents = true; continue; }
		args.push_back(a[i]);
	}
	if (prog == "cp" || prog == "mv") {
		if (args.size() != 2) return -1;
		std::string dst = args[1];
		if (pw_is_dir(dst)) dst += "/" + pw_base(args[0]);
		BOOL ok = prog == "cp"
			? CopyFileA(args[0].c_str(), dst.c_str(), FALSE)
			: MoveFileExA(args[0].c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED);
		return ok ? 0 : 1;
	}
	if (prog == "rm") {
		for (size_t i = 0; i < args.size(); ++i) {
			WIN32_FIND_DATAA fd;
			HANDLE h = FindFirstFileA(args[i].c_str(), &fd);
			if (h == INVALID_HANDLE_VALUE) continue;          /* rm -f: missing is fine */
			std::string dir = pw_dir(args[i]);
			do {
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
					DeleteFileA((dir + fd.cFileName).c_str());
			} while (FindNextFileA(h, &fd));
			FindClose(h);
		}
		return 0;
	}
	if (prog == "touch") {
		for (size_t i = 0; i < args.size(); ++i) {
			HANDLE h = CreateFileA(args[i].c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
			                       NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
			if (h == INVALID_HANDLE_VALUE) return 1;
			FILETIME ft; GetSystemTimeAsFileTime(&ft);
			SetFileTime(h, NULL, &ft, &ft);
			CloseHandle(h);
		}
		return 0;
	}
	if (prog == "mkdir") {
		for (size_t i = 0; i < args.size(); ++i) {
			if (parents) pw_mkdirs(args[i]);
			else if (!CreateDirectoryA(args[i].c_str(), NULL)) return 1;
		}
		return 0;
	}
	return -1;
}

extern "C" int pw_system(const char *command)
{
	if (!command) return (system)(NULL);
	int r = pw_native_command(command);
	if (r >= 0) return r;
	return (system)(command);
}
