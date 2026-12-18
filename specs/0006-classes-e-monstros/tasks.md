# Tarefas da fatia 6

Este arquivo é a memória entre sessões: quem chegar depois lê aqui o que foi feito e continua daqui. Por isso ele é curto. O detalhe de cada tarefa vai para a mensagem do commit, e as provas, para o report.

Legenda: `[ ]` pendente · `[~]` em andamento · `[x]` concluída · `[!]` bloqueada

Cada tarefa tem a primeira linha no formato abaixo, que o hook do início da sessão lê, e no máximo 2 linhas depois dela: o resultado em uma frase e o commit.

- [x] T01: A checagem `docs` recusa, no `docs/TECH_DEBT.md`, o destino "fatia N" cuja spec está `concluida` e o destino "M0", com o motivo e o item; os destinos das propostas ficam de fora (P-0042, trava `scripts/checks/`) (CA-01). Verificação: testes `[0006-CA-01]` em `scripts/checks/tests/test_docs_check.py`, com a sabotagem, e a `docs` passando no repositório.
  - A `docs` recusa, só na coluna "Destino", a "fatia N" com a spec `concluida` (citando a spec) e o "M0", com a linha, o item e o motivo; a origem e os destinos das propostas ficam de fora; 4 testes novos, 3 sabotagens, e a `docs` e o `verify` passaram. Commit: este.
- [x] T02: A checagem `docs` recusa, no plano de uma fatia com a spec `concluida`, um nome da coluna "Alvo de fuzzing" da tabela "Dados de fora (INV-12)" que não está em nenhum `nexum_add_fuzz_target(` de um `CMakeLists.txt`, com o alvo e o plano (P-0046, trava `scripts/checks/`) (CA-02). Verificação: testes `[0006-CA-02]` em `scripts/checks/tests/test_docs_check.py`, com a sabotagem.
  - A `docs` recusa, só nas fatias concluídas, o nome entre crases da coluna que nenhum `nexum_add_fuzz_target(` de um `CMakeLists.txt` declara (fora de comentários e textos), com o plano, a linha e o alvo; um nome com variável vale para cada palavra de um `foreach` do mesmo arquivo; 7 testes novos, 8 sabotagens, e a `docs` e o `verify` passaram. Commit: este.
- [x] T03: O `yyjson` 0.13.0 entre as bibliotecas principais do `vcpkg.json`, com a licença lida no pacote instalado e a linha no THIRD_PARTY (trava `vcpkg.json`) (decisão 1). Verificação: `verify`, com a `structure` vendo a biblioteca nova no THIRD_PARTY.
  - O `yyjson` 0.13.0, da linha de base do projeto, entrou só com a leitura e a conversão de números própria dele, sem a gravação e sem o JSON fora do padrão; a licença lida no pacote é a MIT; sem a linha no THIRD_PARTY, a `structure` recusa a biblioteca, e o `verify` passou. Commit: este.
- [x] T04: O ADR 0050 com a parte da biblioteca, o `yyjson` no INV-10 do ARCHITECTURE e a linha dele em "Ajustes feitos na adoção" de `docs/referencia/README.md` (trava) (decisão 1). Verificação: a checagem `docs` e o `verify`.
  - O [ADR 0050](../../docs/adr/0050-dados-dos-personagens-e-dos-monstros.md) põe o `yyjson` no `Engine/Core`, só na leitura e atrás do leitor neutro; o INV-10, o índice dos ADRs e a linha do THIRD_PARTY o citam, e a trava da cópia da spec ganhou a linha da biblioteca JSON, depois da explicação ao dono e da confirmação que o hook pede; a `docs` e o `verify` passaram. Commit: este.
- [x] T05: A `architecture` aceita o `yyjson` só no `Engine/Core` (a pasta `Private/` e o `CMakeLists.txt`) e o recusa no resto (trava `scripts/checks/`) (CA-03). Verificação: testes `[0006-CA-03]` em `scripts/checks/tests/test_architecture_check.py`, com a sabotagem.
  - A `architecture` aceita o `yyjson.h` e o alvo só na `Private/` e no `CMakeLists.txt` do Core e recusa, com o motivo exato, o cabeçalho (em qualquer caixa) e qualquer palavra começada por `yyjson` num arquivo do CMake, inclusive o `find_package`, no resto, até no `Json.hpp` público e nos testes do Core; 3 testes novos, 7 sabotagens, e o `verify` passou. Commit: este.
