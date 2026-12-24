# PW Server — Windows

**Português** | [English](README.en.md) | [中文](README.zh.md)

Código-fonte do servidor Perfect World 1.5.3, portado para rodar
nativamente no Windows (32 bits, MinGW). Um gerenciador próprio, o
`pwserver.exe`, sobe todos os serviços numa única janela de console, no
estilo de um servidor de Minecraft: um `server.properties` e comandos no
console. O console, os avisos, os logs e o `server.properties` saem em
português, inglês ou chinês (opção `language`).

> [!WARNING]
> **Não recomendado para produção.** Com pessoas de verdade, este servidor foi
> testado apenas por poucos jogadores ao mesmo tempo. A 2.7 passou por um
> teste de carga com até 1500 jogadores simulados, sem quedas, mas no
> próprio PC do servidor, só com o mapa principal e por poucos minutos.
> Use para estudo, testes e servidores pequenos, e mantenha backups.
>
> **Use a versão mais recente.** Até a 3.1, o mapa cai quando jogadores
> formam um grupo; da 2.0 à 2.6, também com muitos jogadores (no teste,
> cerca de 500).

**Começando do zero?** Siga o [tutorial passo a passo](docs/TUTORIAL.md):
compilar, montar a pasta do servidor, configurar o client e jogar.

O guia para quem opera o servidor (comandos, configurações, logs,
arquivos) está em [win32/LEIA-ME.txt](win32/LEIA-ME.txt), que também vai
junto na pasta pronta (`dist`).

**Deu erro?** Veja [Solução de problemas](docs/TROUBLESHOOTING.md): mensagens,
causas prováveis e o que fazer.

O que mudou em cada versão: [docs/CHANGELOG.md](docs/CHANGELOG.md).

## Client e dados do mundo (gamed)

O client do jogo e a pasta `gamed` (dados do mundo) não fazem parte deste
repositório. Os dois, já preparados para este servidor, estão no MediaFire:

| Download | Tamanho | O que é |
|---|---|---|
| [Perfect World - 2.5.zip](https://www.mediafire.com/file/xh9v3dftlqtqaen/Perfect_World_-_2.5.zip/file) | 13,39 GB | o client do jogo |
| [gamed.zip](https://www.mediafire.com/file/pw0tnmilm8itiql/gamed.zip/file) | 1 GB | os dados do mundo, para extrair ao lado do `pwserver.exe` |

Para conferir se o download veio completo, compare o SHA-256 (no
PowerShell: `Get-FileHash "Perfect World - 2.5.zip"`):

```
490e098dca13748c3135586c41cafdc4c82d3c57b6605c6edc00c6881571f2ff  Perfect World - 2.5.zip
e306a2386fe5e2e6261110ebf2d1c9f5722e33522dc28da1ed7fced0da34d89d  gamed.zip
```

O número do client não acompanha o do servidor: o client 2.5 é o atual e
serve para o servidor 3.2.

Como instalar: [passo 5 do tutorial](docs/TUTORIAL.md#5-montar-a-pasta-do-servidor)
(servidor) e [passo 7](docs/TUTORIAL.md#7-configurar-o-client) (client).

### Editar o client e o servidor

Para editar os dados (`elements.data`, `tasks.data`, loja, pacotes `.pck` e
outros), recomendamos o
[MyAceEditor](https://github.com/ipasetto/MyAceEditor), um editor gratuito
e de código aberto (GPL-3.0). Ele é de outro autor e não faz parte deste
projeto.

> [!IMPORTANT]
> **Antes de editar um pacote do client (`.pck` ou `.pkx`), faça uma cópia
> dele.** Para ocupar menos espaço, arquivos idênticos dentro de um
> mesmo pacote compartilham os mesmos dados. O MyAceEditor e o atualizador
> do client lidam bem com isso, e extrair e remontar o pacote também é
> seguro. Já um editor que grave por cima do arquivo original pode alterar
> também os arquivos idênticos a ele.

## Compilar no Windows

1. Instale o [MSYS2](https://www.msys2.org) (pasta padrão `C:\msys64`).
2. Rode `win32\setup-msys2.bat` uma vez: ele instala o GCC, o CMake, o
   Ninja e as bibliotecas (OpenSSL, PCRE2, libiconv, libxml2, SQLite, zlib,
   Python) do ambiente MINGW32.
3. Rode `build.bat`.

O resultado fica em `build-win32\`:

| Pasta | Conteúdo |
|---|---|
| `build-win32\bin\` | os executáveis compilados |
| `build-win32\dist\` | o servidor pronto para copiar: `pwserver.exe`, `bin\`, `templates\`, `LEIA-ME.txt` (e `README-en.txt`, `README-zh.txt`), `LICENSE` |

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

### pwserver

| Arquivo | Responsabilidade |
|---|---|
| `main.cpp` | inicialização e o laço do console |
| `console.cpp/.h` | `help` e o tratamento de cada comando |
| `players.cpp/.h` | comandos sobre jogadores: `give`, `gold`, `unstuck`, `tp` |
| `clans.cpp/.h` | comandos de clã (`clan`): leem o gamedbd e fazem as mudanças pelo gfactiond (`cnet/gfaction/factionadminop.hrp`), como se fosse o líder |
| `actions.cpp/.h` | texto dos logs `jogadores`, `gm` e `chat`, a partir das linhas marcadas dos serviços |
| `events.cpp/.h` | eventos de EXP e drop |
| `schedule.cpp/.h` | eventos agendados (`eventos`, `event-schedule`) e avisos automáticos (`avisos`, `avisos.txt`) |
| `backup.cpp/.h` | backups das contas, dos personagens e dos nomes (`backup` e o automático de `backup-interval`), com o `RESTAURAR.txt` |
| `templates.cpp/.h` | `modelos exportar` / `modelos aplicar`: personagens iniciais de cada classe |
| `bans.cpp/.h` | banimentos por conta, computador (hwid) e IP (`ban`, `ban-hwid`, `ban-ip`, `unban`, `bans`) |
| `shutdown.cpp/.h` | `anunciar`, e o reinício e desligamento com contagem regressiva (`reiniciar`, `exit <tempo>`, `restart-schedule`) |
| `updater.cpp/.h` | atualizador do client: comando `atualizacao`, publicação assinada e o servidor HTTP que o patcher do jogo acessa |
| `services.h` | os serviços: pastas de trabalho, geração dos `gamesys.conf`, ordem de início e parada, watchdog, mapas, leitura da saída de cada serviço |
| `mapnames.h` | nomes em português dos mapas, usados para criar o `gamed\maps.txt` quando ele não existe |
| `auth.h` | auth embutido (substitui o `gauthd`): login (com os banimentos), lista de online, correio, gold |
| `accounts.h` | banco de contas `accounts.db` (SQLite); o formato está em [ACCOUNTS-DB.md](win32/pwserver/ACCOUNTS-DB.md) |
| `lang.h`, `lang.cpp` | traduções: o texto em português do código é a chave, e `T()` devolve o inglês ou o chinês |
| `gnet.h` | formato de rede GNET e RPCs avulsas aos serviços |
| `props.h` | `server.properties` (opções, seções e descrições) e edição de arquivos INI |
| `common.h` | includes, utilitários e o log (console, `logs\latest.log` e os arquivos diários de `logs\`) |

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
  gdeliveryd. Os atributos 230 (`unstuck`) e 231 (`tp`) são exclusivos do
  pwserver: são repassados aos gs sem serem guardados.
- **Itens do `give`:** o conteúdo do item é gerado pelo próprio gs
  (`gs.exe --itembody <elements.data> <id>`), para os atributos aparecerem
  já no correio.
- **`modelos`:** os atributos por nível de cada classe e a lista de
  habilidades também vêm do gs (`gs.exe --modelinfo <elements.data>`).
- **Opções do `server.properties` nos serviços:** o pwserver passa as opções
  que os serviços precisam por variáveis de ambiente (`PW_LOG_ACTIONS`,
  `PW_BLOCKED_REGIONS`, `PW_COMBAT_SWAP_OFF`, `PW_BLOCKED_CLASSES`,
  `PW_MAX_LEVEL`, `PW_PK_MIN_LEVEL`, `PW_REFINE_MAX`,
  `PW_SIGNIN_OFF`, `PW_AUTO_POT_ITEMS`,
  `PW_LANG`...), lidas em `cgame/gs/config.h`,
  `cgame/gs/playertemplate.cpp` e no gdeliveryd. O `pk-mandatory` vira o
  `pvp` do `gamesys.conf` do gdeliveryd.
- **Idiomas:** um texto novo do pwserver precisa de uma linha em
  `lang.cpp`; os textos das ações dos jogadores ficam em
  `cgame/gs/actionlang.h`. Um texto sem tradução sai em português.
- **Logs:** o pwserver lê a saída de cada serviço e separa em `logs\`. As
  ações viram linhas marcadas na saída dos serviços: `@@act` (gs, texto
  pronto em `cgame/gs/actionlog.h`), `@@gm` e `@@fl` (registros de GM e
  "formatlog", espelhados em `cnet/logclient/glog.cpp` e
  `share/common/log.h`), `@@mail` (gamedbd) e as linhas `chat :` do glinkd e
  do gfactiond. O pwserver traduz essas linhas em `win32/pwserver/actions.cpp`;
  elas não vão para os logs comuns dos serviços.
- **Banimentos:** a cada login, o auth manda ao gdeliveryd um
  `QueryUserForbid_Re` da conta: com um banimento, o gdeliveryd recusa o
  login e mostra ao jogador o motivo e o tempo (`AnnounceForbidInfo`);
  sem banimento, a lista vazia apaga o que ele tinha guardado.
- **Atualizador do client:** o pwserver serve, por HTTP, os arquivos no
  formato que o patcher do jogo lê (listas assinadas com RSA/SHA-1, nomes
  em base64, arquivos com zlib). O formato está descrito no início de
  `win32/pwserver/updater.cpp`.

## Linux

Este repositório compila só para Windows. O build Linux original
(Makefiles e scripts) foi removido; ele continua no histórico do git.

## Licença

As partes criadas por este projeto são software livre, sob a
[GNU General Public License v3](LICENSE) (GPL-3.0):

- o gerenciador `pwserver` (`win32/pwserver/`);
- a camada de compatibilidade com o Windows (`win32/compat/`,
  `win32/include/`);
- as ferramentas e scripts do build (`win32/tools/`, `win32/dist.cmake`,
  `win32/setup-msys2.bat`, `build.bat`, `CMakeLists.txt`);
- a documentação (`README*.md`, `docs/`, `win32/LEIA-ME.txt`,
  `win32/README-*.txt`);
- as alterações feitas por este projeto no código original.

Copyright (C) 2026 dolan2shiesty e colaboradores.

**O código original do servidor Perfect World** (o restante do repositório,
como `cnet/`, `cgame/`, `share/`, `iolib/`, `PWSL/`, `cskill/` e as
configurações em `win32/templates/`) pertence aos seus respectivos donos e
**não** é coberto por esta licença: este projeto não tem direitos sobre ele
e não pode licenciá-lo.
