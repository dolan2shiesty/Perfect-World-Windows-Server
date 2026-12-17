// weekly rate events (eventos, event-schedule) and repeated notices (avisos, avisos.txt)
#include "schedule.h"
#include "events.h"
#include "services.h"
#include "shutdown.h"

// ------------------------------------------------------------------ event-schedule

namespace {

// "sab 20:00-23:00 exp 2 drop"; several separated by ';'
struct Slot
{
	unsigned days = 0;         // bit 0 = Sunday
	int start = 0, end = 0;    // minutes of the day; end > 1440 = past midnight
	int exp = 10;              // multiplier x10 (10 = none)
	bool drop = false;
	std::string text;          // as written
};

int day_of(const std::string &s)   // any word that starts with the abbreviation; -1 = unknown
{
	static const struct { const char *prefix; int day; } names[] = {
		{ "dom", 0 }, { "seg", 1 }, { "ter", 2 }, { "qua", 3 }, { "qui", 4 }, { "sex", 5 }, { "sab", 6 }, { "sáb", 6 },
		{ "sun", 0 }, { "mon", 1 }, { "tue", 2 }, { "wed", 3 }, { "thu", 4 }, { "fri", 5 }, { "sat", 6 },
		{ "周日", 0 }, { "周天", 0 }, { "周一", 1 }, { "周二", 2 }, { "周三", 3 }, { "周四", 4 }, { "周五", 5 }, { "周六", 6 },
	};
	for (const auto &n : names) if (s.compare(0, strlen(n.prefix), n.prefix) == 0) return n.day;
	return -1;
}

bool parse_days(const std::string &s, unsigned &days)   // "sab", "seg-sex", "sab,dom", "todos"
{
	days = 0;
	for (const std::string &part : split(lower(s), ',')) {
		if (part.empty()) continue;
		bool all = false;
		for (const char *w : { "todos", "diario", "daily", "all", "everyday", "每天" }) if (part == w) all = true;
		if (all) { days = 127; continue; }
		size_t dash = part.find('-');
		int a = day_of(part.substr(0, dash)), b = dash == std::string::npos ? a : day_of(part.substr(dash + 1));
		if (a < 0 || b < 0) return false;
		for (int d = a; ; d = (d + 1) % 7) { days |= 1u << d; if (d == b) break; }
	}
	return days != 0;
}

int parse_clock(const std::string &s)   // "20:00", "20h30", "20h" -> minutes; -1 = invalid
{
	size_t i = 0;
	int h = 0, m = 0;
	while (i < s.size() && i < 2 && isdigit((unsigned char)s[i])) h = h * 10 + (s[i++] - '0');
	if (!i || i >= s.size() || (s[i] != ':' && s[i] != 'h')) return -1;
	bool colon = s[i++] == ':';
	if (i < s.size() || colon) {
		if (s.size() - i != 2 || !isdigit((unsigned char)s[i]) || !isdigit((unsigned char)s[i + 1])) return -1;
		m = (s[i] - '0') * 10 + s[i + 1] - '0';
	}
	return h > 24 || m > 59 || (h == 24 && m) ? -1 : h * 60 + m;
}

bool parse_slot(const std::string &text, Slot &s)
{
	std::vector<std::string> w = split_ws(lower(text));
	if (w.size() < 3 || !parse_days(w[0], s.days)) return false;
	size_t dash = w[1].find('-');
	if (dash == std::string::npos) return false;
	s.start = parse_clock(w[1].substr(0, dash));
	s.end = parse_clock(w[1].substr(dash + 1));
	if (s.start < 0 || s.start >= 1440 || s.end < 0 || s.start == s.end) return false;
	if (s.end < s.start) s.end += 1440;
	for (size_t i = 2; i < w.size(); ++i) {
		if (w[i] == "drop") s.drop = true;
		else if (w[i] == "exp" && i + 1 < w.size()) {
			std::string m = w[++i];
			for (char &ch : m) if (ch == ',') ch = '.';
			if (!m.empty() && m.back() == 'x') m.pop_back();
			char *rest = nullptr;
			double rate = strtod(m.c_str(), &rest);
			s.exp = (int)(rate * 10 + 0.5);
			if (m.empty() || *rest || s.exp <= 10 || s.exp > 100 || s.exp % 5 || std::fabs(rate * 10 - s.exp) > 0.01) return false;
		}
		else return false;
	}
	s.text = trim(text);
	return s.drop || s.exp > 10;
}

std::vector<Slot> slots(bool warn = false)
{
	std::vector<Slot> v;
	for (const std::string &raw : split(g_props.get("event-schedule"), ';')) {
		if (trim(raw).empty()) continue;
		Slot s;
		if (parse_slot(raw, s)) v.push_back(s);
		else if (warn) WARN("event-schedule: evento invalido '%s' (ex: sab 20:00-23:00 exp 2 drop)", trim(raw).c_str());
	}
	return v;
}

// local time 'minute' of the day that is 'offset' days after the one of 'now'
time_t day_time(time_t now, int offset, int minute, int *weekday = nullptr)
{
	struct tm t;
	localtime_s(&t, &now);
	if (weekday) *weekday = ((t.tm_wday + offset) % 7 + 7) % 7;
	t.tm_mday += offset;
	t.tm_hour = minute / 60;
	t.tm_min = minute % 60;
	t.tm_sec = 0;
	t.tm_isdst = -1;
	return mktime(&t);
}

// the occurrence in effect at 'now' or the next one
bool occurrence(const Slot &s, time_t now, time_t &from, time_t &until)
{
	for (int off = -1; off <= 7; ++off) {
		int wd;
		from = day_time(now, off, s.start, &wd);
		until = day_time(now, off, s.end);
		if ((s.days & (1u << wd)) && now < until) return true;
	}
	return false;
}

std::string clock_text(time_t when) { return format_when(when).substr(11); }

std::string what_text(const Slot &s)   // for the players: "EXP 2x + drop em dobro"
{
	char b[32] = "";
	if (s.exp > 10) snprintf(b, sizeof(b), "EXP %gx", s.exp / 10.0);
	return std::string(b) + (s.exp > 10 && s.drop ? " + " : "") + (s.drop ? T("drop em dobro") : "");
}

std::string day_name(time_t when)
{
	static const char *names[] = { "domingo", "segunda", "terça", "quarta", "quinta", "sexta", "sábado" };
	struct tm t;
	localtime_s(&t, &when);
	return T(names[t.tm_wday]);
}

// {evento} of avisos.txt: the event in effect, or the next one; empty = none
std::string event_text()
{
	time_t now = time(NULL), best_from = 0, best_until = 0;
	Slot best;
	for (const Slot &s : slots()) {
		time_t from, until;
		if (occurrence(s, now, from, until) && (!best_from || from < best_from)) { best = s; best_from = from; best_until = until; }
	}
	if (!best_from) return std::string();
	if (best_from <= now) return what_text(best) + T(" até ") + clock_text(best_until);
	return what_text(best) + " - " + day_name(best_from) + " " + clock_text(best_from) + "-" + clock_text(best_until);
}

}  // namespace

