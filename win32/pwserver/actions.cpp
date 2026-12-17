// readable lines for logs\jogadores, logs\gm and logs\chat (see actions.h)
#include "actions.h"
#include "services.h"

// ------------------------------------------------------------ character names

static std::mutex g_names_m;
static std::map<int, std::string> g_names;
static bool g_names_loaded = false;

// run\nomes-personagens.txt: "<id>\t<name>" per line, so the names are known
// after a restart too (the last line of an id wins)
static std::string names_file() { return g_mgr.run + "\\nomes-personagens.txt"; }

static void load_names()   // with g_names_m held
{
	if (g_names_loaded) return;
	g_names_loaded = true;
	FILE *f = _wfopen(widen(names_file()).c_str(), L"rb");
	if (!f) return;
	char buf[512];
	while (fgets(buf, sizeof(buf), f)) {
		std::string line = buf;
		size_t t = line.find('\t');
		if (t == std::string::npos) continue;
		std::string n = line.substr(t + 1);
		while (!n.empty() && (n.back() == '\r' || n.back() == '\n')) n.pop_back();
		if (!n.empty()) g_names[atoi(line.c_str())] = n;
	}
	fclose(f);
}

void act_learn_role(const std::string &text)
{
	// "<name> (<id>) <action>": the first " (digits)" after the name
	for (size_t p = text.find(" ("); p != std::string::npos; p = text.find(" (", p + 1)) {
		size_t q = p + 2, e = q;
		while (e < text.size() && isdigit((unsigned char)text[e])) ++e;
		if (e == q || e >= text.size() || text[e] != ')') continue;
		if (text[0] == '{') return;     // "{p:1024} ..." (task lines): no name here
		int id = atoi(text.c_str() + q);
		std::string name = text.substr(0, p);
		std::lock_guard<std::mutex> l(g_names_m);
		load_names();
		auto it = g_names.find(id);
		if (it != g_names.end() && it->second == name) return;
		g_names[id] = name;
		FILE *f = _wfopen(widen(names_file()).c_str(), L"ab");
		if (f) { fprintf(f, "%d\t%s\n", id, name.c_str()); fclose(f); }
		return;
	}
}

std::string act_role(int id)
{
	std::lock_guard<std::mutex> l(g_names_m);
	load_names();
	auto it = g_names.find(id);
	return it != g_names.end() ? it->second + " (" + std::to_string(id) + ")" : T("personagem ") + std::to_string(id);
}

std::string act_resolve(std::string t)
{
	for (size_t p = 0; (p = t.find('{', p)) != std::string::npos; ) {
		size_t e = t.find('}', p);
		if (e == std::string::npos || e < p + 3 || t[p + 2] != ':') { ++p; continue; }
		char k = t[p + 1];
		long long v = atoll(t.c_str() + p + 3);
		std::string r;
		if (k == 'p') r = act_role((int)v);
		else if (k == 'i') r = item_label((unsigned)v);
		else if (k == 'm') r = money_label(v);
		else { ++p; continue; }
		t.replace(p, e - p + 1, r);
		p += r.size();
	}
	return t;
}

// ------------------------------------------------------------ helpers

// "^FFd900Nome" -> "Nome": the color codes of the game's texts
std::string act_strip_colors(std::string t)
{
	for (size_t p = 0; (p = t.find('^', p)) != std::string::npos; ) {
		size_t n = 0;
		while (n < 6 && p + 1 + n < t.size() && isxdigit((unsigned char)t[p + 1 + n])) ++n;
		if (n == 6) t.erase(p, 7);
		else ++p;
	}
	return t;
}

// "3 dias", "2 h", "15 min"
static std::string format_duration(long long s)
{
	if (s >= 86400 && s % 86400 == 0) return std::to_string(s / 86400) + (s == 86400 ? T(" dia") : T(" dias"));
	if (s >= 3600) return std::to_string(s / 3600) + " h" + (s % 3600 >= 60 ? " " + std::to_string(s % 3600 / 60) + T(" min") : std::string());
	if (s >= 60) return std::to_string(s / 60) + T(" min");
	return std::to_string(s) + " s";
}

// "2x Carvão [816]"
static std::string items_label(int id, int count)
{
	return std::to_string(count) + "x " + item_label((unsigned)id);
}

