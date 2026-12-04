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
