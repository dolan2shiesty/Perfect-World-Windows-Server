// server-wide rate events (exp, drop): kept in server.properties, applied
// through gdeliveryd (GMSetGameAttri) to every gs
#include "events.h"
#include "schedule.h"
#include "shutdown.h"
#include "services.h"

// "2026-12-05 21:00" <-> time_t (local time)
static time_t parse_when(const std::string &s)
{
	struct tm t = {};
	if (sscanf(s.c_str(), "%d-%d-%d %d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min) != 5) return 0;
	t.tm_year -= 1900;
	t.tm_mon -= 1;
	t.tm_isdst = -1;
	return mktime(&t);
}

std::string format_when(time_t when)
{
	char b[32];
	struct tm t;
	localtime_s(&t, &when);
	strftime(b, sizeof(b), "%Y-%m-%d %H:%M", &t);
	return b;
}

static std::string format_duration(long long secs)
{
	char b[32];
	if (secs >= 86400) snprintf(b, sizeof(b), "%lldd%02lldh", secs / 86400, secs % 86400 / 3600);
	else snprintf(b, sizeof(b), "%lldh%02lldm", secs / 3600, secs % 3600 / 60);
	return b;
}

// EXP takes a multiplier (gs: factor x10, 1.0 .. 10.0); the item drop is the
// server's on/off "double drop" switch (gs: double_drop = 2 rolls per kill)
RateEvent g_exp_event  = { "exp",  "EXP",            "exp-rate",  "exp-rate-until",  204 /* PRV_DOUBLEEXP */,    false };
RateEvent g_drop_event = { "drop", "drop de itens",  "drop-rate", "drop-rate-until", 212 /* PRV_DOUBLEOBJECT */, true };

// factor x10 the server should have now; ends an expired event. The one set by
// command wins over the scheduled one; scheduled = when that one ends (0 = not it)
static int event_wanted(RateEvent &e, time_t &scheduled)
{
	scheduled = 0;
	int factor = (int)(atof(g_props.get(e.prop_rate).c_str()) * 10 + 0.5);
	if (factor < 10 || factor > 100 || factor % 5) factor = 10;
	if (e.switch_only && factor != 10) factor = 20;
	time_t until = parse_when(g_props.get(e.prop_until));
	if (factor != 10 && until && time(NULL) >= until) {
		g_props.set(e.prop_rate, "1");
		g_props.set(e.prop_until, "0");
		g_props.save();
		logf(e.cmd, C_YELLOW, "o evento de %s terminou - de volta ao normal (1x)", T(e.what));
		factor = 10;
	}
	if (factor == 10) {
		time_t now = time(NULL), end;
		int rate = scheduled_rate(e.switch_only, now, end);
		if (rate != 10 && now >= e.skip_until) { scheduled = end; return rate; }
	}
	return factor;
}

static std::string players_text(const RateEvent &e, int factor)
{
	if (e.switch_only) return T("drop em dobro");
	char b[32];
	snprintf(b, sizeof(b), "EXP %gx", factor / 10.0);
	return b;
}

// GMSetGameAttri (377) to gdeliveryd. pwserver announces itself as a web tool
// (AnnounceLinkType 372, type 0) so gdeliveryd does not take the short
// connection for a glinkd. The value is the factor x10 (gs serverstat.cpp)
static bool event_apply(RateEvent &e, int factor)
{
	OStream val;
	val.u8(e.switch_only ? (factor > 10 ? 1 : 0) : (uint8_t)factor);
	OStream arg;
	arg.i32(0 /* gmroleid */).u32(0 /* localsid */).u8(e.attr).octets(val.b);
	OStream lt;
	lt.u8(0);   // LINK_TYPE_IWEB
	std::string res;
	return gnet_rpc(29100, 377, arg.b, res, 5000, frame(372, lt.b)) && res.size() >= 4 && IStream(res).i32() == 0;
}

static void event_tick(RateEvent &e)
{
	std::lock_guard<std::mutex> l(e.m);
	time_t scheduled;
	int factor = event_wanted(e, scheduled);
	int gen = g_auth.generation();
	if (!gen) return;                                    // gdeliveryd not connected
	if (gen != e.gen) { e.gen = gen; e.applied = 10; }   // a fresh gdeliveryd starts at 1x
	if (factor != e.applied) {
		if (!event_apply(e, factor)) return;
		e.applied = factor;
		logf(e.cmd, C_GREEN, "%s do servidor agora: %gx", T(e.what), factor / 10.0);
	}
	int told = scheduled ? factor : 10;
	if (told == e.told) return;
	if (told != 10) {
		e.started = players_text(e, told);
		e.until = T(" até ") + format_when(scheduled).substr(11);
	}
	else if (factor == 10) e.ended = players_text(e, e.told);
	e.told = told;
}

// scheduled events that started or ended: one notice for both exp and drop
static void tell_players()
{
	std::string started, until, ended;
	for (RateEvent *e : { &g_exp_event, &g_drop_event }) {
		std::lock_guard<std::mutex> l(e->m);
		if (!e->started.empty()) {   // "EXP 2x + drop em dobro até 23:00", the time once when it is the same
			if (!started.empty()) started = (until == e->until ? started : started + until) + " + ";
			started += e->started;
			until = e->until;
		}
		if (!e->ended.empty()) ended += (ended.empty() ? "" : " + ") + e->ended;
		e->started.clear();
		e->ended.clear();
	}
	if (!g_props.getb("event-announce")) return;
	if (!ended.empty()) ended = T("Evento encerrado: ") + ended;
	if (!started.empty()) started = T("Começou o evento: ") + started + until + "!";
	for (const std::string &t : { ended, started })
		if (!t.empty() && announce(t)) logf("anuncio", C_YELLOW, "%s", t.c_str());
}

void events_loop()
{
	while (!g_mgr.quit) {
		event_tick(g_exp_event);
		event_tick(g_drop_event);
		tell_players();
		for (int i = 0; i < 20 && !g_mgr.quit; ++i) Sleep(100);
	}
}

void event_command(RateEvent &e, const std::vector<std::string> &a)
{
	if (a.size() == 1) {
		std::lock_guard<std::mutex> l(e.m);
		time_t scheduled;
		int factor = event_wanted(e, scheduled);
		time_t until = scheduled ? scheduled : parse_when(g_props.get(e.prop_until));
		if (factor == 10) INFO("%s do servidor: 1x (normal) - para um evento: %s %s [duracao], ex: %s %s 3h", T(e.what), e.cmd,
		                       e.switch_only ? "on" : T("<multiplicador>"), e.cmd, e.switch_only ? "on" : "2");
		else if (until) INFO("%s do servidor: %gx ate %s (faltam %s)", T(e.what), factor / 10.0, format_when(until).c_str(),
		                     format_duration(until - time(NULL)).c_str());
		else INFO("%s do servidor: %gx (sem prazo; termine com: %s off)", T(e.what), factor / 10.0, e.cmd);
		if (g_auth.generation() && e.applied != factor) WARN("ainda nao aplicado no gdeliveryd");
		return;
	}
	std::string m = lower(a[1]);
	for (char &ch : m) if (ch == ',') ch = '.';
	if (!m.empty() && m.back() == 'x') m.pop_back();
	if (e.switch_only && (m == "on" || m == "2")) m = "2";
	else if (e.switch_only && m != "off" && m != "1") {
		ERR("uso: %s on [duracao] (drop em dobro) ou %s off - ex: %s on 3h", e.cmd, e.cmd, e.cmd);
		return;
	}
	double rate = m == "off" || m == "normal" ? 1.0 : atof(m.c_str());
	int factor = (int)(rate * 10 + 0.5);
	if (rate <= 0 || factor < 10 || factor > 100 || factor % 5 || std::fabs(rate * 10 - factor) > 0.01) {
		ERR("multiplicador invalido: use de 1 a 10, em passos de 0.5 (ex: 1.5, 2, 3) ou off");
		return;
	}
	long long secs = 0;
	if (a.size() >= 3) {
		secs = parse_duration(a[2]);
		if (secs <= 0) { ERR("duracao invalida: use por exemplo 30m, 2h, 1d ou 1h30m"); return; }
	}
	char rs[16];
	snprintf(rs, sizeof(rs), "%g", factor / 10.0);
	{
		std::lock_guard<std::mutex> l(e.m);
		time_t end;
		e.skip_until = factor == 10 && scheduled_rate(e.switch_only, time(NULL), end) != 10 ? end : 0;
		if (e.skip_until) INFO("o evento agendado de agora tambem para; a agenda volta a valer depois de %s", format_when(end).c_str());
	}
	g_props.set(e.prop_rate, rs);
	g_props.set(e.prop_until, factor != 10 && secs ? format_when(time(NULL) + (time_t)secs) : "0");
	g_props.save();
	if (factor == 10) INFO("evento de %s encerrado - normal (1x)", T(e.what));
	else if (secs) INFO("evento de %s: %gx por %s (ate %s)", T(e.what), factor / 10.0, format_duration(secs).c_str(),
	                    g_props.get(e.prop_until).c_str());
	else INFO("evento de %s: %gx sem prazo (termine com: %s off)", T(e.what), factor / 10.0, e.cmd);
	if (!g_auth.generation()) WARN("gdeliveryd nao esta conectado - sera aplicado quando o servidor subir");
	event_tick(e);
}
