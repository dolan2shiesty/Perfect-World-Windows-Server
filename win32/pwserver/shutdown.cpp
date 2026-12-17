// anunciar, and the restart / shutdown countdown (reiniciar, exit <tempo>, restart-schedule)
#include "shutdown.h"
#include "gnet.h"
#include "props.h"
#include "services.h"

// ------------------------------------------------------------------ the notice

// PublicChat (79) on the broadcast channel (GN_CHAT_CHANNEL_BROADCAST = 9) from roleid 0:
// gdeliveryd turns it into a ChatBroadCast (120) to every glinkd, and the client shows a
// broadcast from no player as the banner. Sent the way the other pwserver commands
// reach gdeliveryd: AnnounceLinkType (372) as a web tool first (gdeliveryd sends the
// ChatBroadCast to every connection on its port but that one).
bool announce(const std::string &text)
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (s == INVALID_SOCKET) return false;
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons(29100);
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bool ok = false;
	if (connect(s, (sockaddr *)&a, sizeof(a)) == 0) {
		OStream lt;
		lt.u8(0);   // LINK_TYPE_IWEB
		OStream chat;
		chat.u8(9 /* channel */).u8(0 /* emotion */).i32(0 /* roleid */).u32(0 /* localsid */)
		    .octets(utf8_to_utf16(text)).octets("");
		std::string req = frame(372, lt.b) + frame(79, chat.b);
		ok = ::send(s, req.data(), (int)req.size(), 0) == (int)req.size();
		Sleep(300);   // let gdeliveryd read it before the connection closes
	}
	closesocket(s);
	return ok;
}

void anunciar_command(const std::string &line)
{
	std::string text = trim(line.substr(std::min(line.size(), line.find_first_of(" \t") == std::string::npos
	                                                               ? line.size() : line.find_first_of(" \t"))));
	if (text.empty()) { ERR("uso: anunciar <texto>  (ex: anunciar Evento de EXP dobrada as 20h!)"); return; }
	if (text.size() > 300) { ERR("texto longo demais (maximo 300 caracteres)"); return; }
	if (announce(text)) logf("anuncio", C_YELLOW, "%s", text.c_str());
	else ERR("o gdeliveryd nao esta rodando - o aviso nao foi enviado");
}

// ------------------------------------------------------------------ the countdown

namespace {

std::mutex g_m;
int g_gen = 0;             // bumps on every start and cancel: a countdown thread stops when it changes
bool g_active = false;
bool g_exit = false;       // true: shut down and close; false: restart every service
time_t g_target = 0;

std::string format_clock(time_t when)
{
	char b[16];
	struct tm t;
	localtime_s(&t, &when);
	strftime(b, sizeof(b), "%H:%M:%S", &t);
	return b;
}

std::string when_text(long long secs)
{
	if (secs >= 120 || secs == 60) {
		long long m = (secs + 30) / 60;
		if (m >= 60 && m % 60 == 0) return std::to_string(m / 60) + (m == 60 ? T(" hora") : T(" horas"));
		return std::to_string(m) + (m == 1 ? T(" minuto") : T(" minutos"));
	}
	return std::to_string(secs) + (secs == 1 ? T(" segundo") : T(" segundos"));
}

void say(const std::string &text)
{
	logf("anuncio", C_YELLOW, "%s", text.c_str());
	if (!announce(text)) WARN("o gdeliveryd nao esta rodando - o aviso acima nao chegou aos jogadores");
}

void run(int gen, bool exit, time_t target, std::string reason)
{
	static const long long marks[] = { 3600, 1800, 900, 600, 300, 180, 120, 60, 30, 10 };
	auto when = [exit](const std::string &time) {
		char b[300];
		snprintf(b, sizeof(b), T(exit ? "O servidor vai desligar em %s." : "O servidor vai reiniciar em %s."), time.c_str());
		return std::string(b);
	};
	const std::string tail = reason.empty() ? "" : T(" Motivo: ") + reason;
	long long next_mark = -1;   // the next remaining time to announce
	bool first = true;
	for (;;) {
		{
			std::lock_guard<std::mutex> l(g_m);
			if (gen != g_gen || g_mgr.quit) return;
		}
		long long left = (long long)(target - time(NULL));
		if (left <= 60 && !g_auth.login_block) {
			g_auth.login_block = true;
			INFO("logins bloqueados ate o %s", exit ? T("desligamento") : T("reinicio"));
		}
		if (left <= 0) break;
		if (first) {
			say(when(when_text(left)) + tail);
			first = false;
			next_mark = -1;   // the next mark that does not say the same as this one
			for (long long mk : marks) if (mk < left && when_text(mk) != when_text(left)) { next_mark = mk; break; }
		} else if (next_mark > 0 && left <= next_mark) {
			say(when(when_text(next_mark)) + tail);
			long long cur = next_mark;
			next_mark = -1;
			for (long long mk : marks) if (mk < cur) { next_mark = mk; break; }
		}
		Sleep(250);
	}
	{
		std::lock_guard<std::mutex> l(g_m);
		if (gen != g_gen || g_mgr.quit) return;
		g_active = false;
	}
	if (exit) {
		say(T("O servidor está desligando agora."));
		shutdown_all();
		ExitProcess(0);
	}
	say(T("O servidor está reiniciando agora. Volte em alguns minutos."));
	WARN("reiniciando todos os servicos...");
	g_mgr.stop_all();
	g_auth.login_block = false;
	g_mgr.start_all();
}

void start(bool exit, long long secs, const std::string &reason, bool scheduled)
{
	int gen;
	time_t target = time(NULL) + secs;
	{
		std::lock_guard<std::mutex> l(g_m);
		gen = ++g_gen;
		g_active = true;
		g_exit = exit;
		g_target = target;
	}
	if (secs > 0)
		INFO("%s%s em %s (as %s) - para cancelar: cancelar", scheduled ? T("reinicio diario: ") : "",
		     exit ? T("desligando") : T("reiniciando"), when_text(secs).c_str(), format_clock(target).c_str());
	std::thread(run, gen, exit, target, reason).detach();
}

// "05:00,17:30" -> minutes of the day
std::vector<int> schedule_times(bool warn)
{
	std::vector<int> out;
	for (const std::string &part : split(g_props.get("restart-schedule"), ',')) {
		std::string t = trim(part);
		if (t.empty()) continue;
		int h = -1, m = -1;
		char extra;
		if (sscanf(t.c_str(), "%d:%d%c", &h, &m, &extra) != 2 || h < 0 || h > 23 || m < 0 || m > 59) {
			if (warn) WARN("restart-schedule: horario invalido '%s' (use HH:MM, ex: 05:00)", t.c_str());
			continue;
		}
		out.push_back(h * 60 + m);
	}
	return out;
}

// the next time of day after 'after' for each scheduled HH:MM
time_t next_occurrence(int minute_of_day, time_t after)
{
	struct tm t;
	localtime_s(&t, &after);
	t.tm_hour = minute_of_day / 60;
	t.tm_min = minute_of_day % 60;
	t.tm_sec = 0;
	t.tm_isdst = -1;
	time_t when = mktime(&t);
	while (when <= after) {
		t.tm_mday += 1;
		t.tm_isdst = -1;
		when = mktime(&t);
	}
	return when;
}

}  // namespace

