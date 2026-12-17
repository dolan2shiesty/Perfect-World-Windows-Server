// built-in auth (replaces gauthd): logins, online list, mails, cash
#pragma once
#include "accounts.h"
#include "gnet.h"
#include "props.h"

namespace proto {
	enum {
		STATUSANNOUNCE = 6, KICKOUTUSER = 10, RPC_USERLOGIN = 15, RPC_USERLOGOUT = 33, KEEPALIVE = 90,
		RPC_GQUERYPASSWD = 502, ACCOUNTINGREQUEST = 503, QUERYUSERPRIVILEGE = 506, QUERYUSERPRIVILEGE_RE = 507,
		QUERYUSERFORBID = 508, QUERYUSERFORBID_RE = 509, ANNOUNCEZONEID3 = 527, RPC_MATRIXPASSWD = 550,
		AUTHDVERSION = 8010, RPC_MATRIXPASSWD2 = 8066, RPC_USERLOGIN2 = 8067,
		SYSSENDMAIL = 4214, SYSSENDMAIL_RE = 4215,
		ADDCASH = 515, ADDCASH_RE = 516,
		SSOGETTICKETREQ = 8016, SSOGETTICKETREP = 8017,
	};
	enum { ERR_SUCCESS = 0, ERR_INVALID_ACCOUNT = 2, ERR_INVALID_PASSWORD = 3, ERR_ACCOUNTFORBID = 24, ERR_LOGINFAIL = 31,
	       ERR_SRVMAINTAIN = 37 };
	enum { FBD_FORBID_LOGIN = 100 };
}

// GM privileges granted to accounts marked gm (glinkd/privilege.hxx)
inline std::string gm_privileges()
{
	std::string p;
	for (int i = 0; i <= 11; ++i) p += (char)i;
	for (int i = 100; i <= 105; ++i) p += (char)i;
	for (int i = 200; i <= 214; ++i) p += (char)i;
	return p;
}

class AuthServer
{
public:
	// set in the last minute of a restart / shutdown countdown: logins get "server in maintenance"
	std::atomic<bool> login_block{false};
private:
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

