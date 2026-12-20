# Tarefas da fatia 7

Este arquivo é a memória entre sessões: quem chegar depois lê aqui o que foi feito e continua daqui. Por isso ele é curto. O detalhe de cada tarefa vai para a mensagem do commit, e as provas, para o report.

Legenda: `[ ]` pendente · `[~]` em andamento · `[x]` concluída · `[!]` bloqueada

Cada tarefa tem a primeira linha no formato abaixo, que o hook do início da sessão lê, e no máximo 2 linhas depois dela: o resultado em uma frase e o commit.

- [ ] T01: A checagem `docs` recusa, no plano de uma fatia de número 7 ou mais com a spec `concluida`, a etiqueta `[NNNN-CA-xx]` da fatia num teste cujo programa a linha do critério no quadro "Testes" não cita entre crases na coluna "Como é provado", e o arquivo com a etiqueta cujo programa ela não acha, com o plano, o critério, o arquivo e o programa (P-0050, trava `scripts/checks/`) (CA-01). Verificação: testes `[0007-CA-01]` em `scripts/checks/tests/test_docs_check.py`, um repositório de exemplo por caso do plano, com a sabotagem, e a `docs` passando no repositório.
- [ ] T02: A segunda rodada, só no Windows, dos três programas de memória com a placa (`nexum_render_allocation_tests`, `nexum_authoring_allocation_tests` e `muonline_frame_allocation_tests`): o teste `<programa>_direct3d12` do CTest, com o Vulkan escondido e `NEXUM_EXPECTED_GPU_BACKEND=direct3d12`, lida por um ajudante de `tests/support`, e um caso em cada programa que confere o backend do `GpuDevice`; a regra entra na seção "Testes" da CONVENTIONS (P-0051) (CA-02). Verificação: testes `[0007-CA-02]` nos três programas, as duas rodadas no `verify`, e a sabotagem (a segunda rodada sem esconder o Vulkan falha dizendo que abriu no Vulkan).
- [ ] T03: A grade de alturas `.nxheight`, versão 1, no `Engine/Assets` (`HeightField.hpp`): `WriteHeightField`, `ParseHeightField` e `ParseHeightFieldOrigin`, com o cabeçalho de 52 bytes, cada recusa do plano com o motivo exato e o lugar, e a conta do tamanho antes de pedir memória (CA-03). Verificação: testes `[0007-CA-03]` em `nexum_assets_tests` (a grade de 3 × 2 em 76 bytes fixados e conferidos por uma conta à parte em Python, a ida e a volta, a origem e cada recusa) e em `nexum_assets_allocation_tests`, com a sabotagem.
- [ ] T04: O alvo de fuzzing `nexum_assets_height_field`, que grava e lê de novo cada grade aceita, com sementes de conteúdo próprio rodando como teste em todos os sistemas (CA-03, CA-10). Verificação: o teste das sementes no `ctest` e o alvo no `targets.txt` do `linux-fuzz` (os 60 segundos na CI).
- [ ] T05: O índice do cache com a situação `5`, "conferido" (`CacheOutcome::Checked`, sem resultado), e o resultado `3`, "altura" (`CacheResultKind::HeightField`), na mesma versão do formato, com sementes novas no `nexum_assets_cache_index` (CA-04). Verificação: testes `[0007-CA-04]` em `nexum_assets_tests` (os valores novos, a recusa dos valores acima deles e o índice de 5 entradas de hoje, de 396 bytes, lido igual) e em `muonline_tests` (a lista dos modelos sem as entradas novas), com a sabotagem.
- [ ] T06: O ADR 0052: a grade de alturas, os dois valores novos do índice e a versão da conversão 2, citando o ADR 0044, com a linha no índice dos ADRs (decisão 1, CA-14). Verificação: a checagem `docs` e o `verify`.
- [ ] T07: A leitura do `TerrainHeight.OZB` em `Formats/Height` do `muimport`: o modo pela pasta (`World43`, `World64` e `World67` de 24 bits; `World56` com × 3,0; as outras de 8 bits, com × 1,5), as recusas pelo tamanho do modo (66.620 e 196.666 bytes) e os avisos dos bytes que sobram, do cabeçalho que não é o do BMP do modo e do valor único (CA-05). Verificação: testes `[0007-CA-05]` em `muimport_tests` com os dois arquivos sintéticos da central (os SHA-256 e as alturas dos exemplos do plano), o modo de cada pasta, cada recusa e cada aviso, com a sabotagem.
- [ ] T08: A conversão das alturas (`Convert/HeightConversion`), da grade lida à grade `.nxheight` com a versão da conversão e o SHA-256 da fonte, e o nome no cache, `heights/<caminho>.nxheight` em minúsculas, na regra do `Mu/Assets/CacheNames.hpp`, ao lado da dos modelos e das texturas (CA-06). Verificação: testes `[0007-CA-06]` em `muimport_tests` (a grade convertida e lida de novo, e o nome `heights/world1/terrainheight.nxheight`), com a sabotagem.
- [ ] T09: O alvo de fuzzing `muimport_ozb`, que converte cada entrada válida, grava a grade e a lê de novo, igual, com sementes de conteúdo próprio rodando como teste em todos os sistemas (CA-05, CA-10). Verificação: o teste das sementes no `ctest` e o alvo no `targets.txt` do `linux-fuzz`.
- [ ] T10: As alturas no `check` e no `import`: só o `World{N}/TerrainHeight.OZB` logo abaixo da pasta de dados reconhecido em `App/SourceFiles` (outro `.OZB` fica na contagem dos não abertos), a entrada "convertido" com o resultado "altura" e a contagem `bits`, o `check` somando as alturas ao tamanho do cache, e a versão da conversão 2 (`Convert/ConversionVersion.hpp`) (CA-06). Verificação: testes `[0007-CA-06]` em `muimport_tests` (o `check`, o `import`, a segunda importação sem regravar, a interrupção com uma altura e a versão 2 refazendo tudo uma vez), com a sabotagem.
- [ ] T11: A parte das alturas no resumo do terminal e no `import-report.txt`: as convertidas, as reaproveitadas e as que falharam, por modo, e os avisos de cada arquivo; uma altura que falha dá o código de saída 1 (CA-06). Verificação: testes `[0007-CA-06]` em `muimport_tests` com o relatório gravado, byte a byte, e o código de saída.
- [ ] T12: A BUX (a chave `FC CF AB`, contínua e por registro) e o checksum em `uint32` em `Formats/Table` (CA-07). Verificação: testes `[0007-CA-07]` em `muimport_tests` com os 5 vetores do plano, inclusive o de nenhum byte (`0x00FE3A00`), com a sabotagem.
- [ ] T13: Os perfis das tabelas de tamanho fixo do quadro do plano (do `Gate` ao `credit`, o `Skill` com os dois tamanhos e os antigos `Item`, `Dialog`, `ItemTooltip`, `ItemTooltipText` e `ItemLevelTooltip`), reconhecidas pelo caminho sem diferenciar maiúsculas e nos idiomas `Eng`, `Por` e `Spn`, com o tamanho e o checksum sobre os bytes cifrados; o `Filter` só com aviso (CA-07). Verificação: testes `[0007-CA-07]` em `muimport_tests` com um arquivo de cada perfil escrito pelo teste e cada diferença como aviso com o motivo, com a sabotagem.
- [ ] T14: Os perfis com quantidades: o `Mix` (as 14 do cabeçalho decifrado, cada uma até 1.000), o `pet`, o `QuestWords`, o `movereq`, o `World74/CWScript74.cws` e os antigos `BuffEffect`, `Text`, `ServerList` e `MonsterSkill`, com as contas em 64 bits contra os bytes que restam antes de qualquer memória (CA-07). Verificação: testes `[0007-CA-07]` em `muimport_tests` com os tamanhos do plano (65.000; 2.512; 4.204; 288) e cada quantidade fora do limite, com a sabotagem.
- [ ] T15: O alvo de fuzzing `muimport_tables`, com sementes de conteúdo próprio rodando como teste em todos os sistemas (CA-07, CA-10). Verificação: o teste das sementes no `ctest` e o alvo no `targets.txt` do `linux-fuzz`.
- [ ] T16: As tabelas no `check` e no `import`: a entrada "conferido" com as contagens `records` e `checksum`; um `.bmd` sem perfil no caminho de hoje (modelo ou "outro conteúdo"); o `World78/CWScript78.cws` como "outro conteúdo"; o `NpcName_<L>.txt`, a loja, o `Gameguard.csr`, o `Enc1.dat` e o `Dec2.dat` sem abrir; e o item provisório das tabelas conferidas sem os textos (M5) (CA-07). Verificação: testes `[0007-CA-07]` em `muimport_tests` com uma instalação de teste, com a sabotagem.
- [ ] T17: A parte das tabelas no relatório: cada perfil e idioma com o arquivo, o tamanho, o checksum gravado e o calculado, as quantidades e "igual ao perfil" ou cada diferença; os perfis que faltam (sem o minimapa) e os `.bmd` e `.cws` sem perfil, pelo caminho (CA-08). Verificação: testes `[0007-CA-08]` em `muimport_tests` com o relatório gravado, byte a byte.
- [ ] T18: A identificação do WAV em `Formats/Audio`: os pedaços do RIFF/WAVE até o `fmt ` e o `data` (no máximo 1.000), o PCM (também o `0xFFFE` com o subformato PCM), o ADPCM (`2` e `0x11`) e "outro WAV" com aviso, com os canais, a taxa e os bits por amostra (CA-09). Verificação: testes `[0007-CA-09]` em `muimport_tests` com WAV escritos pelo teste, cada tipo e cada cabeçalho cortado, com a sabotagem.
- [ ] T19: A identificação do MP3 (com e sem a etiqueta ID3v2, o primeiro quadro nos primeiros 64 KiB e o segundo cabeçalho onde o primeiro termina) e do Ogg Vorbis (a primeira página e o pacote de identificação; "outro Ogg" com aviso) (CA-09). Verificação: testes `[0007-CA-09]` em `muimport_tests` com arquivos escritos pelo teste, os tipos desconhecidos e os cabeçalhos cortados, com a sabotagem.
- [ ] T20: O alvo de fuzzing `muimport_audio`, com sementes de conteúdo próprio rodando como teste em todos os sistemas (CA-09, CA-10). Verificação: o teste das sementes no `ctest` e o alvo no `targets.txt` do `linux-fuzz`.
- [ ] T21: Os áudios no `check` e no `import`: cada `.wav`, `.mp3` e `.ogg`, em qualquer pasta, com o tipo pelo conteúdo e o aviso quando ele não é o da extensão; a entrada "conferido" com o tipo e os números; o hash de cada pasta com áudios logo abaixo da pasta de dados; e o item provisório dos áudios só identificados pelo cabeçalho (M7) (CA-09). Verificação: testes `[0007-CA-09]` em `muimport_tests`, com o hash da pasta própria do plano (`b7430f6b…`), com a sabotagem.
- [ ] T22: A parte dos áudios no relatório: quantos de cada tipo, por canais e por taxa, os avisos de cada arquivo e o hash de cada pasta; um aviso de áudio não muda o código de saída (CA-09). Verificação: testes `[0007-CA-09]` em `muimport_tests` com o relatório gravado, byte a byte.
- [ ] T23: O teste dos arquivos reais, `muimport_real_data_tests` (etiqueta `real-data`, pulado sem `NEXUM_REAL_DATA`): as 48 alturas (45 de 8 bits e 3 de 24, a `World11` toda em 285, a `World19` toda em 0 e os 4 avisos), as tabelas com os números do achado da central, e os 911 efeitos e as 47 músicas com os dois hashes de pasta (CA-11). Verificação: o teste rodado com a pasta liberada, com a saída no corpo do commit, e pulado no `verify` e na CI.
- [ ] T24: A importação da pasta liberada, pela IA: o `check` e o `import` terminam com 0, os números do CA-15 da fatia 3 continuam iguais, e somam-se as 48 alturas, as tabelas conferidas e os 958 áudios; a segunda importação não regrava nada, dois caches feitos do zero ficam iguais byte a byte, e a instalação não muda (CA-12). Verificação: a saída dos comandos, sem o caminho da pasta, no corpo do commit, para o report.
- [ ] T25: O fluxo `fuzz-hour.yml` (opção A da decisão 4, trava `.github/`) e o pedido `tests/fuzz/one-hour.txt` com os 13 alvos: disparado pelo envio de uma branch `fatia/**` que muda o pedido, e à mão; a compilação uma vez no Linux com o `linux-fuzz`, um nome desconhecido falhando o job, e um job por alvo, com `-max_total_time=3600`, o limite de 90 minutos e a entrada que falhar guardada; e o item provisório da hora só a pedido, e não toda noite (M2) (CA-13). Verificação: o `verify` e a rodada disparada pelo envio desta tarefa.
- [ ] T26: A hora de cada um dos 13 alvos do M1 sem falha, na rodada do `fuzz-hour`; uma falha vira semente e correção com teste, e o alvo roda a hora de novo; o TD-0044 sai do TECH_DEBT (CA-13). Verificação: os 13 jobs verdes, com o link da rodada e o tempo de cada alvo anotados para o report; um job cancelado não conta.
- [ ] T27: A documentação viva (CA-14): a ARCHITECTURE com os alvos novos, as páginas `assets` (a grade e os valores novos do índice, byte a byte), `muimport` e `mu-assets`, o guia de desenvolvimento (o teste dos arquivos reais e o pedido da hora de fuzzing), o TECH_DEBT (o TD-0021 no M6 e os itens provisórios novos, cada um com destino), as propostas (o resultado da P-0050 e da P-0051) e o STATUS. Verificação: a checagem `docs` e o `verify`.

