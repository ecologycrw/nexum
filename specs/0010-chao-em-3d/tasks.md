# Tarefas da fatia 10

Este arquivo é a memória entre sessões: quem chegar depois lê aqui o que foi feito e continua daqui. Por isso ele é curto. O detalhe de cada tarefa vai para a mensagem do commit, e as provas, para o report.

Legenda: `[ ]` pendente · `[~]` em andamento · `[x]` concluída · `[!]` bloqueada

Cada tarefa tem a primeira linha no formato abaixo, que o hook do início da sessão lê, e no máximo 2 linhas depois dela: o resultado em uma frase e o commit.

**Os consertos e as regras:**

- [x] T01: O `dev.py` que compila igual em qualquer console, falha se um objeto que inclui cabeçalhos ficou sem dependências, e tem o `one` dividido, com os testes que faltavam (P-0076 e P-0080; travas `scripts/dev.py` e `scripts/checks/`); saem do guia do dev e do STATUS as frases que mandam usar o Bash (CA-01). Verificação: testes `[0010-CA-01]` em `scripts/checks/tests/test_dev.py` (o exemplo compilado nos dois consoles e refeito quando o cabeçalho muda, o objeto sem dependências e as partes do `one`), com a sabotagem.
  - O `dev.py` pede as mensagens do compilador em inglês, conserta sozinho a pasta de build antiga e recusa, com o nome, um objeto que não conhece os cabeçalhos dele; o `one` está em partes, e as duas sem teste eram a pergunta ao CMake e ao CTest e a saída lida com `--full`; 16 testes `[0010-CA-01]`, 50 de 50 sabotagens vistas, e o `verify` passou. Commits: `0a37122` e o conserto do projeto de exemplo desses testes, que no Linux e no macOS não compilava nada.
- [x] T02: O build do fim do turno só na sessão que mudou o código, e a marca que impede dois builds na mesma pasta, com a linha do hook no `CLAUDE.md` (P-0075; travas `.claude/hooks/`, `tests/hooks/`, `scripts/dev.py`, `scripts/checks/` e `CLAUDE.md`) (CA-02). Verificação: testes `[0010-CA-02]` em `scripts/checks/tests/test_dev.py` (a marca, também a de um processo que caiu) e os casos, sem etiqueta, do novo `tests/hooks/stop-check.tests.ps1` (a sessão que editou, a que não editou, o comando de terminal e o histórico ilegível).
  - O hook só responde pelos arquivos que a sessão editou, ou que mudaram enquanto um comando dela rodava, e na dúvida compila; o `dev.py` põe uma marca na pasta de build, e um segundo comando que compila para e diz quem está lá; 3 testes `[0010-CA-02]` e 45 casos do hook, 68 de 68 sabotagens vistas, e o `verify` passou. Commit: `74d96b8`.
- [x] T03: A guarda da central recusa o comando de terminal que lê o arquivo local com o caminho dela, e a do terminal vê um `ctest` dentro de outro comando e dá o conselho certo para o profiler (P-0074 e P-0080; travas `.claude/hooks/` e `tests/hooks/`) (CA-03). Verificação: os casos de `tests/hooks/guard-central.tests.ps1` e `tests/hooks/guard-bash.tests.ps1`, com a mensagem de commit, a busca e o texto entre aspas que passam; a saída vai para o report.
  - As duas guardas olham também dentro do texto que outro terminal roda, e a do profiler diz o comando do guia; nos 18.283 comandos das sessões passadas, 64 a mais são recusados, com razão, e 15 falsos alarmes acabaram; 473 e 131 casos, 85 de 85 sabotagens vistas, e o `verify` passou. Commit: `0908737`.
- [x] T04: A checagem `docs` confere durante a fatia o critério cujas tarefas terminaram, e lê as etiquetas dos `CMakeLists.txt` (P-0082; trava `scripts/checks/`) (CA-04). Verificação: testes `[0010-CA-04]` em `scripts/checks/tests/test_docs_check.py`, com a sabotagem, e a checagem passando com o CA-01, o CA-02 e o CA-03 já terminados.
  - A checagem cobra o teste de cada critério assim que a última tarefa dele termina, e recusa uma etiqueta fora do lugar num `CMakeLists.txt`; ela achou 11 das fatias 4 a 9, só em comentários, já corrigidas; 9 testes `[0010-CA-04]`, 33 de 33 sabotagens vistas, e o `verify` passou. Commit: este.
