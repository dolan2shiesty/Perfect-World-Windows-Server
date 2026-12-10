/*
 * pwcompat.cpp - implementation of the POSIX compatibility layer (see
 * pwcompat.h / pw_winsock.h). Linked into every server executable.
 */
#include "pwcompat.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdarg.h>
#include <stdio.h>
#include <io.h>
#include <direct.h>
#include <set>
/* NOTE: this file talks to the real Winsock; it must not include
 * win32/include/pw_winsock.h. The structures below mirror the ones declared
 * there (same layout). */
struct pw_iovec { void *iov_base; size_t iov_len; };
struct pw_ifreq {
	char ifr_name[16];
	union { struct sockaddr ifru_addr; struct sockaddr ifru_netmask; struct sockaddr ifru_hwaddr; short ifru_flags; int ifru_ivalue; } ifr_ifru;
};
struct pw_ifconf { int ifc_len; union { char *ifcu_buf; pw_ifreq *ifcu_req; } ifc_ifcu; };
struct pw_linger { int l_onoff; int l_linger; };
#define PW_SIOCGIFCONF    0x8912
#define PW_SIOCGIFFLAGS   0x8913
#define PW_SIOCGIFADDR    0x8915
#define PW_SIOCGIFNETMASK 0x891b
#define PW_SIOCGIFHWADDR  0x8927
#define PW_IFF_UP 0x1
#define PW_IFF_LOOPBACK 0x8
#define PW_IFF_RUNNING 0x40
#define PW_TCP_CORK 0x7101
#define PW_TCP_QUICKACK 0x7102
#define PW_TCP_DEFER_ACCEPT 0x7103
#define PW_SO_REUSEPORT 0x7001

/* ======================================================================
 *  winsock bootstrap + socket registry
 * ====================================================================== */
namespace {

struct SocketRegistry {
	SRWLOCK lock;
	std::set<int> *fds;
	SocketRegistry() { InitializeSRWLock(&lock); fds = new std::set<int>; }
	void add(int s)  { AcquireSRWLockExclusive(&lock); fds->insert(s); ReleaseSRWLockExclusive(&lock); }
	void del(int s)  { AcquireSRWLockExclusive(&lock); fds->erase(s); ReleaseSRWLockExclusive(&lock); }
	bool has(int s)  { AcquireSRWLockShared(&lock); bool r = fds->count(s) != 0; ReleaseSRWLockShared(&lock); return r; }
};

SocketRegistry &registry()
{
	static SocketRegistry *r = new SocketRegistry();
	return *r;
}

struct WinsockInit {
	WinsockInit()
	{
		WSADATA wsa;
		WSAStartup(0x0202, &wsa);
		/* the server writes a lot of binary data through stdio */
		_set_fmode(_O_BINARY);
		/* under pwserver stdout is a pipe, which the CRT buffers in 4 KB blocks:
		 * printf output without an fflush() would reach the log late (with the
		 * wrong time) or never. Write each printf through at once instead. */
		if (GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) == FILE_TYPE_PIPE)
			setvbuf(stdout, NULL, _IONBF, 0);
		/* 1ms timer resolution: the game loop relies on short usleep()s */
		timeBeginPeriod_dyn();
	}
	static void timeBeginPeriod_dyn()
	{
		HMODULE h = LoadLibraryA("winmm.dll");
		if (h) {
			typedef UINT (WINAPI *fn_t)(UINT);
			fn_t f = (fn_t)(void *)GetProcAddress(h, "timeBeginPeriod");
			if (f) f(1);
		}
	}
};
WinsockInit __attribute__((init_priority(101))) g_winsock_init;

} // namespace

