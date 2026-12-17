// Backups: accounts.db (SQLite VACUUM INTO) plus the two storage databases.
//
// A running gamedbd / uniquenamed copies its own database: the storage
// checkpoint thread (share/storage/storagewdb.h) sees run\<svc>\.backup, copies
// the data and log dirs under the checkpoint lock to the folder
// run\<svc>\backup\<date> and writes backup.ok there last. The copy is moved into the backup folder.
// A stopped one is copied directly (nothing writes to it).
#include "backup.h"
#include "services.h"
#include <algorithm>
#include <set>

static std::vector<std::string> sub_dirs(const std::string &dir)
{
	std::vector<std::string> v;
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(widen(dir + "\\*").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return v;
	do {
		std::string n = narrow(fd.cFileName);
		if (n != "." && n != ".." && (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.push_back(n);
	} while (FindNextFileW(h, &fd));
	FindClose(h);
	std::sort(v.begin(), v.end());
	return v;
}

// "./x/y" relative to base, with Windows separators
static std::string resolve(const std::string &base, std::string rel)
{
	for (char &c : rel) if (c == '/') c = '\\';
	if (rel.compare(0, 2, ".\\") == 0) rel = rel.substr(2);
	std::string p = rel.size() > 1 && rel[1] == ':' ? rel : base + "\\" + rel;
	wchar_t full[MAX_PATH * 2];
	DWORD n = GetFullPathNameW(widen(p).c_str(), MAX_PATH * 2, full, NULL);   // folds "x\..\y"
	return n > 0 && n < MAX_PATH * 2 ? narrow(std::wstring(full, n)) : p;
}

static std::string last_part(const std::string &p)
{
	size_t i = p.find_last_of("\\/");
	return i == std::string::npos ? p : p.substr(i + 1);
}

struct DbDirs { std::string data, logs, backupdir; };

// where the service keeps its database ([storagewdb] of its gamesys.conf)
static bool db_dirs(Service *s, DbDirs &d)
{
	std::string c;
	if (!read_file(s->workdir + "\\gamesys.conf", c)) return false;
	std::string home = conf_get(c, "storagewdb", "homedir");
	if (home.empty()) return false;
	std::string data = conf_get(c, "storagewdb", "datadir"), logs = conf_get(c, "storagewdb", "logdir");
	std::string bdir = conf_get(c, "storagewdb", "backupdir");
	home = resolve(s->workdir, home);
	d.data = resolve(home, data.empty() ? "dbdata" : data);
	d.logs = resolve(home, logs.empty() ? "dblogs" : logs);
	d.backupdir = resolve(s->workdir, bdir.empty() ? "backup" : bdir);
	return true;
}

// one service's database -> dest (dest\dbdata, dest\dblogs)
static bool backup_db(Service *s, const std::string &dest, std::string &err)
{
	DbDirs d;
	if (!db_dirs(s, d)) { err = T("configuracao do banco nao encontrada"); return false; }
	if (!g_mgr.alive(s)) {
		if (!dir_exists(d.data)) { err = T("banco ainda nao criado"); return false; }
		copy_tree(d.data, dest + "\\" + last_part(d.data), true);
		copy_tree(d.logs, dest + "\\" + last_part(d.logs), true);
		return true;
	}
	std::vector<std::string> before = sub_dirs(d.backupdir);
	std::set<std::string> old(before.begin(), before.end());
	std::string trigger = s->workdir + "\\.backup";
	write_file(trigger, "");
	// the checkpoint runs every 10 s; the copy of a few MB takes moments
	for (int i = 0; i < 1200; ++i) {
		Sleep(100);
		if (!g_mgr.alive(s)) { err = T("o servico parou durante o backup"); DeleteFileW(widen(trigger).c_str()); return false; }
		for (const std::string &n : sub_dirs(d.backupdir)) {
			if (old.count(n) || !file_exists(d.backupdir + "\\" + n + "\\backup.ok")) continue;
			std::string src = d.backupdir + "\\" + n;
			DeleteFileW(widen(src + "\\backup.ok").c_str());
			if (!MoveFileExW(widen(src).c_str(), widen(dest).c_str(), MOVEFILE_WRITE_THROUGH)) {
				copy_tree(src, dest, true);
				remove_tree(src);
			}
			return true;
		}
	}
	DeleteFileW(widen(trigger).c_str());
	err = T("o servico nao fez a copia em 2 minutos (veja o log)");
	return false;
}

static void write_restore_notes(const std::string &dir, const std::vector<std::pair<std::string, DbDirs>> &dbs,
                                const std::string &clsconfig)
{
	std::string t;
	t += T("COMO RESTAURAR ESTE BACKUP\r\n");
	t += "==========================\r\n\r\n";
	t += T("1. Desligue o servidor (comando exit no pwserver).\r\n");
	t += T("2. Guarde uma copia do estado atual antes de substituir.\r\n");
	t += T("3. Copie, substituindo:\r\n");
	t += "     accounts.db  ->  " + g_accounts.file() + "\r\n";
	for (auto &p : dbs) {
		t += "     " + p.first + "\\" + last_part(p.second.data) + "  ->  " + p.second.data + "\r\n";
		t += "     " + p.first + "\\" + last_part(p.second.logs) + "  ->  " + p.second.logs + "\r\n";
	}
	if (!clsconfig.empty())
		t += "     gamedbd\\clsconfig  ->  " + clsconfig + T("   (modelos dos personagens iniciais)\r\n");
	t += T("   (apague antes o conteudo das pastas de destino, para nao misturar arquivos)\r\n");
	t += T("4. Ligue o servidor.\r\n");
	write_file(dir + "\\" + T("RESTAURAR.txt"), t);
}

// automatic backups beyond backup-keep, oldest first
static void prune(const std::string &root)
{
	int keep = g_props.geti("backup-keep");
	if (keep <= 0) return;
	std::vector<std::string> v;
	for (const std::string &n : sub_dirs(root))
		if (n.compare(0, 5, "auto_") == 0) v.push_back(n);
	for (size_t i = 0; i + keep < v.size(); ++i) {
		remove_tree(root + "\\" + v[i]);
		INFO("backup antigo apagado: backups\\%s", v[i].c_str());
	}
}

static std::mutex g_backup_mutex;

bool run_backup(bool automatic)
{
	std::lock_guard<std::mutex> l(g_backup_mutex);
	if (g_mgr.quit) return false;
	std::string root = g_mgr.base + "\\backups";
	std::string name = std::string(automatic ? "auto_" : "manual_") + now_str("%Y-%m-%d_%H-%M-%S");
	std::string dir = root + "\\" + name;
	make_dirs(dir);
	bool ok = true;
	std::string err;
	if (!g_accounts.backup(dir + "\\accounts.db", err)) {
		ERR("backup: contas falhou: %s", err.c_str());
		ok = false;
	}
	std::vector<std::pair<std::string, DbDirs>> dbs;
	for (const char *svc : { "gamedbd", "uniquenamed" }) {
		Service *s = g_mgr.find(svc);
		if (!s) continue;
		err.clear();
		if (!backup_db(s, dir + "\\" + svc, err)) {
			ERR("backup: %s falhou: %s", svc, err.c_str());
			ok = false;
			continue;
		}
		DbDirs d;
		if (db_dirs(s, d)) dbs.push_back({ svc, d });
	}
	// the class templates edited with "modelos" (re-imported at every start)
	std::string cls;
	if (Service *s = g_mgr.find("gamedbd")) {
		cls = s->workdir + "\\clsconfig";
		if (!file_exists(cls) || !dir_exists(dir + "\\gamedbd") || !copy_file(cls, dir + "\\gamedbd\\clsconfig", true))
			cls.clear();
	}
	write_restore_notes(dir, dbs, cls);
	if (ok) INFO("backup salvo em backups\\%s (contas, personagens e nomes)", name.c_str());
	else WARN("backup em backups\\%s ficou incompleto (veja as mensagens acima)", name.c_str());
	if (automatic) prune(root);
	return ok;
}

void backup_loop()
{
	time_t next = 0;
	long long announced = -1;
	while (!g_mgr.quit) {
		Sleep(1000);
		long long iv = parse_duration(g_props.get("backup-interval"));
		if (iv > 0 && iv < 300) iv = 300;   // at least 5 minutes
		if (iv != announced) {
			announced = iv;
			if (iv > 0)
				INFO("backup automatico a cada %lld min, guardando os %d mais recentes", iv / 60, g_props.geti("backup-keep"));
		}
		Service *db = g_mgr.find("gamedbd");
		if (iv <= 0 || g_mgr.stopping || !db || !g_mgr.alive(db)) { next = 0; continue; }
		time_t now = time(NULL);
		if (!next) { next = now + iv; continue; }   // first one an interval after the start
		if (now < next) continue;
		run_backup(true);
		next = time(NULL) + iv;
	}
}

void backup_wait_idle()
{
	std::lock_guard<std::mutex> l(g_backup_mutex);
}
