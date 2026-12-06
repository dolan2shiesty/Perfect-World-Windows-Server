// backups of the accounts database and of the gamedbd / uniquenamed databases
#pragma once
#include <string>

// Writes the folder backups\<auto_|manual_><date> with accounts.db, gamedbd,
// uniquenamed and RESTAURAR.txt. Safe with the server running. Returns false on any error.
bool run_backup(bool automatic);

// backup-interval / backup-keep (server.properties): automatic backups while
// gamedbd is running
void backup_loop();