	// QueryUserForbid_Re (login list) for one account: with a ban, gdeliveryd
	// keeps it and refuses the login (UserLogin2) with "account blocked",
	// sending the client the reason and the time left (AnnounceForbidInfo);
	// with none, it drops whatever it kept, so an unban counts at once
	static std::string forbid_frame(int userid, const Ban *b)
	{
		OStream o;
		o.i32(userid).i32(0 /* LISTTYPE_LOGINLIST */);
		if (!b) {
			o.compact(0);
		} else {
			long long now = time(NULL);
			long long left = b->until ? b->until - now : 10LL * 365 * 86400;
			o.compact(1).u8(proto::FBD_FORBID_LOGIN).i32((int32_t)std::max(60LL, left)).i32((int32_t)b->created)
			 .octets(utf8_to_utf16(ban_message(*b)));
		}
		return frame(proto::QUERYUSERFORBID_RE, o.b);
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
		if (login_block) {
			retcode = proto::ERR_SRVMAINTAIN;
			logf("auth", C_MAGENTA, "login recusado: '%s' - o servidor vai reiniciar ou desligar (%s)", account.c_str(), ip_str(loginip).c_str());
		} else if (!g_accounts.find(account, a)) {
			retcode = proto::ERR_INVALID_ACCOUNT;
			logf("auth", C_MAGENTA, "login recusado: conta '%s' nao existe (%s)", account.c_str(), ip_str(loginip).c_str());
		} else {
			// The client answers HMAC_MD5(key = MD5(name+password), challenge).
			// gdeliveryd computes that HMAC itself (CalcResponse in
			// gdeliveryd/matrixpasswd.hrp) and caches the key, so the auth
			// returns the stored key, not the HMAC.
			response = a.passkey;
			{
				std::lock_guard<std::mutex> l(m);
				hwids[account] = hwid;
			}
			// a ban: the password check stays with gdeliveryd, and the login
			// is refused after it, with the reason (see forbid_frame)
			Ban b;
			bool banned = find_ban(account, ip_str(loginip), hwid, b);
			if (banned)
				logf("auth", C_MAGENTA, "login recusado: '%s' - %s (%s)", account.c_str(), ban_what(b).c_str(), ip_str(loginip).c_str());
			send_raw(s, forbid_frame(a.userid, banned ? &b : nullptr));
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
		Ban ban;
		if (known && find_ban(a.name, ip_str(loginip), hwid, ban)) {
			// normally gdeliveryd already refused it (forbid_frame); this is the safety net
			retcode = proto::ERR_ACCOUNTFORBID;
			known = false;
			logf("auth", C_MAGENTA, "login recusado: '%s' - %s (%s)", a.name.c_str(), ban_what(ban).c_str(), ip_str(loginip).c_str());
		}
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
			g_accounts.record_login(userid, ip_str(loginip), valid_hwid(hwid) ? hwid : std::string());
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
		case proto::SSOGETTICKETREQ: {
			// single sign-on ticket for the game's web links (web shop, quick pay,
			// newbie gift...). There is no web site behind this server: answer
			// with an error so the client re-enables the button and shows
			// "esse tipo de conta e vedada a auto-login" (string 9680+6) instead of
			// waiting forever. The SSOUser is echoed back as it came.
			size_t begin = 0;
			is.u8();                                   // user.isagent
			is.u32(); is.u32();                        // user.userid (int64)
			is.octets(); is.octets(); is.octets();     // account, agentname, agentaccount
			size_t user_len = is.offset() - begin;
			is.i32(); is.i32(); is.i32();              // loginip, toaid, tozoneid
			is.octets();                               // info
			std::string context = is.octets();         // local_context
			if (!is.ok) break;
			OStream o;
			o.i32(6);                                  // retcode
			o.b += payload.substr(begin, user_len);    // user
			o.octets(std::string()).octets(context).octets(std::string());   // ticket, local_context, reserved
			send_raw(s, frame(proto::SSOGETTICKETREP, o.b));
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

	// the client's computer id: the decimal hash it sends at login ("0" when it
	// could not read the hardware, empty from clients that send nothing)
	static bool valid_hwid(const std::string &h)
	{
		if (h.empty() || h.size() > 20 || h == "0") return false;
		for (char c : h) if (!isdigit((unsigned char)c)) return false;
		return true;
	}

	// the ban that applies to this login: the account, the computer or the IP
	static bool find_ban(const std::string &account, const std::string &ip, const std::string &hwid, Ban &b)
	{
		return g_accounts.find_ban("conta", account, b) || (valid_hwid(hwid) && g_accounts.find_ban("hwid", hwid, b)) ||
		       g_accounts.find_ban("ip", ip, b);
	}

	// "conta bloqueada (#3)": for the log
	static std::string ban_what(const Ban &b)
	{
		std::string w = b.kind == "hwid" ? T("computador bloqueado") : b.kind == "ip" ? T("IP bloqueado") : T("conta bloqueada");
		return w + T(" (ban #") + std::to_string(b.id) + ")";
	}

	// what the player reads under "Razao do impedimento" in the game
	static std::string ban_message(const Ban &b)
	{
		std::string m = b.kind == "hwid" ? T("Este computador foi bloqueado. ") : b.kind == "ip" ? T("Esta conex\xc3\xa3o foi bloqueada. ") : "";
		m += b.reason.empty() ? std::string(T("Sem motivo informado.")) : b.reason;
		if (!b.until) m += T(" (permanente)");
		return m;
	}

	// kicks every player online the ban covers; returns how many
	int kick_banned(const Ban &b)
	{
		std::lock_guard<std::mutex> l(m);
		if (delivery == INVALID_SOCKET) return 0;
		int n = 0;
		for (auto &kv : online) {
			const Online &o = kv.second;
			bool hit = b.kind == "conta" ? lower(o.name) == lower(b.value)
			         : b.kind == "ip"    ? o.ip == b.value
			         : hwids.count(o.name) && hwids[o.name] == b.value;
			if (!hit) continue;
			OStream k;
			k.i32(kv.first).u32(0).u8(0);
			std::string f = frame(proto::KICKOUTUSER, k.b);
			::send(delivery, f.data(), (int)f.size(), 0);
			++n;
		}
		return n;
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

inline AuthServer g_auth;
