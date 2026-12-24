# Solução de problemas

**Português** | [English](TROUBLESHOOTING.en.md) | [中文](TROUBLESHOOTING.zh.md)

Erros que podem aparecer ao montar, ligar e usar o servidor, com a causa
provável e o que fazer. As mensagens do console aparecem sem acentos, como
no pwserver; nomes e números mudam conforme o caso.

1. [Por onde começar](#1-por-onde-começar)
2. [O servidor não liga](#2-o-servidor-não-liga)
3. [O mapa não carrega ou cai](#3-o-mapa-não-carrega-ou-cai)
4. [O jogador não consegue entrar](#4-o-jogador-não-consegue-entrar)
5. [Erros dentro do jogo](#5-erros-dentro-do-jogo)
6. [Opções que parecem não funcionar](#6-opções-que-parecem-não-funcionar)
7. [Comandos do console](#7-comandos-do-console)
8. [Atualizador do client](#8-atualizador-do-client)
9. [Compilação](#9-compilação)
10. [Como pedir ajuda](#10-como-pedir-ajuda)

## 1. Por onde começar

1. Digite `status`: mostra quais serviços estão rodando.
2. Abra `logs\latest.log` e procure a **primeira** mensagem de erro. As
   seguintes costumam ser consequência dela.
3. Para mais detalhes, veja `logs\mapas\<mapa>\` e `logs\servicos\`.
4. Antes de trocar arquivos ou restaurar dados, desligue com `exit` e guarde
   uma cópia do que vai mudar.

## 2. O servidor não liga

| Mensagem ou sintoma | Causa provável | O que fazer |
|---|---|---|
| O Windows ou o antivírus bloqueia o `pwserver.exe` | Os programas não têm assinatura digital | Confirme que o zip veio da página de [Releases](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/releases). Só então libere a pasta do servidor; não desligue o antivírus inteiro. |
| `pastas bin\ e templates\ nao encontradas ao lado do pwserver.exe` | O `pwserver.exe` foi aberto de dentro do zip ou movido sozinho | Extraia o zip inteiro e abra o `pwserver.exe` da pasta extraída. |
| `gs.exe nao encontrado` (ou outro serviço) | Falta o arquivo em `bin\`; o antivírus pode ter removido | Copie o arquivo de novo do zip e veja a quarentena do antivírus. |
| `template ... nao encontrado` | Pasta `templates\` incompleta | Copie `templates\` do zip da mesma versão. |
| `a porta 29000 ja esta em uso` | Outro pwserver ou outro programa usa a porta | Feche o outro servidor. Para achar o programa: `netstat -ano` e procure `:29000`; o último número é o PID. |
| `sem o banco de contas o servidor nao pode autenticar` | O `accounts.db` não pôde ser aberto: pasta sem permissão de escrita, arquivo em uso ou danificado | Use uma pasta normal, como `C:\PW\Servidor` (não `Arquivos de Programas`), feche programas que estejam com o arquivo aberto ou restaure um backup. |
| `... terminou logo ao iniciar` / `terminou ao iniciar (codigo ...)` | O serviço encontrou um erro na configuração ou nos dados | Veja as mensagens logo acima e `logs\servicos\`. Se você mudou algo em `templates\`, volte a versão original. |
| `... nao abriu a porta ... em ... s` | O serviço travou ou o computador está muito lento | Reinicie o pwserver. Se repetir, veja o log desse serviço. |
| Erros de arquivo que só acontecem em uma pasta | Acentos no caminho | Use um caminho sem acentos nem símbolos. |

## 3. O mapa não carrega ou cai

| Mensagem ou sintoma | Causa provável | O que fazer |
|---|---|---|
| `dados do mundo nao encontrados em gamed\config\` | Falta a pasta `gamed`, ou ela ficou duplicada (`gamed\gamed\`) | Deixe `gamed\config\` logo abaixo da pasta do servidor, ou ajuste `gamed-dir`. |
| `instancia ... nao existe no gs.conf - ignorada` | Nome errado em `gs-instances` | Veja os nomes com o comando `maps`. |
| `o gs terminou antes de carregar o mundo principal` | Dados do mundo incompletos ou incompatíveis | Veja `logs\mapas\gs01\`. Se você editou os dados, volte os originais e teste de novo. |
| `o mundo principal nao ficou pronto em ... s` | Computador lento ou mapa travado ao carregar | Aguarde: o login abre quando ele conectar. Se não abrir, veja o log do `gs01`. |
| `... parou inesperadamente (codigo 0x...)` | O serviço caiu. `0xc0000005` é acesso inválido à memória | Com `auto-restart=true` ele volta sozinho. Anote o horário e o que os jogadores faziam, e guarde os logs. |
| `... caiu 4 vezes em 5 minutos - reinicio automatico desativado` | O erro se repete a cada início | Corrija a causa (veja o log) e use `restart <mapa>`. |
| O mapa carrega, mas faltam NPCs, monstros ou recursos | Itens inexistentes nos dados | Com o pwserver fechado, ligue `log-load-warnings=true`; abra-o e veja a lista no log. Desligue depois. |
| O mapa cai com o código `0xc000001d` quando jogadores formam um grupo | Defeito das versões até a 3.1 | Atualize para a versão mais recente. |
| O mapa principal cai (`gs parou inesperadamente`) com muitos jogadores | Defeito das versões 2.0 a 2.6: o registro das ações atrasava e travava o mapa | Atualize para a versão mais recente. |
| O mapa de um jogador está desligado | O mapa não está em `gs-instances` | Ligue com `start <mapa>`. Enquanto isso, o jogador entra em `fallback-pos`. |

## 4. O jogador não consegue entrar

Os textos entre aspas são os do client deste projeto; outro client pode
mostrar outras palavras.

| Mensagem ou sintoma | Causa provável | O que fazer |
|---|---|---|
| "Não é possível conectar-se ao servidor" | Servidor desligado, IP ou porta errados no `serverlist.txt`, ou porta bloqueada | Teste primeiro no próprio computador do servidor com `127.0.0.1`. Depois confira o IP, o Firewall do Windows e o roteador (porta 29000 TCP). |
| Funciona na rede local, mas não pela internet | Porta não redirecionada, ou provedor que compartilha o IP público (CGNAT) | Redirecione a porta 29000 TCP. Se o IP de internet do roteador for diferente do mostrado em sites de "meu IP", pergunte ao provedor sobre CGNAT. |
| De dentro de casa não conecta pelo IP público | O roteador não aceita voltar para a própria rede | Na rede local, use o IP local do servidor. |
| A lista de servidores aparece vazia ou errada | `serverlist.txt` salvo em outra codificação ou sem TAB | Salve em UTF-16 LE e separe os campos com TAB ([passo 7](TUTORIAL.md#7-configurar-o-client)). |
| Conta ou senha recusada | Conta inexistente ou senha errada | Veja a conta com `accounts`. Se ela não existir, o console avisa `login recusado: conta ... nao existe`. Para trocar a senha: `account passwd <conta> <senha>`. |
| "O servidor está em manutenção" | O mundo principal ainda carrega, ou falta menos de 1 minuto para um desligamento marcado | Aguarde `servidor iniciado`, ou use `cancelar`. |
| "Impedido de efetuar logon" | Conta, computador ou IP banido | `bans` mostra e `unban` tira. |
| "Repetição de login, a conta está bloqueada" | A conta ainda está conectada | Espere alguns segundos ou use `kick <conta>`. |
| Só alguns jogadores da mesma casa ou lan house entram | Limite de conexões por IP | Aumente `max-conn-per-ip` e abra o pwserver de novo. |
| "Falha ao criar personagem" | Raça bloqueada (`race-*=false`) | Mude a opção para `true` e abra o pwserver de novo, ou escolha outra raça. |

## 5. Erros dentro do jogo

| Mensagem ou sintoma | Causa provável | O que fazer |
|---|---|---|
| Barra de EXP errada, itens trocados ou client fechando | `elements.data` ou `tasks.data` diferentes no client e no servidor | Use os arquivos do mesmo pacote dos dois lados. |
| "Os dados do mapa da zona não estão em sincronia com o servidor" | Portais e áreas do mapa de versões diferentes | Use `region` e `precinct` do mesmo pacote no client e no servidor. O jogo continua, mas portais podem falhar. |
| Itens ou preços errados na loja | `gshopsev.data` / `gshopsev1.data` não combinam com a loja do client | Use os arquivos da mesma versão. |
| "Serviço não disponível" ou "Esse serviço não está disponível aqui" | Serviço desligado no `server.properties` (`remote-*`, `astrolabe`, `meridian`, `cards`) ou NPC longe demais | Veja a opção. Com `remote-*=false`, fale com o NPC na cidade. |
| Botões do armazém, correio, refino, pedras ou pets não abrem mesmo com `true` | O NPC 60066 não existe no mapa em que o jogador está | Use um `gamed` que tenha esse NPC no mapa. |
| Em Pan Gu, o personagem é puxado de volta ao andar, ou um salto não funciona | Região fechada (`region-*=false`) | É o esperado. GMs podem entrar. |
| Não consegue trocar de equipamento em combate | `combat-swap-weapon`, `combat-swap-armor` ou `combat-swap-accessories` em `false` | É o esperado; saia do combate ou mude a opção. |
| "Não há item assim na mochila" ao ligar o auto pot | Falta um dos itens de `auto-pot-items` | Entregue o item, ou deixe a opção vazia para liberar a todos. |
| O bônus do astrolábio, dos meridianos ou das cartas sumiu | O sistema está desligado | Volte para `true` e abra o pwserver de novo. Nada é apagado. |
| Leilão: "o salão de vendas não está aberto" | `auctionid.txt` diferente do client | Veja "Problemas comuns" no LEIA-ME. |
| O botão de presença do calendário não faz nada | `calendar-signin=false` | É o esperado; para liberar, volte para `true` e abra o pwserver de novo. |
| O jogo recusa o refino e não gasta o material | O item chegou ao nível de `refine-max` | É o esperado. Para permitir mais, aumente a opção (até 12). Até a versão 2.7 o limite era sempre +8. |
| O personagem novo nasce um pouco longe do ponto escolhido em `modelos` | O minimapa do client corta a casa decimal da coordenada | Use uma casa decimal em `nascimento`, por exemplo `512.5 648.3`. |
| Personagem preso | Posição inválida | `unstuck <roleid>`, com o jogador online. |

## 6. Opções que parecem não funcionar

| Sintoma | Causa provável | O que fazer |
|---|---|---|
| Mudei o `server.properties` e nada aconteceu | O arquivo é lido quando o pwserver abre | Desligue com `exit`, edite e abra de novo. |
| Mudei o `server.properties` e ele voltou ao que era | Foi editado com o pwserver aberto, e um comando (`exp`, `drop`, `eventos` ou `avisos`) gravou o arquivo de novo | Feche o pwserver antes de editar. |
| Usei `restart` ou `reiniciar` e a opção não mudou | Esses comandos não leem o `server.properties` | Feche o pwserver com `exit` e abra de novo. |
| Mudei um `gamesys.conf` e voltou ao que era | A edição foi feita em `run\` | Edite em `templates\` e reinicie o pwserver. |
| `restart <serviço>` não pegou a mudança | O `restart` não recria a configuração | Reinicie o pwserver inteiro. |
| Um client modificado ignora `auto-pot` | Essa opção é obedecida só pelo client | O servidor não tem como bloquear pela opção. |
| `restart-schedule: horario invalido` | Formato errado | Use `HH:MM`, por exemplo `05:00`. |
| `event-schedule: evento invalido` | Dia, horário ou multiplicador errado | Use como `sab 20:00-23:00 exp 2 drop`. O evento errado é ignorado. |
| O evento agendado não começou | Relógio do PC errado, ou um evento manual em andamento | Confira a hora do Windows e os comandos `eventos`, `exp` e `drop`. |
| Os avisos automáticos não aparecem | `avisos.txt` só tem linhas com `#`, ou ninguém está no jogo | Veja o comando `avisos`. |
| `refine-max=... invalido` | Valor fora de 1 a 12 | Corrija o número; enquanto isso vale 12. |
| `max-level=... invalido` ou `pk-min-level=... invalido` | Valor fora de 1 a 150 | Corrija o número; enquanto isso vale o padrão. |

## 7. Comandos do console

| Mensagem | Causa provável | O que fazer |
|---|---|---|
| `gamedbd nao respondeu` / `gfactiond nao respondeu` / `gdeliveryd nao esta conectado` | O serviço ainda está iniciando ou caiu | Veja `status` e tente de novo. |
| `personagem ... nao encontrado` | O número não é de um personagem | Use o roleid, que aparece em `list`. |
| `o item ... nao existe no elements.data do servidor` | ID errado ou de outra versão | Confira o ID no `elements.data` do servidor. |
| `o correio recusou a carta` | Caixa de correio cheia | Peça ao jogador para esvaziar e repita o `give`. |
| `ainda ha um envio para todos em andamento` | O `give todos` anterior não terminou | Espere a mensagem com o total. |
| `o unstuck so funciona com o jogador online` | O jogador saiu | Repita quando ele entrar. |
| `backup em ... ficou incompleto` | Disco cheio ou arquivo em uso | Veja as mensagens acima e o espaço livre. Não conte com esse backup. |
| `... linha ...` e `erro(s): corrija e use 'modelos aplicar' de novo` | Um valor ou ID errado em `modelos\<Classe>.txt` | Corrija a linha indicada e repita. Nada foi mudado. |
| Apliquei o modelo e o personagem novo nasceu igual | O gamedbd ainda usa os modelos antigos | Use `restart gamedbd` e crie outro personagem. Os que já existem não mudam. |
| Preciso voltar um backup | - | Siga o `RESTAURAR.txt` que fica dentro da pasta do backup. |

## 8. Atualizador do client

| Mensagem ou sintoma | Causa provável | O que fazer |
|---|---|---|
| "Servidor de atualização falhou" | `update-server=false`, porta 29080 bloqueada, ou chave/endereço antigos no client | Confira a opção e o firewall, e copie de novo `atualizador\client\patcher` para o jogo. |
| "Servidor de atualização ocupado" | O client tem uma versão maior que a do servidor | Volte o `config\element\version.sw` do client para a versão do servidor. |
| `atualizacao: nao foi possivel usar a porta 29080` | Outro programa usa a porta | Feche-o; ou mude `update-port` e copie de novo a pasta `patcher` para o client. |
| `atualizacao: ... - nada foi publicado` | Um arquivo não pôde ser lido ou gravado | Feche programas que estejam com os arquivos abertos e repita `atualizacao publicar`. |

## 9. Compilação

| Mensagem ou sintoma | Causa provável | O que fazer |
|---|---|---|
| `MSYS2 not found` / `toolchain not found` | MSYS2 não instalado ou em outra pasta | Rode `win32\setup-msys2.bat`, ou defina `MSYS2_ROOT`. |
| O computador trava | Muitos arquivos compilados ao mesmo tempo | Use `build.bat -j 4` ou menos. |
| `Permission denied` ao gerar um `.exe` | O servidor está aberto a partir de `build-win32\` | Feche-o e compile de novo. |

## 10. Como pedir ajuda

Abra uma [issue](https://github.com/dolan2shiesty/Perfect-World-Windows-Server/issues) com:

- a versão (primeira linha do console, por exemplo `pwserver 3.2`) e a do
  Windows;
- o que você fez, o que esperava e o que aconteceu;
- a primeira mensagem de erro e algumas linhas antes dela;
- se usa o client e o `gamed` deste projeto ou outros.

> [!CAUTION]
> As issues são públicas. **Nunca envie** `accounts.db`, as pastas
> `backups\` e `run\`, nem `atualizador\chave-privada.pem`. Antes de colar
> um log, apague nomes de contas, endereços IP e conversas dos jogadores.