int scheduled_rate(bool drop, time_t now, time_t &until)
{
	int best = 10;
	until = 0;
	for (const Slot &s : slots()) {
		int rate = drop ? (s.drop ? 20 : 10) : s.exp;
		time_t from, end;
		if (rate == 10 || !occurrence(s, now, from, end) || from > now) continue;
		if (rate > best || (rate == best && end > until)) { best = rate; until = end; }
	}
	return best;
}

void schedule_command(const std::vector<std::string> &a)
{
	std::string sub = a.size() > 1 ? lower(a[1]) : std::string();
	std::vector<Slot> v = slots(true);
	auto save = [&] {
		std::string all;
		for (const Slot &s : v) all += (all.empty() ? "" : "; ") + s.text;
		g_props.set("event-schedule", all);
		g_props.save();
	};
	if (sub == "add" || sub == "adicionar") {
		std::string text;
		for (size_t i = 2; i < a.size(); ++i) text += (text.empty() ? "" : " ") + a[i];
		Slot s;
		if (text.find_first_of(";#") != std::string::npos || !parse_slot(text, s)) {
			ERR("uso: eventos add <dias> <inicio>-<fim> [exp <mult>] [drop]  (ex: eventos add sab 20:00-23:00 exp 2 drop)");
			INFO("dias: dom seg ter qua qui sex sab, seg-sex, sab,dom ou todos");
			return;
		}
		v.push_back(s);
		save();
		INFO("evento agendado: %s", s.text.c_str());
	}
	else if (sub == "remove" || sub == "remover") {
		int n = a.size() == 3 && is_number(a[2]) ? atoi(a[2].c_str()) : 0;
		if (n < 1 || n > (int)v.size()) { ERR("uso: eventos remove <numero> (o numero aparece em: eventos)"); return; }
		INFO("evento removido: %s", v[n - 1].text.c_str());
		v.erase(v.begin() + (n - 1));
		save();
	}
	else if (!sub.empty()) { ERR("uso: eventos | eventos add <dias> <inicio>-<fim> [exp <mult>] [drop] | eventos remove <numero>"); return; }
	if (v.empty()) { INFO("nenhum evento agendado (ex: eventos add sab 20:00-23:00 exp 2 drop)"); return; }
	time_t now = time(NULL);
	for (size_t i = 0; i < v.size(); ++i) {
		time_t from, until;
		if (!occurrence(v[i], now, from, until)) continue;
		if (from <= now) INFO("  %d. %s - acontecendo agora, ate %s", (int)i + 1, v[i].text.c_str(), format_when(until).c_str());
		else INFO("  %d. %s - proximo: %s", (int)i + 1, v[i].text.c_str(), format_when(from).c_str());
	}
}

