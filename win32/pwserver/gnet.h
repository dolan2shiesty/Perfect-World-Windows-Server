// GNET wire format (big-endian streams, frames) and one-shot RPCs to the daemons
#pragma once
#include "common.h"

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
	size_t offset() const { return off; }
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
inline bool take_frame(std::string &buf, uint32_t &type, std::string &payload, bool &bad)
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

inline std::string frame(uint32_t type, const std::string &payload)
{
	OStream o;
	o.compact(type).octets(payload);
	return o.b;
}

// one RPC to a local service (gamedbd 29400, uniquenamed 29401, gfactiond
// 29500), the way gdeliveryd calls them; result = payload after the xid
inline bool gnet_rpc(int port, uint32_t type, const std::string &arg, std::string &result, int timeout_ms = 10000,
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

inline std::string utf16_to_utf8(const std::string &raw)
{
	if (raw.size() % 2) return std::string();
	return narrow(std::wstring((const wchar_t *)raw.data(), raw.size() / 2));
}

inline std::string utf8_to_utf16(const std::string &s)
{
	std::wstring w = widen(s);
	return std::string((const char *)w.data(), w.size() * 2);
}