extern "C" {

int pw_errno_from_wsa(int e)
{
	switch (e) {
	case 0: return 0;
	case WSAEWOULDBLOCK:   return EAGAIN;
	case WSAEINPROGRESS:   return EINPROGRESS;
	case WSAEALREADY:      return EALREADY;
	case WSAEINTR:         return EINTR;
	case WSAEBADF:         return EBADF;
	case WSAEACCES:        return EACCES;
	case WSAEFAULT:        return EFAULT;
	case WSAEINVAL:        return EINVAL;
	case WSAEMFILE:        return EMFILE;
	case WSAENOTSOCK:      return ENOTSOCK;
	case WSAEMSGSIZE:      return EMSGSIZE;
	case WSAEADDRINUSE:    return EADDRINUSE;
	case WSAEADDRNOTAVAIL: return EADDRNOTAVAIL;
	case WSAENETDOWN:      return ENETDOWN;
	case WSAENETUNREACH:   return ENETUNREACH;
	case WSAECONNABORTED:  return ECONNABORTED;
	case WSAECONNRESET:    return ECONNRESET;
	case WSAENOBUFS:       return ENOBUFS;
	case WSAEISCONN:       return EISCONN;
	case WSAENOTCONN:      return ENOTCONN;
	case WSAESHUTDOWN:     return EPIPE;
	case WSAETIMEDOUT:     return ETIMEDOUT;
	case WSAECONNREFUSED:  return ECONNREFUSED;
	case WSAEHOSTUNREACH:  return EHOSTUNREACH;
	case WSAEAFNOSUPPORT:  return EAFNOSUPPORT;
	case WSAEPROTONOSUPPORT: return EPROTONOSUPPORT;
	case WSAEOPNOTSUPP:    return EOPNOTSUPP;
	default:               return EIO;
	}
}

static inline int set_errno_wsa() { errno = pw_errno_from_wsa(WSAGetLastError()); return -1; }

int pw_is_socket(int fd)
{
	if (fd < 0) return 0;
	return registry().has(fd) ? 1 : 0;
}

int pw_socket(int domain, int type, int protocol)
{
	SOCKET s = ::socket(domain, type, protocol);
	if (s == INVALID_SOCKET) return set_errno_wsa();
	/* do not leak sockets into child processes (pwserver.exe spawns them) */
	SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
	registry().add((int)s);
	return (int)s;
}

int pw_accept(int fd, struct sockaddr *addr, socklen_t *len)
{
	SOCKET s = ::accept((SOCKET)fd, addr, len);
	if (s == INVALID_SOCKET) return set_errno_wsa();
	SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
	registry().add((int)s);
	return (int)s;
}

int pw_connect(int s, const struct sockaddr *addr, socklen_t len)
{
	if (::connect((SOCKET)s, addr, len) == 0) return 0;
	int e = WSAGetLastError();
	if (e == WSAEWOULDBLOCK) { errno = EINPROGRESS; return -1; }
	errno = pw_errno_from_wsa(e);
	return -1;
}

int pw_bind(int s, const struct sockaddr *addr, socklen_t len)
{
	return ::bind((SOCKET)s, addr, len) == 0 ? 0 : set_errno_wsa();
}

int pw_listen(int s, int backlog)
{
	return ::listen((SOCKET)s, backlog) == 0 ? 0 : set_errno_wsa();
}

ssize_t pw_recv(int s, void *buf, size_t len, int flags)
{
	int r = ::recv((SOCKET)s, (char *)buf, (int)len, flags);
	return r == SOCKET_ERROR ? set_errno_wsa() : r;
}

ssize_t pw_send(int s, const void *buf, size_t len, int flags)
{
	int r = ::send((SOCKET)s, (const char *)buf, (int)len, flags);
	return r == SOCKET_ERROR ? set_errno_wsa() : r;
}

ssize_t pw_recvfrom(int s, void *buf, size_t len, int flags, struct sockaddr *from, socklen_t *fromlen)
{
	int r = ::recvfrom((SOCKET)s, (char *)buf, (int)len, flags, from, fromlen);
	if (r == SOCKET_ERROR) {
		/* UDP on Windows reports ICMP port unreachable as WSAECONNRESET */
		if (WSAGetLastError() == WSAECONNRESET) { errno = EAGAIN; return -1; }
		return set_errno_wsa();
	}
	return r;
}

ssize_t pw_sendto(int s, const void *buf, size_t len, int flags, const struct sockaddr *to, socklen_t tolen)
{
	int r = ::sendto((SOCKET)s, (const char *)buf, (int)len, flags, to, tolen);
	return r == SOCKET_ERROR ? set_errno_wsa() : r;
}

int pw_setsockopt(int s, int level, int name, const void *val, socklen_t len)
{
	if (level == SOL_SOCKET && name == SO_REUSEADDR) {
		/* Windows SO_REUSEADDR lets a second process steal the port;
		 * listening sockets are already reusable after TIME_WAIT. */
		return 0;
	}
	if (level == IPPROTO_TCP && (name == PW_TCP_CORK || name == PW_TCP_QUICKACK || name == PW_TCP_DEFER_ACCEPT))
		return 0;
	if (level == SOL_SOCKET && name == PW_SO_REUSEPORT)
		return 0;
	if (level == SOL_SOCKET && name == SO_LINGER && len >= (socklen_t)sizeof(pw_linger)) {
		const pw_linger *l = (const pw_linger *)val;
		struct linger wl;
		wl.l_onoff = (u_short)(l->l_onoff ? 1 : 0);
		wl.l_linger = (u_short)l->l_linger;
		return ::setsockopt((SOCKET)s, level, name, (const char *)&wl, sizeof(wl)) == 0 ? 0 : set_errno_wsa();
	}
	if (level == SOL_SOCKET && (name == SO_RCVTIMEO || name == SO_SNDTIMEO) && len >= (socklen_t)sizeof(struct timeval)) {
		const struct timeval *tv = (const struct timeval *)val;
		DWORD ms = (DWORD)(tv->tv_sec * 1000 + tv->tv_usec / 1000);
		return ::setsockopt((SOCKET)s, level, name, (const char *)&ms, sizeof(ms)) == 0 ? 0 : set_errno_wsa();
	}
	int r = ::setsockopt((SOCKET)s, level, name, (const char *)val, len);
	return r == 0 ? 0 : set_errno_wsa();
}

int pw_getsockopt(int s, int level, int name, void *val, socklen_t *len)
{
	int r = ::getsockopt((SOCKET)s, level, name, (char *)val, len);
	if (r != 0) return set_errno_wsa();
	if (level == SOL_SOCKET && name == SO_ERROR && val && *len >= (socklen_t)sizeof(int)) {
		int *e = (int *)val;
		*e = pw_errno_from_wsa(*e);
	}
	return 0;
}

int pw_shutdown(int s, int how)
{
	return ::shutdown((SOCKET)s, how) == 0 ? 0 : set_errno_wsa();
}

int pw_getsockname(int s, struct sockaddr *addr, socklen_t *len)
{
	return ::getsockname((SOCKET)s, addr, len) == 0 ? 0 : set_errno_wsa();
}

int pw_getpeername(int s, struct sockaddr *addr, socklen_t *len)
{
	return ::getpeername((SOCKET)s, addr, len) == 0 ? 0 : set_errno_wsa();
}

int pw_poll(struct pollfd *fds, unsigned long nfds, int timeout)
{
	/* On Linux SIGALRM interrupts poll(); here the interval timer cannot, so
	 * never sleep longer than one timer period (single-threaded daemons
	 * process their timers right after poll returns). */
	int tick = pw_itimer_interval_ms();
	if (tick > 0 && (timeout < 0 || timeout > tick)) timeout = tick;
	if (nfds == 0) {
		if (timeout < 0) timeout = INFINITE;
		Sleep((DWORD)timeout);
		return 0;
	}
	/* WSAPoll rejects flags it does not know about */
	for (unsigned long i = 0; i < nfds; ++i)
		fds[i].events &= (POLLIN | POLLOUT | POLLRDNORM | POLLWRNORM);
	int r = WSAPoll(fds, nfds, timeout);
	return r == SOCKET_ERROR ? set_errno_wsa() : r;
}

int pw_select(int nfds, fd_set *r, fd_set *w, fd_set *e, struct timeval *tv)
{
	(void)nfds;
	if ((!r || r->fd_count == 0) && (!w || w->fd_count == 0) && (!e || e->fd_count == 0)) {
		DWORD ms = tv ? (DWORD)(tv->tv_sec * 1000 + tv->tv_usec / 1000) : INFINITE;
		Sleep(ms);
		return 0;
	}
	int n = ::select(0, r, w, e, tv);
	return n == SOCKET_ERROR ? set_errno_wsa() : n;
}

static int fill_ifconf(pw_ifconf *ifc)
{
	ULONG size = 16 * 1024;
	IP_ADAPTER_ADDRESSES *aa = (IP_ADAPTER_ADDRESSES *)malloc(size);
	if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, aa, &size) == ERROR_BUFFER_OVERFLOW) {
		free(aa);
		aa = (IP_ADAPTER_ADDRESSES *)malloc(size);
		if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, aa, &size) != NO_ERROR) {
			free(aa);
			errno = EIO;
			return -1;
		}
	}
	int max = ifc->ifc_len / (int)sizeof(pw_ifreq);
	int n = 0, idx = 0;
	for (IP_ADAPTER_ADDRESSES *a = aa; a && n < max; a = a->Next) {
		if (a->OperStatus != IfOperStatusUp) continue;
		for (IP_ADAPTER_UNICAST_ADDRESS *u = a->FirstUnicastAddress; u && n < max; u = u->Next) {
			if (u->Address.lpSockaddr->sa_family != AF_INET) continue;
			pw_ifreq *r = &ifc->ifc_ifcu.ifcu_req[n++];
			memset(r, 0, sizeof(*r));
			if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) snprintf(r->ifr_name, 16, "lo");
			else snprintf(r->ifr_name, 16, "eth%d", idx++);
			memcpy(&r->ifr_ifru.ifru_addr, u->Address.lpSockaddr, sizeof(struct sockaddr_in));
		}
	}
	free(aa);
	ifc->ifc_len = n * (int)sizeof(pw_ifreq);
	return 0;
}

