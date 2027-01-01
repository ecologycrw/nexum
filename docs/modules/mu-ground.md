# Módulo: MU, Ground

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O que o chão de um mapa, a luz dele e a câmera em cima têm do MU: os números do original, cada um com a fonte, o que cobre cada célula, como a água anda, as duas opções da luz das encostas, o ponto que a câmera segue e a carga de um mapa, do cache até a placa de vídeo. As contas são do kit ([Kit: Grid](kit-grid.md), [Kit: Terrain](kit-terrain.md), [Kit: Light](kit-light.md) e [Kit: Camera](kit-camera.md)), que não conhece o MU.

Quem usa tudo isso é a aba Chão da [ferramenta do mapa](mu-maptool.md#o-chão-em-3d), só no build de desenvolvimento. O `muimport` usa a regra das duas camadas, para contar as células em que elas se misturam ([muimport](muimport.md)). A tela do jogo ainda não mostra o chão ([TD-0014](../TECH_DEBT.md)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Ground` e existe nos dois builds; usa o `Nexum::GridRpg`, pelas contas, o `Nexum::Render`, pelo depósito do chão, e, na carga, o `Nexum::Assets`, pelo VFS e pelos formatos, o `Nexum::Jobs`, pelos workers, e o `Nexum::Time`, pelo tempo de cada quadro |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Ground/`: `GroundNumbers.hpp`, `GroundCells.hpp`, `GroundVertices.hpp`, `GroundWater.hpp`, `GroundLight.hpp`, `CameraTarget.hpp`, `GroundTextures.hpp`, `GroundLoading.hpp` e `GroundScene.hpp`. Das áreas do módulo (o `Games/MuOnline/areas.txt`), usa a [World](mu-world.md), pelos bits da altura especial e da célula sem chão, e a [Assets](mu-assets.md), pelos nomes do cache. A tarefa do worker é a `CacheReading` (`Games/MuOnline/Private/CacheReading.hpp`), a mesma da ferramenta do mapa.

## Conceitos

- **`kHeightRules`:** as alturas de um mapa. Uma célula tem 100 unidades de lado. Um ponto antes do mapa tem altura 0, e um depois dele, 1.200, que é também a das células com o bit da altura especial. Os cantos que faltam na última coluna e na última linha são os do outro lado do mapa.
- **`SurfaceOf`, a regra das duas camadas:** o mapa dá duas texturas a cada célula, a de baixo e a de cima, e um número por canto, que diz quanto a de cima cobre ali.
  - Se a de cima cobre tudo nos quatro cantos, ela é a base, e a de baixo não aparece. Senão, a base é a de baixo, e a de cima entra por cima quando existe e cobre alguma coisa em algum canto, mesmo sendo a mesma textura.
  - **A água** é a textura 5 (`kWaterTexture`). Ela anda na base, quando vem da camada de baixo, e em cima, quando a base também é água. A célula só diz que ela anda; quanto, é o `WaterMovementAt`.
  - A última coluna e a última linha não têm resposta: faltam os cantos delas.
- **`HasGround`:** uma célula com o bit 0x08 não tem chão, e ali aparece o fundo.
- **`SurfacesOf`:** o que cobre cada célula do mapa, para o kit fazer as partes. Recusa, com o motivo, uma camada ou uma grade de atributos de outro tamanho e uma célula desenhada com uma textura fora das 30 do jogo (`kGroundTextureCount`). O original não confere isso e pega outra textura qualquer. O que não aparece não é olhado.
- **`TextureStepOf`:** quanto da imagem uma célula cobre: sempre 64 × 64 pontos (`kTexelsPerCell`), contados na imagem original, e não na que o cache aumentou.
- **`VerticesOf`:** os cantos do kit como a placa os recebe. O kit não conhece a engine que desenha, nem ela conhece o kit: quem junta os dois é o jogo.
- **`WaterMovementAt`:** onde a água está num momento, nos quatro números que o desenho recebe ([Render](render.md#conceitos), `GroundMovement`). O tempo é o que passou desde que o programa abriu, pelo relógio de parede e não pelos ticks: a água anda a cada quadro. Uma cena que tem de sair sempre igual dá um tempo fixo.
  - **A deriva:** uma imagem inteira da textura a cada 20 segundos, que são 4 células. O desenho parece ir para −X.
  - **O vento** (`kWindStrength` e os outros `kWind`): uma onda que depende da coluna e do tempo, com uma volta a cada 3,14 segundos. A água leva 0,002 dele, até 0,02 da imagem para cada lado. No original, a grama usa o mesmo vento.
  - **O pulo aos 12 minutos:** o tempo do vento recomeça a cada 720 segundos, e ali a onda não está no fim de uma volta (são 229,18 voltas). Pela letra da central, ela dá um pulo, e o Nexum faz igual. A deriva não pula: 720 segundos são 36 imagens inteiras.
  - **Depois de muito tempo aberto,** ela anda tão lisa quanto no começo: a conta do tempo é em `double`, e a placa só recebe o pedaço da última volta e da última imagem.
- **`kBackground`:** o fundo, um verde quase preto, que aparece fora do mapa, na última coluna e na última linha e nas células sem chão.
- **As duas opções da luz das encostas** (`SlopeLight`), que o dono pediu ([ADR 0057](../adr/0057-render-forward-e-luz-das-encostas.md)):
  - **a do MuMain,** o padrão: a luz é só a da imagem do mapa, e nenhuma encosta escurece;
  - **a do código de 2021:** as encostas viradas para longe do sol ficam mais escuras (`kSlopeRule`). O chão plano guarda a luz inteira.
- **`SlopeRuleOf`:** a regra das encostas de um mapa, pela opção e pelo número da pasta, ou nenhuma. Ela depende só do mapa de agora, e nunca dos anteriores. Trocar a opção é dar outra regra à grade de luz, sem carregar o mapa de novo.
- **O Battle Castle tem outro sol** na opção de 2021 (`kBattleCastleSlopeRule`). Ele é o mapa 30, da pasta 31 (`kBattleCastleFolder`).
- **Os nomes das opções** nas configurações do jogador, que chegam no M7, são `mumain` e `source_2021` (`NameOf` e `SlopeLightNamed`). Um nome desconhecido vale a opção padrão, e quem lê as configurações o percebe porque o `NameOf` devolve outro nome.
- **`CornerLightsOf`:** a luz de cada canto, tirada da imagem de luz do mapa, que tem um pixel por canto e a linha y = 0 embaixo. Uma imagem de outro tamanho é recusada, com os dois tamanhos no motivo.
- **`kCameraRules`:** a câmera do jogo. O olho fica na direção de +X e −Y do personagem, à distância do zoom pelo chão e 150 unidades menos que ela para cima. Ele olha 41,5° para baixo do horizonte. O ângulo é de 40° na horizontal numa imagem de 4:3, o que dá 30,54° na vertical em toda janela. O chão é desenhado de 20 a 4.200 unidades à frente.
- **`kZoomRules`:** as 8 distâncias, de 1.000 a 1.700, a de 1.300 no começo, e um terço do que falta a cada tick. No original, o zoom vem travado: deixar ou não o jogador mudá-lo é de cada tela.
- **`kMouseReach`:** até onde o mouse acha o chão, 3.000 unidades para a frente da câmera. O desenho vai mais longe, e por isso há chão na tela que o clique não alcança, como no original.
- **`CameraTargetAt`:** o ponto que a câmera segue quando alguém está num lugar do mapa: os pés dele. Numa célula de altura especial, a altura é a própria do original, 1.201.
- **`GroundTextureCacheName` e `GroundLightCacheName`:** onde estão no cache a imagem de cada uma das 30 texturas de um mapa e a da luz dele. Os nomes são os mesmos em todos os mapas, e cada pasta tem as suas imagens. O chão usa sempre a `.jpg`: a `.tga` de mesmo nome é a da grama.
- **`SpecialGroundOf`:** o que o chão de um mapa tem de especial, ou nada. São 17 pastas cujo chão pede uma peça que ainda não existe ([TD-0090](../TECH_DEBT.md)): a água de 32 imagens que se revezam (8 e 68), o mapa que o jogo nunca desenha (11), a superfície de água própria (25), as texturas com partes recortadas (40, 47, 52, 70 a 75, 81 e 82) e a lava que anda (64 e 67).

### A carga de um mapa

O `GroundLoading` leva o chão de um mapa do cache até a placa, em duas fases, sem nenhum quadro esperar pelo disco:

1. **No worker,** a leitura e tudo o que dá trabalho: as três grades (chão, atributos e alturas), a luz, as texturas que as células usam, as partes do kit, os vértices e a cor de cada canto. A tarefa entrega tudo pronto para a placa.
2. **Na thread principal,** o `Step`, uma vez por quadro, depois do `Poll` dos workers. Ele faz uma viagem até a placa por vez: a pilha das texturas, a luz e as partes, de 4 em 4. Faz pelo menos uma, e mais enquanto o tempo da chamada fica abaixo de 2 ms (`kGroundSendingBudget`). O resto fica para o quadro seguinte.

- **O mapa pedido** (`Open` e `AskedGround`): nenhum, lendo, enviando, pronto ou recusado. O pedido leva o número da pasta e o da grade de atributos, como na abertura do [mapa em 2D](mu-maptool.md), porque algumas grades de um mesmo mapa têm outras células sem chão. Pedir de novo o mapa que está pronto ou a caminho não lê nada; pedir um recusado lê outra vez.
- **Um mapa é uma peça só.** Pedir outro solta na hora as partes, as texturas e a luz do anterior, também no meio do envio. **Enquanto o novo não está inteiro na placa, não há chão para desenhar,** e aparece só o fundo: assim, o mapa de antes nunca aparece com o nome do novo, e o depósito só precisa do lugar de um mapa (`kGroundRoom`).
- **O mapa pedido por último é o que vale.** O resultado de um pedido antigo não tem onde chegar, por mais tarde que o worker termine. Um pedido que ainda estava na fila nem é lido.
- **As texturas são numeradas de novo,** só as que as células desenhadas usam, porque cada número gasta uma camada da pilha na placa. Lorencia usa 9 das 30.
- **Uma textura que falta não derruba o mapa:** ela é branca, como no original, e o log diz quais são.
- **O que recusa um mapa,** sempre com o motivo pronto para um painel e nada deixado na placa. Quando o problema é um arquivo, o motivo diz o nome dele:
  - nenhum cache aberto, ou os workers que não aceitam a leitura, na hora;
  - um chão especial, na hora e sem ler nada;
  - uma grade, a luz ou uma textura que não dá para ler, cortada ou inválida; a grade ou a luz que falta;
  - grades de tamanhos diferentes, um mapa com mais de 256 × 256 células e uma célula com uma textura fora das 30;
  - uma imagem de luz de outro tamanho, também quando ela só tem o tamanho certo porque o importador a aumentou;
  - uma textura com um lado que não é potência de 2 ou que passa de 1.024 pontos (`kLargestGroundTextureSide`, uma escolha do Nexum: a maior do jogo tem 512);
  - a placa que recusa uma peça.
- **O que fica no computador** (`LoadedGround`): as alturas, para a câmera, o mouse e as marcas; a luz de cada canto, para trocar a opção das encostas; e, de cada parte, a caixa e o handle.
- **A luz das encostas** (`UseSlopes` e `Slopes`): a escolha é da carga, começa na padrão e vale para o mapa que está pronto, para o que está a caminho e para os próximos. Num mapa pronto, só a luz muda na placa, na hora, sem ler nada de novo; no que ainda está no worker, ela é acertada quando ele chega. Se a placa recusar a luz nova, o mapa é recusado, com o motivo: assim, a luz que aparece é sempre a da escolha.
- **A última viagem de um quadro pode passar dos 2 ms,** e a pilha das texturas, que é uma viagem só, passa sozinha: veja [os tempos](#os-tempos-da-carga).
- **Fechar no meio** também solta tudo. O sistema de workers para antes de o VFS ser destruído, porque um worker ainda pode estar lendo dele.

### O chão numa cena

O `ShowGround` põe na `SceneList` do quadro o que uma câmera vê de um chão carregado: a câmera, as texturas, a luz, a água e só as partes que podem aparecer. A escolha das partes usa a matriz em `double`, como ela chega, e a placa recebe a mesma, arredondada uma vez. Quando o chão aparece só numa parte da janela, a matriz já vem encolhida para ela (`SqueezeInto`, em `Mu/PartOfTarget.hpp`, a mesma do visualizador), e o que cai fora continua desenhado em volta, embaixo dos painéis.

## Como usar

A carga de um mapa, a cada quadro:

```cpp
auto grounds = GroundStore::Create(device, kGroundRoom);
GroundLoading loading(workers, &cache, *grounds, log);
loading.Open({.folder = 1, .grid = 1});

// A cada quadro, no passo das cargas:
workers.Poll();
loading.Step();
scene.Reset(kBackground);
if (const auto& ground = loading.Asked().ground) {
    const AerialCamera camera(kCameraRules, CameraTargetAt(ground->heights, place), zoom.DistanceAt(alpha));
    ShowGround(*ground, camera.Projection(image) * camera.View(), WaterMovementAt(clock.Elapsed()), scene);
}
// Quando a pessoa escolhe a outra luz:
loading.UseSlopes(SlopeLight::Source2021);
```

As peças, uma a uma:

```cpp
CameraZoom zoom(kZoomRules);
const AerialCamera camera(kCameraRules, CameraTargetAt(heights, place), zoom.DistanceAt(alpha));
const auto farthest = camera.PointSeenAt(mouse, image, kMouseReach);

// As partes do chão, e as que essa câmera vê (Kit: Terrain):
auto surfaces = SurfacesOf({.size = size, .lower = tiles.lower, .upper = tiles.upper, .blend = tiles.blend}, attributes);
if (!surfaces) {
    return tl::unexpected(surfaces.error());
}
auto parts = MakeGroundParts(heights, {.surfaces = *surfaces, .topAlphas = tiles.blend, .textureSteps = steps});

// A cada quadro, quanto a água andou, com o relógio do programa (Time: MonotonicClock):
list.SetGround({.textures = textures, .light = lightOnGpu, .movement = WaterMovementAt(clock.Elapsed())});

auto lights = CornerLightsOf(terrainLight, heights.Size());
if (!lights) {
    return tl::unexpected(lights.error());
}
auto light = LightGrid::FromColors(heights, *std::move(lights), SlopeRuleOf(kDefaultSlopeLight, folder));
// Mais tarde, quando a opção muda:
light->UseSlopes(heights, SlopeRuleOf(SlopeLight::Source2021, folder));
```

## Fontes da central

Todas na base `c405ae907`:

- **as alturas:** `docs/specs/formatos/heightmap-ozb.md`, "Altura num ponto qualquer"; e a [spec de referência](../referencia/especificacao-engine-propria-caminho-b.md), I.3.1, com o valor da altura especial;
- **o que cobre cada célula:** `docs/specs/formatos/chao-do-mapa-map.md`, §2 (os números das texturas), §3 (as duas camadas), §4 (os 64 pontos por célula), §7 (quais andam e o movimento da água) e §9 (sem chão, a borda e o fundo). Pela letra da §3, uma célula coberta por inteiro sem textura em cima não teria nenhuma. Nenhum dos 49 mapas tem uma célula assim, e o Nexum a recusa;
- **os nomes das texturas, os mapas com um chão especial e a textura que falta:** `docs/specs/formatos/chao-do-mapa-map.md`, §2 e §3, que dão os mapas pelo número no cliente. A pasta de cada um vem da [MU: World](mu-world.md);
- **a luz do chão e as duas opções das encostas:** `docs/specs/formatos/chao-do-mapa-map.md`, §6 e §11.3; e `docs/specs/render/luz-e-materiais-dos-modelos.md`, §3;
- **o número do Battle Castle:** a central não o diz numa frase só. A spec do chão, §6, chama esse mapa pelo nome e também de cerco. A spec dos atributos (`docs/specs/formatos/atributos-de-terreno-att.md`, "Visão geral" e §5.1) põe a grade do cerco e as muralhas do castelo dele na pasta 31, que é a do mapa 30 ([MU: World](mu-world.md)). E os dados iniciais do OpenMU, base `b53c704c6`, têm o cerco no mapa 30;
- **a câmera, o zoom e o alcance do mouse:** `docs/specs/formatos/chao-do-mapa-map.md`, §5 e §10; e a spec de referência, I.4 e IV.8.

Três perguntas para a central estão [no plano da fatia 10](../../specs/0010-chao-em-3d/plan.md#para-levar-à-central-sem-segurar-a-fatia): duas sobre os exemplos da §10, e uma sobre a luz das encostas noutros mapas. Nenhuma muda um número daqui.

A central diz também que certas montarias sobem a câmera em 30 unidades e que os tremores mudam o ângulo dela. Os dois chegam com as montarias e com os efeitos.

## Invariantes relevantes

- **INV-03:** é aqui que ficam os números do MU, para o kit não saber de nenhum.
- **INV-05:** a conta do zoom vale para o tick de 40 ms, e a compilação confere que ele é esse. A água usa o relógio de parede, a cada quadro, e recebe o tempo pronto.
- **INV-06:** nada é lido, conferido nem montado na thread principal: ela só envia o que o worker deixou pronto, dentro do tempo do quadro.
- **INV-11:** o que está na placa pertence ao mapa pedido e sai junto com ele.
- **INV-12:** na carga, cada arquivo do mapa é conferido inteiro antes do uso, com um limite de bytes, e as três grades e a luz têm de ter o mesmo tamanho. As camadas e os atributos são conferidos contra o tamanho do mapa, e as texturas, contra a lista do jogo. A imagem de luz é conferida contra o tamanho do mapa antes de virar a luz dos cantos, e uma opção desconhecida vale a padrão. Um tempo negativo, infinito ou que não é um número deixa a água onde ela está no começo.
- **INV-13:** o `CameraTargetAt`, o `SlopeRuleOf`, o `WaterMovementAt` e o `ShowGround` não pedem memória. A medição é a do quadro inteiro da ferramenta do mapa ([MU: MapTool](mu-maptool.md#testes)).

## Testes

No `muonline_tests`, com um mapa feito no próprio teste (`GroundOfTests.hpp`), que o `GroundOnGpu.hpp` leva até a imagem da placa:

- **`GroundCameraTest.cpp`:** a posição da câmera, os cinco pontos da central nos pixels que ela dá, o ângulo vertical em três janelas, os dois planos, o zoom, o ponto que a câmera segue, os quatro cliques de exemplo e o alcance do mouse. A folga de cada um é meia unidade da última casa que a central escreve;
- **`GroundHeightsTest.cpp`:** as alturas de exemplo, dentro e fora do mapa;
- **`GroundCellsTest.cpp`:** as células de exemplo da central, com as duas texturas, a mistura no meio e os lugares nas imagens; cada canto sozinho; o mapa sintético dela inteiro, contra a regra escrita de novo no teste; os quatro casos da água; as células sem chão; e cada recusa, com o motivo;
- **`GroundDrawingTest.cpp`:** a corrente inteira, das células à imagem da placa. Num mapa com morros, uma torre mais alta que a câmera e células de altura especial, a imagem só com as partes que a câmera vê é igual à de todas elas, em seis lugares, na distância mais perto e na mais longe. E o fundo aparece fora do mapa, na borda e nos buracos, ponto por ponto, e em mais nenhum lugar;
- **`GroundWaterTest.cpp`:** a tabela da central, os quatro cantos da célula (163, 121), os dois lados da volta de 20 e da de 720 segundos, os quadros depois de 83 dias e os tempos sem sentido. Na imagem da placa, dois momentos diferentes: só mudam as células em que a central diz que a água anda, e as outras saem iguais, byte a byte. E, com uma textura em que cada ponto tem a cor dele, cada pixel mostra o ponto que a conta da central dá, em dois lugares do mapa e seis momentos;
- **`GroundLightTest.cpp`:** os quatro cantos de exemplo da central, com a cor exata nas duas opções, e as encostas da tabela dela; o fim do mapa, que dá a volta; o Battle Castle, com contas à mão; os nomes e o padrão; a troca da opção, de ida e volta; e a linha e o tamanho da imagem;
- **`GroundTexturesTest.cpp`:** as 30 texturas e os mapas especiais, contra as tabelas da central escritas de novo no teste, pelos números dos mapas no cliente;
- **`GroundLoadingTest.cpp`,** com um cache que o teste escreve (`GroundTestCache.hpp`) e um relógio que só o teste move:
  - a leitura fora da thread principal, com os quadros seguindo, e o mapa que só aparece inteiro;
  - quantas viagens cada quadro faz dentro dos 2 ms, e a que passa deles sozinha;
  - a imagem de um mapa de 256 × 256 carregado, igual, byte a byte, à do mesmo mapa enviado à mão, com a água, uma textura que falta e uma que o importador aumentou;
  - 50 mapas seguidos, com um e com dois workers, num depósito sem lugar para nada do mapa anterior;
  - outro mapa pedido em cada momento da carga, e a carga fechada em cada um;
  - cada recusa, com o motivo exato, nada deixado na placa e outro mapa abrindo depois; e o mapa em 2D de um recusado, que continua abrindo;
  - a luz das encostas trocada em cada momento da carga e com o mapa pronto, na cor lida da placa, sem ler nada de novo, e a escolha no mapa seguinte (`[0010-CA-20]`).

No `muonline_real_cache_tests`, com a Lorencia de verdade, só no computador do dev ([guia do dev](../setup/DEV.md#o-teste-do-cache-real)), o `RealGroundTest.cpp` confere o que a carga deixou pronto:

- **os cantos que as encostas escurecem:** nenhum na opção do MuMain, e 15.310 com o fator menor que 1 na de 2021, os dois números da central. Na tela, 14.736 ficam mais escuros: os outros 574 já são pretos na imagem de luz, e nenhum fator muda isso;
- **a célula sob o mouse em 100 pontos da tela,** metade pelo mapa todo e metade nas células mais tortas, como os cantos do barranco do rio. A célula e o ponto são os que a busca do original acha, escrita de novo no teste, com a câmera do plano e as alturas lidas do arquivo. Em pelo menos 10 dos pontos, a diagonal errada daria outra célula;
- **a cor da célula (163, 129), ao lado da ponte:** a média dos pontos dela é (123,1; 107,7; 76,8), e a da foto do MuMain, (123, 108, 78). Com a opção de 2021, ela seria (84,8; 74,2; 52,6).

### Os tempos da carga

Medidos em 2026-12-31, na T22 da fatia 10, no computador do dev (Vulkan), com o cache de verdade e o programa sozinho, a 60 quadros por segundo. As metas estão no [guia visual](../VISUAL.md#fluidez): até 2 s para a carga e até 33 ms para o quadro mais longo dela.

| | Build de desenvolvimento | Build de jogador |
|---|---|---|
| Lorencia, do pedido até ficar inteira na placa | 1.001 ms | 435 ms |
| dentro disso, a leitura e a montagem no worker | 434 ms | 34 ms |
| a pilha das texturas de Lorencia, mediana e maior de 5 envios | 4,5 e 11,9 ms | 3,7 e 9,1 ms |
| uma viagem de 4 partes, mediana e maior de 320 | 1,5 e 5,6 ms | 0,7 e 4,9 ms |
| o maior envio num quadro, nos 31 mapas que abrem | 16,5 ms | 10,1 ms |

**O que custa é a viagem até a placa,** e não os dados. Por isso as partes vão de 4 em 4 (`UploadMeshes`, do [Render](render.md#conceitos)): uma por viagem, Lorencia levava 2,5 s no build de desenvolvimento.

### Os tempos dos quadros

Medidos em 2027-01-01, na T27 da fatia 10, no computador do dev (GeForce GTX 1060, Ryzen 5 1600, Vulkan, tela de 60 Hz), com o cache de verdade e o programa sozinho, em 1.920 × 1.080. Cada coluna tem três rodadas, e os números vão da menor para a maior. "Só o chão" é a câmera do jogo andando da entrada até a ponte, sem nenhum painel. O pior 1% é o tempo que 99% dos quadros não passam.

| | A ferramenta inteira, build de desenvolvimento | Só o chão, build de desenvolvimento | Só o chão, build de jogador | Meta do [guia visual](../VISUAL.md#fluidez) |
|---|---|---|---|---|
| a carga de Lorencia, do pedido até ficar inteira na placa | 967 a 1.017 ms | 950 a 1.000 ms | 201 a 252 ms | até 2 s |
| o maior quadro durante ela | 19,8 ms | 20,7 ms | 18,6 ms | até 33 ms |
| o processador por quadro, média | 1,8 ms | 0,4 ms | 0,3 ms | falta ([TD-0024](../TECH_DEBT.md)) |
| o processador por quadro, pior 1% | 2,2 a 2,8 ms | 0,6 a 0,7 ms | 0,4 a 0,6 ms | falta |
| o processador durante a carga, maior média e maior quadro | 3,6 e 10,0 ms | 2,0 e 9,8 ms | 2,9 e 5,9 ms | falta |
| o quadro inteiro na janela, média e pior 1% | 16,7 e até 18,5 ms | 16,7 e até 18,1 ms | 16,7 e até 18,8 ms | o da tela, 16,7 ms |
| o quadro sem janela, esperando a placa, média | 1,6 a 2,1 ms | 0,3 a 0,5 ms | 0,2 a 0,4 ms | até 6 ms, numa placa integrada |
| o mesmo, pior 1% | 2,2 a 2,8 ms | 0,5 a 1,2 ms | 0,4 a 1,9 ms | |

- **O que eles provam:** a tendência, e não o piso de hardware ([TD-0018](../TECH_DEBT.md)). A GTX 1060 é bem mais forte que a placa integrada da meta, e o mapa ainda só tem o chão.
- **O quadro sem janela** é um teto do tempo da placa: ele inclui o processador e a própria espera ([TD-0092](../TECH_DEBT.md)).
- **O build de desenvolvimento** é compilado sem otimização, e por isso o processador trabalha mais nele.
- **Na ferramenta, Lorencia aparece cerca de 3 s depois da janela,** e não 1: antes de pedir o mapa, ela espera a lista dos mapas do cache, que leva quase 2 s no build de desenvolvimento.
- **O tranco de 1.024 ms** que uma viagem até a placa levou uma vez na T22, com outros programas ao lado, não apareceu em nenhuma destas 21 cargas. A causa dele continua sem ser achada.
- **A carga no build de jogador** levou menos que os 435 ms da T22, medidos sem nenhuma janela desenhando. O motivo não foi procurado.

## Itens provisórios

- [TD-0092](../TECH_DEBT.md): o tempo da placa é medido com uma espera por quadro.
- [TD-0089](../TECH_DEBT.md): a grama não é desenhada, e o campo aparece só com a textura do chão.
- [TD-0090](../TECH_DEBT.md): os mapas com um chão especial não são desenhados em 3D.
- [TD-0088](../TECH_DEBT.md): a luz nova da troca das encostas vai à placa num envio próprio, fora do quadro.
- [TD-0091](../TECH_DEBT.md): a luz das encostas só se troca na ferramenta do mapa, e a escolha não fica salva.
- [TD-0014](../TECH_DEBT.md) e [TD-0033](../TECH_DEBT.md): a tela do jogo ainda não mostra o chão, e a entrada no mundo não espera a carga dele.
