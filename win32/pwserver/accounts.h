// accounts.db (SQLite): the login accounts (see ACCOUNTS-DB.md)
#pragma once
#include "common.h"

struct Account
{
	int userid = 0;
	std::string name;
	std::string passkey;   // raw MD5(name + password), what the client derives too
	bool gm = false;
	long long created = 0;
	long long last_login = 0;
	std::string last_ip;
	std::string last_hwid;   // computer id the client sent at the last login ("" = none)
};

// a login ban (table bans): an account, an IP or a computer (hwid)
struct Ban
{
	int id = 0;
	std::string kind;      // conta | ip | hwid
	std::string value;     // account name, IP or hwid
	std::string account;   // the account it was made from (for unban <conta>)
	std::string reason;
	long long created = 0;
	long long until = 0;   // unix time; 0 = permanent
};

// Accounts live in an SQLite database (accounts.db) that other programs (a
// registration site, an admin panel) may read and write while the server
// runs: every call goes to the database, nothing is cached.
//
// Schema (PRAGMA user_version = 1):
//   accounts(userid INTEGER PRIMARY KEY, name TEXT UNIQUE, passkey TEXT
//            = hex md5(name + password), gm INTEGER 0/1, created INTEGER
//            unix time, last_login INTEGER, last_ip TEXT, last_hwid TEXT)
//   meta(key TEXT PRIMARY KEY, value TEXT)      next_userid
//   free_userids(userid INTEGER PRIMARY KEY, reusable INTEGER 0/1)
//   bans(id INTEGER PRIMARY KEY, kind TEXT conta|ip|hwid, value TEXT, account
//        TEXT, reason TEXT, created INTEGER, until INTEGER 0 = permanent)
// New user ids: the smallest reusable free id, else next_userid (then += 16:
// PW user ids are multiples of 16). An id freed while the server runs stays
// reusable = 0 until the next start (gdeliveryd still caches it).
class Accounts
{
	std::mutex m;
	sqlite3 *db = nullptr;
	std::string path;

	struct Stmt
	{
		sqlite3_stmt *st = nullptr;
		Stmt(sqlite3 *db, const char *sql)
		{
			if (sqlite3_prepare_v2(db, sql, -1, &st, NULL) != SQLITE_OK)
				ERR("sqlite: %s (%s)", sqlite3_errmsg(db), sql);
		}
		~Stmt() { sqlite3_finalize(st); }
		Stmt &bind(int i, int v) { sqlite3_bind_int(st, i, v); return *this; }
		Stmt &bind(int i, long long v) { sqlite3_bind_int64(st, i, v); return *this; }
		Stmt &bind(int i, const std::string &v) { sqlite3_bind_text(st, i, v.c_str(), (int)v.size(), SQLITE_TRANSIENT); return *this; }
		bool step() { return st && sqlite3_step(st) == SQLITE_ROW; }   // true while there is a row
		bool exec() { int rc = st ? sqlite3_step(st) : SQLITE_ERROR; return rc == SQLITE_DONE || rc == SQLITE_ROW; }
		int i(int c) { return sqlite3_column_int(st, c); }
		long long ll(int c) { return sqlite3_column_int64(st, c); }
		std::string s(int c)
		{
			const unsigned char *t = sqlite3_column_text(st, c);
			return t ? std::string((const char *)t, sqlite3_column_bytes(st, c)) : std::string();
		}
	};

	bool exec(const char *sql)
	{
		char *e = nullptr;
		if (sqlite3_exec(db, sql, NULL, NULL, &e) == SQLITE_OK) return true;
		ERR("sqlite: %s", e ? e : "?");
		sqlite3_free(e);
		return false;
	}

	// copy the WAL into accounts.db after each change, so the .db file alone
	// is complete (a copy or a backup of just accounts.db loses nothing)
	void flush() { if (db) sqlite3_wal_checkpoint_v2(db, NULL, SQLITE_CHECKPOINT_PASSIVE, NULL, NULL); }

	static const char *COLS() { return "userid, name, passkey, gm, created, last_login, last_ip, last_hwid"; }
	static Account row(Stmt &q)
	{
		Account a;
		a.userid = q.i(0);
		a.name = q.s(1);
		unhex(q.s(2), a.passkey);
		a.gm = q.i(3) != 0;
		a.created = q.ll(4);
		a.last_login = q.ll(5);
		a.last_ip = q.s(6);
		a.last_hwid = q.s(7);
		return a;
	}