static int lookup_if(pw_ifreq *req)
{
	pw_ifreq buf[32];
	pw_ifconf ifc;
	ifc.ifc_len = sizeof(buf);
	ifc.ifc_ifcu.ifcu_req = buf;
	if (fill_ifconf(&ifc) != 0) return -1;
	for (int i = 0; i < ifc.ifc_len / (int)sizeof(pw_ifreq); ++i)
		if (strcmp(buf[i].ifr_name, req->ifr_name) == 0) { *req = buf[i]; return 0; }
	errno = ENODEV;
	return -1;
}

int pw_ioctl(int fd, unsigned long req, ...)
{
	va_list ap;
	va_start(ap, req);
	void *arg = va_arg(ap, void *);
	va_end(ap);
	switch (req) {
	case PW_SIOCGIFCONF:
		return fill_ifconf((pw_ifconf *)arg);
	case PW_SIOCGIFADDR:
		return lookup_if((pw_ifreq *)arg);
	case PW_SIOCGIFNETMASK: {
		pw_ifreq *r = (pw_ifreq *)arg;
		struct sockaddr_in *m = (struct sockaddr_in *)&r->ifr_ifru.ifru_netmask;
		memset(m, 0, sizeof(*m));
		m->sin_family = AF_INET;
		m->sin_addr.s_addr = htonl(0xffffff00);
		return 0;
	}
	case PW_SIOCGIFFLAGS: {
		pw_ifreq *r = (pw_ifreq *)arg;
		pw_ifreq tmp = *r;
		if (lookup_if(&tmp) != 0) return -1;
		r->ifr_ifru.ifru_flags = PW_IFF_UP | PW_IFF_RUNNING | (strcmp(r->ifr_name, "lo") == 0 ? PW_IFF_LOOPBACK : 0);
		return 0;
	}
	case PW_SIOCGIFHWADDR: {
		pw_ifreq *r = (pw_ifreq *)arg;
		memset(&r->ifr_ifru.ifru_hwaddr, 0, sizeof(r->ifr_ifru.ifru_hwaddr));
		return 0;
	}
	default: {
		u_long v = arg ? *(u_long *)arg : 0;
		if (::ioctlsocket((SOCKET)fd, (long)req, &v) != 0) return set_errno_wsa();
		if (arg) *(u_long *)arg = v;
		return 0;
	}
	}
}

ssize_t writev(int fd, const pw_iovec *iov, int iovcnt)
{
	if (pw_is_socket(fd)) {
		WSABUF bufs[64];
		if (iovcnt > 64) iovcnt = 64;
		for (int i = 0; i < iovcnt; ++i) { bufs[i].buf = (char *)iov[i].iov_base; bufs[i].len = (ULONG)iov[i].iov_len; }
		DWORD sent = 0;
		if (WSASend((SOCKET)fd, bufs, iovcnt, &sent, 0, NULL, NULL) != 0) return set_errno_wsa();
		return (ssize_t)sent;
	}
	ssize_t total = 0;
	for (int i = 0; i < iovcnt; ++i) {
		int r = _write(fd, iov[i].iov_base, (unsigned)iov[i].iov_len);
		if (r < 0) return total ? total : -1;
		total += r;
		if ((size_t)r < iov[i].iov_len) break;
	}
	return total;
}

ssize_t readv(int fd, const pw_iovec *iov, int iovcnt)
{
	ssize_t total = 0;
	for (int i = 0; i < iovcnt; ++i) {
		int r = pw_is_socket(fd) ? (int)pw_recv(fd, iov[i].iov_base, iov[i].iov_len, 0)
		                         : _read(fd, iov[i].iov_base, (unsigned)iov[i].iov_len);
		if (r < 0) return total ? total : -1;
		total += r;
		if ((size_t)r < iov[i].iov_len) break;
	}
	return total;
}

int inet_aton(const char *cp, struct in_addr *inp)
{
	unsigned long a = inet_addr(cp);
	if (a == INADDR_NONE && strcmp(cp, "255.255.255.255") != 0) return 0;
	if (inp) inp->s_addr = a;
	return 1;
}

