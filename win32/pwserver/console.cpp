// the console: help and the command dispatcher
#include "console.h"
#include "backup.h"
#include "bans.h"
#include "clans.h"
#include "updater.h"
#include "events.h"
#include "players.h"
#include "services.h"
#include "shutdown.h"
#include "schedule.h"
#include "templates.h"

void help()
{
	const char *lines[] = {
		"Comandos:",
		"  status                         estado de cada servico",
		"  list                           jogadores online",
		"  account create <conta> <senha> criar conta",
		"  account passwd <conta> <senha> trocar senha",
		"  account delete <conta>         apagar conta e personagens (derruba se online)",
		"  accounts                       listar contas (com ultimo login)",
		"  backup                         backup das contas, personagens e nomes em backups\\ (pode rodar com o servidor ligado)",
		"  atualizacao [publicar]         atualizacoes do client: publicar = enviar o que esta em atualizador\\novos",
		"  op <conta> / deop <conta>      dar / tirar GM",
		"  kick <conta>                   derrubar jogador",
		"  ban <conta> [tempo] [motivo]   bane a conta; sem tempo = permanente (ex: ban fulano 7d Uso de hack)",
		"  ban-hwid <conta> [tempo] [mot] bane o computador do ultimo login da conta (todas as contas dele)",
		"  ban-ip <conta|IP> [tempo] [mot] bane o IP (o do ultimo login da conta, ou um IP)",
		"  unban <conta|numero>           tira o banimento (com a conta, tira todos os feitos a partir dela)",
		"  bans                           banimentos ativos",
		"  give <roleid> <item> [qtd]     enviar itens pelo correio (roleid: veja em list)",
		"  give todos <item> [qtd]        enviar o item a cada jogador que esta no jogo agora",
		"  unstuck <roleid>               leva o jogador (online) para a cidade mais proxima",
		"  tp <roleid> <mapa>             leva o jogador (online) a um ponto seguro do mapa (ex: tp 1024 is22, tp 1024 1)",
		"  gold <conta> <quantidade>      envia gold (loja) para a conta (ex: gold minhaconta 1000)",
		"  clan list | info <cla>         clas do servidor / lider, nivel e membros de um cla (nome ou id)",
		"  clan de <personagem>           de qual cla e o personagem e qual o cargo (nome ou roleid)",
		"  clan adicionar <personagem> <cla> poe o personagem no cla como membro (pode estar offline)",
		"  clan expulsar <personagem>     tira o personagem do cla, na hora (pode estar offline)",
		"  clan cargo <personagem> <cargo> muda o cargo: vice, major, capitao ou membro",
		"  clan lider <personagem>        passa a lideranca para o membro; o lider antigo vira membro",
		"  modelos exportar | aplicar     editar os personagens iniciais (veja o LEIA-ME da pasta modelos)",
		"  exp [<mult> [duracao] | off]   evento de EXP do servidor (ex: exp 2 3h, exp 1.5 1d, exp off)",
		"  drop [on [duracao] | off]      evento de drop de itens em dobro (ex: drop on 3h, drop off)",
		"  eventos [add ... | remove <n>] eventos de toda semana (ex: eventos add sab 20:00-23:00 exp 2 drop)",
		"  restart <servico|mapa>         reiniciar um servico ou mapa (ex: restart gs, restart is61)",
		"  start / stop                   iniciar / parar todos os servicos",
		"  start <mapa> / stop <mapa>     iniciar / parar um mapa (ex: start is05, stop gs-is05)",
		"  maps [filtro]                  mapas (instancias do gs.conf) e quais estao rodando",
		"  anunciar <texto>               aviso para todos os jogadores online (faixa no alto da tela)",
		"  avisos [<tempo> | off | agora] enviar os textos de avisos.txt de tempos em tempos (ex: avisos 30m)",
		"  reiniciar [tempo] [motivo]     reiniciar o servidor inteiro, avisando os jogadores (ex: reiniciar 10m)",
		"  exit [tempo] [motivo]          parar tudo e sair; com tempo, avisa os jogadores antes (ex: exit 5m)",
		"  cancelar                       cancelar o reinicio ou desligamento marcado",
	};
	for (const char *l : lines) logf("help", C_WHITE, "%s", T(l));
}