// ------------------------------------------------------------------ avisos.txt

static std::mutex g_notice_m;
static time_t g_notice_next = 0;      // 0 = off
static size_t g_notice_index = 0;

static std::string notices_file() { return g_mgr.base + "\\avisos.txt"; }

static std::vector<std::string> notices(bool warn = false)
{
	std::vector<std::string> v;
	std::string text;
	if (!read_file(notices_file(), text)) return v;
	if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
	if (!valid_utf8(text)) {   // saved as ANSI
		int n = MultiByteToWideChar(CP_ACP, 0, text.data(), (int)text.size(), NULL, 0);
		std::wstring w(n, L'\0');
		MultiByteToWideChar(CP_ACP, 0, text.data(), (int)text.size(), &w[0], n);
		text = narrow(w);
	}
	for (const std::string &raw : split(text, '\n')) {
		std::string l = trim(raw);
		if (l.empty() || l[0] == '#') continue;
		if (l.size() > 300) { if (warn) WARN("avisos.txt: texto longo demais, ignorado (maximo 300 caracteres): %.60s...", l.c_str()); continue; }
		v.push_back(l);
	}
	return v;
}

// the text to send; empty = it talks about an event and there is none
static std::string expand(std::string t)
{
	for (const char *key : { "{evento}", "{event}" })
		for (size_t p = 0; (p = t.find(key, p)) != std::string::npos; ) {
			std::string e = event_text();
			if (e.empty()) return std::string();
			t.replace(p, strlen(key), e);
			p += e.size();
		}
	return t;
}

// sends the next message of the file (skipping those with nothing to say)
static bool send_next(std::string &sent)
{
	std::vector<std::string> v = notices();
	std::string text;
	{
		std::lock_guard<std::mutex> l(g_notice_m);
		for (size_t i = 0; i < v.size() && text.empty(); ++i) text = expand(v[g_notice_index++ % v.size()]);
	}
	if (text.empty() || !announce(text)) return false;
	sent = text;
	return true;
}

