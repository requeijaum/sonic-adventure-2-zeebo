# Saves de SA2 para o port Zeebo: o seu, Bucanero, GameFAQs

Medido em 08/12/2026. Codec e leitor: `tools/zeebo/sa2save.py`. Layout e cifra vêm do decomp
(`src/save/save.h`, `save.c:105-107`, `:1421-1450`); nada foi tirado de memória.

## 1. Formato (resolvido, validado)

- Arquivo principal `SONIC2___Snn`, 18 blocos = 9216 B: cabeçalho VMS 128 B + ícone 512 B (640 B), depois
  `struct save_data` de 8460 B cifrada por palavra (`w += 0x4E414E41; w ^= key; key += 0x4E414E41`,
  chave inicial `0x5A455441`), resto zero.
- Checksum = soma u32 dos bytes decifrados depois dos 4 primeiros. **Os 65 saves principais do Bucanero e o
  seu passam; a cifra volta a ser idêntica ao reciclar (round-trip), e o checksum refeito bate.**
- Offsets (struct com alinhamento SH-4, confirmados pelos dados): `stages` 108 (46 x 136 B), `cart` 6364,
  `kart` 6636, `boss totals` 6676, `chao emblems` 7084, `played` 7094, `flags` 7102 (512), `bits` 7614 (86 B =
  610 bits), `awards` 7700, tempos de download 7712.
- Diferenças em relação ao SA1: **8 drives x até 11 slots por drive** (`FILE_SELECT_SLOTS 11`, `src/system/menu_snapshot.h:49`;
  o arquivo é `SONIC2___S00`..`S10`, um por slot, 18 blocos cada), não "um SYS com 3 slots". Uma VMU de 200
  blocos comporta ~11 saves, ou 8 saves + o `ALF` do Chao (52 blocos).
- `SONIC2___ALF` (Chao, 52 blocos = 26.624 B) é arquivo à parte e **ainda não decodificado** (o decomp o trata
  em `modules/chao/`, não em `src/save/`).

## 1.1 Verificação independente: um save gravado pelo próprio jogo recompilado
O teste no Flycast (build `make dc-disc`, 08/12/2026) criou uma VMU nova (`MK-51117.A1.bin`, 128 KiB) com um único
`SONIC2___S01` de 18 blocos (182 livres). `sa2save.py` lê esse arquivo com **checksum válido**: progresso 1/0/0, 0 emblemas, 0 estágios com rank,
o estado de "jogo novo". Esse save não vem de nenhuma fonte externa: foi escrito pelo código de `src/save` do decomp compilado,
então confirma a cifra e o checksum também no sentido da escrita, não só da leitura dos 65 saves da comunidade.
Limite: é um save em estado inicial (o jogador entrou na primeira fase mas não fechou nada), então não exercita os campos de progresso.

## 2. O seu save (`~/RetroArch/saves/...[!].A1.bin`, 128 KiB)

Contém `SONIC2___S01` (18 blocos) e `SONIC2___ALF` (52 blocos), 130 blocos livres, checksum OK.
O `.A1.A1.bin.pre2018bak` tem os dois mesmos arquivos mais um `DREAMKEY.SY2`.

| campo | valor | leitura |
|---|---|---|
| história | Hero = **16**, Dark 0, Last 0 | "um passo além do mais longe": passos 0..15 vistos; no `hero_steps` (`src/system/sequence.c:49`) o 16º é o início de **Mission Street (Tails mech)** |
| estágios com rank | City Escape D, Wild Canyon C, Prison Lane C, Metal Harbor E, Green Forest C, Pumpkin Hill E | exatamente os 6 primeiros estágios do Hero na ordem; bate com o passo 16. Ranks 1..5 = E,D,C,B,A (`SAVE_RANK_TOP 5`) |
| emblemas | **6** | 1 por estágio rankeado (6 ranks); os 3 "versus" jogados (19, 20) não contam |
| versus | Sonic vs Shadow 1 e Tails vs Eggman 1 jogados 1x | confere com `hero_steps` (11 e 6) |
| vidas | 12 / 4 | |
| flags/bits | 16 flags, 11 bits | início de jogo |
| Chao emblems / kart / boss / awards | 0 / 0 / 0 / 0 | nada |
| criado | dia 13, 20:09:35 | `date` do `save_clear`; casa com o carimbo do ALF (13/11/2019 20:54) |
| tempo | 288.614 passos de `save_count_time` | **1h20min10s**: `STEPS_PER_SECOND 60` (`game_state.h:47`) e a tela de arquivos divide `play_time` por `STEPS_PER_HOUR`/`STEPS_PER_MINUTE` (`file_select.c:584-588`) |

É um **save novo de início de Hero**: nada de endgame para preservar. O `ALF` tem 52 blocos (Chao Garden existente);
não sei o que há dentro porque ainda não está decodificado.

## 3. Bucanero (`bucanero/dreamcast-saves/sonic2`, clone esparso em `~/projects/sa2-zeebo-stuff/vmu-bucanero-sa2/repo`)

134 entradas (VMI + VMS): **65 saves principais, 24 Chao `ALF`, 24 temas (`T01`..), 8 downloads `D??`, 13 outros**
(minigames/editores de Chao `VM?`, 3 KB a 64 KB). **Os 65 principais passam no checksum.** Índice completo:
`docs/zeebo/sa2-bucanero-index.json` (id, nome real do `.vmi`, progresso, emblemas, ranks, flags). As descrições do
site seguem pouco confiáveis; classifiquei pelos dados.

Camadas de progresso encontradas (progresso Hero/Dark/Last, emblemas máx. 180 = `SAVE_EMBLEMS` do decomp):

