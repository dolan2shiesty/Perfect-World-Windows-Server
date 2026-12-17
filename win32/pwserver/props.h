// server.properties and the INI (gamesys.conf) patching helpers
#pragma once
#include "common.h"

// key == nullptr: a section title (comment) for server.properties
struct PropDef { const char *key, *def, *comment; };

inline const PropDef PROP_DEFS[] = {
	{ nullptr, nullptr, "SERVIDOR - rede e identificacao" },
	{ "language",          "pt-br",          "Idioma do pwserver (console, avisos aos jogadores, logs e este arquivo): pt-br, en ou zh. Vale ao reiniciar o pwserver" },
	{ "server-name",       "Perfect World",  "Nome mostrado no console" },
	{ "zone-id",           "1",              "ID da zona (numero do servidor) - preferencialmente deixe 1" },
	{ "aid",               "1",              "ID da area (grupo de servidores) - preferencialmente deixe 1" },
	{ "link-port",         "29000",          "Porta TCP onde os jogadores conectam (glinkd). Libere no firewall/roteador" },
	{ "link-bind-address", "0.0.0.0",        "Endereco em que o glinkd escuta (0.0.0.0 = todas as placas de rede)" },
	{ "max-players",       "3000",           "Limite de jogadores conectados no glinkd" },
	{ "max-conn-per-ip",   "10",             "Conexoes simultaneas permitidas por IP no glinkd; as demais sao recusadas (0 = sem limite; 127.0.0.1 nao conta)" },
	{ "auth-port",         "29200",          "Porta interna do auth embutido (gdeliveryd conecta aqui)" },
	{ nullptr, nullptr, "PROCESSOS E MAPAS" },
	{ "auto-restart",      "true",           "Reiniciar automaticamente um servico que cair" },
	{ "restart-schedule",  "",               "Reinicio diario do servidor inteiro, avisando os jogadores: HH:MM, ou varios separados por virgula (ex: 05:00 ou 05:00,17:00). Vazio = desligado" },
	{ "restart-warning",   "10m",            "Com quanto tempo de antecedencia o reinicio diario comeca a avisar os jogadores (ex: 10m, 30m)" },
	{ "start-gs",          "auto",           "auto = inicia o gs se houver dados do mundo; true / false" },
	{ "gs-instances",      "gs01,is61",      "Instancias de mapa do gs (separadas por virgula); is61 = mapa inicial dos personagens novos" },
	{ "gamed-dir",         "gamed",          "Pasta com os dados do servidor de jogo (config/, world/, gs.conf ...)" },
	{ "fallback-pos",      "510 650",        "Jogador cujo mapa esta desligado entra no mundo (gs01) nesta coordenada: X Y como no mapa do jogo, e a altura opcional (sem altura = no chao). Vazio = desligado. Vale ao reiniciar gs e gdeliveryd" },
	{ nullptr, nullptr, "CONTAS E BACKUP" },
	{ "accounts-db",       "accounts.db",    "Banco de contas (SQLite), relativo a pasta do pwserver ou caminho completo" },
	{ "gm-on-create",      "false",          "Contas novas ja nascem GM" },
	{ "backup-interval",   "6h",             "Backup automatico das contas e dos personagens em backups\\auto_...: 30m, 6h, 1d... (minimo 5m); 0 = desligado" },
	{ "backup-keep",       "10",             "Quantos backups automaticos guardar; os mais antigos sao apagados (0 = guardar todos)" },
	{ nullptr, nullptr, "ATUALIZADOR DO CLIENT - o patcher do jogo baixa daqui as atualizacoes (comando atualizacao)" },
	{ "update-server",       "false",        "Servir as atualizacoes do client para o patcher (pasta atualizador). A chave e a pasta atualizador\\client sao criadas ao iniciar" },
	{ "update-port",         "29080",        "Porta HTTP do servidor de atualizacao (o updateserver.txt do patcher aponta para ela)" },
	{ "update-address",      "",             "Endereco que os jogadores usam para chegar a este PC (vai no updateserver.txt de atualizador\\client). Vazio = o IP deste PC na rede local" },
	{ "update-pid",          "101",          "Identificacao do client: o pid= do patcher\\server\\pid.ini dele (o patcher so atualiza se for igual)" },
	{ "update-base-version", "2",            "Versao do client distribuido: o primeiro numero do config\\element\\version.sw dele (\"2 0\" = 2). Cada publicacao soma 1" },
	{ nullptr, nullptr, "EVENTOS - EXP e drop (use os comandos exp e drop)" },
	{ "exp-rate",          "1",              "Multiplicador de EXP do servidor (1 a 10, em passos de 0.5) - use o comando exp" },
	{ "exp-rate-until",    "0",              "Fim do evento de EXP (AAAA-MM-DD HH:MM); 0 = sem fim. Depois volta para 1" },
	{ "drop-rate",         "1",              "Drop de itens: 1 = normal, 2 = em dobro - use o comando drop" },
	{ "drop-rate-until",   "0",              "Fim do evento de drop (AAAA-MM-DD HH:MM); 0 = sem fim. Depois volta para 1" },
	{ "event-schedule",    "",               "Eventos que ligam e desligam sozinhos toda semana, separados por ponto e virgula: dias, horario e exp e/ou drop (ex: sab 20:00-23:00 exp 2 drop; seg-sex 12:00-13:00 exp 1.5). Vazio = nenhum - use o comando eventos" },
	{ "event-announce",    "true",           "Avisar os jogadores quando um evento agendado comeca e termina" },
	{ nullptr, nullptr, "AVISOS AUTOMATICOS - os textos ficam em avisos.txt (use o comando avisos)" },
	{ "notice-interval",   "0",              "De quanto em quanto tempo enviar aos jogadores o proximo aviso de avisos.txt (ex: 30m, 1h; minimo 1m); 0 = desligado" },
	{ nullptr, nullptr, "REGRAS DE JOGO" },
	{ "combat-swap-weapon", "true",           "Trocar a arma em modo de combate. false = so fora de combate. Vale ao reiniciar os mapas" },
	{ "combat-swap-armor",  "true",           "Trocar a armadura (elmo, capa, peito, calca, bota e bracadeira) em modo de combate. false = so fora de combate. Vale ao reiniciar os mapas" },
	{ "combat-swap-accessories", "true",      "Trocar os acessorios (colar, cinto e aneis) em modo de combate. false = so fora de combate. Vale ao reiniciar os mapas" },
	{ "pk-mandatory",       "true",           "PK obrigatorio: true = todos a partir do pk-min-level ficam sempre com o PK ligado; false = cada jogador liga e desliga o proprio PK. Vale ao reiniciar o servidor" },
	{ "pk-min-level",       "30",             "Nivel minimo para o PK (1 a 150): abaixo dele o jogador nao ataca nem e atacado por jogadores. Vale ao reiniciar os mapas" },
	{ "max-level",          "",               "Nivel maximo dos personagens (1 a 150). Vazio = o do gamed\\ptemplate.conf (logic_level_limit, normalmente 105). Vale ao reiniciar os mapas" },
	{ "skill-learn-anywhere", "true",         "Comprar habilidades pela janela de habilidades (R) de qualquer lugar do mapa. false = so falando com o mestre da classe, como na versao 1.2.6. Vale ao reiniciar os mapas" },
	{ nullptr, nullptr, "CRIACAO DE PERSONAGEM - racas" },
	{ "race-human",        "true",           "Criacao de personagem da raca Humanos (Guerreiro e Mago). false = bloqueada (quem ja existe continua jogando). Vale ao reiniciar o servidor" },
	{ "race-untamed",      "true",           "Criacao de personagem da raca Barbaros (Barbaro e Feiticeira). false = bloqueada (quem ja existe continua jogando). Vale ao reiniciar o servidor" },
	{ "race-winged-elf",   "true",           "Criacao de personagem da raca Alados (Arqueiro e Sacerdote). false = bloqueada (quem ja existe continua jogando). Vale ao reiniciar o servidor" },
	{ "race-tideborn",     "true",           "Criacao de personagem da raca Abissais (Mercenario e Espiritualista). false = bloqueada (quem ja existe continua jogando). Vale ao reiniciar o servidor" },
	{ "race-earthguard",   "true",           "Criacao de personagem da raca Guardioes (Arcano e Mistica). false = bloqueada (quem ja existe continua jogando). Vale ao reiniciar o servidor" },
	{ "race-nightshade",   "true",           "Criacao de personagem da raca Sombrios (Retalhador e Tormentador). false = bloqueada (quem ja existe continua jogando). Vale ao reiniciar o servidor" },
	{ nullptr, nullptr, "REGIOES DE PAN GU" },
	{ "region-nightshade", "true",           "Regiao dos Sombrios em Pan Gu (Cidade da Nevoa Sombria, Templo Obscuro...). false = ninguem entra andando ou por teleporte (GMs podem). Vale ao reiniciar os mapas" },
	{ "region-tideborn",   "true",           "Regiao dos Abissais em Pan Gu (Cidade das Tormentas, Acampamento Mare Negra, Ilha do Pesadelo...). false = ninguem entra andando ou por teleporte (GMs podem). Vale ao reiniciar os mapas" },
	{ "region-earthguard", "true",           "Regiao dos Guardioes em Pan Gu (Cidade de Tellus, do Altar da Lua ao Santuario Esquecido). false = ninguem entra andando ou por teleporte (GMs podem). Vale ao reiniciar os mapas" },
	{ nullptr, nullptr, "CLIENT - botoes do inventario e da janela de pets" },
	{ "remote-bank",       "true",           "Botao do inventario/pets: armazem (bau). false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ "remote-mail",       "true",           "Botao do inventario/pets: correio (envelope). false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ "remote-add-socket", "true",           "Botao do inventario/pets: abrir slots (+). false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ "remote-refine",     "true",           "Botao do inventario/pets: refino (setas). false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ "remote-remove-stone", "true",           "Botao do inventario/pets: remover pedras. false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ "remote-add-stone",  "true",           "Botao do inventario/pets: colocar pedras. false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ "remote-repair",     "true",           "Botao do inventario/pets: conserto a distancia (bigorna). false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ "remote-pet-hatch",  "true",           "Botao do inventario/pets: incubar pet (janela de pets). false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ "remote-pet-restore", "true",           "Botao do inventario/pets: desincubar pet (janela de pets). false = a janela nao abre. Vale ao reiniciar os mapas" },
	{ nullptr, nullptr, "SISTEMAS DO PERSONAGEM" },
	{ "astrolabe",         "true",           "Astrolabio. false = a janela nao abre, nao da para equipar nem evoluir, e o bonus de quem ja tem fica suspenso (nada e apagado: volta ao religar). Vale ao reiniciar os mapas" },
	{ "meridian",          "true",           "Meridianos. false = a janela nao abre, nao da para evoluir, e o bonus de quem ja tem fica suspenso (volta ao religar). Vale ao reiniciar os mapas" },
	{ "cards",             "true",           "Cartas (generais). false = a janela nao abre, nao da para equipar nem evoluir, e o bonus de quem ja tem fica suspenso (volta ao religar). Vale ao reiniciar os mapas" },
	{ "auto-pot",          "true",           "Uso automatico de pocoes (auto pot) do client. false = desligado. Quem obedece e o client: um client de outra origem pode ignorar. Vale ao reiniciar os mapas" },
	{ "auto-pot-items",    "36764,36765,36766,36767", "Itens que ativam o auto pot: basta ter um deles no inventario (IDs separados por virgula, ate 16). Vazio = livre para todos. Vale ao reiniciar os mapas" },
	{ nullptr, nullptr, "LOGS - pasta logs: latest.log (principal), mapas\\<mapa>, servicos\\<servico>, jogadores, gm, chat" },
	{ "log-player-actions", "true",          "Registrar em logs\\jogadores o que os jogadores fazem (entrar/sair, coletar, itens, lojas, fabricar, nivel, morte, armazens, correio, missoes, comercio, leilao, loja de cash). Vale ao reiniciar os mapas" },
	{ "log-chat",          "false",          "Registrar em logs\\chat as conversas dos jogadores (todos os canais, sussurros e cla). Desligado por padrao: sao mensagens privadas dos jogadores" },
	{ "log-keep-days",     "0",              "Apagar os arquivos de log com mais de N dias (latest.log nunca). 0 = guardar todos" },
	{ nullptr, nullptr, "DIAGNOSTICO (debug) - deixe desligado no dia a dia" },
	{ "debug",             "false",          "Mostrar no console as mensagens de depuracao do auth e as mensagens comuns dos servicos" },
	{ "log-load-warnings", "false",          "Diagnostico: cada mapa lista no log os dados com erro ao iniciar (NPC, mina, monstro ou receita que nao existe...). Ligue para conferir e desligue depois. Vale ao reiniciar os mapas" },
	{ "log-performance",   "false",          "Diagnostico: cada mapa escreve a cada 40 s um relatorio de desempenho (CPU das threads, fila de tarefas, timers, memoria), cerca de 250 linhas por mapa. Ligue so para investigar e desligue depois. Vale ao reiniciar os mapas" },
};

