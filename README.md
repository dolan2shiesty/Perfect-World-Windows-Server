# Eternal PW Server — Windows

Código-fonte do servidor Perfect World 1.5.x (Eternal), portado para rodar
nativamente no Windows (32 bits, MinGW). Um gerenciador próprio, o
`pwserver.exe`, sobe todos os serviços numa única janela de console, no
estilo de um servidor de Minecraft: um `server.properties` e comandos no
console.

**Começando do zero?** Siga o [tutorial passo a passo](docs/TUTORIAL.md):
compilar, montar a pasta do servidor, configurar o client e jogar.

O guia para quem opera o servidor (comandos, configurações, arquivos)
está em [win32/LEIA-ME.txt](win32/LEIA-ME.txt), que também vai junto na
pasta pronta (`dist`).

## Compilar no Windows

1. Instale o [MSYS2](https://www.msys2.org) (pasta padrão `C:\msys64`).
2. Rode `win32\setup-msys2.bat` uma vez: ele instala o GCC, o CMake, o
   Ninja e as bibliotecas (OpenSSL, PCRE2, libiconv, libxml2, SQLite,
   Python) do ambiente MINGW32.
3. Rode `build.bat`.

O resultado fica em `build-win32\`:

| Pasta | Conteúdo |
|---|---|
| `build-win32\bin\` | os executáveis compilados |
| `build-win32\dist\` | o servidor pronto para copiar: `pwserver.exe`, `bin\`, `templates\`, `LEIA-ME.txt` |

Para recompilar só uma parte, use o Ninja direto no shell MINGW32, por
exemplo `ninja -C build-win32 -j 6 gs glinkd dist`. Limite os jobs (`-j`):
compilar tudo em paralelo usa muita memória.

A pasta `gamed` (dados do mundo) não faz parte do código: veja
"Dados do mundo" no LEIA-ME.

## Estrutura

| Pasta | O que tem |
|---|---|
| `cnet/` | serviços de rede: `gdeliveryd`, `glinkd`, `gamedbd`, `gfactiond`, `uniquenamed`, `logservice`, e a parte de rede do gs (`gamed/`) |
| `cgame/` | o servidor de mapas `gs` (`cgame/gs/`) e suas bibliotecas |
| `share/`, `iolib/`, `PWSL/` | bibliotecas comuns (rede GNET, threads, configuração) |
| `cskill/` | habilidades |
| `win32/compat/` | camada POSIX → Windows (sockets, `poll`, `fork`, sinais, temporizadores...) usada por todos os serviços |
| `win32/include/` | cabeçalhos POSIX substitutos para o MinGW |
| `win32/pwserver/` | o gerenciador `pwserver.exe` |
| `win32/templates/` | configurações dos serviços copiadas para `dist\templates` |
| `win32/tools/` | ferramentas do build (`itemdb.exe`, conversor de assembly ELF→COFF) |
| `win32/dist.cmake` | monta a pasta `dist` |
| `CMakeLists.txt`, `build.bat` | build do Windows |
| `Makefile`, `build.sh`, `setrules.sh`, `fixsrc.sh` | build Linux original (ver abaixo) |

### pwserver

| Arquivo | Responsabilidade |
|---|---|
| `main.cpp` | inicialização e o laço do console |
| `console.cpp/.h` | `help` e o tratamento de cada comando |
| `players.cpp/.h` | comandos sobre jogadores: `give`, `gold`, `unstuck` |
| `events.cpp/.h` | eventos de EXP e drop |
| `services.h` | os serviços: pastas de trabalho, geração dos `gamesys.conf`, ordem de início e parada, watchdog, mapas |
| `auth.h` | auth embutido (substitui o `gauthd`): login, lista de online, correio, gold |
| `accounts.h` | banco de contas `accounts.db` (SQLite); o formato está em [ACCOUNTS-DB.md](win32/pwserver/ACCOUNTS-DB.md) |
| `gnet.h` | formato de rede GNET e RPCs avulsas aos serviços |
| `props.h` | `server.properties` e edição de arquivos INI |
| `common.h` | includes, utilitários e o log (console + `logs\latest.log`) |

## Pontos importantes do port

- **Configurações:** o pwserver recria `run\<serviço>\gamesys.conf` a partir
  de `templates\` a cada início. Mudanças permanentes vão em
  `win32/templates/` (código) ou em `templates\` (servidor instalado).
- **Comunicação gs ↔ glinkd:** no Linux usava sockets unix; no Windows é
  TCP local, com `tcp_nodelay` ligado.
- **Intervalo de envio do glinkd:** dinâmico, pela linha
  `sender_interval_steps` (ver LEIA-ME). O relógio do glinkd anda em passos
  de 10 ms.
- **Comandos do pwserver para o gs:** usam `GMSetGameAttri` pelo
  gdeliveryd. O atributo 230 (`unstuck`) é exclusivo do pwserver: é
  repassado aos gs sem ser guardado.
- **Itens do `give`:** o conteúdo do item é gerado pelo próprio gs
  (`gs.exe --itembody <elements.data> <id>`), para os atributos aparecerem
  já no correio.

## Build Linux original

O código ainda tem o build Linux de origem (Ubuntu 20, gcc 9.3, i386).
Ele não foi testado depois das mudanças do port.

- Pacotes: `libxml-dom-perl`, `libxml2-dev:i386`, `libssl-dev:i386`,
  `libpcre3-dev:i386`, `libssl1.0-dev:i386`, `make`
  (habilite i386 com `sudo dpkg --add-architecture i386`; o `libssl1.0-dev`
  vem do repositório `bionic-security`).
- Permissões: `chmod 777 build.sh setrules.sh gfaction/operations/opgen.pl rpcgen rpc/xmlcoder.pl`
- Primeira vez: `make configure`; depois: `make`.
- `make install` copia para `/pwserver` (ajuste o alvo `install` no Makefile).
