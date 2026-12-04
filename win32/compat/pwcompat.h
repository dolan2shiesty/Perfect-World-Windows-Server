/*
 * pwcompat.h - POSIX compatibility layer for building the PW server natively
 * on Windows with MSYS2 MinGW-w64 (i686).
 *
 * Force-included into every translation unit (-include pwcompat.h).
 * Deliberately does NOT include <windows.h>: only the socket shim headers
 * (sys/socket.h, netinet/in.h, ...) pull in winsock.
 *
 * Design notes
 *  - The server is compiled with -UWIN32: every "#ifdef WIN32" block in this
 *    code base belongs to the Windows *client*, the server must take the
 *    Linux paths. _WIN32 stays defined for system headers and this layer.
 *  - close()/read()/write() are re-implemented in pwcompat.cpp so they work on
 *    both CRT file descriptors and winsock sockets (pipe() returns a socket
 *    pair). Defining them in an object file overrides libmoldname's aliases.
 */
#ifndef PW_WIN32_COMPAT_H
#define PW_WIN32_COMPAT_H

#if defined(_WIN32)

#ifdef WIN32
#undef WIN32
#endif

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#ifndef _POSIX_THREAD_SAFE_FUNCTIONS
#define _POSIX_THREAD_SAFE_FUNCTIONS 200112L  /* localtime_r & co */
#endif

#include <assert.h>
/* NTFS is case-insensitive: when a project dir holding ASSERT.h (cgame/libcommon,
 * cskill/header/include, cnet/gamed/header/include) is on the -I path, the
 * <assert.h> above resolves to that file instead of the CRT one and the
 * standard assert() is never defined. Provide it the same way MinGW does. */
#ifndef assert
# ifdef NDEBUG
#  define assert(_E) ((void)0)
# else
#  ifdef __cplusplus
extern "C" {
#  endif
__declspec(dllimport) void __cdecl _assert(const char *_Message, const char *_File, unsigned _Line);
#  ifdef __cplusplus
}
#  endif
#  define assert(_E) (__builtin_expect(!!(_E), 1) ? (void)0 : _assert(#_E, __FILE__, __LINE__))
# endif
#endif
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <errno.h>
#include <io.h>
#include <process.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <sys/time.h>
#include <pthread.h>
#include <dirent.h>
#include <direct.h>
#include <sys/stat.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- types --------------------------------------------------------- */
#ifndef _UID_T_DEFINED_PW
#define _UID_T_DEFINED_PW
typedef int uid_t;
typedef int gid_t;
#endif
typedef long long loff_t;
typedef unsigned int u_int32_t;
typedef unsigned short u_int16_t;
typedef unsigned char u_int8_t;
typedef unsigned long long u_int64_t;
typedef char *caddr_t;

/* ---- fcntl --------------------------------------------------------- */
#ifndef F_GETFD
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define F_GETLK 5
#define F_SETLK 6
#define F_SETLKW 7
#endif
#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x4000
#endif
#ifndef O_NDELAY
#define O_NDELAY O_NONBLOCK
#endif
#ifndef O_SYNC
#define O_SYNC 0
#endif
#ifndef O_NOCTTY
#define O_NOCTTY 0
#endif
#ifndef O_LARGEFILE
#define O_LARGEFILE 0
#endif
#ifndef O_DIRECT
#define O_DIRECT 0
#endif
int fcntl(int fd, int cmd, ...);

/* ---- fd / socket unification -------------------------------------- */
int pw_is_socket(int fd);
int pipe(int fds[2]);
int socketpair_pw(int fds[2]);
int fsync(int fd);
int fdatasync(int fd);

ssize_t pread(int fd, void *buf, size_t count, off_t offset);
ssize_t pwrite(int fd, const void *buf, size_t count, off_t offset);
ssize_t pread64(int fd, void *buf, size_t count, long long offset);
ssize_t pwrite64(int fd, const void *buf, size_t count, long long offset);
int scandir(const char *dir, struct dirent ***namelist,
            int (*filter)(const struct dirent *),
            int (*compar)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **a, const struct dirent **b);
long pw_tm_gmtoff(const struct tm *tm);   /* replacement for tm->tm_gmtoff */
#define PW_TM_GMTOFF(tmv) pw_tm_gmtoff(&(tmv))

