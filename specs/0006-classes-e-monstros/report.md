# Relatório da fatia 6: As classes e os 20 monstros

## Resumo para o dono

O visualizador do `MuClient --authoring` abre agora um personagem de cada uma das 7 classes, nas 18 formas (as evoluções inclusive), e os 20 monstros do M1. Você os escolhe nos painéis novos **Personagens** e **Monstros**, que ficam em abas ao lado do Modelos. O personagem é montado como no original: as 5 peças do corpo (cabeça, armadura, calça, luvas e botas) desenhadas sobre o esqueleto do jogador. Cada figura toca os estados dela (parado, andar, correr, soco, dano e morte, nos personagens; as 7 ações do ciclo, nos monstros; e os 8 estados do Skeleton) com a velocidade e o modo de fim do jogo. O painel Controles mostra esses números com a fonte, e o Inspetor mostra as peças e os dados de cada ação. Os monstros aparecem com os detalhes de desenho deles: o Bull Fighter sem o capacete, os Elite mais escuros, a Ice Queen mais clara, o brilho do Beetle Monster, do Ice Monster e da Ice Queen, e o cabelo do Dark Lord pulsando.

No seu computador, com o cache real, você abriu as classes, as evoluções e os monstros em cada estado e escreveu: "Fiz todos os testes que pediu e todos passaram 100%, sem problemas." Os triângulos que você copiou do log (913 no Dark Lord, 654 no Bull Fighter e 680 no Elite Bull Fighter) são os da central, e o quadro com o Dark Lord ficou em 16,7 ms de média. O teste automático do cache real conferiu 11.199 números contra a central, e todos batem.

Por baixo, entraram o primeiro arquivo de dados do jogo, o `Games/MuOnline/Data/characters.json`, com a fonte de cada número ([ADR 0050](../../docs/adr/0050-dados-dos-personagens-e-dos-monstros.md)), e a biblioteca `yyjson`, que o lê por trás de um leitor de JSON nosso no `Engine/Core`. O `Engine/Animation` ganhou a conferência de que uma peça cabe num esqueleto, e as três regras de escolha das chaves ficaram registradas no [ADR 0051](../../docs/adr/0051-regras-de-escolha-das-chaves-no-engine-animation.md), sem mudar código. O `Engine/Render` passou a contar à parte a cena e a lista 2D, a abertura das figuras saiu do `ModelViewer` para uma classe própria, e a checagem `docs` passou a recusar os destinos vencidos do TECH_DEBT e os alvos de fuzzing do plano que faltam no build.

**As suas decisões durante a fatia:** o mapa e o nível de cada monstro no arquivo de dados (T11); a cena de prova da casca em 1280 × 768, com a imagem que você mesmo copiou (T27); a pergunta à central sobre o osso 49 da calça do Blade Knight (T28), que corrigiu a seção 9.1 da spec das animações; as correções do ROADMAP e do VISUAL (T30); e, no fechamento, os nomes de três campos do arquivo de dados (veja "Revisão", achado 3). Nenhum ponto espera a sua decisão antes do teste.

## Critérios de aceitação

As provas automáticas rodam em todo `py scripts/dev.py verify` e na CI. Cada etiqueta `[0006-CA-xx]` marca um teste ligado ao critério. As sabotagens são as mudanças de propósito que fizeram cada teste falhar antes do commit (P-0034), contadas na lista de tarefas e no commit de cada uma. A CI do `0d22aaf`, com todo o código da fatia e as correções da revisão, ficou verde nos 10 checks. Ela e o `verify` desta sessão estão em "O `verify` do fechamento", no fim desta seção.

