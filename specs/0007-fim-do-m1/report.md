# Relatório da fatia 7: O fim do M1, com as alturas, as tabelas, os áudios e 1 hora de fuzzing

## Resumo para o dono

O `muimport` faz agora tudo o que o M1 pede da sua instalação do jogo. Ele converte as alturas dos 48 mapas para o cache, num formato novo da engine. Ele também confere 97 tabelas de dados contra os perfis que a central descreveu e identifica os 958 sons e músicas pelo conteúdo, sem converter nem copiar nada deles. O relatório da importação ganhou as três partes novas. Na sua pasta, todos os números bateram com os da central, sem nenhuma falha.

Cada um dos 13 leitores de dados de fora do M1 passou 1 hora recebendo dados estragados (o fuzzing), sem falha na rodada que vale. A primeira rodada achou um defeito de verdade: um arquivo da arrumação das janelas, estragado de um certo jeito, derrubava o ImGui. Ele foi corrigido, e o alvo passou a hora inteira de novo. Entraram também a checagem da etiqueta de cada critério ([P-0050](../../docs/PROPOSALS.md)) e os testes de memória com a placa também com o Direct3D 12 no Windows ([P-0051](../../docs/PROPOSALS.md)). A tela não muda. Com o merge desta fatia, o M1 fecha.

**As suas decisões durante a fatia:** as 8 da spec, em 2026-12-20; conferir de novo cada tabela em toda importação (T17); levar a contagem do `movereq` à central e aceitar os 6 avisos das alturas (T23); e fechar a T26 sem um job do macOS que o GitHub não tinha máquina para rodar (ele passou nos envios seguintes). Nenhum ponto espera a sua decisão antes do teste.

## Critérios de aceitação

As provas automáticas rodam em todo `py scripts/dev.py verify` e na CI, menos a do CA-11, que precisa dos arquivos do jogo. Cada etiqueta `[0007-CA-xx]` marca um teste ligado ao critério, e a checagem nova do CA-01 confere que cada uma está num programa que o plano cita. As sabotagens são as mudanças de propósito que fizeram cada teste falhar antes do commit (P-0034), descritas no commit de cada tarefa.