- [x] T06: O leitor neutro `Nexum/Core/Json.hpp`: a conferência antes da biblioteca (até 1 MiB, UTF-8 válido, sem o byte 0), o `yyjson` no modo estrito só em `Private/`, a vista de cada valor, o membro repetido recusado e o motivo com a linha e a coluna, sem exceções (CA-03). Verificação: testes `[0006-CA-03]` em `nexum_core_tests` (as leituras e cada recusa com o motivo e a posição), com a sabotagem.
  - O leitor lê até 1 MiB de UTF-8 sem o byte 0 no modo estrito do `yyjson` (só em `Private/Json.cpp` e no `CMakeLists.txt` do Core), dá a vista de cada valor e recusa o membro repetido e cada erro com o motivo do Nexum e a linha e a coluna; 14 casos novos, 11 sabotagens, e o `verify` passou. Commit: este.
- [x] T07: O alvo de fuzzing `nexum_core_json`, com as sementes rodando como teste em todos os sistemas (CA-03). Verificação: o teste das sementes no `ctest` e na CI.
  - O alvo confere o motivo e o lugar de cada recusa, a vista de cada valor, os nomes sem repetição e a ida e a volta por uma forma única, andando sem recursão; 25 sementes próprias (7 aceitas, uma com 100.000 níveis, e 18 recusadas), 3 sabotagens, e o `nexum_core_json_seeds` e o `verify` passaram. Commit: este.