	int meta_int(const char *key, int def)
	{
		Stmt q(db, "SELECT value FROM meta WHERE key = ?");
		q.bind(1, std::string(key));
		return q.step() ? atoi(q.s(0).c_str()) : def;
	}
	void set_meta(const char *key, long long v)
	{
		Stmt(db, "INSERT INTO meta(key, value) VALUES(?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value")
			.bind(1, std::string(key)).bind(2, std::to_string(v)).exec();
	}

	// the old accounts.txt (pwserver before the SQLite migration)
	void import_txt(const std::string &txt)
	{
		std::string data;
		if (!read_file(txt, data)) return;
		int next_id = 1024, n = 0;
		exec("BEGIN");
		for (const std::string &raw : split(data, '\n')) {
			std::string line = trim(raw);
			if (line.compare(0, 14, "# next_userid ") == 0) next_id = std::max(next_id, atoi(line.c_str() + 14));
			if (line.compare(0, 15, "# free_userids ") == 0)
				for (const std::string &f : split_ws(line.substr(15)))
					if (atoi(f.c_str()) > 0) Stmt(db, "INSERT OR IGNORE INTO free_userids(userid, reusable) VALUES(?, 1)").bind(1, atoi(f.c_str())).exec();
			if (line.empty() || line[0] == '#') continue;
			std::vector<std::string> f = split_ws(line);
			std::string key;
			if (f.size() < 3 || !unhex(f[2], key) || key.size() != 16) { WARN("accounts.txt: linha invalida ignorada: %s", line.c_str()); continue; }
			int userid = atoi(f[0].c_str());
			Stmt ins(db, "INSERT OR IGNORE INTO accounts(userid, name, passkey, gm, created) VALUES(?, ?, ?, ?, ?)");
			ins.bind(1, userid).bind(2, f[1]).bind(3, lower(f[2])).bind(4, f.size() > 3 && f[3] == "1" ? 1 : 0)
			   .bind(5, (long long)(f.size() > 4 ? atoll(f[4].c_str()) : 0));
			if (ins.exec()) ++n;
			next_id = std::max(next_id, (userid / 16 + 1) * 16);
		}
		set_meta("next_userid", next_id);
		exec("COMMIT");
		std::string done = txt + ".migrado";
		MoveFileExW(widen(txt).c_str(), widen(done).c_str(), MOVEFILE_REPLACE_EXISTING);
		INFO("%d conta(s) importada(s) de accounts.txt para %s (o arquivo antigo ficou como accounts.txt.migrado)", n, path.c_str());
	}

public:
	bool load(const std::string &dbpath, const std::string &old_txt)
	{
		std::lock_guard<std::mutex> l(m);
		path = dbpath;
		bool fresh = !file_exists(dbpath);
		if (sqlite3_open_v2(dbpath.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, NULL) != SQLITE_OK) {
			ERR("nao foi possivel abrir %s: %s", dbpath.c_str(), db ? sqlite3_errmsg(db) : "?");
			return false;
		}
		sqlite3_busy_timeout(db, 5000);          // a site writing at the same moment: wait instead of failing
		exec("PRAGMA journal_mode = WAL");       // readers do not block the server and vice versa
		exec("PRAGMA synchronous = NORMAL");
		exec("CREATE TABLE IF NOT EXISTS accounts("
		     " userid     INTEGER PRIMARY KEY,"
		     " name       TEXT NOT NULL UNIQUE,"
		     " passkey    TEXT NOT NULL,"            // hex md5(name + password)
		     " gm         INTEGER NOT NULL DEFAULT 0,"
		     " created    INTEGER NOT NULL DEFAULT (strftime('%s','now')),"
		     " last_login INTEGER,"
		     " last_ip    TEXT)");
		exec("CREATE TABLE IF NOT EXISTS meta(key TEXT PRIMARY KEY, value TEXT)");
		exec("CREATE TABLE IF NOT EXISTS free_userids(userid INTEGER PRIMARY KEY, reusable INTEGER NOT NULL DEFAULT 1)");
		exec("CREATE TABLE IF NOT EXISTS bans("
		     " id      INTEGER PRIMARY KEY AUTOINCREMENT,"
		     " kind    TEXT NOT NULL,"                  // conta | ip | hwid
		     " value   TEXT NOT NULL,"
		     " account TEXT,"
		     " reason  TEXT,"
		     " created INTEGER,"
		     " until   INTEGER NOT NULL DEFAULT 0)");   // 0 = permanent
		if (!Stmt(db, "SELECT 1 FROM pragma_table_info('accounts') WHERE name = 'last_hwid'").step())
			exec("ALTER TABLE accounts ADD COLUMN last_hwid TEXT");
		exec("PRAGMA user_version = 2");
		if (fresh) import_txt(old_txt);
		// a new start: ids freed in the last session are safe to reuse now
		exec("UPDATE free_userids SET reusable = 1 WHERE reusable = 0");
		return true;
	}

