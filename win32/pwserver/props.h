// server.properties and the INI (gamesys.conf) patching helpers
#pragma once
#include "common.h"

// key == nullptr: a section title (def == nullptr) or a note about the options
// below it (def == ""). The order here is the order of the file
struct PropDef { const char *key, *def, *comment; };

inline const PropDef PROP_DEFS[] = {
	{ nullptr, nullptr, "SERVIDOR E REDE" },
	{ "language", "pt-br", "Idioma do console, dos avisos aos jogadores, dos logs e deste arquivo: pt-br, en ou zh." },
	{ "server-name", "Perfect World", "Nome mostrado no console." },
	{ "link-port", "29000", "Porta TCP em que os jogadores conectam. Libere no firewall e no roteador." },
	{ "max-players", "3000", "Limite de jogadores conectados ao mesmo tempo." },
	{ "max-conn-per-ip", "10", "Conexões simultâneas por IP; as demais são recusadas. 0 = sem limite. O próprio PC (127.0.0.1) não conta." },
	{ "link-bind-address", "0.0.0.0", "Placa de rede que recebe os jogadores. 0.0.0.0 = todas." },
	{ "auth-port", "29200", "Porta interna do login. Não libere no roteador." },
	{ "zone-id", "1", "Número do servidor. De preferência, deixe 1." },
	{ "aid", "1", "Número do grupo de servidores. De preferência, deixe 1." },
	{ nullptr, nullptr, "MAPAS" },
	{ "gs-instances", "gs01,is61", "Mapas ligados junto com o servidor, separados por vírgula (veja os nomes com o comando maps). gs01 = mundo principal; is61 = mapa inicial dos personagens novos." },
	{ "fallback-pos", "510 650", "Onde entra o jogador cujo mapa está desligado: X Y do mapa do jogo, no mundo principal, e a altura opcional. Vazio = desligado." },
	{ "start-gs", "auto", "Ligar os mapas: auto = se houver dados do mundo; true ou false." },
	{ "gamed-dir", "gamed", "Pasta com os dados do mundo." },
	{ nullptr, nullptr, "REINÍCIO AUTOMÁTICO" },
	{ "auto-restart", "true", "Religar sozinho um serviço ou mapa que cair." },
	{ "restart-schedule", "", "Reinício diário do servidor inteiro, avisando os jogadores: HH:MM, ou vários separados por vírgula (ex: 05:00,17:00). Vazio = desligado." },
	{ "restart-warning", "10m", "Quanto tempo antes do reinício diário começar a avisar (ex: 10m, 30m)." },
	{ nullptr, nullptr, "CONTAS E BACKUP" },
	{ "accounts-db", "accounts.db", "Arquivo do banco de contas: relativo à pasta do pwserver, ou o caminho completo." },
	{ "gm-on-create", "false", "Contas novas já nascem GM." },
	{ "backup-interval", "6h", "Backup automático das contas e dos personagens, na pasta backups: 30m, 6h, 1d... (mínimo 5m). 0 = desligado." },
	{ "backup-keep", "10", "Quantos backups automáticos guardar; os mais antigos são apagados. 0 = todos." },
	{ nullptr, nullptr, "EVENTOS DE EXP E DROP" },
	{ nullptr, "", "De preferência, use os comandos exp, drop e eventos: eles preenchem estas opções e valem na hora." },
	{ "exp-rate", "1", "Multiplicador de EXP: 1 a 10, em passos de 0.5." },
	{ "exp-rate-until", "0", "Fim do evento de EXP (AAAA-MM-DD HH:MM). 0 = sem fim." },
	{ "drop-rate", "1", "Drop de itens: 1 = normal, 2 = em dobro." },
	{ "drop-rate-until", "0", "Fim do evento de drop (AAAA-MM-DD HH:MM). 0 = sem fim." },
	{ "event-schedule", "", "Eventos de toda semana, separados por ponto e vírgula (ex: sab 20:00-23:00 exp 2 drop; seg-sex 12:00-13:00 exp 1.5). Vazio = nenhum." },
	{ "event-announce", "true", "Avisar os jogadores quando um evento agendado começa e termina." },
	{ nullptr, nullptr, "AVISOS AUTOMÁTICOS" },
	{ "notice-interval", "0", "De quanto em quanto tempo enviar o próximo texto de avisos.txt (ex: 30m, 1h; mínimo 1m). 0 = desligado. O comando avisos também muda esta opção." },
	{ nullptr, nullptr, "NÍVEL, REFINO E HABILIDADES" },
	{ "max-level", "", "Nível máximo dos personagens, de 1 a 150. Vazio = o de gamed\\ptemplate.conf (normalmente 105)." },
	{ "refine-max", "12", "Nível máximo do refino de equipamentos, de 1 a 12. O que já passou do limite fica como está." },
	{ "skill-learn-anywhere", "true", "Comprar habilidades pela janela de habilidades (R), de qualquer lugar. false = só falando com o mestre da classe." },
	{ nullptr, nullptr, "PK E COMBATE" },
	{ "pk-mandatory", "true", "PK obrigatório: todos a partir do pk-min-level ficam sempre com o PK ligado. false = cada jogador liga e desliga o seu." },
	{ "pk-min-level", "30", "Nível mínimo para o PK, de 1 a 150. Abaixo dele, o jogador não ataca nem é atacado por outros jogadores." },
	{ "combat-swap-weapon", "true", "Trocar a arma em modo de combate." },
	{ "combat-swap-armor", "true", "Trocar a armadura em modo de combate: elmo, capa, peito, calça, bota e braçadeira." },
	{ "combat-swap-accessories", "true", "Trocar os acessórios em modo de combate: colar, cinto e anéis." },
	{ nullptr, nullptr, "SISTEMAS DO PERSONAGEM" },
	{ nullptr, "", "Astrolábio, meridianos e cartas com false: a janela não abre, não dá para evoluir e o bônus de quem já tem fica suspenso. Nada é apagado: tudo volta ao religar." },
	{ "astrolabe", "true", "Astrolábio." },
	{ "meridian", "true", "Meridianos." },
	{ "cards", "true", "Cartas (generais)." },
	{ "calendar-signin", "true", "Presença do calendário: EXP e alma por dia marcado, e os prêmios. false = o servidor recusa, com qualquer client." },
	{ "auto-pot", "true", "Uso automático de poções (auto pot). Quem obedece é o client: um client de outra origem pode ignorar." },
	{ "auto-pot-items", "36764,36765,36766,36767", "IDs dos itens que ativam o auto pot (até 16, separados por vírgula): basta ter um no inventário. Vazio = livre para todos." },
	{ nullptr, nullptr, "SERVIÇOS À DISTÂNCIA" },
	{ nullptr, "", "Botões do inventário e da janela de pets que abrem serviços de qualquer lugar. false = a janela não abre; os NPCs continuam atendendo." },
	{ "remote-bank", "true", "Armazém (baú)." },
	{ "remote-mail", "true", "Correio (envelope)." },
	{ "remote-repair", "true", "Conserto (bigorna)." },
	{ "remote-refine", "true", "Refino (setas)." },
	{ "remote-add-socket", "true", "Abrir slots (+)." },
	{ "remote-add-stone", "true", "Colocar pedras." },
	{ "remote-remove-stone", "true", "Remover pedras." },
	{ "remote-pet-hatch", "true", "Incubar pet." },
	{ "remote-pet-restore", "true", "Desincubar pet." },
	{ nullptr, nullptr, "CRIAÇÃO DE PERSONAGEM" },
	{ nullptr, "", "Raças que podem ser criadas. false = bloqueada; quem já existe continua jogando." },
	{ "race-human", "true", "Humanos: Guerreiro e Mago." },
	{ "race-untamed", "true", "Bárbaros: Bárbaro e Feiticeira." },
	{ "race-winged-elf", "true", "Alados: Arqueiro e Sacerdote." },
	{ "race-tideborn", "true", "Abissais: Mercenário e Espiritualista." },
	{ "race-earthguard", "true", "Guardiões: Arcano e Mística." },
	{ "race-nightshade", "true", "Sombrios: Retalhador e Tormentador." },
	{ nullptr, nullptr, "REGIÕES DE PAN GU" },
	{ nullptr, "", "false = ninguém entra na região, nem andando, nem por habilidade, nem por teleporte. GMs podem." },
	{ "region-tideborn", "true", "Abissais, no sul: Cidade das Tormentas, Acampamento Maré Negra, Ilha do Pesadelo..." },
	{ "region-earthguard", "true", "Guardiões, no sudoeste: Cidade de Tellus, do Altar da Lua ao Santuário Esquecido." },
	{ "region-nightshade", "true", "Sombrios, no leste: Cidade da Névoa Sombria, Templo Obscuro..." },
	{ nullptr, nullptr, "ATUALIZADOR DO CLIENT" },
	{ nullptr, "", "Envia arquivos novos do client aos jogadores, pelo patcher do jogo (comando atualizacao). Passo a passo no LEIA-ME.txt." },
	{ "update-server", "false", "Ligar o servidor de atualizações." },
	{ "update-address", "", "Endereço que os jogadores usam para chegar a este PC (IP público ou domínio). Vazio = o IP deste PC na rede local." },
	{ "update-port", "29080", "Porta TCP do servidor de atualizações. Libere no firewall e no roteador." },
	{ "update-base-version", "2", "Versão do client que você distribui: o primeiro número do config\\element\\version.sw dele." },
	{ "update-pid", "101", "O pid= do patcher\\server\\pid.ini do client. O patcher só atualiza se for igual." },
	{ nullptr, nullptr, "LOGS" },
	{ "log-player-actions", "true", "Registrar em logs\\jogadores o que os jogadores fazem: entrar, coletar, itens, lojas, mortes, correio, comércio..." },
	{ "log-chat", "false", "Registrar as conversas em logs\\chat. São mensagens privadas dos jogadores: ligue só se precisar." },
	{ "log-keep-days", "0", "Apagar os logs com mais de N dias (latest.log nunca). 0 = guardar todos." },
	{ nullptr, nullptr, "DIAGNÓSTICO" },
	{ nullptr, "", "Deixe desligado no dia a dia. Ligue só para investigar um problema." },
	{ "debug", "false", "Mostrar no console as mensagens de depuração do login e as mensagens comuns dos serviços." },
	{ "log-load-warnings", "false", "Cada mapa lista no log, ao iniciar, os dados com erro: NPC, mina, monstro ou receita que não existe..." },
	{ "log-performance", "false", "Cada mapa escreve no log, a cada 40 s, um relatório de desempenho de cerca de 250 linhas." },
};

