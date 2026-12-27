# Relatório da fatia 8: O mapa em 2D, com os atributos de cada célula, o personagem e os objetos em volta

## Resumo para o dono

O `MuClient --authoring --map` mostra um mapa do MU visto de cima, como numa planta: cada célula na cor do que ela é (zona segura, sem passagem, água e outras), com zoom, arrasto e um painel que diz tudo da célula clicada. Entrando num OpenMU, ou reproduzindo uma gravação, ele mostra também o seu personagem e quem está em volta. Os dados vêm dos `.att` da sua instalação, que o `muimport` agora lê e converte: as 59 grades da sua pasta já estão no seu cache, sem nenhuma falha, e todos os números bateram com os da central.

É a primeira das duas fatias que terminam o M2. Andar com o clique fica para a fatia 9, e a camada "só o cliente anda" do mapa já mostra as células onde o servidor recusaria o passo.

**As suas decisões durante a fatia:** as 10 da spec, em 2026-12-23; o que conta como cópia de uma função (T03); um número comum na lista de exceções (T04); a trava do "outro jogo" (T11); a imagem de prova e o guia visual (T24); os números do CA-19 e os seis mapas com o número de outra pasta (T25); e o traço da direção de quem andou, com a imagem de prova nova (na revisão). Fora do escopo, você pediu o `verify` mais rápido ([P-0060](../../docs/PROPOSALS.md)) e a conferência dos testes em paralelo ([P-0061](../../docs/PROPOSALS.md)). As palavras de cada uma estão nas [decisões do dono](tasks.md#decisões-do-dono). Nenhum ponto espera a sua decisão antes do teste.

## Critérios de aceitação

As provas automáticas rodam em todo `py scripts/dev.py verify` e na CI, menos as do CA-19, que precisam dos arquivos do jogo, e a do servidor de teste. Cada etiqueta `[0008-CA-xx]` marca um teste ligado ao critério. As sabotagens são as mudanças de propósito que fizeram cada teste falhar antes do commit (P-0034), descritas no commit de cada tarefa.

| CA | Prova | Resultado |
|---|---|---|
| CA-01 | 5 testes com a etiqueta `[0008-CA-01]` em `muimport_tests` (o relatório com todas as partes, byte a byte, os resumos e os textos comuns), mais os que já fixavam os textos, sem mudar nenhum esperado na T01 (`3fd8729`) e na T02 (`9b52508`) | passou |
| CA-02 | 13 testes com a etiqueta `[0008-CA-02]` em `scripts/checks/tests/test_cpp_rules_check.py`, e a checagem passando no repositório sem exceção. 11 sabotagens (T03, `e0d95bc`) | passou |
| CA-03 | 14 testes com a etiqueta `[0008-CA-03]` em `scripts/checks/tests/test_terms_check.py`, e a checagem passando com as três linhas da lista de exceções. 15 sabotagens (T04, `24378df`) | passou |
| CA-04 | 13 testes com a etiqueta `[0008-CA-04]` em `scripts/checks/tests/test_architecture_check.py`, um por recusa e um módulo novo com áreas. 28 sabotagens (T05, `5a6d4a0`) | passou |
| CA-05 | 9 testes com a etiqueta `[0008-CA-05]` em `nexum_assets_tests` (os 58 bytes fixos, conferidos à parte em Python, a ida e a volta, a origem e cada recusa) e 1 em `nexum_assets_allocation_tests`, mais as 15 sementes do `nexum_assets_cell_field`. 15 sabotagens (T06, `c82af78`) | passou nos 3 sistemas |
| CA-06 | 5 testes com a etiqueta `[0008-CA-06]` em `nexum_assets_tests`, com os índices das fatias 3 e 7 lidos iguais, e 1 em `muonline_tests` (o visualizador só com os modelos). 11 sabotagens (T07, `0494b2e`) | passou |
| CA-07 | 11 testes com a etiqueta `[0008-CA-07]` em `muimport_tests` (os vetores e os dois arquivos sintéticos da central, com os SHA-256 dela, cada recusa e cada aviso) e as 16 sementes do `muimport_att`. 24 sabotagens (T08, `b135bf3`) | passou |
| CA-08 | 16 testes com a etiqueta `[0008-CA-08]` em `muimport_tests`: o `check`, o `import`, o cache da fatia 7, a segunda importação sem regravar, a interrupção e as contagens. 28 sabotagens na T09 (`cc2d4f6`) | passou |
| CA-09 | 6 testes com a etiqueta `[0008-CA-09]` em `muimport_tests`, com o relatório gravado, byte a byte. 30 sabotagens na T10 (`3d24c24`) | passou |
| CA-10 | 15 testes com a etiqueta `[0008-CA-10]`: 9 em `nexum_gridrpg_tests`, 1 em `other_game_tests` e 5 em `muonline_tests` (os 14 valores e as pastas do plano). 26 sabotagens na T11 (`aaffd2a`) e 43 na T12 (`55aeabd`), que cobrem também as contagens do CA-08 e do CA-09 | passou |
| CA-11 | 13 testes com a etiqueta `[0008-CA-11]`: 12 em `nexum_authoring_tests` (as proporções, o centro e um arquivo de antes, igual byte a byte) e 1 em `muonline_tests` (as duas ferramentas na mesma pasta). 36 sabotagens na T14 (`edf1a1d`) e 13 na T15 (`93d62b5`) | passou |
| CA-12 | 29 testes com a etiqueta `[0008-CA-12]`: 3 em `nexum_render_tests`, em cada backend, e 26 em `muonline_tests`, com cliques de mentira. 14 sabotagens na T13 (`e177583`), das quais 13 fazem o teste falhar e uma não muda nada na tela, e 35 na T17 (`214d82f`) | passou |
| CA-13 | 40 testes com a etiqueta `[0008-CA-13]` em `muonline_tests` (a lista, a abertura no worker, cada cache com problema, as camadas, a escolha e o Inspetor). Sabotagens: 20 na T16 (`de29f00`), 29 na T18 (`7af3bd9`) e 46 na T19 (`a1da966`) | passou |
| CA-14 | 47 testes com a etiqueta `[0008-CA-14]` em `muonline_tests`, com a gravação de referência e eventos escritos no teste. 55 sabotagens na T20 (`d1d360e`), e as da revisão (I-1 e I-2) | passou |
| CA-15 | 24 testes com a etiqueta `[0008-CA-15]` em `muonline_tests` e os testes do programa inteiro, entre eles o `muclient_map_tool_opens_a_map` e o `muclient_map_tool_replays_the_reference_recording`, com todos os ticks e pontos de controle. Sabotagens: 33 na T21 (`cc8d55b`), 40 na T22 (`120b67b`) e 4 na T26 (`b0fd035`) | passou |
| CA-16 | 1 teste com a etiqueta `[0008-CA-16]` em `muonline_frame_allocation_tests`: 1.000 quadros do `MapApp` de verdade, com um replay em andamento e os cinco painéis abertos, sem pedir memória, no Vulkan e, na segunda rodada, no Direct3D 12. 27 sabotagens (T23, `8be37e2`). O envio do quadro à janela ficou fora da conta, com o motivo no [plano](plan.md#testes) | passou |
| CA-17 | a cena `visual_proof_0008_map_tool` e 7 testes com a etiqueta `[0008-CA-17]` em `muonline_tests`. 20 sabotagens (T24, `99ab496`). Veja a [Prova visual](#prova-visual) | passou nos 3 sistemas |
| CA-18 | as sementes dos dois alvos novos rodam como teste nos 3 sistemas, a CI roda cada alvo por 60 segundos, e as duas rodadas de 1 hora terminaram sem falha, conferidas no registro de cada job. Veja "A hora de fuzzing (CA-18)", abaixo | passou |
| CA-19 | os 3 testes com a etiqueta `[0008-CA-19]` do `muimport_real_data_tests`, com a sua pasta: na T25 (`4d9c283`) e de novo neste fechamento. 47 valores esperados trocados de propósito, cada um pego. Sem a variável `NEXUM_REAL_DATA`, ele aparece como pulado | passou no seu computador; pulado no `verify` e na CI, e pulado não conta como passado |
| CA-20 | verificação manual minha, na T25 (`4d9c283`) e na T26 (`8157643`), com parte dela repetida neste fechamento, em "A importação (CA-20)" e "Os 10 minutos no OpenMU (CA-20)", abaixo; e o `openmu_muclient_map_tool`, que passou com o servidor no ar na T26 e na revisão | confirmado |
| CA-21 | verificação manual minha neste fechamento, em "Os documentos (CA-21)", abaixo | confirmado |

### A hora de fuzzing (CA-18)

Cada alvo roda 1 hora com o libFuzzer e os sanitizers, no Linux com Clang, numa máquina do GitHub. Conferi neste fechamento o registro dos 10 jobs: cada um diz o tempo e as entradas testadas, e nenhum tem erro.

| Alvo | Tempo | Entradas testadas | Memória (MB) |
|---|---|---|---|
| [`muimport_att`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596277) (novo) | 3.602 s | 21.637 | 394 |
| [`nexum_assets_cell_field`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596323) (novo) | 3.601 s | 77.574.868 | 485 |
| [`nexum_assets_cache_index`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596313) | 3.601 s | 15.154.190 | 515 |
| [`muimport_ozb`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596273) | 3.602 s | 11.837 | 346 |
| [`muimport_ozt`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596278) | 3.601 s | 6.274.487 | 439 |
| [`muimport_ozj`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596220) | 3.601 s | 16.582.992 | 384 |
| [`muimport_tables`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596305) | 3.601 s | 5.967.188 | 508 |
| [`muimport_audio`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596340) | 3.601 s | 3.245.959 | 432 |
| [`muimport_model`](https://github.com/ecologycrw/nexum/actions/runs/51656925854/job/159677596322) | 3.601 s | 1.383.723 | 533 |
| [`nexum_authoring_layout`](https://github.com/ecologycrw/nexum/actions/runs/51685197360/job/159771508459) (2ª rodada) | 3.601 s | 832.280 | 293 |

- **A 1ª rodada,** a [51656925854](https://github.com/ecologycrw/nexum/actions/runs/51656925854), testou o commit `d45fc5e` em 2026-12-24, com os 9 leitores que o CA-18 pede. Nenhum leitor mudou depois dela.
- **A 2ª,** a [51685197360](https://github.com/ecologycrw/nexum/actions/runs/51685197360), testou o `bdca6aa`, só com o `nexum_authoring_layout`. O CA-18 não o pede: a leitura da arrumação não mudou. A revisão o pediu porque o alvo também desenha as ferramentas, e esse desenho mudou na T14.
- **O `muimport_att` e o `muimport_ozb` testaram poucas entradas** porque convertem, gravam e leem de novo um mapa inteiro a cada entrada válida. Os dois rodaram a hora toda.
- **Os 60 segundos da CI,** na execução [51685198954](https://github.com/ecologycrw/nexum/actions/runs/51685198954): 811 entradas no `muimport_att` e 1.624.763 no `nexum_assets_cell_field`, sem falha.

### Os arquivos reais (CA-19)

Neste fechamento, em 2026-12-24, o `muimport_real_data_tests` passou com a sua pasta, em 81 segundos. Ele confere, arquivo por arquivo, contra a medição da central:

- **as 59 grades** convertidas sem falha, 47 com 2 bytes por célula e 12 com 1, com o caminho e o tamanho de cada uma;
- **as 5 células de controle,** certas, e a quantidade de células com o byte alto em cada arquivo que as tem, 8 ao todo;
- **os 15 avisos** esperados, com o texto de cada um.

A spec dizia 60, com 51 e 9. A T25 achou a diferença e parou: a central tinha contado com um filtro que diferenciava maiúsculas de minúsculas. Pela sua decisão, ela mediu de novo, e a spec foi corrigida. O `muonline_real_cache_tests`, da fatia 6, também passou com o seu cache de hoje.

### A importação (CA-20)

Na T25, por cima do seu `cache\mu`, com a saída completa no commit `4d9c283`, sem o caminho da pasta. As duas importações terminaram com 0, e a instalação ficou igual, pela impressão digital dela no começo e no fim:

| Importação | Tempo | O que se viu |
|---|---|---|
| a primeira | 228 s | 59 grades convertidas e 14.003 resultados reaproveitados; dos 12.874 que o cache já tinha, nenhum foi tocado |
| a segunda | 204 s | nada convertido, 14.062 reaproveitados; só o índice, igual byte a byte, e o relatório foram regravados |

Contra o report da fatia 7, só mudaram os atributos e os totais: os modelos, as texturas, as 13 recusas, as 48 alturas, as 97 tabelas e os 958 áudios são os mesmos. Os avisos foram de 221 para 236, com os 15 dos atributos. As linhas principais da segunda importação, copiadas, que são as que o seu teste mostra:

```text
muimport import: 14062 files opened, 893 not opened, 0 links and other entries not followed
Outcomes, by extension:
  att: 59 converted, 0 checked, 0 another content, 0 refused as the original game refuses them, 0 failed
  in all: 12933 converted, 1055 checked, 61 another content, 13 refused as the original game refuses them, 0 failed
  converted in this import: 0
  kept from the previous import, without converting them again: 14062
  results of the previous import removed: 0
Warnings: 236, in 223 files. The whole report lists them.
The attributes of the maps, by bytes per cell:
  1 byte per cell: 0 converted in this import, 12 kept from the previous import, 0 failed
  2 bytes per cell: 0 converted in this import, 47 kept from the previous import, 0 failed
  in all: 0 converted in this import, 59 kept from the previous import, 0 failed
The cache has 1200485011 bytes (1144.8 MiB).
```

Neste fechamento eu não importei de novo: o cache é seu, e o código do `muimport` é o mesmo da T25. Depois dela, só mudaram comentários e a ordem de um `#include`.

### Os 10 minutos no OpenMU (CA-20)

Na T26, com o OpenMU 0.10.1 local, a conta `test0` e o seu cache, a ferramenta ficou os 10 minutos no mundo e terminou sozinha com 0, sem queda e sem nenhum aviso ou erro no cliente:

```text
session: the character is on the map 0 at (133, 122)
world: the NPC or monster of type 226 (0x020F) came into view at (122, 110)
world: the NPC or monster of type 255 (0x020C) came into view at (123, 135)
world: the NPC or monster of type 371 (0x0216) came into view at (130, 126)
world: the NPC or monster of type 257 (0x0212) came into view at (130, 128)
world: the NPC or monster of type 240 (0x0201) came into view at (146, 110)
map: the map attributes/world1/terrain1.nxcells is open, with 256 x 256 cells
client: stayed in the world as long as --world-seconds asked
client: the session ends: 600 s in the world, pings sent: 30, objects in view: 6
```

- **O mapa e os objetos:** o de Lorencia abriu sozinho, com o personagem no meio e os cinco NPCs nas células do log. O personagem foi conferido também pelo endereço de estado do próprio servidor, e quatro dos cinco NPCs, pelos dados do OpenMU. O quinto está em outra célula nesses dados, que são de outro commit, e na mesma célula na gravação de referência.
- **Os tempos de quadro,** nos 120 relatórios de 5 segundos (35.960 quadros, no Vulkan, num monitor de 60 Hz), que contei de novo no log neste fechamento: **16,7 ms de média,** e o pior 1% de **17,1 a 18,6 ms** em 118 relatórios. Nos outros dois, ele foi de 24,6 e de 150,1 ms, quando alguém trocou de janela. O corpo do commit `8157643` diz "de 17,1 a 18,2", e está errado.
- **O log do servidor** não tinha nenhum aviso nem erro. Ele não diz a posição de ninguém.

**Neste fechamento,** com o código final, repeti uma sessão curta, de 40 segundos, gravada e depois reproduzida sem o servidor: a mesma média de 16,7 ms, e o replay conferiu cada tick e ponto de controle. O ponto de entrada varia: desta vez foi (142, 122), com três NPCs em volta. Numa das duas vezes em que subi o servidor, li no log dele um erro do próprio OpenMU ao começar, na parte do Castle Siege, antes de qualquer cliente entrar. Na outra, o meu filtro acusou duas linhas, e eu desliguei o servidor sem as ler. Nenhum dos dois atrapalhou a sessão.

### Os documentos (CA-21)

Conferidos neste fechamento contra o código: um roteiro procurou no código cada nome que a fatia escreveu nas páginas, e li o que a revisão mudou depois da T28. Nada precisou de correção.

- **o [ADR 0053](../../docs/adr/0053-areas-declaradas-e-vigiadas.md) e o [ADR 0054](../../docs/adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md),** com as linhas deles no [índice](../../docs/adr/README.md);
- **a [ARCHITECTURE](../../docs/ARCHITECTURE.md) e a [CONVENTIONS](../../docs/CONVENTIONS.md),** com as três checagens, as áreas e a linha "Como é agora" na fatia 8;
- **as páginas [Assets](../../docs/modules/assets.md), [Authoring](../../docs/modules/authoring.md), [Render](../../docs/modules/render.md), [MuImport](../../docs/modules/muimport.md), [MU: Assets](../../docs/modules/mu-assets.md) e [MU: World](../../docs/modules/mu-world.md),** e as novas [Kit: Grid](../../docs/modules/kit-grid.md) e [MU: MapTool](../../docs/modules/mu-maptool.md);
- **o [guia de desenvolvimento](../../docs/setup/DEV.md),** o **[glossário](../../docs/GLOSSARY.md)** e o **[TECH_DEBT](../../docs/TECH_DEBT.md),** com o TD-0035 no M4 e os itens novos, cada um com destino;
- **as [propostas](../../docs/PROPOSALS.md),** com o resultado da P-0037, da P-0053, da P-0054, da P-0055, da P-0056 e da P-0057.

O ROADMAP ainda diz "a escrever" dos dois ADRs: ele só muda com a sua aprovação, e as frases novas estão prontas para a `/retrospectiva`.

### O `verify` do fechamento

Rodado em 2026-12-24, no Windows, com `py scripts/dev.py verify`, sobre o código final e os documentos do fechamento: tudo passou, com o código 0. Os tempos de cada passo estão na descrição do [PR #24](https://github.com/ecologycrw/nexum/pull/24).

| Passo | Resultado |
|---|---|
| Formatação | OK |
| Build e testes (MSVC) | 150 passaram e 8 foram pulados, de 158 |
| Build e testes com sanitizers | 151 passaram e 8 foram pulados, de 159 |
| Build de jogador e testes | 69 passaram e 4 foram pulados, de 73 |
| Análise estática | nenhum problema |
| Checagens do repositório | OK: `docs`, `structure`, `architecture`, `cpp-rules`, `cmake-scripts`, `terms` e `timed-tests` |
| Testes das checagens e dos hooks | OK |

**Esta é a segunda rodada: a primeira falhou.** Nela, o `nexum_platform_tests` com sanitizers ficou parado até o limite de 300 segundos. O código que ele testa não mudou nesta fatia, ele tinha passado minutos antes no build comum, e depois passou 31 vezes seguidas sozinho. Não achei a causa, porque a saída não diz em qual caso ele parou: é a [P-0068](../../docs/PROPOSALS.md).

Os testes pulados não contam como aprovados. São o `muonline_real_cache_tests` e o `muimport_real_data_tests`, que só rodam com os arquivos do jogo (os dois passaram à parte, acima); o `nexum_platform_link_tests` e o `muimport_link_tests`, porque a conta deste Windows não cria links simbólicos (a CI os roda); e os quatro testes `openmu_*`, que precisam do servidor de teste ligado. Esses quatro passaram na revisão, depois da última mudança do código (`9464d01`).

**A CI:** a execução [51693722542](https://github.com/ecologycrw/nexum/actions/runs/51693722542), do commit `3e1755b`, tem todo o código da fatia e as correções da revisão, e é a primeira que compara a imagem de prova nova. Ela ficou verde nos 10 checks, nos 3 sistemas. Depois dela, só os documentos mudaram. O envio do fechamento pede todos os checks de novo, e o resultado final é o que aparece no [PR #24](https://github.com/ecologycrw/nexum/pull/24).

## Paridade

A fatia não mede um nível novo. Ela prepara o **P1 (comportamento)** da fatia 9: a grade convertida é a que o original lê, conferida pelos vetores da central (CA-07) e pelas medições dela nos 59 arquivos reais (CA-19), e as duas regras de andar são as que a central descreveu (CA-10). O **P0 (protocolo)** não mudou: o replay da gravação de referência continua conferindo tudo, também na ferramenta do mapa (CA-15).

## Prova visual

A ferramenta do mapa é uma tela de depuração, sem imagem do original para comparar. A cena é a `visual_proof_0008_map_tool`, em 1280 × 768: um mapa de 45 × 41 feito no código, com os cinco painéis.

A imagem desta seção é a `0008-map-tool.png`, a aprovada na fatia 8. Na T21 da fatia 9, a `0009-map-tool.png` tomou o lugar dela, e o arquivo saiu da pasta das imagens aprovadas. A antiga continua no histórico do Git, [no commit em que a fatia 8 entrou na `main`](https://github.com/ecologycrw/nexum/blob/af00acaa9e0a389021b21c566655e8dec153b7f6/tests/visual/approved/0008-map-tool.png).

- **A aprovação:** você aprovou a primeira versão na T24 e copiou a imagem. Na revisão, escolheu tirar o traço da direção de quem andou, viu a comparação ampliada e copiou a imagem nova, que é a que vale (SHA-256 `6f71aaea…523af9e`). A diferença são 60 pixels, só no "Monstro andando".
- **Os números:** gerada de novo neste fechamento, a imagem sai igual à aprovada, byte a byte: `approved: 983040 pixels, the largest difference is 0 of the 1 allowed`. Nenhum pixel pode passar da tolerância, e a CI também a aceitou no Linux, no Windows e no macOS.
- **O que eu vi agora, na imagem aberta:** o "F" de pé e sem espelhar; as células nítidas; as sete cores do mapa iguais às do painel Camadas; o personagem no meio, o outro jogador na água, o monstro parado no "F", com o traço para baixo, e o que andou com a linha desde o roxo e sem o traço; e os textos inteiros. Três revisores a abriram também, sem achado.
- **A fluidez,** no seu computador: 16,7 ms de média e o pior 1% de 17,1 a 18,6 ms, em "Os 10 minutos no OpenMU (CA-20)", acima.

**O que ficou ruim,** na cena e no programa de verdade:

- **os NPCs aparecem só pelo número,** como "tipo 255", porque o arquivo de dados do Nexum só tem os 20 monstros do M1;
- **há um engasgo ao trocar de janela:** o maior quadro dos 10 minutos levou 255,7 ms, nessa hora;
- **os motivos dos problemas aparecem em inglês** no meio da frase em português, como em todos os painéis;
- **quando um replay termina, o Em volta só diz "terminou":** que tudo foi conferido, só o terminal mostra;
- a marca do personagem cobre quase toda a célula dele, e da moldura da escolha só aparecem os cantos;
- o traço do monstro parado é fraco sobre o "F", porque os dois são vermelhos, e as linhas da grade continuam fracas sobre o roxo;
- com o chão desligado, a cor de "sem chão" quase some no fundo escuro do painel (vista na T18, antes de a cor mudar de tom);
- num zoom quebrado, algumas células têm um pixel a mais que as vizinhas;
- a última linha de uma lista cheia aparece pela metade, a coluna da esquerda está larga para a lista de mapas, e os textos longos do Inspetor quebram em duas ou três linhas;
- numa sessão, a lista de mapas aparece cerca de 2 segundos depois do mapa, porque o índice inteiro é lido em segundo plano.

As cenas aprovadas das outras fatias não mudaram.

## Sala limpa

A fatia implementa comportamento do MU na leitura do `.att` (T08 e T09), nas regras de andar e nas pastas (T12), nas direções (T20) e nos números do teste dos arquivos reais (T25). A checklist foi conferida para essas tarefas, contra o plano, os commits e a comparação com a `main`, e os revisores compararam cada constante com as specs da central.

- [x] Escrito a partir de specs e achados da central, listados no [plano](plan.md#fontes-da-central-usadas), e não do código do MuMain: os atributos, da `atributos-de-terreno-att.md`; as regras de andar, dela e da `protocolo-106-3-m2.md` (§8.2); as pastas, da `heightmap-ozb.md`; as direções, da `protocolo-106-3-m2.md` (§8.1); e os achados delas.
- [x] Nenhum código do MuMain aberto durante a escrita. O hook `guard-central` bloqueia a pasta `Client/` da central.
- [x] Nenhum nome de variável, comentário ou estrutura copiado do MuMain. Os nomes dos arquivos (`EncTerrain`, `World1`) são os do jogo, que a central descreve e que o [WORKFLOW](../../docs/WORKFLOW.md#sala-limpa) permite.
- [x] Constantes numéricas com a fonte citada numa spec: os tamanhos, a cifra, o Xor3, os bits, o limiar 2, as células de controle, as pastas e as direções estão nos quadros do plano, com a seção da central. São do Nexum, e estão escritos como tal, os lados de até 4.096 da grade, o limite de 512 marcas, o de 32 bits no número de um mapa, as cores e a distância em passos.
- [x] Código ou XML do OpenMU com o aviso da licença MIT: nenhum foi usado nesta fatia. Os dados dele só serviram para conferir, na T26, a célula dos NPCs.
- [x] Nenhum asset do MuMain no commit: nenhum arquivo original e nenhuma grade convertida estão entre os arquivos que a fatia mudou. A única imagem nova é a da cena de prova, de conteúdo próprio. O caminho da sua pasta não está em nenhum arquivo do projeto.
- [x] Lacunas levadas à central antes de implementar: a diferença entre 60 e 59 (T25) parou a tarefa até a medição nova, e nenhum número foi mudado por adivinhação.

**A linha vermelha (INV-03):** a grade de células da engine e a grade do Kit não sabem o que cada número significa. As duas regras de andar chegam ao Kit como dados, e o "outro jogo" dos testes usa a mesma grade com outra regra.

## O que você deve testar

No Windows, com um terminal do PowerShell aberto na pasta do Nexum, na branch `fatia/0008-mapa-em-2d`. Leva cerca de 20 minutos. Este passo a passo vale no lugar do da spec, que ficou velho em três pontos (veja "Desvios do plano"). Eu rodei antes os passos 1, 3, 4, 5 e 6, com a arrumação das janelas numa pasta separada e o programa fechando sozinho, sem clicar em nada; o passo 2, conferi pela saída gravada na T25. As mensagens do terminal são em inglês.

1. **Compile o programa.** No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

   - **Se aparecer `FAILED`:** feche qualquer janela do `MuClient` aberta e rode de novo. Se repetir, me mande as últimas linhas.

2. **Importe a sua pasta de novo.** Troque `CAMINHO_DA_PASTA` pelo caminho da pasta `Data` que você liberou, mantenha as aspas e não ponha esse caminho em nenhum arquivo do projeto. Leva **de 3 a 4 minutos**, e o terminal fica parado quase o tempo todo: o programa não travou.

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
   ```

   As 59 grades já estão no seu cache desde a T25. Por isso, o resumo do fim fala delas em dois lugares, e os dois estão certos:

   - em "Outcomes, by extension:", `att: 59 converted, 0 checked, 0 another content, 0 refused as the original game refuses them, 0 failed`. Esta conta diz o que cada arquivo **é** no cache;
   - em "The attributes of the maps, by bytes per cell:", `in all: 0 converted in this import, 59 kept from the previous import, 0 failed`. Esta diz o que foi feito **agora**: nada, porque tudo foi reaproveitado.

   Aparece também `converted in this import: 0`. O que importa é o `0 failed`.

   - **Se disser que a pasta não existe:** confira o caminho e as aspas.
   - **Se algum número sair diferente, ou se aparecer um `failed` maior que 0:** me diga a linha, sem o caminho da pasta.

3. **Abra o mapa, sem servidor:**

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu
   ```

   - O mapa de Lorencia abre sozinho, e a lista "Mapas", à esquerda, fica com 59 mapas, com o "World1, grade 1" marcado.
   - Aproxime e afaste com a roda do mouse, e arraste o mapa.
   - Passe o ponteiro pelas células e leia a linha embaixo do mapa. Clique numa célula: ela ganha uma moldura, e o "Inspetor", à direita, diz os atributos e o que cada regra diz.
   - Em "Camadas", desligue e ligue as cores.
   - Em "Mapas", clique em "World19, grade 19" e ligue "só o cliente anda" em "Camadas": o número ao lado é **799**, e as células aparecem em verde-limão. Em Lorencia, é só 1.
   - Arraste um painel para outro lugar, feche com `Esc` e rode o mesmo comando de novo: o painel continua onde você deixou.
   - **Se o centro ficar vazio e "Mapas" disser que não há mapas:** confira se o comando foi rodado na pasta do Nexum e se o passo 2 terminou.

4. **Ligue o servidor de teste.** Abra antes o Docker Desktop e espere ele dizer que está pronto. A imagem já está no seu computador, então nada é baixado:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml up -d
   ```

   No fim, aparece `Container nexum-openmu-test Started`. Espere uns 10 segundos.

   - **Se disser `failed to connect to the docker API`:** o Docker Desktop ainda não abriu. Espere e rode de novo.
   - **Se disser que uma porta já está em uso:** o servidor do laboratório da central deve estar ligado. Desligue-o e rode de novo.

5. **Entre no mundo com o mapa aberto, gravando a sessão.** Quando o terminal pedir `Password of the account test0:`, digite `test0` (nada aparece enquanto você digita) e tecle Enter:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0 --record build\mapa.mucap
   ```

   - O mapa de Lorencia abre sozinho, com o seu personagem no meio (a marca amarela), e "Em volta", à direita, diz "Sessão: no mundo".
   - Em volta há **de 3 a 5 NPCs parados,** conforme o ponto em que você entra. Eles aparecem só pelo número, como "tipo 371". Clique num deles na lista: o mapa vai até ele, e o Inspetor mostra os dados.
   - **Ninguém anda sozinho ali.** A spec dizia que os monstros mudam de lugar, mas na praça de Lorencia só há NPCs, e o seu personagem só anda na fatia 9. Para ver alguém andar, entre com o cliente do MuMain na conta `test1` e ande perto: a marca do outro jogador (azul-clara) pula para o destino, com uma linha de onde ele veio e **sem o traço da direção,** e fica assim até a fatia 9. Quando ele se afasta, some do mapa. Esta parte é opcional.
   - Trocar de janela pode dar um engasgo de um instante: é conhecido.
   - Feche com `Esc`. No terminal, uma das últimas linhas é `wrote the recording to build\mapa.mucap`.
   - **Se "Em volta" disser "Sessão: falhou":** a senha saiu errada ou o servidor ainda não estava pronto. Feche, espere uns segundos e rode de novo.

6. **Desligue o servidor e veja a mesma sessão de novo, sem ele.** Primeiro:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml down
   ```

   No fim, a rede `nexum-openmu-test_default` aparece como `Removed`. Depois:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --replay build\mapa.mucap
   ```

   - O mapa mostra o mesmo que você viu, no mesmo tempo que a sessão durou.
   - **Espere "Em volta" dizer "Sessão: terminou"** e só então feche com `Esc`. O terminal mostra `every tick and checkpoint matched`: a gravação foi reproduzida igual.
   - **Se você fechar antes do fim,** o terminal diz `the replay stopped before the end of the recording`. Não é um defeito: rode de novo e espere.

7. **No [PR #24](https://github.com/ecologycrw/nexum/pull/24),** confira que os 10 checks estão verdes. Abra o check `pr-summary` e, nele, a página "Summary" da execução, com o "Resumo de segurança do PR":

   - ele lista **20 arquivos** em "Travas alteradas", também depois da retrospectiva, que só mudou de novo o `docs/ROADMAP.md`. A spec prometia só os da decisão 8 e o ROADMAP, e são mais, todos com o seu "sim": as checagens (`scripts/checks/`, 13 arquivos) e a imagem de prova, da decisão 8 da spec, com a checagem nova `timed-tests` do seu pedido da P-0061; o `scripts/dev.py`, dos seus pedidos da P-0060 e da P-0061; três arquivos do "outro jogo" (`tests/architecture/OtherGame/`), da T11; o `docs/VISUAL.md`, da T24; e o `docs/ROADMAP.md`, da aprovação da spec. O quadro completo está em "Travas alteradas e testes removidos", abaixo;
   - ele deve dizer `Testes removidos: 0` e nenhum `NOLINT` novo;
   - **se um check estiver vermelho ou cancelado,** me avise: às vezes o GitHub não tem máquina do macOS, e basta pedir de novo.

8. **A hora de fuzzing não aparece nos checks do PR,** porque rodou em outros commits. Abra as duas rodadas: a [primeira](https://github.com/ecologycrw/nexum/actions/runs/51656925854), com 9 alvos, e a [segunda](https://github.com/ecologycrw/nexum/actions/runs/51685197360), com 1. As duas estão verdes.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela dos mapas reais. Basta contar o que viu, principalmente se algo saiu diferente. O PR fica em rascunho até a `/retrospectiva`, e o merge só vem depois dela.

**O resultado (2026-12-24):** você fez o passo a passo sobre o `90c35d0` e escreveu: "Fiz todos os testes, e deu certo. Porém o CI o macos não passou". Nenhum problema no programa. O `release (macos)` da [execução 51702836135](https://github.com/ecologycrw/nexum/actions/runs/51702836135) tinha sido cancelado na fila, sem rodar nenhum passo, porque o GitHub não tinha máquina. Pedido de novo, ele passou na segunda tentativa, no mesmo dia, e os 10 checks desse commit ficaram verdes.

## Desvios do plano

- **Duas propostas fora do escopo, a seu pedido,** entre a T03 e a T04: o `verify` mais rápido, com os testes em paralelo (P-0060, `caf29bf`), e a conferência dos testes que medem tempo (P-0061, `f843575`).
- **Os números do CA-19:** 59 grades, e não 60, com 47 e 12, e não 51 e 9 (T25). A spec, o plano e o ADR 0054 foram corrigidos só nesses números.
- **Seis grades que o jogo não abre também são convertidas,** com um aviso à vista (T25, pela sua decisão). Elas aparecem na lista, como a "World1, grade 7".
- **As duas checagens com ressalva:** a função que só mostra um dado da própria classe não conta como cópia (T03), e o `0x0123456789ABCDEF` entrou na lista de exceções (T04). O plano só previa o 262.196.
- **Quatro cores do mapa mudaram de tom na T24** (a água, a ação, a zona segura e o "sem chão"), para quem tem daltonismo e para as linhas da grade aparecerem.
- **Quem andou aparece sem o traço da direção** (revisão, pela sua decisão), até a fatia 9.
- **A troca de mapa numa sessão ao vivo não é seguida** ([TD-0078](../../docs/TECH_DEBT.md)): a tradução ainda não lê esse pacote. Com os eventos de mentira dos testes, a ferramenta já abre o mapa novo.
- **O quadro medido no CA-16** não inclui o envio à janela, que o teste troca por um alvo sem janela (T23). O motivo está no [plano](plan.md#testes).
- **Peças que o plano não citava** entraram nele no commit da tarefa, como o relatório dos tempos de quadro numa peça só (T26) e a janela das ferramentas dentro dos testes (T15).
- **A cena de prova usa um nome da área `Session`** que o `areas.txt` da `MapTool` não declara (achado M-11): é a [P-0067](../../docs/PROPOSALS.md), que você aceitou na retrospectiva, para a fatia 9.
- **O `nexum_authoring_layout` rodou a hora** sem o CA-18 pedir, por causa da revisão.
- **O passo a passo da spec ficou velho em três pontos,** corrigidos neste report: o resumo da importação, porque as grades já estão no cache; os monstros que "mudam de lugar", que não existem no ponto de entrada; e a lista das travas do PR.
- **Nenhum ADR além do 0053 e do 0054.** As outras decisões são detalhes da implementação, registrados aqui, nas páginas dos módulos e no [tasks.md](tasks.md).

## Revisão

A revisão independente rodou em 2026-12-24, sobre o `c0f3154`: **nenhum achado crítico, 3 importantes e 23 menores, todos procedentes.** Os três importantes estão corrigidos, um deles pela sua decisão. Alguns menores estão juntos numa linha só, e a M-4 e a M-17 são observações dos revisores, e não achados. As correções estão nos commits `5370197` (I-3 e M-13), `1f7c0b7` (I-2), `595886a` (M-6, M-8 e M-14), `b0b7420` (os comentários, as páginas e os itens provisórios) e `9464d01` (I-1, com a imagem de prova que você copiou), e o pedido de fuzzing, no `a0027be`. O `verify` passou inteiro sobre todas elas.

**Como a leitura foi dividida.** Eram 333 arquivos e 24 mil linhas novas, então cinco revisores (`revisor`), com contexto limpo e a lista obrigatória inteira, leram ao mesmo tempo partes que não dependem uma da outra: A, a Engine, o Kit e as checagens (95 arquivos); B, o `muimport` e os nomes do cache (91); C1, o desenho do mapa e a escolha (38); C2, a lista, a abertura, a sessão, o Em volta e a cena de prova (32); e D, o programa, a sessão e o visualizador (77). Um roteiro conferiu que cada arquivo estava em uma parte só. Nenhum recebeu a opinião de outra sessão, e o Git estava igual depois deles.

| Achado | Gravidade | O que era | O que foi feito |
|---|---|---|---|
| I-1 (C1) | importante | o traço da direção de quem andou mostra o lado de antes da caminhada | corrigido, pela [decisão do dono](tasks.md#decisões-do-dono): quem anda fica sem o traço até a fatia 9. A imagem de prova mudou 60 pixels, só no "Monstro andando"; sem a correção, dois casos falham |
| I-2 (C1) | importante | o teste "só a marca escolhida tem a moldura" não via a moldura de um monstro, e passaria com todas emolduradas | corrigido: o teste usa o tamanho de cada marca e confere os dois lados; com todas emolduradas, ele falha |
| I-3 (D) | importante | dez testes do programa do mapa gravavam a mesma pasta e rodam ao mesmo tempo; dois deles falhariam numa colisão | corrigido: cada teste tem a própria pasta, também os sete do visualizador; restam só os dois pares que gravam e depois leem, em ordem |
| M-1 (A) | menor | a checagem `terms` manda remover uma exceção certa, quando ela está na segunda linha com o número | é uma trava: [P-0065](../../docs/PROPOSALS.md) |
| M-2 (A) | menor | o começo do cabeçalho dos formatos do cache está em quatro cópias | muda leitores com fuzzing: [P-0066](../../docs/PROPOSALS.md) |
| M-3 (B) | menor | duas leituras pequenas do `muimport` com três cópias ou mais | a mesma P-0066 |
| M-4 (B) | menor | a frase errada da P-0064 está em mais dois lugares | anotado na P-0064 |
| M-5 (B) | menor | dois comentários não citavam os atributos (a cifra) nem a grade de células (a versão da conversão), e um `#include` estava fora do lugar | corrigido |
| M-6 (A) | menor | o passo 7 do teste do dono promete "nenhum teste removido", e um caso renomeado contava como removido | corrigido: o caso voltou ao nome antigo, e a recusa nova tem um caso próprio. As travas a mais do resumo estão no passo 7, acima |
| M-7 (C1) | menor | a imagem do mapa é pintada num quadro só, na thread principal | não se nota num mapa do jogo: [TD-0079](../../docs/TECH_DEBT.md), no M3, e a página o diz |
| M-8 (C1) | menor | o teste do painel sem espaço não olhava se ele parou de desenhar | corrigido |
| M-9 (C1) | menor | a linha que mostra um texto tem cinco cópias | a mesma P-0066 |
| M-10 (C2) | menor | a página promete seguir a troca de mapa, e nenhum servidor chega a isso hoje | corrigido na página e no comentário, com o [TD-0078](../../docs/TECH_DEBT.md), no M4 |
| M-11 (C2) | menor | a área `MapTool` usa um nome da `Session` que o `areas.txt` não declara | é uma ligação nova: [P-0067](../../docs/PROPOSALS.md); a frase errada da página está corrigida |
| M-12 (C1, C2 e D) | menor | oito comentários e trechos das páginas diziam outra coisa que o código: os 60 mapas da central, o que é só dos testes, o começo do relógio, a memória do relatório, o fundo da captura, a escolha pelo comando, o arquivo do `ReadDataOfCharacters` e os 658 ticks | corrigido |
| M-13 (D) | menor | a etiqueta `[0008-CA-17]` num teste que o plano não lista | corrigido: virou um comentário |
| M-14 (D) | menor | o teste que fecha a ferramenta podia passar sem o evento que queria provar | corrigido: o quadro sem tick é certo, e não uma tentativa; sem o último passo da sessão, ele falha |
| M-15 (D) | menor | a linha da T23 dizia que a pessoa usa os cinco painéis | corrigido |
| M-16 (D) | menor | a espera pelo tick e o texto "um / vários" da gravação com três cópias | a mesma P-0066 |
| M-17 (C2) | menor | o teste da captura aceita de 4 a 14 células com outra cor | fica como está: a cena de prova compara a imagem inteira, sem nenhum pixel de folga |

**O que os revisores conferiram sem achar nada:**

- **as invariantes:** nenhuma violada, nas cinco partes;
- **a sala limpa:** as constantes do `.att`, os bits, as duas regras de andar, as pastas e as direções batem com as specs da central, uma a uma; os exemplos do plano viraram testes; nada parece vir do MuMain;
- **a linha vermelha e as portas:** a Engine e o Kit não sabem nada do MU, os `areas.txt` batem com os `#include` reais fora o M-11, e nada fecha uma porta para a visão de destino;
- **os dados de fora:** cada leitor confere o tamanho antes de pedir memória, cada recusa tem o motivo exato, e nenhum leitor mudou depois da hora de fuzzing;
- **a memória, o quadro e as threads:** nenhuma referência solta, nada lê o disco no quadro, e uma leitura atrasada nunca aparece no lugar de outro mapa;
- **a prova visual:** três revisores abriram a imagem. O "F", as células, as cores, as marcas, os textos, as contagens e os passos estão certos, e nada cai no que reprova uma imagem.

**O que a sessão da revisão conferiu à parte:**

- **o fuzzing dos leitores:** nenhuma correção mudou um leitor. No `muimport_tables`, só um `#include` mudou de lugar, e a hora dele continua valendo;
- **o `nexum_authoring_layout`:** ele rodou a hora porque também desenha as ferramentas depois da leitura, e esse desenho, desde a T14, olha as janelas que o texto pôs no centro. A falha que a hora da fatia 7 achou foi desse tipo, e só apareceu aos 42 minutos: os 60 segundos da CI não a mostrariam;
- **os testes `openmu`,** depois da correção do I-1: os 4 passaram contra o OpenMU 0.10.1 local, em 4 min 6 s;
- **a CI do `c0f3154`:** os dez jobs verdes, na [execução 51675627869](https://github.com/ecologycrw/nexum/actions/runs/51675627869). O `release (macos)` não achou máquina no GitHub na primeira tentativa e passou na segunda. A do `bdca6aa`, com as correções fora a do I-1, também ficou toda verde, na [execução 51685198954](https://github.com/ecologycrw/nexum/actions/runs/51685198954).

## Travas alteradas e testes removidos

**Travas alteradas.** Pela comparação do `git diff --name-only main...HEAD` com a lista de travas do `AGENTS.md`, mudaram 18 arquivos. O resumo de segurança do PR lista também os 2 documentos que pedem a sua aprovação, o que dá 20:

| Trava | O que mudou | Aprovação do dono |
|---|---|---|
| `scripts/checks/nexum_checks/cpp_rules_check.py`, o novo `cpp_functions.py` e o teste `test_cpp_rules_check.py` | a `cpp-rules` recusa a terceira cópia de uma função (T03, `e0d95bc`, P-0057) | decisão 8 da spec; e, para a função que só mostra um dado da classe, "A: não conta (Recomendado)" |
| `scripts/checks/nexum_checks/terms_check.py`, a lista `scripts/checks/terms_exceptions.txt` e o teste `test_terms_check.py` | a `terms` recusa os números do jogo na Engine e no Kit (T04, `24378df`, P-0056) | decisão 8 da spec; e, para as duas linhas a mais da lista, "A: entra na lista (Recomendado)" |
| `scripts/checks/nexum_checks/architecture_check.py`, o novo `module_areas.py` e o teste `test_architecture_check.py` | a `architecture` vigia as áreas do Kit e do módulo MU (T05, `5a6d4a0`, P-0037) | decisões 4 e 8 da spec |
| `scripts/dev.py` e o teste `scripts/checks/tests/test_dev.py` | os testes em paralelo, e o commit que não repete a prova do mesmo conteúdo (`caf29bf`, P-0060); a ordem sorteada (`f843575`, P-0061) | "Tá, mas eu quero que a proposta seja consolidada agora e já fique funcionando." e "Placa em paralelo (Recomendado)"; para a P-0061, "Sim, pode mudar" |
| `scripts/checks/nexum_checks/cli.py`, o novo `timed_tests_check.py` e o teste novo `test_timed_tests_check.py` | a checagem nova `timed-tests`, dos testes que medem tempo (`f843575`, P-0061) | "Sim, pode registrar a proposta e consolida-la, para já funcionar." e "Sim, pode mudar" |
| `tests/architecture/OtherGame/` (`OtherGame.hpp`, `OtherGame.cpp` e `OtherGameTest.cpp`) | a regra de andar do "outro jogo" e um teste novo, sem tirar nenhum (T11, `aaffd2a`) | "Sim, pode mudar (Recomendado)", só para essa pasta e só para a T11 |
| `tests/visual/approved/0008-map-tool.png` (nova) | a imagem da cena de prova (T24, `99ab496`), trocada na revisão (`9464d01`) | decisão 8 da spec; "A: como está (Recomendado)" e, na revisão, "A: sem o traço (Recomendado)". Só você a copiou, nas duas vezes |

**Os documentos do dono** que o resumo também lista:

- o `docs/VISUAL.md`: três frases sobre a cena nova (T24, `99ab496`), com o seu "Sim, pode mudar (Recomendado)";
- o `docs/ROADMAP.md`: a fatia 8 em "Agora", no `/planejar` (`b061c57`), junto com a spec aprovada; e, na retrospectiva, a fatia 8 em "Concluídas" e a fatia 9 como a próxima, com o seu "Fatia 9, o andar (Recomendado)".

O `AGENTS.md`, o `CLAUDE.md`, a pasta `.claude/`, os hooks, o `.github/`, o `cmake/`, o `CMakePresets.json`, o `vcpkg.json` e a `docs/referencia/` não mudaram. Não há nenhum `NOLINT` novo.

**Testes removidos:** nenhum. Em relação à `main`, nenhum teste e nenhum arquivo de teste saiu, e nenhum mudou de nome. O resumo de segurança conta 370 testes adicionados e 0 removidos.

**Testes que mudaram,** com o motivo:

- **Na `main`, porque a regra que eles conferem mudou com a spec:**
  - no `CacheIndexTest.cpp`, o exemplo de um tipo de resultado desconhecido passou de `4` para `5`, porque o `4` ("células") agora existe (T07, decisão 3). A semente `unknown-result-kind.bin` mudou junto;
  - no `ImportReportTest.cpp` e no `CommandsTest.cpp`, os textos fixados do relatório ganharam a parte dos atributos, entre as alturas e as tabelas (T10). Na T01 e na T02, que o CA-01 cobre, nenhum texto esperado mudou;
  - no `CacheNamesTest.cpp` do `muimport`, a lista dos tipos que não são áudio ganhou os atributos (T09);
  - no `test_terms_check.py`, o teste que fixa a lista de exceções passou a olhar só os textos, e um teste novo fixa os números (T04).
- **Na `main`, sem mudar o que conferem,** porque a peça mudou de lugar ou de nome: o texto digitado do visualizador agora passa pela janela comum (`ViewerToolsTest.cpp`, T15), a arrumação usa o nome padrão do arquivo (`LayoutTest.cpp`, T14), a lista cheia do Render usa uma textura suave e uma nítida (`OverlayListAllocationTest.cpp`, T13), e ajudantes repetidos viraram um só em vários arquivos (T01, T03, T16, T20 e T23). Os sete testes do programa do visualizador ganharam uma pasta própria cada um (achado I-3).
- **Dentro da fatia, por uma decisão sua.** Estes nasceram na própria fatia e não estão na `main`:
  - no `ObjectMarksTest.cpp`, o caso do objeto que anda esperava a direção que o servidor disse, e agora espera nenhuma; no `MapMarksTest.cpp`, uma conferência nova olha os pixels (achado I-1, "A: sem o traço (Recomendado)");
  - no `RealDataTest.cpp`, os números passaram a ser os da medição nova da central (T25, "A central mede de novo (Recomendado)").
- **Dentro da fatia, por uma correção:**
  - no `MapViewTest.cpp`, a folga de um lugar comparado com 0 passou a ser de cerca de um milésimo de pixel, porque o macOS arredonda as somas de outro jeito (`d3bc501`). Nenhum valor esperado mudou;
  - no `ClientOptionsTest.cpp`, a `--map` deixou de recusar a captura, que a T24 passou a aceitar;
  - os da revisão, todos mais rígidos (achados I-2, M-8 e M-14).

## Itens provisórios

**Criados** em [TECH_DEBT.md](../../docs/TECH_DEBT.md), cada um com o destino:

| Item | O que é | Destino |
|---|---|---|
| TD-0073 | os mapas da lista só pela pasta e pelo número, sem o nome (T16) | M4 |
| TD-0074 | um objeto que anda aparece direto no destino, sem os passos e sem o traço da direção (T20 e revisão) | fatia 9 |
| TD-0075 | as células que o servidor muda durante a sessão não são repintadas; o painel só avisa (T20) | M4 |
| TD-0076 | a sessão abre sempre a grade base do mapa; as variantes de evento só abrem pela lista (T20) | M11 |
| TD-0077 | a ferramenta do mapa e o visualizador de modelos são duas telas (T21) | M3 |
| TD-0078 | a ferramenta não acompanha a troca de mapa de uma sessão ao vivo (revisão) | M4 |
| TD-0079 | a imagem do mapa é pintada num quadro só, na thread principal (revisão) | M3 |

**Resolvidos:** nenhum.

**Mudou de destino:** o TD-0035 (os vetores gerados com a biblioteca do OpenMU) foi do M2 para o M4, pela decisão 6 da spec: esta fatia não lê nenhum pacote novo.

**Mudaram só o texto,** com o mesmo destino: o TD-0026, o TD-0029, o TD-0053 e o TD-0061 dizem o que a fatia mudou neles.

O TD-0009, o TD-0026, o TD-0038 e o TD-0072 têm o destino no M2, que a fatia 9 fecha.

## Erros e lições

Ocorrências para a `/retrospectiva` decidir o degrau da escada do `docs/WORKFLOW.md`:

1. **Testes que não provavam o que o nome diz** (achados I-2, M-8 e M-14). O da moldura olhava o lugar errado para um monstro e passaria com o defeito.
2. **Testes que dividiam uma pasta** (achado I-3), criados depois de a P-0060 pôr os testes para rodar ao mesmo tempo. A CONVENTIONS já proibia; a checagem `timed-tests` diz que não vê esse caso.
3. **A direção mostrada estava velha** (achado I-1). A spec do protocolo da central dizia que o servidor manda a direção de antes da caminhada, e nem o plano nem a T20 levaram isso à tela.
4. **Um número da spec veio de uma contagem errada da central** (T25): 60 no lugar de 59. A tarefa parou e perguntou, em vez de ajustar o esperado.
5. **O passo a passo do dono prometia o que não acontece:** os monstros que "mudam de lugar" não existem no ponto de entrada. A T26 já mostrava só NPCs parados, e isso só foi notado neste fechamento.
6. **Um número errado no corpo de um commit** (`8157643`): 18,2 no lugar de 18,6 ms.
7. **O que só a CI viu:** o aviso do GCC sobre um parâmetro com o nome de um campo (T18), que virou a [P-0062](../../docs/PROPOSALS.md), e o arredondamento do macOS (T17).
8. **Cópias escritas com outras palavras** (achados M-2, M-3, M-9 e M-16), que a checagem nova da P-0057 não vê, como o plano avisava: [P-0066](../../docs/PROPOSALS.md).
9. **Neste fechamento, rodei à mão os testes da versão com sanitizers,** fora do ambiente do `scripts/dev.py`, e o Windows abriu na sua tela uma janela de erro, "clang_rt.asan_dynamic-x86_64.dll não foi encontrado". Nada estava errado no projeto: parei o comando, e o `verify` roda esses testes do jeito certo.
10. **Um teste que travou uma vez, sem causa achada,** no primeiro `verify` deste fechamento: [P-0068](../../docs/PROPOSALS.md).

**Decidido na retrospectiva (2026-12-24):** quatro erros repetem um anterior e viraram regra, aceitas por você ("Aceitar as quatro (Recomendado)"):

- o item 1 é o mesmo assunto das fatias 0, 1, 3 e 5, e voltou com três regras valendo, porque os três testes afirmavam uma ausência: virou a [P-0069](../../docs/PROPOSALS.md), aplicada na CONVENTIONS;
- o item 5 repete a fatia 1 (achado 11) e a fatia 7 (erro 5): virou a [P-0070](../../docs/PROPOSALS.md), uma linha no `/fechar`, para a fatia 9;
- o item 6 repete os números errados da fatia 3, com a P-0032 valendo: virou a [P-0071](../../docs/PROPOSALS.md), o resumo dos tempos escrito pelo próprio programa, para a fatia 9;
- o item 9 repete as fatias 3 e 6: virou a [P-0072](../../docs/PROPOSALS.md), um comando para rodar um alvo só e o bloqueio do jeito errado, também para a fatia 9.

Dos outros, três já tinham proposta. A P-0062 (item 7, o aviso do GCC) e a P-0068 (item 10) foram aceitas para a fatia 9, e a P-0066 (item 8) espera o planejamento do M3. O arredondamento do macOS (item 7) e os itens 2 e 3 ficam como primeira ocorrência nesta forma. No item 4, o erro é da central, e é a terceira fatia seguida em que uma conferência do Nexum pega um número dela antes de ele virar um teste (o osso 49 na fatia 6, o `movereq` na 7 e os `.att` nesta). A defesa funciona, e nenhuma regra muda.

**O que funcionou:** os arquivos reais acharam de novo um número errado antes de ele virar um teste; a divisão da revisão em cinco partes cobriu os 333 arquivos numa rodada; e o `verify` ficou mais curto, de 18 min 45 s na T02 para 12 min 22 s na medição da P-0060.

## Propostas geradas

- **Novas, abertas:** a [P-0062](../../docs/PROPOSALS.md) (o `verify` avisar do que o GCC da CI recusa), a P-0063 (o replay que só acha a diferença ao fechar a janela termina com 0), a P-0064 (a frase errada de um aviso do `muimport`), a P-0065 (a mensagem errada da `terms`), a P-0066 (as cópias que a checagem não vê), a P-0067 (a área `MapTool` declarar a `Session`) e, neste fechamento, a P-0068 (um teste que trava dizer em qual caso parou).
- **Aplicadas nesta fatia:** a P-0037 (T05), a P-0054 (T14), a P-0055 (T01 e T02), a P-0056 (T04), a P-0057 (T03) e, a seu pedido, a P-0060 e a P-0061.
- **Aplicada em parte:** a P-0053, com os textos "um / vários" (T15). Continuam abertos o estado que toca numa classe própria e a lista "a, b e c", no máximo antes do M4.
- **Não acionada,** como a decisão 7 da spec previa: a P-0022, que espera a fatia 9.
- **Da retrospectiva (2026-12-24):** a P-0069, aplicada, e a P-0070, a P-0071 e a P-0072, para a fatia 9. Também foram aceitas para a fatia 9 a P-0062, a P-0063, a P-0065, a P-0067 e a P-0068. A P-0064 e a P-0066 continuam abertas até o planejamento do M3.

**Para levar à central:** nada. A única pergunta da fatia, a dos números dos `.att`, foi respondida em 2026-12-24.
