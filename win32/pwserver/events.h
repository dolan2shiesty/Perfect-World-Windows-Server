// server-wide rate events (exp, drop) and the time helpers they use
#pragma once
#include "common.h"

// Server-wide rate events (exp, drop): a multiplier, optionally until a time,
// kept in server.properties (or given by event-schedule, schedule.h) and pushed to gdeliveryd, which tells every gs.
struct RateEvent
{
	const char *cmd;            // console command
	const char *what;           // shown to the admin
	const char *prop_rate, *prop_until;
	uint8_t attr;               // Privilege::PRV_*
	bool switch_only;           // the server only knows on (2x) / off for it
	std::mutex m;
	int gen = 0;                // gdeliveryd connection the rate was applied to
	int applied = 10;           // factor x10 in effect there (10 = normal)
	time_t skip_until = 0;      // "exp off" during a scheduled event: ignore it until it ends
	int told = 10;              // scheduled factor the players were told about
	std::string started, until, ended;   // what to tell them (events_loop)
};

extern RateEvent g_exp_event, g_drop_event;
std::string format_when(time_t when);
void events_loop();
void event_command(RateEvent &e, const std::vector<std::string> &a);
