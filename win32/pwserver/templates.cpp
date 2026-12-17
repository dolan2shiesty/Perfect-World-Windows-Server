// console command "modelos": edit the class templates (roleid 16..31).
//
//   modelos exportar : one simple text file per class in modelos (level, items
//                      by id, skills...) and one for every class (TODOS.txt)
//   modelos aplicar  : checks the files, changes the templates and writes
//                      run\gamedbd\clsconfig (re-imported at every start)
//   modelos exportar xml / aplicar xml : the complete data, in modelos\xml
//
// All work on a temporary database built only from the clsconfig file
// (run\gamedbd\modelos_tmp), never on the live one, so they are safe with the
// server running; the server reads clsconfig only when gamedbd starts.
#include "templates.h"
#include "services.h"
#include "players.h"

static const char *k_classes[] = {
	"Guerreiro", "Mago", "Espiritualista", "Feiticeira", "Barbaro", "Mercenario",
	"Arqueiro", "Sacerdote", "Arcano", "Mistica", "Retalhador", "Tormentador",
};

// the template each class is created from (gamedbd GetDataRoleId): one per
// class, whatever the gender; 25, 26, 29 and 30 exist but are never used
static const int k_class_rid[] = { 16, 19, 20, 23, 24, 27, 28, 31, 18, 17, 21, 22 };
static const int k_classes_n = sizeof(k_class_rid) / sizeof(k_class_rid[0]);

static bool rid_used(int rid)
{
	for (int c = 0; c < k_classes_n; ++c) if (k_class_rid[c] == rid) return true;
	return false;
}

