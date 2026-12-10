// login bans: an account, a computer (hwid) or an IP (table bans in accounts.db)
#pragma once
#include "common.h"

// ban / ban-hwid / ban-ip <conta> [tempo] [motivo], unban <conta|numero>, bans
void ban_command(const std::vector<std::string> &a, const std::string &line);