/* ---- signals ------------------------------------------------------- */
#ifndef SIGHUP
#define SIGHUP   1
#endif
#ifndef SIGQUIT
#define SIGQUIT  3
#endif
#ifndef SIGTRAP
#define SIGTRAP  5
#endif
#ifndef SIGBUS
#define SIGBUS   7
#endif
#ifndef SIGKILL
#define SIGKILL  9
#endif
#ifndef SIGUSR1
#define SIGUSR1 10
#endif
#ifndef SIGUSR2
#define SIGUSR2 12
#endif
#ifndef SIGPIPE
#define SIGPIPE 13
#endif
#ifndef SIGALRM
#define SIGALRM 14
#endif
#ifndef SIGCHLD
#define SIGCHLD 17
#endif
#ifndef SIGCONT
#define SIGCONT 18
#endif
#ifndef SIGSTOP
#define SIGSTOP 19
#endif
#ifndef SIGTSTP
#define SIGTSTP 20
#endif
#ifndef SIGTTIN
#define SIGTTIN 35
#endif
#ifndef SIGTTOU
#define SIGTTOU 36
#endif
#ifndef SIGXCPU
#define SIGXCPU 24
#endif
#ifndef SIGXFSZ
#define SIGXFSZ 25
#endif
#ifndef SIGVTALRM
#define SIGVTALRM 26
#endif
#ifndef SIGPROF
#define SIGPROF 27
#endif
#ifndef SIGSYS
#define SIGSYS 31
#endif
#ifndef NSIG_PW
#define NSIG_PW 64
#endif

typedef unsigned long long sigset_t;
#ifndef SA_RESTART
#define SA_RESTART   0x10000000
#define SA_NODEFER   0x40000000
#define SA_RESETHAND 0x80000000
#define SA_SIGINFO   4
#define SA_NOCLDSTOP 1
#endif
#define SIG_BLOCK   0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2

typedef struct { int si_signo; int si_code; int si_errno; void *si_addr; int si_pid; int si_uid; int si_status; } siginfo_t;
struct sigaction {
	void (*sa_handler)(int);
	void (*sa_sigaction)(int, siginfo_t *, void *);
	sigset_t sa_mask;
	int sa_flags;
};
int sigemptyset(sigset_t *set);
int sigfillset(sigset_t *set);
int sigaddset(sigset_t *set, int sig);
int sigdelset(sigset_t *set, int sig);
int sigismember(const sigset_t *set, int sig);
int sigaction(int sig, const struct sigaction *act, struct sigaction *oact);
int sigprocmask(int how, const sigset_t *set, sigset_t *oset);
int pthread_sigmask_pw(int how, const sigset_t *set, sigset_t *oset);
#ifndef pthread_sigmask
#define pthread_sigmask pthread_sigmask_pw
#endif
int sigwait_pw(const sigset_t *set, int *sig);
#define sigwait sigwait_pw
int kill(pid_t pid, int sig);
int sigsuspend(const sigset_t *mask);
int sigpending(sigset_t *set);
typedef void (*pw_sighandler_t)(int);
pw_sighandler_t pw_signal(int sig, pw_sighandler_t h);
#define signal pw_signal
int pw_raise_async(int sig);   /* queue an emulated signal (SIGALRM, SIGUSR1, SIGHUP...) */

/* setitimer: a background thread raises SIGALRM */
#ifndef ITIMER_REAL
#define ITIMER_REAL    0
#define ITIMER_VIRTUAL 1
#define ITIMER_PROF    2
struct itimerval { struct timeval it_interval; struct timeval it_value; };
#endif
int setitimer(int which, const struct itimerval *nv, struct itimerval *ov);
int getitimer(int which, struct itimerval *cur);
int pw_itimer_interval_ms(void);  /* 0 when no timer is armed */
unsigned int alarm(unsigned int seconds);
int pause(void);

/* ---- processes / users -------------------------------------------- */
pid_t fork(void);
pid_t getppid(void);
pid_t setsid(void);
uid_t getuid(void);
uid_t geteuid(void);
gid_t getgid(void);
gid_t getegid(void);
int setuid(uid_t);
int setgid(gid_t);
int daemon(int nochdir, int noclose);
pid_t waitpid(pid_t pid, int *status, int options);
pid_t wait(int *status);
#ifndef WNOHANG
#define WNOHANG 1
#endif
#define WIFEXITED(s)   (((s) & 0x7f) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xff)
#define WIFSIGNALED(s) (((s) & 0x7f) != 0)
#define WTERMSIG(s)    ((s) & 0x7f)
int nice(int inc);
long sysconf(int name);
#define _SC_NPROCESSORS_ONLN 84
#define _SC_NPROCESSORS_CONF 83
#define _SC_PAGESIZE 30
#define _SC_PAGE_SIZE _SC_PAGESIZE
#define _SC_CLK_TCK 2
#define _SC_OPEN_MAX 4
int getpagesize(void);
pid_t gettid_pw(void);