| CA | Prova | Resultado |
|---|---|---|
| CA-01 | 4 testes com a etiqueta `[0006-CA-01]` em `scripts/checks/tests/test_docs_check.py`: a `docs` recusa, só na coluna "Destino" do `docs/TECH_DEBT.md`, o destino "fatia N" cuja spec está `concluida` (citando a spec) e o "M0", com a linha, o item e o motivo; a origem e os destinos das propostas ficam de fora. 3 sabotagens (T01, `3c5a302`) | passou |
| CA-02 | 7 testes com a etiqueta `[0006-CA-02]` em `test_docs_check.py`: nas fatias concluídas, a `docs` recusa o nome da coluna "Alvo de fuzzing" que nenhum `nexum_add_fuzz_target(` declara, com o plano, a linha e o alvo; um nome com variável vale para cada palavra de um `foreach`. 8 sabotagens (T02, `08af0d8`). Com esta spec `concluida`, a checagem confere os 5 alvos do plano desta fatia | passou |
| CA-03 | 17 testes com a etiqueta `[0006-CA-03]`. Os 14 de `Engine/Core/Tests/JsonTest.cpp` conferem as leituras (objetos, listas, números, textos e verdadeiro ou falso) e cada recusa com o motivo e a linha e a coluna: o texto maior que 1 MiB, o que não é UTF-8, o byte 0, o que não é JSON, o comentário, a vírgula sobrando, o número que não cabe num `double` finito e o membro repetido. Os 3 de `scripts/checks/tests/test_architecture_check.py` conferem que o `yyjson` só passa na `Private/` e no `CMakeLists.txt` do Core. O alvo `nexum_core_json` roda as 25 sementes como teste (`nexum_core_json_seeds`). 11 sabotagens na T06 (`2a20741`), 7 na T05 (`f2911f5`) e 3 na T07 (`0d284d1`) | passou |
| CA-04 | 35 testes com a etiqueta `[0006-CA-04]`. Os 25 de `Games/MuOnline/Tests/CharactersDataTest.cpp` conferem o leitor do MU, com um caso para cada recusa do plano e algumas a mais, cada uma com o caminho do campo e o motivo. Os 8 de `CharactersFileTest.cpp` leem o arquivo do repositório e conferem as contagens (16 ações, 7 classes, 18 formas, 90 peças, 17 modelos de monstro com 7 ações e 20 monstros, com o mapa e o nível) contra tabelas escritas a partir das seções da central, à parte do arquivo. O de `ViewerCharactersFileTest.cpp` e o padrão do `MuClient` conferem a leitura pela pasta `data`. O alvo `muonline_characters_data` roda as 41 sementes como teste. 16 sabotagens na T08 (`af14e03`), 5 na T09 (`abb873f`), 10 na T10 (`397ef9b`), 12 na T11 (`41f5ae7`), 5 na T12 (`19b48f4`) e 11 na T23 (`4310b26`) | passou |
| CA-05 | 5 testes com a etiqueta `[0006-CA-05]` em `Games/MuOnline/Tests/FigureLoopsTest.cpp`: as 119 voltas da tabela 8.3 (as 7 ações dos 17 modelos de monstro), pelo avanço do `Engine/Animation`, tick a tick, com as velocidades do arquivo do repositório, inclusive as 7 células com 1 tick a mais pela soma em `float` (o Hound em 76 ticks); os exemplos das classes da seção 3.3 (a Elf parada em 18 ticks, a morte dela em 29,99 no 67º tick, o Rage Fighter e o Dark Knight em 19 ticks por passada); e o aparecer do Skeleton (seção 8.5). Bateram de primeira, sem mudar código. 5 sabotagens (T14, `dc9f00d`) | passou |
| CA-06 | 4 testes com a etiqueta `[0006-CA-06]` em `Games/MuOnline/Tests/FigureStatesTest.cpp`, com o arquivo do repositório: a ação de cada classe em cada estado (parado 1, 2, 3 ou 283; andar 15 ou 16; correr 25; soco 38; dano 230; morte 231), a evolução sem mudança e os estados do Skeleton (parado 4 e 1 na zona segura, andar 17, correr 26, ataques 39 e 40, dano 230 e aparecer 229, que para no fim). 5 sabotagens (T13, `5216226`) | passou |
| CA-07 | 12 testes com a etiqueta `[0006-CA-07]`. Os 4 de `Engine/Animation/Tests/PartFitTest.cpp` conferem o `CheckPartFits`, sem nenhum número do MU: o osso que falta, o de outro nome e o de outra cadeia de pais, cada recusa com a peça, o vértice, o osso e o motivo. Os 2 de `Games/MuOnline/Tests/ViewerCharacterTest.cpp` conferem que a peça recusada não deixa a figura abrir e que cada malha usa a matriz do osso de mesmo índice. Os 4 da T22 (`ClientOptionsTest.cpp` e `ViewerCaptureTest.cpp`) e o padrão do `MuClient` conferem a captura em peças. A cena `visual_proof_0006_puppet_parts` (`tests/visual/CMakeLists.txt`) compara o boneco da fatia 4 em peças, sobre um esqueleto sem malhas, com a `0004-model-viewer.png`: aqui, igual pixel a pixel no Vulkan e no Direct3D 12. 5 sabotagens na T15 (`c1861b6`), 9 na T20 (`3ccc969`) e 3 na T22 (`58b8390`) | passou; a cena passou nos 3 sistemas da CI |
| CA-08 | 39 testes com a etiqueta `[0006-CA-08]`. Os 7 de `FigureOpeningTest.cpp` conferem a fila de cargas: a carga que falha devolve ao carregador o que já foi carregado, com o motivo. Os 4 de `ViewerCharacterTest.cpp` e os 6 de `ViewerMonsterTest.cpp` abrem o personagem, o monstro e o Skeleton com as texturas da pasta dos dados, e a peça que falta. Os 7 de `ViewerFigurePanelsTest.cpp` clicam nos painéis Personagens e Monstros (a figura no lugar da anterior, a falha e o arquivo inválido com o motivo). Os 4 de `ViewerFigureStatesTest.cpp` conferem os estados no painel Animações, e os 5 de `ViewerFigureInspectorsTest.cpp`, o Inspetor. Os outros estão em `ViewerCharactersFileTest.cpp` (3), `ModelListTest.cpp`, `ViewerToolsTest.cpp` e no padrão do `MuClient`. Tudo com o cache de teste do visualizador, com modelos próprios. Sabotagens: 5 na T12, 6 na T19 (`78be190`), 9 na T20, 9 na T21 (`acf61d0`), 11 na T23, 12 na T24 (`007b7eb`) e 13 na T25 (`f7062e2`) | passou |
| CA-09 | 3 testes com a etiqueta `[0006-CA-09]` em `ViewerFigureStatesTest.cpp`: com uma figura, o Controles mostra a velocidade e o modo de fim do jogo com a fonte; a troca à mão muda os dois, e "Voltar à do jogo" os restaura. Com um modelo solto, os testes do painel da fatia 5 passaram sem mudar (T24, `007b7eb`) | passou |
| CA-10 | 7 testes com a etiqueta `[0006-CA-10]`. Os 5 de `Games/MuOnline/Tests/MeshDrawingTest.cpp` conferem a malha escondida fora do desenho, a de brilho somada com a força, a luz do nível visual (0: 0,2; 1: −0,4; 3: 1,5, sobre o chão de 0,5), a luz do próprio jogador, (1; 1; 1), e o pulso do cabelo em 0, 1.571 e 4.712 ms (0,7, 0,8 e 0,6), com os ticks e a fração do quadro. O de `ViewerCharacterTest.cpp` e o de `ViewerMonsterTest.cpp` conferem o mesmo na `SceneList` de um quadro, onde o critério diz. 11 sabotagens na T18 (`8b4a103`), mais as da T20 e da T21 | passou |
| CA-11 | 5 testes com a etiqueta `[0006-CA-11]`: os 3 do Render (`FrameStatsTest.cpp`, `SceneDrawTest.cpp` e `WindowTargetTest.cpp`) conferem a parte da cena e a da lista 2D, no alvo sem janela e na janela; o de `ViewerCaptureTest.cpp` e o padrão `muclient_opens_the_model_viewer` conferem que o log conta só a cena. O `WithoutTools` saiu. 5 sabotagens (T17, `d4788b9`) | passou |
| CA-12 | 2 testes com a etiqueta `[0006-CA-12]` em `Games/MuOnline/Tests/ViewerFrameAllocationTest.cpp` (`muonline_frame_allocation_tests`): com os seis painéis abertos, depois de duas voltas de uso como aquecimento, 1.000 quadros com o personagem de 5 peças da classe com o pulso do cabelo e 1.000 com o monstro que esconde uma malha e faz outra brilhar, cada um aberto pelo painel dele e tocando os estados, não pedem memória, contando o ImGui e o SDL. 6 sabotagens (T26, `621226e` e `a2fe83f`) | passou, também nos 3 sistemas da CI |
| CA-13 | a cena `visual_proof_0006_authoring_shell` compara a captura com a imagem que você aprovou e copiou em 2026-12-19 (`tests/visual/approved/0006-authoring-shell.png`, no lugar da `0005-authoring-shell.png`), com 1 nível por canal e até 5 pixels acima dele. O caso `[0006-CA-13]` de `ViewerCaptureTest.cpp` e o padrão do `MuClient` conferem a captura em 1280 × 768. A cena `visual_proof_0004_model_viewer` continua passando. 3 sabotagens (T27, `cf3f5de`) | passou nos 3 sistemas da CI |
| CA-14 | o `muonline_real_cache_tests` (`Games/MuOnline/Tests/RealCacheTest.cpp`, 4 casos com a etiqueta `[0006-CA-14]`), com o `NEXUM_REAL_CACHE`, no seu computador: 11.199 conferências, todas iguais à central, na T28 e de novo no fechamento (veja "O cache real (CA-14)"). Sem a variável, ele aparece como pulado. 5 sabotagens (T28, `6d12ebb` e `0e74680`) | passou no seu computador; pulado na CI, nos 4 jobs de testes, e pulado não conta como passado |
| CA-15 | verificação manual sua, na T29, em "A verificação manual (CA-15)", abaixo | confirmado |