class Properties
{
	std::map<std::string, std::string> v;
	mutable std::recursive_mutex mu;   // the console and the exp event thread both use it
public:
	std::string path;

	// text as "# ..." lines of at most 78 columns (Chinese characters take two
	// columns and may be split anywhere, except before closing punctuation)
	static std::string comment(const std::string &text)
	{
		std::wstring w = widen(text);
		auto wide = [](wchar_t c) { return c >= 0x2E80; };
		auto closing = [](wchar_t c) { return c && wcschr(L"\uFF0C\u3002\u3001\uFF1B\uFF1A\uFF09\uFF01\uFF1F\u201D", c) != nullptr; };
		auto opening = [](wchar_t c) { return c == 0xFF08 || c == 0x201C; };
		std::string out;
		size_t pos = 0;
		while (pos < w.size()) {
			size_t end = pos, cols = 0;
			while (end < w.size() && cols + (wide(w[end]) ? 2 : 1) <= 76) cols += wide(w[end++]) ? 2 : 1;
			if (end < w.size())
				for (size_t i = end; i > pos + 1; --i)
					if (w[i] == L' ' || w[i - 1] == L' ' ||
					    ((wide(w[i]) || wide(w[i - 1])) && !closing(w[i]) && !opening(w[i - 1]))) { end = i; break; }
			out += "# " + trim(narrow(w.substr(pos, end - pos))) + "\r\n";
			pos = end;
			while (pos < w.size() && w[pos] == L' ') ++pos;
		}
		return out;
	}

