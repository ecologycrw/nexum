# Tarefas da fatia 8

Este arquivo é a memória entre sessões: quem chegar depois lê aqui o que foi feito e continua daqui. Por isso ele é curto. O detalhe de cada tarefa vai para a mensagem do commit, e as provas, para o report.

Legenda: `[ ]` pendente · `[~]` em andamento · `[x]` concluída · `[!]` bloqueada

Cada tarefa tem a primeira linha no formato abaixo, que o hook do início da sessão lê, e no máximo 2 linhas depois dela: o resultado em uma frase e o commit.

- [x] T01: Os ajudantes repetidos das leituras do `muimport` num cabeçalho privado de `Formats` (o texto dos bytes, o byte numa posição e o texto em hexadecimal), e os dos testes (os bytes em sequência e os avisos num texto) no `TableFiles.hpp`, sem mudar nenhum texto (P-0055) (CA-01). Verificação: `muimport_tests` sem mudar nenhum texto esperado, e as sementes dos alvos dos leitores mudados; o corpo do commit diz quais leitores mudaram, para a T27.
  - Os ajudantes estão no `Private/Formats/ByteText.hpp` (que a T02 dividiu) e no `Tests/TableFiles.hpp`, as cópias saíram de oito leituras e de sete testes, e nenhum texto esperado mudou. Commit: este.
- [x] T02: O relatório do `muimport` com um arquivo por parte e uma função por etapa, e o "um / vários" (`Counted`) numa função só (P-0055) (CA-01). Verificação: testes `[0008-CA-01]` em `muimport_tests`, com o relatório byte a byte igual ao de hoje.
  - O relatório tem um arquivo por parte em `Private/Report/`, o `Counted` e os textos dos bytes e do hexadecimal estão só no `Text/MessageText.hpp`, e o relatório com todas as partes saiu igual antes e depois. Commit: este.
- [!] T03: A checagem `cpp-rules` recusa a função com o mesmo nome e o mesmo corpo em três arquivos ou mais de um módulo, fora dos testes, e diz a função e os arquivos (P-0057, trava `scripts/checks/`) (CA-02). Verificação: testes `[0008-CA-02]` em `scripts/checks/tests/test_cpp_rules_check.py`, um por caso do critério, com a sabotagem, e a checagem passando no repositório sem exceção.
  - Parada antes de mudar a trava: a regra como está escrita recusa três funções que não são cópias. Falta a resposta do dono em "Bloqueios".
