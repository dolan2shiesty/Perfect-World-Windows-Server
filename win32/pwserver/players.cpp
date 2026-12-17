// console commands that act on players: give (items by mail), gold, unstuck
#include "players.h"
#include "services.h"

struct ItemInfo { int pile; std::string name; };
static std::map<uint32_t, ItemInfo> g_items;
static long long g_items_stamp = -1;       // elements.data write time the list was built from
static std::mutex g_items_m;

// run a console program without a window and collect its stdout
bool run_capture(const std::string &cmd, std::string &out)
{
	SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
	HANDLE rd, wr;
	std::unique_lock<std::mutex> spawn(g_spawn_m);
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
	spawn.unlock();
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
	if (!GetFileAttributesExW(widen(elements).c_str(), GetFileExInfoStandard, &fa)) { err = T("nao encontrei ") + elements; return false; }
	long long stamp = ((long long)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
	if (stamp == g_items_stamp && !g_items.empty()) return true;
	std::string out;
	if (!run_capture("\"" + g_mgr.bin + "\\itemdb.exe\" \"" + elements + "\"", out)) { err = T("falha ao ler a lista de itens (bin\\itemdb.exe)"); return false; }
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
	return !g_items.empty() || (err = T("lista de itens vazia"), false);
}

// 1 = the item exists (pile = largest stack), 0 = it does not, -1 = no item list (err)
int item_pile(uint32_t id, int &pile, std::string &err)
{
	if (!load_items(err)) return -1;
	std::lock_guard<std::mutex> l(g_items_m);
	auto it = g_items.find(id);
	if (it == g_items.end()) return 0;
	pile = std::max(1, it->second.pile);
	return 1;
}

// "Nome [id]" for the logs (logs\jogadores); "item [id]" when unknown
std::string item_label(unsigned id)
{
	std::string err;
	load_items(err);
	std::lock_guard<std::mutex> l(g_items_m);
	auto it = g_items.find(id);
	std::string n = it != g_items.end() ? it->second.name : std::string();
	return (n.empty() ? std::string("item") : n) + " [" + std::to_string(id) + "]";
}

// the complete default body of an item (attributes included), made by the gs
// itself: "gs.exe --itembody <elements.data> <id>". Cached per item while
// elements.data does not change. false = not available (the gs then fills in
// the body when the player takes the item, as before)
static std::map<uint32_t, ItemBody> g_bodies;
static long long g_bodies_stamp = 0;

bool item_body(uint32_t itemid, ItemBody &out)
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

namespace {

struct Gift { uint32_t id = 0; long long qty = 1, mails = 1; int pile = 1; std::string label; ItemBody body; };

// checks the item and the quantity; false = error already shown
bool prepare_gift(const std::string &item_arg, const std::string &qty_arg, Gift &g)
{
	g.id = (uint32_t)strtoul(item_arg.c_str(), NULL, 10);
	g.qty = qty_arg.empty() ? 1 : atoll(qty_arg.c_str());
	if (!is_number(item_arg) || (!qty_arg.empty() && !is_number(qty_arg)) || g.qty <= 0) {
		ERR("uso: give <id do personagem | todos> <id do item> [quantidade]");
		return false;
	}
	if (!g_mgr.gs_enabled) { ERR("o gs nao esta habilitado (sem dados do mundo)"); return false; }
	if (!g_auth.delivery_connected()) { ERR("gdeliveryd nao esta conectado - o servidor esta rodando?"); return false; }
	std::string err;
	ItemInfo item;
	{
		if (!load_items(err)) { ERR("%s", err.c_str()); return false; }
		std::lock_guard<std::mutex> l(g_items_m);
		auto it = g_items.find(g.id);
		if (it == g_items.end()) { ERR("o item %u nao existe no elements.data do servidor", g.id); return false; }
		item = it->second;
	}
	g.label = item.name.empty() ? T("item ") + std::to_string(g.id) : item.name + " (" + std::to_string(g.id) + ")";
	g.pile = std::max(1, item.pile);
	g.mails = (g.qty + g.pile - 1) / g.pile;
	const int MAX_MAILS = 20;
	if (g.mails > MAX_MAILS) {
		ERR("%lld x %s precisaria de %lld cartas (pilha maxima %d); o limite e %d cartas por give",
		    g.qty, g.label.c_str(), g.mails, g.pile, MAX_MAILS);
		return false;
	}
	return true;
}

void gift_body(Gift &g)   // runs the gs once: after the other checks
{
	if (!item_body(g.id, g.body))
		WARN("nao foi possivel gerar os atributos do item - ele vai sem eles no correio (corretos ao retirar)");
}

// how many were sent; r = the error that stopped it (0 = all sent)
long long send_gift(int roleid, const Gift &g, int &r)
{
	long long sent = 0;
	r = 0;
	for (long long i = 0; i < g.mails; ++i) {
		int n = (int)std::min<long long>(g.pile, g.qty - sent);
		r = g_auth.send_item_mail(roleid, T("Entrega da administracao"), T("Itens enviados pela administracao do servidor."), g.id, n, g.pile,
		                          g.body.data, g.body.proctype, g.body.expire, g.body.mask);
		if (r != 0) break;
		sent += n;
	}
	return sent;
}

void mail_error(int r)
{
	if (r == -1) ERR("gdeliveryd desconectou");
	else if (r == -2) ERR("gdeliveryd nao respondeu");
	else ERR("o correio recusou a carta (erro %d) - caixa de correio cheia?", r);
}

}  // namespace

void give_item(const std::string &role_arg, const std::string &item_arg, const std::string &qty_arg)
{
	int roleid = atoi(role_arg.c_str());
	if (!is_number(role_arg) || roleid <= 0) { ERR("uso: give <id do personagem | todos> <id do item> [quantidade]"); return; }
	Gift g;
	if (!prepare_gift(item_arg, qty_arg, g)) return;
	std::string role = AuthServer::query_role_name(roleid);
	if (role.empty()) { ERR("personagem %d nao encontrado (veja o roleid com: list)", roleid); return; }
	gift_body(g);
	int r;
	long long sent = send_gift(roleid, g, r);
	if (r) mail_error(r);
	if (sent) INFO("enviado(s) %lld x %s para %s (roleid %d) pelo correio", sent, g.label.c_str(), role.c_str(), roleid);
	if (sent && sent < g.qty) WARN("faltaram %lld - tente de novo depois que o jogador esvaziar o correio", g.qty - sent);
}

// give todos <item> [qtd]: everyone in game now, one after the other, off the console thread
void give_all(const std::string &item_arg, const std::string &qty_arg)
{
	static std::atomic<bool> busy{false};
	if (busy.exchange(true)) { ERR("ainda ha um envio para todos em andamento"); return; }
	struct Who { int roleid; std::string name; };
	std::vector<Who> all;
	Gift g;
	if (prepare_gift(item_arg, qty_arg, g)) {
		for (auto &o : g_auth.list_online())
			if (o.roleid) all.push_back({ o.roleid, o.role.empty() ? o.account : o.role });
		if (all.empty()) ERR("nenhum jogador esta no jogo agora");
	}
	if (all.empty()) { busy = false; return; }
	INFO("enviando %lld x %s para %d jogador(es)...", g.qty, g.label.c_str(), (int)all.size());
	std::thread([g, all]() mutable {
		gift_body(g);
		int ok = 0;
		for (const Who &w : all) {
			int r;
			long long sent = send_gift(w.roleid, g, r);
			if (!r) { ++ok; continue; }
			WARN("%s (roleid %d) recebeu %lld de %lld", w.name.c_str(), w.roleid, sent, g.qty);
			mail_error(r);
			if (r == -1) break;   // the server is going down
		}
		INFO("%lld x %s: %d de %d jogador(es) receberam pelo correio", g.qty, g.label.c_str(), ok, (int)all.size());
		busy = false;
	}).detach();
}

// gold <conta|userid> <quantidade>: shop gold (cash) for an account
void give_gold(const std::string &who, const std::string &amount_arg)
{
	std::string am = amount_arg;
	for (char &ch : am) if (ch == ',') ch = '.';
	char *end = nullptr;
	double gold = strtod(am.c_str(), &end);
	long long cash = (long long)std::llround(gold * 100);
	if (am.empty() || *end || cash <= 0) {
		ERR("uso: gold <conta ou userid> <quantidade> (ex: gold minhaconta 1000, gold 1024 2.5)");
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
	if (r == 0) INFO("%s enviado(s) para a conta %s (userid %d)", gold_label(cash).c_str(), acc.name.c_str(), acc.userid);
	else if (r == -1) ERR("gdeliveryd desconectou");
	else if (r == -2) ERR("gdeliveryd nao respondeu");
	else if (r == -3) ERR("gamedbd nao respondeu - o servidor esta rodando?");
	else if (r == -19) ERR("a conta passaria do limite de gold (ou o saldo precisa ser recalculado no proximo login)");
	else ERR("o gamedbd recusou o gold (erro %d)", r);
}

// unstuck <roleid>: the player must be in game. GMSetGameAttri with the
// pwserver-only attribute 230 (value = roleid): gdeliveryd passes it to every
// gs without storing it, and the gs that has the player sends it to the
// nearest town (else fallback-pos). The gs prints the result.
void unstuck_command(const std::string &arg)
{
	if (!is_number(arg)) { ERR("uso: unstuck <id do personagem> (o roleid aparece em: list)"); return; }
	int roleid = atoi(arg.c_str());
	std::string who;
	for (auto &o : g_auth.list_online())
		if (o.roleid == roleid) who = o.role.empty() ? o.account : o.role + T(" (conta ") + o.account + ")";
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

// Safe point of a world: a revive point (precinct "city position") whose
// destination is that world, taken from gamed\config\<map>\precinct.sev; the
// map's own file first, then any other map's. false if no file has one.
struct SafePoint { float x, y, z; std::string from; };
struct Region { float x1, z1, x2, z2; bool set; };
// a revive point outside the map's base_region is refused by the gs (is94 had some)
static bool safe_point(int tag, const std::string &own_dir, const Region &rg, SafePoint &out)
{
	std::vector<std::string> dirs;
	if (!own_dir.empty()) dirs.push_back(own_dir);
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((g_mgr.gamed + "\\config\\*").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE) {
		do {
			std::string d = fd.cFileName;
			if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && d != "." && d != ".." && lower(d) != lower(own_dir))
				dirs.push_back(d);
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	std::sort(dirs.begin() + (own_dir.empty() ? 0 : 1), dirs.end());
	for (const std::string &d : dirs) {
		std::string b;
		if (!read_file(g_mgr.gamed + "\\config\\" + d + "\\precinct.sev", b) || b.size() < 12) continue;
		auto rd = [&b](size_t o, void *p, size_t n) { if (o + n > b.size()) return false; memcpy(p, b.data() + o, n); return true; };
		uint32_t ver = 0; int32_t count = 0;
		rd(0, &ver, 4); rd(4, &count, 4);
		if (ver > 7) continue;
		size_t o = ver >= 5 ? 12 : 8;
		for (int i = 0; i < count; ++i) {
			int32_t npt, pri, dst;
			float v[3];
			if (!rd(o, &npt, 4) || !rd(o + 4, &pri, 4) || !rd(o + 8, &dst, 4)) break;
			o += 12;
			if (ver >= 4) o += 4;   // source world
			if (ver >= 6) o += 4;   // domain
			if (ver >= 7) o += 1;   // pk protect
			if (!rd(o, v, sizeof(v)) || npt < 0) break;
			o += 12 + 12 * (size_t)npt;
			if (dst != tag) continue;
			if (rg.set && (v[0] <= rg.x1 || v[0] >= rg.x2 || v[2] <= rg.z1 || v[2] >= rg.z2)) continue;
			out = SafePoint{v[0], v[1], v[2], d};
			return true;
		}
	}
	return false;
}

// tp <jogador> <mapa>: moves an online character to a safe point of a map.
// <jogador> = roleid, character name or account; <mapa> = instance (gs01, is22),
// world tag (1, 122) or map folder (world, a22). Same path as unstuck:
// GMSetGameAttri attribute 231 to every gs; the one with the player moves it.
void tp_command(const std::string &who_arg, const std::string &map_arg)
{
	int roleid = 0;
	std::string who;
	for (auto &o : g_auth.list_online()) {
		if (!o.roleid) continue;
		if ((is_number(who_arg) && o.roleid == atoi(who_arg.c_str())) || lower(o.role) == lower(who_arg) || lower(o.account) == lower(who_arg)) {
			roleid = o.roleid;
			who = o.role.empty() ? o.account : o.role + T(" (conta ") + o.account + ")";
			break;
		}
	}
	if (!roleid) { ERR("'%s' nao esta no jogo (veja: list)", who_arg.c_str()); return; }
	if (!g_mgr.gs_enabled) { ERR("o gs nao esta habilitado"); return; }

	std::string m = lower(map_arg);
	if (m == "gs") m = "gs01";
	if (m.compare(0, 3, "gs-") == 0) m = m.substr(3);
	const Manager::MapInfo *found = NULL;
	auto all = g_mgr.maps();
	for (const Manager::MapInfo &mi : all)
		if (lower(mi.inst) == m || lower(mi.path) == m || (is_number(m) && mi.tag == atoi(m.c_str()))) { found = &mi; break; }
	if (!found) { ERR("mapa desconhecido: %s (veja: maps)", map_arg.c_str()); return; }
	Service *s = g_mgr.find(Manager::gs_service_name(found->inst));
	if (!s || !g_mgr.alive(s)) { ERR("o mapa %s nao esta rodando (use: start %s)", g_mgr.map_label(found->inst).c_str(), found->inst.c_str()); return; }

	std::string dir = found->path;
	while (!dir.empty() && (dir.back() == '/' || dir.back() == '\\')) dir.pop_back();
	SafePoint sp;
	// the map's base_region in gs.conf: "{x1,z1} , {x2,z2}"
	Region rg = {0, 0, 0, 0, false};
	{
		std::string r = conf_get(g_mgr.gsconf, "World_" + found->inst, "base_region");
		if (r.empty()) r = conf_get(g_mgr.gsconf, "Instance_" + found->inst, "base_region");
		if (sscanf(r.c_str(), " {%f ,%f } , {%f ,%f }", &rg.x1, &rg.z1, &rg.x2, &rg.z2) == 4) rg.set = true;
	}
	if (!safe_point(found->tag, dir, rg, sp)) {
		// no revive point leads to this map: its centre, the gs puts it on the ground
		sp = SafePoint{0.f, -10000.f, 0.f, ""};
		WARN("%s nao tem ponto de reviver: usando o centro do mapa", g_mgr.map_label(found->inst).c_str());
	}
	int x = (int)sp.x, y = (int)sp.y, z = (int)sp.z;

	// battle maps only open with a battle (trickbattle: is47; countrybattle: is44-46):
	// the gs sends a GM to a GM-only plane
	int flags = 0;
	if (conf_get(g_mgr.gsconf, "Instance_" + found->inst, "trickbattle_server") == "1") flags |= 1;
	if (conf_get(g_mgr.gsconf, "Instance_" + found->inst, "countrybattle_server") == "1") flags |= 2;
	if (conf_get(g_mgr.gsconf, "Instance_" + found->inst, "mnfaction_server") == "1") flags |= 1;
	OStream val;
	val.i32(roleid).i32(found->tag).i32(x).i32(y).i32(z).i32(flags);
	OStream arg2;
	arg2.i32(0).u32(0).u8(231).octets(val.b);
	OStream lt;
	lt.u8(0);
	std::string res;
	if (gnet_rpc(29100, 377, arg2.b, res, 5000, frame(372, lt.b)) && res.size() >= 4 && IStream(res).i32() == 0)
		INFO("tp enviado: %s -> %s, minimapa %d %d - o mapa onde ele esta mostra o resultado", who.c_str(),
		     g_mgr.map_label(found->inst).c_str(), x / 10 + 400, z / 10 + 550);
	else
		ERR("gdeliveryd recusou ou nao respondeu");
}