	static std::string section_block(int number, const char *title)
	{
		std::string line = "# " + std::string(76, '=') + "\r\n";
		return line + "# " + std::to_string(number) + ". " + T(title) + "\r\n" + line;
	}

	static std::string option_comment(const PropDef &d)
	{
		return comment(T(d.comment)) + "# " + T("Padrão: ") + (*d.def ? d.def : T("vazio")) + "\r\n";
	}

	static std::string header()
	{
		std::string line = "# " + std::string(76, '=') + "\r\n", o = line;
		o += comment(T("Configuração do servidor")) + "#\r\n";
		o += comment(T("Edite com o pwserver fechado: ele só lê este arquivo ao abrir, e os comandos exp, drop, eventos e avisos o gravam de novo."));
		o += comment(T("true = ligado, false = desligado. O valor padrão aparece acima de cada opção.")) + "#\r\n";
		o += comment(T("Seções:"));
		int n = 0;
		for (const PropDef &d : PROP_DEFS)
			if (!d.key && !d.def) { ++n; o += std::string(n < 10 ? "#    " : "#   ") + std::to_string(n) + ". " + T(d.comment) + "\r\n"; }
		return o + line;
	}

	bool load(const std::string &p)
	{
		path = p;
		bool existed = file_exists(p);
		std::string data;
		if (existed) read_file(p, data);
		for (const std::string &raw : split(data, '\n')) {
			std::string l = trim(raw);
			if (l.empty() || l[0] == '#' || l[0] == '!') continue;
			size_t eq = l.find('=');
			if (eq == std::string::npos) continue;
			v[trim(l.substr(0, eq))] = trim(l.substr(eq + 1));
		}
		if (!existed) {   // first start: the language of Windows
			int l = PRIMARYLANGID(GetUserDefaultUILanguage());
			v["language"] = l == LANG_PORTUGUESE ? "pt-br" : l == LANG_CHINESE ? "zh" : "en";
		}
		auto lang = v.find("language");
		if (lang != v.end() && !set_language(lang->second))
			WARN("language=%s desconhecido (use pt-br, en ou zh): vale pt-br", lang->second.c_str());

		bool missing = v.erase("equip-macro") > 0;   // removed in 2.6
		// 2.6 split the accessories from combat-swap-armor: keep the owner's choice
		auto armor = v.find("combat-swap-armor");
		if (armor != v.end() && !v.count("combat-swap-accessories")) {
			v["combat-swap-accessories"] = armor->second;
			missing = true;
		}
		// new options, or texts and sections changed in a new pwserver: rewrite
		// (the values are kept)
		size_t at = data.find(header());   // the order of the file counts too
		if (at == std::string::npos) { missing = true; at = 0; }
		int section = 0;
		for (const PropDef &d : PROP_DEFS) {
			if (d.key && !v.count(d.key)) { v[d.key] = d.def; missing = true; }
			std::string block = d.key ? option_comment(d) + d.key + "=" : d.def ? comment(T(d.comment)) : section_block(++section, d.comment);
			size_t found = data.find(block, at);
			if (found == std::string::npos) missing = true;
			else at = found;
		}
		if (!existed || missing) save();
		return existed;
	}

