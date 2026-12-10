// readable lines for logs\jogadores, logs\gm and logs\chat, made from the
// marked output of the services:
//   gs        "@@act <text>"        player actions (cgame/gs/actionlog.h)
//   gs        "@@gm <text>"         GM actions, GBK (cnet/logclient/glog.cpp)
//   any       "@@fl formatlog:..."  formatted records (share/common/log.h)
//   gamedbd   "@@mail ..."          mail sent / taken
//   glinkd,   "chat : ..."          chat (only with log-chat=true)
//   gfactiond
#pragma once
#include <string>

// "Fulano (1024) ..." -> remember 1024 = Fulano
void act_learn_role(const std::string &text);
// "Fulano (1024)", or "personagem 1024" for someone not seen since pwserver started
std::string act_role(int id);
// "{p:1024}" -> act_role, "{i:816}" -> "Carvão [816]", "{m:1234}" -> "1.234 moedas"
std::string act_resolve(std::string text);

// "^FFd900Nome" -> "Nome"
std::string act_strip_colors(std::string text);

// gamedbd "@@mail <send|get|sys> <from> <to> <money> <item> <count>"
std::string act_mail(const std::string &line);

// "formatlog:<title>:k=v:..." -> folder ("jogadores" or "gm") and text.
// false: a record that is not kept (logins, tasks, internal bookkeeping)
bool act_formatlog(const std::string &rec, std::string &folder, std::string &text);

// gs GM line (after "GM:", any encoding) -> Portuguese; "" = not kept
std::string act_gm(const std::string &text);

// glinkd / gfactiond chat line ("chat : Chat: src=... msg=<base64>") -> text;
// false: not a chat line
bool act_chat(const std::string &line, std::string &text);
