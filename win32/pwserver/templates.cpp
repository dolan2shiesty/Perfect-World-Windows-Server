// console command "modelos": edit the class templates (roleid 16..31).
//
//   modelos exportar : gamedbd exportrole 16..31 -> modelos\<roleid>_<classe>_<sexo>.xml
//   modelos aplicar  : gamedbd importrole <each xml>, then exportclsconfig, and the
//                      result replaces run\gamedbd\clsconfig (re-imported at every start)
//
// Both work on a temporary database built only from the clsconfig file
// (run\gamedbd\modelos_tmp), never on the live one, so they are safe with the
// server running; the server reads clsconfig only when gamedbd starts.
#include "templates.h"
#include "services.h"

static const char *k_classes[] = {
	"Guerreiro", "Mago", "Espiritualista", "Feiticeira", "Barbaro", "Mercenario",
	"Arqueiro", "Sacerdote", "Arcano", "Mistica", "Retalhador", "Tormentador",
};

// run gamedbd in a working directory and collect stdout (and stderr if asked)
static bool run_gamedbd(const std::string &workdir, const std::string &args, std::string &out, bool with_err)
{
	SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
	HANDLE rd, wr;
	if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
	SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
	HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
	STARTUPINFOW si = {};
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESTDHANDLES;
	si.hStdInput = nul;
	si.hStdOutput = wr;
	si.hStdError = with_err ? wr : nul;
	PROCESS_INFORMATION pi = {};
	std::wstring cmd = widen(Manager::quote(g_mgr.bin + "\\gamedbd.exe") + " gamesys.conf " + args);
	std::wstring dir = widen(workdir);
	BOOL ok = CreateProcessW(NULL, &cmd[0], NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, dir.c_str(), &si, &pi);
	CloseHandle(wr);
	CloseHandle(nul);
	if (!ok) { CloseHandle(rd); return false; }
	char buf[65536];
	DWORD n;
	while (ReadFile(rd, buf, sizeof(buf), &n, NULL) && n > 0) out.append(buf, n);
	CloseHandle(rd);
	WaitForSingleObject(pi.hProcess, INFINITE);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	return true;
}

// first <variable name="NAME" ...>VALUE</variable> of the xml, as int
static bool xml_int(const std::string &x, const char *name, int &v)
{
	std::string key = std::string("<variable name=\"") + name + "\"";
	size_t i = x.find(key);
	if (i == std::string::npos) return false;
	i = x.find('>', i);
	if (i == std::string::npos) return false;
	return sscanf(x.c_str() + i + 1, "%d", &v) == 1;
}