// "a, b e c"
static std::string join_e(const std::vector<std::string> &v)
{
	std::string s;
	for (size_t i = 0; i < v.size(); ++i)
		s += (i == 0 ? "" : (i + 1 == v.size() ? T(" e ") : ", ")) + v[i];
	return s;
}

// "k=v:k=v:..." -> map; tokens without '=' (sub kinds like "login") -> kinds
struct Fields
{
	std::map<std::string, std::string> v;
	std::vector<std::string> kinds;
	std::string s(const char *k) const { auto it = v.find(k); return it == v.end() ? std::string() : it->second; }
	long long n(const char *k) const { return atoll(s(k).c_str()); }
	int i(const char *k) const { return (int)n(k); }
};

static Fields parse_fields(const std::string &body)
{
	Fields f;
	for (const std::string &tok : split(body, ':')) {
		size_t eq = tok.find('=');
		if (eq == std::string::npos) { if (!tok.empty()) f.kinds.push_back(trim(tok)); continue; }
		f.v[trim(tok.substr(0, eq))] = tok.substr(eq + 1);
	}
	return f;
}

// what one side gives in a trade: "2251,6,1;..." and money
static std::string trade_side(const std::string &objects, long long money)
{
	std::vector<std::string> parts;
	for (const std::string &o : split(objects, ';')) {
		std::vector<std::string> f = split(o, ',');
		if (f.size() >= 3 && atoi(f[0].c_str()) > 0) parts.push_back(items_label(atoi(f[0].c_str()), atoi(f[2].c_str())));
	}
	if (money > 0) parts.push_back(money_label(money));
	return parts.empty() ? std::string(T("nada")) : join_e(parts);
}

// ------------------------------------------------------------ mail

std::string act_mail(const std::string &line)
{
	char kind[8] = {};
	int src = 0, dst = 0, money = 0, item = 0, count = 0;
	if (sscanf(line.c_str(), "@@mail %7s %d %d %d %d %d", kind, &src, &dst, &money, &item, &count) != 6) return line;
	std::vector<std::string> parts;
	if (item > 0 && count > 0) parts.push_back(items_label(item, count));
	if (money > 0) parts.push_back(money_label(money));
	std::string what = join_e(parts);
	std::string k = kind;
	if (k == "send")
		return act_role(src) + T(" enviou pelo correio para ") + act_role(dst) + (what.empty() ? T(" uma mensagem sem anexo") : ": " + what);
	if (k == "get")
		// senders below 1024 are the game itself (system mail, auction, battle...)
		return act_role(dst) + T(" retirou do correio ") + (what.empty() ? std::string(T("um anexo")) : what) +
		       (src < 1024 ? std::string(T(" (enviado pelo sistema)")) : T(" (enviado por ") + act_role(src) + ")");
	return act_role(dst) + T(" recebeu correio do sistema") + (what.empty() ? std::string() : ": " + what);
}

// ------------------------------------------------------------ formatted records

static std::mutex g_auction_m;
static std::map<int, std::string> g_auction_items;   // auction id -> "2x Item [id]"

static std::string auction_label(int aid)
{
	std::lock_guard<std::mutex> l(g_auction_m);
	auto it = g_auction_items.find(aid);
	return T("leil\xc3\xa3o n\xc2\xba ") + std::to_string(aid) + (it == g_auction_items.end() ? std::string() : " (" + it->second + ")");
}