/* ---- name resolution / address helpers ------------------------------ */
u_long pw_inet_addr(const char *cp) { return (u_long)::inet_addr(cp); }
char *pw_inet_ntoa(struct in_addr in)
{
	static thread_local char buf[INET_ADDRSTRLEN];
	const unsigned char *b = (const unsigned char *)&in;
	snprintf(buf, sizeof(buf), "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
	return buf;
}
int pw_inet_pton(int af, const char *src, void *dst) { return ::inet_pton(af, src, dst); }
const char *pw_inet_ntop(int af, const void *src, char *dst, socklen_t size) { return ::inet_ntop(af, (void *)src, dst, (size_t)size); }
struct hostent *pw_gethostbyname(const char *name)
{
	struct hostent *h = ::gethostbyname(name);
	if (!h) set_errno_wsa();
	return h;
}
struct hostent *pw_gethostbyaddr(const void *addr, socklen_t len, int type) { return ::gethostbyaddr((const char *)addr, len, type); }
int pw_getaddrinfo(const char *node, const char *service, const struct addrinfo *hints, struct addrinfo **res) { return ::getaddrinfo(node, service, hints, res); }
void pw_freeaddrinfo(struct addrinfo *res) { ::freeaddrinfo(res); }
const char *pw_gai_strerror(int e) { return gai_strerrorA(e); }
int pw_getnameinfo(const struct sockaddr *sa, socklen_t salen, char *host, socklen_t hostlen, char *serv, socklen_t servlen, int flags)
{
	return ::getnameinfo(sa, salen, host, (DWORD)hostlen, serv, (DWORD)servlen, flags);
}
int pw_gethostname(char *name, size_t len) { return ::gethostname(name, (int)len) == 0 ? 0 : set_errno_wsa(); }
struct servent *pw_getservbyname(const char *name, const char *proto) { return ::getservbyname(name, proto); }

/* loopback TCP pair: used for pipe() and socketpair() */
int socketpair(int domain, int type, int protocol, int sv[2])
{
	(void)domain; (void)type; (void)protocol;
	SOCKET l = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (l == INVALID_SOCKET) return set_errno_wsa();
	struct sockaddr_in a;
	memset(&a, 0, sizeof(a));
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	a.sin_port = 0;
	int alen = sizeof(a);
	SOCKET c = INVALID_SOCKET, s = INVALID_SOCKET;
	if (::bind(l, (struct sockaddr *)&a, sizeof(a)) != 0) goto fail;
	if (::getsockname(l, (struct sockaddr *)&a, &alen) != 0) goto fail;
	if (::listen(l, 1) != 0) goto fail;
	c = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (c == INVALID_SOCKET) goto fail;
	if (::connect(c, (struct sockaddr *)&a, sizeof(a)) != 0) goto fail;
	s = ::accept(l, NULL, NULL);
	if (s == INVALID_SOCKET) goto fail;
	::closesocket(l);
	{
		int one = 1;
		::setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
		::setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
	}
	SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
	SetHandleInformation((HANDLE)c, HANDLE_FLAG_INHERIT, 0);
	registry().add((int)s);
	registry().add((int)c);
	sv[0] = (int)s;
	sv[1] = (int)c;
	return 0;
fail:
	set_errno_wsa();
	if (c != INVALID_SOCKET) ::closesocket(c);
	::closesocket(l);
	return -1;
}

int socketpair_pw(int fds[2]) { return socketpair(AF_INET, SOCK_STREAM, 0, fds); }
int pipe(int fds[2]) { return socketpair(AF_INET, SOCK_STREAM, 0, fds); }

/* ---- CRT overrides: close/read/write must understand sockets --------- */
/* /dev/urandom and /dev/random: share/io/security.h (GNET::Random, used for
 * the KeyExchange nonces) and others read random bytes from them. Hand out a
 * pseudo descriptor whose reads come from the system CSPRNG. */
#define PW_RANDOM_FD 0x7ffffff1
extern "C" BOOLEAN WINAPI SystemFunction036(PVOID, ULONG);   /* RtlGenRandom */

int open(const char *path, int flags, ...)
{
	int mode = 0;
	if (flags & O_CREAT) {
		va_list ap;
		va_start(ap, flags);
		mode = va_arg(ap, int);
		va_end(ap);
	}
	if (path && (strcmp(path, "/dev/urandom") == 0 || strcmp(path, "/dev/random") == 0))
		return PW_RANDOM_FD;
	return _open(path, flags, mode);
}

int close(int fd)
{
	if (fd == PW_RANDOM_FD) return 0;
	if (pw_is_socket(fd)) {
		registry().del(fd);
		return ::closesocket((SOCKET)fd) == 0 ? 0 : set_errno_wsa();
	}
	return _close(fd);
}

/* dup() of a socket: share/io/activeio.h hands a connected socket to a new
 * StreamIO as dup(fd) and then closes the original. The CRT _dup() knows
 * nothing about SOCKETs (returns -1), which broke every outgoing connection.
 * WSADuplicateSocket gives a second handle to the same connection. */
int dup(int fd)
{
	if (!pw_is_socket(fd)) return _dup(fd);
	WSAPROTOCOL_INFOW pi;
	if (::WSADuplicateSocketW((SOCKET)fd, GetCurrentProcessId(), &pi) != 0) return set_errno_wsa();
	SOCKET s = ::WSASocketW(FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, FROM_PROTOCOL_INFO, &pi, 0, WSA_FLAG_OVERLAPPED);
	if (s == INVALID_SOCKET) return set_errno_wsa();
	SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
	registry().add((int)s);
	return (int)s;
}

int read(int fd, void *buf, unsigned int n)
{
	if (fd == PW_RANDOM_FD) return SystemFunction036(buf, n) ? (int)n : (errno = EIO, -1);
	if (pw_is_socket(fd)) return (int)pw_recv(fd, buf, n, 0);
	int r = _read(fd, buf, n);
	if (r < 0 && errno == EBADF && getenv("PW_NETDEBUG")) { void *bt[8]; int k = CaptureStackBackTrace(0, 8, bt, NULL); fprintf(stderr, "[pwcompat] read EBADF fd=%d bt:", fd); for (int q = 0; q < k; ++q) fprintf(stderr, " %lx", (unsigned long)((char *)bt[q] - (char *)GetModuleHandleA(NULL))); fprintf(stderr, "\n"); }
	return r;
}

int write(int fd, const void *buf, unsigned int n)
{
	if (pw_is_socket(fd)) return (int)pw_send(fd, buf, n, 0);
	int r = _write(fd, buf, n);
	if (r < 0 && errno == EBADF && getenv("PW_NETDEBUG")) fprintf(stderr, "[pwcompat] write EBADF fd=%d\n", fd);
	return r;
}

int fcntl(int fd, int cmd, ...)
{
	va_list ap;
	va_start(ap, cmd);
	long arg = va_arg(ap, long);
	va_end(ap);
	switch (cmd) {
	case F_GETFL:
	case F_GETFD:
		return 0;
	case F_SETFL:
		if (pw_is_socket(fd)) {
			u_long nb = (arg & O_NONBLOCK) ? 1 : 0;
			if (::ioctlsocket((SOCKET)fd, FIONBIO, &nb) != 0) return set_errno_wsa();
		}
		return 0;
	case F_SETFD:
		return 0;
	case F_SETLK:
	case F_SETLKW:
	case F_GETLK:
		return 0;
	default:
		errno = EINVAL;
		return -1;
	}
}

static ssize_t pw_pio(int fd, void *buf, size_t count, long long offset, bool wr)
{
	HANDLE h = (HANDLE)_get_osfhandle(fd);
	if (h == INVALID_HANDLE_VALUE) { errno = EBADF; return -1; }
	OVERLAPPED ov;
	memset(&ov, 0, sizeof(ov));
	ov.Offset = (DWORD)(offset & 0xffffffffULL);
	ov.OffsetHigh = (DWORD)((unsigned long long)offset >> 32);
	DWORD done = 0;
	BOOL ok = wr ? WriteFile(h, buf, (DWORD)count, &done, &ov) : ReadFile(h, buf, (DWORD)count, &done, &ov);
	if (!ok) {
		DWORD e = GetLastError();
		if (!wr && e == ERROR_HANDLE_EOF) return 0;
		errno = (e == ERROR_DISK_FULL) ? ENOSPC : EIO;
		return -1;
	}
	return (ssize_t)done;
}
ssize_t pread(int fd, void *buf, size_t count, off_t offset) { return pw_pio(fd, buf, count, (long long)offset, false); }
ssize_t pwrite(int fd, const void *buf, size_t count, off_t offset) { return pw_pio(fd, (void *)buf, count, (long long)offset, true); }
ssize_t pread64(int fd, void *buf, size_t count, long long offset) { return pw_pio(fd, buf, count, offset, false); }
ssize_t pwrite64(int fd, const void *buf, size_t count, long long offset) { return pw_pio(fd, (void *)buf, count, offset, true); }

int alphasort(const struct dirent **a, const struct dirent **b) { return strcoll((*a)->d_name, (*b)->d_name); }

int scandir(const char *dir, struct dirent ***namelist,
            int (*filter)(const struct dirent *),
            int (*compar)(const struct dirent **, const struct dirent **))
{
	DIR *d = opendir(dir);
	if (!d) return -1;
	struct dirent **list = NULL;
	int n = 0, cap = 0;
	struct dirent *e;
	while ((e = readdir(d)) != NULL) {
		if (filter && !filter(e)) continue;
		if (n == cap) {
			cap = cap ? cap * 2 : 32;
			list = (struct dirent **)realloc(list, sizeof(*list) * cap);
		}
		list[n] = (struct dirent *)malloc(sizeof(struct dirent));
		memcpy(list[n], e, sizeof(struct dirent));
		++n;
	}
	closedir(d);
	if (compar && n > 1)
		qsort(list, n, sizeof(*list), (int (*)(const void *, const void *))compar);
	*namelist = list;
	return n;
}

long pw_tm_gmtoff(const struct tm *tm)
{
	TIME_ZONE_INFORMATION tz;
	DWORD r = GetTimeZoneInformation(&tz);
	long bias = tz.Bias;
	if (tm && tm->tm_isdst > 0 && r == TIME_ZONE_ID_DAYLIGHT) bias += tz.DaylightBias;
	else bias += tz.StandardBias;
	return -bias * 60;
}

int fsync(int fd) { return _commit(fd); }
int fdatasync(int fd) { return _commit(fd); }

/* ======================================================================
 *  signals (best effort: there are no POSIX signals on Windows)
 * ====================================================================== */
int sigemptyset(sigset_t *set) { *set = 0; return 0; }
int sigfillset(sigset_t *set) { *set = ~0ULL; return 0; }
int sigaddset(sigset_t *set, int sig) { if (sig <= 0 || sig >= 64) { errno = EINVAL; return -1; } *set |= (1ULL << sig); return 0; }
int sigdelset(sigset_t *set, int sig) { if (sig <= 0 || sig >= 64) { errno = EINVAL; return -1; } *set &= ~(1ULL << sig); return 0; }
int sigismember(const sigset_t *set, int sig) { return (sig > 0 && sig < 64 && (*set & (1ULL << sig))) ? 1 : 0; }

/* Emulated signals (everything the CRT does not know: SIGALRM, SIGUSR1,
 * SIGHUP, ...). pw_raise_async() either queues the signal for a thread
 * blocked in sigwait()/sigsuspend() or calls the installed handler. */
#undef signal
static SRWLOCK g_sig_lock = SRWLOCK_INIT;
static CONDITION_VARIABLE g_sig_cv = CONDITION_VARIABLE_INIT;
static unsigned long long g_sig_pending = 0;
static unsigned long long g_sig_waitmask = 0;   /* signals someone sigwait()s for */
static pw_sighandler_t g_sig_handlers[64];

static int is_crt_signal(int sig)
{
	return sig == SIGINT || sig == SIGILL || sig == SIGFPE || sig == SIGSEGV ||
	       sig == SIGTERM || sig == SIGBREAK || sig == SIGABRT || sig == SIGABRT_COMPAT;
}

pw_sighandler_t pw_signal(int sig, pw_sighandler_t h)
{
	if (is_crt_signal(sig)) return ::signal(sig, h);
	if (sig <= 0 || sig >= 64) { errno = EINVAL; return SIG_ERR; }
	AcquireSRWLockExclusive(&g_sig_lock);
	pw_sighandler_t old = g_sig_handlers[sig];
	g_sig_handlers[sig] = h;
	ReleaseSRWLockExclusive(&g_sig_lock);
	return old;
}

int pw_raise_async(int sig)
{
	if (sig <= 0 || sig >= 64) { errno = EINVAL; return -1; }
	if (is_crt_signal(sig)) return raise(sig);
	unsigned long long bit = 1ULL << sig;
	pw_sighandler_t h = NULL;
	AcquireSRWLockExclusive(&g_sig_lock);
	if (g_sig_waitmask & bit) {
		g_sig_pending |= bit;
		WakeAllConditionVariable(&g_sig_cv);
	} else {
		h = g_sig_handlers[sig];
	}
	ReleaseSRWLockExclusive(&g_sig_lock);
	if (h && h != SIG_IGN && h != SIG_DFL && h != SIG_ERR) h(sig);
	return 0;
}

int sigaction(int sig, const struct sigaction *act, struct sigaction *oact)
{
	if (oact) {
		memset(oact, 0, sizeof(*oact));
		if (sig > 0 && sig < 64 && !is_crt_signal(sig)) oact->sa_handler = g_sig_handlers[sig];
	}
	if (!act) return 0;
	if (act->sa_flags & SA_SIGINFO) return 0;
	pw_signal(sig, act->sa_handler);
	return 0;
}

int sigprocmask(int how, const sigset_t *set, sigset_t *oset) { (void)how; (void)set; if (oset) *oset = 0; return 0; }
int pthread_sigmask_pw(int how, const sigset_t *set, sigset_t *oset) { return sigprocmask(how, set, oset); }

int sigwait_pw(const sigset_t *set, int *sig)
{
	AcquireSRWLockExclusive(&g_sig_lock);
	g_sig_waitmask |= *set;
	while (!(g_sig_pending & *set))
		SleepConditionVariableSRW(&g_sig_cv, &g_sig_lock, INFINITE, 0);
	unsigned long long ready = g_sig_pending & *set;
	int s = __builtin_ctzll(ready);
	g_sig_pending &= ~(1ULL << s);
	ReleaseSRWLockExclusive(&g_sig_lock);
	*sig = s;
	return 0;
}

int sigsuspend(const sigset_t *mask)
{
	unsigned long long want = ~*mask & ~1ULL;
	AcquireSRWLockExclusive(&g_sig_lock);
	g_sig_waitmask |= want;
	while (!(g_sig_pending & want))
		SleepConditionVariableSRW(&g_sig_cv, &g_sig_lock, INFINITE, 0);
	unsigned long long ready = g_sig_pending & want;
	g_sig_pending &= ~ready;
	pw_sighandler_t hs[64];
	memcpy(hs, g_sig_handlers, sizeof(hs));
	ReleaseSRWLockExclusive(&g_sig_lock);
	for (int s = 1; s < 64; ++s)
		if ((ready & (1ULL << s)) && hs[s] && hs[s] != SIG_IGN && hs[s] != SIG_DFL && hs[s] != SIG_ERR)
			hs[s](s);
	errno = EINTR;
	return -1;
}

int sigpending(sigset_t *set)
{
	AcquireSRWLockShared(&g_sig_lock);
	*set = g_sig_pending;
	ReleaseSRWLockShared(&g_sig_lock);
	return 0;
}

/* ---- setitimer(ITIMER_REAL) ------------------------------------------ */
static SRWLOCK g_it_lock = SRWLOCK_INIT;
static CONDITION_VARIABLE g_it_cv = CONDITION_VARIABLE_INIT;
static long long g_it_interval_us = 0;
static long long g_it_value_us = 0;
static unsigned g_it_generation = 0;
static bool g_it_thread = false;

static long long now_us()
{
	static LARGE_INTEGER freq = { { 0, 0 } };
	if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
	LARGE_INTEGER c;
	QueryPerformanceCounter(&c);
	return (long long)(c.QuadPart / freq.QuadPart) * 1000000LL + (long long)(c.QuadPart % freq.QuadPart) * 1000000LL / freq.QuadPart;
}

static DWORD WINAPI itimer_thread(LPVOID)
{
	AcquireSRWLockExclusive(&g_it_lock);
	for (;;) {
		while (g_it_value_us <= 0)
			SleepConditionVariableSRW(&g_it_cv, &g_it_lock, INFINITE, 0);
		unsigned gen = g_it_generation;
		long long deadline = now_us() + g_it_value_us;
		for (;;) {
			long long left = deadline - now_us();
			if (left <= 0) break;
			SleepConditionVariableSRW(&g_it_cv, &g_it_lock, (DWORD)((left + 999) / 1000), 0);
			if (gen != g_it_generation) break;
		}
		if (gen != g_it_generation) continue;
		long long interval = g_it_interval_us;
		g_it_value_us = interval;
		ReleaseSRWLockExclusive(&g_it_lock);
		pw_raise_async(SIGALRM);
		AcquireSRWLockExclusive(&g_it_lock);
	}
	return 0;
}

int setitimer(int which, const struct itimerval *nv, struct itimerval *ov)
{
	if (which != ITIMER_REAL) { errno = EINVAL; return -1; }
	AcquireSRWLockExclusive(&g_it_lock);
	if (ov) {
		ov->it_interval.tv_sec = (long)(g_it_interval_us / 1000000); ov->it_interval.tv_usec = (long)(g_it_interval_us % 1000000);
		ov->it_value.tv_sec = (long)(g_it_value_us / 1000000); ov->it_value.tv_usec = (long)(g_it_value_us % 1000000);
	}
	if (nv) {
		g_it_interval_us = (long long)nv->it_interval.tv_sec * 1000000LL + nv->it_interval.tv_usec;
		g_it_value_us = (long long)nv->it_value.tv_sec * 1000000LL + nv->it_value.tv_usec;
	} else {
		g_it_interval_us = g_it_value_us = 0;
	}
	++g_it_generation;
	if (!g_it_thread && g_it_value_us > 0) {
		g_it_thread = true;
		HANDLE h = CreateThread(NULL, 64 * 1024, itimer_thread, NULL, 0, NULL);
		if (h) { SetThreadPriority(h, THREAD_PRIORITY_ABOVE_NORMAL); CloseHandle(h); }
	}
	WakeAllConditionVariable(&g_it_cv);
	ReleaseSRWLockExclusive(&g_it_lock);
	return 0;
}

int getitimer(int which, struct itimerval *cur)
{
	if (which != ITIMER_REAL || !cur) { errno = EINVAL; return -1; }
	AcquireSRWLockShared(&g_it_lock);
	cur->it_interval.tv_sec = (long)(g_it_interval_us / 1000000); cur->it_interval.tv_usec = (long)(g_it_interval_us % 1000000);
	cur->it_value.tv_sec = (long)(g_it_value_us / 1000000); cur->it_value.tv_usec = (long)(g_it_value_us % 1000000);
	ReleaseSRWLockShared(&g_it_lock);
	return 0;
}

int pw_itimer_interval_ms(void)
{
	AcquireSRWLockShared(&g_it_lock);
	long long v = g_it_interval_us;
	ReleaseSRWLockShared(&g_it_lock);
	if (v <= 0) return 0;
	int ms = (int)(v / 1000);
	return ms > 0 ? ms : 1;
}

int kill(pid_t pid, int sig)
{
	if ((DWORD)pid == GetCurrentProcessId() || pid == 0) {
		/* SIGKILL cannot be caught: the storage threads use kill(0, SIGKILL)
		 * to quit after the final checkpoint, so really terminate. */
		if (sig == SIGKILL) { fflush(NULL); TerminateProcess(GetCurrentProcess(), 128 + SIGKILL); }
		return sig == 0 ? 0 : pw_raise_async(sig);
	}
	if (sig == 0) {
		HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid);
		if (!h) { errno = ESRCH; return -1; }
		DWORD code = 0;
		GetExitCodeProcess(h, &code);
		CloseHandle(h);
		if (code != STILL_ACTIVE) { errno = ESRCH; return -1; }
		return 0;
	}
	HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, (DWORD)pid);
	if (!h) { errno = ESRCH; return -1; }
	BOOL ok = TerminateProcess(h, 128 + sig);
	CloseHandle(h);
	return ok ? 0 : -1;
}

