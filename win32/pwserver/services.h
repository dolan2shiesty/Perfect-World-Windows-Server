// the daemons: working dirs, configs, start/stop order, watchdog, maps
#pragma once
#include "auth.h"
#include "actions.h"
#include "mapnames.h"

void updater_stop();  // updater.cpp

std::string item_label(unsigned id);      // players.cpp: "Nome [id]"

// "1.234 moedas"
inline std::string money_label(long long m)
{
	std::string s = std::to_string(m < 0 ? -m : m), out;
	for (size_t i = 0; i < s.size(); ++i) {
		if (i && (s.size() - i) % 3 == 0) out += '.';
		out += s[i];
	}
	return (m < 0 ? "-" : "") + out + (m == 1 ? T(" moeda") : T(" moedas"));
}

// gold of the cash shop (100 = 1 gold): "2.500.000 gold", "12,50 gold"
inline std::string gold_label(long long cash)
{
	std::string s = money_label(cash / 100);              // "1.234 moedas"
	s = s.substr(0, s.find(' '));
	if (cash % 100) {
		char c[8];
		snprintf(c, sizeof(c), ",%02d", (int)(cash < 0 ? -cash : cash) % 100);
		s += c;
	}
	return s + T(" gold");
}

inline bool port_open(int port)
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons((u_short)port);
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bool ok = connect(s, (sockaddr *)&a, sizeof(a)) == 0;
	if (ok && port == 29100) {
		// gdeliveryd takes any connection on its link port for a glinkd and logs
		// "Disconnect from linkserver" when it closes; announce as a web tool
		// (AnnounceLinkType 372, LINK_TYPE_IWEB) so the probe is not logged
		std::string lt(1, '\0');
		std::string f = frame(372, lt);
		send(s, f.data(), (int)f.size(), 0);
		Sleep(200);   // let gdeliveryd read it before the close
	}
	closesocket(s);
	return ok;
}

inline bool port_free(int port, const char *bind_addr = "0.0.0.0")
{
	SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	BOOL excl = TRUE;
	setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&excl, sizeof(excl));
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons((u_short)port);
	a.sin_addr.s_addr = inet_addr(bind_addr);
	bool ok = bind(s, (sockaddr *)&a, sizeof(a)) == 0;
	closesocket(s);
	return ok;
}

struct Service
{
	std::string name;
	std::string exe;                        // file in bin/
	std::vector<std::string> args;
	std::string workdir;                    // absolute
	int ready_port = 0;                     // 127.0.0.1 port that means "up"
	int ready_timeout = 60;                 // seconds
	std::string quit_file;                  // graceful stop: create it, wait for exit
	int quit_timeout = 0;
	int color = C_CYAN;
	bool optional = false;

	HANDLE proc = NULL;
	DWORD pid = 0;
	std::thread reader;
	bool wanted = false;                    // should be running
	std::atomic<bool> starting{false};      // start_one() is waiting for it
	std::vector<time_t> crashes;
};

// output of a service waiting to be logged (Manager::reader_loop)
struct OutputQueue
{
	enum { LIMIT = 64 << 20 };   // beyond this, messages are dropped (and counted)
	std::mutex m;
	std::condition_variable cv;
	std::string data;
	size_t dropped = 0;
	bool end = false;
};

class Manager
{
public:
	std::string base, bin, templates, run, gamed;
	HANDLE job = NULL;
	std::vector<std::unique_ptr<Service>> services;   // start order
	std::recursive_mutex m;
	std::atomic<bool> stopping{false};
	// gdeliveryd logs "mundo principal pronto" when the main world's gs registers
	// (it refuses logins until then) and "mundo principal desconectado" if it goes
	std::atomic<bool> main_world_ready{false};
	std::atomic<bool> quit{false};
	std::thread watchdog;
	std::thread follower;        // world2.formatlog

	std::string gsconf;          // gamed\gs.conf (instance list)
	bool gs_enabled = false;

	Service *find(const std::string &name)
	{
		std::lock_guard<std::recursive_mutex> l(m);
		for (size_t i = 0; i < services.size(); ++i)
			if (lower(services[i]->name) == lower(name)) return services[i].get();
		return nullptr;
	}

	// ---------------------------------------------------------------- maps (gs instances)

	struct MapInfo { std::string inst; int tag, index; std::string path; bool data; std::string name; };

