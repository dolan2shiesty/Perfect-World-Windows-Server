# Banco de contas do pwserver (accounts.db)

**Português** | [English](ACCOUNTS-DB.en.md) | [中文](ACCOUNTS-DB.zh.md)

O pwserver guarda as contas num banco SQLite: `accounts.db`, na pasta do
`pwserver.exe` (ou o caminho em `accounts-db` no `server.properties`).
O pwserver consulta o banco a cada login e comando, sem cache: o que um site
ou painel gravar vale na hora, com o servidor ligado.

O banco usa o modo WAL. Os arquivos `accounts.db-wal` e `accounts.db-shm` ao
lado dele são normais; não apague com o servidor ligado. Abra a conexão com um
timeout (por exemplo 5 s) para esperar se o pwserver estiver gravando.

Backup com o servidor ligado: comando `backup` no console, que grava em
`backups\manual_<data>\accounts.db` (o pwserver também faz backups
automáticos em `backups\auto_<data>\`). Com o servidor desligado basta copiar o
`accounts.db`.

## Tabelas

### accounts

| coluna     | tipo    | conteúdo                                              |
|------------|---------|-------------------------------------------------------|
| userid     | INTEGER | chave; múltiplo de 16 (regra do Perfect World)        |
| name       | TEXT    | login, único; 3-32 caracteres: letras, números, _ - . |
| passkey    | TEXT    | md5(name + senha) em hex minúsculo                    |
| gm         | INTEGER | 1 = GM (vale no próximo login)                        |
| created    | INTEGER | criação (unix time)                                   |
| last_login | INTEGER | último login (unix time), gravado pelo pwserver       |
| last_ip    | TEXT    | IP do último login, gravado pelo pwserver             |
| last_hwid  | TEXT    | identificação do computador do último login (vazio = o client não enviou) |

O `passkey` usa o nome exatamente como foi cadastrado (maiúsculas contam).
O pwserver recusa nomes que só diferem em maiúsculas/minúsculas; um site deve
fazer o mesmo: `SELECT 1 FROM accounts WHERE name = ? COLLATE NOCASE`.

### meta

`key = 'next_userid'`: próximo userid novo.

### free_userids

Ids de contas apagadas (comando `account delete`, que também apaga os
personagens). `reusable = 0` enquanto o servidor que apagou ainda roda; vira 1
no próximo início do pwserver.

### bans

Banimentos (comandos `ban`, `ban-hwid`, `ban-ip`, `unban`, `bans`). O
pwserver consulta a tabela a cada login: um banimento gravado por um site
vale no próximo login. Para derrubar quem já está online, use `kick`.

| coluna  | tipo    | conteúdo                                                 |
|---------|---------|----------------------------------------------------------|
| id      | INTEGER | chave (o número que aparece em `bans`)                   |
| kind    | TEXT    | `conta`, `ip` ou `hwid`                                  |
| value   | TEXT    | o nome da conta, o IP ou a identificação do computador   |
| account | TEXT    | a conta a partir da qual foi feito (`unban <conta>` usa) |
| reason  | TEXT    | motivo, mostrado ao jogador (pode ser vazio)             |
| created | INTEGER | quando foi feito (unix time)                             |
| until   | INTEGER | até quando vale (unix time); 0 = permanente              |

Vale o banimento ativo (`until = 0` ou `until` no futuro) que bater com a
conta (sem diferença de maiúsculas), o IP ou a identificação do computador
enviados nesse login. Para
tirar um banimento, apague a linha.

## Criar uma conta (como o pwserver faz)

```sql
BEGIN IMMEDIATE;
-- 1) id reaproveitável
SELECT userid FROM free_userids
 WHERE reusable = 1 AND userid NOT IN (SELECT userid FROM accounts)
 ORDER BY userid LIMIT 1;
--    achou: DELETE FROM free_userids WHERE userid = :id;
--    não achou: :id = next_userid de meta, e
--               UPDATE meta SET value = :id + 16 WHERE key = 'next_userid';
-- 2)
INSERT INTO accounts(userid, name, passkey, gm, created)
VALUES(:id, :name, lower(hex(md5(:name || :senha))), 0, strftime('%s','now'));
COMMIT;
```

O SQLite não tem `md5()`: calcule no site (PHP: `md5($name . $senha)`).

Apagar uma conta pelo site remove só o login: os personagens continuam no
banco do jogo. Para apagar tudo, use `account delete` no console do pwserver.
