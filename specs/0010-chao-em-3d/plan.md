# Plano da fatia 10: O chão de Lorencia em 3D

## Resumo para o dono

Primeiro, os consertos e as regras que você já aceitou, começando pelo build que às vezes não refaz tudo. Depois, o chão de baixo para cima: o arquivo do mapa vira uma grade no cache; o Kit ganha a altura, a câmera, a luz e o chão dividido em partes; e a placa de vídeo aprende a desenhá-lo. Em seguida, a ferramenta do mapa ganha a aba em 3D, com o mouse e a ordem de andar, e as cenas de prova param para você aprovar. No fim, os números de Lorencia de verdade, os tempos e a hora de fuzzing.

## Abordagem

As tarefas seguem esta ordem. Cada uma termina com o teste, o `verify` e um commit.

**Os consertos e as regras (1 a 12):**

1. **A P-0076,** com a parte do `dev.py` na P-0080 (trava `scripts/dev.py`). Vem primeiro porque todo resultado do `verify` depende dela. Até ela, o `dev.py` roda pelo Bash.
2. **A P-0075** (travas `.claude/hooks/`, `tests/hooks/`, `scripts/dev.py` e a linha do `CLAUDE.md`).
3. **A P-0074,** com a guarda do terminal da P-0080 (travas `.claude/hooks/` e `tests/hooks/`).
4. **A P-0082** (trava `scripts/checks/`), para já valer nos critérios desta fatia.
5. **O código da P-0080:** o aviso do painel Mapa, os comentários (também os três que citam o TD-0043), a fonte da coluna 169 e os testes.
6. **A P-0083 e a P-0085** (travas `scripts/checks/` e `.claude/skills/fechar/`), depois da 5, que corrige os três comentários.
7. **A P-0078:** o desenho sem uso da ferramenta do mapa.
8. **A P-0077:** medir a lentidão do `muonline_tests` e corrigir a causa.
9. **A P-0084** (trava `scripts/checks/`), antes da primeira área nova do Kit.
10. **A P-0066 nos leitores,** com a P-0064: o começo do cabeçalho dos formatos do cache, o número de um caminho e o inteiro numa posição.
11. **O resto da P-0066,** com as cópias e a mensagem do replay da P-0080.
12. **A P-0038:** a carga num módulo próprio, com o ADR 0059.

**O chão (13 a 29):**

13. **A grade do chão,** `.nxtiles`, no `Engine/Assets`, com o ADR 0058 e o alvo de fuzzing.
14. **A leitura do `.map`** no `muimport`, com os vetores da central e o alvo de fuzzing.
15. **A conversão,** o índice, o relatório e os arquivos reais, com o cache do dono refeito.
16. **A altura e o raio no Kit,** na área `Grid`.
17. **A câmera no Kit,** na área nova `Camera`, com os números do MU.
18. **A grade de luz no Kit,** na área nova `Light`, com a regra das encostas do MU.
19. **O chão no `Engine/Render`:** o shader, as texturas numa pilha só e a luz na placa.
20. **As partes do chão no Kit,** na área nova `Terrain`: a malha de cada uma, a caixa em volta e as que a câmera vê, com as escolhas do MU para cada célula.
21. **A água.**
22. **A carga do mapa,** num worker e com o orçamento do quadro.
23. **A aba em 3D** da ferramenta do mapa, com a câmera e a troca da luz das encostas.
24. **O mouse no chão:** a célula marcada, a escolha, a ordem de andar e as marcas.
25. **A memória do quadro** com o chão em 3D.
26. **As cenas de prova,** que param e esperam o seu "sim" nas imagens (trava `tests/visual/approved/` e o `docs/VISUAL.md`).
27. **Lorencia de verdade:** os números da central, os 100 pontos e os tempos.
28. **A hora de fuzzing,** depois de todo o código dos leitores. Se a revisão mudar um leitor, o alvo dele roda de novo.
29. **A documentação viva.**

Depois, o `/revisar`, o `/fechar`, o seu teste e a `/retrospectiva`.

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `scripts/dev.py` (trava) | o build igual em qualquer console e a conferência das dependências (P-0076); a marca da pasta de build (P-0075); a função longa do `one` dividida, com os testes que faltavam (P-0080) |
| `scripts/checks` (trava) | a `docs` (P-0082, P-0083 e P-0085), a `architecture` (P-0084) e os testes em Python |
| `.claude/hooks/`, `tests/hooks/`, `CLAUDE.md` e `.claude/skills/fechar/` (travas) | o `stop-check.ps1` (P-0075), o `guard-central.ps1` (P-0074), o `guard-bash.ps1` (P-0080), o `command-text.ps1`, novo, que os dois usam (T03), a linha do hook no `CLAUDE.md` e a frase do ensaio (P-0083) |
| `nexum_assets`, `nexum_assets_tests`, `nexum_assets_allocation_tests` | a grade do chão, o valor novo do índice, o começo comum dos cabeçalhos (P-0066), o cabeçalho das três grades num lugar só (T13) e a saída da carga e da fonte de uma pasta (P-0038, T12) |
| `nexum_asset_loading` (novo), `nexum_asset_loading_tests` (novo, no lugar do `nexum_assets_loading_tests`) | o `ModelLoader` e a fonte de uma pasta (`FolderSource`, T12), sem mudar o que eles fazem |
| `nexum_gridrpg`, `nexum_gridrpg_tests`, `nexum_gridrpg_allocation_tests` | a altura e o raio (`Grid`), a câmera (`Camera`), a grade de luz (`Light`) e as partes do chão (`Terrain`); e, na `Grid`, a conta do passo entre duas células (T11), a pergunta se um ponto está numa célula de altura especial, que a câmera do MU faz (T17), e a altura própria de um canto, que a luz das encostas usa (T18) |
| `other_game`, `other_game_tests` (trava) | as áreas novas, com os números dele |
| `nexum_render`, `nexum_render_tests`, `nexum_render_allocation_tests`, `nexum_render_shaders` | o desenho do chão, os shaders dele e as contagens do quadro, com o depósito das peças de um chão e a pilha de texturas, e o que os três jeitos de desenhar dividem num lugar só (T19); várias partes de um chão enviadas à placa numa viagem só (T22); quanto o quadro esperou pela tela; e a cópia de uma vez da imagem lida da placa (T08) |
| `nexum_authoring`, `nexum_authoring_tests` | o painel pelo qual a cena do programa aparece, sempre encaixado, com o fundo pintado em volta dela; o painel que a ferramenta põe na frente das outras abas; e a pergunta se um painel foi desenhado (T23) |
| `MuOnline`, `muonline_tests`, `muonline_frame_allocation_tests`, `muonline_real_cache_tests` | a ligação com o `nexum_asset_loading` (T12); a área nova `Mu/Ground`; a ligação com o `nexum_jobs` e o `nexum_assets`, que com a carga do chão é também do build de jogador, e a tarefa que lê o cache num worker (`CacheReading`), que saiu do `Mu/MapTool` para a raiz do módulo, onde as duas áreas a usam (T22); a aba em 3D no `Mu/MapTool`; a matriz que encolhe o desenho para uma parte da janela, que saiu da `ViewerCamera` para a raiz do módulo, onde o visualizador e a ferramenta do mapa a usam (T23); o tempo do processador no `Mu/Foundation`; as cópias da P-0066 e da P-0080; nos testes que desenham sem janela, um dispositivo de vídeo por arquivo (T08); e, no `Mu/Assets`, o nome da grade do chão no cache, com as listas dos modelos e dos mapas mostrando que a deixam de fora (T15) |
| `MuClient` | a espera pelo próximo tick das três janelas, num lugar só (T11); as opções `--at X,Y` (a célula para onde a câmera olha) e `--ground` (a captura só do chão), só no build de desenvolvimento; o depósito do chão na janela das ferramentas (T23); a linha do processador no fim das três janelas (T27); o `--ground` sem o `--cache`, que grava a cena de prova do chão (T26); e, no `CMakeLists.txt` dele, cada etiqueta das fatias 4 a 9 logo antes do teste dela (T04) |
| `muimport_formats`, `muimport_tool`, `muimport_tests`, `muimport_allocation_tests`, `muimport_real_data_tests` | a leitura e a conversão do `.map`, o relatório, a versão da conversão, a P-0064 e a P-0066; na importação, a origem de uma grade do chão, que o valor novo do índice já pede (T13); e a contagem das células misturadas pela regra da `Mu/Ground` (T20) |
| `nexum_gridrpg` e os testes dele, `nexum_animation` (T05) | só comentários e a conferência vazia do `PredictedWalkTest.cpp` (P-0080) |
| `tests/integration/openmu` | a última coluna da zona segura no `WalkOnTheServer.cmake`: 172, e não 169, com a fonte (T05); e a ligação do `openmu_wrong_walk` com o `nexum_asset_loading` (T12) |
| `tests/visual` | as cenas `visual_proof_0010_ground` (nova) e `visual_proof_0010_map_tool`, no lugar da `visual_proof_0009_map_tool`; e a etiqueta da fatia 8, que sai da cena da fatia 9 (T04) |