	// gamed\maps.txt: "instance=name", editable by the admin
	std::map<std::string, std::string> map_names()
	{
		std::map<std::string, std::string> names;
		std::string text;
		if (!read_file(gamed + "\\maps.txt", text)) return names;
		if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);   // UTF-8 BOM
		for (const std::string &raw : split(text, '\n')) {
			std::string l = trim(raw);
			if (l.empty() || l[0] == '#' || l[0] == ';') continue;
			size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			std::string v = trim(l.substr(eq + 1));
			names[lower(trim(l.substr(0, eq)))] = T((valid_utf8(v) ? v : to_utf8_display(v)).c_str());   // a known name: in the current language
		}
		return names;
	}

	std::string map_label(const std::string &inst)
	{
		for (const MapInfo &mi : maps())
			if (mi.inst == inst) return mi.name.empty() ? inst : inst + " (" + mi.name + ")";
		return inst;
	}

	bool instance_exists(const std::string &inst)
	{
		return !conf_get(gsconf, "World_" + inst, "tag").empty() || !conf_get(gsconf, "Instance_" + inst, "tag").empty();
	}

	// no gamed\maps.txt: write one from the maps in gs.conf, named from mapnames.h
	void write_map_names()
	{
		std::string text = T("# Nomes dos mapas mostrados pelo pwserver (comandos maps, list, start/stop).\n"
		                   "# Formato: instancia=nome. Pode traduzir/editar a vontade.\n");
		int n = 0, named = 0;
		for (const std::string &sec : conf_sections(gsconf)) {
			std::string inst;
			if (sec.compare(0, 6, "World_") == 0) inst = sec.substr(6);
			else if (sec.compare(0, 9, "Instance_") == 0) inst = sec.substr(9);
			else continue;
			if (conf_get(gsconf, sec, "tag").empty()) continue;
			std::string name = known_map_name(lower(inst));
			text += inst + "=" + name + "\n";
			++n;
			if (!name.empty()) ++named;
		}
		if (!n) return;
		if (!write_file(gamed + "\\maps.txt", text)) { WARN("nao foi possivel criar gamed\\maps.txt"); return; }
		INFO("gamed\\maps.txt criado: %d mapas (%d com nome conhecido)", n, named);
	}

	std::vector<MapInfo> maps()
	{
		std::vector<MapInfo> v;
		std::map<std::string, std::string> names = map_names();
		for (const std::string &sec : conf_sections(gsconf)) {
			std::string inst;
			if (sec.compare(0, 6, "World_") == 0) inst = sec.substr(6);
			else if (sec.compare(0, 9, "Instance_") == 0) inst = sec.substr(9);
			else continue;
			std::string tag = conf_get(gsconf, sec, "tag");
			if (tag.empty()) continue;
			MapInfo mi;
			mi.inst = inst;
			mi.tag = atoi(tag.c_str());
			mi.index = atoi(conf_get(gsconf, sec, "index").c_str());
			mi.path = conf_get(gsconf, sec, "base_path");
			std::string p = mi.path;
			while (!p.empty() && (p.back() == '/' || p.back() == '\\')) p.pop_back();
			mi.data = !p.empty() && dir_exists(gamed + "\\config\\" + p);
			auto nm = names.find(lower(inst));
			if (nm != names.end()) mi.name = nm->second;
			v.push_back(mi);
		}
		return v;
	}

	static std::string gs_service_name(const std::string &inst) { return inst == "gs01" ? "gs" : "gs-" + inst; }
	static std::string instance_of(const std::string &service) { return service == "gs" ? "gs01" : service.substr(3); }

	// "gs", "gs01", "is61", "gs-is61", or a world tag ("161") -> instance name
	std::string resolve_instance(const std::string &arg)
	{
		std::string a = lower(arg);
		if (a == "gs") return "gs01";
		if (a.compare(0, 3, "gs-") == 0) a = a.substr(3);
		for (const MapInfo &mi : maps()) {
			if (lower(mi.inst) == a) return mi.inst;
			if (is_number(a) && mi.tag == atoi(a.c_str())) return mi.inst;
		}
		return std::string();
	}

	Service *add_gs(const std::string &inst)
	{
		std::lock_guard<std::recursive_mutex> l(m);
		if (Service *s = find(gs_service_name(inst))) return s;
		std::unique_ptr<Service> s(new Service);
		s->name = gs_service_name(inst);
		s->exe = "gs.exe";
		s->args = { inst, "gs.conf", "gmserver.conf", "gsalias.conf" };
		s->workdir = gamed;
		s->ready_port = 0;
		s->color = C_WHITE;
		services.push_back(std::move(s));
		return services.back().get();
	}

	// map name for a gs id (glinkd lineid = gs.conf index)
	std::string map_of_line(int line)
	{
		for (const MapInfo &mi : maps()) if (mi.index == line) return mi.inst;
		return std::string();
	}

	// ---------------------------------------------------------------- world2.formatlog

	// glinkd logs rolelogin/rolelogout/logout through the logservice; follow
	// the file to know which character each account is playing
	void follow_formatlog()
	{
		std::string conf, path = "./logs/world2.formatlog";
		if (read_file(run + "\\logservice\\logservice.conf", conf)) {
			std::string p = conf_get(conf, "logservice", "fd_formatlog");
			if (!p.empty()) path = p;
		}
		for (char &c : path) if (c == '/') c = '\\';
		if (!(path.size() > 1 && path[1] == ':')) path = run + "\\logservice\\" + path;
		long long pos = -1;   // -1: start at the current end (old sessions are history)
		std::string partial;
		while (!quit) {
			Sleep(500);
			HANDLE h = CreateFileW(widen(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			                       NULL, OPEN_EXISTING, 0, NULL);
			if (h == INVALID_HANDLE_VALUE) { if (pos < 0) pos = 0; continue; }
			LARGE_INTEGER size;
			GetFileSizeEx(h, &size);
			if (pos < 0 || size.QuadPart < pos) pos = pos < 0 ? size.QuadPart : 0;
			if (size.QuadPart > pos) {
				LARGE_INTEGER off;
				off.QuadPart = pos;
				SetFilePointerEx(h, off, NULL, FILE_BEGIN);
				std::string data((size_t)std::min<long long>(size.QuadPart - pos, 4 << 20), '\0');
				DWORD n = 0;
				ReadFile(h, &data[0], (DWORD)data.size(), &n, NULL);
				data.resize(n);
				pos += n;
				partial += data;
				size_t nl;
				while ((nl = partial.find('\n')) != std::string::npos) {
					formatlog_line(partial.substr(0, nl));
					partial.erase(0, nl + 1);
				}
			}
			CloseHandle(h);
		}
	}

	static int field(const std::string &line, const char *key)
	{
		std::string k = std::string(":") + key + "=";
		size_t p = line.find(k);
		return p == std::string::npos ? 0 : atoi(line.c_str() + p + k.size());
	}

	void formatlog_line(const std::string &line)
	{
		size_t p = line.find("formatlog:");
		if (p == std::string::npos) return;
		std::string rest = line.substr(p + 10);
		std::string kind = rest.substr(0, rest.find(':'));
		std::string args = rest.substr(kind.size());   // ":k=v:k=v..."
		if (kind == "rolelogin") g_auth.role_login(field(args, "userid"), field(args, "roleid"), field(args, "lineid"));
		else if (kind == "rolelogout") g_auth.role_logout(field(args, "userid"), field(args, "roleid"));
		else if (kind == "logout") g_auth.account_logout(field(args, "userid"));
	}

	// ---------------------------------------------------------------- setup

	bool setup()
	{
		services.reserve(512);   // maps are added at runtime: keep pointers/iterators stable
		bin = base + "\\bin";
		templates = base + "\\templates";
		run = base + "\\run";
		gamed = g_props.get("gamed-dir");
		if (gamed.empty()) gamed = "gamed";
		if (!(gamed.size() > 1 && (gamed[1] == ':' || gamed[0] == '\\' || gamed[0] == '/'))) gamed = base + "\\" + gamed;

		if (!dir_exists(bin) || !dir_exists(templates)) {
			ERR("pastas bin\\ e templates\\ nao encontradas ao lado do pwserver.exe");
			ERR("use a pasta gerada pelo build (build-win32\\dist)");
			return false;
		}

		job = CreateJobObjectW(NULL, NULL);
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
		li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
		SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));

		auto add = [&](const std::string &name, std::vector<std::string> args, int port, int color) -> Service * {
			std::unique_ptr<Service> s(new Service);
			s->name = name;
			s->exe = name + ".exe";
			s->args = args;
			s->workdir = run + "\\" + name;
			s->ready_port = port;
			s->color = color;
			services.push_back(std::move(s));
			return services.back().get();
		};

		// lay out the working directories (templates are copied only once,
		// so databases and edited files survive; gamesys.conf is regenerated
		// from templates + server.properties on every start)
		for (const char *d : { "logservice", "uniquenamed", "gamedbd", "gdeliveryd", "gfactiond", "glinkd" }) {
			std::string dst = run + "\\" + d;
			bool fresh = !dir_exists(dst);
			copy_tree(templates + "\\" + d, dst, false);
			if (fresh) INFO("criado run\\%s", d);
		}

		int zone = g_props.geti("zone-id"), aid = g_props.geti("aid");
		int link_port = g_props.geti("link-port"), auth_port = g_props.geti("auth-port");

		// ---- logservice
		{
			Service *s = add("logservice", { "logservice.conf" }, 11101, C_GRAY);
			patch(s, "logservice.conf", [&](std::string &c) { (void)c; });
			make_dirs(s->workdir + "\\logs");   // fd_log & co point into ./logs/
		}
		// ---- uniquenamed
		{
			Service *s = add("uniquenamed", { "gamesys.conf" }, 29401, C_CYAN);
			s->quit_file = s->workdir + "\\.quit";
			s->quit_timeout = 30;
			patch(s, "gamesys.conf", [&](std::string &c) {
				std::string t = conf_get(c, "storagewdb", "tables");
				for (const char *need : { "logicuid", "unamefamily" })
					if (("," + t + ",").find(std::string(",") + need + ",") == std::string::npos) t += std::string(",") + need;
				conf_set(c, "storagewdb", "tables", t);
				db_paths(c, "uniquenamed");
			});
		}
		// ---- gamedbd
		{
			Service *s = add("gamedbd", { "gamesys.conf" }, 29400, C_GREEN);
			s->quit_file = s->workdir + "\\.quit";
			s->quit_timeout = 30;
			patch(s, "gamesys.conf", [&](std::string &c) {
				conf_set(c, "GameDBServer", "zoneid", std::to_string(zone));
				conf_set(c, "GameDBServer", "aid", std::to_string(aid));
				conf_set(c, "GameDBServer", "accepted_zone_list", std::to_string(zone));
				db_paths(c, "gamedbd");
			});
		}
		// ---- gdeliveryd
		{
			Service *s = add("gdeliveryd", { "gamesys.conf" }, 29100, C_YELLOW);
			patch(s, "gamesys.conf", [&](std::string &c) {
				conf_set(c, "GDeliveryServer", "zoneid", std::to_string(zone));
				conf_set(c, "GDeliveryServer", "aid", std::to_string(aid));
				// pk-mandatory: 1 = PvP server (PK always on), 0 = PvE (each player switches it)
				conf_set(c, "GDeliveryServer", "pvp", g_props.getb("pk-mandatory") ? "1" : "0");
				if (!is_number(conf_get(c, "GDeliveryServer", "district_id")))   // "districtzone" placeholder
					conf_set(c, "GDeliveryServer", "district_id", std::to_string(aid));
				conf_set(c, "GAuthClient", "address", "127.0.0.1");
				conf_set(c, "GAuthClient", "port", std::to_string(auth_port));
				if (conf_get(c, "SNSClient", "address") == "SNSCLIENTADDRESS") {
					conf_set(c, "SNSClient", "address", "127.0.0.1");
					conf_set(c, "SNSClient", "port", "29900");
				}
			});
		}
		// ---- gfactiond
		{
			Service *s = add("gfactiond", { "gamesys.conf" }, 29500, C_CYAN);
			patch(s, "gamesys.conf", [&](std::string &c) { (void)c; });
		}
		// ---- glinkd
		{
			Service *s = add("glinkd", { "gamesys.conf", "1" }, link_port, C_GREEN);
			patch(s, "gamesys.conf", [&](std::string &c) {
				conf_set(c, "GLinkServer1", "port", std::to_string(link_port));
				conf_set(c, "GLinkServer1", "address", g_props.get("link-bind-address"));
				conf_set(c, "GLinkServer1", "max_users", g_props.get("max-players"));
				conf_set(c, "GLinkServer1", "max_conn_per_ip", std::to_string(std::max(0, g_props.geti("max-conn-per-ip"))));
				// the gs connect here and are trusted as part of the server: only from this PC
				for (const std::string &sec : conf_sections(c))
					if (sec.rfind("GProviderServer", 0) == 0) conf_set(c, sec, "address", "127.0.0.1");
			});
		}
		// ---- gs
		std::string start_gs = lower(g_props.get("start-gs"));
		bool have_world = file_exists(gamed + "\\config\\elements.data") || file_exists(gamed + "\\config\\npcgen.data");
		if (start_gs == "true" || (start_gs != "false" && have_world)) {
			if (!dir_exists(gamed)) make_dirs(gamed);
			bool had_map_names = file_exists(gamed + "\\maps.txt");
			copy_tree(templates + "\\gamed", gamed, false);   // gs.conf & co only when missing
			patch_gamed(zone);
			read_file(gamed + "\\gs.conf", gsconf);
			if (!had_map_names) write_map_names();
			gs_enabled = true;
			for (const std::string &inst : split(g_props.get("gs-instances"), ',')) {
				std::string i = trim(inst);
				if (i.empty()) continue;
				if (!gsconf.empty() && !instance_exists(i)) {
					WARN("instancia %s nao existe no gs.conf - ignorada", i.c_str());
					continue;
				}
				add_gs(i);
			}
			if (!have_world) WARN("start-gs=true mas %s\\config\\ nao tem os dados do mundo; o gs deve falhar", gamed.c_str());
		} else if (start_gs != "false") {
			WARN("dados do mundo nao encontrados em %s\\config\\ - o gs (servidor de mapas) nao sera iniciado", gamed.c_str());
			WARN("coloque a pasta gamed do servidor (config\\, world\\, mapas, gs.conf...) em %s", gamed.c_str());
		}
		return true;
	}

	// gs.conf / gsalias.conf from a Linux server point at /PWServer/gamed/config
	// and carry the DS_ZONE_LIST placeholder: fix them in place (the original
	// is kept once as *.linux)
	void patch_gamed(int zone)
	{
		std::string root = gamed + "\\config";
		for (char &c : root) if (c == '\\') c = '/';
		auto fix = [&](const std::string &file, std::function<void(std::string &)> edit) {
			std::string path = gamed + "\\" + file, c;
			if (!read_file(path, c)) return;
			std::string before = c;
			edit(c);
			if (c == before) return;
			if (!file_exists(path + ".linux")) write_file(path + ".linux", before);
			write_file(path, c);
			INFO("ajustado gamed\\%s para o Windows", file.c_str());
		};
		fix("gs.conf", [&](std::string &c) {
			conf_set(c, "Template", "Root", root);
			std::string z = conf_get(c, "General", "accepted_zone_list");
			if (z.empty() || z == "DS_ZONE_LIST") conf_set(c, "General", "accepted_zone_list", std::to_string(zone));
		});
		fix("gsalias.conf", [&](std::string &c) {
			if (!conf_get(c, "Template", "Root").empty()) conf_set(c, "Template", "Root", root + "/");
		});
	}

	// Absolute Linux storage paths (/PWStorage/gamedbd ...) -> relative to the
	// working dir, keeping their layout: datadir/logdir are resolved by the
	// storage code against homedir when relative (share/storage/storagewdb.h).
	// /tmp lock files -> inside the working dir; quicker checkpoints so a
	// graceful stop does not take a minute
	void db_paths(std::string &c, const std::string &name)
	{
		(void)name;
		std::string first_home_abs;
		for (const char *sec : { "storage", "storagewdb" }) {
			std::string home = conf_get(c, sec, "homedir");
			if (home.empty()) continue;
			if (home[0] == '/') {
				while (home.size() > 1 && home.back() == '/') home.pop_back();
				bool shared = first_home_abs.empty() || first_home_abs == home;
				if (first_home_abs.empty()) first_home_abs = home;
				conf_set(c, sec, "homedir", shared ? "./dbhome" : "./dbhome" + std::string(sec + 7));
				std::string parent = home.substr(0, home.rfind('/'));
				for (const char *k : { "datadir", "logdir" }) {
					std::string v = conf_get(c, sec, k);
					if (v.empty() || v[0] != '/') continue;
					if (v.compare(0, home.size() + 1, home + "/") == 0) v = v.substr(home.size() + 1);
					else if (!parent.empty() && v.compare(0, parent.size() + 1, parent + "/") == 0) v = "../" + v.substr(parent.size() + 1);
					else v = v.substr(v.rfind('/') + 1);
					conf_set(c, sec, k, v);
				}
			}
			std::string b = conf_get(c, sec, "backupdir");
			if (!b.empty() && b[0] == '/') conf_set(c, sec, "backupdir", "./backup");
			conf_set(c, sec, "backup_lockfile", "./.backup");
			conf_set(c, sec, "quit_lockfile", "./.quit");
			conf_set(c, sec, "checkpoint_interval", "10");
		}
	}

	// template conf + edits -> working dir (regenerated each start); generic
	// Linux->Windows fixes first, then the service's own edits
	void patch(Service *s, const std::string &file, std::function<void(std::string &)> edit)
	{
		std::string c;
		if (!read_file(templates + "\\" + s->name + "\\" + file, c)) {
			ERR("template %s\\%s nao encontrado", s->name.c_str(), file.c_str());
			return;
		}
		conf_fix_client_addresses(c);
		for (const std::string &sec : conf_sections(c))
			if (conf_get(c, sec, "accepted_zone_list") == "DS_ZONE_LIST")
				conf_set(c, sec, "accepted_zone_list", std::to_string(g_props.geti("zone-id")));
		edit(c);
		write_file(s->workdir + "\\" + file, c);
	}

	// ---------------------------------------------------------------- processes

	static std::string quote(const std::string &a)
	{
		if (!a.empty() && a.find_first_of(" \t\"") == std::string::npos) return a;
		std::string r = "\"";
		for (char c : a) { if (c == '"') r += '\\'; r += c; }
		return r + "\"";
	}

	// lines the gs prints by the thousand while loading; kept in latest.log only
	static bool noisy(const std::string &line)
	{
		static const char *const pat[] = {
			"substance name ", "Loading Good ID:", " register a operater",
			"OnAbortSession",
			"GameDBServer::OnAddSession", "GameDBServer::OnDelSession",   // pwserver's own queries (list, account delete)
			"\xce\xaa\xca\xb1\xd0\xa7\xce\xef\xc6\xb7",   // GBK "timed item" list
			"\xc1\xac\xbd\xd3\xd4\xb6\xb3\xcc\xd3\xce\xcf\xb7",   // GBK "connect remote game server" list
		};
		for (const char *p : pat) if (line.find(p) != std::string::npos) return true;
		return false;
	}

	// a marked line of a service (actions.h) -> logs\jogadores, logs\gm or logs\chat
	// place: "[map] " for a gs, empty for the others
	void route_marked(Service *s, const std::string &place, const std::string &line)
	{
		std::string text, folder;
		if (line.compare(0, 6, "@@act ") == 0) {            // gs: player action
			text = line.substr(6);
			act_learn_role(text);
			g_log.service_line(s->name, "jogadores", place + act_strip_colors(act_resolve(text)), s->color, false);
		}
		else if (line.compare(0, 7, "@@mail ") == 0) {      // gamedbd: mail
			if (g_props.getb("log-player-actions"))
				g_log.service_line(s->name, "jogadores", T("[correio] ") + act_strip_colors(act_mail(line)), s->color, false);
		}
		else if (line.compare(0, 5, "@@gm ") == 0) {        // gs: GM action
			text = act_gm(line.substr(5));
			if (!text.empty()) g_log.service_line(s->name, "gm", place + act_strip_colors(text), s->color, false);
		}
		else if (line.compare(0, 5, "@@fl ") == 0) {        // formatted record
			if (act_formatlog(line.substr(5), folder, text) && (folder == "gm" || g_props.getb("log-player-actions")))
				g_log.service_line(s->name, folder, (folder == "gm" ? place : std::string()) + act_strip_colors(text), s->color, false);
		}
		else if (act_chat(line, text)) {                    // glinkd / gfactiond: chat
			if (g_props.getb("log-chat")) g_log.service_line(s->name, "chat", text, s->color, false);
		}
	}

	// logs\ folder of a service's own output: mapas\<instance> for a gs,
	// servicos\<name> for the others
	static std::string log_folder(const Service *s)
	{
		if (s->name == "gs" || s->name.compare(0, 3, "gs-") == 0)
			return "mapas\\" + instance_of(s->name);
		return "servicos\\" + s->name;
	}

	// Only empties the pipe; the lines are handled by process_output in another
	// thread. A service blocks when its pipe fills up, and the gs writes while
	// holding a player's lock: slow logging (a busy disk, text selected in the
	// console window) would freeze the map until its lock check kills it.
	void reader_loop(Service *s, HANDLE rd)
	{
		OutputQueue q;
		std::thread worker(&Manager::process_output, this, s, std::ref(q));
		std::string chunk(64 * 1024, '\0');
		DWORD n;
		while (ReadFile(rd, &chunk[0], (DWORD)chunk.size(), &n, NULL) && n > 0) {
			std::lock_guard<std::mutex> l(q.m);
			if (q.data.size() < OutputQueue::LIMIT) q.data.append(chunk, 0, n);
			else q.dropped += n;
			q.cv.notify_one();
		}
		{
			std::lock_guard<std::mutex> l(q.m);
			q.end = true;
		}
		q.cv.notify_one();
		worker.join();
		CloseHandle(rd);
	}

	void process_output(Service *s, OutputQueue &q)
	{
		const std::string folder = log_folder(s);
		const bool is_gs = folder.compare(0, 6, "mapas\\") == 0;
		size_t load_lines = 0;          // gs: lines printed while the map loads
		bool loaded = !is_gs;
		// looking a map's name up reads all of gs.conf: far too slow for every line
		std::string place;
		ULONGLONG place_time = 0;
		std::string buf;
		for (;;) {
			std::string data;
			size_t dropped;
			{
				std::unique_lock<std::mutex> l(q.m);
				q.cv.wait(l, [&] { return !q.data.empty() || q.end; });
				if (q.data.empty()) break;
				data.swap(q.data);
				dropped = q.dropped;
				q.dropped = 0;
			}
			if (is_gs && (place.empty() || GetTickCount64() - place_time > 60000)) {   // maps.txt and the language may change
				place = "[" + map_label(instance_of(s->name)) + "] ";
				place_time = GetTickCount64();
			}
			buf += data;
			size_t start = 0, nl;
			while ((nl = buf.find('\n', start)) != std::string::npos) {
				std::string line = buf.substr(start, nl - start);
				start = nl + 1;
				while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
				if (line.empty()) continue;
				// marked lines of the services -> logs\jogadores, logs\gm, logs\chat (actions.h)
				if (line.compare(0, 2, "@@") == 0 || line.compare(0, 7, "chat : ") == 0) {
					route_marked(s, place, line);
					continue;
				}
				std::string l = lower(line), shown = line;
				int col = s->color;
				if (l.compare(0, 3, "err") == 0 || l.find("error") != std::string::npos || l.find("fail") != std::string::npos) col = C_RED;
				else if (l.compare(0, 4, "warn") == 0) col = C_YELLOW;
				// gamedbd logs the normal end of a table read (clan list) as an error
				if (l.find("dbrawread: browsing complete") != std::string::npos) col = s->color;
				bool main_world = s->name == "gdeliveryd" && line.find("mundo principal ") != std::string::npos;
				// the main log keeps errors, warnings and status; the rest stays in
				// logs\mapas\... / logs\servicos\... (pwserver "debug": everything)
				if (main_world) {   // gdeliveryd writes them in Portuguese
					for (const char *m : { "mundo principal pronto: login liberado", "mundo principal desconectado: login bloqueado ate ele voltar" }) {
						size_t at = line.find(m);
						if (at != std::string::npos) shown.replace(at, strlen(m), T(m));
					}
				}
				bool to_main = col != s->color || main_world || (g_log.debug && !noisy(line));
				g_log.service_line(s->name, folder, shown, col, to_main);
				if (!loaded) {
					++load_lines;
					// the gs has loaded the map once it reaches gdeliveryd
					if (line.find("announceproviderid") != std::string::npos || line.find("Add dispatcher") != std::string::npos) {
						loaded = true;
						g_log.line(s->name, T("mapa carregado (") + std::to_string(load_lines) + T(" mensagens em logs\\") + folder + ")", s->color);
					}
				}
				if (main_world) {
					if (line.find("mundo principal pronto") != std::string::npos) main_world_ready = true;
					else if (line.find("mundo principal desconectado") != std::string::npos) main_world_ready = false;
				}
			}
			buf.erase(0, start);
			if (dropped) WARN("%s: registro atrasado, %lu KB de mensagens descartados", s->name.c_str(), (unsigned long)(dropped / 1024 + 1));
		}
		if (!buf.empty()) g_log.service_line(s->name, folder, buf, s->color, false);
	}

	// fallback-pos "X Y [altura]" (in-game map coordinates) -> PW_FALLBACK_POS
	// "x y z" in world units for gdeliveryd and the gs (0 height = ground)
	static void set_fallback_env()
	{
		double X, Y, H = 0;
		std::string v = g_props.get("fallback-pos");
		for (char &ch : v) if (ch == ',' || ch == ';') ch = ' ';
		int n = sscanf(v.c_str(), "%lf %lf %lf", &X, &Y, &H);
		if (n < 2) { SetEnvironmentVariableW(L"PW_FALLBACK_POS", NULL); return; }
		char buf[96];
		snprintf(buf, sizeof(buf), "%.1f %.1f %.1f", (X - 400) * 10, n >= 3 ? H * 10 : 0.0, (Y - 550) * 10);   // the client shows height = y / 10
		SetEnvironmentVariableW(L"PW_FALLBACK_POS", widen(buf).c_str());
	}

	// remote-* = false -> bit mask PW_REMOTE_OFF for the gs
	// (cgame/gs/config.h REMOTE_OFF_*), which tells the client and refuses them
	static void set_remote_env()
	{
		SetEnvironmentVariableW(L"PW_LANG", widen(language_code()).c_str());   // the gs writes the player actions
		static const char *keys[] = { "remote-bank", "remote-mail", "remote-add-socket", "remote-refine",
			"remote-remove-stone", "remote-add-stone", "remote-repair", nullptr,   // bit 128: was equip-macro
			"remote-pet-hatch", "remote-pet-restore",
			"auto-pot", "astrolabe", "meridian", "cards" };
		int mask = 0;
		for (int i = 0; i < (int)(sizeof(keys) / sizeof(keys[0])); i++)
			if (keys[i] && !g_props.getb(keys[i])) mask |= 1 << i;
		SetEnvironmentVariableW(L"PW_REMOTE_OFF", widen(std::to_string(mask)).c_str());

		// auto-pot-items -> PW_AUTO_POT_ITEMS ("0" = no item needed: an empty
		// environment variable would count as unset)
		std::string items;
		for (char c : g_props.get("auto-pot-items"))
			if (isdigit((unsigned char)c) || c == ',') items += c;
		SetEnvironmentVariableW(L"PW_AUTO_POT_ITEMS", widen(items.empty() ? "0" : items).c_str());
	}

	// race-* = false -> bit mask by occupation (PW_BLOCKED_CLASSES) for the
	// gdeliveryd, which refuses creating those characters (ERR_CREATEROLE)
	static void set_race_env()
	{
		static const struct { const char *key; int classes; } races[] = {
			{ "race-human", (1 << 0) | (1 << 1) },
			{ "race-untamed", (1 << 3) | (1 << 4) },
			{ "race-winged-elf", (1 << 6) | (1 << 7) },
			{ "race-tideborn", (1 << 2) | (1 << 5) },
			{ "race-earthguard", (1 << 8) | (1 << 9) },
			{ "race-nightshade", (1 << 10) | (1 << 11) },
		};
		int mask = 0;
		for (const auto &r : races)
			if (!g_props.getb(r.key)) mask |= r.classes;
		SetEnvironmentVariableW(L"PW_BLOCKED_CLASSES", widen(std::to_string(mask)).c_str());
	}

	// combat-swap-* = false -> PW_COMBAT_SWAP_OFF for the gs (1 = weapon,
	// 2 = armor, 4 = accessories; cgame/gs/config.h)
	static void set_combat_swap_env()
	{
		int mask = (g_props.getb("combat-swap-weapon") ? 0 : 1) | (g_props.getb("combat-swap-armor") ? 0 : 2)
			| (g_props.getb("combat-swap-accessories") ? 0 : 4);
		SetEnvironmentVariableW(L"PW_COMBAT_SWAP_OFF", widen(std::to_string(mask)).c_str());
	}

	// max-level -> PW_MAX_LEVEL for the gs (cgame/gs/playertemplate.cpp): replaces
	// logic_level_limit of gamed\ptemplate.conf. Empty = the file's value
	static void set_max_level_env()
	{
		std::string v = trim(g_props.get("max-level"));
		int lv = atoi(v.c_str());
		if (!v.empty() && (v.find_first_not_of("0123456789") != std::string::npos || lv < 1 || lv > 150)) {
			static std::string warned;   // once, not before every service
			if (warned != v) WARN("max-level=%s invalido (use um numero de 1 a 150, ou vazio): vale o nivel maximo de gamed\\ptemplate.conf", v.c_str());
			warned = v;
			v.clear();
		}
		SetEnvironmentVariableW(L"PW_MAX_LEVEL", v.empty() ? NULL : widen(std::to_string(lv)).c_str());
	}

	// refine-max -> PW_REFINE_MAX for the gs (cgame/gs/config.h refine_max_level)
	static void set_refine_env()
	{
		std::string v = trim(g_props.get("refine-max"));
		int lv = atoi(v.c_str());
		if (v.empty() || v.size() > 2 || v.find_first_not_of("0123456789") != std::string::npos || lv < 1 || lv > 12) {
			static std::string warned;   // once, not before every service
			if (warned != v) WARN("refine-max=%s invalido (use um numero de 1 a 12): vale 12", v.c_str());
			warned = v;
			lv = 12;
		}
		SetEnvironmentVariableW(L"PW_REFINE_MAX", widen(std::to_string(lv)).c_str());
	}

	// pk-min-level -> PW_PK_MIN_LEVEL for the gs (cgame/gs/config.h pk_min_level)
	static void set_pk_env()
	{
		std::string v = trim(g_props.get("pk-min-level"));
		int lv = atoi(v.c_str());
		if (v.empty() || v.find_first_not_of("0123456789") != std::string::npos || lv < 1 || lv > 150) {
			static std::string warned;   // once, not before every service
			if (warned != v) WARN("pk-min-level=%s invalido (use um numero de 1 a 150): vale 30", v.c_str());
			warned = v;
			lv = 30;
		}
		SetEnvironmentVariableW(L"PW_PK_MIN_LEVEL", widen(std::to_string(lv)).c_str());
		static std::string last;   // once per start, and again only if it changes
		std::string now = std::string(g_props.getb("pk-mandatory") ? T("PK obrigatorio") : T("PK opcional (cada jogador liga o seu)")) +
		                  T(" a partir do nivel ") + std::to_string(lv);
		if (now != last) INFO("%s", now.c_str());
		last = now;
	}

	// calendar-signin = false -> PW_SIGNIN_OFF=1 for the gs (cgame/gs/config.h
	// calendar_signin)
	static void set_signin_env()
	{
		SetEnvironmentVariableW(L"PW_SIGNIN_OFF", g_props.getb("calendar-signin") ? L"0" : L"1");
	}

	// skill-learn-anywhere = false -> PW_SKILL_REMOTE_OFF=1 for the gs
	// (cgame/gs/config.h skill_learn_anywhere)
	static void set_skill_env()
	{
		SetEnvironmentVariableW(L"PW_SKILL_REMOTE_OFF", g_props.getb("skill-learn-anywhere") ? L"0" : L"1");
	}

	// log-load-warnings / log-performance -> PW_LOG_INFO / PW_LOG_PERF ("1" or "0")
	// for the gs (cgame/gs/config.h log_info_enabled, log_perf_enabled)
	static void set_log_env()
	{
		SetEnvironmentVariableW(L"PW_LOG_INFO", g_props.getb("log-load-warnings") ? L"1" : L"0");
		SetEnvironmentVariableW(L"PW_LOG_PERF", g_props.getb("log-performance") ? L"1" : L"0");
		SetEnvironmentVariableW(L"PW_LOG_ACTIONS", g_props.getb("log-player-actions") ? L"1" : L"0");
	}

	// region-* = false -> PW_BLOCKED_REGIONS "x1 z1 x2 z2;..." (world units of
	// Pan Gu) for the gs, which refuses walking or teleporting into them
	static void set_region_env()
	{
		static const struct { const char *key; const char *rects; } regions[] = {
			{ "region-nightshade", "3072 2560 4096 4608" },
			{ "region-tideborn", "1024 -4608 3072 -3584;2048 -3584 3072 -2560" },
			{ "region-earthguard", "-3072 -3584 1024 -2560" },
		};
		std::string v;
		for (const auto &r : regions)
			if (!g_props.getb(r.key)) { if (!v.empty()) v += ";"; v += r.rects; }
		SetEnvironmentVariableW(L"PW_BLOCKED_REGIONS", v.empty() ? NULL : widen(v).c_str());
	}

	bool spawn(Service *s)
	{
		set_fallback_env();
		set_remote_env();
		set_race_env();
		set_combat_swap_env();
		set_max_level_env();
		set_pk_env();
		set_refine_env();
		set_signin_env();
		set_skill_env();
		set_region_env();
		set_log_env();
		std::string exe = bin + "\\" + s->exe;
		if (!file_exists(exe)) { ERR("%s nao encontrado", exe.c_str()); return false; }
		std::string cmd = quote(exe);
		for (auto &a : s->args) cmd += " " + quote(a);

		SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
		HANDLE rd, wr;
		std::unique_lock<std::mutex> spawn(g_spawn_m);
		if (!CreatePipe(&rd, &wr, &sa, 1 << 20)) return false;
		SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
		HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);

		STARTUPINFOW si = {};
		si.cb = sizeof(si);
		si.dwFlags = STARTF_USESTDHANDLES;
		si.hStdInput = nul;
		si.hStdOutput = wr;
		si.hStdError = wr;
		PROCESS_INFORMATION pi = {};
		std::wstring wcmd = widen(cmd);
		std::wstring wdir = widen(s->workdir);
		BOOL ok = CreateProcessW(NULL, &wcmd[0], NULL, NULL, TRUE, CREATE_SUSPENDED | CREATE_NO_WINDOW,
		                         NULL, wdir.c_str(), &si, &pi);
		CloseHandle(wr);
		CloseHandle(nul);
		spawn.unlock();
		if (!ok) {
			CloseHandle(rd);
			ERR("falha ao iniciar %s (erro %lu)", s->name.c_str(), GetLastError());
			return false;
		}
		AssignProcessToJobObject(job, pi.hProcess);
		ResumeThread(pi.hThread);
		CloseHandle(pi.hThread);
		if (s->reader.joinable()) s->reader.join();
		s->proc = pi.hProcess;
		s->pid = pi.dwProcessId;
		s->reader = std::thread(&Manager::reader_loop, this, s, rd);
		return true;
	}

	bool alive(Service *s)
	{
		return s->proc && WaitForSingleObject(s->proc, 0) == WAIT_TIMEOUT;
	}

	bool start_one(Service *s)
	{
		struct Flag { std::atomic<bool> &f; Flag(std::atomic<bool> &x) : f(x) { f = true; } ~Flag() { f = false; } } flag(s->starting);
		{
			std::lock_guard<std::recursive_mutex> l(m);
			if (quit) return false;
			if (alive(s)) return true;
			if (!s->quit_file.empty()) DeleteFileW(widen(s->quit_file).c_str());
			if (s->ready_port && port_open(s->ready_port)) {
				ERR("a porta %d ja esta em uso - outro servidor rodando? (%s nao iniciado)", s->ready_port, s->name.c_str());
				return false;
			}
			INFO("iniciando %s...", s->name.c_str());
			if (!spawn(s)) return false;
			s->wanted = true;
		}
		if (!s->ready_port) {
			Sleep(1500);
			if (!alive(s)) { ERR("%s terminou logo ao iniciar", s->name.c_str()); return false; }
			return true;
		}
		for (int i = 0; i < s->ready_timeout * 10; ++i) {
			if (port_open(s->ready_port)) {
				INFO("%s pronto (porta %d)", s->name.c_str(), s->ready_port);
				return true;
			}
			if (!alive(s)) {
				DWORD code = 0;
				GetExitCodeProcess(s->proc, &code);
				ERR("%s terminou ao iniciar (codigo %lu) - veja as mensagens acima", s->name.c_str(), code);
				s->wanted = false;
				return false;
			}
			if (quit) return false;
			Sleep(100);
		}
		ERR("%s nao abriu a porta %d em %d s", s->name.c_str(), s->ready_port, s->ready_timeout);
		return false;
	}

	void stop_one(Service *s)
	{
		std::lock_guard<std::recursive_mutex> l(m);
		s->wanted = false;
		if (!alive(s)) { cleanup(s); return; }
		INFO("parando %s...", s->name.c_str());
		bool done = false;
		if (!s->quit_file.empty()) {
			// the storage thread quits right after its next checkpoint
			HANDLE h = CreateFileW(widen(s->quit_file).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
			if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
			done = WaitForSingleObject(s->proc, s->quit_timeout * 1000) == WAIT_OBJECT_0;
			if (!done) WARN("%s nao salvou a tempo, encerrando a forca", s->name.c_str());
		}
		if (!done) {
			TerminateProcess(s->proc, 0);
			WaitForSingleObject(s->proc, 5000);
		}
		cleanup(s);
	}

	void cleanup(Service *s)
	{
		if (s->proc) { CloseHandle(s->proc); s->proc = NULL; }
		s->pid = 0;
		if (s->reader.joinable()) s->reader.join();
		if (!s->quit_file.empty()) DeleteFileW(widen(s->quit_file).c_str());
	}

	bool start_all()
	{
		stopping = false;
		main_world_ready = false;
		for (auto &s : services) {
			if (quit) return false;
			if (!start_one(s.get())) {
				if (s->optional) continue;
				ERR("inicializacao interrompida em %s", s->name.c_str());
				return false;
			}
		}
		// the gs opens no port: wait for its main world to register in gdeliveryd,
		// which keeps logins closed until then
		const int wait_s = 600;
		Service *gs = find("gs");
		if (gs && !main_world_ready) {
			INFO("aguardando o mundo principal carregar (os logins ficam bloqueados ate la)...");
			for (int i = 0; i < wait_s * 10 && !main_world_ready; ++i) {
				if (quit || stopping) return false;
				if (!alive(gs)) { ERR("o gs terminou antes de carregar o mundo principal - veja as mensagens acima"); return false; }
				Sleep(100);
			}
			if (!main_world_ready) {
				WARN("o mundo principal nao ficou pronto em %d s; os logins continuam bloqueados ate ele conectar", wait_s);
				return true;
			}
		}
		INFO("servidor iniciado - jogadores conectam na porta %d", g_props.geti("link-port"));
		return true;
	}

	void stop_all()
	{
		stopping = true;
		for (auto it = services.rbegin(); it != services.rend(); ++it) stop_one(it->get());
	}

	void watch()
	{
		while (!quit) {
			Sleep(1000);
			if (stopping) continue;
			std::lock_guard<std::recursive_mutex> l(m);
			for (auto &sp : services) {
				Service *s = sp.get();
				if (!s->wanted || s->starting || alive(s) || !s->proc) continue;
				DWORD code = 0;
				GetExitCodeProcess(s->proc, &code);
				cleanup(s);
				ERR("%s parou inesperadamente (codigo 0x%lx)", s->name.c_str(), code);
				time_t now = time(NULL);
				s->crashes.push_back(now);
				while (!s->crashes.empty() && now - s->crashes.front() > 300) s->crashes.erase(s->crashes.begin());
				if (!g_props.getb("auto-restart")) { s->wanted = false; continue; }
				if (s->crashes.size() > 3) {
					ERR("%s caiu %d vezes em 5 minutos - reinicio automatico desativado (use: restart %s)",
					    s->name.c_str(), (int)s->crashes.size(), s->name.c_str());
					s->wanted = false;
					continue;
				}
				WARN("reiniciando %s...", s->name.c_str());
				start_one(s);
			}
		}
	}

	void status()
	{
		std::lock_guard<std::recursive_mutex> l(m);
		for (auto &s : services) {
			bool a = alive(s.get());
			logf("status", a ? C_GREEN : C_RED, "%-12s %-8s pid %-6lu %s", s->name.c_str(), a ? T("rodando") : T("parado"),
			     a ? s->pid : 0, s->ready_port ? (T("porta ") + std::to_string(s->ready_port)).c_str() : "");
		}
		logf("status", g_auth.delivery_connected() ? C_GREEN : C_RED, "%-12s %-8s", "auth", g_auth.delivery_connected() ? T("conectado") : T("aguardando"));
	}
};

inline Manager g_mgr;

// one shutdown, whoever asks first (Ctrl+C thread or main); others wait for it
inline std::once_flag g_shutdown_once;
void backup_wait_idle();   // backup.cpp

inline void shutdown_all()
{
	std::call_once(g_shutdown_once, [] {
		g_mgr.quit = true;
		backup_wait_idle();
		WARN("desligando (aguarde o salvamento dos bancos)...");
		g_mgr.stop_all();
		g_auth.stop();
		updater_stop();
		g_accounts.close();
		INFO("servidor desligado");
	});
}