class Properties
{
	std::map<std::string, std::string> v;
	mutable std::recursive_mutex mu;   // the console and the exp event thread both use it
public:
	std::string path;

	static std::string section_line(const char *title) { return std::string("# ") + title + "\r\n"; }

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
		for (const PropDef &d : PROP_DEFS) {
			if (!d.key) {   // a new or renamed section: rewrite
				if (data.find(section_line(T(d.comment))) == std::string::npos) missing = true;
				continue;
			}
			if (!v.count(d.key)) { v[d.key] = d.def; missing = true; }
			// a description changed in a new pwserver: rewrite (values are kept)
			if (data.find(std::string("# ") + T(d.comment) + "\r\n") == std::string::npos) missing = true;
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
		o << T("# Configuracao do servidor - edite e reinicie o pwserver\r\n");
		o << T("# Gerado em ") << now_str("%Y-%m-%d %H:%M:%S") << "\r\n";
		std::set<std::string> known;
		for (const PropDef &d : PROP_DEFS) {
			if (!d.key) {
				o << "\r\n\r\n# ============================================================\r\n"
				  << section_line(T(d.comment))
				  << "# ============================================================\r\n";
				continue;
			}
			o << "\r\n# " << T(d.comment) << "\r\n" << d.key << "=" << v[d.key] << "\r\n";
			known.insert(d.key);
		}
		for (auto &kv : v)
			if (!known.count(kv.first)) o << kv.first << "=" << kv.second << "\r\n";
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
