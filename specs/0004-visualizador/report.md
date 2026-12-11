# Relatório da fatia 4: O visualizador de modelos

## Resumo para o dono

O `MuClient` do build de desenvolvimento agora abre um modelo do cache convertido pela fatia 3, desenha esse modelo com as texturas e toca as animações dele. Você escolhe o modelo na linha de comando (`--authoring --cache cache\mu --model monster/monster01`), gira a câmera com o mouse e troca de animação, de velocidade e de luz pelo teclado. O título da janela mostra o modelo, a animação, a chave e a velocidade. A janela também não abre mais preta: ela só aparece com o primeiro quadro pronto, no cartão de teste e no visualizador.

No seu computador, 12 modelos reais de famílias diferentes abriram com as texturas e animando, com a carga de 16 a 234 ms e os quadros em 16,4 a 16,7 ms em média, a 60 Hz. A asa `.OZT` aparece com as penas recortadas, a Wings of Soul soma o brilho sem retângulo preto, e a Wings of Elf continua com o fundo preto, o caso conhecido. A cena de prova, um boneco próprio, é igual à imagem que você aprovou nos 3 sistemas da CI.

Por baixo, a fatia trouxe quatro peças da engine: os workers (`Engine/Jobs`), o VFS e a carga em duas fases (`Engine/Assets`), as animações (`Engine/Animation`) e o desenho de modelos com shaders próprios, com o skinning, a luz e os três estados das malhas (`Engine/Render`). A pose, o ritmo das animações, a luz e a mistura das cores seguem a central; só a luz do corpo é um valor próprio, porque o visualizador não tem mapa. Também entraram as correções aceitas (P-0031, P-0033, P-0005, P-0004 com o TD-0019, e P-0010) e a marca "tem buracos" com o nome certo no `muimport`.

**Dois pontos esperam a sua decisão** (detalhes em "Revisão" e em "Desvios do plano"): a licença do DXC no Linux (o achado I-2) e como registrar o que a placa do Linux e do macOS faz com a janela escondida.

**Decididos na retrospectiva (2026-12-11):** o pacote do DXC do Linux foi baixado e lido, traz os mesmos termos da Microsoft do Windows, e as ferramentas de shader ficaram só no Windows ([ADR 0048](../../docs/adr/0048-shaders-compilados-no-windows.md)); o CA-16 fica registrado como está, com os dois caminhos aceitos no Linux e no macOS.

## Critérios de aceitação

As provas automáticas rodam em todo `py scripts/dev.py verify` e na CI. A última execução da CI antes do fechamento, com todo o código da fatia e as correções da revisão, ficou verde nos 10 checks; ela e o `verify` desta sessão estão em "O `verify` do fechamento", no fim desta seção.