static long long notice_interval()   // seconds; 0 = off
{
	std::string s = lower(g_props.get("notice-interval"));
	long long secs = s.empty() || s == "0" || s == "off" ? 0 : parse_duration(s);
	return secs > 0 ? std::max(60LL, secs) : 0;
}

static bool anyone_in_game()
{
	for (auto &o : g_auth.list_online()) if (o.roleid) return true;
	return false;
}

void schedule_start()
{
	if (!file_exists(notices_file()))
		write_file(notices_file(), "\xEF\xBB\xBF" + std::string(T(
			"# Avisos automaticos: um por linha, enviados um de cada vez a todos os jogadores.\r\n"
			"# Ligue com o comando: avisos 30m  (ou notice-interval no server.properties)\r\n"
			"# As mudancas neste arquivo valem na hora. Linhas com # sao ignoradas.\r\n"
			"# {evento} vira o evento agendado atual ou o proximo (sem evento, a linha e pulada).\r\n"
			"# Exemplos (apague o # para usar):\r\n"
			"#Respeite os outros jogadores.\r\n"
			"#Evento: {evento}\r\n")));
	slots(true);
	long long secs = notice_interval();
	std::string s = lower(g_props.get("notice-interval"));
	if (!secs && !s.empty() && s != "0" && s != "off") WARN("notice-interval: intervalo invalido '%s' (ex: 30m, 1h)", s.c_str());
	std::lock_guard<std::mutex> l(g_notice_m);
	g_notice_next = secs ? time(NULL) + secs : 0;
}

void notices_loop()
{
	while (!g_mgr.quit) {
		Sleep(1000);
		{
			std::lock_guard<std::mutex> l(g_notice_m);
			if (!g_notice_next || time(NULL) < g_notice_next) continue;
			long long secs = notice_interval();
			g_notice_next = secs ? time(NULL) + secs : 0;
		}
		std::string sent;
		if (anyone_in_game() && send_next(sent)) logf("anuncio", C_YELLOW, "%s", sent.c_str());
	}
}

void notices_command(const std::vector<std::string> &a)
{
	std::string sub = a.size() > 1 ? lower(a[1]) : std::string();
	if (sub == "agora" || sub == "now") {
		std::string sent;
		if (notices(true).empty()) ERR("avisos.txt nao tem nenhum aviso");
		else if (send_next(sent)) logf("anuncio", C_YELLOW, "%s", sent.c_str());
		else ERR("nenhum aviso enviado: o gdeliveryd nao esta rodando, ou os avisos falam de {evento} e nao ha evento agendado");
		return;
	}
	if (!sub.empty()) {
		long long secs = sub == "off" || sub == "0" ? 0 : parse_duration(sub);
		if (secs < 60 && sub != "off" && sub != "0") { ERR("uso: avisos [<intervalo> | off | agora]  (ex: avisos 30m; minimo 1m)"); return; }
		g_props.set("notice-interval", secs ? sub : "0");
		g_props.save();
		std::lock_guard<std::mutex> l(g_notice_m);
		g_notice_next = secs ? time(NULL) + secs : 0;
	}
	std::vector<std::string> v = notices(true);
	time_t next;
	{
		std::lock_guard<std::mutex> l(g_notice_m);
		next = g_notice_next;
	}
	if (next) INFO("avisos automaticos: a cada %s, proximo as %s", g_props.get("notice-interval").c_str(), clock_text(next).c_str());
	else INFO("avisos automaticos: desligados (ligar: avisos 30m)");
	if (v.empty()) WARN("avisos.txt nao tem nenhum aviso: escreva um por linha");
	for (size_t i = 0; i < v.size(); ++i) INFO("  %d. %s", (int)i + 1, v[i].c_str());
}