### O cache real (CA-14)

O teste lê o cache que o `muimport` gravou com os arquivos da sua instalação, pelo VFS, como o visualizador. Ele compara com tabelas escritas no teste a partir da spec das animações da central, à parte do arquivo de dados:

- **as 90 peças das 18 formas** (seção 9.1): os vértices e os triângulos de cada malha, os ossos, os ossos vazios, a ação de 1 chave sem trava, os ossos 0 a 50 iguais aos do `player/player` e cada peça cabendo nele, pelo `CheckPartFits`;
- **o `player/player`:** 60 ossos, 284 ações, nenhuma malha e as chaves das 16 ações do arquivo de dados;
- **o corpo do Skeleton** (`skill/skeleton01`) e **as 7 ações dos 17 modelos de monstro** (seções 8.3 e 9): o número de chaves e a trava.

A primeira rodada, em 2026-12-19, deu 11.198 conferências iguais e uma diferente: a calça do Blade Knight usa o osso 49, que a seção 9.1 listava só nas calças de outras 7 formas. Você levou a pergunta à central (T28), que corrigiu a seção 9.1 no mesmo dia (commits `6837988` e `39c1b9f` da central) e registrou o achado `knowledge/render/2026-12-19-osso-49-na-calca-do-blade-knight.md` (`consolidado`): são 8 calças com o osso 49, e o arquivo da calça do Blade Knight é o mesmo na base e na sua instalação. Com a lista corrigida, o teste passou: 4 casos e 11.199 asserções. A resposta da central também explica a forma diferente das abas dessa calça no jogo, que o visualizador já reproduz.