// run gamedbd in a working directory and collect stdout (and stderr if asked)
static bool run_gamedbd(const std::string &workdir, const std::string &args, std::string &out, bool with_err)
{
	SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
	HANDLE rd, wr;
	std::unique_lock<std::mutex> spawn(g_spawn_m);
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
	spawn.unlock();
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

static std::vector<std::string> list_files(const std::string &dir, const char *pattern)
{
	std::vector<std::string> v;
	WIN32_FIND_DATAW fd;
	HANDLE h = FindFirstFileW(widen(dir + "\\" + pattern).c_str(), &fd);
	if (h == INVALID_HANDLE_VALUE) return v;
	do {
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.push_back(narrow(fd.cFileName));
	} while (FindNextFileW(h, &fd));
	FindClose(h);
	std::sort(v.begin(), v.end());
	return v;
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
	// the scratch gamedbd runs only offline commands: keep it away from the
	// running logservice (otherwise every run logs OnAddSession/OnDelSession)
	std::string conf;
	if (read_file(tmp + "\\gamesys.conf", conf)) {
		conf_set(conf, "LogclientClient", "port", "1");
		conf_set(conf, "LogclientTcpClient", "port", "1");
		write_file(tmp + "\\gamesys.conf", conf);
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

static const char *k_readme_xml =
	"Modelos de personagem (um por classe)\r\n"
	"======================================\r\n"
	"\r\n"
	"Todo personagem novo nasce como copia do modelo da sua classe: nivel, local\r\n"
	"de nascimento, inventario, equipamentos e banco. O modelo vale para os dois\r\n"
	"sexos da classe (o jogo so troca o sexo).\r\n"
	"\r\n"
	"Como editar (no console do pwserver; pode ser com o servidor ligado):\r\n"
	"  1. modelos exportar xml  (cria um .xml por modelo nesta pasta)\r\n"
	"  2. edite os .xml com o Bloco de Notas e salve\r\n"
	"  3. modelos aplicar xml   (grava os modelos; faz backup em backups\\)\r\n"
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
	"               cada <items>...</items> dentro dele e um item\r\n"
	"  <equipment>  itens equipados (<inv> com pos = posicao do equipamento)\r\n"
	"  <storehouse> banco: capacity, money\r\n"
	"\r\n"
	"Item: id = id do item, pos = espaco (0, 1, 2...), count = quantidade,\r\n"
	"max_count = maximo da pilha. Para acrescentar um item, copie um bloco\r\n"
	"inteiro e troque id, pos e count; deixe data vazio\r\n"
	"(<variable name=\"data\" type=\"Octets\"></variable>) para itens simples\r\n"
	"como pocoes. Nao altere name, cls, gender nem o id do <base>.\r\n";

static void templates_export(const std::string &tmp, const std::string &dir)
{
	make_dirs(dir);
	write_file(dir + "\\" + T("LEIA-ME.txt"), T(k_readme_xml));
	// files of a previous export (this one, or the old per-gender names)
	for (const std::string &old : list_files(dir, "*.xml")) {
		int rid = 0;
		if (sscanf(old.c_str(), "%d_", &rid) == 1 && rid >= 16 && rid <= 31) {
			DeleteFileW(widen(dir + "\\" + old).c_str());
			if (!rid_used(rid)) INFO("  %s apagado (o jogo nao usa o modelo %d)", old.c_str(), rid);
		}
	}
	int ok = 0;
	for (int c = 0; c < k_classes_n; ++c) {
		int rid = k_class_rid[c];
		std::string xml;
		run_gamedbd(tmp, "exportrole " + std::to_string(rid), xml, false);
		if (xml.compare(0, 5, "<?xml") != 0) {
			ERR("  modelo %d (%s): nao foi possivel exportar", rid, T(k_classes[c]));
			continue;
		}
		std::string name = std::to_string(rid) + "_" + T(k_classes[c]) + ".xml";
		if (!write_file(dir + "\\" + name, xml)) { ERR("  nao foi possivel gravar %s", name.c_str()); continue; }
		INFO("  %s", name.c_str());
		++ok;
	}
	INFO("%d modelo(s) exportado(s) em %s - edite e use 'modelos aplicar xml'", ok, dir.c_str());
}

static std::vector<std::string> sorted_lines(const std::string &x)
{
	std::vector<std::string> v;
	for (const std::string &l : split(x, '\n')) if (!trim(l).empty()) v.push_back(trim(l));
	std::sort(v.begin(), v.end());
	return v;
}

// puts the templates (name, xml) in the temporary database, checks what was
// stored and replaces live\clsconfig with the result
static void import_and_save(const std::string &live, const std::string &tmp, const std::vector<std::pair<std::string, std::string>> &clean)
{
	std::string xml = tmp + "\\modelo.xml";
	for (const auto &c : clean) {
		write_file(xml, c.second);
		std::string out;
		run_gamedbd(tmp, "importrole modelo.xml", out, true);
		if (out.find("error") != std::string::npos || out.find("err :") != std::string::npos) {
			ERR("%s nao foi aceito: %s", c.first.c_str(), trim(out).c_str());
			ERR("nada foi aplicado");
			return;
		}
		// what was stored must be what was asked
		int rid = 0;
		std::string back;
		xml_int(c.second, "id", rid);
		run_gamedbd(tmp, "exportrole " + std::to_string(rid), back, false);
		if (sorted_lines(back) != sorted_lines(c.second)) {
			ERR("%s nao foi gravado por completo", c.first.c_str());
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

static void templates_apply(const std::string &live, const std::string &tmp, const std::string &dir)
{
	std::vector<std::string> files = list_files(dir, "*.xml");
	if (files.empty()) { ERR("nenhum .xml em %s - use 'modelos exportar xml' primeiro", dir.c_str()); return; }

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
		if (!rid_used(rid))
			WARN("%s: o modelo %d nao e usado pelo jogo (use 'modelos exportar xml' para ter os arquivos certos)", f.c_str(), rid);
		if (by_rid.count(rid)) { ERR("%s e %s sao o mesmo modelo (%d)", by_rid[rid].c_str(), f.c_str(), rid); return; }
		by_rid[rid] = f;
		clean.push_back({ f, y });
	}

	if (!make_tmp_db(live, tmp)) return;
	import_and_save(live, tmp, clean);
}

// ------------------------------------------------ simple text files

// what "gs.exe --modelinfo" tells about the classes and the skills
struct ClassInfo { int lv_hp, lv_mp, vit_hp, eng_mp; float dmg, magic, def, res; };
struct SkillInfo { int cls, max_level, cultivation; std::string name; };
struct ModelInfo { std::map<int, ClassInfo> classes; std::map<uint32_t, SkillInfo> skills; };

static bool load_model_info(ModelInfo &mi)
{
	std::string elements = g_mgr.gamed + "\\config\\elements.data", out;
	if (!file_exists(elements)) { ERR("o comando modelos precisa dos dados do mundo (gamed\\config\\elements.data)"); return false; }
	run_capture(Manager::quote(g_mgr.bin + "\\gs.exe") + " --modelinfo " + Manager::quote(elements), out);
	for (const std::string &raw : split(out, '\n')) {
		std::vector<std::string> f = split(trim(raw), '\t');
		if (f.size() == 10 && f[0] == "C") {
			ClassInfo c;
			c.lv_hp = atoi(f[2].c_str()); c.lv_mp = atoi(f[3].c_str());
			c.vit_hp = atoi(f[4].c_str()); c.eng_mp = atoi(f[5].c_str());
			c.dmg = (float)atof(f[6].c_str()); c.magic = (float)atof(f[7].c_str());
			c.def = (float)atof(f[8].c_str()); c.res = (float)atof(f[9].c_str());
			mi.classes[atoi(f[1].c_str())] = c;
		}
		else if (f.size() >= 5 && f[0] == "S")
			mi.skills[(uint32_t)strtoul(f[1].c_str(), NULL, 10)] =
				{ atoi(f[2].c_str()), atoi(f[3].c_str()), atoi(f[4].c_str()), f.size() > 5 ? to_utf8_display(f[5]) : std::string() };
	}
	if ((int)mi.classes.size() < k_classes_n || mi.skills.empty()) {
		ERR("nao foi possivel ler os dados das classes (bin\\gs.exe) - use o gs.exe da mesma versao do pwserver");
		return false;
	}
	return true;
}

// <tag>...</tag> of the template: [from, to) is what is between them
static bool xml_section(const std::string &x, const char *tag, size_t &from, size_t &to)
{
	std::string open = std::string("<") + tag + ">", close = std::string("</") + tag + ">";
	from = x.find(open);
	if (from == std::string::npos) return false;
	from += open.size();
	to = x.find(close, from);
	return to != std::string::npos;
}

// value of <variable name="NAME"...> between from and to
static bool xml_value(const std::string &x, size_t from, size_t to, const char *name, size_t &vfrom, size_t &vto)
{
	size_t i = x.find(std::string("<variable name=\"") + name + "\"", from);
	if (i == std::string::npos || i >= to) return false;
	vfrom = x.find('>', i) + 1;
	vto = x.find('<', vfrom);
	return vfrom != 0 && vto != std::string::npos && vto <= to;
}

static std::string xget(const std::string &x, const char *tag, const char *name)
{
	size_t a, b, c, d;
	return xml_section(x, tag, a, b) && xml_value(x, a, b, name, c, d) ? x.substr(c, d - c) : std::string();
}

static void xset(std::string &x, const char *tag, const char *name, const std::string &v)
{
	size_t a, b, c, d;
	if (xml_section(x, tag, a, b) && xml_value(x, a, b, name, c, d)) x.replace(c, d - c, v);
}

static int xgeti(const std::string &x, const char *tag, const char *name) { return atoi(xget(x, tag, name).c_str()); }
static void xseti(std::string &x, const char *tag, const char *name, long long v) { xset(x, tag, name, std::to_string(v)); }

struct ModelItem { uint32_t id = 0; int pos = -1, count = 1, max = 1, proctype = 0, expire = 0, guid1 = 0, guid2 = 0, mask = 0; std::string data; };

static const int PROC_BIND = 0x8000;   // cgame/gs/item.h ITEM_PROC_TYPE_BIND

// the items of a section: blocks <items> (inventory, bank) or <inv> (equipment)
static std::vector<ModelItem> xml_items(const std::string &x, const char *tag, const char *block)
{
	std::vector<ModelItem> v;
	size_t a, b, p, q;
	if (!xml_section(x, tag, a, b)) return v;
	std::string sec = x.substr(a, b - a);
	while (xml_section(sec, block, p, q)) {
		std::string one = std::string("<i>") + sec.substr(p, q - p) + "</i>";
		ModelItem m;
		m.id = (uint32_t)strtoul(xget(one, "i", "id").c_str(), NULL, 10);
		m.pos = xgeti(one, "i", "pos"); m.count = xgeti(one, "i", "count"); m.max = xgeti(one, "i", "max_count");
		m.data = xget(one, "i", "data");
		m.proctype = xgeti(one, "i", "proctype"); m.expire = xgeti(one, "i", "expire_date");
		m.guid1 = xgeti(one, "i", "guid1"); m.guid2 = xgeti(one, "i", "guid2"); m.mask = xgeti(one, "i", "mask");
		v.push_back(m);
		sec.erase(0, q + 1);
	}
	std::sort(v.begin(), v.end(), [](const ModelItem &l, const ModelItem &r) { return l.pos < r.pos; });
	return v;
}

static void xml_set_items(std::string &x, const char *tag, const char *block, const std::vector<ModelItem> &items)
{
	size_t a, b, p, q;
	if (!xml_section(x, tag, a, b)) return;
	std::string sec = x.substr(a, b - a), open = std::string("<") + block + ">", close = std::string("</") + block + ">";
	while (xml_section(sec, block, p, q)) {
		p -= open.size(); q += close.size();
		while (q < sec.size() && sec[q] == '\n') ++q;
		sec.erase(p, q - p);
	}
	for (const ModelItem &m : items) {
		auto var = [&](const char *n, const char *t, const std::string &v) {
			sec += std::string("<variable name=\"") + n + "\" type=\"" + t + "\">" + v + "</variable>\n";
		};
		sec += open + "\n";
		var("id", "int", std::to_string(m.id)); var("pos", "int", std::to_string(m.pos));
		var("count", "int", std::to_string(m.count)); var("max_count", "int", std::to_string(m.max));
		var("data", "Octets", m.data);
		var("proctype", "int", std::to_string(m.proctype)); var("expire_date", "int", std::to_string(m.expire));
		var("guid1", "int", std::to_string(m.guid1)); var("guid2", "int", std::to_string(m.guid2));
		var("mask", "int", std::to_string(m.mask));
		sec += close + "\n";
	}
	x.replace(a, b - a, sec);
}

// status "skills": count, then id, ability, level (32 bits each)
struct ModelSkill { uint32_t id; int ability, level; };

static std::vector<ModelSkill> get_skills(const std::string &x)
{
	std::vector<ModelSkill> v;
	std::string b;
	if (!unhex(xget(x, "status", "skills"), b) || b.size() < 4) return v;
	uint32_t n;
	memcpy(&n, &b[0], 4);
	for (uint32_t i = 0; i < n && 4 + (size_t)(i + 1) * 12 <= b.size(); ++i) {
		ModelSkill s;
		memcpy(&s, &b[4 + i * 12], 12);
		v.push_back(s);
	}
	return v;
}

static void set_skills(std::string &x, const std::vector<ModelSkill> &v)
{
	uint32_t n = (uint32_t)v.size();
	std::string b((const char *)&n, 4);
	for (const ModelSkill &s : v) b.append((const char *)&s, 12);
	xset(x, "status", "skills", hex((const unsigned char *)b.data(), b.size()));
}

// status "property": extend_prop of cgame/common/property.h, 37 values of 32 bits
enum { P_VIT = 0, P_ENG, P_STR, P_AGI, P_HP, P_MP, P_DMG_LOW = 13, P_DMG_HIGH, P_MAG_LOW = 27, P_MAG_HIGH, P_RES = 29, P_DEF = 34, P_COUNT = 37 };

static bool get_prop(const std::string &x, std::vector<int32_t> &p)
{
	std::string b;
	if (!unhex(xget(x, "status", "property"), b) || b.size() < (P_COUNT - 1) * 4 || b.size() > P_COUNT * 4) return false;
	p.assign(b.size() / 4, 0);
	memcpy(&p[0], b.data(), p.size() * 4);
	return true;
}

static void set_prop(std::string &x, const std::vector<int32_t> &p)
{
	xset(x, "status", "property", hex((const unsigned char *)&p[0], p.size() * 4));
}

// place of birth as "<map> X Y height", in the coordinates the game shows
static std::string place_text(const std::string &x)
{
	int tag = xgeti(x, "status", "worldtag");
	std::string map = tag == 1 ? std::string("gs01") : std::to_string(tag);
	for (const auto &m : g_mgr.maps()) if (m.tag == tag) { map = m.inst; break; }
	char b[128];
	snprintf(b, sizeof(b), "%s %.1f %.1f %.1f", map.c_str(), atof(xget(x, "status", "posx").c_str()) / 10 + 400,
	         atof(xget(x, "status", "posz").c_str()) / 10 + 550, atof(xget(x, "status", "posy").c_str()) / 10);
	return b;
}

static int max_level()
{
	int v = atoi(g_props.get("max-level").c_str());
	if (v >= 1 && v <= 150) return v;
	std::string conf;
	if (read_file(g_mgr.gamed + "\\ptemplate.conf", conf)) v = atoi(conf_get(conf, "GENERAL", "logic_level_limit").c_str());
	return v >= 1 && v <= 150 ? v : 150;
}

static const char *k_keys[] = {
	"nivel", "cultivo", "constituicao", "inteligencia", "forca", "destreza", "pontos-extras", "pontos-habilidade",
	"reputacao", "moedas", "espacos-inventario", "moedas-banco", "espacos-banco", "nascimento",
};
static const char *k_sections[] = { "[inventario]", "[equipamento]", "[banco]", "[habilidades]" };
enum { S_BAG, S_EQUIP, S_BANK, S_SKILLS, S_COUNT };

static const char *k_readme =
	"Personagens iniciais\r\n"
	"====================\r\n"
	"\r\n"
	"Todo personagem novo nasce como copia do modelo da sua classe. Cada arquivo\r\n"
	"desta pasta e uma classe, e vale para os dois sexos.\r\n"
	"\r\n"
	"Como usar (no console do pwserver; pode ser com o servidor ligado):\r\n"
	"  1. modelos exportar   cria os arquivos com os valores atuais\r\n"
	"  2. edite os arquivos com o Bloco de Notas e salve\r\n"
	"  3. modelos aplicar    confere tudo e grava. Se houver um erro, mostra o\r\n"
	"                        arquivo e a linha, e nada e mudado\r\n"
	"  4. restart gamedbd    se o servidor estiver ligado\r\n"
	"So mudam os personagens criados depois disso; os que ja existem, nao.\r\n"
	"\r\n"
	"TODOS.txt vale para todas as classes: o que estiver nele e somado ao arquivo\r\n"
	"de cada classe. Serve para dar o mesmo kit inicial a todo mundo.\r\n"
	"\r\n"
	"Itens: um por linha, com o ID e a quantidade. Exemplo:\r\n"
	"  [inventario]\r\n"
	"  1234 50\r\n"
	"  5678 1 preso\r\n"
	"Sem quantidade, vai 1. Com a palavra preso, o item fica vinculado ao\r\n"
	"personagem. No equipamento, o lugar de cada item e escolhido sozinho; confira\r\n"
	"se a classe e o nivel podem usar o item.\r\n"
	"\r\n"
	"Habilidades: uma por linha, com o ID e o nivel. Os IDs estao em\r\n"
	"habilidades.txt.\r\n"
	"\r\n"
	"O que vem depois de # e so comentario. Para nao mudar uma classe, apague o\r\n"
	"arquivo dela. Um novo 'modelos exportar' guarda os arquivos anteriores em\r\n"
	"backups\\ e cria outros com os valores atuais.\r\n"
	"\r\n"
	"Para mexer em tudo (uso avancado): modelos exportar xml e modelos aplicar xml,\r\n"
	"na pasta modelos\\xml.\r\n";

static std::string model_text(const std::string &x, const char *cls)
{
	std::vector<int32_t> p;
	if (!get_prop(x, p)) return std::string();
	int level = xgeti(x, "status", "level");
	int spent = p[P_VIT] + p[P_ENG] + p[P_STR] + p[P_AGI] - 20;
	std::string t;
	auto title = [&](const std::string &s) { t += "# " + s + "\r\n"; };
	auto key = [&](const char *k, const std::string &v, const char *note) {
		std::string l = std::string(T(k)) + " = " + v;
		if (*note) {
			if (l.size() < 32) l.resize(32, ' ');
			l += std::string(" # ") + T(note);
		}
		t += l + "\r\n";
	};
	auto num = [](long long v) { return std::to_string(v); };
	title(T("Personagem inicial: ") + std::string(T(cls)));
	title(T("Edite, salve e use no pwserver: modelos aplicar   (ajuda: LEIA-ME.txt)"));
	t += "\r\n";
	key("nivel", num(level), "a vida, a mana e os pontos de atributo acompanham o nivel");
	key("cultivo", num(xgeti(x, "status", "level2")), "0 a 8; 20 a 22 e 30 a 32 = os dois caminhos finais");
	key("constituicao", num(p[P_VIT]), "atributos: minimo 5; cada nivel da 5 pontos");
	key("inteligencia", num(p[P_ENG]), "o que nao for usado fica livre para o jogador");
	key("forca", num(p[P_STR]), "");
	key("destreza", num(p[P_AGI]), "");
	key("pontos-extras", num(xgeti(x, "status", "pp") + spent - 5 * (level - 1)), "pontos de atributo alem dos do nivel");
	key("pontos-habilidade", num(xgeti(x, "status", "sp")), "alma, para aprender habilidades");
	key("reputacao", num(xgeti(x, "status", "reputation")), "");
	key("moedas", num(xgeti(x, "pocket", "money")), "ate 200000000");
	key("espacos-inventario", num(xgeti(x, "pocket", "capacity")), "32 a 120");
	key("moedas-banco", num(xgeti(x, "storehouse", "money")), "ate 2000000000");
	key("espacos-banco", num(xgeti(x, "storehouse", "capacity")), "16 a 200");
	key("nascimento", place_text(x), "mapa X Y altura, ou so X Y no mundo principal");
	auto items = [&](int sec, const char *note, const char *tag, const char *block) {
		t += std::string("\r\n") + T(k_sections[sec]) + "   # " + T(note) + "\r\n";
		for (const ModelItem &m : xml_items(x, tag, block))
			t += num(m.id) + " " + num(m.count) + (m.proctype & PROC_BIND ? std::string(" ") + T("preso") : std::string()) + "\r\n";
	};
	items(S_BAG, "um item por linha: ID quantidade", "pocket", "items");
	items(S_EQUIP, "itens ja vestidos: ID quantidade", "equipment", "inv");
	items(S_BANK, "itens no banco: ID quantidade", "storehouse", "items");
	t += std::string("\r\n") + T(k_sections[S_SKILLS]) + "   # " + T("uma por linha: ID nivel (lista em habilidades.txt)") + "\r\n";
	for (const ModelSkill &s : get_skills(x)) t += num(s.id) + " " + num(s.level) + "\r\n";
	return t;
}

static bool write_text(const std::string &path, const std::string &text) { return write_file(path, "\xEF\xBB\xBF" + text); }

static std::string model_file(const char *name) { return std::string(T(name)) + ".txt"; }

static bool write_skill_list(const std::string &dir, const ModelInfo &mi)
{
	std::string t = std::string("# ") + T("Habilidades: ID, nivel maximo, cultivo necessario e nome (como esta nos dados do servidor)") + "\r\n";
	for (int c = 0; c <= k_classes_n; ++c) {
		t += std::string("\r\n== ") + T(c < k_classes_n ? k_classes[c] : "Todas as classes") + " ==\r\n";
		for (const auto &s : mi.skills)
			if (s.second.cls == (c < k_classes_n ? c : 255))
				t += std::to_string(s.first) + "\t" + std::to_string(s.second.max_level) + "\t" +
				     std::to_string(s.second.cultivation) + "\t" + s.second.name + "\r\n";
	}
	return write_text(dir + "\\" + model_file("habilidades"), t);
}

static void simple_export(const std::string &tmp, const std::string &dir)
{
	ModelInfo mi;
	if (!load_model_info(mi)) return;
	// read every template before touching the folder
	std::vector<std::string> text;
	for (int c = 0; c < k_classes_n; ++c) {
		std::string xml;
		run_gamedbd(tmp, "exportrole " + std::to_string(k_class_rid[c]), xml, false);
		std::string t = xml.compare(0, 5, "<?xml") == 0 ? model_text(xml, k_classes[c]) : std::string();
		if (t.empty()) { ERR("  modelo %d (%s): nao foi possivel exportar", k_class_rid[c], T(k_classes[c])); return; }
		text.push_back(t);
	}
	make_dirs(dir);
	// the files of the previous export go to backups\, the old .xml to modelos\xml
	std::string old = g_mgr.base + "\\backups\\modelos_" + now_str("%Y-%m-%d_%H-%M-%S");
	int moved = 0;
	for (const std::string &f : list_files(dir, "*.txt")) {
		if (!moved) make_dirs(old);
		if (!MoveFileExW(widen(dir + "\\" + f).c_str(), widen(old + "\\" + f).c_str(), MOVEFILE_REPLACE_EXISTING)) {
			ERR("nao foi possivel guardar %s (o arquivo esta aberto?)", f.c_str());
			return;
		}
		++moved;
	}
	for (const std::string &f : list_files(dir, "*.xml")) {
		make_dirs(dir + "\\xml");
		MoveFileExW(widen(dir + "\\" + f).c_str(), widen(dir + "\\xml\\" + f).c_str(), 0);
	}
	if (moved) INFO("os arquivos anteriores foram guardados em %s", old.c_str());
	bool ok = write_text(dir + "\\" + T("LEIA-ME.txt"), T(k_readme));
	for (int c = 0; c < k_classes_n; ++c) ok = write_text(dir + "\\" + model_file(k_classes[c]), text[c]) && ok;
	std::string all = std::string("# ") + T("Vale para todas as classes: o que estiver aqui e somado ao arquivo de cada uma.") + "\r\n# " +
		T("Tire o # da frente para usar.") + "\r\n\r\n# " + T("moedas") + " = 1000\r\n";
	for (int i = 0; i < S_COUNT; ++i) all += std::string("\r\n") + T(k_sections[i]) + "\r\n";
	ok = write_text(dir + "\\" + model_file("TODOS"), all) && ok;
	ok = write_skill_list(dir, mi) && ok;
	if (!ok) { ERR("nao foi possivel gravar %s", dir.c_str()); return; }
	INFO("%d classes exportadas em %s - edite os .txt e use 'modelos aplicar'", k_classes_n, dir.c_str());
}

struct ModelLine { std::string file; int line; std::vector<std::string> w; };
struct ModelFile
{
	std::map<std::string, ModelLine> keys;      // Portuguese name -> value
	std::vector<ModelLine> lines[S_COUNT];
	bool has[S_COUNT] = {};
};

static int g_model_errors;

static void model_error(const ModelLine &l, const char *fmt, ...)
{
	char buf[512];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), T(fmt), ap);
	va_end(ap);
	if (++g_model_errors > 30) return;
	ERR("%s, linha %d: %s", l.file.c_str(), l.line, buf);
}

static bool to_number(const std::string &s, long long lo, long long hi, long long &v)
{
	if (s.empty() || s.size() > 12) return false;
	char *end;
	v = strtoll(s.c_str(), &end, 10);
	return !*end && v >= lo && v <= hi;
}

// lower case, without the accents someone may type in the Portuguese names
static std::string fold(const std::string &s)
{
	static const char *map[][2] = {
		{ "\xc3\xa1", "a" }, { "\xc3\xa2", "a" }, { "\xc3\xa3", "a" }, { "\xc3\xa9", "e" }, { "\xc3\xaa", "e" }, { "\xc3\xad", "i" },
		{ "\xc3\xb3", "o" }, { "\xc3\xb5", "o" }, { "\xc3\xba", "u" }, { "\xc3\xa7", "c" },
	};
	std::string r = lower(s);
	for (auto &m : map)
		for (size_t p; (p = r.find(m[0])) != std::string::npos; ) r.replace(p, 2, m[1]);
	return r;
}

static bool parse_model(const std::string &path, const std::string &name, ModelFile &m)
{
	std::string t;
	if (!read_file(path, t)) { ERR("nao foi possivel ler %s", name.c_str()); ++g_model_errors; return false; }
	if (t.compare(0, 2, "\xFF\xFE") == 0) {     // "Unicode" of the Notepad
		std::wstring w((t.size() - 2) / 2, L'\0');
		if (!w.empty()) memcpy(&w[0], t.data() + 2, w.size() * 2);
		t = narrow(w);
	}
	if (t.compare(0, 3, "\xEF\xBB\xBF") == 0) t.erase(0, 3);
	int n = 0, sec = -1;
	for (std::string raw : split(t, '\n')) {
		ModelLine l;
		l.file = name;
		l.line = ++n;
		size_t h = raw.find('#');
		if (h != std::string::npos) raw.erase(h);
		raw = trim(raw);
		if (raw.empty()) continue;
		if (raw[0] == '[') {
			sec = -1;
			for (int i = 0; i < S_COUNT; ++i)
				if (fold(raw) == k_sections[i] || lower(raw) == T(k_sections[i])) sec = i;
			if (sec < 0) { model_error(l, "parte desconhecida: %s", raw.c_str()); sec = S_COUNT; }
			else if (m.has[sec]) model_error(l, "%s aparece duas vezes", raw.c_str());
			else m.has[sec] = true;
			continue;
		}
		size_t eq = raw.find('=');
		if (eq != std::string::npos) {
			std::string k = trim(raw.substr(0, eq)), known;
			for (const char *c : k_keys) if (fold(k) == c || lower(k) == T(c)) known = c;
			l.w = split_ws(raw.substr(eq + 1));
			if (known.empty()) model_error(l, "opcao desconhecida: %s", k.c_str());
			else if (l.w.empty()) model_error(l, "falta o valor de %s", k.c_str());
			else if (m.keys.count(known)) model_error(l, "%s aparece duas vezes", k.c_str());
			else m.keys[known] = l;
			continue;
		}
		if (sec == S_COUNT) continue;             // already reported
		for (char &ch : raw) if (ch == ',' || ch == ';') ch = ' ';
		l.w = split_ws(raw);
		if (sec < 0 || l.w.empty()) { model_error(l, "nao entendi: %s", raw.c_str()); continue; }
		m.lines[sec].push_back(l);
	}
	return true;
}

// the items of the lines, in the positions 0, 1, 2... (equipment: where each one is worn)
static std::vector<ModelItem> make_items(const std::vector<ModelLine> &lines, std::vector<ModelItem> old, bool equip, int capacity)
{
	std::vector<ModelItem> v;
	std::set<int> used;
	int next = 0;
	for (const ModelLine &l : lines) {
		long long id, qty = 1;
		bool bound = false;
		std::vector<std::string> w = l.w;
		if (w.size() > 1 && (fold(w.back()) == "preso" || lower(w.back()) == T("preso"))) { bound = true; w.pop_back(); }
		if (w.size() > 2 || !to_number(w[0], 1, 2000000000, id) || (w.size() == 2 && !to_number(w[1], 1, 1000000, qty))) {
			model_error(l, "escreva: ID quantidade");
			continue;
		}
		ModelItem m;
		int pile = 1;
		// an item the template already has keeps its attributes
		auto it = std::find_if(old.begin(), old.end(), [&](const ModelItem &o) { return o.id == (uint32_t)id; });
		if (it != old.end()) {
			m = *it;
			old.erase(it);
			pile = std::max(1, m.max);
		} else {
			std::string err;
			int found = item_pile((uint32_t)id, pile, err);
			if (found < 0) { model_error(l, "%s", err.c_str()); return v; }
			if (!found) { model_error(l, "o item %lld nao existe", id); continue; }
			ItemBody b;
			if (!item_body((uint32_t)id, b)) { model_error(l, "o jogo nao consegue criar o item %lld", id); continue; }
			m.id = (uint32_t)id;
			m.data = hex((const unsigned char *)b.data.data(), b.data.size());
			m.proctype = b.proctype; m.mask = b.mask; m.expire = b.expire;
			m.max = pile;
			if (b.expire) WARN("%s, linha %d: o item %lld tem prazo de validade, que conta a partir de agora", l.file.c_str(), l.line, id);
		}
		m.proctype = bound ? m.proctype | PROC_BIND : m.proctype & ~PROC_BIND;
		if (equip) {
			if (qty > pile) { model_error(l, "no maximo %d deste item num lugar", pile); continue; }
			// mask: one bit per place; with the top bit, the places from 32 on
			int base = (uint32_t)m.mask & 0x80000000u ? 32 : 0, pos = m.pos >= 0 && !used.count(m.pos) ? m.pos : -1;
			bool wearable = pos >= 0;
			for (int i = 0; i < 30 && pos < 0; ++i)
				if (m.mask & (1 << i)) { wearable = true; if (!used.count(base + i)) pos = base + i; }
			if (!wearable) { model_error(l, "o item %lld nao e de vestir", id); continue; }
			if (pos < 0) { model_error(l, "ja ha outro item no lugar do item %lld", id); continue; }
			used.insert(pos);
			m.pos = pos;
			m.count = (int)qty;
			v.push_back(m);
			continue;
		}
		if ((qty + pile - 1) / pile + next > capacity) { model_error(l, "nao cabe: sao %d espacos", capacity); return v; }
		for (; qty > 0; qty -= pile) {
			m.pos = next++;
			m.count = (int)std::min<long long>(qty, pile);
			v.push_back(m);
		}
	}
	return v;
}

// the template x of a class with what the file asks
static void change_model(std::string &x, int cls, const ModelFile &f, const ModelInfo &mi)
{
	auto num = [&](const char *k, long long lo, long long hi, long long cur) -> long long {
		auto it = f.keys.find(k);
		if (it == f.keys.end()) return cur;
		long long v;
		// a value that is already in the template is always accepted
		if (it->second.w.size() == 1 && (to_number(it->second.w[0], lo, hi, v) || to_number(it->second.w[0], cur, cur, v))) return v;
		model_error(it->second, "%s: use um numero de %lld a %lld", T(k), lo, hi);
		return cur;
	};
	std::vector<int32_t> p;
	if (!get_prop(x, p)) { ERR("nao foi possivel ler os atributos do modelo"); ++g_model_errors; return; }
	const ClassInfo &ci = mi.classes.at(cls);

	// level: what the game adds in player_template::__LevelUp, from the old to the new level
	int old_level = xgeti(x, "status", "level");
	int level = (int)num("nivel", 1, max_level(), old_level);
	auto grow = [&](float per) { return (int)((float)level * per) - (int)((float)old_level * per); };
	int old_spent = p[P_VIT] + p[P_ENG] + p[P_STR] + p[P_AGI] - 20;
	int old_extra = xgeti(x, "status", "pp") + old_spent - 5 * (old_level - 1);
	p[P_HP] += ci.lv_hp * (level - old_level);
	p[P_MP] += ci.lv_mp * (level - old_level);
	p[P_DMG_LOW] += grow(ci.dmg); p[P_DMG_HIGH] += grow(ci.dmg);
	p[P_MAG_LOW] += grow(ci.magic); p[P_MAG_HIGH] += grow(ci.magic);
	p[P_DEF] += grow(ci.def);
	for (int i = 0; i < 5; ++i) p[P_RES + i] += grow(ci.res);

	// attributes
	static const char *names[4] = { "constituicao", "inteligencia", "forca", "destreza" };
	int spent = -20;
	for (int i = 0; i < 4; ++i) {
		int v = (int)num(names[i], 5, 2000, p[i]);
		if (i == P_VIT) p[P_HP] += ci.vit_hp * (v - p[i]);
		if (i == P_ENG) p[P_MP] += ci.eng_mp * (v - p[i]);
		p[i] = v;
		spent += v;
	}
	int extra = (int)num("pontos-extras", 0, 10000, old_extra);
	int points = 5 * (level - 1) + extra;
	if (spent > points) {
		for (const char *k : { "pontos-extras", "nivel", "constituicao", "inteligencia", "forca", "destreza" })
			if (f.keys.count(k)) {
				model_error(f.keys.at(k), "os atributos usam %d pontos, mas o nivel %d da %d (aumente pontos-extras)", spent, level, points);
				break;
			}
	}
	set_prop(x, p);
	xseti(x, "status", "level", level);
	xseti(x, "status", "pp", points - spent);
	if (level != old_level) xseti(x, "status", "exp", 0);
	xseti(x, "status", "hp", p[P_HP]);
	xseti(x, "status", "mp", p[P_MP]);

	long long cult = num("cultivo", 0, 32, xgeti(x, "status", "level2"));
	if ((cult > 8 && cult < 20) || (cult > 22 && cult < 30)) {
		if (f.keys.count("cultivo")) model_error(f.keys.at("cultivo"), "cultivo: use 0 a 8, 20 a 22 ou 30 a 32");
	}
	xseti(x, "status", "level2", cult);
	xseti(x, "status", "sp", num("pontos-habilidade", 0, 2000000000, xgeti(x, "status", "sp")));
	xseti(x, "status", "reputation", num("reputacao", 0, 2000000000, xgeti(x, "status", "reputation")));
	xseti(x, "pocket", "money", num("moedas", 0, 200000000, xgeti(x, "pocket", "money")));
	int bag = (int)num("espacos-inventario", 32, 120, xgeti(x, "pocket", "capacity"));
	xseti(x, "pocket", "capacity", bag);
	xseti(x, "storehouse", "money", num("moedas-banco", 0, 2000000000, xgeti(x, "storehouse", "money")));
	int bank = (int)num("espacos-banco", 16, 200, xgeti(x, "storehouse", "capacity"));
	xseti(x, "storehouse", "capacity", bank);

	// place of birth
	auto b = f.keys.find("nascimento");
	if (b != f.keys.end()) {
		std::vector<std::string> w = b->second.w;
		std::string joined;
		for (const std::string &s : w) joined += (joined.empty() ? "" : " ") + s;
		if (joined != place_text(x)) {
			int tag = 1;
			bool known = true;
			if (w.size() == 4 || (w.size() == 3 && isalpha((unsigned char)w[0][0]))) {
				known = false;
				for (const auto &m : g_mgr.maps())
					if (lower(m.inst) == lower(w[0]) || std::to_string(m.tag) == w[0]) { tag = m.tag; known = true; break; }
				if (!known && (lower(w[0]) == "gs01" || w[0] == std::to_string(xgeti(x, "status", "worldtag")))) {   // gs off: no map list
					tag = lower(w[0]) == "gs01" ? 1 : atoi(w[0].c_str());
					known = true;
				}
				if (!known) model_error(b->second, "mapa desconhecido: %s (veja: maps)", w[0].c_str());
				w.erase(w.begin());
			}
			double v[3] = { 0, 0, 0 };
			bool ok = w.size() == 2 || w.size() == 3;
			for (size_t i = 0; ok && i < w.size(); ++i) {
				char *end;
				v[i] = strtod(w[i].c_str(), &end);
				ok = !*end && v[i] > -5000 && v[i] < 5000;
			}
			if (!ok) model_error(b->second, "escreva: nascimento = X Y   ou   mapa X Y altura");
			else if (known) {
				char t[64];
				auto set = [&](const char *n, double d) { snprintf(t, sizeof(t), "%.9g", (double)(float)d); xset(x, "status", n, t); };
				set("posx", (v[0] - 400) * 10);
				set("posz", (v[1] - 550) * 10);
				set("posy", v[2] * 10);             // below the ground, the gs puts it on the ground
				xseti(x, "status", "worldtag", tag);
			}
		}
	}

	xml_set_items(x, "pocket", "items", make_items(f.lines[S_BAG], xml_items(x, "pocket", "items"), false, bag));
	xml_set_items(x, "equipment", "inv", make_items(f.lines[S_EQUIP], xml_items(x, "equipment", "inv"), true, 0));
	xml_set_items(x, "storehouse", "items", make_items(f.lines[S_BANK], xml_items(x, "storehouse", "items"), false, bank));

	// skills
	std::vector<ModelSkill> old = get_skills(x);
	std::map<uint32_t, ModelSkill> skills;      // the game keeps them sorted by id
	for (const ModelLine &l : f.lines[S_SKILLS]) {
		long long id, lv = 1;
		if (l.w.size() > 2 || !to_number(l.w[0], 1, 65535, id) || (l.w.size() == 2 && !to_number(l.w[1], 1, 1000, lv))) {
			model_error(l, "escreva: ID nivel");
			continue;
		}
		ModelSkill s = { (uint32_t)id, 0, (int)lv };
		auto it = std::find_if(old.begin(), old.end(), [&](const ModelSkill &o) { return o.id == s.id; });
		if (it != old.end()) s.ability = it->ability;
		if (it == old.end() || it->level != s.level) {
			auto k = mi.skills.find(s.id);
			if (k == mi.skills.end()) { model_error(l, "a habilidade %lld nao existe (veja habilidades.txt)", id); continue; }
			if (k->second.cls != 255 && k->second.cls != cls) { model_error(l, "a habilidade %lld nao e da classe %s", id, T(k_classes[cls])); continue; }
			if (lv > k->second.max_level) { model_error(l, "a habilidade %lld vai ate o nivel %d", id, k->second.max_level); continue; }
		}
		if (!skills.insert({ s.id, s }).second) model_error(l, "a habilidade %lld aparece duas vezes", id);
	}
	std::vector<ModelSkill> v;
	for (const auto &s : skills) v.push_back(s.second);
	set_skills(x, v);
}

static void simple_apply(const std::string &live, const std::string &tmp, const std::string &dir)
{
	g_model_errors = 0;
	std::map<int, ModelFile> files;
	ModelFile all;
	std::string all_name = model_file("TODOS");
	for (const std::string &f : list_files(dir, "*.txt")) {
		std::string lf = lower(f);
		if (lf == lower(T("LEIA-ME.txt")) || lf == lower(model_file("habilidades"))) continue;
		if (lf == lower(all_name)) { parse_model(dir + "\\" + f, f, all); continue; }
		int cls = -1;
		for (int c = 0; c < k_classes_n; ++c) if (lf == lower(model_file(k_classes[c]))) cls = c;
		if (cls < 0) { WARN("%s ignorado: nao e o nome de uma classe", f.c_str()); continue; }
		ModelFile &m = files[cls];
		if (!parse_model(dir + "\\" + f, f, m)) continue;
		for (int i = 0; i < S_COUNT; ++i)
			if (!m.has[i]) { ERR("%s: falta a parte %s", f.c_str(), T(k_sections[i])); ++g_model_errors; }
	}
	if (files.empty() && !g_model_errors) {
		ERR("nenhum arquivo de classe em %s - use 'modelos exportar' primeiro", dir.c_str());
		return;
	}
	ModelInfo mi;
	if (!load_model_info(mi) || !make_tmp_db(live, tmp)) return;
	std::vector<std::pair<std::string, std::string>> changed;
	for (auto &it : files) {
		ModelFile m = it.second;
		for (const auto &k : all.keys) m.keys[k.first] = k.second;
		for (int i = 0; i < S_COUNT; ++i) m.lines[i].insert(m.lines[i].end(), all.lines[i].begin(), all.lines[i].end());
		std::string before;
		run_gamedbd(tmp, "exportrole " + std::to_string(k_class_rid[it.first]), before, false);
		if (before.compare(0, 5, "<?xml") != 0) {
			ERR("  modelo %d (%s): nao foi possivel exportar", k_class_rid[it.first], T(k_classes[it.first]));
			++g_model_errors;
			continue;
		}
		std::string x = before;
		change_model(x, it.first, m, mi);
		if (sorted_lines(x) != sorted_lines(before)) changed.push_back({ T(k_classes[it.first]), x });
	}
	if (g_model_errors) { ERR("%d erro(s): corrija e use 'modelos aplicar' de novo - nada foi aplicado", g_model_errors); return; }
	if (changed.empty()) { INFO("nada mudou: os modelos ja estao como nos arquivos"); return; }
	import_and_save(live, tmp, changed);
}

void templates_command(const std::vector<std::string> &a)
{
	std::string sub = a.size() >= 2 ? lower(a[1]) : std::string();
	if (sub == "export") sub = "exportar";
	if (sub == "apply") sub = "aplicar";
	bool xml = a.size() == 3 && lower(a[2]) == "xml";
	if ((sub != "exportar" && sub != "aplicar") || (a.size() > 2 && !xml)) {
		ERR("uso: modelos exportar | modelos aplicar   (veja o LEIA-ME da pasta modelos)");
		return;
	}
	Service *s = g_mgr.find("gamedbd");
	if (!s) { ERR("servico gamedbd nao configurado"); return; }
	std::string dir = g_mgr.base + "\\modelos";
	std::string tmp = s->workdir + "\\modelos_tmp";
	if (sub == "exportar") {
		if (make_tmp_db(s->workdir, tmp)) {
			if (xml) templates_export(tmp, dir + "\\xml");
			else simple_export(tmp, dir);
		}
	}
	else if (xml) templates_apply(s->workdir, tmp, dir + "\\xml");
	else simple_apply(s->workdir, tmp, dir);
	remove_tree(tmp);
}