- [ ] T05: O aviso certo do painel Mapa quando falta a grade, os comentários (também os três que citam o TD-0043), a fonte da coluna 169 e os testes que a revisão da fatia 9 apontou (P-0080) (CA-08). Verificação: testes `[0010-CA-08]` em `muonline_tests` (o motivo do clique com a releitura que falhou), e cada item da parte da fatia 10 na P-0080 conferido.
- [ ] T06: A checagem `docs` recusa um passo do teste do dono sem a linha dele no ensaio, um "Agora" grande demais e um item do TECH_DEBT que não existe mais, com a frase do ensaio no `/fechar` (P-0083 e P-0085; travas `scripts/checks/` e `.claude/skills/fechar/`) (CA-04). Verificação: testes `[0010-CA-04]` em `scripts/checks/tests/test_docs_check.py`, com a sabotagem, e a checagem passando nos documentos de hoje.
- [ ] T07: Sai da ferramenta do mapa o desenho de quem anda sem um cliente online (P-0078) (CA-08). Verificação: testes `[0010-CA-08]` em `muonline_tests` (as marcas), e o `visual_proof_0009_map_tool` igual à imagem aprovada.
- [ ] T08: A causa da lentidão do `muonline_tests` com os sanitizers no computador do dono, medida e corrigida; sem o que corrigir, ou se a correção pedir uma trava, a escolha volta ao dono com os números (P-0077) (CA-07). Verificação: os tempos por caso, antes e depois, no corpo do commit e no report.
- [ ] T09: A checagem `architecture` recusa uma área do Kit que o "outro jogo" não usa (P-0084; trava `scripts/checks/`) (CA-05). Verificação: testes `[0010-CA-05]` em `scripts/checks/tests/test_architecture_check.py`, com a sabotagem, e a checagem passando com a `Grid` e a `Movement` de hoje.
- [ ] T10: O começo comum do cabeçalho dos formatos do cache, o número de um caminho e o inteiro numa posição num lugar só cada um, o aviso certo do `.att` com o número de outro mapa, e a versão 3 da conversão (P-0066 e P-0064) (CA-06). Verificação: testes `[0010-CA-06]` em `nexum_assets_tests` e `muimport_tests` (os bytes e os motivos de hoje, sem mudar, e o aviso novo), com a sabotagem.
- [ ] T11: O resto das cópias (a espera pelo tick, "1 mensagem / 2 mensagens", a linha de texto dos painéis, o "(x, y)" e a conta do passo) e a mensagem do replay (P-0066 e P-0080) (CA-06). Verificação: testes `[0010-CA-06]` em `muonline_tests` (a mensagem do replay), e os testes de hoje passando sem mudar o que esperam.
- [ ] T12: A carga dos modelos no módulo novo `Engine/AssetLoading`, com o ADR 0059 e a linha no índice (P-0038; trava `scripts/checks/`, pelo teste novo) (CA-09, CA-26). Verificação: testes `[0010-CA-09]` no novo `scripts/checks/tests/test_asset_modules.py` (o que o `nexum_assets` liga) e em `nexum_asset_loading_tests`, com a sabotagem.

**O chão:**