unsigned int alarm(unsigned int seconds) { (void)seconds; return 0; }
int pause(void) { Sleep(INFINITE); return -1; }

/* ======================================================================
 *  processes / users
 * ====================================================================== */
pid_t fork(void) { errno = ENOSYS; return -1; }
pid_t getppid(void) { return 1; }
pid_t setsid(void) { return getpid(); }
uid_t getuid(void) { return 0; }
uid_t geteuid(void) { return 0; }
gid_t getgid(void) { return 0; }
gid_t getegid(void) { return 0; }
int setuid(uid_t u) { (void)u; return 0; }
int setgid(gid_t g) { (void)g; return 0; }
int daemon(int nochdir, int noclose) { (void)nochdir; (void)noclose; return 0; } /* stay in foreground: pwserver.exe supervises */
pid_t waitpid(pid_t pid, int *status, int options) { (void)pid; (void)options; if (status) *status = 0; errno = ECHILD; return -1; }
pid_t wait(int *status) { return waitpid(-1, status, 0); }
int nice(int inc) { (void)inc; return 0; }
pid_t gettid_pw(void) { return (pid_t)GetCurrentThreadId(); }

long sysconf(int name)
{
	SYSTEM_INFO si;
	GetSystemInfo(&si);
	switch (name) {
	case _SC_NPROCESSORS_ONLN:
	case _SC_NPROCESSORS_CONF: return (long)si.dwNumberOfProcessors;
	case _SC_PAGESIZE: return (long)si.dwPageSize;
	case _SC_CLK_TCK: return 100;
	case _SC_OPEN_MAX: return 8192;
	default: errno = EINVAL; return -1;
	}
}
int getpagesize(void) { return (int)sysconf(_SC_PAGESIZE); }