- [ ] T08: O leitor do `characters.json` no `Mu/Characters`: o formato do plano e cada recusa, com o caminho do campo e o motivo (CA-04). Verificação: testes `[0006-CA-04]` em `muonline_tests`, com textos próprios, um caso por recusa do plano, e a sabotagem.
- [ ] T09: O alvo de fuzzing `muonline_characters_data`, com as sementes rodando como teste em todos os sistemas (CA-04). Verificação: o teste das sementes no `ctest` e na CI.
- [ ] T10: O `Games/MuOnline/Data/characters.json` com as 16 ações do jogador e as 7 classes, com as 18 formas e as 5 peças de cada uma, cada número com a fonte da central (CA-04). Verificação: o teste `[0006-CA-04]` que lê o arquivo do repositório, com as contagens, e a conferência entrada por entrada contra as seções 3, 3.2, 3.3 e 9 da spec das animações.
- [ ] T11: Os 17 modelos de monstro, com as 7 ações de cada um, e os 20 monstros no `characters.json`, cada número com a fonte; o ADR 0050 ganha a parte do arquivo (CA-04). Verificação: o mesmo teste, com as contagens completas, e a conferência contra as seções 8.2 a 8.5 da spec das animações e 3 e 6.1 da de luz e materiais.
- [ ] T12: A pasta do programa no `Engine/Platform` (`ProgramFolder`), a pasta `Games/MuOnline/Data/` copiada pelo build para a pasta `data` ao lado do `MuClient` e montada no VFS, e o visualizador lendo o arquivo uma vez, antes do primeiro quadro, com o motivo guardado quando ele falta ou é recusado (CA-04, CA-08). Verificação: testes do `ProgramFolder` em `nexum_platform_tests` e do `MuClient` achando o arquivo pelo VFS, inclusive o que falta e o cortado.
- [ ] T13: As regras do `Mu/Characters`: os estados de um personagem, de um monstro e do Skeleton, com os nomes em português e a ação de cada um, a velocidade (com o andar e o correr da classe) e o modo de fim; entra o item provisório do bônus de velocidade (M4) (CA-06). Verificação: testes `[0006-CA-06]` com o arquivo do repositório (a ação de cada classe em cada estado, a evolução sem mudança e os estados do Skeleton), com a sabotagem.
- [ ] T14: As voltas contra a central: as 7 ações dos 17 modelos de monstro e os exemplos das classes, pelo avanço do `Engine/Animation`, tick a tick, com as velocidades do arquivo do repositório e o número de chaves que a central mediu (CA-05). Verificação: testes `[0006-CA-05]` em `muonline_tests`, com o Hound em 76 ticks e a Elf morta em 29,99 no 67º tick, e a sabotagem.
- [ ] T15: A conferência neutra do `Engine/Animation` de que uma peça cabe num esqueleto: cada osso usado pelos vértices e pelas normais existe, com o mesmo nome e a mesma cadeia de pais até a raiz (CA-07). Verificação: testes `[0006-CA-07]` em `nexum_animation_tests`, cada recusa com a peça, o osso e o motivo, com a sabotagem.
- [ ] T16: O ADR 0051: as três regras de escolha das chaves da P-0039 como o modelo de pose do Classic, no `Engine/Animation`, sem mudar código (decisão 4). Verificação: a checagem `docs`.
- [ ] T17: O `FrameStats` do Render com a parte da cena e a da lista 2D; o log do primeiro quadro e a captura leem só a da cena, e sai o `WithoutTools` do visualizador (P-0047) (CA-11). Verificação: testes `[0006-CA-11]` em `nexum_render_tests` (as duas partes) e em `muonline_tests` (a linha do log), com a sabotagem.
- [ ] T18: O desenho com os dados no `Mu/Assets`: o estado de cada malha com a malha escondida e a de brilho dos dados, na ordem da central; a luz do nível visual (0, 1 e 3) e a do próprio jogador; e o pulso do cabelo pelos ticks e a fração do quadro; o TD-0050 muda de texto (CA-10). Verificação: testes `[0006-CA-10]` em `muonline_tests` com os exemplos do plano (a Ice Queen, o Elite Goblin e o pulso em 0, 1.571 e 4.712 ms), com a sabotagem.
- [ ] T19: A abertura de figuras numa classe própria do `Mu/Viewer`, com o que está aberto e a fila de cargas, tirada do `ModelViewer`, por enquanto só com os modelos soltos (P-0048) (CA-08). Verificação: os testes da troca de modelo da fatia 5 passando, e testes novos da fila (a carga que falha devolve o que já foi carregado, com o motivo).
- [ ] T20: O personagem montado: o `player/player` e as 5 peças da forma, em fila; a pose dele como paleta da cena e cada malha com o `firstBone` dela; a peça recusada pela T15; as texturas na pasta `player`; o cache de teste do visualizador ganha um esqueleto sem malhas e peças próprias; entram os itens provisórios da escala e dos anexos, asas, tecidos e sombra (M4) (CA-07, CA-08). Verificação: testes `[0006-CA-07]` e `[0006-CA-08]` em `muonline_tests`, com a peça que falta e a recusada, e a sabotagem.
- [ ] T21: O monstro e o Skeleton: o modelo do monstro com a pasta, as malhas e a luz dos dados, e o Skeleton com o `skill/skeleton01` sobre a pose do corpo dele; o TD-0046 e o TD-0051 perdem a parte dos corpos e dos monstros, e entram os itens provisórios do brilho parado do Ice Monster (M3), da força sem o fade-in (M4) e dos efeitos (M5) (CA-08, CA-10). Verificação: testes `[0006-CA-08]` e `[0006-CA-10]` com a `SceneList` de um quadro (as malhas e a luz de cada uma), com a sabotagem.
- [ ] T22: A cena de prova das peças, `visual_proof_0006_puppet_parts`: o boneco da fatia 4 separado em peças sobre um esqueleto sem malhas, comparado com a `0004-model-viewer.png` (CA-07). Verificação: a imagem aberta e comparada com o `docs/VISUAL.md`, e o teste da cena no `verify` e na CI dos 3 sistemas.
- [ ] T23: Os painéis Personagens (as 7 classes com as formas) e Monstros (os 20, com o número, o mapa e o nível, com a fonte), em abas junto do Modelos; escolher abre a figura no lugar da anterior, e um arquivo de dados inválido aparece com o motivo (CA-08). Verificação: testes `[0006-CA-08]` com cliques de mentira, com a sabotagem.
- [ ] T24: O painel Animações com os estados da figura e o número da ação, e o Controles com a velocidade e o modo de fim do jogo e a fonte, a troca à mão e "Voltar à do jogo"; sai o TD-0055 e entra o item provisório do estado escolhido à mão, sem o ciclo do servidor (M4) (CA-08, CA-09). Verificação: testes `[0006-CA-08]` e `[0006-CA-09]` dos dois painéis, com um modelo solto funcionando como na fatia 5.
- [ ] T25: O inspetor da figura: as peças, os dados de cada ação e a fonte (CA-08). Verificação: testes do inspetor com um personagem e com um monstro.
- [ ] T26: O quadro sem memória com a casca, os painéis e as figuras: 1.000 quadros com um personagem de 5 peças animando e 1.000 com um monstro com brilho (CA-12). Verificação: o `ViewerFrameAllocationTest.cpp` em `muonline_frame_allocation_tests` e a CI nos 3 sistemas.
- [ ] T27: A cena de prova da casca com os painéis novos (`visual_proof_0006_authoring_shell`, no lugar da 0005), mostrada ao dono, com o comando para ele copiar a imagem aprovada (trava `tests/visual/approved/`: só o dono mexe nela) (CA-13). Verificação: a imagem aberta e comparada com o `docs/VISUAL.md`, o teste da cena com a imagem aprovada e a cena da fatia 4 igual.
- [ ] T28: O teste do cache real, `muonline_real_cache_tests`, com o `NEXUM_REAL_CACHE`: as 90 peças das 18 formas com os vértices e os triângulos da central, os ossos delas contra o `player/player` e as ações dos 17 modelos de monstro e do `skill/skeleton01` (CA-14). Verificação: o teste rodado no computador do dono, com a saída copiada, e pulado na CI.
- [ ] T29: A verificação manual do dono, com o cache real: as 7 classes, algumas evoluções e os 20 monstros, em cada estado, com os triângulos do primeiro quadro (o corpo do Dark Lord, o Bull Fighter e o Elite Bull Fighter) e o tempo de quadro copiados da saída (CA-15). Verificação: registrada aqui e no report.
- [ ] T30: A documentação viva: as páginas do Core, do Platform, do Animation, do Render, do MU e do visualizador, o ARCHITECTURE, o VISUAL, o THIRD_PARTY, o TECH_DEBT, as propostas da fatia e o STATUS. Verificação: a checagem `docs` e o `verify`.