- [ ] T13: A grade do chão (`.nxtiles`) no `Engine/Assets`, com o valor novo do índice, o alvo de fuzzing `nexum_assets_tile_field` e o ADR 0058, com a linha no índice (CA-11, CA-26). Verificação: testes `[0010-CA-11]` em `nexum_assets_tests` (os bytes fixos, cada recusa e o arquivo cortado em cada parte) e `nexum_assets_allocation_tests`, com a sabotagem, e as sementes no `ctest`.
- [ ] T14: A leitura do `.map` no `muimport` (`Formats/Ground`), com as recusas e os avisos do plano e o alvo de fuzzing `muimport_map` (CA-10). Verificação: testes `[0010-CA-10]` em `muimport_tests` (o vetor da central, em claro e cifrado, e cada caso errado com o motivo exato), com a sabotagem na cifra e nos offsets.
- [ ] T15: A conversão do chão, o índice, o relatório e os 49 arquivos reais, com o cache do dono refeito uma vez (CA-12). Verificação: testes `[0010-CA-12]` em `muimport_tests` (a conversão, o relatório e a importação parada no meio) e em `muimport_real_data_tests`, com a pasta do dono, e a segunda importação sem refazer nada.
- [ ] T16: No Kit, a altura de um ponto (`Grid/HeightGrid.hpp`) e a célula que um raio atinge (`Grid/GroundRay.hpp`), com o "outro jogo" usando as duas (trava `tests/architecture/OtherGame/`) (CA-15). Verificação: testes `[0010-CA-15]` em `nexum_gridrpg_tests` (a altura e a comparação com a busca bruta) e `other_game_tests`, com a sabotagem na diagonal.
- [ ] T17: No Kit, a câmera aérea (área nova `Camera`), com os números do MU na área nova `Mu/Ground` e o "outro jogo" com outros (trava `tests/architecture/OtherGame/`) (CA-13, CA-15). Verificação: testes `[0010-CA-13]` em `nexum_gridrpg_tests`, `other_game_tests` e `muonline_tests` (os exemplos da câmera e do zoom), e `[0010-CA-15]` em `muonline_tests` (os cliques de exemplo, que pedem a câmera), com a sabotagem.
- [ ] T18: No Kit, a grade de luz (área nova `Light`), com a regra das encostas do MU, o número do mapa do Battle Castle conferido na central e o "outro jogo" com outra regra (trava `tests/architecture/OtherGame/`) (CA-14). Verificação: testes `[0010-CA-14]` em `nexum_gridrpg_tests`, `other_game_tests` e `muonline_tests` (os exemplos da central, nas duas opções), com a sabotagem.
- [ ] T19: O desenho do chão no `Engine/Render`: os shaders, as texturas numa pilha só, a luz por canto na placa e as contagens do quadro (CA-16). Verificação: testes `[0010-CA-16]` em `nexum_render_tests` (a imagem da placa contra a calculada à parte, no Vulkan, no Direct3D 12 e no Metal da CI), com a sabotagem na diagonal, no corte da luz e na mistura.
- [ ] T20: No Kit, as partes do chão (área nova `Terrain`) e as que a câmera vê, com as escolhas do MU para cada célula, o "outro jogo" com as dele (trava `tests/architecture/OtherGame/`) e o item provisório da grama (M3) (CA-16, CA-18). Verificação: testes `[0010-CA-16]` em `muonline_tests` (as escolhas de cada célula) e `[0010-CA-18]` em `nexum_gridrpg_tests`, `other_game_tests` e `nexum_render_tests` (a imagem com e sem o corte, e o que fica vazio), com a sabotagem.
- [ ] T21: A água: a deriva e a onda no desenho, e os números do MU (CA-17). Verificação: testes `[0010-CA-17]` em `nexum_render_tests` e `muonline_tests` (as células que andam e os exemplos da central), com a sabotagem.
- [ ] T22: A carga do mapa (`Mu/Ground`), num worker e com os 2 ms por quadro, com os nomes das texturas, os mapas com um chão especial e o item provisório deles (M4) (CA-19). Verificação: testes `[0010-CA-19]` em `muonline_tests` (a carga, os 50 mapas, cada recusa e o fechamento no meio), com a sabotagem.
- [ ] T23: A aba em 3D da ferramenta do mapa, ao lado da do mapa em 2D: a câmera com e sem sessão, o arrasto, a roda, o motivo de um mapa que não abre, a troca da luz das encostas, com o item provisório dela (M7), e as opções `--at X,Y` e `--ground` (CA-19, CA-20). Verificação: testes `[0010-CA-19]` (o texto do painel) e `[0010-CA-20]` em `muonline_tests`, com a sabotagem, e as imagens dos três lugares de Lorencia abertas, fora do repositório.
- [ ] T24: O mouse no chão: a célula marcada, a escolha, a ordem de andar, o caminho, o destino e as marcas do personagem e dos outros (CA-21). Verificação: testes `[0010-CA-21]` em `muonline_tests` (o mouse de mentira, comparado com o mapa em 2D, e os bytes enviados), com a sabotagem, e a ordem dada uma vez pelo 3D no OpenMU local.
- [ ] T25: Os 1.000 quadros sem pedir memória, com o chão em 3D, a câmera e as marcas andando (CA-22). Verificação: testes `[0010-CA-22]` em `muonline_frame_allocation_tests` e `nexum_render_allocation_tests`, nas duas rodadas do Windows, com a sabotagem.
- [ ] T26: As cenas `visual_proof_0010_ground`, nova, e `visual_proof_0010_map_tool`, no lugar da `visual_proof_0009_map_tool`, com a folga medida nos 3 sistemas da CI e as regras da decisão 10 no `docs/VISUAL.md`; a tarefa para e espera o "sim" do dono nas imagens, que só ele copia para `tests/visual/approved/` (trava) (CA-23). Verificação: as imagens abertas e conferidas com a "Prova visual" da spec, e as duas cenas, com a etiqueta `[0010-CA-23]`, passando com as imagens aprovadas.
- [ ] T27: Lorencia de verdade, com o cache do dono: a contagem dos cantos que escurecem, os 100 pontos e a cor da célula (163, 129); o tempo do processador por quadro no resumo do fim da sessão (TD-0024); e a medição dos tempos, com o item provisório do tempo da placa (M7) (CA-14, CA-15, CA-24). Verificação: testes `[0010-CA-14]`, `[0010-CA-15]` e `[0010-CA-24]` em `muonline_real_cache_tests`, com a sabotagem na diagonal, e os tempos copiados no corpo do commit, ao lado das metas do guia visual.
- [ ] T28: A hora de fuzzing dos alvos do CA-25, num pedido só em `tests/fuzz/one-hour.txt`, depois de todo o código dos leitores (CA-25). Verificação: os jobs verdes do `fuzz-hour`, com o link e o tempo de cada alvo; um job cancelado não conta.
- [ ] T29: A documentação viva que ainda faltar: a ARCHITECTURE, a CONVENTIONS, as páginas dos módulos (com as novas da Engine, do Kit e do módulo MU), o guia do dev, o glossário, o TECH_DEBT, as propostas, o STATUS e o ROADMAP (CA-26). Verificação: cada documento da lista conferido contra o código, a checagem `docs` e o `verify`.