/* ======================================================================
 *  time
 * ====================================================================== */
time_t timegm(struct tm *tm) { return _mkgmtime(tm); }
unsigned int sleep_pw(unsigned int seconds) { Sleep(seconds * 1000); return 0; }

/* ======================================================================
 *  strings
 * ====================================================================== */
char *strsep(char **stringp, const char *delim)
{
	char *s = *stringp;
	if (!s) return NULL;
	char *e = s + strcspn(s, delim);
	if (*e) { *e = 0; *stringp = e + 1; }
	else *stringp = NULL;
	return s;
}

char *strcasestr(const char *h, const char *n)
{
	size_t nl = strlen(n);
	if (!nl) return (char *)h;
	for (; *h; ++h)
		if (_strnicmp(h, n, nl) == 0) return (char *)h;
	return NULL;
}

size_t strnlen_pw(const char *s, size_t maxlen) { size_t i = 0; while (i < maxlen && s[i]) ++i; return i; }

void *memrchr(const void *s, int c, size_t n)
{
	const unsigned char *p = (const unsigned char *)s + n;
	while (n--) if (*--p == (unsigned char)c) return (void *)p;
	return NULL;
}

void *mempcpy(void *dst, const void *src, size_t n) { return (char *)memcpy(dst, src, n) + n; }
char *stpcpy(char *dst, const char *src) { size_t l = strlen(src); memcpy(dst, src, l + 1); return dst + l; }

