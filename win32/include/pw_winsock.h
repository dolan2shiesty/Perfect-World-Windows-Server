/*
 * pw_winsock.h - self-contained BSD socket API for the MinGW build.
 *
 * Every POSIX networking header in win32/include (sys/socket.h,
 * netinet/in.h, arpa/inet.h, netdb.h, poll.h, ...) resolves to this file.
 *
 * It deliberately does NOT include <windows.h>/<winsock2.h>: those headers
 * define hundreds of macros (WAIT_TIMEOUT, ERROR, DELETE, MAKEWORD, BOOL,
 * DWORD ...) that collide with identifiers of the server code. Instead the
 * structures below are declared with the exact Winsock2 (i686) layout and all
 * functions are cdecl wrappers implemented in win32/compat/pwcompat.cpp,
 * which also translate WSAGetLastError() into POSIX errno values.
 */
#ifndef PW_WINSOCK_H
#define PW_WINSOCK_H

#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#include <sys/time.h>   /* struct timeval (same layout as winsock's) */
#include <errno.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int socklen_t;
typedef unsigned short sa_family_t;
typedef uint32_t in_addr_t;
typedef uint16_t in_port_t;
typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;

/* ---------------------------------------------------------------- consts */
#define AF_UNSPEC 0
#define AF_UNIX   1
#define AF_LOCAL  AF_UNIX
#define AF_INET   2
#define AF_INET6  23
#define PF_UNSPEC AF_UNSPEC
#define PF_UNIX   AF_UNIX
#define PF_LOCAL  AF_UNIX
#define PF_INET   AF_INET
#define PF_INET6  AF_INET6

#define SOCK_STREAM 1
#define SOCK_DGRAM  2
#define SOCK_RAW    3

#define IPPROTO_IP   0
#define IPPROTO_ICMP 1
#define IPPROTO_TCP  6
#define IPPROTO_UDP  17
#define IPPROTO_IPV6 41
#define SOL_TCP IPPROTO_TCP
#define SOL_IP  IPPROTO_IP

#define SOL_SOCKET    0xffff
#define SO_DEBUG      0x0001
#define SO_ACCEPTCONN 0x0002
#define SO_REUSEADDR  0x0004
#define SO_KEEPALIVE  0x0008
#define SO_DONTROUTE  0x0010
#define SO_BROADCAST  0x0020
#define SO_LINGER     0x0080
#define SO_OOBINLINE  0x0100
#define SO_SNDBUF     0x1001
#define SO_RCVBUF     0x1002
#define SO_SNDLOWAT   0x1003
#define SO_RCVLOWAT   0x1004
#define SO_SNDTIMEO   0x1005
#define SO_RCVTIMEO   0x1006
#define SO_ERROR      0x1007
#define SO_TYPE       0x1008
#define SO_REUSEPORT  0x7001   /* emulated: ignored */

#define TCP_NODELAY      0x0001
#define TCP_KEEPIDLE     3
#define TCP_KEEPCNT      16
#define TCP_KEEPINTVL    17
#define TCP_CORK         0x7101  /* emulated: ignored */
#define TCP_QUICKACK     0x7102  /* emulated: ignored */
#define TCP_DEFER_ACCEPT 0x7103  /* emulated: ignored */

#define IP_TOS            3
#define IP_TTL            4
#define IP_MULTICAST_IF   9
#define IP_MULTICAST_TTL  10
#define IP_MULTICAST_LOOP 11
#define IP_ADD_MEMBERSHIP 12
#define IP_DROP_MEMBERSHIP 13

#define MSG_OOB       0x1
#define MSG_PEEK      0x2
#define MSG_DONTROUTE 0x4
#define MSG_WAITALL   0x8
#define MSG_NOSIGNAL  0
#define MSG_DONTWAIT  0

#define SHUT_RD   0
#define SHUT_WR   1
#define SHUT_RDWR 2

#define SOMAXCONN 0x7fffffff

#define INADDR_ANY       ((in_addr_t)0x00000000)
#define INADDR_LOOPBACK  ((in_addr_t)0x7f000001)
#define INADDR_BROADCAST ((in_addr_t)0xffffffff)
#define INADDR_NONE      ((in_addr_t)0xffffffff)
#define INET_ADDRSTRLEN  22
#define INET6_ADDRSTRLEN 65
#define NI_MAXHOST 1025
#define NI_MAXSERV 32
#define NI_NUMERICHOST 0x02
#define NI_NUMERICSERV 0x08
#define AI_PASSIVE     0x01
#define AI_CANONNAME   0x02
#define AI_NUMERICHOST 0x04
#define IFNAMSIZ 16

#define FIONREAD 0x4004667F
#define FIONBIO  0x8004667E

