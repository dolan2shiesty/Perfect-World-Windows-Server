// server-wide rate events (exp, drop): kept in server.properties, applied
// through gdeliveryd (GMSetGameAttri) to every gs
#include "events.h"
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

// "90m", "2h", "1d", "1h30m" -> seconds (0 = invalid)
static long long parse_duration(const std::string &s)
{
	long long total = 0, num = 0;
	bool have = false;
	for (char ch : lower(s)) {
		if (isdigit((unsigned char)ch)) { num = num * 10 + (ch - '0'); have = true; continue; }
		long long unit = ch == 'd' ? 86400 : ch == 'h' ? 3600 : ch == 'm' ? 60 : ch == 's' ? 1 : 0;
		if (!unit || !have) return 0;
		total += num * unit;
		num = 0;
		have = false;
	}
	if (have) total += num * 60;   // bare number = minutes
	return total;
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

// factor x10 the server should have now; ends an expired event
static int event_wanted(RateEvent &e)
{
	int factor = (int)(atof(g_props.get(e.prop_rate).c_str()) * 10 + 0.5);
	if (factor < 10 || factor > 100 || factor % 5) factor = 10;
	if (e.switch_only && factor != 10) factor = 20;
	time_t until = parse_when(g_props.get(e.prop_until));
	if (factor != 10 && until && time(NULL) >= until) {
		g_props.set(e.prop_rate, "1");
		g_props.set(e.prop_until, "0");
		g_props.save();
		logf(e.cmd, C_YELLOW, "o evento de %s terminou - de volta ao normal (1x)", e.what);
		factor = 10;
	}
	return factor;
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
	int factor = event_wanted(e);
	int gen = g_auth.generation();
	if (!gen) return;                                    // gdeliveryd not connected
	if (gen != e.gen) { e.gen = gen; e.applied = 10; }   // a fresh gdeliveryd starts at 1x
	if (factor == e.applied) return;
	if (event_apply(e, factor)) {
		e.applied = factor;
		logf(e.cmd, C_GREEN, "%s do servidor agora: %gx", e.what, factor / 10.0);
	}
}

void events_loop()
{
	while (!g_mgr.quit) {
		event_tick(g_exp_event);
		event_tick(g_drop_event);
		for (int i = 0; i < 20 && !g_mgr.quit; ++i) Sleep(100);
	}
}

void event_command(RateEvent &e, const std::vector<std::string> &a)
{
	if (a.size() == 1) {
		int factor = event_wanted(e);
		time_t until = parse_when(g_props.get(e.prop_until));
		if (factor == 10) INFO("%s do servidor: 1x (normal) - para um evento: %s %s [duracao], ex: %s %s 3h", e.what, e.cmd,
		                       e.switch_only ? "on" : "<multiplicador>", e.cmd, e.switch_only ? "on" : "2");
		else if (until) INFO("%s do servidor: %gx ate %s (faltam %s)", e.what, factor / 10.0, format_when(until).c_str(),
		                     format_duration(until - time(NULL)).c_str());
		else INFO("%s do servidor: %gx (sem prazo; termine com: %s off)", e.what, factor / 10.0, e.cmd);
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
	g_props.set(e.prop_rate, rs);
	g_props.set(e.prop_until, factor != 10 && secs ? format_when(time(NULL) + (time_t)secs) : "0");
	g_props.save();
	if (factor == 10) INFO("evento de %s encerrado - normal (1x)", e.what);
	else if (secs) INFO("evento de %s: %gx por %s (ate %s)", e.what, factor / 10.0, format_duration(secs).c_str(),
	                    g_props.get(e.prop_until).c_str());
	else INFO("evento de %s: %gx sem prazo (termine com: %s off)", e.what, factor / 10.0, e.cmd);
	if (!g_auth.generation()) WARN("gdeliveryd nao esta conectado - sera aplicado quando o servidor subir");
	event_tick(e);
}