int vasprintf(char **strp, const char *fmt, va_list ap)
{
	va_list cp;
	va_copy(cp, ap);
	int n = vsnprintf(NULL, 0, fmt, cp);
	va_end(cp);
	if (n < 0) { *strp = NULL; return -1; }
	*strp = (char *)malloc((size_t)n + 1);
	if (!*strp) return -1;
	return vsnprintf(*strp, (size_t)n + 1, fmt, ap);
}

int asprintf(char **strp, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int r = vasprintf(strp, fmt, ap);
	va_end(ap);
	return r;
}

/* ======================================================================
 *  misc libc
 * ====================================================================== */
static unsigned long long g_rand48 = 0x1234ABCD330EULL;
static SRWLOCK g_rand_lock = SRWLOCK_INIT;

long random(void)
{
	AcquireSRWLockExclusive(&g_rand_lock);
	g_rand48 = (g_rand48 * 0x5DEECE66DULL + 0xB) & ((1ULL << 48) - 1);
	long r = (long)(g_rand48 >> 17) & 0x7fffffff;
	ReleaseSRWLockExclusive(&g_rand_lock);
	return r;
}
void srandom(unsigned int seed)
{
	AcquireSRWLockExclusive(&g_rand_lock);
	g_rand48 = ((unsigned long long)seed << 16) | 0x330E;
	ReleaseSRWLockExclusive(&g_rand_lock);
}
long lrand48(void) { return random(); }
void srand48(long seed) { srandom((unsigned)seed); }
double drand48(void) { return (double)random() / 2147483648.0; }
#ifndef rand_r
int rand_r(unsigned int *seed)
{
	unsigned int next = *seed;
	next = next * 1103515245 + 12345;
	*seed = next;
	return (int)((next / 65536) % 32768);
}
#endif

int setenv(const char *name, const char *value, int overwrite)
{
	if (!overwrite && getenv(name)) return 0;
	return _putenv_s(name, value) == 0 ? 0 : -1;
}
int unsetenv(const char *name) { return _putenv_s(name, "") == 0 ? 0 : -1; }

char *realpath(const char *path, char *resolved)
{
	char *r = _fullpath(resolved, path, resolved ? MAX_PATH : 0);
	if (r && GetFileAttributesA(r) == INVALID_FILE_ATTRIBUTES) {
		if (!resolved) free(r);
		errno = ENOENT;
		return NULL;
	}
	return r;
}