No fechamento, em 2026-12-20, o teste rodou de novo neste computador, com o código final e o mesmo `cache\mu`, com os comandos do [guia de desenvolvimento](../../docs/setup/DEV.md#o-teste-do-cache-real). A saída, copiada: `test cases: 4 | 4 passed | 0 failed | 0 skipped`, `assertions: 11199 | 11199 passed | 0 failed` e, pelo CTest, `muonline_real_cache_tests ... Passed`.

### A verificação manual (CA-15)

Verificação manual na T29, em 2026-12-19, no seu computador, com o roteiro do commit `96d2c56`, que a IA testou antes no mesmo computador. O visualizador leu só o cache convertido (`cache\mu`), e nunca a pasta dos arquivos reais. O caminho dela não aparece aqui, e nenhuma captura de modelo real foi gravada.

- **As suas palavras:** "Fiz todos os testes que pediu e todos passaram 100%, sem problemas." O roteiro pedia as 7 classes na primeira forma, pelo menos 6 evoluções (Soul Master, Grand Master, Blade Knight, Muse Elf, Lord Emperor e Fist Master) e os 20 monstros, cada um em cada estado, com as texturas, o ritmo do jogo e os painéis.
- **Os triângulos que você copiou,** um por abertura, iguais aos esperados:
  - Dark Lord: `the first frame of the model drew 6 meshes with 913 triangles`, o corpo nu, com as 5 peças (seção 9.1);
  - Bull Fighter: `13 meshes with 654 triangles`, sem o capacete, a malha escondida (seções 8.2 e 8.4);
  - Elite Bull Fighter: `14 meshes with 680 triangles`, com o capacete (seção 8.2).
- **O tempo de quadro** com o Dark Lord aberto, nas duas últimas linhas antes de fechar: `mean frame 16.7 ms, worst 1% 18.2 ms` (o quadro mais longo, 32,6 ms) e `mean frame 16.7 ms, worst 1% 17.4 ms` (17,5 ms), presos à tela de 60 Hz, com 25 ticks por segundo e nenhum perdido, no Vulkan, com a NVIDIA GeForce GTX 1060 6GB. No teste da IA, no mesmo computador, a média foi a mesma, e o pior 1% ficou entre 17,6 e 18,8 ms.
- **O aviso de cada fechamento** (`the arrangement of the tools was not kept: could not write the file authoring-layout.ini.new`) veio da pasta `build\t29-usuario`, que não existia, porque o comando que a cria não foi rodado. É o comportamento que a fatia 5 decidiu: a gravação que falha só avisa, e o teste `muclient_viewer_goes_on_when_it_cannot_keep_the_arrangement` o confere. O [guia de desenvolvimento](../../docs/setup/DEV.md#o-visualizador-de-modelos) passou a dizer que a pasta do `--user-folder` precisa existir.

### O `verify` do fechamento

Rodado em 2026-12-20, no Windows, sobre o código final e os documentos do fechamento, com `py scripts/dev.py verify`: tudo passou, com o código 0.

| Passo | Resultado |
|---|---|
| Formatação | OK |
| Build e testes (MSVC) | 114 passaram e 6 foram pulados, de 120 |
| Build e testes com sanitizers | 115 passaram e 6 foram pulados, de 121 |
| Build de jogador e testes | 64 passaram e 4 foram pulados, de 68 |
| Análise estática | 172 fontes e 191 testes, nenhum problema, em 342,5 s |
| Checagens do repositório | OK: `docs`, `structure`, `architecture`, `cpp-rules`, `cmake-scripts` e `terms` |
| Testes das checagens e dos hooks | 288 e 33 testes em Python; `guard-bash` 128 de 128, `guard-central` 65 de 65, `session-start` 30 de 30 |

Os testes pulados não contam como aprovados. São o `muonline_real_cache_tests`, que só roda com o `NEXUM_REAL_CACHE` (ele passou na rodada à parte, acima); o `nexum_platform_link_tests` e o `muimport_link_tests`, porque a conta deste Windows não cria links simbólicos (a CI do Linux e do macOS os roda); e os testes `openmu_*`, que precisam do OpenMU de teste ligado e não são desta fatia. O Linux (Clang e GCC) e o macOS só são conferidos pela CI do PR.

**A CI:** a execução [50576524271](https://github.com/ecologycrw/nexum/actions/runs/50576524271), do commit `0d22aaf`, tem todo o código da fatia e as correções da revisão. Ela ficou verde nos 10 checks, com o fuzzing, nos 3 sistemas; nos 4 jobs de testes, as quatro cenas de prova passaram e o teste do cache real apareceu como pulado. Depois dela, só os documentos mudaram (o `dd80de7` e o fechamento), e a CI roda de novo com o envio do fechamento. Depois do merge, a CI da `main` no `e7fc9ca` (execução [50588210548](https://github.com/ecologycrw/nexum/actions/runs/50588210548)) passou em 9 jobs: os 4 de build e testes (`linux-clang`, `linux-gcc`, `macos-clang` e `windows-msvc`), os 3 do build de jogador (`linux`, `macos` e `windows`), a análise estática e o `mermaid`. O `pr-summary`, o resumo de segurança, foi pulado, como se espera num envio para a `main`, porque ele só roda num PR.

## Paridade

- **P1 (comportamento), o ritmo das animações:** a velocidade e o modo de fim de cada ação usada vêm da central, e a duração de cada volta é medida pelo avanço do Nexum contra a tabela 8.3 e os exemplos da seção 3.3 (CA-05), inclusive as 7 voltas com 1 tick a mais pela soma em `float`, como no original. A ação de cada classe em cada estado é medida contra a tabela da seção 3.3 (CA-06). Tudo bateu, sem mudar o avanço da fatia 4.
- **P2 (visual clássico), em parte:** a montagem do corpo (CA-07 e CA-14), a malha escondida, a malha de brilho, a luz do nível visual, a luz do próprio jogador e o pulso do cabelo (CA-10) seguem a central e são conferidos no que o quadro desenha e nos números do cache real. Não há comparação com imagens do original nesta fatia: as cenas de paridade chegam no M3, com o mapa.

## Prova visual

- **A cena das peças** (`visual_proof_0006_puppet_parts`): o boneco próprio da fatia 4, separado em peças (um esqueleto sem malhas e uma peça para cada malha), aberto como o corpo de um monstro de nível 0, no tick 10 com α 0,5. A captura é feita com `MuClient --capture ARQUIVO --authoring --parts` e comparada com a `0004-model-viewer.png`, sem imagem nova. **O que a IA viu:** igual, pixel a pixel, nos 307.200 pixels, no Vulkan e no Direct3D 12: o tronco xadrez com o "F" legível, o braço levantado ao lado, com os furos mostrando o verso rosa e a borda meio transparente, e o brilho em anéis na mão, sobre o fundo cinza-azulado. Nada preto, vazio ou de uma cor só. Com a luz do próprio jogador no lugar da do monstro (sabotagem), o boneco saiu mais claro, e a comparação falhou.
- **A cena da casca** (`visual_proof_0006_authoring_shell`): o mesmo boneco, com as ferramentas por cima, em 1280 × 768, na arrumação padrão nova. Você aprovou a imagem e a copiou em 2026-12-19, na T27. **O que a IA viu:** o menu; à esquerda, as abas Modelos (na frente, com "Nenhum cache aberto"), Personagens e Monstros, com os títulos inteiros, e, embaixo, as Animações com o clipe do boneco marcado; o Inspetor à direita; os Controles embaixo. O centro (612 × 489) e os Controles são iguais, pixel a pixel, aos da `0005-authoring-shell.png`. 143 cores, nada vazio.
- **O que ficou ruim nas tentativas da T27:** com quatro abas num quinto da largura, só "Modelos" e um "Personag" cortado apareciam; em 1024 × 768 com o lado esquerdo largo, a mão do boneco saía cortada pelo Inspetor. Por isso você escolheu 1280 × 768.
- **As outras cenas:** o cartão de teste (`visual_proof_0000_test_card`) e a cena do visualizador (`visual_proof_0004_model_viewer`) continuam iguais às aprovadas. Nas tarefas que não mudaram a tela (T23 a T26 e T28), as cenas passaram contra as imagens aprovadas.
- **A comparação na CI:** as quatro cenas passaram nos 4 jobs de testes da CI do `0d22aaf` (Linux com Clang e com GCC, macOS e Windows), com a tolerância de 1 nível por canal e até 5 pixels acima dela nas cenas do boneco ([TD-0056](../../docs/TECH_DEBT.md)). Nenhuma tolerância mudou.
- **Os modelos reais:** nenhuma captura foi gravada (INV-17); o que você viu está em "A verificação manual (CA-15)".
- **O tempo de quadro:** as metas valem a partir do M3. Com o Dark Lord aberto e os painéis, o quadro médio ficou em 16,7 ms, no ritmo dos 60 Hz da tela, e o pior 1% entre 17,4 e 18,2 ms.

## Sala limpa

A fatia implementa comportamento do MU: os números do arquivo de dados (T10, T11 e T23), os estados e as velocidades (T13), as voltas (T14), a malha escondida, a de brilho, a luz e o pulso do cabelo (T18), o personagem montado (T20), o monstro e o Skeleton (T21) e o teste do cache real (T28). A checklist foi conferida em cada uma delas, e o revisor a conferiu de novo, com a linha vermelha.

- [x] Escrito a partir de specs e achados da central, listados no `plan.md`, e não do código do MuMain. Cada commit dessas tarefas cita a seção usada, e cada entrada do `characters.json` tem a fonte, como "spec das animações, seção 8.3".
- [x] Nenhum código do MuMain aberto durante a escrita. O hook `guard-central` bloqueia a pasta `Client/` da central, e as quatro perguntas da fatia (as três do `/planejar` e a do osso 49) foram respondidas pela central, em specs e achados.
- [x] Nenhum nome de variável, comentário ou estrutura copiado do MuMain. Os três campos do arquivo de dados com o nome do formato do jogo (`hiddenMesh`, `glowMesh` e `lookLevel`) são campos de formato descritos na spec dos JSONs da central, que o `docs/WORKFLOW.md` permite. Você decidiu mantê-los no fechamento (achado 3 da revisão), e o ADR 0050 diz a regra. As fontes do arquivo usam palavras próprias, sem nomes do código nem dos formatos originais, o que a checagem `terms` confere.
- [x] Constantes numéricas com a fonte citada numa spec: as velocidades, os modos de fim, as ações, as peças, as malhas e os níveis, no `characters.json`, cada um com a fonte; as luzes dos níveis visuais (`kLookLevelLights`) e o pulso do cabelo, no código, com a seção da spec de luz e materiais e da das animações. O limite de velocidade de 0 a 10 é do Nexum, contra um número digitado errado, e está escrito como tal.
- [x] Código ou XML do OpenMU com o aviso da licença MIT: nenhum código ou XML do OpenMU foi usado. Os mapas e os níveis dos 20 monstros são valores do servidor OpenMU, que a central leu (seções 8.1 e 8.2): a fonte está em cada monstro, e a origem e a licença MIT, no [THIRD_PARTY](../../docs/THIRD_PARTY.md) (T23, pela sua decisão da T11).
- [x] Nenhum asset do MuMain no commit: nenhum `.bmd`, `.OZJ` ou `.OZT`, nenhum cache e nenhuma captura de modelo real. Os modelos dos testes e o boneco das cenas de prova são próprios, feitos no código, e o caminho da pasta dos arquivos reais não está em nenhum arquivo do projeto.
- [x] Lacunas levadas à central antes de implementar: as três perguntas do `/planejar` (o corpo de cada classe, as ações de cada classe e a força do brilho), respondidas em 2026-12-17, e a do osso 49 (T28), que bloqueou a tarefa até a resposta de 2026-12-19.

**A linha vermelha (INV-03):** o `CheckPartFits` do `Engine/Animation` e as contagens do `Engine/Render` não têm nenhum número do MU, e as três regras de escolha das chaves ficaram no `Engine/Animation` como o modelo de pose do Classic, pelo ADR 0051. A checagem `architecture` confere que o `yyjson` só aparece no `Engine/Core`.

## O que você deve testar

O teste com o cache real já foi feito na T29. Depois dela, só mudaram documentos, comentários, nomes de testes e as etiquetas que a revisão tirou: o programa é o mesmo que você testou. O teste do PR é uma conferência curta. No Windows, com um terminal do PowerShell aberto na pasta do Nexum, na branch `fatia/0006-classes-e-monstros`, com o `cache\mu` da T29.

1. No [PR #21](https://github.com/ecologycrw/nexum/pull/21), confira que os 10 checks estão verdes. Antes de aprovar, leia o "Resumo de segurança do PR" (a página "Summary" da execução da CI). Ele lista as 10 travas e documentos de "Travas alteradas e testes removidos", abaixo, e "Testes removidos: 3", os três renomeados, explicados na mesma seção. Nenhum `NOLINT` novo.
2. Compile o build de desenvolvimento. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

3. Crie a pasta vazia da arrumação, se ela não existir mais:

   ```powershell
   New-Item -ItemType Directory -Force -Path build\t29-usuario | Out-Null
   ```

4. Abra o visualizador:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --user-folder build\t29-usuario
   ```

   - As abas Modelos, Personagens e Monstros ficam no alto, à esquerda, as Animações embaixo delas, o Inspetor à direita e os Controles embaixo. O terminal diz `read the data of the characters from characters.json: 16 actions of the player, 7 classes, 17 monster models and 20 monsters`.
   - Na aba Personagens, escolha o Dark Lord: o personagem inteiro, parado, com o cabelo pulsando devagar. No painel Animações, escolha Andar e depois Morte: a morte para na última pose.
   - Na aba Monstros, escolha a Ice Queen (mais clara, com uma parte brilhando) e o Skeleton (o corpo de ossos, andando como um jogador).
   - No Controles, mude a velocidade com o "+" e use "Voltar à do jogo": a velocidade volta à do jogo, com a fonte.
   - Feche com `Esc`, com o ponteiro sobre a figura.

5. Confira que o build de jogador recusa o visualizador. O primeiro comando compila e testa o build de jogador, e leva alguns minutos:

   ```powershell
   py scripts/dev.py release
   ```

   ```powershell
   .\build\windows-release\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

   A resposta deve ser `--authoring exists only in the development build`, seguida do uso do programa. Depois, este comando deve mostrar 2:

   ```powershell
   $LASTEXITCODE
   ```

Você não precisa enviar nenhum arquivo do jogo nem captura de tela. Basta contar o que viu, principalmente se algo ficou diferente do teste da T29.

**Depois do merge (2026-12-20):** o PR foi mesclado antes do teste, e, na retrospectiva, você escolheu "Não testei; vale a T29 (Recomendado)". O teste do dono fica sendo o da T29, com o mesmo programa.

## Desvios do plano

- **O mapa e o nível de cada monstro no arquivo de dados** (T11, pela sua decisão "A: no arquivo de dados (Recomendado)"). A decisão 2 da spec não os listava; a T23 os pôs no `characters.json`, no leitor, com as recusas, no alvo de fuzzing e no THIRD_PARTY, e o painel Monstros os mostra.
- **Os nomes de três campos do arquivo de dados** (no fechamento, pela sua decisão "A: manter os nomes (Recomendado)"). O `hiddenMesh`, o `glowMesh` e o `lookLevel` ficam com o nome do formato do jogo. A frase "nomes próprios" ganhou essa ressalva no ADR 0050 (itens 5 e 6), na decisão 2 da spec, na linha do ADR 0050 no plano e no trecho do arquivo no plano. O ADR 0037 não mudou: ele está na `main`, e um ADR aceito não é editado.
- **A cena da casca em 1280 × 768** (T27, pela sua decisão), com o lado novo "embaixo à esquerda" na casca do `Engine/Authoring` (`PanelSide::LowerLeft`), que não estava na tabela de alvos do plano. A esquerda tem 0,32 da largura, que você aprovou com a imagem, e o Inspetor um quinto da largura quando a esquerda está cortada. A seção "Prova visual" da spec e o `docs/VISUAL.md` passaram a dizer 1280 × 768.
- **O `EnvironmentPath` no `Engine/Platform`** (T28), fora da tabela de alvos do plano: o teste do cache real lê o `NEXUM_REAL_CACHE` por ele, porque o Platform é o dono do SDL (INV-10). Tem o teste `EnvironmentPathTest.cpp`, e a página do Platform o descreve.
- **O `Mu/Characters` depende também do `Mu/Assets` e do `Engine/Animation`** (achado 5 da revisão). O diagrama das dependências do plano o punha dependendo só do `Engine/Core`. O código usa a tabela das luzes dos níveis visuais, `kLookLevelLights`, do `Mu/Assets` (que traz o cabeçalho `Nexum/Render/SceneList.hpp`), e o `ClipEnd` do `Engine/Animation`. A página do [MU: Characters](../../docs/modules/mu-characters.md) descreve isso.
- **A opção `--parts` do `MuClient`** (T22), para a captura da cena das peças. A tabela de alvos dizia só "a cena de prova das peças".
- **As crases no modelo do plano** (T02): o `templates/plan.md` passou a pôr entre crases os nomes da coluna "Alvo de fuzzing", que a checagem da P-0046 lê.
- **O aquecimento do teste de memória com duas voltas de uso** (T26, `a2fe83f`), e não uma volta e 3 quadros. Na CI do Windows e do macOS, o monstro pediu 48 bytes nos quadros medidos, porque nem todo quadro de uma volta liga as mesmas texturas (veja "Erros e lições"). As conferências são as mesmas, e os 1.000 quadros passam por todas as ações.
- **A fatia vai para "Concluídas" no ROADMAP no próximo `/planejar`,** como a skill dele manda, e não no fechamento, como dizia o escopo da spec. O ROADMAP só muda com a sua aprovação.
- **Nenhum ADR além do [0050](../../docs/adr/0050-dados-dos-personagens-e-dos-monstros.md) e do [0051](../../docs/adr/0051-regras-de-escolha-das-chaves-no-engine-animation.md).** As outras decisões são detalhes da implementação, registrados aqui, nas páginas dos módulos e no [tasks.md](tasks.md).

## Revisão

A revisão independente rodou em 2026-12-20, sobre o commit `41ac744`, com o subagente `revisor`, que não mudou nada no Git. Ele rodou as checagens, as três cenas de prova, o `muonline_frame_allocation_tests`, o `nexum_platform_tests`, o `muonline_real_cache_tests` (pulado, sem a variável) e os 50 casos dos CA-04, CA-05, CA-06 e CA-10, e conferiu na central a seção 9.1 corrigida e o achado do osso 49. Não achou nada crítico, e achou 1 problema importante e 8 menores, todos procedentes (o 3 e o 4 em parte). As correções estão nos commits `22b7a3e` e `70cfd47`, e a CI do `0d22aaf`, com elas, ficou verde nos 10 checks.

**Importante, corrigido:**

1. **A etiqueta de um critério em testes que não o provam.** Os dois casos do `EnvironmentPathTest.cpp` levavam a `[0006-CA-14]`, e um caso do `ToolPanelsTest.cpp`, a `[0006-CA-13]`. Pelo quadro das provas do plano, o CA-14 é o `muonline_real_cache_tests` e o CA-13 é a cena `visual_proof_0006_authoring_shell`. Na CI, onde o teste do cache real é pulado, a etiqueta deixava o CA-14 parecer exercitado. As etiquetas saíram, um comentário diz a que critério cada caso serve, e as páginas do Platform e do Authoring pararam de citá-las (`22b7a3e`).

**Menores corrigidos:**

- **2, o comentário da pausa no pulso do cabelo:** o `MeshDrawing.hpp` dizia que a pausa para o pulso, mas o relógio do visualizador anda na pausa, e só a animação espera. A spec aceita as duas formas, e o comportamento ficou; o comentário e a página do MU: Assets foram corrigidos (`70cfd47`).
- **4, as proporções da casca:** o comentário dizia que a direita tem um quinto da largura, o que só vale com a esquerda cortada (sem ela, cerca de 0,29). O comentário e a página do Authoring foram corrigidos (`70cfd47`). A esquerda em 0,32 não é número do MU, e você a aprovou na T27.
- **6, o tamanho antigo num comentário:** o `tests/visual/CMakeLists.txt` dizia 1024 × 768 para a cena da casca (`70cfd47`).
- **9, nomes de teste e comentários partidos pelo formatador,** no `FigureLoopsTest.cpp`, no `ViewerCharacterTest.cpp`, no `CharactersFileTest.cpp` e no `ClientOptionsTest.cpp`, reescritos inteiros, com os mesmos textos (`70cfd47`). O caso igual no `CacheNamesTest.cpp` é da fatia 5 e ficou como estava.

**Decidido por você no fechamento:**

- **3, três nomes de campo do `characters.json` iguais aos do formato do jogo.** O `hiddenMesh`, o `glowMesh` e o `lookLevel` repetem os campos do arquivo de monstros do jogo que a spec dos JSONs da central descreve. Não é quebra de sala limpa: o `docs/WORKFLOW.md` permite os campos de formato do jogo, o `docs/CONVENTIONS.md` pede que eles fiquem como no original, para comparar com a central, os nomes vieram da spec e não do código, e o plano que você aprovou já mostrava o `glowMesh` e o `lookLevel`. O conflito era com a frase "nomes próprios" do plano, da spec e dos ADRs 0037 e 0050. Você escolheu, em 2026-12-20, "A: manter os nomes (Recomendado)": o arquivo e o código não mudaram, e a frase ganhou a ressalva (veja "Desvios do plano").

**Desvio do plano, registrado aqui:**

- **5:** o `Mu/Characters` depende também do `Mu/Assets` e do `Engine/Animation`; a opção `--parts` (T22) e as crases do `templates/plan.md` (T02) também ficaram fora da tabela do plano. Os três estão em "Desvios do plano".

**Para a retrospectiva decidir se viram propostas** (na retrospectiva de 2026-12-20, os três viraram propostas abertas: o 7 e o 8, a [P-0053](../../docs/PROPOSALS.md), para a próxima fatia que mexer no visualizador e no máximo antes do M4; o 4, a [P-0054](../../docs/PROPOSALS.md), para a primeira fatia com uma ferramenta que peça outra arrumação):

- **4 (a outra metade):** a casca do `Engine/Authoring` decide as proporções da arrumação padrão. A sugestão é o módulo de cada ferramenta passar as proporções à casca, quando outra ferramenta pedir outra arrumação.
- **7, código repetido nos textos do `Mu/Viewer`:** o `CountOf` igual no `CharacterFigure.cpp` e no `MonsterFigure.cpp`, o "um / vários" em três lugares e a lista "a, b e c" em dois. A sugestão é um ajudante de texto, quando a área mudar de novo.
- **8, o `ModelViewer` com responsabilidades demais:** o cabeçalho tem 461 linhas, com o estado que toca e a luz de cada tipo de figura, e a classe é código de referência no `CONVENTIONS.md`. A sugestão é tirar o estado que toca para uma classe própria antes do M4, como a P-0048 fez com a fila de cargas.

**Os pontos que a coordenação pediu para conferir,** sem achado além do 1 e do 4: na T26, o aquecimento mais longo não enfraqueceu a medição; na T27, o lado novo da casca é neutro, e a sua decisão está registrada; na T28, o `EnvironmentPath` fica no Platform, dono do SDL, e a lista do osso 49 do teste bate com a seção 9.1 corrigida.

## Travas alteradas e testes removidos

**Travas alteradas.** Pela comparação do `git diff --name-only main...HEAD` com a lista de travas do `AGENTS.md`, mudaram 8 arquivos de trava. O resumo de segurança lista também 2 documentos do dono, o que dá 10. Cada edição numa trava pediu a sua confirmação na hora, além da aprovação da spec:

| Trava | O que mudou | Aprovação do dono |
|---|---|---|
| `scripts/checks/nexum_checks/docs_check.py` e o teste `scripts/checks/tests/test_docs_check.py` | a `docs` recusa os destinos vencidos do TECH_DEBT (T01, `3c5a302`, P-0042) e os alvos de fuzzing dos planos que faltam no build (T02, `08af0d8`, P-0046) | decisões 7 e 8 da spec, aprovadas em 2026-12-17, com a confirmação de cada edição |
| `vcpkg.json` | o `yyjson` 0.13.0, só com a leitura e a conversão de números própria dele (T03, `d0f4a5c`) | decisões 1 e 8 da spec, com a confirmação na hora |
| `docs/referencia/README.md` | a linha da biblioteca JSON em "Ajustes feitos na adoção" (T04, `45fb1ae`, ADR 0050). A cópia da spec não mudou | decisões 1 e 8 da spec, com a confirmação que o hook pede |
| `scripts/checks/nexum_checks/architecture_check.py` e o teste `scripts/checks/tests/test_architecture_check.py` | a `architecture` aceita o `yyjson` só na `Private/` e no `CMakeLists.txt` do `Engine/Core` (T05, `f2911f5`) | decisões 1 e 8 da spec, com a confirmação de cada edição |
| `tests/visual/approved/0006-authoring-shell.png` (nova) e `0005-authoring-shell.png` (apagada) | a imagem aprovada da cena da casca com os painéis novos toma o lugar da da fatia 5 (T27, `cf3f5de`) | você aprovou a imagem, escolheu 1280 × 768 ("A: 1280 × 768 (Recomendado)") e a copiou em 2026-12-19 ("copiei") |

**Os documentos do dono** que o resumo também lista:

- o `docs/ROADMAP.md` mudou no `/planejar`, para pôr a fatia 6 em "Agora", com a aprovação da spec (`adbe0dc`), e na T30, em dois trechos que tinham ficado para trás, com o seu "Os dois (Recomendado)" (`41ac744`);
- o `docs/VISUAL.md` mudou na T27, com a cena da casca em 1280 × 768, pela sua decisão (`cf3f5de`), e na T30, com a cena das peças, com o mesmo "Os dois (Recomendado)" (`41ac744`).

O `cmake/`, o `CMakePresets.json`, o `.claude/` e os hooks não mudaram. O resumo não lista nenhum `NOLINT` novo.

**Testes removidos:** nenhuma conferência se perdeu. O resumo de segurança conta 159 testes adicionados, 3 removidos e nenhum arquivo de teste apagado, porque conta como removido todo caso cujo nome sai de um arquivo. Os 3 foram renomeados:

- **"[0005-CA-15] the capture with the tools is 1024 x 768, with the panels around the puppet"** (`ViewerCaptureTest.cpp`, T27, `cf3f5de`) virou "[0005-CA-15] [0006-CA-13] the capture with the tools is 1280 x 768, ...", pela sua decisão do tamanho, com as mesmas conferências e os painéis novos;
- **"[0005-CA-14] after a round of the person and 3 frames of warm-up, 1000 frames of the viewer with the tools, their four panels open and a model playing, ask for no memory"** (`ViewerFrameAllocationTest.cpp`, T26, `a2fe83f`) virou "... after two rounds of the person as warm-up, ... their six panels open ...". O aquecimento ficou mais longo (veja "Desvios do plano"), e a conferência de nenhum pedido de memória nos 1.000 quadros é a mesma;
- **"the tools of the viewer open the Inspector and the panels Models, Animations and Controls, ..."** (`ViewerToolsTest.cpp`, T23, `4310b26`) virou "... the panels Models, Characters, Monsters, Animations ...", com os dois painéis novos.

## Itens provisórios

**Criados** em [TECH_DEBT.md](../../docs/TECH_DEBT.md), cada um com o destino:

| Item | O que é | Destino |
|---|---|---|
| TD-0063 | o soco e os ataques do Skeleton sem o bônus da velocidade de ataque, sem o bônus de magia e sem a escolha de quem são os atributos dos outros jogadores (T13) | M4 |
| TD-0064 | cada figura enquadrada sozinha, sem a escala da classe ou do monstro e sem a altura do Budge Dragon ao andar (T20) | M4 |
| TD-0065 | o personagem só com o corpo nu: sem as armas dos monstros, os anexos, as asas, os tecidos e a sombra (T20) | M4 |
| TD-0066 | o brilho do Ice Monster parado, sem rolar a textura (T21) | M3 |
| TD-0067 | a força do brilho sempre a dos dados, sem cair para 0,05 depois do fade-in (T21) | M4 |
| TD-0068 | os efeitos dos monstros (fumaça, fogo, luz nos olhos e flechas) (T21) | M5 |
| TD-0069 | um estado de cada vez, escolhido à mão, sem o ciclo de ações que o servidor comanda (T24) | M4 |

**Resolvidos:**

| Item | Como foi resolvido |
|---|---|
| TD-0055 | o painel Controles mostra a velocidade e o modo de fim do jogo de cada estado, com a fonte, e "Voltar à do jogo" os restaura (T24, CA-09) |

**Mudaram de destino:**

- o TD-0046 foi do M1 para o M3: a parte dos corpos e dos monstros saiu (as pastas `player`, `monster` e `skill` vêm dos dados, T21), e ficaram as pastas dos itens, dos objetos dos mapas e das skills e o `export` do `muimport`, que chegam com os objetos dos mapas, como a decisão 10 da spec dizia;
- o TD-0051 foi do M1 para o M3: a malha de brilho e a força dos monstros vêm dos dados (T21), e ficaram os reflexos, o escurecimento, a soma sem textura e os passes de cada situação, que chegam com os objetos do mapa.

**Mudaram só o texto,** com o mesmo destino:

- o TD-0044 lista os alvos de fuzzing do M1, com os dois desta fatia, `nexum_core_json` e `muonline_characters_data`, para a rodada de 1 hora;
- o TD-0048 e o TD-0049 dizem que o visualizador carrega uma figura de até 6 modelos, um depois do outro;
- o TD-0050 diz que o monstro soma à luz do chão a do nível visual e que o personagem usa a luz do próprio jogador;
- o TD-0056 cobre as cenas `visual_proof_0006_authoring_shell` e `visual_proof_0006_puppet_parts`.

## Erros e lições

Ocorrências da escada do `docs/WORKFLOW.md`, para a `/retrospectiva` decidir o degrau:

1. **A etiqueta de um critério em testes que não o provam** (achado 1). Na fatia 5, o revisor apontou a etiqueta do CA-15 em dois testes da ponte do desenho, e o achado foi julgado "não procede", porque a prova do critério continuava sendo a cena. Desta vez, a etiqueta do CA-14 em testes que rodam na CI escondia que o teste do critério é pulado lá. É o mesmo tipo de erro da P-0045 (o teste de um critério olha o efeito onde o critério diz), agora na etiqueta.
2. **Um teste de memória com a placa que passou aqui e falhou na CI** (T26, `a2fe83f`). O caso do monstro passou no Vulkan deste computador e pediu 48 bytes no Windows (Direct3D 12) e no macOS da CI. É a segunda ocorrência: na fatia 5, a correção de um teste de memória com a placa também só se provou na CI. Desta vez, a falha foi reproduzida aqui com o Direct3D 12, com o Vulkan desligado por duas variáveis de ambiente (as notas da T26 no `tasks.md` dizem como), e a correção passou 5 vezes em 5 antes do envio.
3. **Um desvio do plano fora das notas** (achado 5): as dependências novas do `Mu/Characters` ficaram só na página do módulo, e não nas notas para o report. Primeira ocorrência.
4. **Um comentário que dizia outra coisa que o código** (achados 2, 4 e 6): a pausa no pulso do cabelo, a largura da direita e o tamanho da cena. Primeira ocorrência nesta forma.
5. **O `cmake` rodado fora do ambiente do dev** (T07): um `cmake --build` direto, sem o compilador no caminho, apagou a configuração de `build/windows-dev`, que voltou com um `--fresh`. Primeira ocorrência. A sessão seguinte passou a compilar um alvo só por um roteiro com o ambiente do `scripts/dev.py`, como as notas do `tasks.md` dizem.
6. **O merge antes da retrospectiva** (depois do fechamento, em 2026-12-20). O PR #21 foi mesclado na `main` (`e7fc9ca`) antes de o dono contar o teste e antes da retrospectiva, por engano na ordem. A ordem estava no STATUS, no aviso do `/fechar` e no `docs/WORKFLOW.md`, mas não na página do PR, onde fica o botão do merge, e o PR já tinha saído do rascunho. A branch da fatia foi apagada no GitHub, e a retrospectiva rodou na branch `fatia/0006-retrospectiva`, criada a partir da `main`, com um PR só de documentos. Primeira ocorrência.

**Decidido na retrospectiva (2026-12-20):** três erros repetem um anterior e viraram regras, aceitas pelo dono ("Aceitar as quatro (Recomendado)"). O item 1 repete o achado M-7 da fatia 5 (a etiqueta do CA-15 em dois testes da ponte do desenho): virou a [P-0050](../../docs/PROPOSALS.md), com a regra aplicada e a checagem para a fatia 7. O item 2 repete a correção de um teste de memória com a placa que só a CI provou, na fatia 5 (`b0c8456` e `ccd5159`): virou a [P-0051](../../docs/PROPOSALS.md), uma tarefa da fatia 7. O item 4 repete o achado M-10 da fatia 5 (o comentário do `ReplaceFileBytes` que prometia mais do que o código fazia): virou a [P-0052](../../docs/PROPOSALS.md), aplicada. O item 6 é a primeira ocorrência, mas a defesa é barata e o GitHub a garante: virou a [P-0049](../../docs/PROPOSALS.md), aplicada, e o PR fica em rascunho até a retrospectiva. Os itens 3 e 5 ficam como primeira ocorrência.

**O que funcionou:** o `/orquestrar`, com uma sessão por tarefa da T10 à T30, levou as quatro decisões a você, cada uma com as opções e a recomendação. As voltas das 17 tabelas da central bateram de primeira (T14), e a pergunta da T28 corrigiu um erro da própria central, sem mudar o esperado sem a fonte. Nenhum commit corrigiu um aviso que só o Linux pegava.

Lições técnicas, sem erro da IA, que ficam para as próximas fatias:

- o SDL aumenta a lista das texturas de um buffer de comando na primeira vez que ele liga mais delas, então o aquecimento de um teste de memória precisa passar por cada tipo de quadro nos dois buffers que os quadros medidos usam (T26);
- o cache guarda um vértice para cada combinação de vértice, normal e coordenada de textura da origem, então quem compara com os vértices da central conta os lugares diferentes de cada malha (T28);
- no filtro `--test-case=` do doctest, a vírgula separa filtros: um nome com vírgula vai escapado (`\,`), senão nenhum caso roda e o programa sai com 0;
- um texto JSON de 1 MiB pode ter listas aninhadas até 524.288 níveis: quem percorre os valores anda sem recursão (T06 e T07).

## Propostas geradas

Nenhuma proposta nova durante a fatia. As cinco que a spec aceitou foram aplicadas: a [P-0042](../../docs/PROPOSALS.md) (T01) e a [P-0046](../../docs/PROPOSALS.md) (a checagem, T02), as duas checagens da `docs`; a [P-0039](../../docs/PROPOSALS.md), no ADR 0051 (T16); a [P-0047](../../docs/PROPOSALS.md), as contagens separadas do Render (T17); e a [P-0048](../../docs/PROPOSALS.md), a abertura das figuras numa classe própria (T19). As cinco estão nas processadas. A [P-0037](../../docs/PROPOSALS.md) não foi acionada, porque nenhuma área nova nasceu no módulo MU.

**Da retrospectiva (2026-12-20):** da escada de erros e do merge antes dela, a [P-0049](../../docs/PROPOSALS.md) (o PR em rascunho até a retrospectiva), a P-0050 (a etiqueta de um critério só nos testes que o plano lista como prova dele), a P-0051 (os testes de memória com a placa também com o Direct3D 12) e a P-0052 (o comentário diz só o que o código faz), aceitas; e, dos achados 4, 7 e 8 da revisão, a P-0053 e a P-0054, abertas.

**Para levar à central:** nada. As duas perguntas abertas da resposta da T28 (se as abas da calça atravessam as coxas e por que os ossos 48 e 49 se esticam em cerca de mil chaves) são do original, que o Nexum reproduz, e não mudam o que a fatia promete.