| camada | exemplo (id) | prog | emblemas | A | flags | prêmios |
|---|---|---|---:|---:|---:|---:|
| save novo | `00002966` | 1/0/0 | 0 | 0 | 9 | 0 |
| início Hero | `v35526` | 5/11/0 | 6 | 0 | 15 | 0 |
| meio Hero | `v48826` | 18/18/0 | 14 | 0 | 23 | 0 |
| Hero zerado | `00002673` | 45/18/0 | 32 | 1 | 26 | 1 |
| Hero+Dark zerados | `00002769` | 45/43/1 | 46 | 4 | 38 | 2 |
| tudo zerado, parcial | `v89047` | 45/43/7 | 100 | 20 | 63 | 3 |
| tudo, quase 100% | `v18166` | 45/43/7 | 149 | 113 | 64 | 6 |
| **100% (180 emblemas)** | **`00001915`** | 45/43/7 | **180** | **145** | **73** | **12** |

Há **29 saves com 180 emblemas e 12 prêmios**; o de `flags` mais alto (73: `00001915` e `v28090`) é o candidato a "tudo
aberto". Os outros têm 54 a 70 flags (54, 55, 56, 57, 58, 69, 70), então "180 emblemas" não é igual a "tudo desbloqueado". Quais flags faltam nos de 54-57 **não foi
decodificado** (a numeração das flags de SA2 só está parcialmente comentada no decomp). Um dos 65 (`00000112`) tem 9728 B (19 blocos; o `.vmi` também diz 9728): os 512 B a mais são **todos zero** (conferido) e o checksum passa; é só preenchimento de outra ferramenta. Em todos os saves (esse e os de 9216 B) há 64 bytes não nulos entre o fim dos dados (640+8460 = 9100) e 9216 que não decodifiquei; o leitor os ignora.

## 4. GameFAQs

A página tem **2 entradas de wdg8 (2001)**: `9 KB` (= um `S01`, 9216 B) e `26 KB` (= um `ALF`, 26624 B), em DCI e VMS.
O site bloqueia `curl`/`web_extract` a partir daqui (a página volta com 5 KB sem links), então **não consegui baixar nem
verificar**. Pelo tamanho, são um save principal e um Chao Garden. Se quiser incluí-los, baixe os dois VMS e passe para
`sa2save.py` (valida o checksum em um comando).

## 5. Dá para injetar em vários VMUs como no SA1? Sim, com duas diferenças

O modelo do port do SA1 (`zshinobi.c`: um arquivo de cartão por drive, 8 drives = porta*2+slot, `vmu_build.py` a partir de
um JSON) se aplica ao SA2 sem mudança de ideia, porque o SA2 também varre os 8 drives (`card_check`, `src/save/card.c:1199`,
com `CARD_DRIVES 8`). O que muda:

1. **Mais de um save por cartão.** O SA2 guarda cada save como arquivo próprio (`S00..S10`). Um cartão do port pode então
   conter um mini-catálogo (ex.: save novo + início + meio + Hero zerado + 100%) em vez de 1 save por drive. Os 8 drives dão
   outras combinações (ex.: um 100% com Chao, outro só com o `ALF` do usuário, etc.).
2. **Nome do arquivo.** O nome real vem do `.vmi`, mas varia (`S01`, `S02`, `S10`...); no cartão dá para renomear para o slot
   desejado: o jogo monta o nome com `SONIC2___S%02d` (`save.c:435`) e valida o conteúdo por checksum e idiomas (`save_read`); não
   achei checagem do nome interno do VMS. **Não verificado em execução:** `save_check` devolve `SAVE_NOT_OURS` quando o `date`
   do arquivo difere de `game_state.save_date`, caminho que roda ao *gravar* por cima de um slot; importar dos saves do Bucanero
   para ler deve funcionar, mas gravar por cima de um slot importado é o primeiro teste a fazer.
3. **ID do console.** `save_data.console_id` (offset 19, 6 B) é só **gravado** (`syCfgGetIndividualID`, `save.c:277` e `:1483`); busquei
   `console_id` em `src/` e `modules/` e **nenhuma leitura de save o compara** (só a rotina de registro do Chao Kinder usa o campo
   de outra estrutura). Logo não há motivo, pelo código, para recusar um save de outro console; o port do SA2 continua precisando
   de `syCfgGetIndividualID` definido (no SA1 era um stub).

Dependência: nada disso roda ainda, pois o port do SA2 (shims de `buInit`/`buLoadFile`/`buSaveFile`, cartão multi-drive)
não existe. O que está pronto agora é o lado dos dados: codec, validador, índice dos 65 saves e plano de cartões.

## 6. Cartões propostos (não construídos)

| drive | conteúdo | para testar |
|---|---|---|
| A1 | o seu save (`S01`) + o seu `ALF` | caminho principal / save real |
| B1 | `00002966` (novo) + `v35526` (início) | tela de arquivos com 2 saves |
| C1 | `v48826` (meio Hero) + `00002673` (Hero zerado) + `00002769` (Hero+Dark) | progressão de história |
| D1 | `00001915` (100%) | todos os desbloqueios, 180 emblemas |
| A2 | `v89047` (100 emblemas) + o `ALF` do Bucanero com Chao máximo (a escolher) | Chao Garden |
| B2..D2 | vazios | tela de cartão com poucos drives |

Pendente para construir: (a) decodificar `ALF` o bastante para escolher Chao por dados; (b) escrever o `vmu_build` do SA2
(a ferramenta do SA1 monta cartão `VMU1` do Zeebo, formato que o port do SA2 pode reaproveitar); (c) o shim de cartão
multi-drive do port do SA2.