| CA | Prova | Resultado |
|---|---|---|
| CA-01 | 12 testes com a etiqueta `[0004-CA-01]` em `scripts/checks/tests/test_terms_check.py`: todo termo hexadecimal da lista é recusado também em binário na Engine e no Kit, a lista `scripts/checks/terms_exceptions.txt` libera os 5 usos de hoje (arquivo, linha e motivo), e uma exceção sem uso, repetida ou sem motivo é recusada. 6 sabotagens (commit `4c31a02`) | passou |
| CA-02 | o teste `nexum_test_output_stays_in_the_build_folder` (etiqueta `[0004-CA-02]` em `tests/support/CheckOutputFolder.cmake`) roda os testes de PNG a partir de uma pasta temporária e confere que nada foi criado nela. Os sete programas da P-0033 usam a `FreshFolder` de `tests/support`, com a sabotagem (commit `dbe6e71`) | passou |
| CA-03 | 6 testes com a etiqueta `[0004-CA-03]` em `scripts/checks/tests/test_structure_check.py`: uma biblioteca de uma opção do `vcpkg.json` sem linha no THIRD_PARTY é recusada, com o nome da opção, e uma linha do THIRD_PARTY sem biblioteca também; o Tracy passou para a tabela "Opcionais". 7 sabotagens (commit `1f5e774`) | passou |
| CA-04 | 3 testes com a etiqueta `[0004-CA-04]`: 2 em `Engine/Platform/Tests/SdlMemoryTest.cpp` e o caso de controle em `Games/MuOnline/Tests/FrameAllocationTest.cpp`, que faz o SDL pedir memória dentro da janela contada. Com a troca das funções desligada de propósito, ele falha. 3 sabotagens (commit `089e61d`). Roda nos 3 sistemas, na CI | passou |
| CA-05 | o teste `nexum_render_shaders_match` (etiqueta `[0004-CA-05]` em `Engine/Render/Tests/CheckShaders.cmake`) compila de novo e compara byte a byte os 6 `.inc` no Windows (SPIR-V, DXIL e MSL dos dois shaders) e 4 no Linux (sem o DXIL). No macOS ele é pulado e aparece como pulado. 3 sabotagens (commits `513a6a7` e `77ef490`). Desde a retrospectiva ([ADR 0048](../../docs/adr/0048-shaders-compilados-no-windows.md)), o teste roda só no Windows e é pulado também no Linux | passou no Windows e no Linux; pulado no macOS, como manda o critério. Desde a retrospectiva, pulado no Linux |
| CA-06 | 9 testes com a etiqueta `[0004-CA-06]`: 6 em `Engine/Assets/Tests/VfsTest.cpp` (as maiúsculas do ASCII, a prioridade, o nome que não existe, os nomes recusados antes da leitura e nada lido fora da pasta montada), 2 em `Engine/Platform/Tests/FolderListingTest.cpp` e 1 em `FolderLinkTest.cpp` (o link simbólico, que no Windows sem o privilégio é pulado; a junção do Windows é testada nos outros dois). 5 sabotagens (commits `7a45670` e `2c5afbb`) | passou |
| CA-07 | 9 testes com a etiqueta `[0004-CA-07]` em `Engine/Jobs/Tests/JobSystemTest.cpp`: as tarefas fora da principal, os resultados pela fila de conclusões, N = núcleos − 1 entre 1 e 8, e o fechamento com tarefas na fila sem perder nem repetir nenhuma começada. Também com os sanitizers. 3 sabotagens (commit `9f78577`) | passou |
| CA-08 | 5 testes com a etiqueta `[0004-CA-08]` em `Engine/Assets/Tests/ModelLoaderTest.cpp`. Com a leitura atrasada em 2 s, 190 quadros seguiram, o mais longo com 1,7 ms; os arquivos cortados e inválidos viram um erro com o nome e o motivo, e a textura que falta vira o xadrez magenta (commit `a556b0c`) | passou |
| CA-09 | 6 testes com a etiqueta `[0004-CA-09]`: 5 em `Engine/Animation/Tests/KeyPoseTest.cpp` (os vetores "Pose de três ossos" e "Vértice e normal em ossos diferentes", com tolerância de 0,0001, vindos do `muimport` com as duas etiquetas, `[0004-CA-09] [0003-CA-07]`) e 1 em `GltfExportTest.cpp`: em cada chave de cada clipe, cada nó do glTF lido pela `cgltf` é a matriz que o `Engine/Animation` dá, com tolerância de 0,0001. 2 sabotagens (commit `eaabb22`) | passou |
| CA-10 | 6 testes com a etiqueta `[0004-CA-10]`: 4 em `Engine/Animation/Tests/FrameAdvanceTest.cpp`, com números próprios e as regras neutras da engine, e 2 em `Games/MuOnline/Tests/ModelAnimationTest.cpp`, com a tabela "Avanço a 25 FPS" da central e os números do MU (`kModelClipRules`), inclusive a volta do quadro 0 com velocidade 0 para N − 1. A tabela foi para o módulo MU na revisão (achado I-1). 2 sabotagens na T12 (`08a984a`) e 2 rodadas na revisão (`951cb6b`) | passou |
| CA-11 | 12 testes com a etiqueta `[0004-CA-11]`: 10 em `Engine/Animation/Tests/DisplayedPoseTest.cpp` (o atraso de uma chave, a mistura depois da volta, a trava de X e Y do osso 0, o NLERP pelo caminho mais curto e a pose entre dois ticks com o α, inclusive na volta e, desde a revisão, com α 0), 1 em `BonePaletteTest.cpp` e 1 em `ModelAnimationTest.cpp` (os vetores do pulo da mistura das rotações, até 0,001 em cada componente, com os números do MU). 6 sabotagens (commit `be91918`), mais a do α 0 (`101e555`) | passou |
| CA-12 | 10 testes com a etiqueta `[0004-CA-12]`: 3 em `Engine/Render/Tests/MeshStoreTest.cpp` e 7 em `SceneDrawTest.cpp`. A imagem da placa é igual à mesma cena calculada na CPU, pixel a pixel, com a posição e a normal cada uma no seu osso, a profundidade, e as texturas no texel mais próximo e repetidas. No Windows, no Vulkan e no Direct3D 12; na CI, também no Vulkan do Linux e no Metal do macOS. 3 sabotagens na T14 e 7 na T15 (commits `6ec66c6` e `3b112bf`) | passou |
| CA-13 | 14 testes com a etiqueta `[0004-CA-13]`: 6 em `Engine/Render/Tests/SceneDrawTest.cpp` (os três estados, o limite 0,25, a profundidade e as costas, iguais à CPU), 2 em `SceneListTest.cpp` (os opacos agrupados antes, e os que misturam na ordem de envio) e 6 em `Games/MuOnline/Tests/MeshDrawingTest.cpp` (o estado pelas marcas e pelo canal alfa, nunca pela marca "tem buracos"; o alfa 63 some e o 64 fica misturado; as malhas `hid` e `H` fora do desenho). 11 sabotagens (commits `6a7eb9b` e `ee9cab7`) | passou |
| CA-14 | 5 testes com a etiqueta `[0004-CA-14]`: 3 em `Engine/Render/Tests/FrameStatsTest.cpp` e 2 em `SceneDrawTest.cpp`. No build de desenvolvimento, cada quadro conta os samplers, os desenhos, os triângulos e as trocas de pipeline, e o aviso aparece acima de 2.048 samplers; no de jogador, tudo fica em 0. 5 sabotagens (commit `d421113`) | passou |
| CA-15 | 25 testes com a etiqueta `[0004-CA-15]` em C++: as teclas e o mouse como eventos neutros (`InputTest.cpp`, 4), a janela e o título (`WindowTest.cpp`, `WindowTitleAllocationTest.cpp` e `WindowTargetTest.cpp`), os nomes do cache (`CacheNamesTest.cpp`, 2), a linha de comando (`ClientOptionsTest.cpp`, 5), a tela (`ModelViewerTest.cpp`, 7), a câmera (`ViewerCameraTest.cpp`, 2) e o título (`ViewerTitleTest.cpp`, 2). E os testes do `MuClient` no CTest (`Games/MuOnline/App/CMakeLists.txt`): no build de desenvolvimento, o modelo de teste aberto e desenhado com `--frames` (`muclient_opens_the_model_viewer` e os dois das pastas de texturas), o modelo e o cache que não existem com o código 1 e sem janela, e a linha errada com o código 2 (sem `--cache`, um nome fora do cache, e junto com `--connect`, `--replay` ou `--record`); no build de jogador, `--authoring`, `--cache`, `--model` e `--textures` recusados com o código 2. As teclas e o mouse da tabela do plano também foram conferidos à mão num monstro real, na T25, com o seu "sim" para a IA controlar a tela. 3 sabotagens (commit `617f437`) | passou |
| CA-16 | o teste `[0004-CA-16]` de `Engine/Platform/Tests/WindowTest.cpp` (a janela aberta escondida não aparece até o `Show`) e o padrão `[0004-CA-16]` de `Games/MuOnline/App/CMakeLists.txt`, que confere pelo log a ordem "placa, janela escondida, primeiro quadro, janela mostrada" em três testes do `MuClient`: o cartão de teste (`muclient_draws_300_frames_and_closes`), o cartão no Direct3D 12 (`muclient_falls_back_to_direct3d12_without_vulkan`, só no Windows) e o visualizador (`muclient_opens_the_model_viewer`). Ele aceita os dois caminhos do CA-16. 2 sabotagens (commit `b0f59e7`) | passou; no Windows, os dois caminhos rodam (o Vulkan mostra a janela logo antes do quadro, e o Direct3D 12 desenha escondido). No Linux e no macOS, a CI não mostra qual caminho a placa seguiu (veja "Desvios do plano") |
| CA-17 | o teste `[0004-CA-17]` de `Games/MuOnline/Tests/ViewerFrameAllocationTest.cpp`: com um modelo carregado e animando, as teclas e o mouse, depois de 3 quadros de aquecimento, 1.000 quadros desenhados sem janela não pedem memória, contando o SDL. No seu PC, os 1.000 quadros tiveram 1.349 ticks e 469 quadros com a animação andando. A sabotagem no título derrubou o teste (commit `cb8fcfd`). Roda nos 3 sistemas, na CI | passou; o quadro com a janela ainda pede memória pelo título ([TD-0052](../../docs/TECH_DEBT.md), achado M-1) |
| CA-18 | a cena `visual_proof_0004_model_viewer` (`tests/visual/CMakeLists.txt`) compara a captura do boneco com a imagem que você aprovou (`tests/visual/approved/0004-model-viewer.png`), com tolerância de 1 nível por canal e até 30 pixels acima dela. E 6 testes com a etiqueta `[0004-CA-18]`: 3 em `ViewerCaptureTest.cpp`, 1 em `ClientOptionsTest.cpp`, e 2 do `visualproof` (`ImageComparisonTest.cpp` e `ProofOptionsTest.cpp`, o `--pixels-beyond`). Commits `7ae2dbc` e `904c3b5` | passou nos 3 sistemas da CI: dentro da tolerância de 1 nível no Windows e no macOS; nos dois Linux (llvmpipe), 5 pixels acima dela, dentro dos 30 que você aceitou |
| CA-19 | o teste `muclient_has_the_authoring_mark_only_in_the_development_build` (etiqueta `[0004-CA-19]` em `Games/MuOnline/Tests/CheckAuthoringMark.cmake`) acha a marca do modo de autoria nos bytes do `MuClient` de desenvolvimento e não a acha no de jogador, com o "Usage: MuClient" como controle. Sabotagens dos dois lados (commit `f109791`) | passou nos dois builds |
| CA-20 | verificação manual na T30, em "Os modelos reais (CA-20)", abaixo | confirmado |
| CA-21 | 7 testes com a etiqueta `[0004-CA-21]`: 5 em `Games/MuOnline/Tests/MeshDrawingTest.cpp` (os vetores da central "fator" e "monstro de nível 0, terreno 0,5", com tolerância de 0,001, a luz do corpo 0,7 e o brilho sem o fator) e 2 em `Engine/Render/Tests/SceneDrawTest.cpp` (a imagem da placa igual à conta na CPU, com 1 nível por canal, e a câmera girada sem mudar a cor). 7 sabotagens na T15 e 3 na T23 (commits `3b112bf` e `ee9cab7`) | passou |
| CA-22 | 2 testes com a etiqueta `[0004-CA-22]`: em `TextureConversionTest.cpp`, o SHA-256 de três texturas convertidas é o mesmo do commit `99ec8aa`, de antes do nome novo; em `GltfExportTest.cpp`, o glTF recorta em 0,25 toda textura com canal alfa, com ou sem buracos. Os testes antigos da marca mudaram só de nome (veja "Travas alteradas e testes removidos"). 2 sabotagens (commit `2b84d59`) | passou |

