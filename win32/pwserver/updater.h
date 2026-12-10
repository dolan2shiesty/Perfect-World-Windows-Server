// client updates for the game's own patcher (patcher\patcher.exe): the pwserver keeps
// the published files and serves them over HTTP in the format the patcher reads.
//
// Folder atualizador\ (next to pwserver.exe):
//   chave-privada.pem  signs the update lists (created on the first start); chave-publica.pem its public part
//   client\            written on each start: patcher\server\updateserver.txt and chave-publica.pem, to copy over the game
//   novos\             files to publish, laid out like the client's element\ folder
//                      (novos\ElementClient2.exe, novos\surfaces\minimaps\x.dds...: a first
//                      folder named after a .pck puts the file inside that package)
//   publicados\<N>\    what each publish took from novos\ (history)
//   versoes.txt        "<version> <path> <md5>" for every published file
//   site\              what the HTTP server gives the patcher (regenerated on each publish)
//
// server.properties: update-server, update-port, update-address, update-pid, update-base-version.
#pragma once
#include <string>

void updater_start();                          // after the services: the HTTP server
void updater_stop();                           // at shutdown
void updater_command(const std::string &arg);  // console "atualizacao [publicar]"