/* -------------------------------------------------------------- structs */
struct in_addr { in_addr_t s_addr; };
struct in6_addr { unsigned char s6_addr[16]; };

struct sockaddr { sa_family_t sa_family; char sa_data[14]; };
struct sockaddr_in {
	short sin_family;
	in_port_t sin_port;
	struct in_addr sin_addr;
	char sin_zero[8];
};
struct sockaddr_in6 {
	short sin6_family;
	in_port_t sin6_port;
	uint32_t sin6_flowinfo;
	struct in6_addr sin6_addr;
	uint32_t sin6_scope_id;
};
struct sockaddr_storage {
	short ss_family;
	char __ss_pad1[6];
	long long __ss_align;
	char __ss_pad2[112];
};
#define UNIX_PATH_MAX 108
struct sockaddr_un { sa_family_t sun_family; char sun_path[UNIX_PATH_MAX]; };

struct linger { int l_onoff; int l_linger; };   /* Linux layout, converted */
struct ip_mreq { struct in_addr imr_multiaddr; struct in_addr imr_interface; };

struct hostent {
	char *h_name;
	char **h_aliases;
	short h_addrtype;
	short h_length;
	char **h_addr_list;
};
#define h_addr h_addr_list[0]

struct servent { char *s_name; char **s_aliases; short s_port; char *s_proto; };

struct addrinfo {
	int ai_flags;
	int ai_family;
	int ai_socktype;
	int ai_protocol;
	size_t ai_addrlen;
	char *ai_canonname;
	struct sockaddr *ai_addr;
	struct addrinfo *ai_next;
};

/* fd_set: winsock layout (count + array) */
#ifndef FD_SETSIZE
#define FD_SETSIZE 1024
#endif
typedef struct pw_fd_set { u_int fd_count; u_int fd_array[FD_SETSIZE]; } fd_set;
static inline void pw_fd_clr(int fd, fd_set *s)
{
	for (u_int i = 0; i < s->fd_count; ++i)
		if (s->fd_array[i] == (u_int)fd) { s->fd_array[i] = s->fd_array[--s->fd_count]; return; }
}
static inline void pw_fd_set(int fd, fd_set *s)
{
	for (u_int i = 0; i < s->fd_count; ++i) if (s->fd_array[i] == (u_int)fd) return;
	if (s->fd_count < FD_SETSIZE) s->fd_array[s->fd_count++] = (u_int)fd;
}
static inline int pw_fd_isset(int fd, const fd_set *s)
{
	for (u_int i = 0; i < s->fd_count; ++i) if (s->fd_array[i] == (u_int)fd) return 1;
	return 0;
}
#define FD_ZERO(s)       ((s)->fd_count = 0)
#define FD_SET(fd, s)    pw_fd_set((int)(fd), (s))
#define FD_CLR(fd, s)    pw_fd_clr((int)(fd), (s))
#define FD_ISSET(fd, s)  pw_fd_isset((int)(fd), (s))

/* poll: WSAPoll layout */
struct pollfd { u_int fd; short events; short revents; };
typedef unsigned long nfds_t;
#define POLLRDNORM 0x0100
#define POLLRDBAND 0x0200
#define POLLIN     (POLLRDNORM | POLLRDBAND)
#define POLLPRI    0x0400
#define POLLWRNORM 0x0010
#define POLLOUT    POLLWRNORM
#define POLLWRBAND 0x0020
#define POLLERR    0x0001
#define POLLHUP    0x0002
#define POLLNVAL   0x0004
#define POLLRDHUP  0

struct iovec { void *iov_base; size_t iov_len; };
#define UIO_MAXIOV 1024
#ifndef IOV_MAX
#define IOV_MAX UIO_MAXIOV
#endif

/* SIOCGIFCONF & co are emulated with GetAdaptersAddresses */
#define SIOCGIFCONF   0x8912
#define SIOCGIFFLAGS  0x8913
#define SIOCGIFADDR   0x8915
#define SIOCGIFNETMASK 0x891b
#define SIOCGIFHWADDR 0x8927
#define IFF_UP        0x1
#define IFF_BROADCAST 0x2
#define IFF_LOOPBACK  0x8
#define IFF_RUNNING   0x40
struct ifreq {
	char ifr_name[IFNAMSIZ];
	union {
		struct sockaddr ifru_addr;
		struct sockaddr ifru_netmask;
		struct sockaddr ifru_hwaddr;
		short ifru_flags;
		int ifru_ivalue;
	} ifr_ifru;
};
#define ifr_addr    ifr_ifru.ifru_addr
#define ifr_netmask ifr_ifru.ifru_netmask
#define ifr_hwaddr  ifr_ifru.ifru_hwaddr
#define ifr_flags   ifr_ifru.ifru_flags
struct ifconf {
	int ifc_len;
	union { char *ifcu_buf; struct ifreq *ifcu_req; } ifc_ifcu;
};
#define ifc_buf ifc_ifcu.ifcu_buf
#define ifc_req ifc_ifcu.ifcu_req

