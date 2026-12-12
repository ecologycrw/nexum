# Tarefas da fatia 5

Este arquivo é a memória entre sessões: quem chegar depois lê aqui o que foi feito e continua daqui. Por isso ele é curto. O detalhe de cada tarefa vai para a mensagem do commit, e as provas, para o report.

Legenda: `[ ]` pendente · `[~]` em andamento · `[x]` concluída · `[!]` bloqueada

Cada tarefa tem a primeira linha no formato abaixo, que o hook do início da sessão lê, e no máximo 2 linhas depois dela: o resultado em uma frase e o commit.

- [x] T01: O passo `tidy` do `scripts/dev.py` pede ao `clang-tidy` os `clang-diagnostic-*` com `-Wextra`, `-Wpedantic`, `-Wconversion`, `-Wsign-conversion` e `-Wshadow`, como erro, nos fontes (com as regras de hoje) e nos testes (só os avisos); os avisos que aparecerem são corrigidos na mesma tarefa (P-0040, trava `scripts/dev.py`) (CA-01). Verificação: testes do `scripts/dev.py` com a sabotagem, o `verify` com um arquivo sabotado à mão e o tempo do passo antes e depois, copiado da saída.
  - O `tidy` analisa 141 fontes e 154 testes com os avisos do Linux, sem nenhum aviso no código de hoje, e o `.clang-tidy` olha também os cabeçalhos de `tests/`; um fonte e um teste sabotados, aceitos pelo MSVC com `/W4 /WX`, fizeram o passo falhar com `clang-diagnostic-sign-conversion` e `clang-diagnostic-missing-designated-field-initializers`; o passo foi de 149,2 s para 243,4 s no `verify`; 7 testes novos, 5 sabotagens. Commit: este.
- [x] T02: A checagem que recusa um roteiro do CMake rodado com `-P` sem `cmake_minimum_required(VERSION 3.28)` (P-0040, trava `scripts/checks/`) (CA-01). Verificação: testes `[0005-CA-01]` da checagem em `scripts/checks/tests/`, com a sabotagem.
  - A checagem `cmake-scripts` segue cada `-P` dos arquivos do CMake, inclusive por variáveis do `set()` e do `-D`, e recusa o roteiro cujo primeiro comando não é o `cmake_minimum_required` do `CMakeLists.txt` principal e o `-P` que ela não consegue seguir; os 9 roteiros sem a linha a ganharam, e os testes deles passaram também com o CMake 3.29; 19 testes novos, 5 sabotagens. Commit: este.
- [x] T03: O Dear ImGui 1.93.0 (`imgui[docking-experimental]`) entre as bibliotecas principais do `vcpkg.json`, com a licença lida no pacote instalado e a linha no THIRD_PARTY (trava `vcpkg.json`) (decisão 3). Verificação: `verify`, com a `structure` vendo a biblioteca nova no THIRD_PARTY.
  - O ImGui 1.93.0, da linha de base do projeto, entrou com a opção `docking-experimental` e sem os ligadores. A licença lida no pacote é a MIT, a mesma das duas fontes de letras dele, e os arquivos do stb deixam escolher entre a MIT e o domínio público. Sem a linha no THIRD_PARTY, a `structure` recusa a biblioteca, e o `verify` passou. Commit: este.
- [x] T04: O ADR 0049, o texto novo do INV-10 no ARCHITECTURE e a linha do ImGui em "Ajustes feitos na adoção" de `docs/referencia/README.md` (trava) (decisão 1). Verificação: a checagem `docs` e o `verify`.
  - O [ADR 0049](../../docs/adr/0049-imgui-no-engine-authoring.md) põe o ImGui no `Engine/Authoring`, só no build de desenvolvimento, com o cabeçalho único, as duas peças neutras e a regra dos comandos que se desfazem; o INV-10 e o índice dos ADRs o citam, e a trava da cópia da spec ganhou a linha do dono do ImGui, com a confirmação do dono; a `docs` e o `verify` passaram. Commit: este.
