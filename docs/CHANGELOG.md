# Histórico de versões

**Português** | [English](CHANGELOG.en.md) | [中文](CHANGELOG.zh.md)

Para atualizar um servidor instalado, com ele desligado: copie
`pwserver.exe` e `bin\*.exe` por cima dos antigos. Não substitua
`accounts.db`, `run\`, `gamed\` nem `server.properties`: as opções novas
são acrescentadas sozinhas ao `server.properties` no primeiro início.

## 3.2

O client continua o mesmo. Troque o `pwserver.exe` e o `bin\gs.exe`.

- **Corrigido: o mapa caía quando jogadores formavam um grupo (todas as
  versões até a 3.1).** O erro vinha do código original: uma função
  terminava sem devolver o valor, e o mapa fechava com o código
  `0xc000001d`.
- Corrigidas outras três funções com o mesmo erro: uma de habilidade e duas
  da arena, que está desligada.
- Corrigido: o mapa caía (código `0xc0000094`) quando uma lista de missões
  por sorteio não tinha nenhuma missão nos dados do servidor.

## 3.1

O client continua o mesmo. Troque o `pwserver.exe`, o `bin\gs.exe` e o
`bin\gdeliveryd.exe`.

- `calendar-signin`: liga ou desliga a presença do calendário (padrão
  `true`, como sempre foi). Com `false`, o servidor recusa a presença, a
  marcação atrasada e os prêmios, com qualquer client: ninguém ganha EXP nem
  alma por ali. O botão continua no client, mas não faz nada.
- A arena Guan Yu (3x3/6x6) não abre mais às 21:30 nem avisa os jogadores.
  Ela já não funcionava, porque nenhum mapa do servidor a recebe. Não há
  opção para religar: é preciso mudar `ARENABATTLE_ENABLED`
  (`cnet/gdeliveryd/arenabattleman.h`) e `ARENA_ENABLED`
  (`cgame/gs/config.h`) para 1, compilar e ter um mapa que a receba.
- Documentação revisada.

## 3.0

O client continua o mesmo. Troque o `pwserver.exe` e o `bin\gfactiond.exe`.

- Comandos de clã no console, que funcionam também com o líder e os
  membros offline:
  - `clan list`, `clan info <clã>` e `clan de <personagem>`: consulta.
  - `clan adicionar <personagem> <clã>`: põe o personagem no clã como membro.
  - `clan expulsar <personagem>`: tira do clã na hora.
  - `clan cargo <personagem> <cargo>`: muda o cargo (vice, major, capitao ou
    membro).
  - `clan lider <personagem>`: passa a liderança; o líder antigo vira membro.

  As mudanças seguem as regras do jogo (limite de membros e de cargos), e
  quem está online vê na hora, como se o líder tivesse feito no jogo.

## 2.8

O client continua o mesmo. Troque o `pwserver.exe` e o `bin\gs.exe`.

- `refine-max`: nível máximo do refino de equipamentos, de 1 a 12 (padrão
  12). Até a 2.7 o limite era +8, fixo no servidor; para manter como era, use
  `refine-max=8`.
- `server.properties` reorganizado: índice no começo, 15 seções numeradas,
  textos mais curtos e o valor padrão de cada opção. O seu arquivo é
  convertido no primeiro início, e os valores são mantidos.
- Documentação revisada. Correção importante: as opções do
  `server.properties` só valem ao fechar e abrir o pwserver. Os guias diziam
  "ao reiniciar os mapas", o que não funcionava.

## 2.7

Só o servidor mudou; o client continua o mesmo. Basta trocar o
`pwserver.exe`.

- **Corrigido: o mapa caía com muitos jogadores (versões 2.0 a 2.6).** Para cada ação
  de jogador gravada em `logs\jogadores`, o pwserver relia a lista de mapas;
  com centenas de jogadores o registro atrasava, o gs ficava esperando para
  escrever e era encerrado. Agora a gravação é rápida e um log atrasado não
  segura mais os serviços.
- Eventos agendados (`event-schedule`, comando `eventos`): EXP e drop ligam e
  desligam sozinhos toda semana, com aviso aos jogadores (`event-announce`).
  Ex: `eventos add sab 20:00-23:00 exp 2 drop`.
- Avisos automáticos (`notice-interval`, comando `avisos`): os textos de
  `avisos.txt` são enviados aos jogadores de tempos em tempos. `{evento}`
  mostra o evento atual ou o próximo.
- `give todos <item> [qtd]`: envia o item pelo correio a cada jogador que está
  no jogo.

## 2.6

Só o servidor mudou; o client continua o mesmo.

- `combat-swap-accessories` (opção nova): a troca de colar, cinto e anéis em
  combate saiu do `combat-swap-armor`, que agora vale só para elmo, capa,
  peito, calça, bota e braçadeira. Ao atualizar, ela começa com o mesmo
  valor do seu `combat-swap-armor`.
- `equip-macro` removido: o macro de equipamento fica sempre disponível, e
  `combat-swap-*` continua decidindo se a troca em combate vale. Quem usava
  `equip-macro=false` volta a ver o botão; a linha sai sozinha do
  `server.properties`.
- `modelos exportar` / `modelos aplicar` (personagens iniciais) agora usam um
  arquivo de texto simples por classe no lugar do `.xml`: nível, atributos,
  moedas, local de nascimento, itens por ID e habilidades.
  - Ao mudar o nível, a vida, a mana e os pontos de atributo acompanham.
  - `TODOS.txt` dá os mesmos itens a todas as classes.
  - Os arquivos são conferidos antes: um erro mostra o arquivo e a linha, e
    nada é mudado.
  - O `.xml` completo continua em `modelos exportar xml` / `modelos aplicar
    xml`, na pasta `modelos\xml`.
- Corrigido: o console podia travar ao usar `modelos` ou `give` enquanto os
  serviços ainda estavam iniciando.

## 2.5.1

Só o servidor mudou; o client continua o mesmo.

- Botões de serviço à distância (`remote-*`): com `false`, o servidor recusa
  o serviço também quando um client modificado chama direto o NPC de serviço
  remoto. Antes dava para contornar assim, inclusive o conserto e o armazém
  da conta. Os NPCs comuns continuam atendendo.
- Regiões de Pan Gu (`region-*`): com `false`, também não dá para entrar por
  habilidades de salto, nem sendo empurrado ou puxado.
- Documentação: guia novo de [solução de problemas](TROUBLESHOOTING.md);
  `equip-macro` é obedecido só pelo client.

## 2.5

- Idiomas: o console, os avisos aos jogadores, os logs e o
  `server.properties` saem em português, inglês ou chinês (opção nova
  `language`: `pt-br`, `en` ou `zh`). Um servidor já instalado continua em
  português. A documentação também está nos três idiomas.
- Os comandos em português aceitam o nome em inglês: `announce`, `reboot`,
  `cancel`, `templates export`/`apply` e `update publish`.
- Opções novas `astrolabe`, `meridian` e `cards` (padrão `true`): com
  `false`, o sistema fica bloqueado e o bônus de quem já o tem é suspenso.
  Nada é apagado: tudo volta ao religar.
- Opções novas `auto-pot` (padrão `true`) e `auto-pot-items`: desligam o
  uso automático de poções, ou escolhem quais itens no inventário o ativam
  (vazio = livre para todos). Valem no client deste projeto; um client de
  outra origem pode ignorá-las.
- Licença: as partes criadas por este projeto (pwserver, compatibilidade
  com o Windows, build e documentação) passam a ser GPL-3.0 (arquivo
  `LICENSE`, que agora vai junto na pasta do servidor). O código original
  do servidor Perfect World não é coberto por ela.
- Raça bloqueada (`race-*`): ao recusar a criação, o servidor responde com
  o erro padrão do jogo ("Falha ao criar personagem"), que não depende de
  um client modificado para aparecer. Antes usava uma mensagem própria.
- Documentação: links diretos para baixar o client e a pasta `gamed`, e a
  recomendação do MyAceEditor para editar os dados.

## 2.4

**Regras de jogo**

- Opção nova `skill-learn-anywhere` (padrão `true`, como antes): com
  `false`, as habilidades só são compradas falando com o mestre da
  classe, como na versão 1.2.6; a janela de habilidades (R) deixa de
  comprar à distância.

**Segurança**

- O `ptemplate.conf` padrão (usado quando o `gamed` não traz um) vem com
  `debug_command_mode = inactive`: os comandos de teste do mapa ficam
  desligados. Um `gamed\ptemplate.conf` existente não é alterado.

**Nomes dos mapas**

- `is40` passa a se chamar "Palácio Subterrâneo de Morai/Base Clã" (o mapa
  também tem partes da base de clã).
- `arena01` a `arena04` são as arenas das cidades: Cidade das Espadas
  (onde acontece o Teatro Sangrento), das Feras, das Plumas e do Dragão.

## 2.3

**Segurança**

- Os comandos de teste do servidor de mapas (ligados por
  `debug_command_mode = active` no `gamed\ptemplate.conf`) passam a
  funcionar só para contas GM. Antes, com essa opção ligada, qualquer
  jogador com um client modificado podia criar dinheiro, subir de nível e
  pegar itens. Recomendado: deixe `debug_command_mode = inactive`.
- A arena 3x3/6x6 fica desligada: nenhum mapa do servidor a recebe, e o
  pedido de ingresso dava um item de graça a qualquer jogador. Os pedidos
  de fila, de aceitar a luta e de ingresso agora são recusados.

**Nomes dos mapas**

- Se `gamed\maps.txt` não existir, o pwserver cria um com os mapas do
  `gs.conf`, já com os nomes em português dos mapas que conhece. Um
  `maps.txt` existente nunca é alterado. A lista antiga em inglês, com
  mapas que a maioria dos pacotes não tem, saiu.
- O `gs.conf` padrão (usado quando o `gamed` não traz um) não tem mais
  `gs02__` (cópia desligada do mundo principal) nem `a106` (mapa que o
  client 1.5.3 não tem).

## 2.2

**Avisos e reinício com contagem regressiva**

- Comando novo `anunciar <texto>`: aviso para todos os jogadores online,
  numa faixa no alto da tela e no chat.
- Comandos novos `reiniciar [tempo] [motivo]` e `exit <tempo> [motivo]`:
  reiniciam ou desligam o servidor avisando os jogadores antes (por
  exemplo, 10, 5, 2 e 1 minuto antes). No último minuto, novos logins
  são recusados. `cancelar` desfaz o que estiver marcado.
- Reinício diário automático: `restart-schedule` (ex: `05:00`) e
  `restart-warning` (antecedência dos avisos, padrão `10m`), na seção
  "PROCESSOS E MAPAS" do `server.properties`.

**Regras de jogo**

- `max-level`: nível máximo dos personagens (1 a 150). Vazio = o dos dados
  do mundo (normalmente 105).
- `pk-mandatory`: PK obrigatório para todos (`true`, como antes) ou
  opcional, ligado e desligado por cada jogador (`false`).
- `pk-min-level`: nível mínimo para o PK (padrão 30). No PK obrigatório,
  quem está abaixo dele agora fica fora do PK em todo o mapa (antes, só
  nas áreas de iniciantes).
- No PK opcional, deixa de existir o PK forçado a partir do nível 90.

**Banimentos**

- Comandos novos `ban`, `ban-hwid` e `ban-ip` (`<conta> [tempo] [motivo]`):
  banem a conta, o computador do último login dela ou o IP. Sem tempo, o
  banimento é permanente. Quem está online é derrubado, e quem tenta entrar
  vê o motivo e o tempo que falta. `unban` tira o banimento e `bans`
  lista os ativos.
- O `accounts.db` ganha a tabela `bans` e a coluna `last_hwid` em
  `accounts`, criadas sozinhas no primeiro início.

**Segurança**

- A porta em que os mapas (gs) se conectam ao glinkd (29301) passa a
  aceitar conexões só do próprio computador. Antes ela ficava
  aberta para a rede, protegida apenas pelo firewall.

## 2.1

**Atualizador do client**

- O pwserver distribui atualizações do client para o patcher do jogo
  (`patcher\patcher.exe`), que baixa e instala os arquivos sozinho, dentro
  ou fora dos pacotes `.pck`.
- Comando novo `atualizacao`: mostra a versão atual; `atualizacao publicar`
  publica o que está em `atualizador\novos\` como uma versão nova.
- As atualizações são assinadas com `atualizador\chave-privada.pem`,
  criada pelo pwserver no primeiro início, e o patcher só aceita as
  assinadas pela chave correspondente.
- A cada início, o pwserver monta `atualizador\client\` com o endereço do
  servidor e a chave pública: basta copiar a pasta `patcher` de lá para a
  pasta do jogo.
- Seção nova no `server.properties`, "ATUALIZADOR DO CLIENT":
  `update-server` (padrão `false`), `update-port` (padrão `29080`),
  `update-address` (padrão vazio = o IP do PC na rede local), `update-pid`
  (padrão `101`) e `update-base-version` (padrão `2`).
- O passo a passo está na seção "Atualizador do client" do `LEIA-ME.txt`.

**Outros**

- Os executáveis não guardam mais o caminho da pasta onde foram compilados.

## 2.0

**Logs separados e detalhados**

- O console e o `logs\latest.log` mostram só o essencial: início e parada
  dos serviços, erros, alertas, o estado do mundo principal e uma linha de
  resumo por mapa (`mapa carregado (N mensagens em logs\mapas\...)`). Antes,
  cada mapa despejava milhares de linhas ao iniciar.
- Pastas novas em `logs\`, com um arquivo por dia:
  - `mapas\<mapa>\`: tudo o que cada mapa escreve;
  - `servicos\<serviço>\`: tudo o que cada serviço escreve;
  - `jogadores\`: o que os jogadores fazem, em português, com mapa, nome,
    posição e nomes dos itens: entrar e sair, coletar (mina e itens),
    pegar e largar itens e moedas (e quem largou), comprar e vender em NPC
    (qual NPC) e na loja pessoal, fabricar (em qual NPC), subir de nível,
    morrer (para qual monstro ou jogador), armazéns e baú da conta,
    correio, missões concluídas (nome e recompensas), comércio direto entre
    jogadores, leilão e loja de cash;
  - `gm\`: comandos de GM no jogo (com o destino dos teleportes), login de
    GMs, expulsões, bloqueios de conta e mudanças de configuração;
  - `chat\`: canais, sussurros e clã, só com `log-chat=true`.
- Opções novas no `server.properties`: `log-player-actions` (padrão
  `true`), `log-chat` (padrão `false`), `log-keep-days` (apaga logs antigos;
  padrão `0` = guardar todos), `log-load-warnings` e `log-performance`
  (diagnóstico dos mapas, padrão `false`).
- Os nomes dos personagens nos logs ficam guardados em
  `run\nomes-personagens.txt`.

**server.properties organizado em seções**: servidor, processos e mapas,
contas e backup, eventos, regras de jogo, criação de personagem, regiões de
Pan Gu, client, logs e diagnóstico. Um `server.properties` antigo é
reorganizado sozinho no primeiro início, mantendo os valores.

**Regras novas**

- `race-human`, `race-untamed`, `race-winged-elf`, `race-tideborn`,
  `race-earthguard`, `race-nightshade`: bloqueiam a criação de personagens
  de uma raça ("Esta raça está bloqueada neste servidor"). Quem já existe
  continua jogando.
- `combat-swap-weapon` e `combat-swap-armor`: proíbem trocar a arma ou o set
  em modo de combate, também pelo macro de equipamento.
- `region-nightshade`, `region-tideborn`, `region-earthguard`: fecham as
  regiões das raças em Pan Gu, andando ou por teleporte (GMs podem entrar).

**Correções**

- O comando `gold` mostra o valor com separador de milhar, sem notação
  científica.

**Documentação:** LEIA-ME com as configurações por seção e uma seção de
problemas comuns (por exemplo o leilão recusando itens com "o salão de
vendas não está aberto" quando o `auctionid.txt` do servidor não bate com o
do client); histórico de versões neste arquivo.

**Para quem compila:** os serviços repassam ao pwserver os registros de
log marcados (`@@act`, `@@gm`, `@@fl`, `@@mail`); veja "Logs" no README.

## 1.9

- Botões de serviço à distância configuráveis: `remote-bank`, `remote-mail`,
  `remote-add-socket`, `remote-refine`, `remote-remove-stone`,
  `remote-add-stone`, `remote-repair`, `equip-macro`, `remote-pet-hatch` e
  `remote-pet-restore`. Com `false` a janela não abre e o servidor recusa o
  serviço à distância; os NPCs continuam atendendo.
- O conserto à distância cobra conforme o nível de VIP do jogador (sem VIP
  ×3 até VIP 6 ×2,0), o mesmo valor que o client mostra.

## 1.8

- Comando `tp <roleid> <mapa>`: leva um jogador online para um ponto seguro
  de outro mapa.
- GMs entram em campos de batalha (is44 a is47, is71) mesmo sem batalha
  ativa.
- Personagem salvo em mapa desligado não derruba mais a lista de
  personagens: ele aparece no `fallback-pos`.
- Uma conexão perdida tira o personagem do jogo; só o "Sair Online" da loja
  pessoal o mantém no mundo, até a loja esvaziar.

## 1.5

- A altura do `fallback-pos` é lida na mesma escala que o jogo mostra.
- Tutorial com o atalho de baixar o zip pronto.

## 1.4

- Backup automático a cada `backup-interval` (padrão 6h), guardando os
  `backup-keep` mais recentes, com `RESTAURAR.txt`.
- O comando `backup` faz o backup completo na hora.
- `max-conn-per-ip` no `server.properties`.
- Correção de um erro de memória no acesso aos arquivos do banco de dados.

## 1.2

- Personagens iniciais editáveis: `modelos exportar` e `modelos aplicar`.
- Login bloqueado ("servidor em manutenção") até o mundo principal
  carregar.
- Limite de conexões por IP no glinkd.
- Daimon: o desbloqueio para negociação leva 30 minutos.
- Pedidos de ajuda e denúncias chegam aos GMs online (Ctrl+G).

## 1.0

- Primeira versão do servidor para Windows: `pwserver.exe` (gerenciador),
  `bin\` (serviços), `templates\` (configurações) e `LEIA-ME.txt`.
