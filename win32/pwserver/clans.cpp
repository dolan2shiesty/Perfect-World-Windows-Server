// clan (faction) commands of the console.
//
// Reading: gamedbd GetFactionDetail (4608), GetUserFaction (4607, reason
// REASON_FETCH = 1: REASON_LOGIN = 0 would write a login), GetRoleId (3033).
// Changes: gfactiond FactionAdminOp (4899, cnet/gfaction/factionadminop.hrp)
// runs the game's own operation as the clan leader, also offline: expel (4),
// appoint (5), master resign (6). The game's rules apply (only plain members
// can be expelled, only a vice-leader can become leader, places per rank), so
// the commands do the steps a leader would do, one after the other, and wait
// for gamedbd to show each one.
#include "clans.h"
#include "gnet.h"
#include <algorithm>

namespace {

enum { OP_ACCEPT_JOIN = 3, OP_EXPEL = 4, OP_APPOINT = 5, OP_MASTER_RESIGN = 6 };
enum { R_MASTER = 2, R_VICE = 3, R_MAJOR = 4, R_CAPTAIN = 5, R_MEMBER = 6 };
enum { ERR_FC_NO_PRIVILEGE = 107, ERR_FC_FULL = 109, ERR_FC_CHECKCONDITION = 116,
	ERR_FC_OUTOFSERVICE = 119, ERR_FC_ALREADY_DELAYEXPEL = 435, ERR_FC_PVP_OPERATE_RESTRICTED = 441 };
const int REASON_FETCH = 1;

struct Member
{
	int roleid = 0, level = 0, rank = 0, contrib = 0, delayexpel = 0, expeltime = 0;
	std::string name;
};

struct Clan
{
	unsigned fid = 0;
	int level = 0, master = 0;
	std::string name, announce;
	std::vector<Member> members;
};

struct UserClan
{
	unsigned fid = 0;
	int rank = 0;
	bool delayed = false;
	std::string name;
};

const char *rank_name(int r)
{
	switch (r) {
	case R_MASTER: return T("lider");
	case R_VICE: return T("vice");
	case R_MAJOR: return T("major");
	case R_CAPTAIN: return T("capitao");
	case R_MEMBER: return T("membro");
	}
	return "?";
}

int parse_rank(const std::string &s)
{
	std::string l = lower(s);
	if (l == "2" || l == "lider" || l == "leader" || l == "master" || l == "帮主") return R_MASTER;
	if (l == "3" || l == "vice" || l == "vice-lider" || l == "marshal" || l == "副帮主") return R_VICE;
	if (l == "4" || l == "major" || l == "长老") return R_MAJOR;
	if (l == "5" || l == "capitao" || l == "captain" || l == "堂主") return R_CAPTAIN;
	if (l == "6" || l == "membro" || l == "member" || l == "帮众") return R_MEMBER;
	return 0;
}

int max_per_rank(int r) { return r == R_VICE ? 2 : r == R_MAJOR ? 4 : r == R_CAPTAIN ? 12 : 200; }

bool all_digits(const std::string &s)
{
	return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos;
}

std::string join_from(const std::vector<std::string> &a, size_t from)
{
	std::string s;
	for (size_t i = from; i < a.size(); ++i) s += (s.empty() ? "" : " ") + a[i];
	return s;
}

// gamedbd: one clan. false = no answer; found = false: no clan with this id
bool get_clan(unsigned fid, Clan &c, bool &found)
{
	found = false;
	OStream arg;
	arg.u32(fid);
	std::string res;
	if (!gnet_rpc(29400, 4608, arg.b, res)) return false;
	IStream is(res);
	if (is.i32() != 0) return true;
	c = Clan();
	c.fid = is.u32();
	c.name = utf16_to_utf8(is.octets());
	c.level = (int8_t)is.u8();
	c.master = (int)is.u32();
	c.announce = utf16_to_utf8(is.octets());
	is.octets();                                  // sysinfo
	uint32_t n = is.compact();
	for (uint32_t i = 0; i < n && is.ok; ++i) {
		Member m;
		m.roleid = (int)is.u32();
		m.level = is.u8();
		is.u8();                                  // occupation
		m.rank = is.u8();
		is.u16();                                 // loginday
		is.u8();                                  // online_status
		m.name = utf16_to_utf8(is.octets());
		is.octets();                              // nickname
		m.contrib = is.i32();
		m.delayexpel = is.u8();
		m.expeltime = is.i32();
		is.i32();                                 // reputation
		is.u8();                                  // reincarn_times
		is.u8();                                  // gender
		if (is.ok) c.members.push_back(m);
	}
	found = is.ok && c.fid == fid;
	return true;
}

// gamedbd: the clan of a character. false = no answer; fid 0 = in no clan
bool get_user_clan(int roleid, UserClan &u)
{
	u = UserClan();
	OStream arg;
	arg.i32(REASON_FETCH).u32((uint32_t)roleid);
	std::string res;
	if (!gnet_rpc(29400, 4607, arg.b, res)) return false;
	IStream is(res);
	if (is.i32() != 0) return true;               // no record: never was in a clan
	is.u32();                                     // rid
	u.name = utf16_to_utf8(is.octets());
	u.fid = is.u32();
	is.u8();                                      // cls
	u.rank = is.u8();
	std::string delay = is.octets();
	if (!is.ok) { u = UserClan(); return true; }
	if (delay.size() >= 1) {
		IStream d(delay);
		u.delayed = d.u8() != 0;
	}
	return true;
}

// a character from its roleid or its name; 0 = not found (already said why)
int find_role(const std::string &arg)
{
	if (all_digits(arg)) return atoi(arg.c_str());
	OStream a;
	a.octets(utf8_to_utf16(arg)).u8(0);
	std::string res;
	if (!gnet_rpc(29400, 3033, a.b, res)) { ERR("gamedbd nao respondeu - o servidor precisa estar rodando"); return 0; }
	IStream is(res);
	int ret = is.i32(), roleid = is.i32();
	if (!is.ok || ret != 0 || roleid <= 0) { ERR("personagem '%s' nao encontrado (use o nome exato ou o roleid)", arg.c_str()); return 0; }
	return roleid;
}

// every clan: gamedbd DBRawRead (3055) walks the table "factionname"
// (key: the name, value: the id), up to 33 rows a call; an empty handle
// means the walk is over
bool all_clans(std::vector<Clan> &out)
{
	std::vector<unsigned> fids;
	std::string handle;
	for (int page = 0; page < 10000; ++page) {
		OStream arg;
		arg.octets("factionname").octets(handle).octets("");
		std::string res;
		if (!gnet_rpc(29400, 3055, arg.b, res)) return false;
		IStream is(res);
		if (is.i32() != 0) break;
		handle = is.octets();
		uint32_t n = is.compact();
		for (uint32_t i = 0; i < n && is.ok; ++i) {
			is.octets();                              // the name
			std::string v = is.octets();
			if (is.ok && v.size() == 4) {
				IStream iv(v);
				fids.push_back(iv.u32());
			}
		}
		if (!is.ok || handle.empty()) break;
	}
	std::sort(fids.begin(), fids.end());
	for (unsigned fid : fids) {
		Clan c;
		bool found;
		if (!get_clan(fid, c, found)) return false;
		if (found) out.push_back(c);
	}
	return true;
}

// a clan from its id or its name; false = not found (already said why)
bool find_clan(const std::string &arg, Clan &c)
{
	if (all_digits(arg)) {
		bool found;
		if (!get_clan((unsigned)atoi(arg.c_str()), c, found)) { ERR("gamedbd nao respondeu - o servidor precisa estar rodando"); return false; }
		if (!found) { ERR("nao existe cla com o id %s (veja em: clan list)", arg.c_str()); return false; }
		return true;
	}
	std::vector<Clan> v;
	if (!all_clans(v)) { ERR("gamedbd nao respondeu - o servidor precisa estar rodando"); return false; }
	for (auto &x : v)
		if (lower(x.name) == lower(arg)) { c = x; return true; }
	ERR("nao existe cla com o nome '%s' (veja em: clan list)", arg.c_str());
	return false;
}

const Member *member_of(const Clan &c, int roleid)
{
	for (auto &m : c.members)
		if (m.roleid == roleid) return &m;
	return nullptr;
}

std::string who(const Clan &c, int roleid)
{
	const Member *m = member_of(c, roleid);
	return (m && !m->name.empty() ? m->name : std::string("?")) + " (" + std::to_string(roleid) + ")";
}

void op_error(int r)
{
	switch (r) {
	case ERR_FC_FULL: ERR("o cargo ja tem o maximo de pessoas"); break;
	case ERR_FC_ALREADY_DELAYEXPEL: ERR("o personagem tem uma expulsao agendada pelo jogo"); break;
	case ERR_FC_NO_PRIVILEGE: ERR("o cla mudou de lider enquanto o comando rodava; tente de novo"); break;
	case ERR_FC_CHECKCONDITION: ERR("o jogo recusou a mudanca (o cla mudou enquanto o comando rodava?); confira com: clan info"); break;
	case ERR_FC_OUTOFSERVICE: ERR("o gfactiond nao conseguiu carregar o cla; tente de novo"); break;
	case ERR_FC_PVP_OPERATE_RESTRICTED: ERR("o cla esta numa guerra de clas: o jogo nao deixa mudar os membros agora"); break;
	case -1: ERR("gfactiond nao respondeu - o servidor precisa estar rodando"); break;
	default: ERR("erro %d no gfactiond", r); break;
	}
}

// one operation as the leader. The gfactiond answers 119 while it loads the
// clan from gamedbd, and 116 when its copy of the clan has not caught up yet
// with the step before: ask again for a few seconds
int admin_op(int optype, int leader, unsigned fid, const std::string &params)
{
	int r = -1;
	for (int i = 0; i < 20; ++i) {
		OStream a;
		a.i32(optype).i32(leader).u32(fid).octets(params);
		std::string res;
		if (!gnet_rpc(29500, 4899, a.b, res)) return -1;
		IStream is(res);
		r = is.i32();
		if (!is.ok) return -1;
		if (r != ERR_FC_OUTOFSERVICE && r != ERR_FC_CHECKCONDITION) return r;
		Sleep(250);
	}
	return r;
}

// wait until gamedbd shows the change (the gfactiond writes it after answering)
bool wait_user(int roleid, unsigned fid, int rank)
{
	for (int i = 0; i < 40; ++i) {
		UserClan u;
		if (get_user_clan(roleid, u) && u.fid == fid && (fid == 0 || u.rank == rank)) return true;
		Sleep(250);
	}
	return false;
}

bool appoint(const Clan &c, int leader, int roleid, int rank)
{
	OStream p;
	p.i32(roleid).u8((uint8_t)rank);
	int r = admin_op(OP_APPOINT, leader, c.fid, p.b);
	if (r != 0) { op_error(r); return false; }
	if (!wait_user(roleid, c.fid, rank)) { ERR("a mudanca de cargo de %s nao apareceu no banco em 10 s; confira com: clan info %u", who(c, roleid).c_str(), c.fid); return false; }
	return true;
}

// ---- commands

void clan_list()
{
	std::vector<Clan> v;
	if (!all_clans(v)) { ERR("gamedbd nao respondeu - o servidor precisa estar rodando"); return; }
	INFO("%d cla(s)", (int)v.size());
	for (auto &c : v)
		INFO("  %u  %s  nivel %d  %d membro(s)  lider: %s", c.fid, c.name.c_str(), c.level + 1, (int)c.members.size(), who(c, c.master).c_str());
}

void clan_info(const std::string &arg)
{
	Clan c;
	if (!find_clan(arg, c)) return;
	INFO("cla %s (id %u): nivel %d, %d membro(s)", c.name.c_str(), c.fid, c.level + 1, (int)c.members.size());
	INFO("  lider: %s", who(c, c.master).c_str());
	if (!c.announce.empty()) INFO("  anuncio: %s", c.announce.c_str());
	std::vector<const Member *> v;
	for (auto &m : c.members) v.push_back(&m);
	std::stable_sort(v.begin(), v.end(), [](const Member *x, const Member *y) { return x->rank < y->rank; });
	for (auto *m : v) {
		std::string extra = m->delayexpel ? T("  (expulsao agendada)") : "";
		INFO("  %-8s %s (%d)  nivel %d  contribuicao %d%s", rank_name(m->rank), m->name.c_str(), m->roleid, m->level, m->contrib, extra.c_str());
	}
}

void clan_of(const std::string &arg)
{
	int roleid = find_role(arg);
	if (!roleid) return;
	UserClan u;
	if (!get_user_clan(roleid, u)) { ERR("gamedbd nao respondeu - o servidor precisa estar rodando"); return; }
	if (!u.fid) { INFO("o personagem %d nao esta em nenhum cla", roleid); return; }
	Clan c;
	bool found;
	if (!get_clan(u.fid, c, found) || !found) { ERR("o personagem %d esta no cla %u, mas o cla nao foi encontrado", roleid, u.fid); return; }
	INFO("%s esta no cla %s (id %u) como %s", who(c, roleid).c_str(), c.name.c_str(), c.fid, rank_name(u.rank));
}

// the character, its clan and the leader; false = already said why not
bool target(const std::string &arg, int &roleid, UserClan &u, Clan &c)
{
	roleid = find_role(arg);
	if (!roleid) return false;
	if (!get_user_clan(roleid, u)) { ERR("gamedbd nao respondeu - o servidor precisa estar rodando"); return false; }
	if (!u.fid) { ERR("o personagem %d nao esta em nenhum cla", roleid); return false; }
	bool found;
	if (!get_clan(u.fid, c, found) || !found) { ERR("o personagem %d esta no cla %u, mas o cla nao foi encontrado", roleid, u.fid); return false; }
	if (!member_of(c, c.master)) { ERR("o cla %s esta sem lider; nada foi mudado", c.name.c_str()); return false; }
	if (u.delayed) { ERR("%s tem uma expulsao agendada pelo jogo; nada foi mudado", who(c, roleid).c_str()); return false; }
	return true;
}

void clan_expel(const std::string &arg)
{
	int roleid;
	UserClan u;
	Clan c;
	if (!target(arg, roleid, u, c)) return;
	if (roleid == c.master) { ERR("%s e o lider do cla %s: passe a lideranca antes (clan lider <outro membro>)", who(c, roleid).c_str(), c.name.c_str()); return; }
	std::string name = who(c, roleid);
	// the game only expels plain members
	if (u.rank != R_MEMBER && !appoint(c, c.master, roleid, R_MEMBER)) return;
	OStream p;
	p.i32(roleid);
	int r = admin_op(OP_EXPEL, c.master, c.fid, p.b);
	if (r != 0) { op_error(r); return; }
	if (!wait_user(roleid, 0, 0)) { ERR("a expulsao de %s nao apareceu no banco em 10 s; confira com: clan info %u", name.c_str(), c.fid); return; }
	INFO("%s foi expulso do cla %s", name.c_str(), c.name.c_str());
}

// the game's "the leader accepts a request to join": the character joins as a
// plain member. gamedbd refuses a character already in a clan and a full clan
// (50 members at clan level 1, 100 at level 2, 200 at level 3)
void clan_add(const std::string &who_arg, const std::string &clan_arg)
{
	int roleid = find_role(who_arg);
	if (!roleid) return;
	UserClan u;
	if (!get_user_clan(roleid, u)) { ERR("gamedbd nao respondeu - o servidor precisa estar rodando"); return; }
	std::string name = u.name.empty() ? who_arg : u.name;
	name += " (" + std::to_string(roleid) + ")";
	Clan c;
	if (u.fid) {
		bool found;
		if (get_clan(u.fid, c, found) && found) ERR("%s ja esta no cla %s: tire antes com clan expulsar %d", name.c_str(), c.name.c_str(), roleid);
		else ERR("%s ja esta no cla %u: tire antes com clan expulsar %d", name.c_str(), u.fid, roleid);
		return;
	}
	if (!find_clan(clan_arg, c)) return;
	if (!member_of(c, c.master)) { ERR("o cla %s esta sem lider; nada foi mudado", c.name.c_str()); return; }
	size_t room = c.level <= 0 ? 50 : c.level == 1 ? 100 : 200;
	if (c.members.size() >= room) { ERR("o cla %s esta cheio (%d membros, o maximo do nivel %d)", c.name.c_str(), (int)c.members.size(), c.level + 1); return; }
	OStream p;
	p.i32(roleid).u8(1);                          // applicant, agreed
	int r = admin_op(OP_ACCEPT_JOIN, c.master, c.fid, p.b);
	if (r != 0) { op_error(r); return; }
	if (!wait_user(roleid, c.fid, R_MEMBER)) { ERR("a entrada de %s nao apareceu no banco em 10 s; confira com: clan info %u", name.c_str(), c.fid); return; }
	INFO("%s entrou no cla %s como membro", name.c_str(), c.name.c_str());
}

void clan_rank(const std::string &who_arg, const std::string &rank_arg)
{
	int rank = parse_rank(rank_arg);
	if (!rank) { ERR("cargo '%s' nao existe: use vice, major, capitao ou membro", rank_arg.c_str()); return; }
	if (rank == R_MASTER) { ERR("para trocar o lider use: clan lider <personagem>"); return; }
	int roleid;
	UserClan u;
	Clan c;
	if (!target(who_arg, roleid, u, c)) return;
	if (roleid == c.master) { ERR("%s e o lider do cla %s: para trocar o lider use clan lider <outro membro>", who(c, roleid).c_str(), c.name.c_str()); return; }
	if (u.rank == rank) { INFO("%s ja e %s do cla %s", who(c, roleid).c_str(), rank_name(rank), c.name.c_str()); return; }
	int count = 0;
	for (auto &m : c.members) if (m.rank == rank) ++count;
	if (rank != R_MEMBER && count >= max_per_rank(rank)) {
		ERR("o cla %s ja tem %d %s (o maximo do jogo); mude o cargo de um deles antes", c.name.c_str(), count, rank_name(rank));
		return;
	}
	if (!appoint(c, c.master, roleid, rank)) return;
	INFO("%s agora e %s do cla %s", who(c, roleid).c_str(), rank_name(rank), c.name.c_str());
}

void clan_leader(const std::string &arg)
{
	int roleid;
	UserClan u;
	Clan c;
	if (!target(arg, roleid, u, c)) return;
	if (roleid == c.master) { INFO("%s ja e o lider do cla %s", who(c, roleid).c_str(), c.name.c_str()); return; }
	int old = c.master;
	// the game hands the leadership only to a vice-leader: make it one first,
	// freeing a place for a moment when both are taken
	int moved = 0;
	if (u.rank != R_VICE) {
		int count = 0;
		for (auto &m : c.members)
			if (m.rank == R_VICE) { ++count; moved = m.roleid; }
		if (count < max_per_rank(R_VICE)) moved = 0;
		if (moved && !appoint(c, old, moved, R_MEMBER)) return;
		if (!appoint(c, old, roleid, R_VICE)) {
			if (moved && appoint(c, old, moved, R_VICE)) moved = 0;
			if (moved) WARN("%s ficou como membro: devolva o cargo com clan cargo %d vice", who(c, moved).c_str(), moved);
			return;
		}
	}
	OStream p;
	p.i32(roleid);
	int r = admin_op(OP_MASTER_RESIGN, old, c.fid, p.b);
	if (r != 0) {
		op_error(r);
		if (moved) WARN("%s ficou como membro: devolva o cargo com clan cargo %d vice", who(c, moved).c_str(), moved);
		return;
	}
	if (!wait_user(roleid, c.fid, R_MASTER)) { ERR("a troca de lider nao apareceu no banco em 10 s; confira com: clan info %u", c.fid); return; }
	INFO("%s agora e o lider do cla %s; %s virou membro", who(c, roleid).c_str(), c.name.c_str(), who(c, old).c_str());
	if (moved) {
		if (appoint(c, roleid, moved, R_VICE)) INFO("%s voltou a ser vice", who(c, moved).c_str());
		else WARN("%s ficou como membro: devolva o cargo com clan cargo %d vice", who(c, moved).c_str(), moved);
	}
}

void clan_usage()
{
	ERR("uso: clan list | clan info <cla> | clan de <personagem> | clan adicionar <personagem> <cla> | clan expulsar <personagem> | clan cargo <personagem> <cargo> | clan lider <personagem>");
}

} // namespace

void clan_command(const std::vector<std::string> &a, const std::string &)
{
	if (lower(a[0]) == "clans") { clan_list(); return; }
	if (a.size() < 2) { clan_usage(); return; }
	std::string sub = lower(a[1]);
	if (sub == "list" || sub == "lista") clan_list();
	else if ((sub == "info") && a.size() >= 3) clan_info(join_from(a, 2));
	else if ((sub == "de" || sub == "of") && a.size() == 3) clan_of(a[2]);
	else if ((sub == "adicionar" || sub == "add") && a.size() >= 4) clan_add(a[2], join_from(a, 3));
	else if ((sub == "expulsar" || sub == "kick") && a.size() == 3) clan_expel(a[2]);
	else if ((sub == "cargo" || sub == "rank") && a.size() == 4) clan_rank(a[2], a[3]);
	else if ((sub == "lider" || sub == "leader") && a.size() == 3) clan_leader(a[2]);
	else clan_usage();
}
