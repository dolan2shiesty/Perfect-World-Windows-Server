// login bans: an account, a computer (hwid) or an IP. They live in accounts.db
// (table bans), so a site or panel can read and add them too. The auth checks
// them at every login (auth.h: find_ban, forbid_frame)
#include "bans.h"
#include "auth.h"

namespace {

std::string format_date(long long t)
{
	time_t tt = (time_t)t;
	struct tm lt;
	localtime_s(&lt, &tt);
	char b[32];
	strftime(b, sizeof(b), "%d/%m/%Y %H:%M", &lt);
	return b;
}

std::string format_left(long long s)
{
	long long d = s / 86400, h = s % 86400 / 3600, m = s % 3600 / 60;
	std::string r;
	if (d) r += std::to_string(d) + "d ";
	if (h) r += std::to_string(h) + "h ";
	if (m) r += std::to_string(m) + "min";
	r = trim(r);
	return r.empty() ? T("menos de 1min") : r;
}

// the text of the line after its first n words (keeps the spaces and accents of a reason)
std::string rest_of(const std::string &line, size_t n)
{
	size_t p = 0;
	for (size_t i = 0; i < n; ++i) {
		p = line.find_first_not_of(" \t", p);
		if (p == std::string::npos) return std::string();
		p = line.find_first_of(" \t", p);
		if (p == std::string::npos) return std::string();
	}
	return trim(line.substr(p));
}

bool is_ip(const std::string &s)
{
	in_addr a;
	return std::count(s.begin(), s.end(), '.') == 3 && inet_pton(AF_INET, s.c_str(), &a) == 1;
}

std::string kind_name(const std::string &k)
{
	return k == "hwid" ? T("computador") : k == "ip" ? "IP" : T("conta");
}

void list_bans()
{
	std::vector<Ban> v = g_accounts.active_bans();
	if (v.empty()) { INFO("nenhum banimento ativo"); return; }
	long long now = time(NULL);
	INFO("%u banimento(s) ativo(s):", (unsigned)v.size());
	for (const Ban &b : v) {
		std::string what = kind_name(b.kind) + " " + b.value;
		if (b.kind != "conta" && !b.account.empty()) what += T(" (da conta ") + b.account + ")";
		std::string when = b.until ? T("ate ") + format_date(b.until) + T(" (falta ") + format_left(b.until - now) + ")" : T("permanente");
		INFO("  #%d  %s - %s%s%s", b.id, what.c_str(), when.c_str(), b.reason.empty() ? "" : T(" - motivo: "), b.reason.c_str());
	}
	INFO("para tirar: unban <conta> (tira todos os daquela conta) ou unban <numero>");
}

void unban(const std::string &arg)
{
	bool by_id = !arg.empty() && arg.find_first_not_of("#0123456789") == std::string::npos && arg != "#";
	std::vector<Ban> v = by_id ? g_accounts.remove_bans(atoi(arg.c_str() + (arg[0] == '#')), "")
	                           : g_accounts.remove_bans(0, arg);
	if (v.empty()) { ERR("nenhum banimento ativo %s '%s' (veja em: bans)", by_id ? T("com o numero") : T("da conta"), arg.c_str()); return; }
	for (const Ban &b : v) INFO("banimento #%d tirado: %s %s", b.id, kind_name(b.kind).c_str(), b.value.c_str());
}

} // namespace

void ban_command(const std::vector<std::string> &a, const std::string &line)
{
	const std::string &c = a[0];
	if (c == "bans") { list_bans(); return; }
	if (c == "unban") {
		if (a.size() != 2) { ERR("uso: unban <conta> ou unban <numero> (numeros em: bans)"); return; }
		unban(a[1]);
		return;
	}
	if (a.size() < 2) {
		ERR("uso: %s <conta%s> [tempo] [motivo]  (ex: %s fulano 7d Uso de programa ilegal; sem tempo = permanente)",
		    c.c_str(), c == "ban-ip" ? T(" ou IP") : "", c.c_str());
		return;
	}

	Ban b;
	b.kind = c == "ban-hwid" ? "hwid" : c == "ban-ip" ? "ip" : "conta";
	Account acc;
	bool have_acc = g_accounts.find(a[1], acc);
	if (!have_acc)   // names are unique without regard to case: Fulano finds fulano
		for (const Account &x : g_accounts.all())
			if (lower(x.name) == lower(a[1])) { acc = x; have_acc = true; break; }
	if (b.kind == "ip" && is_ip(a[1])) {
		b.value = a[1];
	} else if (!have_acc) {
		ERR("a conta '%s' nao existe (veja em: accounts)", a[1].c_str());
		return;
	} else {
		b.account = acc.name;
		if (b.kind == "conta") b.value = acc.name;
		if (b.kind == "ip") {
			b.value = acc.last_ip;
			if (b.value.empty()) { ERR("a conta '%s' ainda nao entrou no jogo: nao ha IP para bloquear", acc.name.c_str()); return; }
		}
		if (b.kind == "hwid") {
			b.value = acc.last_hwid;
			if (b.value.empty()) {
				ERR("nao ha identificacao do computador da conta '%s' (ela ainda nao entrou com este pwserver, ou o client "
				    "nao conseguiu ler o hardware). Use ban ou ban-ip", acc.name.c_str());
				return;
			}
		}
	}
	if (b.kind == "ip" && b.value.compare(0, 4, "127.") == 0) {
		ERR("o IP %s e o proprio computador do servidor: bloquear ele impede todos que jogam daqui", b.value.c_str());
		return;
	}

	// [tempo] [motivo]: a first word that is not a time starts the reason
	size_t words = 2;
	long long secs = a.size() > 2 ? parse_duration(a[2]) : 0;
	if (secs > 0) words = 3;
	b.reason = rest_of(line, words);
	if (b.reason.size() > 200) { ERR("motivo muito longo (maximo 200 caracteres)"); return; }
	b.created = time(NULL);
	b.until = secs > 0 ? b.created + secs : 0;

	Ban old;
	if (g_accounts.find_ban(b.kind, b.value, old) && (!old.until || (b.until && old.until >= b.until))) {
		ERR("ja existe um banimento para %s %s (#%d, %s). Para mudar: unban %d e banir de novo", kind_name(b.kind).c_str(), b.value.c_str(),
		    old.id, old.until ? (T("ate ") + format_date(old.until)).c_str() : T("permanente"), old.id);
		return;
	}
	b.id = g_accounts.add_ban(b);
	if (!b.id) { ERR("nao foi possivel gravar o banimento no banco de contas"); return; }
	std::string who = kind_name(b.kind) + " " + b.value + (b.kind != "conta" && !b.account.empty() ? T(" (da conta ") + b.account + ")" : "");
	INFO("banido #%d: %s - %s%s%s", b.id, who.c_str(), b.until ? (T("ate ") + format_date(b.until)).c_str() : T("permanente"),
	     b.reason.empty() ? "" : T(" - motivo: "), b.reason.c_str());
	int kicked = g_auth.kick_banned(b);
	if (kicked) INFO("%d jogador(es) online derrubado(s)", kicked);
	if (b.kind != "conta") INFO("contas que entram desse %s tambem ficam bloqueadas; para tirar: unban %d", kind_name(b.kind).c_str(), b.id);
}
