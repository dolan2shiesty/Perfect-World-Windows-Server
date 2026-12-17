// things pwserver does by the clock: the weekly rate events (event-schedule) and
// the repeated notices (avisos.txt, notice-interval)
#pragma once
#include "common.h"

// the multiplier x10 (10 = none) of the scheduled event in effect at 'now', and when it ends
int scheduled_rate(bool drop, time_t now, time_t &until);
void schedule_start();                                          // startup: checks the options, creates avisos.txt
void notices_loop();
void schedule_command(const std::vector<std::string> &a);       // eventos [add ... | remove <n>]
void notices_command(const std::vector<std::string> &a);        // avisos [<intervalo> | off | agora]