- [x] T05: A `architecture` aceita o ImGui só no `Engine/Authoring` (a pasta `Private/`, o `CMakeLists.txt` e o `Gui.hpp`) e o recusa no resto, inclusive no `Engine/Debug`; a `structure` recusa o `Engine/Authoring` fora do bloco do modo de autoria do `CMakeLists.txt` principal (trava `scripts/checks/`) (CA-02). Verificação: testes `[0005-CA-02]` das duas checagens, com a sabotagem.
  - A `architecture` aceita o ImGui só nos três lugares do ADR 0049, e o `imgui_internal.h` e os arquivos do stb do ImGui só na `Private/`, e os recusa no resto, inclusive no `Engine/Debug`; a `structure` recusa o `Engine/Authoring` fora do bloco `if(NEXUM_AUTHORING)` e lê o `CMakeLists.txt` principal com o leitor do CMake da T02; o INV-19 cita a checagem; 6 testes novos, 5 sabotagens. Commit: este.
- [x] T06: O módulo `Engine/Authoring` com o mínimo: o contexto do ImGui, a memória pedida pelo `new` global, o arquivo próprio do ImGui desligado, o cabeçalho único `Nexum/Authoring/Gui.hpp` e a marca da casca no log (CA-03, CA-14). Verificação: `nexum_authoring_tests`, com o contador vendo a memória do ImGui, e o build de jogador sem o módulo.
  - O `Engine/Authoring` entra só no bloco do modo de autoria, com o `ToolShell` (o contexto do ImGui, a memória pelo `std::allocator`, o `imgui.ini` e o log do ImGui desligados, e a marca no log) e o `Gui.hpp`; 6 testes em dois programas, o `nexum_authoring_tests` e o `nexum_authoring_allocation_tests` (o contador troca o `new` do programa inteiro), e 3 sabotagens; o build de jogador não compila o módulo. Commit: este.
- [x] T07: O evento `TextTyped` do `Engine/Platform` (até 32 bytes de UTF-8, cortado sempre entre letras), ligar e desligar a digitação numa janela e o texto nos eventos de mentira, com a recusa do que não é UTF-8 (CA-04). Verificação: testes `[0005-CA-04]` em `nexum_platform_tests`.
  - O `TextTyped` traz o texto no próprio evento (`TypedText`, 32 bytes), só enquanto a janela está com a digitação ligada (`Window::StartTextInput`, `StopTextInput` e `IsTakingText`), cortado entre letras; o texto de mentira vai pelo `SendSyntheticText`, que recusa o vazio, o byte nulo, o que não é UTF-8 e a janela sem digitação, com o motivo; 4 testes novos, 4 sabotagens. Commit: este.
