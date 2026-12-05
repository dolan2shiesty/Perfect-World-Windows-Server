// console commands that act on players: give (items by mail), gold, unstuck
#include "players.h"
#include "services.h"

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

void give_item(const std::string &role_arg, const std::string &item_arg, const std::string &qty_arg)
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
void give_gold(const std::string &who, const std::string &amount_arg)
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