## Etapas

Depois das tarefas, cada etapa do ciclo marca a sua linha quando termina, com a data e, na revisão, o commit. O hook do início da sessão lê esta lista para dizer a etapa e o próximo passo (`docs/WORKFLOW.md`).

- [ ] Revisão (`/revisar`)
- [ ] Fechamento (`/fechar`)
- [ ] Teste do dono
- [ ] Retrospectiva (`/retrospectiva`)

## Decisões do dono

Cada escolha que o dono fez durante a fatia, com as palavras dele e a tarefa: o que mudou e por quê. Nenhuma decisão do dono fica só no meio do texto de uma tarefa. Ligar ou não o aviso automático da CI (Auto-fix) não entra aqui: ele vale só para a sessão que o ligou.

*(nenhuma)*

As 10 decisões da aprovação da spec, em 2026-12-17, estão na [spec](spec.md#decisões-desta-fatia).

## Bloqueios

*(nenhum)*

## Prova visual

Uma linha por imagem da cena de prova: o que a IA viu, inclusive o que ficou ruim. A descrição completa vai para o report. Se a fatia não muda o que aparece na tela: "não se aplica".

## Revisão

Achados do revisor e o que foi feito com cada um, uma linha por achado. Preenchido pelo `/revisar`. O `/fechar` move a lista para o report e deixa aqui só o link.

## Notas para a próxima sessão

Contexto que a próxima sessão precisa saber e que não está em outro lugar. Quando o assunto já está numa página de módulo, no guia do dev, num ADR ou no plano, a nota é só o link. O `/fechar` tira as notas que a documentação viva passou a cobrir.

Os desvios do plano e as travas alteradas não ficam aqui: vão direto para o report.

- **Onde parou (2026-12-17):** da T01 à T07 estão feitas. O PR em rascunho da fatia é o [PR #21](https://github.com/ecologycrw/nexum/pull/21); não abra outro para esta branch. A próxima tarefa é a T08, o leitor do `characters.json` no `Mu/Characters`.
- **O alvo `nexum_core_json` (T07, para a T09 e a T30):** o `Engine/Core/Tests/JsonFuzzTest.cpp` é o modelo para o `muonline_characters_data` da T09: ele anda pelos valores com uma pilha própria e lê os textos inteiros pelo `ReadJson`. A T30 põe o alvo na linha do `Engine/Core` do ARCHITECTURE e no parágrafo dos testes de `docs/modules/core.md`, ao lado do `nexum_core_parse_version`.
- **O leitor de JSON (T06, para a T07 e a T08):** o uso e as regras estão nos comentários de `Engine/Core/Public/Nexum/Core/Json.hpp`. Os `Items()` e os `Members()` andam só num `for` sobre o intervalo: os iteradores não têm `value_type`, que a regra de nomes do `.clang-tidy` recusa, e por isso os algoritmos de `std::ranges` não os aceitam. Um texto pode ter listas aninhadas até 524.288 níveis dentro de 1 MiB: quem percorre os valores, como o alvo de fuzzing da T07, anda sem recursão (com uma pilha própria), senão a pilha do programa estoura. Os nomes do MU ficam fora dos testes do Core (a `terms` recusa, por exemplo, o nome de uma classe).
- **O `yyjson` e a `architecture` (T05, para a T06 e a T07):** o `#include <yyjson.h>` só passa em `Engine/Core/Private/`, e qualquer palavra começada por `yyjson` num arquivo do CMake (o `yyjson::yyjson`, o `find_package(yyjson ...)` e as variáveis do pacote) só passa no `Engine/Core/CMakeLists.txt` e na `Private/`. Então o `find_package(yyjson CONFIG REQUIRED)` e o `PRIVATE_DEPS yyjson::yyjson` vão no `Engine/Core/CMakeLists.txt` (o `CMakeLists.txt` da raiz não é conferido, mas é trava); os testes e o alvo de fuzzing do Core (`Engine/Core/Tests/`) usam só o `Json.hpp` e ligam só o `Nexum::Core`. O nome `nexum_core_json` passa.
- **O `yyjson` instalado (T03):** o pacote vem sem a gravação e sem o JSON fora do padrão, e o alvo `yyjson::yyjson` (`find_package(yyjson CONFIG REQUIRED)`) já traz `YYJSON_DISABLE_WRITER` e `YYJSON_DISABLE_NON_STANDARD`: na T06, as opções `YYJSON_READ_ALLOW_*` não têm efeito, e o modo estrito é o da biblioteca.
- **O ADR 0050 pela metade (T04, para a T11):** o arquivo e o título já são os finais, mas o texto tem só a parte da biblioteca (decisão 1). Na T11, a parte do arquivo de dados (decisão 2) entra na "Decisão", nas "Consequências" e nas "Alternativas"; sai a última frase do "Contexto", que diz que essa parte entra depois; e o parágrafo do [índice dos ADRs](../../docs/adr/README.md) passa a dizer que o ADR 0050 também registra os dados dos personagens e dos monstros.
- **A sabotagem sem editar a trava:** um roteiro na pasta temporária da sessão troca a função em memória e roda os testes pelo nome exato (o `guard-bash` bloqueia comandos que copiam ou mudam caminhos de trava). Uma falha dentro de `subTest` tem outro nome no resultado do `unittest`: conte pelo método do teste. O `verify` levou de 13 a 19 minutos.
- **Para a T07 e a T09:** desde a T02, a `docs` só aceita a spec `concluida` se o `nexum_core_json` e o `muonline_characters_data` estiverem num `nexum_add_fuzz_target(` de um `CMakeLists.txt`. No laço dos leitores de `Games/MuOnline/Tests/CMakeLists.txt`, acrescentar `"CharactersData;characters_data"` já conta.
- **Os arquivos reais:** o visualizador lê só o cache convertido (INV-08). O cache, as capturas dos modelos reais e o caminho da pasta do dono nunca entram num arquivo do projeto, num commit ou no report (INV-17).
- **Rodar um programa do Nexum à mão:** com `NEXUM_FAILURES_AS_TEXT=1` ([guia de desenvolvimento](../../docs/setup/DEV.md#testes-sem-as-janelas-de-falha-do-windows)).
