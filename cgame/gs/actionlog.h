#ifndef __PW_ACTIONLOG_H__
#define __PW_ACTIONLOG_H__

// pwserver: readable player actions ("Fulano (1024) coletou Minério de Ferro em
// 386, 560 e recebeu 2x Ferro"). Each action is one line on stdout, starting
// with "@@act "; pwserver writes them to logs\jogadores\<day>.log with the map.
// server.properties log-player-actions=false (PW_LOG_ACTIONS=0) turns them off.
// This file is UTF-8: the lines are written as UTF-8.

#include <stdio.h>
#include <stdarg.h>
#include <string>
#include <string.h>
#include "player_imp.h"
#include "worldmanager.h"
#include "config.h"
#include "actionlang.h"

namespace actlog
{

inline bool enabled()
{
	static const int on = log_env("PW_LOG_ACTIONS");   // unset: on
	return on != 0;
}

// UTF-16 (as the data files and player names keep it) -> UTF-8
inline std::string utf8(const unsigned short *s, size_t n)
{
	std::string out;
	for (size_t i = 0; i < n && s[i]; ++i) {
		unsigned int c = s[i];
		if (c >= 0xD800 && c <= 0xDBFF && i + 1 < n && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) {
			c = 0x10000 + ((c - 0xD800) << 10) + (s[i + 1] - 0xDC00);
			++i;
		}
		if (c < 0x80) out += (char)c;
		else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 0x3F)); }
		else if (c < 0x10000) { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
		else { out += (char)(0xF0 | (c >> 18)); out += (char)(0x80 | ((c >> 12) & 0x3F)); out += (char)(0x80 | ((c >> 6) & 0x3F)); out += (char)(0x80 | (c & 0x3F)); }
	}
	while (!out.empty() && (out[out.size() - 1] == ' ' || out[out.size() - 1] == '\t')) out.erase(out.size() - 1);
	return out;
}

// "Ferro [1234]" for an item, a mine or a monster/NPC template id
inline std::string name(int id)
{
	char idb[24];
	snprintf(idb, sizeof(idb), "[%d]", id);
	if (id <= 0) return idb;
	itemdataman &dm = world_manager::GetDataMan();
	std::string n;
	int len = 0;
	unsigned char *p = dm.get_item_name((unsigned)id, len);
	if (p && len > 0) n = utf8((const unsigned short *)p, (size_t)len);
	else {
		DATA_TYPE dt = DT_INVALID;
		const void *d = dm.get_data_ptr((unsigned)id, ID_SPACE_ESSENCE, dt);
		if (d && dt == DT_MINE_ESSENCE) n = utf8((const unsigned short *)((const MINE_ESSENCE *)d)->name, 32);
		else if (d && dt == DT_MONSTER_ESSENCE) n = utf8((const unsigned short *)((const MONSTER_ESSENCE *)d)->name, 32);
		else if (d && dt == DT_NPC_ESSENCE) n = utf8((const unsigned short *)((const NPC_ESSENCE *)d)->name, 32);
	}
	return n.empty() ? std::string("item ") + idb : n + " " + idb;
}

// "2x Ferro [1234]"
inline std::string items(int count, int id)
{
	char b[24];
	snprintf(b, sizeof(b), "%dx ", count);
	return b + name(id);
}

// "1.234.567 moedas"
inline std::string money(long long m)
{
	char b[32];
	snprintf(b, sizeof(b), "%lld", m < 0 ? -m : m);
	std::string s(b), out;
	for (size_t i = 0; i < s.size(); ++i) {
		if (i && (s.size() - i) % 3 == 0) out += '.';
		out += s[i];
	}
	return (m < 0 ? "-" : "") + out + actlog_tr(m == 1 ? " moeda" : " moedas");
}

// "Fulano (1024)"
inline std::string who(gplayer_imp *imp)
{
	size_t len = 0;
	const void *p = imp->GetPlayerName(len);
	std::string n = p ? utf8((const unsigned short *)p, len / 2) : std::string();
	char b[24];
	snprintf(b, sizeof(b), " (%d)", imp->_parent->ID.id);
	return (n.empty() ? std::string("?") : n) + b;
}

// "386, 560" as the client shows the position
inline std::string where(const A3DVECTOR &pos)
{
	char b[48];
	snprintf(b, sizeof(b), "%d, %d", (int)(pos.x / 10 + 400), (int)(pos.z / 10 + 550));
	return b;
}

// another character, by role id: pwserver writes "Nome (id)" when it knows
// the name (anyone who entered the game since it started), else "personagem id"
inline std::string role(int id)
{
	char b[24];
	snprintf(b, sizeof(b), "{p:%d}", id);
	return b;
}

// "NPC Ferreiro [1234]" / "monstro Lobo [5678]" for an NPC or monster seen
// by this world; "" when it is gone or is not one
inline std::string npc(world *plane, const XID &id)
{
	if (!plane || id.type != GM_TYPE_NPC) return std::string();
	int tid = plane->pw_npc_tid(id);
	if (tid <= 0) return std::string();
	DATA_TYPE dt = DT_INVALID;
	world_manager::GetDataMan().get_data_ptr((unsigned)tid, ID_SPACE_ESSENCE, dt);
	return std::string(dt == DT_MONSTER_ESSENCE ? actlog_tr("monstro ") : "NPC ") + name(tid);
}

// the NPC the player is talking to (shops, crafting): with_npc(imp, " do") ->
// " do NPC Ferreiro [1234]", "" when unknown
inline std::string with_npc(gplayer_imp *imp, const char *prep)
{
	std::string n = npc(imp->_plane, imp->GetProviderID());
	return n.empty() ? std::string() : actlog_tr(prep) + (" " + n);
}

// storage of PlayerInvItemToTrash and friends
inline const char *box(int where)
{
	switch (where) {
	case gplayer_imp::IL_TRASH_BOX:      return actlog_tr("armaz\xc3\xa9m");
	case gplayer_imp::IL_TRASH_BOX2:     return actlog_tr("armaz\xc3\xa9m de materiais");
	case gplayer_imp::IL_TRASH_BOX3:     return actlog_tr("armaz\xc3\xa9m de trajes");
	case gplayer_imp::IL_USER_TRASH_BOX: return actlog_tr("ba\xc3\xba da conta");
	case gplayer_imp::IL_TRASH_BOX4:     return actlog_tr("armaz\xc3\xa9m de cartas");
	default:                             return actlog_tr("armaz\xc3\xa9m");
	}
}

// one action: "<who> <text>"
inline void player(gplayer_imp *imp, const char *fmt, ...)
#ifdef __GNUC__
	__attribute__((format(printf, 2, 3)))
#endif
	;

inline void player(gplayer_imp *imp, const char *fmt, ...)
{
	if (!enabled() || !imp) return;
	char text[1024];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(text, sizeof(text), actlog_tr(fmt), ap);
	va_end(ap);
	std::string line = "@@act " + who(imp) + " " + text + "\n";
	fwrite(line.data(), 1, line.size(), stdout);
	fflush(stdout);
}

} // namespace actlog

// declared in world.h; only the files that include this one use it
inline int world::pw_npc_tid(const XID &id)
{
	if (id.type != GM_TYPE_NPC) return 0;
	MSG m;
	memset(&m, 0, sizeof(m));
	m.target = id;
	gobject *o = locate_object_from_msg(m);
	return o ? ((gnpc *)o)->tid : 0;
}

#endif