static std::vector<std::string> list_xml(const std::string &dir)
{
	std::vector<std::string> v;
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(widen(dir + "\\*.xml").c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return v;
	do {
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.push_back(narrow(fd.cFileName));
	} while (FindNextFileW(h, &fd));
	FindClose(h);
	std::sort(v.begin(), v.end());
	return v;
}

static void remove_tree(const std::string &dir)
{
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(widen(dir + "\\*").c_str(), &fd);
	if (h != INVALID_HANDLE_VALUE) {
		do {
			std::string name = narrow(fd.cFileName);
			if (name == "." || name == "..") continue;
			std::string p = dir + "\\" + name;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) remove_tree(p);
			else { SetFileAttributesW(widen(p).c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(widen(p).c_str()); }
		} while (FindNextFileW(h, &fd));
		FindClose(h);
	}
	RemoveDirectoryW(widen(dir).c_str());
}

// a scratch gamedbd database holding only the templates of live\clsconfig
static bool make_tmp_db(const std::string &live, const std::string &tmp)
{
	remove_tree(tmp);
	make_dirs(tmp);
	if (!copy_file(live + "\\gamesys.conf", tmp + "\\gamesys.conf", true) ||
	    !copy_file(live + "\\clsconfig", tmp + "\\clsconfig", true)) {
		ERR("nao foi possivel copiar gamesys.conf / clsconfig de %s", live.c_str());
		return false;
	}
	std::string out;
	run_gamedbd(tmp, "importclsconfig", out, true);
	if (out.find("ClsConfig Imported") == std::string::npos) {
		ERR("nao foi possivel carregar o clsconfig: %s", trim(out).c_str());
		return false;
	}
	return true;
}

static bool gamedbd_running()
{
	Service *s = g_mgr.find("gamedbd");
	return (s && g_mgr.alive(s)) || port_open(29400);
}

static const char *k_readme =
	"Modelos de personagem (um por classe e sexo)\r\n"
	"=============================================\r\n"
	"\r\n"
	"Todo personagem novo nasce como copia do modelo da sua classe: nivel, local\r\n"
	"de nascimento, inventario, equipamentos e banco.\r\n"
	"\r\n"
	"Como editar (no console do pwserver; pode ser com o servidor ligado):\r\n"
	"  1. modelos exportar  (cria um .xml por modelo nesta pasta)\r\n"
	"  2. edite os .xml com o Bloco de Notas e salve\r\n"
	"  3. modelos aplicar   (grava os modelos; faz backup em backups\\)\r\n"
	"  4. se o servidor estiver ligado: restart gamedbd (ou stop e start)\r\n"
	"\r\n"
	"O servidor so le os modelos quando o gamedbd inicia; a partir dai os\r\n"
	"personagens criados usam os modelos novos.\r\n"
	"Para nao mudar um modelo, apague o .xml dele antes de aplicar.\r\n"
	"\r\n"
	"Campos uteis\r\n"
	"  <status>     level, hp, mp, exp, sp (pontos de habilidade)\r\n"
	"               posx / posy / posz + worldtag: local de nascimento\r\n"
	"               (posicao no mapa do jogo X Y = posx/10+400, posz/10+550;\r\n"
	"               posy e a altura; worldtag 1 = mundo principal)\r\n"
	"  <pocket>     capacity (espacos do inventario), money (moedas)\r\n"
	"               cada <inv>...</inv> dentro dele e um item\r\n"
	"  <equipment>  itens equipados (<inv> com pos = posicao do equipamento)\r\n"
	"  <storehouse> banco: capacity, money\r\n"
	"\r\n"
	"Item (<inv>): id = id do item, pos = espaco (0, 1, 2...), count = quantidade,\r\n"
	"max_count = maximo da pilha. Para acrescentar um item, copie um bloco\r\n"
	"<inv>...</inv> inteiro e troque id, pos e count; deixe data vazio\r\n"
	"(<variable name=\"data\" type=\"Octets\"></variable>) para itens simples\r\n"
	"como pocoes. Nao altere name, cls, gender nem o id do <base>.\r\n";

static void templates_export(const std::string &tmp, const std::string &dir)
{
	make_dirs(dir);
	write_file(dir + "\\LEIA-ME.txt", k_readme);
	int ok = 0;
	for (int rid = 16; rid < 32; ++rid) {
		std::string xml;
		run_gamedbd(tmp, "exportrole " + std::to_string(rid), xml, false);
		int cls = -1, gender = -1;
		if (xml.compare(0, 5, "<?xml") != 0 || !xml_int(xml, "cls", cls) || !xml_int(xml, "gender", gender)) {
			ERR("  modelo %d: nao foi possivel exportar", rid);
			continue;
		}
		for (const std::string &old : list_xml(dir))      // a previous export of this roleid
			if (old.compare(0, 3, std::to_string(rid) + "_") == 0) DeleteFileW(widen(dir + "\\" + old).c_str());
		char name[96];
		snprintf(name, sizeof(name), "%d_%s_%s.xml", rid,
		         cls >= 0 && cls < (int)(sizeof(k_classes) / sizeof(k_classes[0])) ? k_classes[cls] : ("classe" + std::to_string(cls)).c_str(),
		         gender ? "fem" : "masc");
		if (!write_file(dir + "\\" + name, xml)) { ERR("  nao foi possivel gravar %s", name); continue; }
		INFO("  %s", name);
		++ok;
	}
	INFO("%d modelo(s) exportado(s) em %s - edite e use 'modelos aplicar'", ok, dir.c_str());
}

static void templates_apply(const std::string &live, const std::string &tmp, const std::string &dir)
{
	std::vector<std::string> files = list_xml(dir);
	if (files.empty()) { ERR("nenhum .xml em %s - use 'modelos exportar' primeiro", dir.c_str()); return; }

	// check every file first
	std::map<int, std::string> by_rid;
	std::vector<std::pair<std::string, std::string>> clean;   // name, sanitized copy
	for (const std::string &f : files) {
		std::string x;
		if (!read_file(dir + "\\" + f, x)) { ERR("nao foi possivel ler %s", f.c_str()); return; }
		if (x.compare(0, 3, "\xEF\xBB\xBF") == 0) x.erase(0, 3);   // UTF-8 BOM (Bloco de Notas)
		std::string y;
		y.reserve(x.size());
		for (char ch : x) if (ch != '\r') y += ch;
		int rid = -1;
		if (y.find("<role>") == std::string::npos || !xml_int(y, "id", rid)) { ERR("%s nao parece um modelo exportado", f.c_str()); return; }
		if (rid < 16 || rid > 31) { ERR("%s: o id do <base> e %d (modelos sao 16 a 31)", f.c_str(), rid); return; }
		if (by_rid.count(rid)) { ERR("%s e %s sao o mesmo modelo (%d)", by_rid[rid].c_str(), f.c_str(), rid); return; }
		by_rid[rid] = f;
		clean.push_back({ f, y });
	}

	if (!make_tmp_db(live, tmp)) return;
	std::string xml = tmp + "\\modelo.xml";
	for (auto &c : clean) {
		write_file(xml, c.second);
		std::string out;
		run_gamedbd(tmp, "importrole modelo.xml", out, true);
		if (out.find("error") != std::string::npos || out.find("err :") != std::string::npos) {
			ERR("%s nao foi aceito: %s", c.first.c_str(), trim(out).c_str());
			ERR("nada foi aplicado");
			return;
		}
		INFO("  %s", c.first.c_str());
	}
	std::string out;
	run_gamedbd(tmp, "exportclsconfig", out, true);
	if (out.find("ClsConfig Exported") == std::string::npos) {
		ERR("exportclsconfig falhou: %s - nada foi aplicado", trim(out).c_str());
		return;
	}

	// The table file carries the id of the log it was last checkpointed with
	// (page 0, PageLayout::logger_id). The temporary database's log does not
	// exist in the live one: gamedbd would look for it, fail to open the
	// storage and crash. An old id (like the stock file's) makes it adopt the
	// live log instead.
	{
		std::string data;
		if (!read_file(tmp + "\\clsconfig", data) || data.size() < 4096) {
			ERR("clsconfig gerado invalido - nada foi aplicado");
			return;
		}
		const uint32_t old_id = 1;
		memcpy(&data[24], &old_id, sizeof(old_id));
		if (!write_file(tmp + "\\clsconfig", data)) { ERR("nao foi possivel ajustar o clsconfig - nada foi aplicado"); return; }
	}

	std::string cls = live + "\\clsconfig";
	CreateDirectoryW(widen(g_mgr.base + "\\backups").c_str(), NULL);
	char stamp[32];
	time_t now = time(NULL);
	strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", localtime(&now));
	std::string bak = g_mgr.base + "\\backups\\clsconfig_" + stamp;
	if (!copy_file(cls, bak, true)) { ERR("nao foi possivel fazer o backup de %s - nada foi aplicado", cls.c_str()); return; }
	if (!copy_file(tmp + "\\clsconfig", cls, true)) { ERR("nao foi possivel gravar %s", cls.c_str()); return; }
	INFO("%d modelo(s) aplicado(s); clsconfig salvo (backup do anterior: %s)", (int)clean.size(), bak.c_str());
	if (gamedbd_running())
		INFO("o servidor esta ligado: os modelos novos valem depois de 'restart gamedbd' (ou stop e start)");
	else
		INFO("os personagens criados a partir do proximo start usam os modelos novos");
}

void templates_command(const std::vector<std::string> &a)
{
	std::string sub = a.size() >= 2 ? lower(a[1]) : std::string();
	if (sub != "exportar" && sub != "aplicar") {
		ERR("uso: modelos exportar | modelos aplicar   (veja o LEIA-ME da pasta modelos)");
		return;
	}
	Service *s = g_mgr.find("gamedbd");
	if (!s) { ERR("servico gamedbd nao configurado"); return; }
	std::string dir = g_mgr.base + "\\modelos";
	std::string tmp = s->workdir + "\\modelos_tmp";
	if (sub == "exportar") { if (make_tmp_db(s->workdir, tmp)) templates_export(tmp, dir); }
	else templates_apply(s->workdir, tmp, dir);
	remove_tree(tmp);
}