## Etapas

Depois das tarefas, cada etapa do ciclo marca a sua linha quando termina, com a data e, na revisão, o commit. O hook do início da sessão lê esta lista para dizer a etapa e o próximo passo (`docs/WORKFLOW.md`).

- [ ] Revisão (`/revisar`)
- [ ] Fechamento (`/fechar`)
- [ ] Teste do dono
- [ ] Retrospectiva (`/retrospectiva`)

## Decisões do dono

Cada escolha que o dono fez durante a fatia, com as palavras dele e a tarefa: o que mudou e por quê. Nenhuma decisão do dono fica só no meio do texto de uma tarefa. Ligar ou não o aviso automático da CI (Auto-fix) não entra aqui: ele vale só para a sessão que o ligou.

*(nenhuma)*

As 8 decisões da aprovação da spec, em 2026-12-20, com a opção A do fuzzing, estão na [spec](spec.md#decisões-desta-fatia).

## Bloqueios

*(nenhum)*

## Prova visual

Não se aplica: a tela não muda ([spec](spec.md#prova-visual)).

## Revisão

Achados do revisor e o que foi feito com cada um, uma linha por achado. Preenchido pelo `/revisar`. O `/fechar` move a lista para o report e deixa aqui só o link.

## Notas para a próxima sessão

Contexto que a próxima sessão precisa saber e que não está em outro lugar. Quando o assunto já está numa página de módulo, no guia do dev, num ADR ou no plano, a nota é só o link. O `/fechar` tira as notas que a documentação viva passou a cobrir.

Os desvios do plano e as travas alteradas não ficam aqui: vão direto para o report.

- **Onde parou (2026-12-20):** a lista de tarefas foi criada, e o PR em rascunho é o [PR #23](https://github.com/ecologycrw/nexum/pull/23), que fica em rascunho até a `/retrospectiva` (P-0049). A próxima tarefa é a T01, que muda a trava `scripts/checks/`: antes da edição, explique ao dono por que ela é necessária (o hook pede a confirmação dele).
- **As travas da fatia (decisão 5):** só `scripts/checks/` (T01) e `.github/` (T25). A T02 declara a segunda rodada nos `CMakeLists.txt` das pastas de teste dos três programas, que não são travas. Se ela precisar mudar `cmake/` ou o `CMakePresets.json`, é uma trava fora da decisão 5: pare e escreva a pergunta em "Bloqueios".
- **As etiquetas (P-0050):** a `[0007-CA-xx]` vai só nos programas e nos arquivos que a coluna "Como é provado" do [quadro "Testes" do plano](plan.md#testes) cita para aquele critério. A checagem da T01 confere isso no `/fechar`.
- **Os arquivos reais (decisão 2):** o `muimport` e os testes dele passam a abrir também `.OZB`, `.cws`, `.wav`, `.mp3` e `.ogg` da pasta liberada; os arquivos de texto dela continuam fechados. O caminho da pasta, o cache e qualquer saída com o caminho nunca entram num arquivo do projeto, num commit ou no report (INV-17).
- **Compilar um alvo só:** um roteiro na pasta temporária da sessão importa o `scripts/dev.py`, pega o `dev.build_environment()` e roda, com esse ambiente, o `cmake --build --preset windows-dev --target <alvo>` e o `ctest --preset windows-dev -R "^<alvo>$"`. Nunca o `cmake` direto no terminal: fora desse ambiente, ele apagou a configuração de `build/windows-dev` na T07 da fatia 6.
- **A sabotagem sem editar a trava:** um roteiro na pasta temporária da sessão troca a função em memória e roda os testes pelo nome exato (o `guard-bash` bloqueia comandos que copiam ou mudam caminhos de trava). No filtro `--test-case=` do doctest, a vírgula separa filtros: escape as vírgulas do nome (`\,`), senão nenhum caso roda e o programa sai com 0. O `verify` levou de 13 a 19 minutos na fatia 6, e a T02 soma cerca de 50 segundos.
- **Rodar um programa do Nexum à mão:** com `NEXUM_FAILURES_AS_TEXT=1` ([guia de desenvolvimento](../../docs/setup/DEV.md#testes-sem-as-janelas-de-falha-do-windows)).