// account delete: block new logins, kick the player, then delete every
// character the way gdeliveryd does (DBDeleteRole in gamedbd, name freed in
// uniquenamed, faction told to gfactiond)
static void delete_account(const std::string &name)
{
	Account acc;
	if (!g_accounts.find(name, acc)) { ERR("conta nao encontrada"); return; }

	// characters of the account (GetUserRoles 3401); also proves gamedbd is up
	std::vector<std::pair<int, std::string>> roles;
	{
		OStream arg;
		arg.i32(acc.userid);
		std::string res;
		if (!gnet_rpc(29400, 3401, arg.b, res)) {
			ERR("gamedbd nao respondeu - o servidor precisa estar rodando para apagar os personagens; nada foi apagado");
			return;
		}
		IStream is(res);
		int retcode = is.i32();
		if (retcode == 0) {
			uint32_t n = is.compact();
			for (uint32_t i = 0; i < n && is.ok; ++i) {
				int rid = is.i32();
				std::string raw = is.octets();
				if (is.ok) roles.push_back({ rid, utf16_to_utf8(raw) });
			}
		}   // otherwise the account never created a character
	}

	std::string err;
	if (!g_accounts.remove(name, err)) { ERR("%s", err.c_str()); return; }   // no new logins from here on
	INFO("conta '%s' apagada", name.c_str());

	if (g_auth.is_online(acc.userid)) {
		INFO("'%s' esta online - desconectando...", name.c_str());
		g_auth.kick_id(acc.userid);
		for (int i = 0; i < 300 && g_auth.is_online(acc.userid); ++i) Sleep(100);
		if (g_auth.is_online(acc.userid)) WARN("'%s' nao saiu em 30 s; apagando os personagens mesmo assim", name.c_str());
		Sleep(3000);   // let the gs finish saving the character before it is deleted
	}

	int zone = g_props.geti("zone-id"), ok = 0;
	for (auto &r : roles) {
		OStream arg;
		arg.i32(r.first).u8(0);   // create_rollback = false
		std::string res;
		if (!gnet_rpc(29400, 3008, arg.b, res)) { ERR("  %s (roleid %d): gamedbd nao respondeu", r.second.c_str(), r.first); continue; }
		IStream is(res);
		int retcode = is.i32();
		int userid = is.i32();
		is.u32();                               // rolelist
		uint32_t faction = is.u32();
		std::string rolename = is.octets();     // UTF-16LE, as stored
		if (!is.ok || retcode != 0) { ERR("  %s (roleid %d): erro %d no gamedbd", r.second.c_str(), r.first, retcode); continue; }
		std::string ignored;
		OStream un;
		un.i32(userid).i32(zone).i32(r.first).octets(rolename);
		if (!gnet_rpc(29401, 3039, un.b, ignored)) WARN("  %s: uniquenamed nao respondeu (o nome pode continuar reservado)", r.second.c_str());
		if (faction) {
			OStream fa;
			fa.i32(r.first).u8((uint8_t)zone).u32(faction);
			if (!gnet_rpc(29500, 4811, fa.b, ignored)) WARN("  %s: gfactiond nao respondeu (a faccao atualiza ao reiniciar)", r.second.c_str());
		}
		INFO("  personagem %s (roleid %d) apagado%s", r.second.c_str(), r.first, faction ? T(" e removido da faccao") : "");
		++ok;
	}
	if (roles.empty()) INFO("a conta nao tinha personagens");
	else INFO("%d de %d personagem(ns) apagado(s)", ok, (int)roles.size());

	// account record (gold, money, bans) and account warehouse (DelUser 3003):
	// only once nothing of the account is left can its userid be reused
	if (ok == (int)roles.size()) {
		OStream arg;
		arg.i32(acc.userid);
		std::string res;
		if (gnet_rpc(29400, 3003, arg.b, res) && res.size() >= 4 && IStream(res).i32() == 0) {
			g_accounts.free_id(acc.userid);
			INFO("dados da conta (gold, armazem da conta) apagados; o userid %d sera reutilizado apos reiniciar o servidor", acc.userid);
		} else WARN("nao foi possivel apagar os dados da conta no gamedbd; o userid %d nao sera reutilizado", acc.userid);
	} else WARN("algum personagem nao foi apagado; o userid %d nao sera reutilizado", acc.userid);
}

