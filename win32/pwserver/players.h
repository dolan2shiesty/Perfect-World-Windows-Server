// console commands that act on players: give, gold, unstuck
#pragma once
#include <cstdint>
#include <string>

void give_item(const std::string &role_arg, const std::string &item_arg, const std::string &qty_arg);
void give_all(const std::string &item_arg, const std::string &qty_arg);   // everyone in game
void give_gold(const std::string &who, const std::string &amount_arg);
void unstuck_command(const std::string &arg);
void tp_command(const std::string &who, const std::string &map);

// shared with the modelos command (templates.cpp)
struct ItemBody { std::string data; int proctype = 0, mask = 0, expire = 0; };
bool run_capture(const std::string &cmd, std::string &out);
bool item_body(uint32_t itemid, ItemBody &out);
int item_pile(uint32_t id, int &pile, std::string &err);