## Etapas

Depois das tarefas, cada etapa do ciclo marca a sua linha quando termina, com a data e, na revisão, o commit. O hook do início da sessão lê esta lista para dizer a etapa e o próximo passo (`docs/WORKFLOW.md`).

- [ ] Revisão (`/revisar`)
- [ ] Fechamento (`/fechar`)
- [ ] Teste do dono
- [ ] Retrospectiva (`/retrospectiva`)

## Decisões do dono

Cada escolha que o dono fez durante a fatia, com as palavras dele e a tarefa: o que mudou e por quê. Nenhuma decisão do dono fica só no meio do texto de uma tarefa. Ligar ou não o aviso automático da CI (Auto-fix) não entra aqui: ele vale só para a sessão que o ligou.

- **2026-12-27, a aprovação da spec, antes das tarefas:** "Aprovo a spec", com as 13 decisões recomendadas. O texto de cada uma está na [spec](spec.md#decisões-desta-fatia).

## Bloqueios

*(nenhum)*

## Prova visual

Uma linha por imagem da cena de prova: o que a IA viu, inclusive o que ficou ruim. A descrição completa vai para o report. As cenas novas são as da T26; as cenas aprovadas das outras fatias não mudam antes dela.

*(nenhuma imagem ainda)*

## Revisão

Achados do revisor e o que foi feito com cada um, uma linha por achado. Preenchido pelo `/revisar`. O `/fechar` move a lista para o report e deixa aqui só o link.

## Notas para a próxima sessão

Contexto que a próxima sessão precisa saber e que não está em outro lugar. Quando o assunto já está numa página de módulo, no guia do dev, num ADR ou no plano, a nota é só o link. O `/fechar` tira as notas que a documentação viva passou a cobrir.

Os desvios do plano e as travas alteradas não ficam aqui. Um desvio entra no quadro do plano e no corpo do commit da própria tarefa (P-0058), e os dois vão para o report no `/fechar`.

- **Onde parou (2026-12-28):** a T01, a T02, a T03 e a T04 terminaram, e a próxima tarefa é a T05. A CI da T03 passou nos 3 sistemas, e com isso o macOS também rodou as três primeiras. O PR em rascunho é o [27](https://github.com/ecologycrw/nexum/pull/27). As travas da fatia estão na [decisão 12](spec.md#decisões-desta-fatia): cada edição ainda pede a confirmação do dono, com a explicação antes. Outra trava é uma pergunta em "Bloqueios".
- **O `dev.py` roda em qualquer terminal desde a T01,** e só um comando que compila por vez desde a T02: um segundo para e diz qual está usando a pasta ([guia do dev](../../docs/setup/DEV.md#comandos-do-dia-a-dia)).
- **O caminho da central, desde a T03,** só sai do `.claude/central.local.json` pela ferramenta Read. O `cat` com que muitas sessões começavam é recusado.
- **Ao marcar `[x]`, desde a T04,** a checagem `docs` cobra cada critério que ficou sem tarefa aberta ([CONVENTIONS](../../docs/CONVENTIONS.md#testes)). O `verify` de antes da marca não vê isso: rode `py scripts/dev.py checks docs` depois dela. O CA-08 é cobrado na T07, e o CA-04, na T06.
- **Para a T05:** as etiquetas do `Games/MuOnline/App/CMakeLists.txt` já estão no lugar, e a T04 não mexeu nos três comentários do TD-0043 nem no resto da P-0080.
- **Para a T26:** a cena `visual_proof_0010_map_tool` leva só a `[0010-CA-23]`. A `[0009-CA-18]` sai dela, porque o plano da fatia 9 cita a `visual_proof_0009_map_tool`, e a checagem recusaria. O CA-18 da fatia 9 continua com a etiqueta no `MapCaptureTest.cpp`. A T04 fez o mesmo com a etiqueta da fatia 8.
- **Para o `/fechar`, a prova do CA-03:** `powershell -NoProfile -ExecutionPolicy Bypass -File tests/hooks/guard-bash.tests.ps1`, e o mesmo com o `guard-central.tests.ps1`. Na T03, a saída foi "473 of 473 passed" e "131 of 131 passed".
- **Mudar uma guarda (T03):** as duas separam os comandos da linha no `.claude/hooks/command-text.ps1`. Antes de gravar, vale dar à guarda nova os comandos reais das sessões passadas, que estão no histórico do Claude Code, e ler cada resposta que mudou. Foi assim que apareceram um enfraquecimento e um falso alarme que os casos escritos à mão não mostravam. Os roteiros disso e da sabotagem estão na pasta de notas das sessões da fatia, em `guardas-t03`, fora do repositório.
- **Mudar uma trava e sabotar os testes dela:** o rascunho muda num clone da pasta temporária, só com as ferramentas de edição, porque a guarda recusa um comando que cita uma trava e grava um arquivo. Depois, cada trava é gravada no projeto de uma vez só. A sabotagem de um script em Python muda o texto dele em memória: a da checagem `docs`, para a T06, e a mesma checagem com erros simulados nos arquivos do repositório estão na pasta de notas das sessões da fatia, em `docs-t04`. A de um hook, ou a de um teste que abre outro processo, pede uma cópia descartável por mudança, com no máximo 4 ao mesmo tempo: com 6, uma passou de 2 minutos.
- **Um teste que compila um projeto de exemplo** põe os programas numa subpasta. Na primeira pasta, no Linux e no macOS, o CMake não lista o nome deles, e o `one` não compila nada (T01).
- **O que a ordem do plano deixa em aberto,** conferido ao dividir as tarefas. O plano não mudou:
  - **a cena aprovada da fatia 9, da T23 à T26:** a `visual_proof_0009_map_tool` roda em cada `verify`, e as abas da T23 mudam a imagem antes de a T26 trazer a nova. O caminho mais simples é a cena continuar com o centro de hoje, só com o mapa em 2D, até a T26. Se não der, é uma pergunta em "Bloqueios";
  - **as imagens de Lorencia de verdade:** a spec as pede a cada tarefa visual, mas as opções que as gravam são da T23. Da T19 à T22, a prova são os pixels lidos da placa nos testes;
  - **a versão 3 da conversão:** ela sobe na T10, com o aviso que é a causa dela, e o cache do dono só é refeito na T15. Entre as duas, não o refaça: quem lê o cache aceita a versão 2, porque só o `muimport` a compara;
  - **os critérios em mais de uma tarefa:** a partir da T04, a `docs` cobra um critério quando a última tarefa que o cita termina. Por isso o CA-14 e o CA-15 vão até a T27, e o CA-19, até a T23. Os cliques de exemplo do CA-15 ficam na T17, porque pedem a câmera;
  - **a lista de exceções da `terms`:** ela guarda o número de linhas do `CacheIndexTest.cpp`, do `ModelTest.cpp` e do `HeightFieldTest.cpp`. Um teste novo na T10 ou na T13 vai depois dessas linhas, ou a lista muda junto. Ela fica em `scripts/checks/`, mas a decisão 12 não a cita;
  - **as maiores tarefas:** a T20, a T23 e a T27. Nenhuma foi dividida, para os números continuarem os do plano. Se uma não couber numa sessão, ela para num ponto que passa no `verify` e diz aqui o que falta.
- **As notas das fatias anteriores:** as da [fatia 9](../0009-andar/tasks.md#notas-para-a-próxima-sessão) continuam valendo, em especial mudar uma trava com uma confirmação só, as sabotagens pelo `one`, a análise estática sem memória e a cena de prova do mapa. As da [fatia 8](../0008-mapa-em-2d/tasks.md#notas-para-a-próxima-sessão) valem para os testes da ferramenta do mapa, e as da [fatia 7](../0007-fim-do-m1/tasks.md#notas-para-a-próxima-sessão), para as sementes de fuzzing.