| CA | Prova | Resultado |
|---|---|---|
| CA-01 | 6 testes com a etiqueta `[0007-CA-01]` em `scripts/checks/tests/test_docs_check.py`: a recusa com o plano, o critério, o arquivo e o programa; cada jeito de um teste ter um programa; o programa que a checagem não acha; e as fatias 0 a 6 de fora. 3 sabotagens (T01, `26963de`). Com esta spec `concluida`, a `docs` confere o plano desta própria fatia, sem nenhuma recusa | passou |
| CA-02 | 1 caso com a etiqueta `[0007-CA-02]` em cada um dos três programas (`nexum_render_allocation_tests`, `nexum_authoring_allocation_tests` e `muonline_frame_allocation_tests`), que rodam de novo como `<programa>_direct3d12`. Sabotagem nos três: sem esconder o Vulkan, cada um falha dizendo que abriu no Vulkan (T02, `3e3d6dd`) | passou aqui e na CI do Windows |
| CA-03 | 10 casos com a etiqueta `[0007-CA-03]` em `nexum_assets_tests` (os 76 bytes fixos, a ida e a volta, a origem e cada recusa) e 1 em `nexum_assets_allocation_tests` (uma grade de 4.096 × 4.096 sem as alturas é recusada sem pedir a memória dela), mais as 15 sementes do `nexum_assets_height_field`. 4 sabotagens na T03 (`7c5b4b9`) e 2 na T04 (`6641563`) | passou nos 3 sistemas |
| CA-04 | 6 casos com a etiqueta `[0007-CA-04]` em `nexum_assets_tests`, inclusive o índice de 5 entradas da fatia 3 lido igual, byte a byte, e 1 em `muonline_tests` (a lista do visualizador só com os modelos). 3 sabotagens (T05, `32e09c6`) | passou |
| CA-05 | 13 casos com a etiqueta `[0007-CA-05]` em `muimport_tests` (os dois arquivos sintéticos da central, com os SHA-256 e as alturas dela, o modo de cada pasta, cada recusa e cada aviso) e as 11 sementes do `muimport_ozb`. 6 sabotagens na T07 (`21997af`) e 4 na T09 (`657a7b8`) | passou |
| CA-06 | 16 casos com a etiqueta `[0007-CA-06]` em `muimport_tests`: a conversão, o nome no cache, o `check`, o `import`, a segunda importação sem regravar, a interrupção, a versão 2 refazendo tudo uma vez, o relatório e o código de saída. 6 sabotagens na T08 (`7e56b5e`), 6 na T10 (`bcad379`) e 6 na T11 (`6742eb1`) | passou |
| CA-07 | 53 casos com a etiqueta `[0007-CA-07]` em `muimport_tests` (os vetores da BUX e do checksum, um arquivo de cada um dos 31 perfis escrito pelo teste, cada diferença com o motivo, a entrada do índice e o código de saída) e as 37 sementes do `muimport_tables`. Sabotagens: 7 na T12 (`a8a4843`), 12 na T13 (`ae5c638`), 13 na T14 (`b8a2a06`), 8 na T15 (`341060e`), 7 na T16 (`47cc836`), 5 na T23 (`47393c9`) e 3 na revisão (`63e57c8`) | passou |
| CA-08 | 6 casos com a etiqueta `[0007-CA-08]` em `muimport_tests`, com o relatório gravado, byte a byte. 8 sabotagens (T17, `fee2e62`) | passou |
| CA-09 | 48 casos com a etiqueta `[0007-CA-09]` em `muimport_tests` (o WAV, o MP3 e o Ogg escritos pelo teste, os tipos desconhecidos, os cabeçalhos cortados, o hash da pasta e o relatório) e as 53 sementes do `muimport_audio`. Sabotagens: 6 na T18 (`844eb86`), 16 na T19 (`2f05834`), 11 na T20 (`d9857bb`), 11 na T21 (`2b87ed5`) e 13 na T22 (`7978b23`) | passou |
| CA-10 | os quatro alvos novos: as sementes rodam como teste nos 3 sistemas (`muimport_ozb_seeds`, `muimport_tables_seeds`, `muimport_audio_seeds` e `nexum_assets_height_field_seeds`), e a CI roda cada alvo por 60 segundos no Linux com Clang. Na execução [51240156105](https://github.com/ecologycrw/nexum/actions/runs/51240156105), do `ad5fbad`: 68, 66.012, 10.962 e 1.095.620 execuções, nesta ordem, em 61 segundos cada, sem falha | passou |
| CA-11 | os 8 casos com a etiqueta `[0007-CA-11]` do `muimport_real_data_tests`, com a sua pasta, neste computador: na T23 (`47393c9`), na revisão (`63e57c8`) e de novo neste fechamento (veja "Os arquivos reais (CA-11)"). 23 valores esperados trocados de propósito, cada um pego (T23, `49854c5`). Sem a variável `NEXUM_REAL_DATA`, ele aparece como pulado | passou no seu computador; pulado no `verify` e na CI, e pulado não conta como passado |
| CA-12 | verificação manual minha, na T24 (`db2a9a9`) e de novo neste fechamento, em "A importação da sua pasta (CA-12)", abaixo | confirmado |
| CA-13 | as três rodadas do fluxo `fuzz-hour` no GitHub, com a verificação manual minha do registro de cada job, neste fechamento: o tempo, as execuções e a memória dos 13 alvos estão em "A hora de fuzzing (CA-13)", abaixo. O TD-0044 saiu do TECH_DEBT | passou |
| CA-14 | verificação manual minha neste fechamento, em "Os documentos (CA-14)", abaixo | confirmado |

### Os arquivos reais (CA-11)

Neste fechamento, em 2026-12-23, com o código final: `muimport_real_data_tests ... Passed`, em 55 segundos, com os 8 casos e 2.396 conferências, todas iguais às da central. O teste confere:

- **as alturas:** as 48 convertidas, 45 de 8 bits e 3 de 24, com os 6 avisos esperados e as quatro grades de um valor só (`World11` em 285, `World19` em 0, `World73` e `World74` em 169,5);
- **as tabelas:** as 97 iguais ao perfil, com os tamanhos, os checksums, as quantidades e os SHA-256 do achado da central, e 61 arquivos sem perfil. Onde o achado não dá o SHA-256 (os idiomas `Por` e `Spn` de quatro tabelas e 59 dos 60 minimapas), o teste confere o tamanho e o perfil;
- **os áudios:** os 911 efeitos e as 47 músicas, com os tipos, os canais e as taxas da central, e os dois hashes de pasta.

A primeira rodada, na T23, achou dois números da central que não batiam com os arquivos: a contagem do `movereq` (37, e não 50) e os avisos das alturas (6, e não 4). Com o seu "sim", a pergunta foi à central, que mediu de novo, corrigiu a spec das tabelas e confirmou as quatro grades de um valor só.

### A importação da sua pasta (CA-12)

Na T24, em 2026-12-22, com o build de desenvolvimento. A saída completa está no commit `db2a9a9`, sem o caminho da pasta. Todos os comandos terminaram com 0:

| Comando | Tempo | O que se viu |
|---|---|---|
| `check` | 6 min 54 s | o cache teria 1.196.603.072 bytes |
| `import` num cache novo, duas vezes, em pastas diferentes | 7 min 23 s cada | os dois caches iguais, byte a byte (12.876 arquivos, 1,11 GiB), também o índice e o relatório |
| `import` de novo no primeiro cache | 4 min 3 s | nenhum resultado convertido, 14.003 reaproveitados; só o índice e o relatório foram regravados, o índice igual |
| `import` por cima da cópia de um cache da fatia 3 | 7 min 18 s | igual, byte a byte, ao cache novo |

- **Os números do CA-15 da fatia 3 continuam iguais:** 5.179 modelos; 5.828 `.OZJ` convertidos e 12 recusados como no original; 1.819 `.OZT` convertidos e 1 recusado; e as 20 contagens dos modelos. Os 156 `.bmd` que não são modelos aparecem agora como 96 conferidos (as tabelas) e 60 "outro conteúdo": a soma é a mesma.
- **O que se soma:** 48 alturas convertidas, 97 tabelas iguais ao perfil e 958 áudios identificados. Os avisos foram de 215 para 221, com os 6 das alturas.
- **A instalação não mudou:** os 14.955 arquivos e as 205 pastas têm os mesmos nomes, tamanhos e datas antes e depois.
- **O cache real:** o `muonline_real_cache_tests` passou com o cache novo, com as 11.199 conferências da fatia 6.

**Neste fechamento,** em 2026-12-23, rodei de novo os passos de "O que você deve testar", com o código final, que já tem a correção da revisão, num cache novo e temporário: a primeira importação levou 7 min 42 s, e a segunda, 4 min 14 s, as duas com o código 0. A segunda não converteu nada, reaproveitou os 14.003 arquivos e só regravou o relatório e o índice, que saiu igual, byte a byte. A saída da primeira é igual à da T24, linha por linha, e a impressão da instalação é a mesma no começo e no fim. O `muonline_real_cache_tests` passou também com este cache (4 casos e 11.199 conferências), e o visualizador o abriu: os 5.179 modelos na lista e o `monster/monster01` com as 14 malhas, as 14 texturas e as 7 animações. As linhas principais, copiadas, sem o caminho da pasta:

```text
muimport import: 14003 files opened, 952 not opened, 0 links and other entries not followed
Outcomes, by extension:
  bmd: 5179 converted, 96 checked, 60 another content, 0 refused as the original game refuses them, 0 failed
  cws: 0 converted, 1 checked, 1 another content, 0 refused as the original game refuses them, 0 failed
  mp3: 0 converted, 44 checked, 0 another content, 0 refused as the original game refuses them, 0 failed
  ogg: 0 converted, 3 checked, 0 another content, 0 refused as the original game refuses them, 0 failed
  ozb: 48 converted, 0 checked, 0 another content, 0 refused as the original game refuses them, 0 failed
  ozj: 5828 converted, 0 checked, 0 another content, 12 refused as the original game refuses them, 0 failed
  ozt: 1819 converted, 0 checked, 0 another content, 1 refused as the original game refuses them, 0 failed
  wav: 0 converted, 911 checked, 0 another content, 0 refused as the original game refuses them, 0 failed
  in all: 12874 converted, 1055 checked, 61 another content, 13 refused as the original game refuses them, 0 failed
  converted in this import: 12874
  kept from the previous import, without converting them again: 0
  results of the previous import removed: 0
(as 20 contagens dos modelos e os 13 arquivos recusados, iguais aos da fatia 3)
Warnings: 221, in 209 files. The whole report lists them.
The heights of the maps, by mode:
  8 bits, times 1.5: 44 converted in this import, 0 kept from the previous import, 0 failed
  8 bits, times 3.0: 1 converted in this import, 0 kept from the previous import, 0 failed
  24 bits: 3 converted in this import, 0 kept from the previous import, 0 failed
  in all: 48 converted in this import, 0 kept from the previous import, 0 failed
The heights of the maps, by bits per cell:
  8 bits: 45 files
  24 bits: 3 files
The warnings of the heights of the maps, by file:
  World11/TerrainHeight.OZB: warning: the header of the BMP says 24 bits per pixel, and the folder reads the file with 8: the header is ignored
  World11/TerrainHeight.OZB: warning: every one of the 65536 cells has the height 285
  World19/TerrainHeight.OZB: warning: the header is not the one of a BMP: the bytes 4 and 5 are not "BM", and the folder alone decides how the file is read
  World19/TerrainHeight.OZB: warning: every one of the 65536 cells has the height 0
  World73/TerrainHeight.OZB: warning: every one of the 65536 cells has the height 169.5
  World74/TerrainHeight.OZB: warning: every one of the 65536 cells has the height 169.5
The data tables, by profile and language: 97 the same as their profiles, 0 with differences, 0 failed
The profiles and languages without a file, the minimaps aside: 23
The .bmd and .cws without a profile, the models aside: 61
The audio files, by kind:
  WAV of PCM: 910 files
    8 bits per sample: 108 files
    16 bits per sample: 802 files
  WAV of ADPCM: 1 file
    4 bits per sample: 1 file
  another WAV: 0 files
  MP3: 44 files
    MPEG-1, layer 3: 44 files
  Ogg Vorbis: 3 files
  another Ogg: 0 files
  not known: 0 files
  in all: 958 checked, 0 failed
The audio files, by channels:
  1 channel: 459 files
  2 channels: 499 files
(as 23 taxas, no commit db2a9a9)
The warnings of the audio files, by file:
  none
The hash of each folder with audio files:
  Music: 0aae34a141644482edbcf511947b00ffd868810b72a5b632db29985f5d2dc975
  Sound: 8df41e3ed20a0a5caaed30caeb2818d44db20b4bd3d769e4dab74e54969b3b1c
The cache has 1196603072 bytes (1141.1 MiB).
```

### A hora de fuzzing (CA-13)

Cada alvo roda 1 hora com o libFuzzer e os sanitizers, no Linux com Clang, numa máquina do GitHub. Conferi neste fechamento o registro de cada job. A coluna "Rodada" diz qual vale para cada alvo:

| Alvo | Rodada | Tempo | Execuções | Memória (MB) |
|---|---|---|---|---|
| `nexum_assets_model` | 1ª | 3601 s | 37.802.701 | 500 |
| `nexum_assets_texture` | 1ª | 3601 s | 144.725.370 | 481 |
| `nexum_assets_cache_index` | 1ª | 3601 s | 17.570.695 | 511 |
| `nexum_assets_height_field` | 1ª | 3601 s | 59.266.969 | 504 |
| `muimport_model` | 1ª | 3601 s | 1.984.799 | 543 |
| `muimport_ozj` | 1ª | 3601 s | 15.325.427 | 335 |
| `muimport_ozt` | 1ª | 3601 s | 14.674.451 | 475 |
| `muimport_ozb` | 1ª | 3601 s | 12.128 | 344 |
| `muimport_tables` | 3ª | 3601 s | 4.372.196 | 520 |
| `muimport_audio` | 1ª | 3601 s | 3.070.324 | 469 |
| `nexum_core_json` | 1ª | 3601 s | 2.440.598 | 473 |
| `muonline_characters_data` | 1ª | 3601 s | 2.609.719 | 460 |
| `nexum_authoring_layout` | 2ª | 3601 s | 822.856 | 293 |

- **A 1ª rodada,** a [50994341974](https://github.com/ecologycrw/nexum/actions/runs/50994341974), testou o commit `7136d91` em 2026-12-22, com os 13 alvos. Doze passaram, e o `nexum_authoring_layout` falhou aos 42 min 40 s. Por isso ela aparece em vermelho no GitHub.
- **A 2ª,** a [51012760912](https://github.com/ecologycrw/nexum/actions/runs/51012760912), testou o `4d3bbb2`, com a correção, só com o `nexum_authoring_layout`: verde.
- **A 3ª,** a [51239927950](https://github.com/ecologycrw/nexum/actions/runs/51239927950), testou o `419a3e2` em 2026-12-23, só com o `muimport_tables`, porque a revisão mudou o leitor das tabelas: verde. Na 1ª, com o leitor de antes, ele também tinha passado, com 5.870.523 execuções.
- **Os leitores dos outros 11 alvos** não mudaram depois da 1ª rodada.
- **O `muimport_ozb` fez poucas execuções** porque cada entrada válida é uma grade de 65.536 alturas convertida, gravada e lida de novo. Ele rodou a hora inteira.

**A falha do `nexum_authoring_layout`:** a entrada era uma arrumação das janelas com a linha de um encaixe quebrada e a soma certa. A soma diz que o texto é o que foi somado, e não que o ImGui consegue lê-lo: ele deixava a linha de fora e montava a árvore com um pedaço faltando. A correção é a `CheckDocking`, que confere o encaixe, nó por nó, entre a soma e o ImGui ([Authoring](../../docs/modules/authoring.md), `4d3bbb2`). Sem ela, um conjunto de 4.992 textos mudados de propósito parou o programa 755 vezes, de nove jeitos. Com ela, 23.715 textos não causaram nenhuma falha, e 15.095 arrumações feitas como uma pessoa faria foram todas aceitas. Entraram 4 testes e 13 sementes novas, a começar pela entrada que falhou.

### Os documentos (CA-14)

Conferidos um a um contra o código neste fechamento:

- **o [ADR 0052](../../docs/adr/0052-grade-de-alturas-e-valores-novos-do-indice.md)** e a linha dele no [índice](../../docs/adr/README.md) (T06, `57487a0`);
- **a [ARCHITECTURE](../../docs/ARCHITECTURE.md),** com os alvos novos e a linha "Como é agora" na fatia 7, e a **[CONVENTIONS](../../docs/CONVENTIONS.md#testes),** com a segunda rodada de um teste de memória com a placa e como a checagem acha o programa de cada etiqueta;
- **as páginas [Assets](../../docs/modules/assets.md)** (a grade e os valores novos do índice, byte a byte), **[MuImport](../../docs/modules/muimport.md)** e **[MU: Assets](../../docs/modules/mu-assets.md)**. Corrigi um número: a página do MuImport dizia 36 sementes das tabelas, e são 37 desde a revisão. A quantidade de sementes dos outros alvos que as páginas do Assets, do MuImport e do Authoring citam bate com as pastas;
- **o [guia de desenvolvimento](../../docs/setup/DEV.md#o-teste-dos-arquivos-reais),** com o teste dos arquivos reais e o pedido da hora de fuzzing;
- **o [TECH_DEBT](../../docs/TECH_DEBT.md),** sem o TD-0044, com o TD-0021 no M6 e com os TD-0070, TD-0071 e TD-0072;
- **as [propostas](../../docs/PROPOSALS.md),** com o resultado da P-0050 e da P-0051.

O ROADMAP ainda diz "ADR 0052, a escrever" e cita o TD-0044: ele só muda com a sua aprovação, e as frases novas ficaram prontas para a `/retrospectiva`, que as aplicou em 2026-12-23, com o seu "sim".

### O `verify` do fechamento

Rodado em 2026-12-23, no Windows, sobre o código final e os documentos do fechamento, com `py scripts/dev.py verify`: tudo passou, com o código 0. Depois dele, só este report ganhou os números e pequenos ajustes de texto, e as checagens dos documentos rodaram de novo.

| Passo | Resultado |
|---|---|
| Formatação | OK |
| Build e testes (MSVC) | 121 passaram e 7 foram pulados, de 128 |
| Build e testes com sanitizers | 122 passaram e 7 foram pulados, de 129 |
| Build de jogador e testes | 67 passaram e 4 foram pulados, de 71 |
| Análise estática | 185 fontes e 210 testes, nenhum problema, em 281,2 s |
| Checagens do repositório | OK: `docs`, `structure`, `architecture`, `cpp-rules`, `cmake-scripts` e `terms` |
| Testes das checagens e dos hooks | 294 e 33 testes em Python; `guard-bash` 128 de 128, `guard-central` 65 de 65, `session-start` 30 de 30 |

Os testes pulados não contam como aprovados. São o `muonline_real_cache_tests` e o `muimport_real_data_tests`, que só rodam com os arquivos do jogo (os dois passaram nas rodadas à parte, acima); o `nexum_platform_link_tests` e o `muimport_link_tests`, porque a conta deste Windows não cria links simbólicos (a CI os roda); e os testes `openmu_*`, que precisam do OpenMU de teste ligado e não são desta fatia.

**A CI:** a execução [51240156105](https://github.com/ecologycrw/nexum/actions/runs/51240156105), do commit `ad5fbad`, tem todo o código da fatia e as correções da revisão. Ela ficou verde nos 10 checks, nos 3 sistemas, com o fuzzing e os dois jobs do macOS. Depois dela, só os documentos mudaram. O envio do fechamento pede todos os checks de novo: o Linux e o macOS só são conferidos por ela, e o resultado final é o que aparece no [PR #23](https://github.com/ecologycrw/nexum/pull/23).

## Paridade

A fatia não mede um nível novo. Ela prepara o **P2 (visual clássico)** do M3: as alturas convertidas são as que o original lê, conferidas pelos dois arquivos sintéticos da central (CA-05) e pelas medições dela nos 48 arquivos reais (CA-11). As tabelas e os áudios só são conferidos e identificados, e o jogo ainda não usa nada deles.

## Prova visual

Não se aplica: a tela não muda. As cenas de prova que já existiam rodam no `verify` e na CI e continuam iguais às imagens aprovadas, e nenhuma imagem aprovada mudou.

## Sala limpa

A fatia implementa comportamento do MU na leitura das alturas (T07 e T10), nas tabelas (T12 a T14, T16 e a mudança da T23), no hash das pastas de áudio (T21) e nos números do teste dos arquivos reais (T23). A checklist foi conferida no fechamento para essas tarefas, contra o plano, os commits e a comparação com a `main`, e o revisor comparou as constantes, os 31 perfis, a BUX, o checksum e o hash das pastas com as specs da central.

- [x] Escrito a partir de specs e achados da central, listados no `plan.md`, e não do código do MuMain: as alturas, da `heightmap-ozb.md`; as tabelas, da `tabelas-de-dados.md`; os áudios, da `sons-e-musicas.md`; e os três achados delas. Os cabeçalhos do WAV, do MP3, do Ogg e do BMP são regras próprias, das normas públicas de cada formato, listadas no plano.
- [x] Nenhum código do MuMain aberto durante a escrita. O hook `guard-central` bloqueia a pasta `Client/` da central.
- [x] Nenhum nome de variável, comentário ou estrutura copiado do MuMain. Os nomes das tabelas (como `Gate` e `NPCDialogue`) e dos arquivos são os do jogo, que a central descreve e que o [WORKFLOW](../../docs/WORKFLOW.md#sala-limpa) permite.
- [x] Constantes numéricas com a fonte citada numa spec: os tamanhos, os lugares, os fatores, a chave da BUX e as chaves do checksum estão no quadro do plano, com a seção da central. O limite de 1.000 pedaços num WAV, a busca de 64 KiB num MP3 e os lados de até 4.096 da grade são do Nexum, e estão escritos como tal.
- [x] Código ou XML do OpenMU com o aviso da licença MIT: nenhum foi usado nesta fatia.
- [x] Nenhum asset do MuMain no commit: nenhum arquivo original está entre os 263 arquivos que a fatia mudou, nem no fechamento. As sementes e os arquivos dos testes são de conteúdo próprio, e o teste dos arquivos reais guarda só os números que a central mediu. O caminho da sua pasta não está em nenhum arquivo do projeto.
- [x] Lacunas levadas à central antes de implementar: a contagem do `movereq` (T23) parou a tarefa até a resposta, em 2026-12-22, e nada foi mudado por adivinhação.

**A linha vermelha (INV-03):** a grade de alturas do `Engine/Assets` não sabe de onde vieram as alturas nem conhece nenhum número do MU. A revisão achou um teste da engine com números de uma tabela do jogo, e ele foi corrigido (achado M-3).

## O que você deve testar

No Windows, com um terminal do PowerShell aberto na pasta do Nexum, na branch `fatia/0007-fim-do-m1`. Leva cerca de 15 minutos, quase todos esperando as duas importações. Eu rodei os passos de 1 a 6 antes, neste computador, num cache separado; no 6, abri o monstro pelo nome, sem clicar no painel. Nos passos 2 e 5, troque `CAMINHO_DA_PASTA` pelo caminho da pasta `Data` que você liberou, mantenha as aspas e não ponha esse caminho em nenhum arquivo do projeto. As mensagens do programa são em inglês.

1. Compile o build de desenvolvimento. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Importe a sua pasta para o cache de sempre. Esta primeira vez refaz tudo, porque a versão da conversão mudou, e leva **cerca de 7 minutos**. Aparece logo uma linha com a impressão da instalação (`The fingerprint of the installation at the start`), e depois o terminal fica parado até o fim: o programa não travou.

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
   ```

   No resumo do fim, procure estas linhas:

   - `in all: 12874 converted, 1055 checked, 61 another content, 13 refused as the original game refuses them, 0 failed`: o que importa é o `0 failed`. Os 13 recusados são os mesmos da fatia 3;
   - `converted in this import: 12874`;
   - em "The heights of the maps, by mode:", a linha `in all: 48 converted in this import, 0 kept from the previous import, 0 failed`;
   - `The data tables, by profile and language: 97 the same as their profiles, 0 with differences, 0 failed`;
   - em "The audio files, by kind:", a linha `in all: 958 checked, 0 failed`.

3. Confira que o programa terminou bem. O número que aparece é 0:

   ```powershell
   $LASTEXITCODE
   ```

4. Abra o relatório completo. As três partes novas ficam na segunda metade do arquivo (`Ctrl+F` acha os títulos):

   ```powershell
   notepad cache\mu\import-report.txt
   ```

   - **"The heights of the maps, by bits per cell:"** mostra 45 arquivos de 8 bits e 3 de 24. Logo abaixo, "The warnings of the heights of the maps, by file:" tem 6 avisos: 2 da `World11`, 2 da `World19`, 1 da `World73` e 1 da `World74`. São os que você aceitou.
   - **"The data tables, by profile and language:"** lista as 97 tabelas, cada uma com o tamanho e `the same as its profile`. Depois vêm os 23 perfis sem arquivo na sua pasta, todos de formatos antigos, e os 61 arquivos sem perfil.
   - **"The audio files, by kind:"** mostra 910 WAV de PCM, 1 de ADPCM, 44 MP3 e 3 Ogg Vorbis. No fim, o hash da pasta `Music` começa com `0aae34a1`, e o da `Sound`, com `8df41e3e`: são os da cópia que a central analisou.

5. Rode a importação de novo. Agora nada é convertido, mas ela ainda leva **cerca de 4 minutos**, porque lê cada arquivo inteiro para saber se ele mudou. A spec dizia "segundos", e estava errada:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
   ```

   Procure `converted in this import: 0` e `kept from the previous import, without converting them again: 14003`. Depois, este comando mostra 0 de novo:

   ```powershell
   $LASTEXITCODE
   ```

6. Abra o visualizador. Na aba **Monstros**, escolha um monstro qualquer: ele aparece animado, com as texturas, como na fatia 6. Feche com `Esc`, com o ponteiro sobre a figura:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

7. No [PR #23](https://github.com/ecologycrw/nexum/pull/23), confira que os 10 checks estão verdes e leia o "Resumo de segurança do PR" (a página "Summary" da execução da CI). Depois da retrospectiva, ele lista 8 arquivos: os 7 de "Travas alteradas e testes removidos", abaixo, e o `docs/ROADMAP.md`. Ele deve dizer "Testes removidos: 0" e nenhum `NOLINT` novo.
8. A hora de fuzzing não aparece nos checks do PR, porque rodou em outros commits. Abra as três rodadas: a [primeira](https://github.com/ecologycrw/nexum/actions/runs/50994341974) tem 12 alvos verdes e o `nexum_authoring_layout` em vermelho, a falha que foi corrigida; a [segunda](https://github.com/ecologycrw/nexum/actions/runs/51012760912) tem esse alvo verde; e a [terceira](https://github.com/ecologycrw/nexum/actions/runs/51239927950), o `muimport_tables` verde.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela. Basta contar o que viu, principalmente se algum número saiu diferente. O PR fica em rascunho até a `/retrospectiva`, e o merge só vem depois dela.

**O resultado (2026-12-23):** você fez o passo a passo e escreveu "Passou tudo". A sua pergunta no meio do teste, sobre o "6 the heights", veio de uma frase ruim no chat, e não do programa nem deste report. O `import-report.txt` do seu cache tem os números esperados.

## Desvios do plano

- **O relatório de uma tabela reaproveitada sai de uma conferência nova, e não do índice** (T17, pela sua decisão "A: conferir de novo (Recomendado)"). É uma exceção à regra da fatia 3, porque o índice não guarda o checksum calculado nem as quantidades. A página do [muimport](../../docs/modules/muimport.md#o-relatório) a descreve.
- **O perfil do `movereq` e os 6 avisos das alturas** (T23, com o seu "Sim, as duas" e a correção da central). O `movereq` tem sempre 4.204 bytes, com a contagem de 0 a 50. O CA-11 e o passo 4 de "Como o dono testa" da spec passaram de 4 para 6 avisos.
- **Todo `.cws` é aberto** (T16), e não só o `World78/CWScript78.cws`, para aparecer na lista dos arquivos sem perfil.
- **A correção no `Engine/Authoring`** (T26), um módulo que o plano aprovado não citava. São cerca de 400 linhas entre a soma da arrumação e o ImGui. As regras vieram do que o ImGui grava. A revisão pôs a linha nos quadros do plano (achado M-4).
- **Três perfis mais rígidos depois da revisão** (achado I-1): o `QuestWords`, o `ServerList` e o `movereq` avisam quando não há nada neles. O plano foi atualizado.
- **O tempo da segunda importação:** o passo 5 de "Como o dono testa" da spec diz "segundos", e são cerca de 4 minutos. O passo a passo deste report já traz o tempo certo.
- **A primeira rodada da hora teve uma falha,** e o CA-13 fechou com três rodadas, como o plano previa nos riscos.
- **A T27 atualizou também** o glossário, o README, o índice dos módulos e a página do Characters, que o CA-14 não lista.
- **Escolhas das sessões onde o plano não dizia,** com o motivo no corpo de cada commit e conferidas pela revisão:
  - toda altura que a leitura recusa é "falhou", nunca "recusado como no original" (T08, `7e56b5e`);
  - depois de uma diferença no tamanho, o checksum não é conferido, e o aviso diz isso (T13 e T14, `ae5c638` e `b8a2a06`);
  - o MPEG 2.5 e a taxa de bits livre não valem, e um MP3 com um quadro só fica "desconhecido" (T19, `2f05834`);
  - o aviso da extensão só aparece quando o conteúdo é de outro tipo conhecido (T21, `2b87ed5`);
  - o teste dos arquivos reais deixa de fora os modelos e as texturas, que a T24 cobre (T23, `49854c5`);
  - o fluxo da hora não tem grupo de concorrência, para um envio novo nunca cancelar uma hora que está rodando (T25, `7136d91`).
- **Nenhum ADR além do [0052](../../docs/adr/0052-grade-de-alturas-e-valores-novos-do-indice.md).** As outras decisões são detalhes da implementação, registrados aqui, nas páginas dos módulos e no [tasks.md](tasks.md).

## Revisão

A revisão independente rodou em 2026-12-22 e 23, pelo subagente `revisor`, sobre o commit `781ed39`, e não mudou nada no Git. Não achou nada crítico, e achou 1 problema importante e 5 menores, todos procedentes. O revisor rodou o `verify` inteiro, viu a CI e as rodadas da hora no GitHub, e comparou o código com as specs da central e com o código do ImGui. Ele não rodou o teste dos arquivos reais nem refez as sabotagens.

**Importante, corrigido:**

- **I-1, um `QuestWords` ou um `ServerList` sem nenhum byte saía como "igual ao perfil".** As duas conferências só olhavam os bytes dentro do laço, então um arquivo vazio, como o de uma cópia interrompida, não dava aviso, e um teste fixava isso. O plano e a central pedem uma conferência mais rígida que a do original. Agora os dois dão um aviso. No mesmo leitor, o `movereq` com a contagem 0 também dá, como a central recomenda. Os testes novos falharam antes da correção, as 3 sabotagens foram pegas, o teste dos arquivos reais passou de novo e o alvo `muimport_tables` rodou a hora de novo (`63e57c8`).

**Menores, corrigidos:**

- **M-3, um teste da engine com números do MU:** um caso do `CacheIndexTest.cpp` usava o tamanho e a contagem de uma tabela real e o tamanho do arquivo das alturas. Ele passou a usar números próprios (`1adf107`).
- **M-4, a arrumação das janelas fora da tabela "Dados de fora" do plano:** a tabela e o quadro dos alvos ganharam a linha (`c0d6612`).

**Menores, virados proposta:**

- **M-1 e M-2, os ajudantes repetidos das leituras e o `ImportReport.cpp` de 821 linhas:** nada está errado no que eles fazem hoje, e a mudança mexeria nas leituras de três alvos de fuzzing. Viraram a [P-0055](../../docs/PROPOSALS.md), para a próxima fatia que mexer nas leituras do `muimport` (`419a3e2`).

**Menor, para a `/retrospectiva`:**

- **M-5, a checagem dos destinos vencidos só conhece o M0:** o M1 só fecha no merge, e o TD-0009 ainda tem o M1 como destino, então mudar a checagem agora a faria falhar. É a trava `scripts/checks/`, que pede o seu "sim". **Feito na retrospectiva de 2026-12-23,** com o seu "Sim, com o lembrete (Recomendado)".

**Os pontos que a coordenação pediu para conferir,** sem outro achado: a `CheckDocking` da T26, comparada com o que o ImGui 1.93.0 grava e lê, sem nenhuma arrumação boa que ela recuse; e as escolhas das sessões, listadas em "Desvios do plano".

## Travas alteradas e testes removidos

**Travas alteradas.** Pela comparação do `git diff --name-only main...HEAD` com a lista de travas do `AGENTS.md`, mudaram 7 arquivos: 5 pela decisão 5 da spec, que você aprovou em 2026-12-20, e mais 2 na retrospectiva, que mudou de novo o `docs_check.py` e o teste dele. O resumo de segurança do PR lista também o `docs/ROADMAP.md`, o que dá 8:

| Trava | O que mudou | Aprovação do dono |
|---|---|---|
| `scripts/checks/nexum_checks/docs_check.py`, `scripts/checks/nexum_checks/cmake_language.py` e o teste `scripts/checks/tests/test_docs_check.py` | a `docs` recusa a etiqueta de um critério num programa que o plano não cita (T01, `26963de`, P-0050) | decisão 5 da spec |
| `.github/workflows/fuzz-hour.yml` e `.github/scripts/fuzz_request.py` (novos) | o fluxo da hora de fuzzing, que só roda a pedido e só tem permissão de ler o repositório (T25, `7136d91`). Os jobs da CI não mudaram | decisões 4 (opção A) e 5 da spec |
| `scripts/checks/nexum_checks/docs_check.py` e o teste `scripts/checks/tests/test_docs_check.py`, de novo, e `.claude/skills/retrospectiva/SKILL.md` | a `docs` recusa o M1 como destino de um item provisório, porque ele fecha com esta fatia, e a skill lembra de fazer o mesmo quando outro marco fechar (achado M-5, P-0042) | "Sim, com o lembrete (Recomendado)", na retrospectiva |
| `.claude/skills/implementar/SKILL.md` | a tarefa que sai do plano o atualiza no mesmo commit (P-0058) | "Aceitar as quatro (Recomendado)", na retrospectiva |

**O documento do dono** que o resumo também lista: o `docs/ROADMAP.md` mudou no `/planejar`, para pôr a fatia 7 em "Agora", junto com a spec aprovada (`1de1faa`), e na retrospectiva, para pô-la em "Concluídas", com o M1 fechado e a fatia 8 como a próxima.

O `cmake/`, o `CMakePresets.json`, o `vcpkg.json`, os hooks, o `tests/visual/approved/` e a `docs/referencia/` não mudaram. Não há nenhum `NOLINT` novo.

**Testes removidos:** nenhum. Em relação à `main`, nenhum teste e nenhum arquivo de teste saiu, e nenhum mudou de nome. No fechamento, o resumo de segurança contava 205 testes adicionados e 0 removidos; a retrospectiva acrescentou 1, o do M1 na `docs`.

**Testes que mudaram de sentido,** com o motivo:

- **Dentro da fatia, pela revisão** (achado I-1, `63e57c8`). Estas expectativas nasceram na própria fatia e não estão na `main`. Elas estavam erradas, e as novas são mais rígidas:
  - no `TableQuantityTest.cpp`, um `QuestWords` e um `ServerList` sem nenhum byte passavam sem aviso, e agora cada um dá um aviso com o motivo. Um caso novo confere que nenhum dos 31 perfis aceita um arquivo vazio;
  - no mesmo arquivo, um `movereq` com a contagem 0 valia como igual ao perfil, e agora é um aviso. O exemplo do arquivo certo passou a ter a contagem 1;
  - o alvo de fuzzing `muimport_tables` exige o mesmo: um arquivo igual ao perfil tem pelo menos um byte, e a contagem do `movereq` vai de 1 a 50.
- **Dentro da fatia, pela correção da central** (T23, `6d07903` e `47393c9`): o teste dos arquivos reais espera a contagem 37 no `movereq` e 6 avisos nas alturas.
- **Em testes que já estavam na `main`,** porque a regra que eles conferem mudou com a spec:
  - no `CacheIndexTest.cpp`, os valores desconhecidos do exemplo passaram de `5` e `3` para `6` e `4`, porque o `5` ("conferido") e o `3` ("altura") agora existem (T05). A semente `unknown-outcome.bin` mudou junto;
  - no `InstallationCheckTest.cpp`, os arquivos não abertos do exemplo passaram de `.mp3` para `.wma`, porque o `.mp3` agora é aberto (T21);
  - no `ImportReportTest.cpp`, os textos fixados ganharam os conferidos e as três partes novas e dizem a versão 2 da conversão (T05, T10, T11, T16, T17, T21 e T22);
  - no `ModelConversionTest.cpp` e no `TextureConversionTest.cpp`, os bytes fixados continuam os da versão 1 da conversão, e a versão que a conversão dá é conferida à parte (T10);
  - no `test_docs_check.py`, dois casos usavam o M1 como exemplo de destino ainda por vir, e passaram a usar o M2, porque o M1 fechou (na retrospectiva).

## Itens provisórios

**Criados** em [TECH_DEBT.md](../../docs/TECH_DEBT.md), cada um com o destino:

| Item | O que é | Destino |
|---|---|---|
| TD-0070 | as tabelas conferidas só pelo tamanho, pelas quantidades e pelo checksum, sem os textos (T16) | M5 |
| TD-0071 | os áudios só identificados pelo cabeçalho, sem o teste até o fim nem a cópia (T21) | M7 |
| TD-0072 | a hora de fuzzing só a pedido, e não toda noite (T25) | M2 |

**Resolvidos:**

| Item | Como foi resolvido |
|---|---|
| TD-0044 | os 13 alvos de fuzzing do M1 rodaram 1 hora cada, sem falha (T26, CA-13) |

**Mudou de destino:** o TD-0021 (o handle de textura sem o depósito) foi do M1 para o M6, pela decisão 6 da spec: ele só importa com dois depósitos de texturas numa tela, o que a interface do M6 deve trazer.

**Mudaram só o texto,** com o mesmo destino: o TD-0026 diz quais 8 alvos ainda não rodaram a hora (M2), e o TD-0045 aponta para os tempos medidos na página do muimport (M3).

O TD-0009 (a conta de máquina) passou do M1 para o M2 na retrospectiva, como a decisão 8 da spec diz.

## Erros e lições

Ocorrências para a `/retrospectiva` decidir o degrau da escada do `docs/WORKFLOW.md`:

1. **Um teste que fixava o comportamento errado** (achado I-1). O caso do arquivo vazio confirmava o que o código fazia, e não o que o plano pedia, "mais rígido que o original". A hora de fuzzing também não o pegou, porque o alvo não exigia isso.
2. **Uma conferência que não bastava** (T26). Desde a fatia 5, a arrumação das janelas era conferida pela soma, e a soma certa não diz que o conteúdo faz sentido. É o mesmo assunto da P-0046, e a CONVENTIONS já ganhou a regra. Os 60 segundos da CI nunca tinham achado a falha; a hora achou.
3. **Números do MU num teste da engine** (achado M-3). A checagem `terms` procura nomes, e não vê números.
4. **O plano atrás do código** (achado M-4). A T26 mexeu num módulo novo, e as tabelas do plano só ganharam a linha na revisão.
5. **Um tempo prometido sem medir:** a spec dizia que a segunda importação levaria "segundos", e a fatia 3 já tinha medido 2 min 6 s.
6. **Um número da documentação viva que ficou para trás:** a revisão acrescentou uma semente das tabelas, e a página do muimport continuou com a quantidade antiga até este fechamento.
7. **O mesmo ajudante copiado cinco vezes** (achado M-1), por sessões diferentes, cada uma no seu leitor.

**Decidido na retrospectiva (2026-12-23):** quatro erros repetem um anterior e viraram regra, aceitas por você ("Aceitar as quatro (Recomendado)"):

- o item 3 é a terceira vez que só a revisão vê o MU na Engine, depois das fatias 3 e 4: virou a [P-0056](../../docs/PROPOSALS.md), uma checagem que procura os números do jogo, para a fatia 8;
- o item 7 repete as fatias 2 e 6: virou a [P-0057](../../docs/PROPOSALS.md), uma checagem que recusa a terceira cópia, também para a fatia 8;
- o item 4 repete o achado 5 da fatia 6: virou a [P-0058](../../docs/PROPOSALS.md), aplicada no `/implementar`;
- os itens 5 e 6 repetem os números errados das fatias 3 e 6: viraram a [P-0059](../../docs/PROPOSALS.md), aplicada na CONVENTIONS e nas páginas.

O item 1 fica como primeira ocorrência nesta forma: o valor esperado do teste saiu do que o código fazia, e não do plano. Um caso que passa pelos 31 perfis e o alvo de fuzzing agora exigem o certo. O item 2 já tem a regra, reforçada na T26: a soma não diz que o conteúdo faz sentido.

**O que funcionou:** o teste com os arquivos reais achou um número errado na própria central, e a tarefa parou para perguntar em vez de mudar o esperado. A hora de fuzzing pagou o custo dela na primeira rodada.

Lições técnicas, sem erro da IA:

- um objeto que o ninja guardou sem dependências não é recompilado quando um cabeçalho muda, e o programa junta duas formas da mesma estrutura. Se um teste cair sem motivo, procure os objetos com `#deps 0` (T21);
- no build de desenvolvimento do Windows, a pilha de depuração preenche toda a memória reservada. Um pedido de 34 GB não falha logo, e quem o pega de pronto é o limite de memória do libFuzzer (T15);
- o GitHub está com falta de máquinas do macOS desde novembro de 2026: um job cancelado sem rodar nada é pedido de novo, e não conta como aprovado (T26).

## Propostas geradas

- **Nova, aberta:** a [P-0055](../../docs/PROPOSALS.md), dos achados M-1 e M-2 da revisão: os ajudantes repetidos das leituras do `muimport` e o relatório em partes, para a próxima fatia que mexer nessas leituras.
- **Aplicadas nesta fatia:** a [P-0050](../../docs/PROPOSALS.md) (a checagem da etiqueta, T01) e a [P-0051](../../docs/PROPOSALS.md) (a segunda rodada com o Direct3D 12, T02).
- **Não acionadas,** como a decisão 8 da spec previa: a P-0053 (o visualizador não mudou) e a P-0037 (nenhuma área nova no módulo MU nem no Kit).
- **Da retrospectiva (2026-12-23):** a P-0056 e a P-0057, para a fatia 8, e a P-0058 e a P-0059, aplicadas. A P-0055 também foi aceita para a fatia 8.

**Para levar à central:** nada. A única pergunta da fatia, a do `movereq`, foi respondida em 2026-12-22.