/* ---------------------------------------------------------- byte order */
static inline uint16_t pw_bswap16(uint16_t x) { return (uint16_t)((x >> 8) | (x << 8)); }
#define htons(x) pw_bswap16((uint16_t)(x))
#define ntohs(x) pw_bswap16((uint16_t)(x))
#define htonl(x) __builtin_bswap32((uint32_t)(x))
#define ntohl(x) __builtin_bswap32((uint32_t)(x))

/* ------------------------------------------------------------ functions */
int     pw_socket(int domain, int type, int protocol);
int     pw_accept(int s, struct sockaddr *addr, socklen_t *len);
int     pw_connect(int s, const struct sockaddr *addr, socklen_t len);
int     pw_bind(int s, const struct sockaddr *addr, socklen_t len);
int     pw_listen(int s, int backlog);
ssize_t pw_recv(int s, void *buf, size_t len, int flags);
ssize_t pw_send(int s, const void *buf, size_t len, int flags);
ssize_t pw_recvfrom(int s, void *buf, size_t len, int flags, struct sockaddr *from, socklen_t *fromlen);
ssize_t pw_sendto(int s, const void *buf, size_t len, int flags, const struct sockaddr *to, socklen_t tolen);
int     pw_setsockopt(int s, int level, int name, const void *val, socklen_t len);
int     pw_getsockopt(int s, int level, int name, void *val, socklen_t *len);
int     pw_shutdown(int s, int how);
int     pw_poll(struct pollfd *fds, nfds_t nfds, int timeout);
int     pw_select(int nfds, fd_set *r, fd_set *w, fd_set *e, struct timeval *tv);
int     pw_ioctl(int fd, unsigned long req, ...);
int     pw_getsockname(int s, struct sockaddr *addr, socklen_t *len);
int     pw_getpeername(int s, struct sockaddr *addr, socklen_t *len);
in_addr_t pw_inet_addr(const char *cp);
char   *pw_inet_ntoa(struct in_addr in);
int     pw_inet_pton(int af, const char *src, void *dst);
const char *pw_inet_ntop(int af, const void *src, char *dst, socklen_t size);
int     inet_aton(const char *cp, struct in_addr *inp);
struct hostent *pw_gethostbyname(const char *name);
struct hostent *pw_gethostbyaddr(const void *addr, socklen_t len, int type);
int     pw_getaddrinfo(const char *node, const char *service, const struct addrinfo *hints, struct addrinfo **res);
void    pw_freeaddrinfo(struct addrinfo *res);
const char *pw_gai_strerror(int e);
int     pw_getnameinfo(const struct sockaddr *sa, socklen_t salen, char *host, socklen_t hostlen, char *serv, socklen_t servlen, int flags);
int     pw_gethostname(char *name, size_t len);
struct servent *pw_getservbyname(const char *name, const char *proto);
ssize_t writev(int fd, const struct iovec *iov, int iovcnt);
ssize_t readv(int fd, const struct iovec *iov, int iovcnt);
int     socketpair(int domain, int type, int protocol, int sv[2]);
int     pw_errno_from_wsa(int wsaerr);

#ifdef __cplusplus
}
#endif

#define socket        pw_socket
#define accept        pw_accept
#define connect       pw_connect
#define listen        pw_listen
#define recv          pw_recv
#define send          pw_send
#define recvfrom      pw_recvfrom
#define sendto        pw_sendto
#define setsockopt    pw_setsockopt
#define getsockopt    pw_getsockopt
#define shutdown      pw_shutdown
#define poll          pw_poll
#define select        pw_select
#define ioctl         pw_ioctl
#define getsockname   pw_getsockname
#define getpeername   pw_getpeername
#define inet_addr     pw_inet_addr
#define inet_ntoa     pw_inet_ntoa
#define inet_pton     pw_inet_pton
#define inet_ntop     pw_inet_ntop
#define gethostbyname pw_gethostbyname
#define gethostbyaddr pw_gethostbyaddr
#define getaddrinfo   pw_getaddrinfo
#define freeaddrinfo  pw_freeaddrinfo
#define gai_strerror  pw_gai_strerror
#define getnameinfo   pw_getnameinfo
#define getservbyname pw_getservbyname
#define gethostname   pw_gethostname
/* bind() is not a macro (std::bind); C++ gets a plain function like glibc's */
#ifdef __cplusplus
static inline int bind(int s, const struct sockaddr *addr, socklen_t len) { return pw_bind(s, addr, len); }
#else
#define bind pw_bind
#endif

#endif /* PW_WINSOCK_H */