/* ---- time ---------------------------------------------------------- */
time_t timegm(struct tm *tm);
#ifndef CLOCK_REALTIME
#define CLOCK_REALTIME 0
#define CLOCK_MONOTONIC 1
#endif
unsigned int sleep_pw(unsigned int seconds);

/* ---- strings ------------------------------------------------------- */
char *strsep(char **stringp, const char *delim);
char *strcasestr(const char *haystack, const char *needle);
size_t strnlen_pw(const char *s, size_t maxlen);
void *memrchr(const void *s, int c, size_t n);
void *mempcpy(void *dst, const void *src, size_t n);
char *stpcpy(char *dst, const char *src);
int vasprintf(char **strp, const char *fmt, va_list ap);
int asprintf(char **strp, const char *fmt, ...);
#define bzero(p, n) memset((p), 0, (n))
#define bcopy(s, d, n) memmove((d), (s), (n))

/* ---- misc libc ----------------------------------------------------- */
long random(void);
void srandom(unsigned int seed);
#ifndef rand_r
int rand_r(unsigned int *seed);
#endif
double drand48(void);
long lrand48(void);
void srand48(long seed);
int setenv(const char *name, const char *value, int overwrite);
int unsetenv(const char *name);
char *realpath(const char *path, char *resolved);
int mkstemp(char *tmpl);
int link(const char *oldpath, const char *newpath);
int symlink(const char *oldpath, const char *newpath);
ssize_t readlink(const char *path, char *buf, size_t size);
int lstat_pw(const char *path, struct stat *buf);
#define lstat(p, b) stat((p), (b))
int truncate_pw(const char *path, off_t len);
int getdtablesize(void);
int sched_getcpu(void);
void sync(void);

#ifndef MAP_FAILED
#define PROT_NONE  0
#define PROT_READ  1
#define PROT_WRITE 2
#define PROT_EXEC  4
#define MAP_SHARED  1
#define MAP_PRIVATE 2
#define MAP_ANONYMOUS 0x20
#define MAP_ANON MAP_ANONYMOUS
#define MAP_FIXED 0x10
#define MAP_NORESERVE 0
#define MAP_POPULATE 0
#define MAP_FAILED ((void *)-1)
#define MS_ASYNC 1
#define MS_SYNC 4
#define MS_INVALIDATE 2
#endif
void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off);
int munmap(void *addr, size_t len);
int msync(void *addr, size_t len, int flags);
int mprotect(void *addr, size_t len, int prot);
int mlock(const void *addr, size_t len);
int munlock(const void *addr, size_t len);

/* gcc/glibc helpers occasionally referenced */
#ifndef __THROW
#define __THROW
#endif
#ifndef __BEGIN_DECLS
#ifdef __cplusplus
#define __BEGIN_DECLS extern "C" {
#define __END_DECLS }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif
#endif

static inline void setlinebuf(FILE *f) { setvbuf(f, NULL, _IONBF, 0); }

#ifdef __cplusplus
}
/* POSIX mkdir(path, mode) next to MSVCRT's mkdir(path) */
static inline int mkdir(const char *path, int mode) { (void)mode; return _mkdir(path); }
#endif

/* glibc iconv accepts names GNU libiconv does not ("UTF8", "UCS2", ...).
 * Route every iconv_open through a name normaliser (pwcompat_extra.cpp). */
#ifndef PW_NO_ICONV_SHIM  /* MSYS2 iconv.h is not valid GBK input (-finput-charset=GBK targets) */
#include <iconv.h>
#ifdef __cplusplus
extern "C" {
#endif
iconv_t pw_iconv_open(const char *tocode, const char *fromcode);
#ifdef __cplusplus
}
#endif
#undef iconv_open
#define iconv_open pw_iconv_open
#endif /* PW_NO_ICONV_SHIM */

/* system("/bin/cp -f a b") & co: the server shells out to coreutils. Simple
 * cp/mv/rm/touch/mkdir commands run natively, anything else goes to cmd.exe. */
#ifdef __cplusplus
extern "C" {
#endif
int pw_system(const char *command);
#ifdef __cplusplus
}
#endif
#define system(cmd) pw_system(cmd)

#endif /* _WIN32 */
#endif /* PW_WIN32_COMPAT_H */