bool act_formatlog(const std::string &rec, std::string &folder, std::string &text)
{
	if (rec.compare(0, 10, "formatlog:") != 0) return false;
	size_t c = rec.find(':', 10);
	if (c == std::string::npos) return false;
	std::string title = rec.substr(10, c - 10), body = rec.substr(c + 1);
	Fields f = parse_fields(body);
	folder = "jogadores";

	if (title == "trade") {
		int a = f.i("roleidA"), b = f.i("roleidB");
		text = T("[com\xc3\xa9rcio] ") + act_role(a) + T(" negociou com ") + act_role(b) + ": " + act_role(a) + T(" deu ") +
		       trade_side(f.s("objectsA"), f.n("moneyA")) + "; " + act_role(b) + T(" deu ") + trade_side(f.s("objectsB"), f.n("moneyB"));
		return true;
	}
	if (title == "auctionopen") {
		int aid = f.i("id");
		std::string what = items_label(f.i("item"), f.i("count"));
		{
			std::lock_guard<std::mutex> l(g_auction_m);
			g_auction_items[aid] = what;
		}
		text = T("[leil\xc3\xa3o] ") + act_role(f.i("roleid")) + T(" colocou em leil\xc3\xa3o ") + what + " (n\xc2\xba " + std::to_string(aid) +
		       T("), lance inicial ") + money_label(f.n("price")) + (f.n("bin") > 0 ? T(", compra imediata ") + money_label(f.n("bin")) : std::string());
		return true;
	}
	if (title == "auctionbid") {
		text = T("[leil\xc3\xa3o] ") + act_role(f.i("roleid")) + T(" deu um lance de ") + money_label(f.n("price")) + T(" no ") +
		       auction_label(f.i("aid")) + T(" de ") + act_role(f.i("seller"));
		return true;
	}
	if (title == "auction") {
		std::string type = f.s("type");
		if (type != "close" && type != "timeout") return false;
		int aid = f.i("aid");
		std::string what = items_label(f.i("item"), f.i("count"));
		int seller = f.i("seller"), bidder = f.i("bidder");
		std::string head = T("[leil\xc3\xa3o] leil\xc3\xa3o n\xc2\xba ") + std::to_string(aid) + T(" de ") + act_role(seller);
		if (bidder > 0)
			text = head + T(" terminou: ") + act_role(bidder) + T(" comprou ") + what + T(" por ") + money_label(f.n("bidprice"));
		else
			text = head + (type == "close" ? T(" foi cancelado") : T(" terminou sem lances")) + ": " + what + T(" volta para o vendedor");
		{
			std::lock_guard<std::mutex> l(g_auction_m);
			g_auction_items.erase(aid);
		}
		return true;
	}
	if (title == "gshop_trade") {
		// gs: userid is the character (gplayer_imp::_parent->ID.id)
		text = T("[loja de cash] ") + act_role(f.i("userid")) + T(" comprou ") + items_label(f.i("item_id"), f.i("item_count")) +
		       T(" por ") + gold_label(f.n("cash_need")) + (f.v.count("cash_left") ? T(" (restam ") + gold_label(f.n("cash_left")) + ")" : std::string());
		return true;
	}

	folder = "gm";
	if (title == "gamemaster") {
		if (!f.kinds.empty() && f.kinds[0] == "login") {
			text = "GM " + act_role(f.i("roleid")) + T(" entrou no jogo (conta ") + f.s("userid") + ")";
			return true;
		}
		if (!f.kinds.empty() && f.kinds[0] == "GMKickoutUser") {
			long long t = f.n("forbid_time");
			text = T("GM (conta ") + f.s("GM") + T(") expulsou a conta ") + f.s("userid") +
			       (t > 0 ? T(" e bloqueou o login por ") + format_duration((int)t) : std::string());
			return true;
		}
		return false;
	}
	if (title == "gmoperate") {
		size_t p = body.find("content=");
		text = "GM " + act_role(f.i("userid")) + T(" opera\xc3\xa7\xc3\xa3o ") + f.s("type") +
		       (p == std::string::npos ? std::string() : ": " + body.substr(p + 8));
		return true;
	}
	if (title == "forbiduser" || title == "unforbiduser") {
		std::string reason;
		size_t p = body.find("reason="), q = body.find(":cash_add=");
		if (p != std::string::npos) reason = body.substr(p + 7, q == std::string::npos ? std::string::npos : q - p - 7);
		long long t = f.n("forbid_time");
		text = title == "unforbiduser"
		       ? T("conta ") + f.s("userid") + T(" desbloqueada (GM conta ") + f.s("gmuserid") + ")"
		       : T("conta ") + f.s("userid") + T(" bloqueada") + (t > 0 ? T(" por ") + format_duration((int)t) : std::string()) +
		         T(" (GM conta ") + f.s("gmuserid") + ")" + (reason.empty() ? std::string() : ": " + to_utf8_display(reason));
		return true;
	}
	return false;
}

// ------------------------------------------------------------ GM (gs)