int mkstemp(char *tmpl)
{
	if (_mktemp_s(tmpl, strlen(tmpl) + 1) != 0) return -1;
	return _open(tmpl, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY, _S_IREAD | _S_IWRITE);
}

int link(const char *oldpath, const char *newpath) { return CreateHardLinkA(newpath, oldpath, NULL) ? 0 : (errno = EIO, -1); }
int symlink(const char *oldpath, const char *newpath) { return CopyFileA(oldpath, newpath, FALSE) ? 0 : (errno = EIO, -1); }
ssize_t readlink(const char *path, char *buf, size_t size) { (void)path; (void)buf; (void)size; errno = EINVAL; return -1; }
int lstat_pw(const char *path, struct stat *buf) { return stat(path, buf); }
int truncate_pw(const char *path, off_t len)
{
	int fd = _open(path, _O_RDWR | _O_BINARY);
	if (fd < 0) return -1;
	int r = _chsize(fd, (long)len);
	_close(fd);
	return r;
}
int getdtablesize(void) { return 8192; }
int sched_getcpu(void) { return (int)GetCurrentProcessorNumber(); }
void sync(void) { _flushall(); }

/* ======================================================================
 *  mmap (anonymous and file-backed)
 * ====================================================================== */
void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
	(void)addr;
	if (flags & MAP_ANONYMOUS) {
		DWORD p = (prot & PROT_WRITE) ? PAGE_READWRITE : (prot & PROT_READ) ? PAGE_READONLY : PAGE_NOACCESS;
		void *r = VirtualAlloc(NULL, len, MEM_RESERVE | MEM_COMMIT, p);
		return r ? r : MAP_FAILED;
	}
	HANDLE fh = (HANDLE)_get_osfhandle(fd);
	if (fh == INVALID_HANDLE_VALUE) { errno = EBADF; return MAP_FAILED; }
	DWORD fp, vp;
	if (prot & PROT_WRITE) {
		if (flags & MAP_PRIVATE) { fp = PAGE_WRITECOPY; vp = FILE_MAP_COPY; }
		else { fp = PAGE_READWRITE; vp = FILE_MAP_WRITE; }
	} else { fp = PAGE_READONLY; vp = FILE_MAP_READ; }
	unsigned long long end = (unsigned long long)off + len;
	HANDLE m = CreateFileMappingA(fh, NULL, fp, (DWORD)(end >> 32), (DWORD)end, NULL);
	if (!m) { errno = EACCES; return MAP_FAILED; }
	void *r = MapViewOfFile(m, vp, (DWORD)((unsigned long long)off >> 32), (DWORD)off, len);
	CloseHandle(m);
	return r ? r : MAP_FAILED;
}

int munmap(void *addr, size_t len)
{
	(void)len;
	MEMORY_BASIC_INFORMATION mbi;
	if (VirtualQuery(addr, &mbi, sizeof(mbi)) && mbi.Type == MEM_MAPPED)
		return UnmapViewOfFile(addr) ? 0 : -1;
	return VirtualFree(addr, 0, MEM_RELEASE) ? 0 : -1;
}

int msync(void *addr, size_t len, int flags) { (void)flags; return FlushViewOfFile(addr, len) ? 0 : -1; }
int mprotect(void *addr, size_t len, int prot)
{
	DWORD p = (prot & PROT_WRITE) ? PAGE_READWRITE : (prot & PROT_READ) ? PAGE_READONLY : PAGE_NOACCESS;
	DWORD old;
	return VirtualProtect(addr, len, p, &old) ? 0 : -1;
}
int mlock(const void *addr, size_t len) { (void)addr; (void)len; return 0; }
int munlock(const void *addr, size_t len) { (void)addr; (void)len; return 0; }

} /* extern "C" */

/* ======================================================================
 *  stdout buffering
 *  When a daemon runs under pwserver.exe its stdout/stderr are pipes and the
 *  CRT would fully buffer them, so log lines would show up late (or be lost
 *  on a crash). Make them unbuffered unless they are a real console.
 * ====================================================================== */
namespace {
/* Crash report: on an unhandled exception print the code, the faulting
 * address and the return addresses found on the stack, all as offsets into
 * the exe, so they can be resolved later with
 *   addr2line -f -C -e <daemon>.exe 0x<0x400000 + offset> ...
 * (frame pointers are omitted at -O2, so the stack is scanned instead of
 * walked: some entries may be stale, the first ones are the useful part). */
LONG WINAPI pw_crash_filter(EXCEPTION_POINTERS *ep)
{
	static volatile LONG once = 0;
	if (InterlockedExchange(&once, 1)) return EXCEPTION_CONTINUE_SEARCH;
	unsigned long base = (unsigned long)GetModuleHandleA(NULL);
	IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
	unsigned long end = base + nt->OptionalHeader.SizeOfImage;
	EXCEPTION_RECORD *er = ep->ExceptionRecord;
	CONTEXT *cx = ep->ContextRecord;
	unsigned long eip = (unsigned long)er->ExceptionAddress;
	fprintf(stderr, "[crash] excecao 0x%08lx em exe+0x%lx", er->ExceptionCode,
	        eip >= base && eip < end ? eip - base : eip);
	if (er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && er->NumberParameters >= 2)
		fprintf(stderr, " (%s no endereco 0x%lx)", er->ExceptionInformation[0] ? "escrita" : "leitura",
		        (unsigned long)er->ExceptionInformation[1]);
	fprintf(stderr, " thread %lu\n[crash] pilha:", GetCurrentThreadId());
	NT_TIB *tib = (NT_TIB *)NtCurrentTeb();
	unsigned long *sp = (unsigned long *)cx->Esp, *top = (unsigned long *)tib->StackBase;
	int found = 0;
	for (; sp < top && found < 40; ++sp) {
		unsigned long v = *sp;
		if (v > base + 0x1000 && v < end) { fprintf(stderr, " %lx", v - base); ++found; }
	}
	fprintf(stderr, "\n");
	fflush(NULL);
	return EXCEPTION_CONTINUE_SEARCH;
}

struct PwStdioInit {
	PwStdioInit()
	{
		if (!_isatty(_fileno(stdout))) setvbuf(stdout, NULL, _IONBF, 0);
		if (!_isatty(_fileno(stderr))) setvbuf(stderr, NULL, _IONBF, 0);
		SetUnhandledExceptionFilter(pw_crash_filter);
	}
} pw_stdio_init;
}