- [x] T08: A pasta de usuário do programa no `Engine/Platform` (`UserFolder`, pelo `SDL_GetPrefPath`) (CA-04). Verificação: o teste `[0005-CA-04]` que pede a pasta, grava e apaga um arquivo nela.
  - O `UserFolder(organização, programa)` dá a pasta pelo `SDL_GetPrefPath`, criada se falta e sem a barra do fim, e recusa com o motivo, antes de perguntar ao sistema, um nome que não é só letras e números do ASCII e espaços (vazio, com espaço numa ponta, com `/`, `\` ou `..`); 2 testes novos, com a pasta `Nexum Tests/Platform Tests`, que não fica para trás, e 2 sabotagens. Commit: este.
- [x] T09: A `OverlayList` do `Engine/Render`: o vértice de 20 bytes, os comandos, a capacidade fixa (131.072 vértices, 262.144 índices, 2.048 comandos) e as recusas com o motivo exato (CA-05). Verificação: testes `[0005-CA-05]` das recusas e da lista cheia de novo sem pedir memória.
  - A `OverlayList` guarda os vértices de 20 bytes no arranjo do ImGui, os índices de 16 bits e os comandos, com a memória pedida uma vez ao nascer, e recusa com o motivo exato, sem mudar nada, o que não cabe, o retângulo de corte negativo, o comando além dos índices e o índice que passa dos vértices; o handle da textura fica para a T11, que conhece o depósito; 9 testes no `nexum_render_tests` e 1 no programa novo `nexum_render_allocation_tests`, com 2 sabotagens. Commit: este.
- [ ] T10: Os dois shaders da lista 2D em HLSL, compilados pelo `nexum_render_shaders` e gravados nos três formatos, e o `nexum_render_shaders_match` cobrindo os novos (ADR 0048) (CA-06). Verificação: o teste `[0005-CA-06]` no Windows, com a sabotagem num `.inc`, e pulado no Linux e no macOS.
- [ ] T11: O desenho da lista 2D por cima da cena, na `WindowTarget::PresentScene` e na `OffscreenTarget::DrawScene`, com os buffers da placa criados no primeiro quadro com lista (CA-05). Verificação: os três casos da tabela do plano em `nexum_render_tests`, em cada backend, e a cena de prova da fatia 4 igual à aprovada.
- [ ] T12: A ponte da entrada do `Engine/Authoring`: os eventos do Platform viram os do ImGui (ponteiro, botões, roda, teclas com os modificadores e texto), e a casca diz quem fica com cada evento, com o botão solto chegando aos dois; entra o item provisório da área de transferência, do cursor, da composição e da escala (M6) (CA-10). Verificação: testes `[0005-CA-10]` em `nexum_authoring_tests`, inclusive o arrasto que começa num lado e termina no outro.
- [ ] T13: A ponte do desenho: o `ImDrawData` vira a lista 2D, com o corte aos limites do alvo, e as texturas do ImGui no depósito da tela, pelo protocolo de texturas conferido antes nos cabeçalhos da 1.93.0 (CA-14, CA-15). Verificação: testes em `nexum_authoring_tests` num alvo sem janela (uma janela do ImGui desenhada, o atlas enviado de novo só quando cresce).
- [ ] T14: O fundo com encaixe, o menu "Ferramentas" e o cadastro dos painéis (até 32; nome repetido ou vazio recusado com o motivo), com a arrumação padrão montada pelo lado que cada painel declara (CA-07). Verificação: testes `[0005-CA-07]` com painéis de teste neutros e cliques de mentira no menu.
- [ ] T15: A arrumação salva e lida: o `authoring-layout.ini` na pasta de usuário, com a primeira linha da versão e a seção dos painéis abertos, gravado por um arquivo temporário depois do último quadro, e as recusas com aviso (maior que 1 MiB, não UTF-8, sem a primeira linha); entra o item provisório da gravação só ao fechar (M7) (CA-08). Verificação: testes `[0005-CA-08]`, com o arquivo que falta, o cortado e o que não é UTF-8.
- [ ] T16: A escolha única e o painel Inspetor da casca, com um inspetor cadastrado por tipo (CA-09). Verificação: testes `[0005-CA-09]`: sem escolha, tipo sem inspetor e a troca da escolha.
- [ ] T17: Os comandos do visualizador num lugar só, no `ModelViewer`, usados pelas teclas, com o `Show` dividido (M-4 da revisão da fatia 4) e o título fixo; sai o TD-0052 (CA-12, CA-13). Verificação: os testes da fatia 4 continuam passando, e o teste `[0005-CA-13]` anda 100 ticks e confere o título igual.
- [ ] T18: O `--model` opcional e a troca de modelo com o programa aberto: as malhas e as texturas devolvidas, e a troca durante uma carga esperando a carga acabar (CA-13). Verificação: testes `[0005-CA-13]` com a linha de comando sem `--model` e a troca no cache de teste do visualizador.
- [ ] T19: A lista dos modelos lida do `cache.nxindex` num worker, com o nome que o `--model` aceita (a regra do `Mu/Assets` nos dois sentidos), e o painel Modelos com a busca e só as linhas visíveis (CA-11). Verificação: testes `[0005-CA-11]` com o cache de teste do visualizador, o índice que falta e o cortado.
- [ ] T20: Os painéis Animações e Controles, chamando os comandos do visualizador (CA-12). Verificação: testes `[0005-CA-12]` dos dois painéis.
- [ ] T21: Os inspetores do modelo (ossos com `%XX`, malhas com o estado, a textura e os triângulos, e texturas com o tamanho e a imagem pequena) e da animação (chaves, modo de fim e trava da raiz) (CA-12). Verificação: testes `[0005-CA-12]` dos inspetores.
- [ ] T22: O `MuClient` com a casca no modo de autoria: a entrada primeiro para a casca, a digitação ligada só com um campo ativo, a arrumação lida ao abrir e gravada ao fechar, e a marca procurada nos bytes dos dois builds (CA-03, CA-08, CA-10). Verificação: o `CheckAuthoringMark.cmake` com as duas marcas nos dois builds, e os testes `[0005-CA-10]` em `muonline_tests` (o arrasto sobre um painel, a busca sem atalhos).
- [ ] T23: O teste de memória do quadro com a casca, os quatro painéis abertos e um modelo animando (CA-14). Verificação: o `ViewerFrameAllocationTest.cpp` com 1.000 quadros sem memória, contando o ImGui e o SDL, e a CI nos 3 sistemas.
- [ ] T24: A cena de prova nova (`MuClient --authoring --capture ARQUIVO --tools`, `visual_proof_0005_authoring_shell`), mostrada ao dono, com o comando para ele copiar a imagem aprovada (CA-15). Verificação: a imagem aberta e comparada com o `docs/VISUAL.md`, o teste da cena com a imagem aprovada, e a cena da fatia 4 igual.
- [ ] T25: Os modelos reais no computador do dono: a lista, 5 modelos de famílias diferentes escolhidos nela, o de nome coreano, e a arrumação depois de fechar e abrir, com os números copiados da saída (CA-16). Verificação: a verificação manual registrada aqui e no report.
- [ ] T26: A documentação viva: a página nova do `Engine/Authoring`, as do Platform, do Render e do visualizador, o ARCHITECTURE, o VISUAL, o THIRD_PARTY, o TECH_DEBT e o STATUS. Verificação: a checagem `docs` e o `verify`.

## Etapas

Depois das tarefas, cada etapa do ciclo marca a sua linha quando termina, com a data e, na revisão, o commit. O hook do início da sessão lê esta lista para dizer a etapa e o próximo passo (`docs/WORKFLOW.md`).

- [ ] Revisão (`/revisar`)
- [ ] Fechamento (`/fechar`)
- [ ] Teste do dono
- [ ] Retrospectiva (`/retrospectiva`)

## Decisões do dono

Cada escolha que o dono fez durante a fatia, com as palavras dele e a tarefa: o que mudou e por quê. Nenhuma decisão do dono fica só no meio do texto de uma tarefa. Ligar ou não o aviso automático da CI (Auto-fix) não entra aqui: ele vale só para a sessão que o ligou.

- **T01, o tempo do `tidy` (2026-12-12):** o passo ficou de 1,5 a 2,3 minutos mais lento, e não o 1 minuto medido no planejamento (os números estão no commit da T01). O dono respondeu "Aceito": fica como está, e o desvio vai para o report.

## Bloqueios

*(nenhum)*

## Prova visual

Uma linha por imagem da cena de prova: o que a IA viu, inclusive o que ficou ruim. A descrição completa vai para o report. Se a fatia não muda o que aparece na tela: "não se aplica".

*(nenhuma imagem ainda)*

## Revisão

Achados do revisor e o que foi feito com cada um, uma linha por achado. Preenchido pelo `/revisar`. O `/fechar` move a lista para o report e deixa aqui só o link.

## Notas para a próxima sessão

Contexto que a próxima sessão precisa saber e que não está em outro lugar. Quando o assunto já está numa página de módulo, no guia do dev, num ADR ou no plano, a nota é só o link. O `/fechar` tira as notas que a documentação viva passou a cobrir.

Os desvios do plano e as travas alteradas não ficam aqui: vão direto para o report.

- **As travas (decisão 5 da spec):** a T01 muda `scripts/dev.py`; a T02 e a T05, `scripts/checks/`; a T03, o `vcpkg.json`; a T04, `docs/referencia/README.md`. O `.clang-tidy` e `cmake/` só mudam se a T01 ou a T06 pedirem, explicado antes. Cada mudança numa trava ainda pede a confirmação do dono na hora. A imagem aprovada da T24 só o dono copia para `tests/visual/approved/`.
- **O tempo do `tidy` (CA-01):** os números do antes e do depois, copiados da saída, estão no corpo do commit da T01; o report os traz.
- **Onde parar e trazer opções ao dono** (os [riscos do plano](plan.md#riscos)): muitos avisos novos na T01 (dividir por módulo); o protocolo de texturas da 1.93.0 diferente do plano (T13); o ImGui pedindo memória a cada quadro sem saída (T23); pixels diferentes numa placa por software da CI (T24, sem mudar a tolerância). Nesses casos, a tarefa vira `[!]`, com o motivo em "Bloqueios".
- **Os arquivos reais:** o visualizador lê só o cache convertido (INV-08). O cache, as capturas dos modelos reais e o caminho da pasta do dono nunca entram num arquivo do projeto, num commit ou no report (INV-17).
- **Rodar um programa do Nexum à mão:** com `NEXUM_FAILURES_AS_TEXT=1`, uma falha vira texto em vez de abrir a janela do Windows.
- **A linha do `imgui` no THIRD_PARTY (T03):** ela ainda não cita o `Engine/Authoring` nem o ADR 0049, que não existiam na T03; a T26 completa a linha com os dois.
- **O ImGui nos testes do `Engine/Authoring`:** desde a T05, a `architecture` recusa o `imgui.h` e o `imgui::imgui` nos `Tests/` do módulo, como recusa o SDL nos testes do Platform. Os testes incluem o `Nexum/Authoring/Gui.hpp` e ligam o `Nexum::Authoring`, que liga o ImGui como dependência pública (T06).
- **O contexto atual do ImGui (T06):** o ImGui guarda o contexto atual e as funções de memória em variáveis globais dele. O `ToolShell` torna o seu contexto o atual ao nascer; cada função nova da casca que chama o ImGui (T12 em diante) deve chamar antes o `ImGui::SetCurrentContext` com o contexto dela. Destruir o contexto atual não deixa nenhum outro no lugar dele.
- **A marca da casca (T06, para a T22):** o texto fica na variável `nexum_authoring_shell_mark` do `CMakeLists.txt` principal, fora do bloco do modo de autoria, para o teste do build de jogador também poder procurá-lo. O `Engine/Authoring` liga hoje só o Core, o Debug e o ImGui; o Platform e o Render entram quando a T12 e a T13 os usarem.
- **O texto digitado (T07, para a T12, a T22 e a T26):** a forma de usar está nos comentários de `Application.hpp` (o `TextTyped` e o `SendSyntheticText`) e de `Window.hpp` (ligar e desligar a digitação). O texto de mentira só é aceito na thread do programa, com a janela já ligada. A página do Platform ainda diz que o texto digitado não existe e não cita a pasta de usuário (T08): a T26 a atualiza.
- **A pasta de usuário (T08, para a T15 e a T22):** a forma de usar está no comentário de `UserFolder.hpp`. A pasta do plano, `%APPDATA%\Nexum\MuClient` no Windows, é a do `UserFolder("Nexum", "MuClient")`. Os testes usam `Nexum Tests`, e o teste da T15 que gravar a arrumação num arquivo pode usar uma pasta do build, sem a pasta de usuário.
- **A lista 2D (T09, para a T11, a T13 e a T26):** a forma de usar está nos comentários de `OverlayList.hpp`. Tudo o que entra é conferido no `AddVertices`, no `AddIndices` e no `AddCommand`, menos o handle da textura: a T11 o confere no depósito antes de desenhar e, se ele for recusado, não desenha nada da lista, com o motivo. Uma recusa ao encher a lista não muda nada nela; a ponte da T13 a esvazia (`Reset`) e devolve o motivo, e o quadro desenha só a cena. A T13 confere com `static_assert` que o `ImDrawVert` tem o arranjo do `OverlayVertex` (a cor do ImGui, um `ImU32`, fica na memória na ordem do `Rgba8` nos três sistemas, que guardam o byte menor primeiro) e que o `ImDrawIdx` tem 16 bits. O retângulo de corte pode passar das bordas do alvo: a T11 o corta aos limites do alvo antes de dá-lo ao SDL, porque o Vulkan não aceita um corte com canto negativo. A página do Render ainda não cita a lista: a T26 a atualiza.
- **O UTF-8 pela terceira vez (T07, para a T15):** a conferência do UTF-8 existe no `Engine/Assets/Private/Text.cpp` e no `Engine/Platform/Private/TypedTextPieces.cpp`. A recusa da arrumação que não é UTF-8 (T15) é a terceira vez: pela [regra de três](../../docs/CONVENTIONS.md#regra-de-três), as três passam a usar uma conferência só, no Core.
- **Onde parou (2026-12-12):** o PR da branch está em rascunho desde a lista de tarefas (`gh pr view`). As tarefas T01 a T09 estão feitas; a próxima é a T10. Desde a T02, o dono testa o orquestrador da [P-0044](../../docs/PROPOSALS.md): a sessão que ele abrir coordena, e cada tarefa roda numa sessão própria. O aviso automático da CI (Auto-fix) vale só para a sessão que o ligou: numa sessão nova, ligue de novo.