// match "x%dy%fz" against text; captures the values
static bool match_fmt(const std::string &fmt, const std::string &text, std::vector<std::string> &caps)
{
	caps.clear();
	size_t i = 0, j = 0;
	while (i < fmt.size()) {
		if (fmt[i] == '%' && i + 1 < fmt.size()) {
			i += 2;
			// value runs until the next literal of the format (or the end)
			size_t lit_end = fmt.find('%', i);
			std::string lit = fmt.substr(i, lit_end == std::string::npos ? std::string::npos : lit_end - i);
			size_t k = lit.empty() ? text.size() : text.find(lit, j);
			if (k == std::string::npos) return false;
			caps.push_back(text.substr(j, k - j));
			j = k;
			continue;
		}
		if (j >= text.size() || text[j] != fmt[i]) return false;
		++i; ++j;
	}
	return j == text.size();
}

struct GmFmt { const char *fmt; const char *out; };

// out: {pN} character, {iN} item, {N} value as is, {sN} translated word,
// {cN} map position "x, z" from values N (x) and N+2 (z)
static const GmFmt g_gm[] = {
	{ "%d移动到玩家%d处,tag:%d,(%f,%f,%f)",  "{p1} foi at\xc3\xa9 {p2} (mapa {3}, {c4})" },
	{ "%d试图移动到玩家%d处",               "{p1} tentou ir at\xc3\xa9 {p2}" },
	{ "%d将玩家%d移动过来(%f,%f,%f,)",       "{p1} puxou {p2} para {c3}" },
	{ "%d切换了隐身状态(%s)",               "{p1} mudou a invisibilidade: {s2}" },
	{ "%d切换了无敌状态(%s)",               "{p1} mudou a invencibilidade: {s2}" },
	{ "%d进行了空间跳跃(%f,%f,%f)",          "{p1} se teleportou para {c2}" },
	{ "%d丢出了怪物生成器%d",               "{p1} usou o gerador de monstros {2}" },
	{ "%d激活了生成区域%d",                 "{p1} ativou a \xc3\xa1rea de gera\xc3\xa7\xc3\xa3o {2}" },
	{ "%d激活生成区域出错",                 "{p1} tentou ativar uma \xc3\xa1rea de gera\xc3\xa7\xc3\xa3o (erro)" },
	{ "%d取消了生成区域%d",                 "{p1} desativou a \xc3\xa1rea de gera\xc3\xa7\xc3\xa3o {2}" },
	{ "%d取消生成区域出错",                 "{p1} tentou desativar uma \xc3\xa1rea de gera\xc3\xa7\xc3\xa3o (erro)" },
	{ "%d创建了%d个怪物%d(%d)",             "{p1} criou {2}x o monstro [{4}]" },
	{ "%d激活了玩家%d的调试命令",            "{p1} ativou os comandos de depura\xc3\xa7\xc3\xa3o de {p2}" },
	{ "%d对玩家%d进行了洗点",               "{p1} redistribuiu os pontos de {p2}" },
	{ "%d查询玩家%d的物品%d",               "{p1} consultou {i3} de {p2}" },
	{ "%d删除玩家%d的物品%d(%d个)",          "{p1} apagou {4}x {i3} de {p2}" },
	{ "%d开启活动%d",                      "{p1} iniciou o evento {2}" },
	{ "%d开启活动出错",                    "{p1} tentou iniciar um evento (erro)" },
	{ "%d关闭活动%d",                      "{p1} encerrou o evento {2}" },
	{ "%d关闭活动出错",                    "{p1} tentou encerrar um evento (erro)" },
	{ "%d跳转DS服务器 flag=%d worldtag=%d", "{p1} foi para o servidor DS (mapa {3})" },
	{ "%d跳转DS服务器出错 errid=%d",        "{p1} tentou ir para o servidor DS (erro {2})" },
	{ "用户%d执行了内部命令19",              "" },     // GOTO: the gs logs the jump with the position
	{ "用户%d执行了内部命令%d",              "{p1} usou o comando de GM n\xc2\xba {2}" },
	{ " unstuck roleid %d -> tag %d (%f,%f,%f)", "{p1} foi desatolado para o mapa {2} ({c3})" },
	{ " tp roleid %d -> tag %d (%d,%d,%d)",      "{p1} foi teleportado para o mapa {2} ({c3})" },
};

static std::string gm_word(const std::string &w)
{
	if (w == "现形") return T("vis\xc3\xadvel");
	if (w == "隐身") return T("invis\xc3\xadvel");
	if (w == "无敌") return T("invenc\xc3\xadvel");
	if (w == "正常") return T("normal");
	return w;
}