void command(const std::string &line)
{
	std::vector<std::string> a = split_ws(line);
	if (a.empty()) return;
	std::string c = lower(a[0]);
	std::string err;
	if (c == "help" || c == "?") help();
	else if (c == "status") g_mgr.status();
	else if (c == "list") {
		auto v = g_auth.list_online();
		INFO("%d jogador(es) online", (int)v.size());
		time_t now = time(NULL);
		for (auto &p : v) {
			int mins = (int)((now - p.since) / 60);
			std::string role;
			if (p.roleid) {
				role = (p.role.empty() ? std::string("?") : p.role) + " (roleid " + std::to_string(p.roleid) + ")";
				std::string map = g_mgr.map_of_line(p.line);
				if (!map.empty()) map = g_mgr.map_label(map);
				if (!map.empty()) role += T(" entrou por ") + map;
			} else role = T("selecionando personagem");
			INFO("  %-16s userid %-6d %-15s %3dh%02d  %s", p.account.c_str(), p.userid, p.ip.c_str(), mins / 60, mins % 60, role.c_str());
		}
	}
	else if (c == "maps") {
		if (!g_mgr.gs_enabled) { ERR("o gs nao esta habilitado (sem dados do mundo em gamed\\config)"); return; }
		std::string filter = a.size() > 1 ? lower(a[1]) : std::string();
		auto all = g_mgr.maps();
		std::sort(all.begin(), all.end(), [](const Manager::MapInfo &x, const Manager::MapInfo &y) {
			// is2 < is10: letters first, then the number
			size_t i = x.inst.find_first_of("0123456789"), j = y.inst.find_first_of("0123456789");
			std::string px = x.inst.substr(0, i), py = y.inst.substr(0, j);
			if (px != py) return px < py;
			int nx = i == std::string::npos ? 0 : atoi(x.inst.c_str() + i), ny = j == std::string::npos ? 0 : atoi(y.inst.c_str() + j);
			return nx != ny ? nx < ny : x.inst < y.inst;
		});
		// "is05     105  Firecrag Grotto (19-People)", padded by characters (names may be UTF-8)
		auto cell = [](const Manager::MapInfo &mi, size_t width) {
			char head[32];
			snprintf(head, sizeof(head), "%-7s %4d  ", mi.inst.c_str(), mi.tag);
			std::wstring w = widen(head + (mi.name.empty() ? std::string("-") : mi.name));
			auto columns = [](wchar_t ch) -> size_t { return ch >= 0x2E80 ? 2 : 1; };   // Chinese: two cells
			size_t cols = 0, n = 0;
			while (n < w.size() && cols + columns(w[n]) <= width) cols += columns(w[n++]);
			if (n < w.size()) {
				while (cols >= width) cols -= columns(w[--n]);
				w = w.substr(0, n) + L"~";
				++cols;
			}
			w.append(width - cols, L' ');
			return narrow(w);
		};
		std::vector<std::string> stopped, nodata;
		std::set<std::string> seen;
		int running = 0;
		for (auto &mi : all) {
			if (!seen.insert(mi.inst).second) continue;   // listed twice in gs.conf
			if (!filter.empty() && lower(mi.inst).find(filter) == std::string::npos && std::to_string(mi.tag) != filter &&
			    lower(mi.path).find(filter) == std::string::npos && lower(mi.name).find(filter) == std::string::npos) continue;
			Service *s = g_mgr.find(Manager::gs_service_name(mi.inst));
			bool on = s && g_mgr.alive(s);
			if (on) {
				if (!running++) logf("maps", C_GREEN, "rodando:");
				logf("maps", C_GREEN, "  %s pid %lu", cell(mi, 48).c_str(), s->pid);
			} else if (mi.data) stopped.push_back(cell(mi, 48));
			else nodata.push_back(cell(mi, 48));
		}
		auto rows = [](const char *title, int color, const std::vector<std::string> &v) {
			if (v.empty()) return;
			logf("maps", color, "%s (%d):", title, (int)v.size());
			for (size_t i = 0; i < v.size(); i += 2)
				logf("maps", color, "  %s%s", v[i].c_str(), i + 1 < v.size() ? v[i + 1].c_str() : "");
		};
		rows(T("parados"), C_GRAY, stopped);
		if (!filter.empty()) rows(T("sem dados em gamed\\config (nao iniciam)"), C_RED, nodata);
		INFO("%d rodando, %d parado(s) - use: start <mapa> / stop <mapa> / maps <filtro> (nomes em gamed\\maps.txt)",
		     running, (int)stopped.size());
	}
	else if (c == "accounts") {
		auto v = g_accounts.all();
		INFO("%d conta(s)", (int)v.size());
		for (auto &acc : v)
			INFO("  %-20s userid %-6d %-5s ultimo login: %s", acc.name.c_str(), acc.userid, acc.gm ? "[GM]" : "",
			     acc.last_login ? (format_when((time_t)acc.last_login) + " (" + acc.last_ip + ")").c_str() : T("nunca"));
	}
	else if (c == "atualizacao" || c == "update") updater_command(a.size() > 1 ? lower(a[1]) : "");
	else if (c == "backup") {
		// the storage copy can take a few seconds: do not block the console
		std::thread([] { run_backup(false); }).detach();
	}
	else if (c == "account" && a.size() >= 2) {
		std::string sub = lower(a[1]);
		if (sub == "create" && a.size() == 4) {
			if (g_accounts.create(a[2], a[3], g_props.getb("gm-on-create"), err)) {
				Account acc;
				g_accounts.find(a[2], acc);
				INFO("conta '%s' criada (userid %d)", a[2].c_str(), acc.userid);
			} else ERR("%s", err.c_str());
		} else if (sub == "passwd" && a.size() == 4) {
			if (g_accounts.set_password(a[2], a[3], err)) INFO("senha de '%s' alterada", a[2].c_str());
			else ERR("%s", err.c_str());
		} else if (sub == "delete" && a.size() == 3) {
			delete_account(a[2]);
		} else ERR("uso: account create|passwd <conta> <senha>  /  account delete <conta>");
	}
	else if ((c == "op" || c == "deop") && a.size() == 2) {
		if (g_accounts.set_gm(a[1], c == "op", err))
			INFO("'%s' %s GM (vale no proximo login)", a[1].c_str(), c == "op" ? T("agora e") : T("nao e mais"));
		else ERR("%s", err.c_str());
	}
	else if (c == "give" && (a.size() == 3 || a.size() == 4) && (lower(a[1]) == "todos" || lower(a[1]) == "all"))
		give_all(a[2], a.size() == 4 ? a[3] : std::string());
	else if (c == "give" && (a.size() == 3 || a.size() == 4)) give_item(a[1], a[2], a.size() == 4 ? a[3] : std::string());
	else if (c == "give") ERR("uso: give <id do personagem | todos> <id do item> [quantidade]");
	else if (c == "unstuck" && a.size() == 2) unstuck_command(a[1]);
	else if (c == "unstuck") ERR("uso: unstuck <id do personagem> (o roleid aparece em: list)");
	else if (c == "tp" && a.size() == 3) tp_command(a[1], a[2]);
	else if (c == "tp") ERR("uso: tp <id do jogador> <id do mapa>  (ex: tp 1024 is22 ou tp 1024 122; ids em: list, maps)");
	else if (c == "gold" && a.size() == 3) give_gold(a[1], a[2]);
	else if (c == "gold") ERR("uso: gold <conta ou userid> <quantidade> (ex: gold minhaconta 1000)");
	else if (c == "modelos" || c == "modelo" || c == "templates") templates_command(a);
	else if (c == "exp") event_command(g_exp_event, a);
	else if (c == "eventos" || c == "events") schedule_command(a);
	else if (c == "avisos" || c == "notices") notices_command(a);
	else if (c == "drop") event_command(g_drop_event, a);
	else if (c == "clan" || c == "clans" || c == "cla") clan_command(a, line);
	else if (c == "ban" || c == "ban-hwid" || c == "ban-ip" || c == "unban" || c == "bans") ban_command(a, line);
	else if (c == "kick" && a.size() == 2) {
		if (g_auth.kick(a[1])) INFO("'%s' derrubado", a[1].c_str());
		else ERR("'%s' nao esta online", a[1].c_str());
	}
	else if ((c == "restart" || c == "start" || c == "stop") && a.size() >= 2) {
		for (size_t i = 1; i < a.size(); ++i) {
			// a service (gdeliveryd, gs-is61...) or a map from gs.conf (is61, 161...)
			Service *s = g_mgr.find(a[i]);
			if (!s && g_mgr.gs_enabled) {
				std::string inst = g_mgr.resolve_instance(a[i]);
				if (!inst.empty()) s = c == "stop" ? g_mgr.find(Manager::gs_service_name(inst)) : g_mgr.add_gs(inst);
				else { ERR("servico ou mapa desconhecido: %s (veja: status, maps)", a[i].c_str()); continue; }
				if (!s) { ERR("o mapa %s nao esta rodando", inst.c_str()); continue; }
			}
			if (!s) { ERR("servico desconhecido: %s", a[i].c_str()); continue; }
			bool is_map = s->exe == "gs.exe" && !s->args.empty();
			std::string label = is_map ? g_mgr.map_label(s->args[0]) : s->name;   // "is05 (Firecrag Grotto ...)"
			if (c == "stop" && !g_mgr.alive(s)) { INFO("%s ja esta parado", label.c_str()); s->wanted = false; continue; }
			if (c != "start") {
				if (is_map && g_mgr.alive(s)) WARN("jogadores em %s serao desconectados", label.c_str());
				g_mgr.stop_one(s);
			}
			if (c == "stop") continue;
			if (c == "start" && g_mgr.alive(s)) { INFO("%s ja esta rodando", label.c_str()); continue; }
			if (g_mgr.start_one(s) && is_map) INFO("%s iniciado (o mapa leva alguns segundos para carregar)", label.c_str());
		}
	}
	else if (c == "start") g_mgr.start_all();
	else if (c == "stop") g_mgr.stop_all();
	else if ((c == "exit" || c == "quit" || c == "end") && a.size() >= 2) countdown_command(true, a);
	else if (c == "exit" || c == "quit" || c == "end") {
		g_mgr.quit = true;
	}
	else if (c == "reiniciar" || c == "reboot") countdown_command(false, a);
	else if (c == "cancelar" || c == "cancel") cancel_command();
	else if (c == "anunciar" || c == "anuncio" || c == "announce") anunciar_command(line);
	else ERR("comando desconhecido: %s (digite help)", a[0].c_str());
}
