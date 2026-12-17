#ifndef __PW_ACTIONLANG_H__
#define __PW_ACTIONLANG_H__

// pwserver: the player action texts (actionlog.h, task/TaskProcess.cpp) in the
// language of server.properties (PW_LANG = pt-br, en or zh). The key is the
// Portuguese text of the sources; a text without a line stays in Portuguese.
// Keep the %s, %d... in the same order. This file is UTF-8.

#include <stdlib.h>
#include <string.h>

inline const char *actlog_tr(const char *pt)
{
	static const char *const rows[][3] = {
		{ "entrou no jogo em %s", "entered the game at %s", "进入游戏，位置 %s" },
		{ "saiu do jogo em %s", "left the game at %s", "离开游戏，位置 %s" },
		{ "coletou %s em %s e recebeu %s", "gathered %s at %s and received %s", "采集了 %s（%s），获得 %s" },
		{ "comprou na loja%s: %s por %s", "bought in the shop%s: %s for %s", "在商店购买%s：%s，价格 %s" },
		{ "vendeu na loja%s: %s por %s", "sold in the shop%s: %s for %s", "在商店出售%s：%s，价格 %s" },
		{ " do", " of", " -" },
		{ " no", " at", " -" },
		{ "comprou na sua loja pessoal %s de %s, %s cada", "bought in their personal shop %s from %s, %s each", "在自己的摊位收购 %s，卖家 %s，单价 %s" },
		{ "vendeu na sua loja pessoal %s para %s, %s cada", "sold in their personal shop %s to %s, %s each", "在自己的摊位出售 %s，买家 %s，单价 %s" },
		{ "fabricou %s (receita %d)%s", "crafted %s (recipe %d)%s", "制造了 %s（配方 %d）%s" },
		{ "guardou %s no %s", "stored %s in the %s", "存入 %s 到%s" },
		{ "guardou no %s %s", "stored in the %s %s", "存入%s %s" },
		{ "retirou %s do %s", "took %s from the %s", "取出 %s，来自%s" },
		{ "retirou do %s %s", "took from the %s %s", "从%s取出 %s" },
		{ "largou no chão %s em %s", "dropped on the ground %s at %s", "丢弃 %s，位置 %s" },
		{ "largou no chão o equipamento %s em %s", "dropped on the ground the equipment %s at %s", "丢弃装备 %s，位置 %s" },
		{ "pegou do chão %s em %s", "picked up %s at %s", "拾取 %s，位置 %s" },
		{ "pegou do chão %s em %s (largado por %s)", "picked up %s at %s (dropped by %s)", "拾取 %s，位置 %s（由 %s 丢弃）" },
		{ "morreu em %s", "died at %s", "死亡，位置 %s" },
		{ "morreu em %s, morto %s", "died at %s, killed %s", "死亡，位置 %s，%s" },
		{ "subiu para o nível %d", "reached level %d", "升到 %d 级" },
		{ "armazém", "warehouse", "仓库" },
		{ "armazém de materiais", "material warehouse", "材料仓库" },
		{ "armazém de trajes", "fashion warehouse", "时装仓库" },
		{ "armazém de cartas", "card warehouse", "卡牌仓库" },
		{ "baú da conta", "account chest", "账号仓库" },
		{ " moeda", " coin", " 金币" },
		{ " moedas", " coins", " 金币" },
		{ "monstro ", "monster ", "怪物 " },
		// quests
		{ "@@act {p:%d} recebeu %lux {i:%lu} da missão %s\n", "@@act {p:%d} received %lux {i:%lu} from the quest %s\n", "@@act {p:%d} 获得 %lux {i:%lu}，来自任务 %s\n" },
		{ "%lu de experiência", "%lu experience", "%lu 经验" },
		{ "%lu de SP", "%lu SP", "%lu 元神" },
		{ "%ld de reputação", "%ld reputation", "%ld 声望" },
		{ "concluiu a missão", "completed the quest", "完成任务" },
		{ "falhou na missão", "failed the quest", "任务失败" },
		{ " e recebeu ", " and received ", "，获得 " },
		{ "missão", "quest", "任务" },
		{ "por ", "by ", "凶手 " },
		{ "pelo ", "by ", "凶手 " },
		// unstuck / tp commands (serverstat.cpp)
		{ "cidade mais proxima", "the nearest town", "最近的城镇" },
		{ "unstuck: roleid %d - sem cidade proxima e sem fallback-pos\n", "unstuck: roleid %d - no town nearby and no fallback-pos\n", "unstuck：roleid %d - 附近没有城镇且未设置 fallback-pos\n" },
		{ "unstuck: roleid %d enviado para %s (mundo %d, %.0f %.0f %.0f)\n", "unstuck: roleid %d sent to %s (world %d, %.0f %.0f %.0f)\n", "unstuck：roleid %d 已送往 %s（世界 %d，%.0f %.0f %.0f）\n" },
		{ "unstuck: roleid %d nao pode ser movido agora (morto, em combate ou ocupado?)\n", "unstuck: roleid %d cannot be moved now (dead, in combat or busy?)\n", "unstuck：roleid %d 现在无法移动（死亡、战斗中或忙碌？）\n" },
		{ "tp: roleid %d - posicao fora do mapa %d\n", "tp: roleid %d - position outside map %d\n", "tp：roleid %d - 位置超出地图 %d\n" },
		{ "tp: roleid %d nao e GM - o mapa %d so abre com batalha ativa\n", "tp: roleid %d is not a GM - map %d only opens during a battle\n", "tp：roleid %d 不是 GM - 地图 %d 仅在战场开启时可进入\n" },
		{ "tp: roleid %d enviado para o mundo %d (%d %d %d)\n", "tp: roleid %d sent to world %d (%d %d %d)\n", "tp：roleid %d 已送往世界 %d（%d %d %d）\n" },
		{ "tp: roleid %d nao pode ser movido (morto, em combate, ocupado, posicao fora do mapa ou, no Ceu/Inferno, cultivo abaixo de 20)\n", "tp: roleid %d cannot be moved (dead, in combat, busy, position outside the map or, in Heaven/Hell, cultivation below 20)\n", "tp：roleid %d 无法移动（死亡、战斗中、忙碌、位置超出地图，或仙界/魔界需修真 20 以上）\n" },
	};
	static int lang = -1;
	if (lang < 0) {
		const char *e = getenv("PW_LANG");
		lang = e && !strncmp(e, "en", 2) ? 1 : e && !strncmp(e, "zh", 2) ? 2 : 0;
	}
	if (!lang) return pt;
	for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
		if (!strcmp(rows[i][0], pt)) return rows[i][lang];
	return pt;
}

#endif
