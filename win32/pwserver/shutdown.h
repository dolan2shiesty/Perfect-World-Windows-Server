// messages to the players and the restart / shutdown with a countdown (manual or daily)
#pragma once
#include "common.h"

// a notice to every player online: the scrolling banner at the top of the screen
// and an orange line in the chat. False when gdeliveryd did not take it
bool announce(const std::string &text);

void anunciar_command(const std::string &line);                         // anunciar <texto>
void countdown_command(bool exit, const std::vector<std::string> &a);   // reiniciar / exit [tempo] [motivo]
void cancel_command();                                                  // cancelar
void schedule_loop();                                                   // restart-schedule