	void set(const std::string &k, const std::string &value)
	{
		std::lock_guard<std::recursive_mutex> l(mu);
		v[k] = value;
	}

	void save()
	{
		std::lock_guard<std::recursive_mutex> l(mu);
		std::ostringstream o;
		o << header();
		std::set<std::string> known;
		int section = 0;
		for (const PropDef &d : PROP_DEFS) {
			if (!d.key) {
				if (d.def) o << "\r\n" << comment(T(d.comment));
				else o << "\r\n\r\n" << section_block(++section, d.comment);
				continue;
			}
			o << "\r\n" << option_comment(d) << d.key << "=" << v[d.key] << "\r\n";
			known.insert(d.key);
		}
		bool other = false;
		for (auto &kv : v) {
			if (known.count(kv.first)) continue;
			if (!other) o << "\r\n\r\n" << comment(T("Opções que esta versão não usa"));
			other = true;
			o << kv.first << "=" << kv.second << "\r\n";
		}
		write_file(path, o.str());
	}

	std::string get(const std::string &k) const
	{
		std::lock_guard<std::recursive_mutex> l(mu);
		auto it = v.find(k);
		return it == v.end() ? std::string() : it->second;
	}
	int geti(const std::string &k) const { return atoi(get(k).c_str()); }
	bool getb(const std::string &k) const
	{
		std::string s = lower(get(k));
		return s == "true" || s == "1" || s == "yes" || s == "sim";
	}
};