- [ ] T04: A checagem `terms` recusa, na Engine e no Kit, também nos testes, o número de 1.000 para cima que também aparece em `Games/`, com as exclusões do plano e a exceção por número, com o motivo (P-0056, trava `scripts/checks/`) (CA-03). Verificação: testes `[0008-CA-03]` em `scripts/checks/tests/test_terms_check.py`, um por caso, com a sabotagem, e a checagem passando com a única exceção do plano.
- [ ] T05: A checagem `architecture` lê o `areas.txt` do Kit e do módulo MU e faz as quatro recusas do critério, e o ADR 0053 registra a decisão, com a linha no índice dos ADRs (P-0037, trava `scripts/checks/`) (CA-04, CA-21). Verificação: testes `[0008-CA-04]` em `scripts/checks/tests/test_architecture_check.py`, um por recusa e um módulo novo com áreas, com a sabotagem, e a checagem passando com as ligações do plano.
- [ ] T06: A grade de células `.nxcells`, versão 1, no `Engine/Assets` (`CellField.hpp`): a escrita, a leitura e a origem, com cada recusa do plano, e o alvo de fuzzing `nexum_assets_cell_field` com as sementes (CA-05, CA-18). Verificação: testes `[0008-CA-05]` em `nexum_assets_tests` (os 58 bytes fixados e conferidos em Python) e `nexum_assets_allocation_tests`, com a sabotagem, e as sementes no `ctest`.
- [ ] T07: O resultado `4`, "células" (`CacheResultKind::CellField`), no índice do cache, na mesma versão do formato, com sementes novas no `nexum_assets_cache_index`, e o ADR 0054, com a linha no índice dos ADRs (CA-06, CA-21). Verificação: testes `[0008-CA-06]` em `nexum_assets_tests` (o valor novo, as recusas e o índice de antes lido igual) e em `muonline_tests` (o visualizador só com os modelos), com a sabotagem.
- [ ] T08: A leitura do `.att` em `Formats/Attributes` do `muimport`, com a BUX em `Formats/Crypto`, as recusas e os avisos do plano, e o alvo de fuzzing `muimport_att` com as sementes (CA-07, CA-18). Verificação: testes `[0008-CA-07]` em `muimport_tests` (os vetores e os dois arquivos sintéticos da central, cada recusa e cada aviso), com a sabotagem, e as sementes no `ctest`.
- [ ] T09: Os atributos no `check` e no `import`: só o `World{N}/EncTerrain{M}.att`, a conversão, o nome no cache, a entrada no índice com `bytes per cell`, e o `muimport_att` também convertendo, gravando e lendo de novo cada entrada válida (CA-08, CA-18). Verificação: testes `[0008-CA-08]` em `muimport_tests` (o `check`, o `import`, o cache da fatia 7, a segunda importação e a interrupção), com a sabotagem.
- [ ] T10: Os atributos no relatório e no resumo do terminal: as grades convertidas, reaproveitadas e que falharam, por tamanho de célula, uma linha por mapa e os avisos (CA-09). Verificação: testes `[0008-CA-09]` em `muimport_tests`, com o relatório byte a byte.
- [ ] T11: A área `Grid` do Kit (`AttributeGrid.hpp`): a grade de atributos, a `WalkRule` e a contagem das células andáveis, com o "outro jogo" usando a mesma grade com outra regra (CA-10). Verificação: testes `[0008-CA-10]` em `nexum_gridrpg_tests` e `other_game_tests`, com a sabotagem.
- [ ] T12: As regras do MU em `Mu/World`: os atributos, as duas regras de andar e a pasta de cada mapa; com elas, as contagens `client walks` e `server walks` no índice e as três contagens de cada mapa no relatório (CA-10, CA-08, CA-09). Verificação: testes `[0008-CA-10]` em `muonline_tests` (os 14 valores e as pastas do plano) e os `[0008-CA-08]` e `[0008-CA-09]` de `muimport_tests` com as contagens, com a sabotagem.
- [ ] T13: O jeito de amostrar de cada textura, "suave" (o padrão) ou "nítido", na lista 2D do `Engine/Render` (CA-12). Verificação: testes `[0008-CA-12]` em `nexum_render_tests`, em cada backend, com pontos longe das bordas, e as cenas aprovadas sem mudar.
- [ ] T14: A arrumação de cada ferramenta no `Engine/Authoring`: as proporções, o centro, a parte de baixo da direita e o nome do arquivo (P-0054) (CA-11). Verificação: testes `[0008-CA-11]` em `nexum_authoring_tests` (as proporções, o centro e um arquivo salvo antes), com a sabotagem, e as cenas aprovadas sem mudar.
- [ ] T15: A janela das ferramentas numa classe só, que o `ViewerApp` já passa a usar, e o ajudante "um / vários" dos textos fora do visualizador (parte da P-0053) (CA-11, CA-12). Verificação: `muonline_tests`, os testes do `MuClient` e as cenas aprovadas passando sem mudar o esperado.
- [ ] T16: A área `Mu/MapTool`, com a linha no `areas.txt`: a lista dos mapas do cache e a abertura de um mapa num worker, sem travar o quadro, e o item provisório dos mapas sem nome (M4) (CA-13). Verificação: testes `[0008-CA-13]` em `muonline_tests` (a ordem, cada cache com problema e a ferramenta fechada com uma leitura pendente), com a sabotagem.
- [ ] T17: O painel Mapa: a imagem da grade com X para a direita e Y para cima, o zoom em torno do ponteiro, o arrasto e a linha de baixo (CA-12). Verificação: testes `[0008-CA-12]` em `muonline_tests`, com cliques de mentira e as posições dos exemplos do plano, com a sabotagem.
- [ ] T18: Os painéis Mapas e Camadas: a lista que abre o mapa, as cores, as contagens, as chaves e "só o cliente anda" (CA-13). Verificação: testes `[0008-CA-13]` em `muonline_tests` (a lista, as camadas e o motivo de cada problema no painel).
- [ ] T19: A escolha com o clique e o Inspetor de uma célula, com o que cada regra diz, e de um objeto (CA-13, CA-14). Verificação: testes `[0008-CA-13]` e `[0008-CA-14]` em `muonline_tests`, com cliques de mentira e eventos escritos no teste.
- [ ] T20: O personagem e os objetos em volta no painel Mapa e o painel Em volta, sobre a visão do mundo, com o mapa do personagem aberto sozinho, o aviso das células mudadas e os itens provisórios do objeto sem passo a passo (fatia 9), das células não repintadas (M4) e das variantes de estado (M11) (CA-14). Verificação: testes `[0008-CA-14]` em `muonline_tests` (a gravação de referência e eventos escritos no teste, também com um nome que não é UTF-8), com a sabotagem.
- [ ] T21: O `--map` no `MuClient`, sem servidor: as opções e as recusas, o `MapApp`, o `map-layout.ini` separado do arquivo do visualizador e o item provisório das duas telas (M3) (CA-15, CA-11). Verificação: testes `[0008-CA-15]` e `[0008-CA-11]` em `muonline_tests` e o `muclient_map_tool_opens_a_map`, também com o build de jogador recusando a opção.
- [ ] T22: O `--map` com a sessão ao vivo, a gravação e o replay, com as regras de hoje entre as opções (CA-15). Verificação: testes `[0008-CA-15]` em `muonline_tests` (cada combinação errada, com o motivo) e o `muclient_map_tool_replays_the_reference_recording`, com todos os ticks e pontos de controle.
- [ ] T23: Os 1.000 quadros da ferramenta do mapa sem pedir memória, com um replay em andamento e os painéis abertos (CA-16). Verificação: teste `[0008-CA-16]` em `muonline_frame_allocation_tests`, nas duas rodadas do Windows, com a sabotagem.
- [ ] T24: A cena de prova `visual_proof_0008_map_tool`, por `MuClient --capture ARQUIVO.png --authoring --map`; a tarefa para e espera o "sim" do dono na imagem, que só ele copia para `tests/visual/approved/0008-map-tool.png` (CA-17). Verificação: a imagem aberta e conferida com a "Prova visual" da spec, e o `visual_proof_0008_map_tool` passando com a imagem aprovada.
- [ ] T25: O teste dos arquivos reais com os `.att` e a importação da pasta liberada por cima do cache da fatia 7 (CA-19 e a primeira parte do CA-20). Verificação: testes `[0008-CA-19]` em `muimport_real_data_tests`, rodados com a pasta e pulados sem ela, e a saída do `import`, sem o caminho da pasta, no corpo do commit.
- [ ] T26: A sessão no OpenMU local: o teste de integração `openmu_muclient_map_tool` e os 10 minutos no mundo com a `test0` (a segunda parte do CA-20). Verificação: o teste com o servidor no ar, e o resumo do cliente, os tempos de quadro e o log do servidor no corpo do commit.
- [ ] T27: A hora de fuzzing, depois de todo o código dos leitores: o pedido em `tests/fuzz/one-hour.txt` com os alvos do CA-18, sem os das leituras que não mudaram, com o motivo (CA-18). Verificação: os jobs verdes do `fuzz-hour`, com o link e o tempo de cada alvo; um job cancelado não conta.
- [ ] T28: A documentação viva do CA-21 que ainda faltar: a ARCHITECTURE, a CONVENTIONS, as páginas dos módulos (com as novas do Kit e da ferramenta do mapa), o guia de desenvolvimento, o glossário, o TECH_DEBT (o TD-0035 no M4 e os itens novos), as propostas e o STATUS (CA-21). Verificação: cada documento da lista do critério conferido, a checagem `docs` e o `verify`.