std::string act_gm(const std::string &raw)
{
	std::string text = to_utf8_display(raw);
	if (text.find("服务器") == 0) return std::string();     // map start: server switches
	std::vector<std::string> caps;
	for (const GmFmt &g : g_gm) {
		if (!match_fmt(g.fmt, text, caps)) continue;
		std::string out, o = T(g.out);
		for (size_t i = 0; i < o.size(); ++i) {
			if (o[i] != '{') { out += o[i]; continue; }
			size_t e = o.find('}', i);
			std::string tok = o.substr(i + 1, e - i - 1);
			i = e;
			char k = isdigit((unsigned char)tok[0]) ? 0 : tok[0];
			size_t n = (size_t)atoi(tok.c_str() + (k ? 1 : 0));
			std::string v = n >= 1 && n <= caps.size() ? caps[n - 1] : std::string();
			if (k == 'p') out += act_role(atoi(v.c_str()));
			else if (k == 'i') out += item_label((unsigned)atoi(v.c_str()));
			else if (k == 's') out += gm_word(v);
			else if (k == 'c') {
				double x = atof(v.c_str()), z = n + 2 <= caps.size() ? atof(caps[n + 1].c_str()) : 0;
				char b[48];
				snprintf(b, sizeof(b), "%d, %d", (int)(x / 10 + 400), (int)(z / 10 + 550));
				out += b;
			}
			else out += v;
		}
		return out;
	}
	return "GM: " + text;    // not translated yet: as the gs wrote it
}

// ------------------------------------------------------------ chat

static std::string base64_decode(const std::string &in)
{
	static int T[256];
	static bool init = false;
	if (!init) {
		for (int i = 0; i < 256; ++i) T[i] = -1;
		const char *a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		for (int i = 0; i < 64; ++i) T[(unsigned char)a[i]] = i;
		init = true;
	}
	std::string out;
	int val = 0, bits = -8;
	for (unsigned char c : in) {
		if (T[c] < 0) break;
		val = (val << 6) | T[c];
		bits += 6;
		if (bits >= 0) { out += (char)((val >> bits) & 0xFF); bits -= 8; }
	}
	return out;
}

// the client's UTF-16LE message -> UTF-8, without its formatting codes
static std::string chat_text(const std::string &b64)
{
	std::string raw = base64_decode(b64);
	std::wstring w;
	for (size_t i = 0; i + 1 < raw.size(); i += 2) {
		wchar_t c = (wchar_t)((unsigned char)raw[i] | ((unsigned char)raw[i + 1] << 8));
		if (c < 0x20 || (c >= 0xE000 && c <= 0xF8FF) || c >= 0xFFF0) continue;
		w += c;
	}
	return narrow(w);
}

static const char *channel_name(int ch)
{
	switch (ch) {
	case 0:  return T("comum");
	case 1:  return T("mundo");
	case 2:  return T("grupo");
	case 3:  return T("cl\xc3\xa3");
	case 7:  return T("com\xc3\xa9rcio");
	case 11: return T("inst\xc3\xa2ncia");
	case 12: return T("super mundo");
	case 13: return T("batalha");
	case 14: return T("pa\xc3\xads");
	case 15: return T("global");
	default: return T("canal");
	}
}

bool act_chat(const std::string &line, std::string &text)
{
	if (line.compare(0, 7, "chat : ") != 0) return false;
	std::string rest = line.substr(7);
	size_t m = rest.find(" msg=");
	std::string msg = m == std::string::npos ? std::string() : chat_text(rest.substr(m + 5));
	int src = 0, n = 0;
	if (sscanf(rest.c_str(), "Chat: src=%d chl=%d", &src, &n) == 2)
		text = "[" + std::string(channel_name(n)) + "] " + act_role(src) + ": " + msg;
	else if (sscanf(rest.c_str(), "Whisper: src=%d dst=%d", &src, &n) == 2)
		text = T("[sussurro] ") + (src > 0 ? act_role(src) : std::string("?")) + " -> " + act_role(n) + ": " + msg;
	else if (sscanf(rest.c_str(), "Group: room=%d src=%d", &n, &src) == 2)
		text = T("[sala ") + std::to_string(n) + "] " + act_role(src) + ": " + msg;
	else if (sscanf(rest.c_str(), "Guild: src=%d fid=%d", &src, &n) == 2)
		text = T("[cl\xc3\xa3 ") + std::to_string(n) + "] " + act_role(src) + ": " + msg;
	else
		text = rest;
	return true;
}