	static bool valid_name(const std::string &n)
	{
		if (n.size() < 3 || n.size() > 32) return false;
		for (char c : n) if (!isalnum((unsigned char)c) && c != '_' && c != '-' && c != '.') return false;
		return true;
	}

	bool create(const std::string &name, const std::string &pass, bool gm, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = T("banco de contas indisponivel"); return false; }
		if (!valid_name(name)) { err = T("nome invalido (3-32 caracteres: letras, numeros, _ - .)"); return false; }
		if (pass.size() < 3) { err = T("senha muito curta"); return false; }
		{
			Stmt q(db, "SELECT name FROM accounts WHERE name = ? COLLATE NOCASE");
			q.bind(1, name);
			if (q.step()) { err = q.s(0) == name ? T("a conta ja existe") : T("ja existe a conta '") + q.s(0) + T("' (so muda maiuscula/minuscula)"); return false; }
		}
		exec("BEGIN IMMEDIATE");
		int userid = 0;
		{
			Stmt q(db, "SELECT userid FROM free_userids WHERE reusable = 1 AND userid NOT IN (SELECT userid FROM accounts) ORDER BY userid LIMIT 1");
			if (q.step()) userid = q.i(0);
		}
		if (userid) Stmt(db, "DELETE FROM free_userids WHERE userid = ?").bind(1, userid).exec();
		else {
			int next_id = meta_int("next_userid", 1024);
			Stmt q(db, "SELECT MAX(userid) FROM accounts");
			if (q.step()) next_id = std::max(next_id, (q.i(0) / 16 + 1) * 16);
			userid = next_id;
			set_meta("next_userid", next_id + 16);
		}
		std::string key = md5_raw(name + pass);
		Stmt ins(db, "INSERT INTO accounts(userid, name, passkey, gm, created) VALUES(?, ?, ?, ?, ?)");
		ins.bind(1, userid).bind(2, name).bind(3, hex((const unsigned char *)key.data(), key.size()))
		   .bind(4, gm ? 1 : 0).bind(5, (long long)time(NULL));
		if (!ins.exec()) { err = std::string(T("erro no banco: ")) + sqlite3_errmsg(db); exec("ROLLBACK"); return false; }
		exec("COMMIT");
		flush();
		return true;
	}

	bool set_password(const std::string &name, const std::string &pass, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = T("banco de contas indisponivel"); return false; }
		if (pass.size() < 3) { err = T("senha muito curta"); return false; }
		std::string key = md5_raw(name + pass);
		Stmt(db, "UPDATE accounts SET passkey = ? WHERE name = ?")
			.bind(1, hex((const unsigned char *)key.data(), key.size())).bind(2, name).exec();
		if (sqlite3_changes(db) == 0) { err = T("conta nao encontrada"); return false; }
		flush();
		return true;
	}

	bool set_gm(const std::string &name, bool gm, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = T("banco de contas indisponivel"); return false; }
		Stmt(db, "UPDATE accounts SET gm = ? WHERE name = ?").bind(1, gm ? 1 : 0).bind(2, name).exec();
		if (sqlite3_changes(db) == 0) { err = T("conta nao encontrada"); return false; }
		flush();
		return true;
	}

	// the deleted account's data is gone from the game databases: its id may be
	// reused, after the next server start
	void free_id(int userid)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return;
		Stmt(db, "INSERT INTO free_userids(userid, reusable) VALUES(?, 0) ON CONFLICT(userid) DO UPDATE SET reusable = 0")
			.bind(1, userid).exec();
		flush();
	}

	bool remove(const std::string &name, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = T("banco de contas indisponivel"); return false; }
		Stmt(db, "DELETE FROM accounts WHERE name = ?").bind(1, name).exec();
		if (sqlite3_changes(db) == 0) { err = T("conta nao encontrada"); return false; }
		flush();
		return true;
	}

	void record_login(int userid, const std::string &ip, const std::string &hwid)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return;
		Stmt(db, "UPDATE accounts SET last_login = ?, last_ip = ?, last_hwid = ? WHERE userid = ?")
			.bind(1, (long long)time(NULL)).bind(2, ip).bind(3, hwid).bind(4, userid).exec();
		flush();
	}

	// ---- bans

	static Ban ban_row(Stmt &q)
	{
		Ban b;
		b.id = q.i(0); b.kind = q.s(1); b.value = q.s(2); b.account = q.s(3);
		b.reason = q.s(4); b.created = q.ll(5); b.until = q.ll(6);
		return b;
	}

	int add_ban(const Ban &b)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return 0;
		Stmt q(db, "INSERT INTO bans(kind, value, account, reason, created, until) VALUES(?, ?, ?, ?, ?, ?)");
		q.bind(1, b.kind).bind(2, b.value).bind(3, b.account).bind(4, b.reason).bind(5, b.created).bind(6, b.until);
		if (!q.exec()) return 0;
		int id = (int)sqlite3_last_insert_rowid(db);
		flush();
		return id;
	}

	// the active ban on this kind and value, if there is one (the longest)
	bool find_ban(const std::string &kind, const std::string &value, Ban &out)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db || value.empty()) return false;
		Stmt q(db, "SELECT id, kind, value, account, reason, created, until FROM bans"
		           " WHERE kind = ? AND value = ? COLLATE NOCASE AND (until = 0 OR until > ?)"
		           " ORDER BY until = 0 DESC, until DESC LIMIT 1");
		q.bind(1, kind).bind(2, value).bind(3, (long long)time(NULL));
		if (!q.step()) return false;
		out = ban_row(q);
		return true;
	}

	std::vector<Ban> active_bans()
	{
		std::lock_guard<std::mutex> l(m);
		std::vector<Ban> v;
		if (!db) return v;
		Stmt q(db, "SELECT id, kind, value, account, reason, created, until FROM bans"
		           " WHERE until = 0 OR until > ? ORDER BY id");
		q.bind(1, (long long)time(NULL));
		while (q.step()) v.push_back(ban_row(q));
		return v;
	}

	// removes ban <id>, or every ban made from account <name> (id = 0); the
	// expired ones go too. Returns the active bans removed
	std::vector<Ban> remove_bans(int id, const std::string &name)
	{
		std::lock_guard<std::mutex> l(m);
		std::vector<Ban> v;
		if (!db) return v;
		long long now = time(NULL);
		const char *where = id ? " WHERE id = ?" : " WHERE account = ? COLLATE NOCASE OR (kind = 'conta' AND value = ? COLLATE NOCASE)";
		Stmt q(db, (std::string("SELECT id, kind, value, account, reason, created, until FROM bans") + where).c_str());
		Stmt d(db, (std::string("DELETE FROM bans") + where).c_str());
		if (id) { q.bind(1, id); d.bind(1, id); }
		else { q.bind(1, name).bind(2, name); d.bind(1, name).bind(2, name); }
		while (q.step()) { Ban b = ban_row(q); if (!b.until || b.until > now) v.push_back(b); }
		d.exec();
		flush();
		return v;
	}

	bool find(const std::string &name, Account &out)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return false;
		Stmt q(db, (std::string("SELECT ") + COLS() + " FROM accounts WHERE name = ?").c_str());
		q.bind(1, name);
		if (!q.step()) return false;
		out = row(q);
		return true;
	}

	bool find_id(int userid, Account &out)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) return false;
		Stmt q(db, (std::string("SELECT ") + COLS() + " FROM accounts WHERE userid = ?").c_str());
		q.bind(1, userid);
		if (!q.step()) return false;
		out = row(q);
		return true;
	}

	std::vector<Account> all()
	{
		std::lock_guard<std::mutex> l(m);
		std::vector<Account> v;
		if (!db) return v;
		Stmt q(db, (std::string("SELECT ") + COLS() + " FROM accounts ORDER BY userid").c_str());
		while (q.step()) v.push_back(row(q));
		return v;
	}

	// consistent copy while the server runs (VACUUM INTO)
	bool backup(const std::string &to, std::string &err)
	{
		std::lock_guard<std::mutex> l(m);
		if (!db) { err = T("banco de contas indisponivel"); return false; }
		Stmt q(db, "VACUUM INTO ?");
		q.bind(1, to);
		if (!q.exec()) { err = sqlite3_errmsg(db); return false; }
		return true;
	}

	const std::string &file() const { return path; }

	// on shutdown: closing the last connection checkpoints and removes the
	// -wal/-shm files
	void close()
	{
		std::lock_guard<std::mutex> l(m);
		if (db) sqlite3_close_v2(db);
		db = nullptr;
	}
};

inline Accounts g_accounts;