## Etapas

Depois das tarefas, cada etapa do ciclo marca a sua linha quando termina, com a data e, na revisão, o commit. O hook do início da sessão lê esta lista para dizer a etapa e o próximo passo (`docs/WORKFLOW.md`).

- [ ] Revisão (`/revisar`)
- [ ] Fechamento (`/fechar`)
- [ ] Teste do dono
- [ ] Retrospectiva (`/retrospectiva`)

## Decisões do dono

Cada escolha que o dono fez durante a fatia, com as palavras dele e a tarefa: o que mudou e por quê. Nenhuma decisão do dono fica só no meio do texto de uma tarefa. Ligar ou não o aviso automático da CI (Auto-fix) não entra aqui: ele vale só para a sessão que o ligou.

- **2026-12-23, a aprovação da spec, antes das tarefas:** "Aprovo a spec (Recomendado)", com as 10 decisões recomendadas. Antes, ele respondeu a quatro em separado: "Sim, liberar (Recomendado)" (decisão 2, os `.att` da pasta dele), "A vigia agora (Recomendado)" (decisão 4, as áreas), "Sim, cada uma a sua (Recomendado)" (decisão 5, a arrumação das janelas) e "No M4 (Recomendado)" (decisão 6, o TD-0035). O texto de cada uma está na [spec](spec.md#decisões-desta-fatia).

## Bloqueios

- **T03, 2026-12-23, espera a resposta do dono: a função que só mostra um dado da própria classe conta como cópia?**
  - **O que apareceu:** o CA-02 recusa "o mesmo nome e o mesmo corpo em três ou mais arquivos", sem ressalva. No repositório de hoje, isso recusa três funções do `MuOnline`: `Ticks` (6 arquivos), `Messages` (4) e `Checkpoints` (4). A P-0057 e o plano diziam que só havia o `BytesText` e o `Counted`, que já saíram.
  - **Por que não são cópias:** cada uma tem uma linha, `return m_ticks;`, e mostra o dado da sua própria classe (a gravação, o replay, a tela de fundação, o visualizador). O dado é outro em cada classe, então não existe uma função só que sirva a todas.
  - **Por que parou:** a ressalva estreita o texto do critério aprovado, numa trava. Nada foi mudado em `scripts/checks/`.
  - **A (recomendada):** a checagem deixa passar só a função cujo corpo inteiro é `return` de um membro da classe (`m_...`). Qualquer outra coisa no corpo volta a contar. O texto do CA-02 e o do plano ganham a ressalva. Medido com um rascunho: o repositório de hoje passa sem exceção, e o código de antes da T01 é recusado pelo `Counted` (3 arquivos) e pelo `BytesText` (5), como a P-0057 mediu.
  - **B:** comparar o nome junto com o da classe (`Recorder::Ticks` e `Recording::Ticks` seriam nomes diferentes). O repositório também deve passar, mas a checagem deixa de ver qualquer cópia escrita dentro de classes diferentes, mesmo longa.
  - **C:** manter a regra literal e mudar o código: outros nomes ou outra organização em até 6 arquivos da gravação, do replay e das telas, fora do escopo da fatia, só para agradar à checagem. O mesmo voltaria a cada classe nova com um `Ticks`.

## Prova visual

Uma linha por imagem da cena de prova: o que a IA viu, inclusive o que ficou ruim. A descrição completa vai para o report. A cena nova é a da T24; as cenas aprovadas das outras fatias não mudam.

*(nenhuma imagem ainda)*

## Revisão

Achados do revisor e o que foi feito com cada um, uma linha por achado. Preenchido pelo `/revisar`. O `/fechar` move a lista para o report e deixa aqui só o link.

## Notas para a próxima sessão

Contexto que a próxima sessão precisa saber e que não está em outro lugar. Quando o assunto já está numa página de módulo, no guia do dev, num ADR ou no plano, a nota é só o link. O `/fechar` tira as notas que a documentação viva passou a cobrir.

Os desvios do plano e as travas alteradas não ficam aqui: vão direto para o report.

- **Onde parou (2026-12-23):** a T01 e a T02 estão feitas, e o CA-01 está completo. A T03 está parada, à espera da resposta do dono em "Bloqueios". Com a resposta, ela muda a trava `scripts/checks/`: explique antes por que a mudança é necessária.
- **As seis leituras mudaram na T01 e de novo na T02 (T27):** os áudios, as alturas, os modelos, as tabelas, o `.OZJ` e o `.OZT`. Nenhum dos seis alvos antigos do `muimport` sai do pedido da hora de fuzzing.
- **O rascunho da T03, com a opção A:** está fora do repositório, na pasta de notas das sessões da fatia: `cpp_functions.py` (acha as funções de um arquivo; vira um arquivo novo em `scripts/checks/nexum_checks/`), `repeated_functions.py` (a regra, que entra no `cpp_rules_check.py`), `test_repeated_functions.py` (12 testes, que passam) e `sabotage.py` (9 sabotagens em memória, cada uma derrubando o teste esperado). Falta a sabotagem do teste que deixa as pastas `Tests` de fora. Depois da resposta, faltam também o CA-02 e o plano com a ressalva, a linha da `cpp-rules` no [guia do dev](../../docs/setup/DEV.md), a "Regra de três" da [CONVENTIONS](../../docs/CONVENTIONS.md#regra-de-três) e o `verify` completo.
- **O módulo, na T03:** é a pasta com `CMakeLists.txt` mais próxima que declara uma biblioteca ou um programa. O `App` do MuOnline conta à parte, e o `muimport` é um módulo só, com três bibliotecas.
- **Os duplos de hoje (T03):** 11 funções, sem contar as que só mostram um dado da classe, têm duas cópias num módulo, aceitas pela regra. Quem escrever a terceira do `ByteAt` do `Mu/Protocol`, do `CountOf` do visualizador, ou do `IsDigit`, do `SmallAsciiLetter` e do `Numbered` do `muimport` (a T08 lê nomes de pastas com números) precisa juntar as três.
- **O que sobrou de parecido no `muimport`, de propósito (T03):** o `NameEscaping.cpp` (`%XX`), o GUID do `WavFile.cpp` e o `JsonWriter.cpp` escrevem o próprio hexadecimal, porque o formato de cada um é outro. São nomes e corpos diferentes, que a checagem nova não deve recusar.
- **A parte dos atributos no relatório (T10):** um arquivo novo em `Private/Report/`, chamado no `ImportReport.cpp` depois das alturas. As contagens dela no índice também entram no `CountsPart.cpp`, como diz a [página do muimport](../../docs/modules/muimport.md#o-relatório), e os testes `[0008-CA-01]` do `ImportReportTest.cpp` ganham a parte nova no texto esperado.
- **As contagens de andar ficam na T12, e não na T09 e na T10:** o plano pede que elas usem a regra do módulo MU, que nasce na T12 sobre a grade do Kit da T11. A ordem das tarefas é a do plano. O CA-08 e o CA-09 só ficam completos na T12, antes de a pasta real ser importada (T25).
- **O Kit ainda não tem nenhuma área (T05):** hoje o único cabeçalho dele é o `KitIdentity.hpp`, direto na raiz do módulo. O `areas.txt` dele começa sem áreas, e a T11 acrescenta a `Grid`.
- **As travas da fatia (decisão 8):** `scripts/checks/` (T03, T04 e T05) e `tests/visual/approved/` (T24, só o dono copia). Antes de cada edição, explique por que ela é necessária: o hook pede a confirmação do dono. Outra trava é uma pergunta em "Bloqueios".
- **As etiquetas (P-0050):** a `[0008-CA-xx]` vai só nos programas e nos arquivos que a coluna "Como é provado" do [quadro "Testes" do plano](plan.md#testes) cita para aquele critério.
- **Os arquivos reais (decisão 2):** da pasta liberada, entram também só os `World{N}/EncTerrain{número}.att`; os arquivos de texto dela continuam fechados. O caminho da pasta, o cache e qualquer saída com o caminho nunca entram num arquivo do projeto, num commit ou no report (INV-17).
- **O jeito de trabalhar:** compilar um alvo só, a sabotagem sem editar a trava, as sementes de fuzzing, a linha fixa do `CacheIndexTest.cpp` na lista de exceções da `terms` (T07) e os programas que somem ou caem sem motivo estão nas [notas da fatia 7](../0007-fim-do-m1/tasks.md#notas-para-a-próxima-sessão).