void countdown_command(bool exit, const std::vector<std::string> &a)
{
	// exit with no time keeps closing at once (handled by the console)
	long long secs = a.size() >= 2 ? parse_duration(a[1]) : 0;   // reiniciar with no time: now
	if (a.size() >= 2 && secs <= 0) {
		ERR("tempo invalido '%s' (ex: %s 10m, %s 1h, %s 30s)", a[1].c_str(), a[0].c_str(), a[0].c_str(), a[0].c_str());
		return;
	}
	if (secs > 24 * 3600) { ERR("o tempo maximo e 24h"); return; }
	std::string reason;
	for (size_t i = 2; i < a.size(); ++i) reason += (reason.empty() ? "" : " ") + a[i];
	{
		std::lock_guard<std::mutex> l(g_m);
		if (g_active) {
			ERR("ja ha um %s marcado para as %s - use cancelar antes", g_exit ? T("desligamento") : T("reinicio"),
			    format_clock(g_target).c_str());
			return;
		}
	}
	start(exit, secs, reason, false);
}

void cancel_command()
{
	bool was_exit;
	{
		std::lock_guard<std::mutex> l(g_m);
		if (!g_active) { INFO("nao ha reinicio nem desligamento marcado"); return; }
		was_exit = g_exit;
		++g_gen;
		g_active = false;
	}
	g_auth.login_block = false;
	say(T(was_exit ? "O desligamento do servidor foi cancelado." : "O reinício do servidor foi cancelado."));
}

void schedule_loop()
{
	std::vector<int> times = schedule_times(true);
	if (times.empty()) return;
	long long warn = parse_duration(g_props.get("restart-warning"));
	if (warn <= 0) warn = 600;
	time_t now = time(NULL);
	std::vector<time_t> next;
	for (int m : times) next.push_back(next_occurrence(m, now));
	{
		time_t first = *std::min_element(next.begin(), next.end());
		INFO("reinicio diario as %s; proximo: %s", g_props.get("restart-schedule").c_str(), format_clock(first).c_str());
	}
	while (!g_mgr.quit) {
		Sleep(1000);
		now = time(NULL);
		for (size_t i = 0; i < next.size(); ++i) {
			if (now < next[i] - warn) continue;
			time_t target = next[i];
			next[i] = next_occurrence(times[i], target);
			bool busy;
			{
				std::lock_guard<std::mutex> l(g_m);
				busy = g_active;
			}
			if (busy) { INFO("reinicio diario das %s ignorado: ja ha um marcado", format_clock(target).c_str()); continue; }
			if (now >= target) continue;   // missed (the PC was asleep): wait for the next day
			start(false, (long long)(target - now), "", true);
		}
	}
}