**As áreas** (`areas.txt`), com as ligações novas:

| Área | Usa |
|---|---|
| Kit: `Camera` (nova) | nenhuma |
| Kit: `Light` (nova) | `Grid` |
| Kit: `Terrain` (nova) | `Grid`. A `Light` não foi preciso: o canto da luz é o mesmo da grade, uma coluna e uma linha (T20) |
| MU: `Ground` (nova, nos dois builds) | `Assets` e `World`. Na T17, só a `World`, pelo bit da altura especial, e na T20 também pelo da célula sem chão; a `Assets` entrou na lista com a carga, pelos nomes do cache (T22) |
| MU: `MapTool` | as de hoje e a `Ground` |

## Os consertos e as regras

- **P-0076, o build:** a tarefa mede as duas saídas da proposta, os textos do compilador em inglês (`VSLANG=1033`) e a página de código fixa, e escolhe a que funciona sem instalar nada. Nos dois casos, depois de compilar, o `dev.py` lê o `ninja -t deps` e falha se um objeto que inclui cabeçalhos ficou com zero dependências. As duas fontes que ficam sempre com zero saem da conta por serem lidas, e não por uma lista escrita à mão: uma não inclui nada, e a outra só inclui cabeçalhos do compilador, que o ninja deixa de fora (T01). O teste compila um exemplo mínimo nos dois consoles, muda o cabeçalho e confere que o objeto é refeito. **A escolha (T01):** o inglês. O `dev.py` configura do zero, uma vez, a pasta cuja linha gravada tem acentos, e recusa um compilador sem as mensagens em inglês. A pasta do profiler, que ele não configura, leva o inglês dentro de cada comando do compilador ([guia do dev](../../docs/setup/DEV.md#profiler)).
- **P-0075, o hook:** ele lê o histórico da sessão que o Claude Code entrega e procura as edições dela entre os arquivos mudados. Sem conseguir ler, ou com um comando de terminal que pode ter mudado algo, ele compila, como hoje. Um comando pode ter mudado um arquivo quando rodava no momento em que o arquivo mudou pela última vez (T02). A marca do `dev.py` guarda o número do processo, para o aviso, e é o sistema que a tira quando o processo termina: um número repetido em outro programa prenderia o comando seguinte (T02).
- **P-0074 e P-0080, as guardas:** a da central recusa o comando de terminal que lê o `.claude/central.local.json`, com o aviso de hoje. A do terminal olha também dentro do texto dado a um `bash -c` ou a um `powershell -Command`, e dentro do que um `docker exec`, um `$( )` entre aspas ou a entrada de outro terminal rodam (T03). As duas separam os comandos da linha com o mesmo arquivo, e sem ele recusam tudo (T03). Os testes têm uma mensagem de commit, uma busca e um texto entre aspas que passam.
- **P-0082:** com a spec `em-andamento`, a `docs` faz as perguntas do fechamento só para o critério em que todas as tarefas que o citam estão `[x]`. Um critério que o quadro "Testes" prova por verificação manual fica para o report. A etiqueta de um `CMakeLists.txt` vale pelo comando logo depois dela, como já é nos arquivos `.cmake`. Num comentário com outras palavras, a etiqueta é recusada, porque não contaria para teste nenhum (T04). A verificação manual é a da coluna que começa com essas palavras: no CA-24, que cita antes um programa, a etiqueta é cobrada (T04).
- **P-0083:** nas fatias concluídas a partir da 10, cada passo numerado de "O que você deve testar" tem uma linha na tabela "O ensaio do seu teste". A linha tem só o número do passo na coluna "Passo" e algo escrito em cada coluna, e dois passos com o mesmo número pedem duas linhas (T06).
- **P-0085:** o tamanho máximo do "Agora" é medido no STATUS de hoje, com folga: 3.000 caracteres, para os 2.133 de hoje (T06). Um `TD-NNNN` fora da tabela é recusado nos documentos vivos e no código, em qualquer tipo de arquivo (T06). O TD-0016, que cita de onde veio, e os exemplos dos testes da própria checagem ficam numa lista curta de exceções, cada uma com o motivo. Um teste recusa uma exceção que não serve mais (T06).
- **P-0077, a medição:** o mesmo programa, nos dois computadores que já têm número (o do dono e o da CI), com o tempo por caso. Os suspeitos a separar são a abertura do dispositivo de vídeo, as janelas, o antivírus e o número de núcleos. Se a correção pedir uma trava, como o `CMakePresets.json`, ela volta ao dono. **O resultado (T08):** a causa é abrir um dispositivo de vídeo por caso com o driver da placa de verdade, que os detectores de memória deixam cerca de 5 vezes mais lento. Os casos que desenham sem janela dividem agora um por arquivo, e a imagem lida da placa é copiada de uma vez. O antivírus, os núcleos e as janelas em si ficaram de fora, com os números na [P-0077](../../docs/PROPOSALS.md).
- **P-0084:** a `architecture` lê as áreas do `Kit/GridRpg/areas.txt` e os `#include` do "outro jogo". Uma área sem nenhum uso é recusada com o nome dela. O teste de cada área nova mostra um caso em que os números do MU dariam outro resultado. Na T09, as áreas passaram a sair das pastas, que a checagem já compara com o `areas.txt`: assim, uma área sem linha na lista também é vista. Só um cabeçalho público conta como uso (T09).
- **P-0066 e P-0064, nos leitores:** o começo do cabeçalho (a marca, a versão, o reservado, a versão da conversão e o SHA-256) vira uma função só, com os mesmos motivos de hoje. Os testes de bytes e de recusas dos quatro formatos passam sem mudar. O número de um caminho segue uma regra só, a que não aceita um número que não cabe em 32 bits. A leitura do `.att` recebe também o M do nome, para o aviso dizer que o jogo não abre aquele arquivo. Os arquivos que ele abre são os da spec da central: o `EncTerrain{N}` da pasta e o 312, o 351, o 352 e o 401 (T10).
- **O resto da P-0066:** a espera pelo próximo tick, o "1 mensagem / 2 mensagens", a linha de texto dos painéis, o "(x, y)" de uma célula e a conta do passo entre duas células. A mensagem do `ReplayServer.cpp` muda junto, porque o arquivo já muda, e o `muonline_recording` entra no pedido de fuzzing. **Onde cada um ficou (T11):** a espera, no `App/Private/TickWait.hpp` do `MuClient`; os três textos, na raiz do módulo MU (`Mu/CountText.hpp`, `Mu/CellText.hpp` e `Mu/PlainText.hpp`), que toda área já pode usar, então nenhuma ligação nova entrou no `areas.txt`; e a conta do passo, na `Grid` do Kit, junto do `GridStep` (`GridCell.hpp`). Duas cópias do "(x, y)" ficam onde estão, porque as camadas não deixam: a das leituras do `muimport`, que não conhecem o módulo MU nem o Kit, e a do `HeightField.cpp` do Assets, na engine. A do `muimport` era do `AttributeFile.cpp`, e na T14 passou para o `Private/Formats/MapFileText.hpp`, que a leitura do chão também usa, com o texto do número do mapa que não é o da pasta.
- **P-0038:** o `ModelLoader` vai para o módulo `Engine/AssetLoading` (`nexum_asset_loading`, alias `Nexum::AssetLoading`), acima do Assets, do Render e do Jobs. O `nexum_assets` fica com os formatos e o VFS e deixa de ligar o Render e o Jobs. Um teste confere os alvos que o `nexum_assets` liga. **O que foi junto (T12):** a fonte de uma pasta do VFS (`FolderSource`), que lista e lê os arquivos pelo Platform. O Platform leva o SDL, e com ela no `nexum_assets` o CA-09 não seria verdade. O `Vfs` e a interface das fontes continuam nele, que liga agora só o Core.

## O chão no cache

**A leitura do `.map`** (`Formats/Ground`, no `muimport`): recebe os bytes e o N da pasta. Só o `World{N}/EncTerrain{N}.map` é aberto, sem diferenciar maiúsculas; os outros `.map` ficam na conta dos que não são abertos.

| O que | Resposta |
|---|---|
| tamanho diferente de 196.610 bytes | recusa, conferida antes de decifrar |
| número do mapa diferente de N | recusa, como o jogo, que fecha |
| versão diferente de 0 | aviso |
| índice da camada 1 acima de 29, ou da camada 2 acima de 29 e diferente de 255 | aviso, com a quantidade de células e a primeira delas |

**A grade do chão** (`.nxtiles`, versão 1, ADR 0058), em little-endian:

| Parte | Conteúdo |
|---|---|
| o cabeçalho, 52 bytes | a marca `NXTILES` e o byte `1A`; a versão (2); o reservado (2); a versão da conversão (4); o SHA-256 da fonte (32); as colunas (2) e as linhas (2), de 1 a 4.096 |
| a camada de baixo | 1 byte por célula, linha por linha a partir de y = 0: o número do desenho |
| a camada de cima | 1 byte por célula; 255 = nenhuma |
| a mistura | 1 byte por **canto**, o de (x, y) de cada célula: 0 = só a de baixo, 255 = só a de cima |

- O formato é neutro: ele não sabe que desenho é um número nem que tamanho tem uma célula. Um jogo com até 255 desenhos cabe nele. Qualquer número é aceito em cada parte, também o 255 na camada de baixo (T13): um arquivo com ele só dá aviso, e tem de caber na grade.
- **O cabeçalho das três grades,** a de alturas, a de células e a do chão, é o mesmo, e a leitura dele, com os dois lados, fica num lugar só, sem mudar nenhum byte nem motivo das duas de hoje (T13).
- **O nome no cache:** `ground/world{N}.nxtiles`. O índice ganha o resultado "grade do chão" (5), sem mudar o formato dele.
- **A imagem de luz e as texturas já estão no cache,** como texturas comuns (`textures/world1/terrainlight.jpg.ktx2`, `tilegrass01.jpg.ktx2` e as outras). Nada novo é convertido para elas. O jogo confere, ao carregar, que a luz tinha 256 × 256 no arquivo original.
- **A versão da conversão passa para a 3,** porque a P-0064 muda os avisos guardados no índice, e um arquivo sem mudança guardaria o texto velho. O cache inteiro é refeito uma vez, na tarefa 15.
- **O relatório** ganha a parte do chão: por mapa, as células de cada desenho nas duas camadas e as células com mistura. Essas contagens ficam na entrada do índice, como as dos atributos, para um mapa reaproveitado também as mostrar (T15). "Com mistura" é a conta da central (§3), "base e camada 2 por cima": 20.170 células em Lorencia (T15).

## O chão no Kit

Tudo aqui é neutro: as medidas, os ângulos, as luzes e as regras chegam do jogo.

- **`Grid/HeightGrid.hpp`:** as alturas de uma grade, com o lado da célula, a altura de quem está fora e a regra da altura especial como dados do jogo. Dá a altura de um canto, a de um ponto (a mistura dos 4 cantos, primeiro em Y e depois em X) e a dos dois triângulos de uma célula. Também é um dado do jogo o que fica no lugar dos cantos que faltam na última coluna e na última linha (T16): no MU, os do outro lado, como se o mapa desse a volta. Uma célula sem os 4 cantos não tem triângulos.
- **`Grid/GroundRay.hpp`:** a célula e o ponto que um raio atinge primeiro. Percorre só as células que o raio cruza, em vez de todas as visíveis, e testa os dois triângulos de cada uma. Um ponto em cima de uma aresta conta, ao contrário do original, que o perde. Um teste compara com a busca bruta, por todos os triângulos. O raio é uma linha de um ponto a outro, e o fim dela é o alcance que o jogo dá (T16). Como no original, só a face de cima conta.
- **`Camera/AerialCamera.hpp`:** a posição, a vista, a projeção e o raio de um pixel, a partir de um alvo, dos ângulos, da distância, do ângulo horizontal de referência, da proporção de referência e dos dois planos. O ângulo vertical vem da proporção de referência, e nunca da janela. O zoom por níveis anda uma fração do que falta a cada tick, e o desenho interpola entre dois ticks. Como ficou (T17):
  - **a altura do olho** é outra regra do jogo: uma parte da distância, medida pelo chão, mais um número fixo. No MU ela é D − 150 e não vem dos ângulos, por isso só uma distância mira os pés;
  - **o raio de um pixel** vai do olho ao ponto que aparece naquele lugar da imagem, a uma profundidade medida para a frente. Assim a `Camera` não usa a `Grid`: quem as junta é o jogo;
  - **tudo em `double`,** e quem entrega as matrizes à placa as arredonda uma vez. Os ângulos chegam em graus, como nas fontes;
  - **o zoom** tem o cabeçalho dele, `Camera/CameraZoom.hpp`.
- **`Light/LightGrid.hpp`:** uma cor por canto. A luz de base é a imagem dada pelo jogo vezes o fator da encosta, que é uma regra opcional (a direção do sol e a soma). Trocar a regra refaz só a grade. As luzes dinâmicas entram depois, por cima dela, com os valores acima de 1 guardados. Como ficou (T18):
  - **a unidade é o nível da imagem de 8 bits,** de 0 a 255, e não de 0 a 1: a luz de uma imagem sem encosta é um número inteiro e fica exata. A conta é em `double` e guardada em `float`, então a última casa, que cada sistema arredonda de um jeito, não muda a cor no truncamento;
  - **a encosta** é o triângulo dos outros três cantos da célula, como na §6.3. A altura é a que veio do arquivo, também ao lado de uma célula de altura especial, e os cantos que faltam seguem a regra das alturas do jogo: por isso a ligação da `Light` com a `Grid`;
  - **a luz chega por canto,** linha por linha a partir de y = 0, e quem vira a imagem é o jogo;
  - **a soma, o corte e o truncamento:** o quadro soma as luzes dele numa cópia da base, e uma função dá os 4 bytes no fim. Nada corta antes disso.
- **`Terrain/GroundParts.hpp`:** o chão em partes de 16 × 16 células, cada uma com a malha e a caixa em volta dela, e as que uma câmera vê. O jogo diz, para cada célula, o desenho de baixo, o de cima, se cada um anda e se a célula existe. A última coluna e a última linha não são desenhadas. Como ficou (T20):
  - **o que a câmera vê** tem o cabeçalho dele, `Terrain/ViewVolume.hpp`: a pergunta é sobre uma caixa qualquer, feita com a matriz da câmera, então a `Terrain` não usa a `Camera`, e os objetos do mapa podem usá-la depois. O "não" é certo, e o "sim" pode ser à toa;
  - **a folga** da pergunta é o que o arredondamento da placa pode mover um ponto, e cresce com os números da conta: longe da origem, ela é maior;
  - **quanto da imagem uma célula cobre** também vem do jogo, um passo para cada textura, porque o lugar na textura sai da posição no mapa inteiro;
  - **o canto** que o Kit dá tem tudo o que o vértice da placa pede, sem ser o tipo dele. Quem copia um no outro é o jogo (`GroundVertices`);
  - **depois da carga, só as caixas ficam** no computador: as malhas estão na placa.

## O chão no Engine/Render

- **As texturas numa pilha só** (`Texture2DArray`), com um sampler sem suavizar e com repetição. Os desenhos de um mapa têm tamanhos diferentes (128 e 256 em Lorencia), e uma pilha pede um tamanho só: cada um é aumentado até o maior lado repetindo os pontos, o que dá exatamente a mesma cor sem suavizar. Um desenho que falta é branco, como no original.
- **O vértice do chão:** a posição, a coordenada de cada textura, o número das duas, o canto da grade de luz, o alfa da de cima e se cada uma anda. Cada célula tem os seus 4 vértices, porque os desenhos são da célula inteira.
- **A luz por canto** vai para a placa num buffer à parte, 4 bytes por canto, já cortada em 0 a 1 e truncada em 8 bits, como o original faz no vértice. O shader de vértices a lê. Trocar a luz das encostas, e no futuro uma tocha, muda só esse buffer.
- **Um passe só:** o shader mistura a de baixo com a de cima e multiplica pela luz. O original desenha em dois passes, e a diferença do arredondamento fica dentro de 1 nível.
- **Dentro da cena:** o chão é uma parte da `SceneList`, desenhado antes das malhas e com a mesma profundidade. As contagens do quadro ganham os desenhos e os triângulos dele.
- **Como ficou (T19):** as partes, a pilha e a luz ficam num depósito próprio, o `GroundStore`, cada uma com o seu handle. Quem envia uma parte dá só os 4 vértices de cada célula, em volta dela, e o módulo faz os dois triângulos: a diagonal, do primeiro canto ao terceiro, fica num lugar só. A pilha (`TextureStack`) é montada sem a placa, então um worker pode montá-la, com até 256 texturas, e um lado que não cabe um número inteiro de vezes no maior é recusado. O canto da luz é uma coluna e uma linha, o que a onda da água também usa. Cada parte sabe até que textura e que canto ela vai, e o quadro a recusa antes de a placa ler fora da pilha ou da grade. Uma luz nova vai num envio próprio ([TD-0088](../../docs/TECH_DEBT.md)). Várias partes podem ir numa viagem só (T22).
- **A água:** quatro números por quadro, a deriva, a altura da onda, a fase do tempo e a fase por coluna. O módulo não sabe que é água. Como ficou (T21): os quatro vão no `GroundDraw`, com o nome `GroundMovement`, e o shader de vértices os soma só às texturas que andam. As fases são em voltas inteiras, e não em radianos, para o shader tirar as voltas sem perder casas: a placa só promete um bom seno perto de 0. A coluna é a do canto da luz.

## O chão no módulo MU

**A área nova `Mu/Ground`,** com cada número e a fonte dele:

| Peça | O que faz |
|---|---|
| `GroundNumbers` | os números da câmera, das encostas, da água, do fundo e do alcance do raio, conferidos na compilação onde der |
| `GroundLight` | as duas opções da luz das encostas, com os nomes, o padrão e a regra de cada mapa; e a luz de cada canto, tirada da imagem, com a recusa de outro tamanho (T18) |
| `CameraTarget` | o ponto que a câmera segue: os pés do personagem e, numa célula de altura especial, Z = 1.201 (T17) |
| `GroundTextures` | o nome da textura de cada índice e as pastas com um chão especial, com o motivo de cada uma |
| `GroundCells` | a regra das duas camadas: qual é a de baixo, qual é a de cima e quais andam; qual célula não tem chão; quanto da textura uma célula cobre; e a recusa de outro tamanho e de uma textura fora das 30 (T20) |
| `GroundWater` | o tempo do quadro virado nos quatro números do desenho, com a volta de 20 s da deriva e a de 720 s do vento (T21) |
| `GroundVertices` | os cantos do Kit como o Render os recebe, porque um não conhece o outro (T20) |
| `GroundLoading` | a carga de um mapa: num worker, as grades, a luz, as texturas e as partes; na thread principal, o envio dentro dos 2 ms do quadro; e a escolha da luz das encostas, para o mapa que está lá e para os próximos (T23) |
| `GroundScene` | o que uma câmera vê de um chão carregado, na lista da cena, com o corte das partes (T23) |

- **As texturas com o mesmo nome em `.jpg` e `.tga`:** o chão usa a `.jpg`. A `.tga` de mesmo nome é a da grama.
- **Os mapas com um chão especial,** pela pasta: `World8` e `World68` (água animada), `World11` (o mapa não desenha o chão), `World25` (a superfície de água de Kalima), `World40`, `World47`, `World52` e `World70` a `World75` (texturas com transparência), `World64` e `World67` (lava que anda) e `World81` e `World82` (transparência). O painel diz qual é o caso. O Battle Castle usa outro sol na opção de 2021 e é o mapa 30, da pasta `World31`, conferido na central na tarefa 18. Ele tem a regra dele e não entra nesta lista.
- **O que o mapa guarda:** um mapa aberto é uma peça só. Abrir outro solta as malhas, as texturas e a luz do anterior de uma vez.
- **Um pedido novo durante uma carga:** o mapa pedido por último é o que vale, como na abertura do mapa em 2D.
- **Como ficou (T22):** a carga, com os tempos medidos, está na [página da área](../../docs/modules/mu-ground.md#a-carga-de-um-mapa). O que o plano deixava em aberto:
  - **o que se vê durante a troca:** nada, só o fundo, até o mapa novo estar inteiro na placa. É o que a troca "de uma vez" pede, e o depósito só precisa do lugar de um mapa;
  - **o pedido** leva a pasta e a grade de atributos, como o do mapa em 2D;
  - **as texturas** são numeradas de novo no worker, só as que as células desenhadas usam;
  - **os limites** são os do jogo, 256 × 256 células, e uma escolha do Nexum, 1.024 pontos num lado de textura;
  - **os 2 ms** são contados pelo relógio que a carga recebe, e o do teste é do teste. As partes vão de 4 em 4: uma por viagem, Lorencia levava 2,5 s no build de desenvolvimento, acima da meta de 2 s, e com 4 leva 1,0 s. A pilha das texturas é uma viagem só e passa dos 2 ms sozinha.

## A ferramenta do mapa

- **As duas abas no centro,** "Chão" e "Mapa". A do chão deixa ver a cena desenhada por baixo dos painéis, com a câmera ajustada à área livre, como o visualizador já faz.
- **Para onde a câmera olha:** com uma sessão, o personagem, no ponto entre as duas células em que ele está e na altura do chão ali. Sem ela, a célula do `--at X,Y` ou o meio do mapa. O arrasto move esse ponto pelo chão e solta a câmera do personagem; um botão a prende de novo.
- **A roda** passa pelas 8 distâncias do original. No jogo elas vêm travadas; na ferramenta, não.
- **O painel Camadas** ganha a escolha da luz das encostas. O `--capture` usa sempre a do MuMain.
- **As marcas** são as do mapa em 2D, postas na tela pela câmera, na altura do chão. O que as duas abas dividem (a escolha, as ordens, os lugares e as cores) continua num lugar só.
- **A célula sob o mouse** é marcada com os 4 cantos dela na altura do chão, então a marca acompanha a encosta.
- **A captura:** `--capture ARQUIVO --authoring --map` grava a cena da ferramenta, e com o `--ground`, só o chão. Com `--cache` e `--at X,Y`, ela grava o chão de um mapa do cache; essa imagem nunca entra no repositório.
- **Como ficou (T23):** o que cada painel faz está na [página da ferramenta](../../docs/modules/mu-maptool.md#o-chão-em-3d). O que o plano deixava em aberto:
  - **o vão no meio dos painéis:** o ImGui só deixa ver a cena com o centro vazio, e as duas abas o ocupam. A casca ganhou um painel que diz onde a cena aparece, e ela pinta o fundo em volta. Isso muda o `Engine/Authoring`, que o plano não citava. As ferramentas sem esse painel, como o visualizador, continuam iguais;
  - **a aba da frente:** a ferramenta abre sempre no chão, também com uma arrumação gravada antes, que recebe a aba nova no centro;
  - **a câmera e as marcas são do mesmo momento:** ela é calculada junto com os painéis, no passo 1, com o ponto entre os dois ticks que o quadro anterior deixou, como as marcas do mapa em 2D. Calculada só no desenho, ela andaria um quadro à frente das marcas da T24, que tremeriam sobre o chão;
  - **seguir o personagem** é uma escolha só para as duas abas, e um clique numa linha do Em volta também leva a câmera do chão;
  - **o arrasto** leva junto o ponto do chão que estava embaixo do ponteiro;
  - **a luz recusada pela placa** recusa o mapa, com o motivo, para a imagem nunca mostrar outra luz que não a escolhida;
  - **as opções:** o `--at` vale também na janela, sem uma sessão. O `--ground` pede o `--cache` até a T26, que lhe dá a cena de prova, e grava o primeiro mapa da lista, que no cache do dono é Lorencia, com a água aos 5 segundos;
  - **a cena de prova da fatia 9** continua só com o mapa em 2D no centro, até a T26: a ferramenta sem um depósito para o chão é a de antes.
- **Como ficou (T24):** o mouse no chão está na [página da ferramenta](../../docs/modules/mu-maptool.md#o-chão-em-3d). O que o plano deixava em aberto:
  - **o lugar só do que as duas abas dividem:** a regra do clique e do arrasto, as marcas com as ordens e a escolha, e um contrato que diz onde um ponto do mapa fica na tela. O mapa em 2D e o chão são as duas implementações dele. As ordens são uma só para as duas abas, então o motivo de um clique recusado aparece nas duas;
  - **a célula do clique** é a marcada naquele mesmo quadro: ele é lido depois da câmera, e o arrasto e a roda, antes dela;
  - **quem fica sem marca:** quem está atrás da câmera, fora do mapa, numa célula sem chão ou numa de altura especial, que o servidor não deixa ninguém pisar andando. A aba diz quantos são. Um caminho que passa por uma célula assim para na borda dela e continua depois;
  - **um morro na frente não esconde as marcas,** que são desenhadas por cima da cena. Da célula marcada e da escolhida, só aparece o triângulo virado para a câmera: na margem do rio, o outro ficava dobrado por cima dele;
  - **a altura de uma marca** é a de quem está em pé ali, e a da célula marcada, a dos triângulos desenhados, como no quadro "a altura de um ponto".
- **Como ficaram as cenas de prova (T26)**, na [página da ferramenta](../../docs/modules/mu-maptool.md#o-chão-em-3d). O que o plano deixava em aberto:
  - **o conteúdo próprio do chão** é um lugar só para as duas cenas: as texturas, as alturas, a luz e a grade, nos arquivos de um mapa do cache, lidos pela carga de verdade;
  - **a cena da ferramenta tem lugares próprios para quem está nela,** porque a câmera do jogo mostra menos células que o mapa em 2D: com os lugares da fatia 9, só o personagem apareceria. O mapa, os painéis e os nomes são os mesmos. A cena da fatia 9 continua no código, para os testes dela, sem mudar nenhum valor esperado;
  - **as contagens do Camadas** ficam inteiras ao lado da barra de rolagem;
  - **a folga foi medida por um passo provisório do build,** que desenhou as duas cenas em cada sistema da CI e escreveu quantos pontos mudavam em relação às imagens propostas: a CI não mostra a saída de um teste que passa, mas mostra a de um passo do build. Ele saiu quando o dono aprovou as imagens.

## Os tempos

- **O tempo do processador por quadro** (TD-0024): do começo do quadro até ele estar pronto, sem a espera pela tela. O `WindowTarget` diz quanto esperou, e o resumo do fim da sessão ganha essa linha.
- **O tempo do quadro na placa:** o SDL GPU não mede o tempo da placa por dentro. A medição desenha 600 quadros sem janela, em 1.920 × 1.080, esperando a placa em cada um. O número inclui o processador, então é um teto do tempo da placa, e o report diz isso.
- **A carga:** do pedido até o mapa inteiro na placa, e o maior quadro nesse tempo, no computador do dono.
- **Como ficou (T27):** os números estão na [página da área](../../docs/modules/mu-ground.md#os-tempos-dos-quadros), e a linha do processador, na [do tempo](../../docs/modules/time.md#o-trabalho-do-processador). O que o plano deixava em aberto:
  - **a linha é das três janelas,** e não só da ferramenta do mapa, com o pior 1% da sessão inteira. O quadro que abre a janela fica fora dela;
  - **a meta do processador** continua no TD-0024 até a retrospectiva, quando o dono a escolhe com os números;
  - **os 15.310 cantos** são os que têm o fator menor que 1, como a central conta. Na tela, 14.736 escurecem, porque 574 já são pretos na imagem de luz;
  - **os 100 pontos** comparam também o ponto, e não só a célula: numa célula pouco torta, uma diagonal errada muda um e não a outra.

## Visão de destino

- **O chão** é o passe 2 da lista fixa da IV.9.1. Os objetos entram na mesma cena, depois dele.
- **A grade de luz** já nasce no Kit, com a base e a soma separadas. As luzes dinâmicas, da próxima fatia, somam na cópia do quadro. Os modelos leem a mesma grade, sem o corte.
- **As partes de 16 × 16** são as que os objetos vão usar para o próprio agrupamento.
- **A câmera, o raio e a carga** não sabem que existe uma ferramenta: a tela do jogo usa as mesmas peças.
- **O formato** guarda o que o arquivo do mapa diz, sem a regra do MU. Os mapas com um chão especial só pedem outra tabela de texturas, outro material ou a troca por tempo, na `Mu/Ground`.
- **A carga** ganha a prioridade, os grupos de vida e a contagem de referências com os objetos, que são centenas de modelos divididos entre mapas (TD-0048 e TD-0049). O módulo próprio da P-0038 é o lugar deles.
- **As texturas** podem ganhar compressão e mipmaps no mesmo formato. No Classic, o chão continua lendo só o nível inteiro.

## Simplificações provisórias

| Item provisório | Por que é provisório | Destino |
|---|---|---|
| A luz das encostas só se troca no painel da ferramenta do mapa, e a escolha não fica salva ([TD-0091](../../docs/TECH_DEBT.md), T23) | a configuração do jogador chega no M7, com a chave `video.classic_slope_light` do [ADR 0057](../../docs/adr/0057-render-forward-e-luz-das-encostas.md) | M7 |
| A grama não é desenhada: o campo aparece só com a textura do chão ([TD-0089](../../docs/TECH_DEBT.md), T20) | pede outro jeito de desenhar e o gerador de sorteios (TD-0022); combina com os tufos, que são objetos | M3 |
| Os mapas com um chão especial não abrem em 3D ([TD-0090](../../docs/TECH_DEBT.md), T22) | cada caso pede uma peça própria, e nenhum é preciso para Lorencia | M4 |
| O chão em 3D só aparece na ferramenta do mapa; a tela do jogo continua com o cartão de teste ([TD-0014](../../docs/TECH_DEBT.md)) e não espera o mapa ([TD-0033](../../docs/TECH_DEBT.md)) | só o chão ainda não é o mundo | M3 |
| Uma luz nova do chão vai à placa num envio próprio, que não serve a uma luz que muda a cada quadro ([TD-0088](../../docs/TECH_DEBT.md), T19) | nesta fatia, a luz só muda com a troca das encostas; as tochas são da fatia das luzes dinâmicas | M3 |
| O tempo da placa é medido com uma espera por quadro, sem um relógio dentro dela ([TD-0092](../../docs/TECH_DEBT.md), T27) | o SDL GPU 3.4.20 não o oferece | M7 |

**Continuam com o destino no M3,** pela decisão 11 da spec: o TD-0009, o TD-0014, o TD-0016, o TD-0024, o TD-0033, o TD-0042, do TD-0045 ao TD-0051, do TD-0056 ao TD-0058, o TD-0066, o TD-0077, o TD-0079 e o TD-0086. O TD-0022 continua com a fatia do primeiro sorteio, que passa a ser a da grama.

## Decisões e dependências

- **ADRs novos:** o 0058, a grade do chão e a versão 3 da conversão; e o 0059, a carga num módulo próprio.
- **Bibliotecas externas novas:** nenhuma.
- **Formatos da engine:** a grade do chão e o valor novo no índice (decisão 8).
- **Contrato de rede:** não muda.
- **Travas:** as da decisão 12 da spec, cada mudança explicada antes da edição.
- **Os arquivos reais:** o `muimport` e os testes dele leem os `.map` da decisão 4. O caminho da pasta, os arquivos e as imagens do Lorencia de verdade nunca entram no repositório.
- **O `docs/VISUAL.md`:** as regras da decisão 10 e as cenas novas.

## Fontes da central usadas

Base: o cliente `c405ae907` e o servidor `b53c704c6`. A versão da central é a do commit `3edf651cb`. O achado do chão está `consolidado`.

| Comportamento | Fonte na central | Base |
|---|---|---|
| O arquivo do chão, com o vetor e as medições | `docs/specs/formatos/chao-do-mapa-map.md`, §1, §11.1, §11.2 e §11.4; `knowledge/formatos/2026-12-27-chao-de-lorencia-map-e-desenho.md` | `c405ae907` |
| A cifra de mapa | `docs/specs/formatos/atributos-de-terreno-att.md`, §4.1 | `c405ae907` |
| Quais arquivos de atributos o jogo abre, para o aviso do `muimport` (T10) | `docs/specs/formatos/atributos-de-terreno-att.md`, "Visão geral", "Quem abre cada variante"; `knowledge/formatos/2026-11-22-arquivo-encterrain-att.md`, "Quais arquivos o cliente abre" | `c405ae907` |
| As texturas, a mistura, a repetição e a diagonal | a spec do chão, §2 a §5; `docs/specs/formatos/texturas-ozj-ozt.md`, "Sentido do U e do V" | `c405ae907` |
| A luz do chão e as duas opções das encostas | a spec do chão, §6 e §11.3; `docs/specs/render/luz-e-materiais-dos-modelos.md`, §3 | `c405ae907` |
| O número do mapa do Battle Castle (T18). A central não o diz numa frase só; são três lugares que combinam | a spec do chão, §6.1 e §6.2 (o mapa pelo nome e como "o cerco"); `docs/specs/formatos/atributos-de-terreno-att.md`, "Visão geral" e §5.1 (a grade do cerco e as muralhas do castelo dele, na pasta 31); a spec das alturas, "A pasta de cada mapa" (a pasta 31 é a do mapa 30); e, no OpenMU, o `CastleSiegeInitializer.cs`, que põe o cerco no mapa 30 | `c405ae907` e `b53c704c6` |
| A água | a spec do chão, §7 | `c405ae907` |
| As células sem chão, o lado de fora, o fundo e a borda | a spec do chão, §9 | `c405ae907` |
| A câmera e o zoom | a spec do chão, §10; a spec de referência, I.4 e IV.8 | `c405ae907` |
| A célula sob o mouse | a spec do chão, §5 e os exemplos da §10; a spec de referência, IV.7.5 | `c405ae907` |
| A altura de um ponto e a altura especial | `docs/specs/formatos/heightmap-ozb.md`, "Altura num ponto qualquer"; a spec de referência, I.3.1 e IV.7.1 | `c405ae907` |
| A cor de uma célula numa foto do MuMain | a spec do chão, §6.3 | `c405ae907` |
| Onde a zona segura de Lorencia acaba a leste, para o teste da caminhada (T05) | `docs/specs/formatos/atributos-de-terreno-att.md`, "Visão geral", §5 e §6 (o valor 1 e a leitura da cópia do servidor); a coluna 172, medida no `Terrain1.att` do OpenMU e no cache do dono | `b53c704c6` e `c405ae907` |

## Suficiência das descrições

Os exemplos foram refeitos só com a descrição, num roteiro próprio fora do repositório, em 2026-12-27, e bateram com os da central. **Três diferenças,** que não mudam nenhuma regra e vão para a central [sem pressa](#para-levar-à-central-sem-segurar-a-fatia):

- **o quarto exemplo de clique** da §10 só bate com o herói na altura 219, a do canto da célula (184, 121). Pela regra das duas specs, a altura no meio dela é 213,375, e o ponto clicado seria (17.752,49; 12.122,07), na mesma célula. O teste dá a altura do herói como entrada, com os dois casos;
- **a tabela do zoom** da §10 diz de que lado do herói cai o meio da tela com os dois lados trocados em relação à posição da câmera que a própria §10 dá (T17). As distâncias batem: 39, 26, 13, 0, 13, 26, 39 e 52. O teste confere as distâncias, e não o lado;
- **a contagem de Devias** da §6.3 (T18): ela diz 25.169 cantos que escurecem pela regra de 2021 em `World3`. A mesma conta, refeita à parte com as alturas do cache do dono, dá 29.567. Em Lorencia, ela dá exatamente os 15.310 e os 938 da central.

**A posição da câmera** usa o cosseno de 45°, que a central escreve como 0,7071. Com ele, os cinco pontos e os quatro cliques saem iguais aos da central em todas as casas que ela escreve. Com 0,7071 redondo, como na primeira conta deste plano, sobrava até 0,01 (T17).

### Comportamento: o arquivo do chão

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | os 196.610 bytes e o N da pasta; duas camadas por célula e um alfa por canto | §1 |
| Ordem dos passos | decifrar o arquivo inteiro; conferir; a camada 1, a camada 2 e o alfa, com x andando primeiro | §1 |
| Tempos | não se aplica: é uma conversão, no computador do dev | — |
| Limites e casos de erro | o tamanho, o número do mapa, a versão, os índices acima de 29 e o arquivo ausente | §1 |
| Números | 2 + 3 × 65.536 bytes; 255 = nenhuma; os offsets 2, 65.538 e 131.074 | §1 |
| Camada (INV-03) | a leitura em `Formats/Ground`, no `muimport`; o formato neutro no `Engine/Assets`; o significado dos números em `Mu/Ground` | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o arquivo sintético da §11.1 | SHA-256 em claro `57c6008f…eab7af5` e no disco `3e28f2a5…68e9095` | calculado; bate com a central, também cifrado |
| a célula (17, 33) dele | k = 8.465, camada 1 = 4, camada 2 = 13, alfa = 49 | calculado; bate com a central |
| o mesmo arquivo com o byte 1 em 2, na pasta 1 | recusa pelo número do mapa | calculado pela descrição |
| Lorencia: os índices 0 e 5 na camada 1; "nenhuma" na camada 2 | 53.106 e 7.939 células; 43.785 | fornecido pela central |

### Comportamento: as texturas e a mistura

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | os dois índices da célula, os alfas dos quatro cantos e a posição no mapa; a cor de cada pixel | §2 a §4 |
| Ordem dos passos | a base de todas as células, e depois a de cima, pelo alfa; aqui, num passe só, com a mesma conta | §3 |
| Tempos | não se aplica | — |
| Limites e casos de erro | os quatro alfas em 1 escondem a camada 1; uma textura que falta é branca vezes a luz; as exceções por mapa | §2 e §3 |
| Números | 64 pixels por célula; a tabela dos 30 nomes; sem suavizar, com repetição; a diagonal de (x, y) a (x+1, y+1) | §2, §4 e §5 |
| Camada (INV-03) | a regra das camadas, os nomes e os 64 pixels em `Mu/Ground`; as partes em `Kit/GridRpg/Terrain`; o desenho neutro no `Engine/Render` | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| a célula (143, 123), textura 3, de 128 × 128 | u de 71,5 a 72,0 e v de 61,5 a 62,0 | calculado; bate com a central |
| a célula (184, 121), textura 0, de 256 × 256 | u de 46,0 a 46,25 e v de 30,25 a 30,5 | calculado; bate com a central |
| a célula (166, 127), camadas 3 e 2, alfas 178, 153, 153 e 178 | no centro, a = 0,649: 35,1% da de baixo e 64,9% da de cima | calculado; bate com a central |
| a célula (150, 115), camadas 0 e 0, alfas 255, 255, 229 e 255 | a base continua sendo a camada 1, com a 2 por cima | calculado pela descrição |
| os quatro alfas em 255, com a camada 2 = 7 | só a textura 7 | calculado pela descrição |
| os quatro alfas em 255, sem camada 2 | pela letra da §3, a base seria "nenhuma"; nenhum dos 49 mapas tem uma célula assim, e o Nexum recusa o mapa, com o motivo | conferido no cache do dono (T20) |

### Comportamento: a luz do chão

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | a imagem de luz, as alturas e a opção; uma cor por canto | §6 |
| Ordem dos passos | a imagem vezes o fator; a soma das luzes dinâmicas, que ainda não existem; o corte em 0 a 1; o truncamento em 8 bits; só depois, a mistura dentro do triângulo | §6.2; a spec de luz, §3 |
| Tempos | a base é calculada na carga e ao trocar a opção; as luzes dinâmicas, a cada quadro, numa fatia seguinte | §6.4 |
| Limites e casos de erro | a imagem de outro tamanho é recusada; uma opção desconhecida usa o padrão; as células do fim do mapa dão a volta; ao lado de uma célula de altura especial, valem as alturas do arquivo, porque a central só fala da especial na consulta e no desenho (T18; Lorencia não tem nenhuma) | §6.1, §6.3 e §6.4; a spec das alturas |
| Números | o sol (0,5; −0,5; 0,5); a soma de 0,5; a linha 255 − y da imagem | §6.1 e §6.2 |
| Camada (INV-03) | a grade e a conta em `Kit/GridRpg/Light`; o sol, a soma, as opções e a linha da imagem em `Mu/Ground` | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o canto (184, 121): alturas 219; 223,5; 208,5 e 202,5; imagem (92, 97, 101) | MuMain: (92, 97, 101). 2021: fator 0,88994 e (81, 86, 89) | calculado; bate com a central |
| o canto (160, 130): 165; 165; 22,5 e 22,5; imagem (254, 249, 243) | 2021: fator 0,37793 e (95, 94, 91) | calculado; bate com a central |
| o canto (171, 122): 22,5; 165; 165 e 22,5; imagem (71, 94, 86) | 2021: fator 0,37793 e (26, 35, 32) | calculado; bate com a central |
| 0, 100, 100 e 0; 100, 100, 0 e 0; 100, 0, 0 e 100 | 2021: fatores 0,5, 0,5 e 1 | calculado; bate com a central |
| no Battle Castle, com o sol (0,5; −1; 1): 0, 0, 0 e 0; 0, 100, 100 e 0; 100, 100, 0 e 0 | 2021: fatores 1, 0,85355 e 0,5 | calculado pela descrição (T18) |
| todos os cantos de Lorencia | com fator menor que 1: nenhum na do MuMain e 15.310 na de 2021 | fornecido pela central |

### Comportamento: a água

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o tempo em ms e a coluna do canto; o deslocamento da textura | §7 |
| Ordem dos passos | decidir se a célula anda; somar a deriva em U e a onda em V | §7 |
| Tempos | o relógio de verdade, a cada quadro, sem passos de 40 ms; nas cenas de prova, um tempo fixo | §7 |
| Limites e casos de erro | o índice 5 só anda na base vinda da camada 1, ou na de cima sobre uma base que também é 5; um tempo negativo, infinito ou que não é um número é o começo, uma escolha do Nexum (T21) | §7 |
| Números | 20 s para uma imagem inteira; 10 × sen(t × 0,002 + 5x); × 0,002 em V; a volta do tempo em 720 s | §7 |
| Camada (INV-03) | quem anda e os números em `Mu/Ground`; no `Engine/Render`, só a deriva e a onda | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| t = 1.000 ms, colunas 0, 1 e 2 | deriva 0,05; ventos 9,093, 6,570 e −5,366 | calculado; bate com a central |
| t = 719.999 e 720.000 ms, colunas 0, 1 e 2 (T21) | ventos 9,122, −1,342 e −9,883, e depois 0, −9,589 e −5,440: a onda pula, porque 1.440 radianos são 229,18 voltas; a deriva não | calculado pela letra da descrição |
| a célula (163, 121), t = 5.000 ms | (41,00; 30,2689), (41,25; 30,2616), (41,25; 30,5116) e (41,00; 30,5189) | calculado; bate com a central |
| Lorencia: a base 5 vinda da camada 1; a de cima 5 sobre outra base | 7.651 células andam; 193 não | fornecido pela central |

### Comportamento: a câmera

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | a posição do herói, a distância e o tamanho da janela; a vista e a projeção | §10 |
| Ordem dos passos | mover pela posição, girar −45° em Z e −48,5° em X, projetar | §10 |
| Tempos | a posição segue o herói no mesmo quadro; o zoom anda um terço do que falta a cada 40 ms | §10 |
| Limites e casos de erro | as 8 distâncias, de 1.000 a 1.700; numa célula de altura especial, a base é 1.201 | §10; I.3.1 |
| Números | (0,7071 D; −0,7071 D; D − 150); 40° na horizontal em 4:3; os planos em 20 e 4.200 | §10 |
| Camada (INV-03) | a câmera aérea em `Kit/GridRpg/Camera`; todos os números em `Mu/Ground` | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o herói em (16.650; 12.750; 165), D = 1.300 | a câmera em (17.569,24; 11.830,76; 1.315), olhando para (−0,52959; 0,52959; −0,66262) | calculado; bate com a central |
| 1.280 × 768; os pontos (16.700; 12.700), (16.700; 12.800), (16.600; 12.800) e (16.600; 12.700), em Z = 165 | (640,0; 423,1), (697,3; 383,9), (640,0; 347,1) e (582,7; 383,9) | calculado; bate com a central |
| qualquer janela | 30,54° na vertical; na horizontal, 40° em 1.024 × 768, 48,93° em 1.280 × 768 e 51,77° em 1.920 × 1.080 | calculado pela descrição |
| de 1.300 para 1.400, tick a tick | 1.333,33; 1.355,56; 1.370,37; 1.380,25 | calculado pela descrição |

### Comportamento: a célula sob o mouse

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o pixel, a câmera e as alturas; a célula e o ponto, ou nada | §5 |
| Ordem dos passos | o raio até 3.000 de profundidade; os dois triângulos de cada célula, o A primeiro; vale o acerto mais perto | §5 |
| Tempos | a cada quadro, para a marca; no clique, para a escolha e a ordem | IV.7.5 |
| Limites e casos de erro | as células sem chão também contam; nada bloqueia o clique; o raio que não acha o chão não dá célula | §5 e §9 |
| Números | 3.000 de alcance, sem o × 1,4; 100 unidades por célula | §5; I.4 |
| Camada (INV-03) | a busca em `Kit/GridRpg/Grid`; o alcance e o lado da célula em `Mu/Ground` | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o herói na (166, 127), pixel (640, 384) | (166, 127), em (16.650,11; 12.749,89; 165) | calculado; bate com a central |
| o mesmo, pixel (100, 600) | (163, 121), em (16.357,41; 12.140,26; 22,5) | calculado; bate com a central |
| o mesmo, pixel (1.200, 300) | (169, 135), em (16.991,75; 13.585,89; 22,5) | calculado; bate com a central |
| o herói na (184, 121), em Z = 219, pixel (300, 200) | (177, 121), em (17.744,90; 12.126,25; 165) | calculado com a altura do canto; bate com a central |
| o mesmo, em Z = 213,375 | (177, 121), em (17.752,49; 12.122,07; 165) | calculado pela regra da altura |

### Comportamento: a altura de um ponto

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | X e Y no mundo; Z | "Altura num ponto qualquer" |
| Ordem dos passos | a célula e a fração; os casos especiais; a mistura, primeiro em Y e depois em X | a mesma |
| Tempos | não se aplica | — |
| Limites e casos de erro | negativo dá 0; fora da grade ou com altura especial dá a altura especial; na última coluna e na última linha, os cantos dão a volta no mapa; no desenho, a altura especial vale por canto | a mesma |
| Números | 100 por célula; 1.200 | a mesma; I.3.1 |
| Camada (INV-03) | a conta em `Kit/GridRpg/Grid`; os números e o atributo em `Mu/World` e `Mu/Ground` | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o meio da célula (184, 121), com 219; 223,5; 208,5 e 202,5 | 213,375. Pelos triângulos, 213,75 | calculado pela descrição |
| (−1; 50); (25.700; 50) | 0; 1.200 | calculado pela descrição |

### Comportamento: o que fica vazio

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o atributo da célula e a posição; desenhada ou não | §9 |
| Ordem dos passos | pintar o fundo; pular as células sem chão e as de fora | §9 |
| Tempos | não se aplica | — |
| Limites e casos de erro | a última coluna e a última linha não são desenhadas, por recomendação da central | §9 |
| Números | o fundo (10, 20, 14); o bit 0x08; 255 × 255 células; o corte em 4.200 | §9 |
| Camada (INV-03) | o fundo e o bit no módulo MU; no Kit, só "esta célula existe ou não" | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| Lorencia | 65.025 células desenhadas, e nenhuma sem chão | calculado pela descrição |
| uma célula com o atributo 0x08 | o fundo, (10, 20, 14) | calculado pela descrição |

Perguntas abertas para a central: nenhuma

### Para levar à central, sem segurar a fatia

O dono pode copiar os três textos abaixo para uma sessão aberta na pasta da central, junto com a pergunta sobre a posição de outro jogador, que está em ["Para levar à central"](../0009-andar/tasks.md#para-levar-à-central) na fatia 9. O agente certo parece ser o `render`.

> Na spec `docs/specs/formatos/chao-do-mapa-map.md`, §10, o quarto exemplo de clique (pixel (300, 200), herói na célula (184, 121)) só bate com o herói em Z = 219, que é a altura do canto (184, 121). Pela consulta de altura da spec do `.OZB`, a mistura dos quatro cantos no meio da célula dá 213,375, e o ponto clicado seria (17.752,49; 12.122,07), na mesma célula. Qual Z a câmera do MuMain usa com o herói parado no meio de uma célula inclinada? Se for a mistura, corrija o exemplo. Se for a do canto, corrija a regra "Z da altura do chão sob ele". Use `/investigar`, registre o achado e atualize a spec.

> Na mesma §10, a tabela do zoom diz que, com D = 1.000, o ponto olhado fica 39 unidades "além" do herói, do lado oposto à câmera, e, com D = 1.700, 52 "aquém", do lado dela. Pela posição da própria §10, (0,7071 D; −0,7071 D; D − 150), com o olhar 41,5° para baixo, o raio do meio da tela anda (D − 150) ÷ tan(41,5°) pelo chão. São 960,75 para D = 1.000, então ele cai 39 antes do herói, do lado da câmera; e 1.752 para D = 1.700, 52 depois dele. As distâncias batem, e só os lados estão trocados. Se a posição estiver certa, troque "além" e "aquém" na tabela. Se a tabela veio de uma medição na tela, a conta da posição é que precisa de revisão.

> Na mesma spec, §6.3, duas dúvidas sobre a luz das encostas pela regra do código de 2021. **A primeira:** a spec diz que, em Devias (`World3`), 25.169 cantos ficam com o fator menor que 1. Refazendo a conta com a descrição e as alturas de `World3`, dão 29.567; em Lorencia, a mesma conta dá exatamente os 15.310 e os 938 da spec. Qual é o número certo de Devias, e, se for o da spec, o que muda na conta? **A segunda:** a normal do canto usa a altura do arquivo ou a altura especial, quando um dos três cantos está numa célula com o bit 0x40? O Nexum usa a do arquivo. Em Lorencia tanto faz, porque ela não tem nenhuma dessas células; no Battle Castle (`World31`), que tem 835, a escolha muda poucos cantos. Use `/investigar`, registre o achado e atualize a spec. Vale também escrever ali o número do mapa do Battle Castle (30, pasta 31), que a spec cita só pelo nome.

## Riscos

- **O tamanho:** cerca de 29 tarefas. Se a fatia crescer, sai a água (tarefa 21), com o seu "sim".
- **A placa por software da CI desenhar pontos diferentes** na cena do chão, cheia de bordas entre pontos de textura. A cena usa texturas próprias grandes o bastante e um tempo escolhido. A folga é medida nos 3 sistemas antes de as imagens irem para você.
- **O chão espelhado:** a mão direita só foi conferida nos modelos. O "F" da cena de prova, os cinco pontos da câmera e a cor da célula da foto pegam isso.
- **O Direct3D 12 e o Metal** tratam um buffer lido no shader de vértices e uma pilha de texturas com regras próprias. A tarefa 19 desenha nos três desde o primeiro teste, e o PR em rascunho roda os 3 sistemas.
- **Uma emenda entre duas células:** as coordenadas usam a posição no mapa inteiro, que chega a 256 ÷ 4 = 64 imagens. A precisão é conferida no canto mais longe do mapa.
- **Os consertos demorarem mais que o previsto,** principalmente a P-0077, que é uma medição. Ela tem um fim escrito: sem causa a corrigir, a escolha volta ao dono, e a fatia segue.
- **A P-0076 mudar o ambiente do compilador** e refazer tudo. Isso acontece uma vez, e o tempo entra no commit.
- **A decodificação do JPEG** pode mudar a luz em até 2 níveis, como diz a central. Por isso, os testes de Lorencia de verdade contam cantos e comparam cores com folga, e os exatos usam imagens próprias.
- **A interrupção:**
  - **a importação parada no meio** da versão nova: a próxima rodada refaz o que faltou, como hoje, e reaproveita o que já saiu inteiro. O teste para a importação depois de alguns mapas;
  - **um arquivo do cache cortado:** a leitura o recusa com o motivo, e a aba do chão o mostra. O teste corta a grade do chão em cada parte;
  - **o programa fechado durante a carga de um mapa:** os workers terminam o que começaram, e nada fica na placa. O teste fecha com a carga no meio;
  - **a captura** só troca o arquivo quando a imagem está inteira, como hoje;
  - **um `dev.py` que caiu** não prende o seguinte (tarefa 2).
- **O servidor de verdade cedo:** não se aplica. A ordem de andar é a da fatia 9, sem mensagem nova. A tarefa 24 a dá pelo 3D no OpenMU local uma vez, antes das cenas de prova.

## Dados de fora (INV-12)

| Dado | Conferência do Nexum | Alvo de fuzzing |
|---|---|---|
| O arquivo do chão da instalação | o tamanho antes de decifrar, o número do mapa, a versão e os índices | `muimport_map`, que desde a T15 também converte, grava a grade do chão e a lê de novo; e o `muimport_att`, cujo leitor divide com ele dois textos (T14) |
| A grade do chão do cache | a marca, a versão, o reservado e os lados antes de pedir memória; o tamanho das três partes; os bytes que sobram. Ao montar o chão, o tamanho contra o dos atributos e o das alturas, e cada textura desenhada contra as 30 do jogo (T20) | `nexum_assets_tile_field` |
| O índice do cache, com o valor novo, e as duas grades de hoje, que dividem o cabeçalho com a do chão (T13) | as mesmas recusas de hoje, com os mesmos motivos; no índice, o 5 passa a ser aceito, e o primeiro valor desconhecido é o 6 | `nexum_assets_cache_index`, `nexum_assets_height_field`, `nexum_assets_cell_field`, `muimport_ozb` e `muimport_att` |
| Os quatro leitores que ganham o cabeçalho comum (P-0066) | as mesmas recusas de hoje, com os mesmos motivos | `nexum_assets_model`, `nexum_assets_cache_index`, `nexum_assets_height_field`, `nexum_assets_cell_field` |
| Os leitores do `muimport` que ganham o inteiro e o número do caminho (P-0066 e P-0064) | as mesmas recusas de hoje; no número do caminho, uma regra só | `muimport_ozb`, `muimport_att`, `muimport_tables`, `muimport_audio` e `muimport_ozt`, que lê os lados da imagem (T10); e o `muimport_model`, só pelo cabeçalho comum, porque ele grava o modelo do cache e o lê de novo (T10) |
| A gravação `.mucap`, lida pelo replay (a mensagem da P-0080) | a leitura de hoje, sem mudança | `muonline_recording` |
| Os pacotes do servidor, que a visão do mundo diz no log com o texto comum da célula (P-0080) | a leitura de hoje, sem mudança | `muonline_dialect_packets` (T11) |
| A imagem de luz e as texturas do chão, do cache | a leitura de hoje; na carga do mapa, os lados de cada uma, até 1.024 pontos, a potência de 2 e a luz do tamanho da grade, também no arquivo original (T22) | `nexum_assets_texture` |
| As alturas e os atributos do cache | a leitura de hoje; na carga do mapa, as três grades com o mesmo tamanho, até 256 × 256 (T22) | `nexum_assets_height_field`, `nexum_assets_cell_field` |
| A linha de comando, com o `--at` e o `--ground` | `ParseClientOptions`: uma célula de 0 a 255, e cada combinação errada com o motivo; ao abrir o mapa, uma célula fora dele vale a mais próxima (T23) | não se aplica |
| O arquivo da arrumação das janelas, com o painel do chão e a aba que a ferramenta põe na frente (T23) | a leitura de hoje, sem mudança; uma arrumação que não conhece o painel o recebe no centro | `nexum_authoring_layout` (T28), com os três painéis neutros dele, sem o do chão |
| O histórico da sessão do Claude Code, lido pelo hook (P-0075) | na dúvida, o hook faz o que faz hoje | não se aplica |

**A hora do CA-25** roda os dois alvos novos, os quatro do Assets, os do `muimport` que a tarefa 10 mudar, o `muonline_recording` e, desde a T11, o `muonline_dialect_packets`. O `nexum_assets_texture` só entra se o leitor dele mudar. Na T28 entrou o `nexum_authoring_layout`, que o CA-25 não pede: a leitura da arrumação das janelas não mudou, mas o alvo também desenha as ferramentas depois de ler, e esse desenho mudou na T23. Na fatia 8, ele rodou de novo pelo mesmo motivo.

## Testes

| Critério | Como é provado | Onde o efeito é observado |
|---|---|---|
| CA-01 | `scripts/checks/tests/test_dev.py` (o exemplo compilado nos dois consoles, o objeto sem dependências e as partes do `one`), com a sabotagem | o objeto refeito e a saída do `dev.py` |
| CA-02 | `scripts/checks/tests/test_dev.py` (a marca) e `tests/hooks/stop-check.tests.ps1`, novo (a sessão que editou, a que não editou, o comando de terminal e o histórico ilegível); a etiqueta fica no primeiro | o que o hook roda e a resposta do segundo `dev.py` |
| CA-03 | verificação manual no fechamento, com a saída de `tests/hooks/guard-central.tests.ps1` e `tests/hooks/guard-bash.tests.ps1` no report | a resposta das guardas |
| CA-04 | `scripts/checks/tests/test_docs_check.py`, com a sabotagem | as recusas da checagem |
| CA-05 | `scripts/checks/tests/test_architecture_check.py`, com a sabotagem | a recusa da checagem |
| CA-06 | `nexum_assets_tests` e `muimport_tests` (os bytes e os motivos de hoje, e o aviso novo), `muonline_tests` (a mensagem do replay e os textos comuns) e `nexum_gridrpg_tests` (a conta do passo, T11) | os arquivos escritos e os textos |
| CA-07 | verificação manual: os tempos por caso, antes e depois, copiados no report | a saída do programa de teste |
| CA-08 | `muonline_tests` (o motivo do clique e as marcas) e a cena da ferramenta do mapa, igual à de hoje, na tarefa 7 | o texto do painel e a imagem |
| CA-09 | `scripts/checks/tests/test_asset_modules.py`, novo (o que o `nexum_assets` liga) e `nexum_asset_loading_tests` | as ligações do build e o modelo carregado |
| CA-10 | `muimport_tests` (o vetor da central e cada recusa), com a sabotagem na cifra e nos offsets | as células lidas e o motivo |
| CA-11 | `nexum_assets_tests` (os bytes fixos e as recusas) e `nexum_assets_allocation_tests`, com a sabotagem | o arquivo gravado, o motivo e a memória contada |
| CA-12 | `muimport_tests` (a conversão, o índice e o relatório) e `muimport_real_data_tests`, numa rodada com a pasta do dono | o cache, o índice e o relatório |
| CA-13 | `nexum_gridrpg_tests` (a conta, com outros números), `other_game_tests` e `muonline_tests` (os exemplos da central) | os pixels e a posição |
| CA-14 | `nexum_gridrpg_tests`, `other_game_tests` e `muonline_tests` (os exemplos); a contagem de Lorencia em `muonline_real_cache_tests` | a cor de cada canto |
| CA-15 | `nexum_gridrpg_tests` (a altura e a comparação com a busca bruta), `other_game_tests` e `muonline_tests` (os cliques de exemplo); os 100 pontos em `muonline_real_cache_tests`, com a sabotagem na diagonal | a célula e o ponto |
| CA-16 | `nexum_render_tests` (a imagem da placa contra a calculada à parte, em cada backend) e `muonline_tests` (as escolhas de cada célula), com a sabotagem na diagonal, no corte da luz e na mistura | os pixels lidos da placa |
| CA-17 | `nexum_render_tests` e `muonline_tests` (as células que andam e os exemplos) | os pixels lidos da placa |
| CA-18 | `nexum_gridrpg_tests` (as partes vistas), `other_game_tests`, `nexum_render_tests` (a imagem de um chão em partes, com e sem as que não aparecem, e o que fica vazio) e `muonline_tests` (a corrente inteira: as escolhas do MU, o corte do Kit e a imagem da placa, porque os testes do Render não podem usar o Kit, T20) | as contagens do quadro e os pixels |
| CA-19 | `muonline_tests` (a carga, os 50 mapas, as recusas e o fechamento no meio), com a sabotagem | o estado da carga, as contagens da placa e o texto do painel |
| CA-20 | `muonline_tests` (as abas, a câmera com e sem sessão e a troca da luz) | a câmera e os pixels da cena |
| CA-21 | `muonline_tests` (o mouse de mentira sobre o chão, comparado com o mapa em 2D) | a célula marcada, os bytes enviados e o lugar das marcas |
| CA-22 | `muonline_frame_allocation_tests` e `nexum_render_allocation_tests`, nas duas rodadas do Windows, com a sabotagem | a memória contada |
| CA-23 | `visual_proof_0010_ground` e `visual_proof_0010_map_tool`; e, em `muonline_tests`, o que cada cena mostra, cada coisa no lugar que uma câmera calculada à parte dá (T26) | as imagens capturadas, comparadas com as aprovadas |
| CA-24 | `muonline_real_cache_tests` (a cor da célula), numa rodada com o cache do dono, `muonline_tests` (a linha do processador no fim da sessão, T27) e verificação manual minha dos tempos, com a saída no report | a imagem de Lorencia, a linha no log e os tempos |
| CA-25 | verificação manual: a rodada do fluxo `fuzz-hour`, com o link no report | os jobs da rodada |
| CA-26 | verificação manual no fechamento | os documentos |

A etiqueta `[0010-CA-xx]` vai só nos programas e nos arquivos da coluna "Como é provado" (P-0050).

## Diagramas

```mermaid
flowchart LR
    M["o arquivo do chão<br/>da instalação"] -->|muimport| T["grade do chão<br/>no cache"]
    H["alturas, atributos, luz<br/>e texturas, já no cache"] --> W
    T --> W["worker: Mu/Ground<br/>lê, confere e monta"]
    W --> K["Kit: partes do chão,<br/>luz por canto"]
    K -->|"até 2 ms por quadro"| G["placa de vídeo"]
    C["Kit: câmera"] --> D["desenho da aba Chão"]
    G --> D
    C --> R["Kit: raio do mouse"]
    R --> O["célula marcada, escolha<br/>e ordem de andar"]
```