### Os modelos reais (CA-20)

Verificação manual na T30 (commit `f98551e`), em 2026-12-11, no seu computador: Vulkan na GTX 1060 6GB (driver 582.78), com a janela a 60 Hz. O caminho da pasta dos arquivos reais não aparece aqui, e nada da pasta, nem as capturas, entrou no repositório.

**O cache:** o `muimport import` do build atual refez o `cache\mu` em 364 s, com o código 0: 12.826 convertidos, 156 com outro conteúdo, 13 recusados como no original e nenhuma falha. `item/wing02`, `item/wing05` e `monster/monster01` ficaram iguais byte a byte aos do cache da T27.

**Os comandos,** com as texturas na pasta do próprio modelo (nenhum precisou de `--textures`):

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model NOME --frames 900
```

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --capture ARQUIVO.png --authoring --cache cache\mu --model NOME
```

**Os números,** copiados da saída da rodada de 900 quadros: a carga, as malhas desenhadas, os triângulos do primeiro quadro, as animações e os dois relatórios de tempo de 5 s (quadro médio / pior 1% / quadro mais longo, em ms):

| Modelo | Família | Carga | Malhas | Triângulos | Animações | 1º relatório | 2º relatório |
|---|---|---|---|---|---|---|---|
| `monster/monster01` | monstro | 134 ms | 14 de 14 | 680 | 7 | 16,4 / 17,8 / 31,0 | 16,7 / 17,4 / 17,7 |
| `monster/monster176` | o maior modelo com malhas (935.174 bytes) | 234 ms | 4 de 4 | 2.192 | 8 | 16,4 / 17,9 / 30,3 | 16,7 / 17,5 / 18,0 |
| `item/sword01` | item | 17 ms | 1 de 1 | 68 | 1, de 1 chave | 16,6 / 49,9 / 50,6 | 16,7 / 33,9 / 33,9 |
| `item/wing02` | asa 12,1 (`angel_wing.tga`, um `.OZT`) | 18 ms | 1 de 1 | 46 | 1 | 16,4 / 17,5 / 23,4 | 16,7 / 17,7 / 18,2 |
| `item/wing05` | Wings of Soul (`NEWWW.jpg` e `NEWW_R.jpg`, a letra `R`) | 46 ms | 2 de 2 | 872 | 1 | 16,4 / 17,6 / 21,2 | 16,7 / 17,7 / 18,1 |
| `object11/object01` | a letra `H` | 18 ms | 0 de 1 | — | 1 | 16,5 / 33,8 / 50,5 | 16,7 / 34,0 / 34,2 |
| `player/player` | o maior modelo do cache (5.533.750 bytes) | 991 ms | 0 de 0 | — | 284 | 16,4 / 17,5 / 18,0 | 16,7 / 17,5 / 17,9 |
| `player/armorclass01` | uma parte do corpo | 18 ms | 1 de 1 | 150 | 1, de 1 chave | 16,4 / 17,5 / 27,4 | 16,7 / 17,8 / 28,4 |
| `npc/elfmerchant01` | NPC | 24 ms | 1 de 1 | 322 | 2 | 16,4 / 17,6 / 31,9 | 16,7 / 17,4 / 17,7 |
| `object1/bird01` | objeto de mapa que se move | 46 ms | 1 de 1 | 98 | 2 | 16,5 / 17,7 / 42,5 | 16,7 / 17,5 / 17,6 |
| `object1/tree01` | objeto de mapa, com as folhas recortadas | 20 ms | 2 de 2 | 412 | 1 | 16,4 / 17,4 / 28,1 | 16,7 / 18,5 / 24,4 |
| `item/wing01` | Wings of Elf, à parte: o caso conhecido do fundo preto | 16 ms | 1 de 1 | 16 | 1 | 16,4 / 17,4 / 21,6 | 16,7 / 17,7 / 18,6 |

Todas as rodadas terminaram com o código 0, sem aviso nem erro no log, a 25,0 ticks por segundo e sem nenhum tick perdido. A espada teve quadros lentos na primeira rodada (pior 1% de 49,9 ms); uma segunda rodada, de 420 quadros, deu 16,4 / 21,3 / 31,8, e a lentidão não voltou.

**As animações:** uma segunda rodada de cada modelo desenhado leu o título da janela 2,5 s, 4 s e 5,5 s depois do começo. A chave andou em todos, menos em dois: por exemplo, `monster/monster01` em 5,50, 15,00 e 4,25 de 20 chaves, e `object1/tree01` em 6,75, 16,25 e 25,75 de 31. A espada e a parte do corpo têm uma só animação, de 1 chave, e por isso ficam paradas, como a central manda.

**As capturas** (640 × 480, no tick 10 com α 0,5), abertas pela IA: todo modelo com malhas aparece inteiro, com as texturas e a luz de cima. A asa 12,1 mostra as penas recortadas e misturadas ao fundo; a Wings of Soul soma o brilho, sem retângulo preto; a Wings of Elf mostra o fundo preto do caso conhecido; e as folhas da árvore aparecem recortadas. Qual asa é qual vem da seção 8.4 da spec de luz e materiais da central, pelos nomes das texturas lidos nos modelos convertidos.

**Onde os dados não deixam nada a desenhar:**

- os 20 modelos com a letra `H` (`object11/object01` a `object06` e 14 do `object40`) têm uma malha só, com a textura `test12_H.jpg`, e o visualizador deixa a malha `H` de fora, como a central manda. Cada um abre, carrega a textura e desenha só o fundo;
- o maior modelo do cache, `player/player`, e o segundo maior, `player/playertest` (236 animações, 843 ms), só têm animações, sem malha: eles abrem e não desenham nada. O maior modelo com malhas é o `monster/monster176`.

Um risco do plano não apareceu: o `.OZT` que grava a profundidade nas bordas suaves não foi visto, porque as asas foram abertas sozinhas, sem um corpo atrás.

### O `verify` do fechamento

Rodado em 2026-12-11, no Windows, sobre o código final e os documentos do fechamento, com `py scripts/dev.py verify`: tudo passou, com o código 0.