inline Properties g_props;

// ===================================================================== conf (ini) patching

// Sets "key = value" inside [section], keeping the file's own layout/encoding.
// Adds the key (or the section) when missing.
inline void conf_set(std::string &text, const std::string &section, const std::string &key, const std::string &value)
{
	std::vector<std::string> lines = split(text, '\n');
	std::string cur;
	int sec_start = -1, sec_end = -1;
	for (size_t i = 0; i < lines.size(); ++i) {
		std::string l = trim(lines[i]);
		if (!l.empty() && l[0] == '[') {
			size_t e = l.find(']');
			std::string name = e == std::string::npos ? l.substr(1) : l.substr(1, e - 1);
			if (sec_start >= 0 && sec_end < 0) sec_end = (int)i;
			cur = name;
			if (name == section && sec_start < 0) sec_start = (int)i;
			continue;
		}
		if (cur != section || l.empty() || l[0] == ';' || l[0] == '#') continue;
		size_t eq = l.find('=');
		if (eq == std::string::npos) continue;
		if (trim(l.substr(0, eq)) != key) continue;
		// keep everything up to and including '=' plus the whitespace after it
		std::string &raw = lines[i];
		size_t req = raw.find('=');
		size_t vs = raw.find_first_not_of(" \t", req + 1);
		std::string cr = (!raw.empty() && raw.back() == '\r') ? "\r" : "";
		raw = raw.substr(0, vs == std::string::npos ? req + 1 : vs) + value + cr;
		text.clear();
		for (size_t j = 0; j < lines.size(); ++j) { text += lines[j]; if (j + 1 < lines.size()) text += '\n'; }
		return;
	}
	if (sec_start < 0) {
		if (!text.empty() && text.back() != '\n') text += "\n";
		text += "\n[" + section + "]\n" + key + "\t\t=\t" + value + "\n";
		return;
	}
	if (sec_end < 0) sec_end = (int)lines.size();
	// insert before trailing blank lines of the section
	int at = sec_end;
	while (at - 1 > sec_start && trim(lines[at - 1]).empty()) --at;
	lines.insert(lines.begin() + at, key + "\t\t=\t" + value);
	text.clear();
	for (size_t j = 0; j < lines.size(); ++j) { text += lines[j]; if (j + 1 < lines.size()) text += '\n'; }
}

inline std::string conf_get(const std::string &text, const std::string &section, const std::string &key)
{
	std::string cur;
	for (const std::string &raw : split(text, '\n')) {
		std::string l = trim(raw);
		if (!l.empty() && l[0] == '[') {
			size_t e = l.find(']');
			cur = e == std::string::npos ? l.substr(1) : l.substr(1, e - 1);
			continue;
		}
		if (cur != section || l.empty() || l[0] == ';' || l[0] == '#') continue;
		size_t eq = l.find('=');
		if (eq != std::string::npos && trim(l.substr(0, eq)) == key) return trim(l.substr(eq + 1));
	}
	return std::string();
}

inline std::vector<std::string> conf_sections(const std::string &text)
{
	std::vector<std::string> out;
	for (const std::string &raw : split(text, '\n')) {
		std::string l = trim(raw);
		if (l.empty() || l[0] != '[') continue;
		size_t e = l.find(']');
		out.push_back(e == std::string::npos ? l.substr(1) : l.substr(1, e - 1));
	}
	return out;
}

// Linux configs let clients "connect" to 0.0.0.0 (= this machine); Winsock
// refuses that, so every *Client section aimed at 0.0.0.0 gets 127.0.0.1
inline void conf_fix_client_addresses(std::string &c)
{
	for (const std::string &s : conf_sections(c))
		if (s.find("Client") != std::string::npos && conf_get(c, s, "address") == "0.0.0.0")
			conf_set(c, s, "address", "127.0.0.1");
}

inline bool is_number(const std::string &s)
{
	return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos;
}
