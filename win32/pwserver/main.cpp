// pwserver.exe - one-console manager for the Windows build of the PW server.
//
//   * server.properties  : the only file an operator has to edit
//   * first run          : lays out run/<daemon>/ working dirs from templates/
//   * start              : logservice -> uniquenamed -> gamedbd -> auth ->
//                          gdeliveryd -> gfactiond -> glinkd -> gs, each one
//                          waited for (port open) before the next
//   * logs               : every daemon's output merged on this console and in
//                          logs/latest.log
//   * built-in auth      : replaces gauthd (accounts.db = SQLite, commands below)
//   * stop / Ctrl+C      : reverse order, databases checkpointed first
//
// Build: part of the MinGW32 CMake project (target pwserver).

#include "updater.h"
#include "console.h"
#include "backup.h"
#include "events.h"
#include "services.h"
#include "shutdown.h"
#include "schedule.h"

static BOOL WINAPI on_ctrl(DWORD type)
{
	if (type == CTRL_C_EVENT || type == CTRL_BREAK_EVENT || type == CTRL_CLOSE_EVENT || type == CTRL_SHUTDOWN_EVENT) {
		shutdown_all();
		ExitProcess(0);
		return TRUE;
	}
	return FALSE;
}

int main()
{
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleCP(CP_UTF8);
	WSADATA wsa;
	WSAStartup(MAKEWORD(2, 2), &wsa);

	g_mgr.base = exe_dir();
	SetCurrentDirectoryW(widen(g_mgr.base).c_str());
	g_log.open(g_mgr.base + "\\logs");

	bool existed = g_props.load(g_mgr.base + "\\server.properties");
	g_log.debug = g_props.getb("debug");
	g_log.keep_days = g_props.geti("log-keep-days");
	g_log.start_cleanup();
	SetConsoleTitleW(widen("pwserver - " + g_props.get("server-name")).c_str());
	INFO("pwserver %s - %s", PWSERVER_VERSION, g_props.get("server-name").c_str());
	if (!existed) INFO("server.properties criado com os valores padrao");

	{
		std::string dbp = g_props.get("accounts-db");
		if (dbp.empty()) dbp = "accounts.db";
		if (!(dbp.size() > 1 && (dbp[1] == ':' || dbp[0] == '\\' || dbp[0] == '/'))) dbp = g_mgr.base + "\\" + dbp;
		if (!g_accounts.load(dbp, g_mgr.base + "\\accounts.txt")) {
			ERR("sem o banco de contas o servidor nao pode autenticar; pressione Enter para sair");
			std::string dummy;
			std::getline(std::cin, dummy);
			return 1;
		}
	}
	if (g_accounts.all().empty())
		WARN("nenhuma conta cadastrada - crie uma com: account create <conta> <senha>");

	if (!g_mgr.setup()) {
		ERR("configuracao falhou; pressione Enter para sair");
		std::string dummy;
		std::getline(std::cin, dummy);
		return 1;
	}
	SetConsoleCtrlHandler(on_ctrl, TRUE);

	if (!port_free(g_props.geti("link-port"), g_props.get("link-bind-address").c_str()))
		WARN("a porta %d ja esta em uso - outro servidor esta rodando?", g_props.geti("link-port"));

	if (!g_auth.start(g_props.geti("auth-port"))) return 1;
	g_mgr.watchdog = std::thread(&Manager::watch, &g_mgr);
	g_mgr.follower = std::thread(&Manager::follow_formatlog, &g_mgr);
	schedule_start();   // event-schedule, avisos.txt
	std::thread(events_loop).detach();
	std::thread(notices_loop).detach();
	std::thread(backup_loop).detach();
	std::thread(schedule_loop).detach();   // restart-schedule
	updater_start();  // the client's patcher: independent of the game services

	std::thread starter([] { g_mgr.start_all(); });
	starter.detach();
	INFO("digite help para ver os comandos");

	std::string line;
	while (!g_mgr.quit && std::getline(std::cin, line)) {
		if (g_mgr.quit) break;
		command(trim(line));
	}
	shutdown_all();
	if (g_mgr.watchdog.joinable()) g_mgr.watchdog.join();
	if (g_mgr.follower.joinable()) g_mgr.follower.join();
	return 0;
}