| Passo | Resultado |
|---|---|
| Formatação | OK |
| Build e testes (MSVC) | 87 passaram e 5 foram pulados, de 92 |
| Build e testes com sanitizers | 88 passaram e 5 foram pulados, de 93 |
| Build de jogador e testes | 58 passaram e 3 foram pulados, de 61 |
| Análise estática | 141 arquivos, nenhum problema |
| Checagens do repositório | OK: `docs`, `structure`, `architecture`, `cpp-rules` e `terms` |
| Testes das checagens e dos hooks | 237 e 33 testes em Python; `guard-bash` 128 de 128, `guard-central` 65 de 65, `session-start` 27 de 27 |

Os testes pulados não contam como aprovados. São o `nexum_platform_link_tests` e o `muimport_link_tests`, porque a conta deste Windows não cria links simbólicos (a CI do Linux e do macOS os roda), e os testes `openmu_*`, que precisam do OpenMU de teste ligado e não são desta fatia. O Linux (Clang e GCC) e o macOS só são conferidos pela CI do PR.

**A CI:** a execução [48863689578](https://github.com/ecologycrw/nexum/actions/runs/48863689578), do commit `d6f1690`, é a primeira com todo o código da fatia e as correções da revisão (as execuções do `22294c8` e do `feeb7de` foram canceladas pelos envios seguintes): verde nos 10 checks, com o fuzzing, nos 3 sistemas. Depois dela, só os documentos do fechamento mudaram.

## Paridade

A fatia não mede um nível novo. Ela toca a base do **P2 (visual clássico)** sem medi-lo: a pose dos ossos, o avanço da animação, o atraso de uma chave, a trava da raiz, o pulo da mistura das rotações, as costas dos triângulos, o filtro das texturas, a luz dos modelos e os três estados das malhas seguem a central e são provados pelos vetores dela e pelos exemplos do plano (CA-09 a CA-13 e CA-21). Resultado: todos os vetores batem. Só a luz do corpo é própria (0,7, o valor que a central recomenda para o visualizador sem mapa). Nada disso foi comparado com a imagem do original, o que começa no M3, e a central avisa que nada da luz e dos materiais foi testado no jogo.

## Prova visual

- **A cena de prova** (`visual_proof_0004_model_viewer`): o boneco próprio, feito no código e sem nada do jogo (o tronco, o braço e a mão, com 3 ossos e um clipe de 4 chaves), capturado sem janela no tick 10 com α 0,5, com a luz ligada e a luz do corpo 0,7, em 640 × 480. Você aprovou a imagem na T28 ("Aprovo, já copiei") e a copiou para `tests/visual/approved/0004-model-viewer.png`.
- **O que a IA viu** (Vulkan e Direct3D 12 na sua GTX 1060, iguais pixel a pixel): o boneco inteiro, o "F" legível e sem espelhamento, o braço levantado ao lado (a pose entre a chave 1 e a 2), o topo do tronco claro e a frente escura (0,28 da textura), as costas rosadas do braço pelos 4 furos, a borda semitransparente misturada ao que está atrás e o brilho somado ao braço e ao fundo. **O que ficou ruim:** a frente fica escura, como a luz da central manda, e o topo do tronco aparece só como uma faixa fina. Você observou que, por ser um boneco próprio, a imagem tem poucas métricas a analisar, e que isso está certo.
- **A comparação:** dentro da tolerância de 1 nível por canal no Windows e no macOS. No Linux da CI, o llvmpipe desenha 5 pixels com o texel vizinho, onde dois texels do braço se encontram ("5 of 307200 pixels are beyond the tolerance of 1 level"). Você escolheu aceitar até 30 pixels acima da tolerância nessa cena ("Opção 1"), com o [TD-0056](../../docs/TECH_DEBT.md) e o registro na [P-0008](../../docs/PROPOSALS.md); o cartão de teste da fatia 0 continua sem nenhum.
- **O cartão de teste** (`visual_proof_0000_test_card`) continua passando nos 3 sistemas, com a mesma imagem aprovada.
- **Os modelos reais:** as capturas ficaram fora do repositório (INV-17); o que a IA viu está em "Os modelos reais (CA-20)".
- **O tempo de quadro:** as metas valem a partir do M3. Nos 12 modelos reais, o quadro médio ficou entre 16,4 e 16,7 ms, no ritmo dos 60 Hz da tela, e o pior 1% em 17,4 a 18,5 ms nos segundos relatórios, menos na espada (33,9 ms numa rodada, 21,3 ms na seguinte) e no modelo `H` (34,0 ms), que desenha só o fundo.

## Sala limpa

A fatia reproduz comportamento do original nas tarefas das animações e do desenho: a pose de uma chave (T11), o avanço por tick (T12), a pose mostrada (T13), o skinning e a luz na placa (T15), os três estados das malhas e a ordem (T16), a marca "tem buracos" (T22), o estado e a luz de cada malha (T23), a tela do visualizador, com as animações de 0 ou 1 chave (T24), os modelos reais (T30) e a correção da revisão que levou os números do MU para `Mu/Assets` (`951cb6b`). As outras tarefas são das checagens (T01 a T03), do contador (T04), das ferramentas e dos shaders (T05 a T07), da engine sem nada do MU (T08 a T10, T14, T17 a T20), da regra própria dos nomes do cache (T21), das opções, da janela e das provas (T25 a T29) e da documentação (T31). A checklist foi conferida para a T11 a T13, a T15, a T16, a T22 a T24, a T30 e a correção `951cb6b`:

- [x] Escrito a partir de specs e achados da central, listados no `plan.md`, e não do código do MuMain. O [plano](plan.md#fontes-da-central-usadas) lista as fontes, todas da base do cliente `c405ae907`: as specs `modelos-bmd.md`, `texturas-ozj-ozt.md`, `render/animacoes.md` e `render/luz-e-materiais-dos-modelos.md`, a spec de referência (I.7.1 e I.7.4), e os achados de 2026-12-01 (`valido`), de 2026-12-05 e 2026-12-06 (`consolidado`) e de 2026-12-10 (`consolidado`). Nenhum achado usado está como `revisar` ou `obsoleto`.
- [x] Nenhum código do MuMain aberto durante a escrita. O hook `guard-central` bloqueia a pasta `Client/` da central. As perguntas da fatia foram levadas à central por você, e as respostas chegaram como specs e achados.
- [x] Nenhum nome de variável, comentário ou estrutura copiado do MuMain. Os nomes são do Nexum (`PoseOfKey`, `AdvanceFrame`, `ClipCursor`, `DisplayedPose`, `CursorBetweenTicks`, `ClipRules`, `StateOfMesh`, `DrawingOfMesh`, `ModelViewer` e os outros). Os nomes do original que aparecem (`LockPositions`, `BlendMeshLight`, `PoseFade`, `BodyHeight`) são os das specs da central, citados nos documentos para dizer a fonte, e não estão no código da engine: desde a revisão, os comentários do `Engine/Animation` não citam mais o `LockPositions`.
- [x] Constantes numéricas com a fonte citada numa spec. Da central: o recorte em alfa até 0,25 e o alfa 63 da marca "tem buracos" (`texturas-ozj-ozt.md` e luz e materiais, seção 5); a direção da luz L = (1,3; 0; 2) e os números do fator (0,8, 0,4 e 0,2) (luz e materiais, seções 1 a 4); a luz do corpo 0,7, a recomendação da central para o visualizador sem mapa; a parada em N − 0,01, o salto do quadro 0 para N − 1 e os limites do pulo da mistura (0,001 e 10⁻⁶) (`animacoes.md`, seções 2 e 7), hoje no `kModelClipRules` de `Mu/Assets`; as letras `hid`, `H`, `R`, `N`, `S`, `DC` e `DT` e o nome `mu_rgb_lights.jpg` (Texture Script). Os números próprios (a velocidade padrão de 0,25 chave por tick, o orçamento de 2 ms da carga, os limites de 4.096 ossos, 256 malhas e 1 a 8 workers, o aviso acima de 2.048 samplers, que vem do ADR 0029, e os 30 pixels da prova visual) são escolhas da spec de referência, do plano ou suas, e não imitam o original.
- [x] Código ou XML do OpenMU com o aviso da licença MIT. Nenhum código nem XML do OpenMU foi usado.
- [x] Nenhum asset do MuMain no commit. Nenhum `.bmd`, `.OZJ` ou `.OZT`, nem o cache, nem uma captura de modelo real está no Git. O boneco da cena de prova e os modelos dos testes são próprios, feitos no código (`Private/Viewer/ProofPuppet.cpp`, `Tests/ViewerCacheWriterTest.cpp` e `Tests/ViewerSetup.hpp`). O caminho da pasta dos arquivos reais não está em nenhum arquivo do projeto, e os arquivos de texto dela nunca foram abertos.
- [x] Lacunas levadas à central antes de implementar. Antes da T02, as 9 perguntas da fatia (os 20 monstros, o desenho dos modelos no Classic e o bloco 3) foram respondidas pela central, e a spec e o plano foram revisados com o seu "sim". Em 2026-12-09, a pergunta da asa com fundo preto. Em 2026-12-10, a fatia parou para perguntar o que mostrar numa animação sem chaves, e só seguiu na T24 depois da resposta da central e do seu "Sim, siga a central".

## O que você deve testar

No Windows, com um terminal do PowerShell aberto na pasta do Nexum, na branch `fatia/0004-visualizador`. Você precisa do `cache\mu` que a T30 refez; se ele não existir mais, refaça com o comando `import` da página [MuImport](../../docs/modules/muimport.md#como-usar), que leva uns 6 minutos.

1. Compile o build de desenvolvimento. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Abra um monstro:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/monster01
   ```

   - A janela deve aparecer já com a cor de fundo. Com o Vulkan, a placa padrão, ela aparece logo antes do primeiro quadro; se você chegar a ver o preto, ele dura só uma piscada. Logo depois, o monstro aparece animando.
   - O título mostra, em inglês, o modelo, a animação, as chaves, a chave atual e a velocidade, por exemplo `MuClient - monster/monster01 - clip 1 of 7 (20 keys) - key 4.25 - 0.25 keys per tick (not the game's) - Repeat`. Enquanto o modelo carrega, ele diz `loading`.
   - Teste o mouse e as teclas:

     | Entrada | O que deve acontecer |
     |---|---|
     | botão esquerdo e arrastar | a câmera gira em volta do monstro |
     | roda do mouse | aproxima e afasta |
     | `→` e `←` | a próxima e a anterior animação, do começo, sem mistura |
     | Espaço | pausa e continua; com a pausa, o título termina em `paused` |
     | `.` | com a pausa, avança um tick |
     | `+` e `-` | a velocidade sobe ou desce 0,05 chave por tick, de 0 a 5 |
     | `E` | troca o fim da animação entre `Repeat` (repetir) e `Stop at the end` (parar no fim) |
     | `L` | liga e desliga a luz de direção: desligada, o monstro fica com a cor chapada, e o título termina em `light off` |
     | `Home` | a câmera volta ao começo |
     | `Esc` | fecha o visualizador |

   - Gire a câmera em volta do monstro: a luz vem sempre do mesmo lado do mundo, então o lado claro não acompanha a câmera.

3. Abra os outros modelos da tabela de "Os modelos reais (CA-20)", trocando só o nome depois de `--model`. Veja principalmente:
   - `item/wing02`, a asa com partes transparentes: os furos aparecem, as bordas se misturam ao fundo, e as costas também aparecem;
   - `item/wing05`, a Wings of Soul: a parte que brilha soma luz à imagem, sem um retângulo preto em volta;
   - `object1/tree01`: as folhas aparecem recortadas;
   - `item/wing01`, a Wings of Elf, se quiser ver o caso conhecido: ela aparece com o fundo preto, porque o brilho dela vem dos dados do item, que o visualizador ainda não tem;
   - `player/player` ou `object11/object01`: a janela mostra só o fundo, porque esses modelos não têm nada a desenhar (veja "Os modelos reais").

4. Teste um nome errado. A mensagem deve ser `client: the model monster/naoexiste is not in the cache cache\mu: ...`, e a janela não deve abrir. Depois, o comando abaixo do bloco mostra 1:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/naoexiste
   ```

   ```powershell
   $LASTEXITCODE
   ```

5. Confira que o build de jogador recusa o visualizador. O primeiro comando compila e testa o build de jogador (leva alguns minutos):

   ```powershell
   py scripts/dev.py release
   ```

   ```powershell
   .\build\windows-release\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/monster01
   ```

   A resposta deve ser `--authoring exists only in the development build`, seguida do uso do programa, e o `$LASTEXITCODE` deve dar 2. A spec dizia "opção desconhecida"; o programa diz que a opção só existe no build de desenvolvimento (achado M-7).

6. O cartão de teste, sem `--authoring`, também deve abrir sem a tela preta:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe
   ```

7. O glTF de uma asa (a marca "tem buracos"): exporte a asa 12,1 e abra no Blender, como no teste da fatia 3 (**File > Import > glTF 2.0**, e **Material Preview**). Os furos das penas devem aparecer recortados:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe export --cache cache\mu --model item/wing02 --textures item --out build\asa.glb
   ```

8. No [PR #18](https://github.com/ecologycrw/nexum/pull/18), confira que os 10 checks estão verdes. Antes de aprovar, leia o "Resumo de segurança do PR" (a página "Summary" da execução da CI). Ele lista as 16 travas e documentos explicados em "Travas alteradas e testes removidos", abaixo, "Testes removidos: 30" e 1 arquivo de teste apagado (todos movidos ou renomeados, explicados na mesma seção) e nenhum `NOLINT` novo.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela. Basta contar o que viu: principalmente se algum modelo aparece espelhado, torto, de cabeça para baixo, com a textura trocada ou com a luz estranha.

## Desvios do plano

- **O CA-16 mudou de texto** (T26, commit `b0f59e7`). A medição no seu computador mostrou que o Vulkan no Windows não desenha numa janela escondida, e o Direct3D 12 desenha. Você escolheu "Sim, opção 1": a janela tenta desenhar escondida e, quando a placa não desenha, aparece logo antes do primeiro quadro, que nesse caso é enviado duas vezes. Com o Vulkan, mostrar a janela leva 14 a 18 ms e o quadro sai 2 a 5 ms depois; antes, a janela ficava preta por uns 0,7 s.
  - **Decidido na retrospectiva (2026-12-11):** "Registrar como está (Recomendado)".
  - **Para você decidir:** no Linux e no macOS, o teste aceita os dois caminhos, mas a CI mostra a saída de um teste só quando ele falha, então não se sabe qual caminho a placa desses sistemas segue. A recomendação é registrar assim, como está aqui, porque o resultado que você vê (a janela sem o preto) é o mesmo nos dois caminhos. A outra opção é a CI mostrar a saída desse teste, o que muda a trava `.github/` e ficaria para uma proposta.
- **O CA-18 aceita até 30 pixels acima da tolerância** (T28, commit `904c3b5`). O llvmpipe do Linux da CI desenhou 5 pixels com o texel vizinho. Você escolheu "Opção 1": o `visualproof` ganhou o `--pixels-beyond`, a cena do visualizador aceita até 30 pixels e o cartão da fatia 0 continua com nenhum ([TD-0056](../../docs/TECH_DEBT.md)). A decisão de fundo da [P-0008](../../docs/PROPOSALS.md) continua para o M3.
- **Os números do MU saíram do `Engine/Animation`** (revisão, achado I-1, commit `951cb6b`). O plano punha na engine a parada em N − 0,01, o salto do quadro 0 para N − 1 e os dois limites do pulo da mistura das rotações. Pela sua escolha ("Tirar da engine agora"), a engine os recebe pelo `ClipRules`, com valores neutros por padrão, e os números do MU ficam no `kModelClipRules` de `Mu/Assets`. Por isso o `MuOnline` passou a ligar o `Nexum::Animation` também no build de jogador. Três regras do original continuam na engine, como a IV.10 pede: elas são a [P-0039](../../docs/PROPOSALS.md).
- **O quadro sem memória foi medido sem janela** (T27, achado M-1). O CA-17 mede a tela com o `OffscreenTarget`, como os outros testes de quadro. No `MuClient --authoring` de verdade, o SDL guarda uma cópia de cada título novo da janela, o que pede memória uma vez por tick enquanto a animação toca ([TD-0052](../../docs/TECH_DEBT.md), até o ImGui).
- **A carga também lê as malhas que não são desenhadas** (achado M-2): as malhas `hid` e `H` têm a textura procurada e a malha enviada à placa, mas o visualizador nunca as desenha, e o original nem as carrega ([TD-0057](../../docs/TECH_DEBT.md), para o M3).
- **Cada material tem um passe só** (achado M-6). O plano diz que cada material já é uma lista de passes (IV.9.3). Na prática, cada `MeshDraw` tem um material só, e vários `MeshDraw` da mesma malha fazem o papel da lista.
- **Os textos do programa** (achado M-7): o build de jogador responde ao `--authoring` com "--authoring exists only in the development build", e não com "opção desconhecida", e o título da janela é em inglês, como os outros textos do programa, e não em português como no plano. O "O que você deve testar" já usa os textos de verdade.
- **Peças fora da tabela de alvos do plano:**
  - as câmeras (`LookAt`, `Orthographic` e `Perspective`) no `Engine/Core` (T14);
  - o `SendSyntheticInput` do `Engine/Platform`, para os testes mandarem teclas e mouse pelo mesmo caminho do SDL (T18), e o `Window::SetTitle` (T25);
  - o `WindowTarget::PresentScene` do `Engine/Render`, com a profundidade que acompanha o tamanho da janela (T24);
  - o `--pixels-beyond` do `visualproof` (T28).
- **Correções da CI e do próprio trabalho, fora das tarefas:** o `OffscreenTarget` passou a ter 1 quadro na fila, e não 2, porque no Metal do macOS a terceira lista de comandos pedia memória depois do aquecimento (commit `dc90209`); os `.inc` dos shaders passaram a ser gravados com LF em todo sistema (`3786a2a`); os roteiros do CMake rodados com `-P` passaram a declarar a versão, porque o CMake 3 do Linux da CI os lia com as regras antigas (`77ef490`); e um inicializador que o GCC e o Clang recusam no Linux (`7d4cb2b`).
- **A regra dos nomes do cache** (T21): só o lado do cache foi para `Mu/Assets`. Qual arquivo original dá cada nome continua no `muimport`, porque a checagem `terms` recusa os nomes dos formatos originais no jogo.
- **Os modelos reais:** o CA-20 pedia pelo menos 8; a T30 abriu 12, inclusive os dois casos que não desenham nada, explicados em "Os modelos reais (CA-20)".
- **Nenhum ADR além do [0047](../../docs/adr/0047-shaders-compilados-pelo-dev.md).** As outras decisões seguem a spec de referência ou são detalhes da implementação, registrados aqui, nas páginas dos módulos e no [tasks.md](tasks.md). Os dois módulos novos já estavam previstos no ARCHITECTURE, e a carga no `Engine/Assets` está no plano aprovado (a [P-0038](../../docs/PROPOSALS.md) propõe separá-la).

## Revisão

A revisão independente rodou em 2026-12-11, sobre o commit `277db60`, depois do `verify` verde nesse commit. O revisor, com contexto limpo, não achou nada crítico. Ele achou 3 problemas importantes e 9 menores, e todos foram conferidos no código e procedem. As correções vão até o commit `22294c8`, e o `verify` passou nesse commit (92 testes, 93 com sanitizers, 61 no build de jogador, a análise estática sem problemas e as checagens). O detalhe de cada achado está na seção "Revisão" do [tasks.md](tasks.md).

**Importantes:**

1. **I-1, os números do MU no `Engine/Animation`** (a linha vermelha, INV-03). Corrigido em `951cb6b`, pela sua escolha "Tirar da engine agora" (veja "Desvios do plano"). Duas rodadas de sabotagem: com a engine ignorando as regras que recebe, 4 casos da engine e 4 do módulo MU falharam; com os números do MU trocados, a engine passou e os mesmos 4 casos do módulo MU falharam.
2. **I-2, a licença do DXC no Linux. Decidido na retrospectiva (2026-12-11):** com "Baixar e ler (Recomendado)", o pacote do Linux (`linux_dxc_2026_09_28.x86_x64.tar.gz`, com o mesmo SHA-512 do vcpkg) foi lido numa pasta temporária. Ele traz o mesmo `LICENSE-MS.txt` ("solely for use on Windows") e a `libdxil.so`. Com "Sim, tire agora", a opção `shader-tools` ficou só no Windows, e o teste dos shaders passou a ser pulado no Linux, como no macOS ([ADR 0048](../../docs/adr/0048-shaders-compilados-no-windows.md), no lugar do 0047). O texto abaixo é o do fechamento. O pacote do DXC da Microsoft para o Windows traz os termos de licença da Microsoft, que permitem o uso "solely for use on Windows". O vcpkg instala o pacote do Linux na CI, e o [THIRD_PARTY](../../docs/THIRD_PARTY.md) não diz se ele traz os mesmos termos. Você escolheu "Não baixe agora", então ninguém leu o pacote do Linux. As opções:
   - **baixar o pacote do Linux (13 MB) numa pasta temporária, só para ler a licença** (a recomendação): é o que você tinha aceitado na T05, e a decisão seguinte depende do que estiver escrito nele;
   - **tirar o Linux da opção `shader-tools`:** o teste dos shaders passaria a rodar só no Windows e seria pulado no Linux, como no macOS;
   - **manter como está,** aceitando o risco de os termos valerem também no Linux.
3. **I-3, o salto da pose com α 0.** Com α exatamente 0, o quadro desenhado no começo de uma animação e depois da volta mostrava uma chave perto do fim. Corrigido em `101e555`, com um teste que falhou antes da correção e passa depois.

**Menores corrigidos:** o teste do `MuClient` que confere a ordem do log ganhou a etiqueta `[0004-CA-16]` (M-8); a quebra de linha de um comentário de `GltfExport.hpp`, e o STATUS passou a dizer, no presente, que a luz e os materiais seguem a central, sem declarar paridade (M-9) (commit `d94c3a8`).

**Registrados:** a carga das malhas que não são desenhadas virou o [TD-0057](../../docs/TECH_DEBT.md) (M-2), e a carga num alvo próprio, a [P-0038](../../docs/PROPOSALS.md) (M-3).

**Ficam explicados aqui:**

- o quadro sem memória medido sem janela (M-1), em "Desvios do plano";
- o `ModelViewer::Show` tem cerca de 70 linhas com 6 etapas, num arquivo que a CONVENTIONS aponta como código de referência (M-4). Ele fica como está nesta fatia; dividi-lo é o primeiro candidato quando a tela ganhar o ImGui;
- a segunda cópia do `kMeshCapacity`, do `kTextureCapacity` e do `ModelRequest` (`ViewerApp.cpp` e `ViewerCapture.cpp`), e a do `Small` e do `SmallAsciiLetters` (M-5): pela regra de três, só anotadas;
- o material com um passe só (M-6) e os textos do programa (M-7), em "Desvios do plano".

## Travas alteradas e testes removidos

**Travas alteradas.** Pela comparação do `git diff --name-only main...HEAD` com a lista de travas do `AGENTS.md`, mudaram 14 arquivos de trava, e o resumo de segurança lista também 2 documentos do dono:

| Trava | O que mudou | Aprovação do dono |
|---|---|---|
| `scripts/checks/forbidden_terms.txt`, `scripts/checks/nexum_checks/terms_check.py`, `scripts/checks/terms_exceptions.txt` (novo) e o teste `test_terms_check.py` | a `terms` recusa a grafia em binário de `0xC1` a `0xC4` na Engine e no Kit, com a lista de exceções dos 5 usos de hoje (T01, `4c31a02`, P-0031) | decisão 4 da spec, aprovada em 2026-12-05, com a confirmação na hora de cada edição |
| `scripts/checks/nexum_checks/structure_check.py` e o teste `test_structure_check.py` | a `structure` confere as bibliotecas das opções do `vcpkg.json` com o THIRD_PARTY, nos dois sentidos (T03, `1f5e774`, P-0005) | decisão 4 da spec, e "Sim, pode mudar" na hora, em 2026-12-09 |
| `tests/architecture/frame_allocations/AllocationCounter.cpp`, `AllocationCounter.hpp` e `CMakeLists.txt` | o contador entrega ao SDL as funções de memória que contam, pelo `Engine/Platform` (T04, `089e61d`, P-0004 e TD-0019) | decisão 4 da spec, e "Sim, pode mudar" na hora, em 2026-12-09 |
| `vcpkg.json` e `CMakePresets.json` | a opção `shader-tools` (o `sdl3-shadercross`, o `directx-dxc` e o `spirv-cross`), só nos presets de desenvolvimento do Windows e do Linux de 64 bits (T05, `e6d27e9`, ADR 0047) | decisões 2 e 4 da spec, e "Sim, pode" na hora, em 2026-12-09, junto com os downloads; os termos da Microsoft, "Sim, aceito" |
| `tests/visual/approved/0004-model-viewer.png` (novo) | a imagem aprovada da cena de prova do visualizador (T28) | você aprovou e copiou a imagem: "Aprovo, já copiei", em 2026-12-11 |
| `docs/referencia/README.md` e `docs/referencia/especificacao-engine-propria-caminho-b.md` | a cópia da spec de referência trocada pela versão da central de 2026-12-09 (commit `a8f8460` da central), com o hash novo (`82d7c70`, P-0036) | a seu pedido, em 2026-12-09, com a confirmação em cada troca |

**Os documentos do dono** que o resumo também lista: o `docs/ROADMAP.md` mudou no `/planejar`, para pôr a fatia 4 em "Agora", com a aprovação da spec (2026-12-05), e de novo em 2026-12-09, para dizer que a luz do visualizador segue a central ("pode arrumar aqui mesmo nessa sessão", `34f5818`). O `docs/VISUAL.md` ganhou a captura com `--authoring` e o `--pixels-beyond` na T31 ("Sim, aplique"). O `cmake/` não mudou: embutir os shaders não pediu função nova. O resumo não lista nenhum `NOLINT` novo.

**Testes removidos:** nenhum teste foi apagado nem enfraquecido. O resumo de segurança conta 250 testes adicionados, 30 removidos e 1 arquivo de teste apagado, porque ele conta como removido todo caso cujo nome sai de um arquivo. Os 30 foram movidos ou renomeados:

- **25 casos do `Games/MuOnline/Tools/MuImport/Tests/KeyPoseTest.cpp`,** o arquivo apagado (T11, `eaabb22`, TD-0043). A pose de uma chave saiu do `muimport` e foi para o `Engine/Animation`, e os testes foram junto: os 5 da pose e da normal, com os vetores da central, para `Engine/Animation/Tests/KeyPoseTest.cpp`, com as duas etiquetas (`[0004-CA-09] [0003-CA-07]`); o da pose de referência e os seus 4 casos, para o mesmo arquivo; os 2 do modelo sintético, para `ModelConversionTest.cpp`, agora pela pose da engine; e os 3 das normais aproximadas, com os seus 10 casos, para `ApproximateNormalsTest.cpp`, com os mesmos nomes.
- **1 caso do `ModelExportTest.cpp`** (os nomes do cache), que foi para `Games/MuOnline/Tests/CacheNamesTest.cpp` com a regra (T21, `1a40760`).
- **4 casos renomeados pela marca "tem buracos"** (T22, `2b84d59`), com as mesmas conferências: "the cutout turns on" virou "the texture has holes" e "does not turn the cutout on" virou "does not make holes" (`TgaTextureTest.cpp`), "without the cutout" virou "without holes" (`TextureConversionTest.cpp`) e "the cutout off" virou "without holes" (`Engine/Assets/Tests/TextureTest.cpp`).

Na revisão (I-1), a tabela da central do CA-10 e os vetores do pulo do NLERP do CA-11 saíram dos testes da engine e foram para `Games/MuOnline/Tests/ModelAnimationTest.cpp`, com os números do MU; os testes da engine passaram a usar números próprios e as regras neutras. Nenhuma conferência se perdeu: as duas rodadas de sabotagem estão em "Revisão".

## Itens provisórios

**Criados** em [TECH_DEBT.md](../../docs/TECH_DEBT.md), cada um com o destino:

| Item | O que é | Destino |
|---|---|---|
| TD-0047 | os shaders não são compilados de novo com o programa aberto (o hot-reload da IV.18) | M3 |
| TD-0048 | os workers sem prioridade entre as tarefas e sem o `parallel_for`; as poses só na principal | M3 |
| TD-0049 | a carga de um modelo por vez, sem os grupos de vida nem a contagem de referências | M3 |
| TD-0050 | a luz do corpo fixa em 0,7, com a força do brilho e o alfa do objeto em 1 | M3 |
| TD-0051 | o brilho só pela letra `R` e pelo nome `mu_rgb_lights.jpg`, sem os dados de cada item, monstro e objeto | M1 |
| TD-0052 | o visualizador só pelo teclado e pelo mouse, com tudo no título, que pede memória ao SDL a cada título novo | M1 |
| TD-0053 | as teclas e o mouse fixos no código, sem a camada de ações | M6 |
| TD-0054 | a troca de animação sem mistura, sem o `PoseFade` e sem o giro da cabeça | M4 |
| TD-0055 | a velocidade das animações escolhida no visualizador, e não a do jogo | M1 |
| TD-0056 | a cena de prova do visualizador aceita até 30 pixels acima da tolerância, por causa do llvmpipe | M3 |
| TD-0057 | a carga também lê e envia as malhas `hid` e `H`, que nunca são desenhadas | M3 |

**Resolvidos:**

| Item | Como foi resolvido |
|---|---|
| TD-0007 | o teste do CA-19 confere que a marca do modo de autoria está no `MuClient` de desenvolvimento e não no de jogador (T29) |
| TD-0017 | o build de desenvolvimento conta os samplers de cada quadro e avisa acima de 2.048 (T17, CA-14) |
| TD-0019 | o contador de alocações vê também a memória que o SDL pede, nos 3 sistemas (T04, CA-04) |
| TD-0043 | a pose de uma chave saiu do `muimport` e foi para o `Engine/Animation`, e o glTF a usa de lá (T11, CA-09) |

**Mudaram de destino:** o TD-0014 (o cartão de teste como a tela do `MuClient`) passou do M1 para o M3, pela decisão 5 da spec: o visualizador só existe no build de desenvolvimento, e o build de jogador não teria o que mostrar no lugar do cartão.

**Mudaram só o texto,** com o mesmo destino: o TD-0045 diz que os workers já existem, e o TD-0046 diz que o visualizador segue a mesma regra das pastas de texturas do `export`.

## Erros e lições

Ocorrências da escada do `docs/WORKFLOW.md`, para a `/retrospectiva` decidir o degrau:

1. **Código que passa no Windows e quebra no Linux, de novo** (T09, corrigido no `7d4cb2b`; T07, corrigido no `77ef490`). Um inicializador com nomes que deixava membros de fora, que o GCC e o Clang recusam, e um roteiro do CMake que o CMake 3 do Linux lia com as regras antigas. É a quinta fatia seguida com esse tipo de erro. A defesa da P-0019 funcionou de novo: a CI do PR em rascunho pegou cada um no push seguinte. O `tasks.md` ganhou o comando do `clang-tidy` com os avisos do Linux, e a regra do `cmake_minimum_required` nos roteiros rodados com `-P` ficou anotada.
2. **Um programa de terceiros rodado antes de ler a licença** (T05). A IA rodou o tradutor de shaders uma vez, num teste fora do projeto, antes de ler os termos da Microsoft que vêm no pacote do DXC, e contou isso a você. Primeira ocorrência.
3. **Uma afirmação sobre a central feita sem procurar** (2026-12-10). A IA disse que a central não falava do que mostrar numa animação sem chaves, sem ter procurado; você perguntou, a IA procurou, e a pergunta foi levada à central. Primeira ocorrência.
4. **As escolhas de duas sessões fora da lista "Decisões do dono"** (T21 e T22). O `/situacao` de 2026-12-10 mostrou que as escolhas dessas sessões ficaram só nas notas, sem as suas palavras. Primeira ocorrência.
5. **Dois defeitos que só a revisão viu:** os números do MU no `Engine/Animation` (I-1, a linha vermelha) e o salto da pose com α 0 (I-3). Os dois foram corrigidos com teste e sabotagem. No fim da fatia 3, a revisão também tinha achado uma falha da linha vermelha (a `terms` contornada com números em binário, a P-0031); é a segunda vez que a revisão acha algo do MU onde a engine não devia saber.
6. **Um arquivo gerado com o fim de linha do Windows** (T06, corrigido no `3786a2a` antes da T07): os `.inc` saíam com CRLF no Windows e nunca seriam iguais aos do repositório. A própria IA viu, antes do teste da T07 existir. Primeira ocorrência.

Lições técnicas, sem erro da IA, que ficam para as próximas fatias:

- o Vulkan no Windows não desenha numa janela escondida, e o Direct3D 12 desenha (T19 e T26);
- o llvmpipe do Linux pode pegar o texel vizinho onde dois texels se encontram, por arredondamento (T28, P-0008);
- no Metal do macOS, a primeira vez que o SDL usa uma lista de comandos nova pede memória, mesmo depois do aquecimento: o `OffscreenTarget` usa 1 quadro na fila (`dc90209`);
- o SDL guarda uma cópia de cada título novo da janela (TD-0052), mas não copia um título igual ao que já tem: por isso uma sabotagem da T25 não derrubou o teste, e o código mantém a conferência própria;
- configurar o build de jogador tira as ferramentas de shader do `vcpkg_installed`: rode `py scripts/dev.py configure` antes de usar o `shadercross` à mão;
- o `verify` tem de rodar em primeiro plano, porque o hook do fim do turno compila a mesma pasta e os dois juntos quebram o ninja;
- a CI do macOS às vezes não consegue máquina no GitHub e cancela os jobs: conferir os checks do macOS antes de fechar.

## Propostas geradas

- **P-0036:** trocar a cópia da spec de referência pela versão da central de 2026-12-05. Vinda do hook do início da sessão; aplicada na fatia (`82d7c70`), com a versão de 2026-12-09.
- **P-0037:** as áreas dentro dos módulos de um alvo só (o Kit e cada jogo), agrupadas e com as fronteiras vigiadas. Vinda do seu pedido depois da T30; aberta.
- **P-0038:** a carga de modelos num alvo próprio, para os formatos não dependerem da placa de vídeo. Vinda da revisão (achado M-3); aberta.
- **P-0039:** as três regras do original que ficaram no `Engine/Animation`. Vinda do seu pedido depois do achado I-1; aberta.

A [P-0031](../../docs/PROPOSALS.md) (a `terms` com os números em binário), a P-0033 (a pasta de saída dos testes), a P-0005 (a `structure` com as opções do `vcpkg.json`), a P-0004 (o contador que vê a memória do SDL) e a P-0010 (a janela sem a tela preta), aceitas para esta fatia, foram aplicadas: a T01, a T02, a T03, a T04 e a T19 com a T26. A parte da P-0030 que cabia aqui (o VFS pronto para montar um pacote depois) também foi feita, na T10.

O detalhe de cada uma está em [PROPOSALS.md](../../docs/PROPOSALS.md).

**Para levar à central:** nada novo. Os 20 monstros do M1 e as exceções de cada um já estão na seção 8 da spec das animações da central, para a fatia que animá-los.
