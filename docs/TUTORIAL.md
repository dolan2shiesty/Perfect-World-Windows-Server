# Tutorial: do código ao servidor rodando

**Português** | [English](TUTORIAL.en.md) | [中文](TUTORIAL.zh.md)

Passo a passo para compilar o servidor no Windows, montar a pasta do
servidor, entrar no jogo e manter o servidor no dia a dia.

**Sumário**

1. [O que você precisa](#1-o-que-você-precisa)
2. [Baixar o código](#2-baixar-o-código)
3. [Instalar as ferramentas (MSYS2)](#3-instalar-as-ferramentas-msys2)
4. [Compilar](#4-compilar)
5. [Montar a pasta do servidor](#5-montar-a-pasta-do-servidor)
6. [Primeira inicialização](#6-primeira-inicialização)
7. [Configurar o client](#7-configurar-o-client)
8. [Jogar pela internet](#8-jogar-pela-internet)
9. [Dia a dia](#9-dia-a-dia)
10. [Atualizar o servidor](#10-atualizar-o-servidor)
11. [Problemas comuns](#11-problemas-comuns)
12. [Para quem vai mexer no código](#12-para-quem-vai-mexer-no-código)

---

## 1. O que você precisa

- Windows 10 ou 11, 64 bits.
- Cerca de 10 GB livres para o código e a compilação, mais o espaço dos
  dados do mundo (cerca de 3 GB).
- [Git para Windows](https://git-scm.com/download/win).
- [MSYS2](https://www.msys2.org) (o compilador; ver passo 3).
- Os **dados do mundo** (pasta `gamed`) de um servidor da mesma versão do
  client (Perfect World 1.5.3). Eles não fazem parte do código.
- O **client** do jogo, com os mesmos `elements.data` e `tasks.data` do
  servidor (ver [passo 5](#5-montar-a-pasta-do-servidor)).

> O client e a pasta `gamed` já preparados para este servidor estão no
> MediaFire: [Perfect World - 2.5.zip](https://www.mediafire.com/file/xh9v3dftlqtqaen/Perfect_World_-_2.5.zip/file)
> (13,39 GB; mais uns 14 GB depois de extraído) e
> [gamed.zip](https://www.mediafire.com/file/pw0tnmilm8itiql/gamed.zip/file)
> (1 GB; mais uns 2,3 GB depois de extraído). Detalhes no
> [README](../README.md#client-e-dados-do-mundo-gamed).
>
> Para editar esses dados, recomendamos o
> [MyAceEditor](https://github.com/ipasetto/MyAceEditor). Leia antes o
> [aviso sobre os pacotes](../README.md#editar-o-client-e-o-servidor).

## 2. Baixar o código

> **Não quer compilar?** Baixe o zip pronto da versão mais recente em
> [Releases](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/releases), extraia numa pasta
> e pule para o [passo 5](#5-montar-a-pasta-do-servidor). Os passos 2 a 4
> são só para quem vai compilar o código.

O repositório é público. Num terminal (Prompt de Comando, PowerShell ou
Git Bash):

```
git clone https://github.com/dolan2shiesty/Perfect-World-Windows-Server.git PWServer
```

> Use uma pasta sem acentos no caminho, por exemplo `C:\PW\PWServer`.

## 3. Instalar as ferramentas (MSYS2)

1. Baixe e instale o MSYS2 de <https://www.msys2.org>, na pasta padrão
   `C:\msys64`.
2. Na pasta do código, dê dois cliques em `win32\setup-msys2.bat`.
   Ele instala o compilador (GCC 32 bits), o CMake, o Ninja e as
   bibliotecas usadas pelo servidor. Pode levar alguns minutos.

Se o MSYS2 estiver em outra pasta, defina a variável de ambiente
`MSYS2_ROOT` com o caminho antes de rodar os `.bat`.

## 4. Compilar

Dê dois cliques em `build.bat` (ou rode no terminal, na pasta do código).

- A primeira compilação demora (de 20 minutos a mais de uma hora,
  conforme o computador). As seguintes recompilam só o que mudou.
- No final aparece `[build] OK`.

O resultado fica em `build-win32\dist\`, já no formato do servidor:

```
build-win32\dist\
  pwserver.exe     o gerenciador do servidor
  bin\             os serviços (gs, glinkd, gdeliveryd, gamedbd...)
  templates\       configurações de cada serviço
  LEIA-ME.txt      guia de comandos e arquivos (README-en.txt: inglês,
                   README-zh.txt: chinês)
  LICENSE          licença (GPL-3.0)
```

> Se o computador travar ou ficar muito lento, limite a compilação
> paralela: `build.bat -j 4`.

## 5. Montar a pasta do servidor

1. Crie a pasta do servidor, por exemplo `C:\PW\Servidor`, e copie para ela
   todo o conteúdo de `build-win32\dist\`.
2. Copie a pasta **`gamed`** (dados do mundo) para dentro dela, ao lado do
   `pwserver.exe`. A pasta `gamed` de um servidor Linux funciona sem
   mudanças: o pwserver corrige sozinho os caminhos Linux do `gs.conf` e do
   `gsalias.conf` (os originais ficam como `*.linux`).
3. **Os dados precisam ser iguais aos do client.** Os arquivos
   `gamed\config\elements.data` e `gamed\config\tasks.data` precisam ser os
   mesmos do client (`element\data\`). Se forem de versões diferentes, a
   experiência e os itens ficam errados e o client pode fechar. Na dúvida,
   copie os do client para `gamed\config\` (guarde os originais).
   O mesmo vale para a loja: `gshopsev.data` e `gshopsev1.data`.
4. `gamed\maps.txt` guarda os nomes dos mapas, uma linha por mapa
   (`is05=Nome do mapa`). Se ele não existir, o pwserver cria um com os
   mapas do `gs.conf` no primeiro início; edite os nomes à vontade. Eles
   aparecem nos comandos `maps`, `start` e `stop`.

Resultado:

```
C:\PW\Servidor\
  pwserver.exe
  bin\
  templates\
  gamed\           dados do mundo
  LEIA-ME.txt
  LICENSE
```

## 6. Primeira inicialização

1. Dê dois cliques em `pwserver.exe`. Na primeira vez ele cria:
   - `server.properties`: as configurações;
   - `accounts.db`: o banco de contas;
   - `run\`: as pastas de trabalho e bancos de cada serviço;
   - `logs\`: os logs (`latest.log` é o principal; veja "Logs" no LEIA-ME).
2. Os serviços sobem em ordem. Quando aparecer
   `servidor iniciado - jogadores conectam na porta 29000`, está pronto.
3. Crie uma conta e, se quiser, torne-a GM:
   ```
   account create minhaconta minhasenha
   op minhaconta
   ```
4. Para escolher quais mapas ligam junto com o servidor, edite
   `gs-instances` no `server.properties` (ex: `gs01,is61,is05`) com o
   pwserver fechado e abra-o de novo. Para ver todos os mapas disponíveis,
   use o comando `maps`.

**Idioma:** na primeira vez o pwserver usa o idioma do Windows (português,
chinês ou, nos demais, inglês). Para mudar, edite `language` no
`server.properties` (`pt-br`, `en` ou `zh`) com o pwserver fechado.

Para desligar, digite `exit` (ou feche a janela). Os bancos são salvos antes
de fechar.

## 7. Configurar o client

O client encontra o servidor pelo arquivo
`element\userdata\server\serverlist.txt`. Ele é um arquivo de texto
**UTF-16** (no Bloco de Notas: Salvar como → Codificação: UTF-16 LE).
Exemplo para jogar na mesma máquina do servidor:

```
Teste
Auth1	29000:127.0.0.1	1
```

- A primeira linha é o nome do grupo de servidores.
- Na segunda, separado por TAB: o nome do servidor, `porta:IP` e o
  número da zona (1).
- Para outra máquina da rede, troque `127.0.0.1` pelo IP do computador do
  servidor. Pela internet, pelo IP público (passo 8).

Abra o jogo pelo `ElementClient.bat` (ou pelo atalho dele) e entre com a
conta criada no passo 6. Se você usar o atualizador do client (passo 9), os
jogadores abrem o jogo pelo `patcher\patcher.exe`, que atualiza antes.

## 8. Jogar pela internet

1. No `server.properties`, mantenha `link-bind-address=0.0.0.0`.
2. Libere a porta **29000 TCP** no Firewall do Windows (Regras de entrada →
   Nova regra → Porta → TCP 29000).
3. No roteador, redirecione a porta 29000 TCP para o IP do computador do
   servidor.
4. Os jogadores usam o seu IP público no `serverlist.txt`.

Só a porta 29000 precisa ficar aberta, e também a **29080 TCP** se você
usar o atualizador do client (`update-server=true`). As outras portas
(29100, 29200, 29400...) são internas e não devem ser liberadas.

## 9. Dia a dia

Todos os comandos estão no `LEIA-ME.txt` e no comando `help`. Os mais
usados:

| Comando | Para quê |
|---|---|
| `status` | estado de cada serviço |
| `list` | jogadores online, com o roleid de cada personagem |
| `give <roleid> <item> [qtd]` | envia itens pelo correio |
| `give todos <item> [qtd]` | envia o item a todos que estão no jogo |
| `gold <conta> <quantidade>` | envia gold da loja |
| `clan info <clã>` / `clan adicionar <personagem> <clã>` | consulta e administra clãs, também com todos offline (`clan` mostra todos os comandos) |
| `unstuck <roleid>` | tira um jogador preso (leva para a cidade) |
| `tp <roleid> <mapa>` | leva um jogador para um ponto seguro de outro mapa |
| `exp 2 3h` / `drop on 3h` | eventos de EXP e drop |
| `eventos add sab 20:00-23:00 exp 2 drop` | evento que liga e desliga sozinho toda semana (`eventos` lista) |
| `restart <serviço\|mapa>` | reinicia um serviço ou mapa |
| `backup` | backup das contas, personagens e nomes em `backups\` (com o servidor ligado) |
| `anunciar <texto>` | aviso para todos os jogadores online |
| `avisos 30m` | envia um texto de `avisos.txt` a cada 30 minutos |
| `ban <conta> 7d motivo` / `ban-hwid <conta>` | bane a conta ou o computador dela (`unban` desfaz, `bans` lista) |
| `reiniciar 10m` / `exit 10m` | reinicia ou desliga avisando os jogadores antes (`cancelar` desfaz) |
| `atualizacao publicar` | publica as atualizações do client que estão em `atualizador\novos\` |

**Configurações:** o `server.properties` tem um índice no começo e 15 seções,
com a descrição e o valor padrão de cada opção. **Feche o pwserver antes de
editar:** ele só lê o arquivo ao abrir, e alguns comandos gravam o arquivo
de novo. A lista completa está no `LEIA-ME.txt`. As mais procuradas:

| Opção | Para quê |
|---|---|
| `gs-instances` | mapas ligados junto com o servidor |
| `max-level` / `refine-max` | nível máximo dos personagens e do refino |
| `calendar-signin` | presença do calendário: EXP, alma e prêmios |
| `pk-mandatory` / `pk-min-level` | PK obrigatório e o nível em que começa |
| `combat-swap-*` | troca de arma, armadura e acessórios em combate |
| `remote-*` | serviços abertos de qualquer lugar (armazém, correio, refino...) |
| `race-*` / `region-*` | raças que podem ser criadas e regiões abertas |

**Reinício diário:** com `restart-schedule=05:00` no `server.properties`,
o servidor reinicia sozinho todo dia nesse horário, avisando os jogadores
10 minutos antes (`restart-warning`).

**Backups:** o pwserver faz backup automático das contas, dos personagens e
dos nomes a cada 6 horas (`backup-interval`), em `backups\`. O comando
`backup` faz um na hora. Guarde cópias da pasta `backups\` em outro lugar.

**Astrolábio, meridianos, cartas e auto pot:** podem ser desligados na seção
"SISTEMAS DO PERSONAGEM" do `server.properties`. O `auto-pot-items` define
quais itens no inventário ativam o auto pot (vazio = livre para todos).

**Configurações dos serviços:** edite em `templates\<serviço>\`, nunca em
`run\`. O pwserver recria os arquivos de `run\` a partir de `templates\` a
cada inicialização.

**Ping:** o glinkd envia os pacotes em intervalos que mudam com o número de
jogadores (`sender_interval_steps` em `templates\glinkd\gamesys.conf`).
Veja a seção "Ping e intervalo de envio" do `LEIA-ME.txt`.

**Atualizar o client dos jogadores:** com `update-server=true`, o
pwserver distribui arquivos novos do client e o patcher do jogo
(`patcher\patcher.exe`) os instala sozinho. Coloque os arquivos em
`atualizador\novos\` e digite `atualizacao publicar`. Na preparação, o
pwserver cria sozinho a chave e a pasta `atualizador\client\`, que você
copia para a pasta do jogo. O patcher precisa ser o patcher novo, que faz
parte do client (não vem com o servidor). O passo a passo está na seção
"Atualizador do client" do `LEIA-ME.txt`.

## 10. Atualizar o servidor

1. Baixe o código novo (`git pull`) e compile (`build.bat`), ou baixe o
   zip da versão nova em [Releases](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/releases).
2. Desligue o servidor (`exit`).
3. Copie de `build-win32\dist\` (ou da pasta do zip) para a pasta do
   servidor:
   - `pwserver.exe`;
   - `bin\*.exe` → `bin\`;
   - `templates\` → `templates\`, se a versão nova trouxer mudanças nos
     templates (guarde antes as suas alterações).
4. **Não substitua** `accounts.db`, `run\`, `gamed\` nem
   `server.properties`.
5. Inicie o servidor.

## 11. Problemas comuns

Os mais frequentes estão aqui; a lista completa está em
[Solução de problemas](TROUBLESHOOTING.md).

| Sintoma | Causa e solução |
|---|---|
| `a porta 29000 ja esta em uso` | Outro servidor (ou outro pwserver) está rodando. Feche-o. |
| O gs não inicia / não dá para entrar no mapa | Falta a pasta `gamed` ou o `gamed-dir` do `server.properties` aponta para o lugar errado. |
| Barra de EXP errada, itens estranhos, client fecha | `elements.data`/`tasks.data` do servidor diferentes dos do client (passo 5). |
| "Os dados do mapa da zona não estão em sincronia com o servidor" | Os portais e áreas do mapa no client (`element\maps\<mapa>\`) e no servidor (`gamed\config\<mapa>\`) são de versões diferentes. Veja "Problemas comuns" no LEIA-ME. |
| Mudei um `gamesys.conf` e não fez efeito | A mudança foi feita em `run\`. Faça em `templates\` e reinicie o pwserver. |
| `restart <serviço>` não pegou a configuração nova | O `restart` não recria a configuração: reinicie o pwserver inteiro. |
| Jogador preso | `unstuck <roleid>` (o jogador precisa estar online). |
| "Impedido de efetuar logon" | A conta, o computador ou o IP do jogador está banido. Veja com `bans` e tire com `unban`. |
| "O servidor está em manutenção" | O mundo principal ainda está carregando, ou falta menos de 1 minuto para um `reiniciar`/`exit` marcado (`cancelar` desfaz). |
| "Repetição de login, a conta está bloqueada" | Espere alguns segundos ou derrube a conta com `kick <conta>`. |
| Compilação travando o PC | Use `build.bat -j 4` (ou menos). |
| Patcher: "Servidor de atualização falhou" | `update-server=false`, a pasta `atualizador\client\patcher` não foi copiada para o jogo depois de mudar a chave ou o endereço, ou a porta 29080 está bloqueada no firewall. |
| Leilão: "o salão de vendas não está aberto" | O `auctionid.txt` do servidor não bate com o do client. Veja "Problemas comuns" no LEIA-ME. |

O log principal de cada execução fica em `logs\latest.log` (início e parada
dos serviços, erros e um resumo de cada mapa). As mensagens completas de
cada mapa e serviço ficam em `logs\mapas\` e `logs\servicos\`, e as ações
dos jogadores e dos GMs em `logs\jogadores\` e `logs\gm\`.

## 12. Para quem vai mexer no código

- A estrutura do código e as decisões do port estão no
  [README](../README.md).
- Para recompilar só uma parte, abra o terminal **MSYS2 MINGW32** e use o
  Ninja na pasta do código:
  ```
  ninja -C build-win32 -j 6 gs glinkd dist
  ```
  O alvo `dist` atualiza `build-win32\dist\`.
- O banco de contas (`accounts.db`) está documentado em
  [ACCOUNTS-DB.md](../win32/pwserver/ACCOUNTS-DB.md), para sites ou
  painéis externos.
- Vários arquivos do código original estão em GBK (chinês). Edite-os com um
  editor que preserve a codificação.
