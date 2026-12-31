# Módulo: MU, Ground

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O que o chão de um mapa, a luz dele e a câmera em cima têm do MU: os números do original, cada um com a fonte, o que cobre cada célula, as duas opções da luz das encostas e o ponto que a câmera segue. As contas são do kit ([Kit: Grid](kit-grid.md), [Kit: Terrain](kit-terrain.md), [Kit: Light](kit-light.md) e [Kit: Camera](kit-camera.md)), que não conhece o MU.

A área cresce durante a [fatia 10](../../specs/0010-chao-em-3d/plan.md#o-chão-no-módulo-mu): faltam o movimento da água e a carga de um mapa. Hoje, o `muimport` usa a regra das duas camadas, para contar as células em que elas se misturam ([muimport](muimport.md)). O resto, só os testes usam.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Ground` e existe nos dois builds |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Ground/`: `GroundNumbers.hpp`, `GroundCells.hpp`, `GroundVertices.hpp`, `GroundLight.hpp` e `CameraTarget.hpp`. Das áreas do módulo, usa só a [World](mu-world.md) (o `Games/MuOnline/areas.txt`), pelos bits da altura especial e da célula sem chão.

## Conceitos

- **`kHeightRules`:** as alturas de um mapa. Uma célula tem 100 unidades de lado. Um ponto antes do mapa tem altura 0, e um depois dele, 1.200, que é também a das células com o bit da altura especial. Os cantos que faltam na última coluna e na última linha são os do outro lado do mapa.
- **`SurfaceOf`, a regra das duas camadas:** o mapa dá duas texturas a cada célula, a de baixo e a de cima, e um número por canto, que diz quanto a de cima cobre ali.
  - Se a de cima cobre tudo nos quatro cantos, ela é a base, e a de baixo não aparece. Senão, a base é a de baixo, e a de cima entra por cima quando existe e cobre alguma coisa em algum canto, mesmo sendo a mesma textura.
  - **A água** é a textura 5 (`kWaterTexture`). Ela anda na base, quando vem da camada de baixo, e em cima, quando a base também é água. Aqui a célula só diz que ela anda: o movimento é da T21 da [fatia 10](../../specs/0010-chao-em-3d/tasks.md).
  - A última coluna e a última linha não têm resposta: faltam os cantos delas.
- **`HasGround`:** uma célula com o bit 0x08 não tem chão, e ali aparece o fundo.
- **`SurfacesOf`:** o que cobre cada célula do mapa, para o kit fazer as partes. Recusa, com o motivo, uma camada ou uma grade de atributos de outro tamanho e uma célula desenhada com uma textura fora das 30 do jogo (`kGroundTextureCount`). O original não confere isso e pega outra textura qualquer. O que não aparece não é olhado.
- **`TextureStepOf`:** quanto da imagem uma célula cobre: sempre 64 × 64 pontos (`kTexelsPerCell`), contados na imagem original, e não na que o cache aumentou.
- **`VerticesOf`:** os cantos do kit como a placa os recebe. O kit não conhece a engine que desenha, nem ela conhece o kit: quem junta os dois é o jogo.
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

## Como usar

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
- **o que cobre cada célula:** `docs/specs/formatos/chao-do-mapa-map.md`, §2 (os números das texturas), §3 (as duas camadas), §4 (os 64 pontos por célula), §7 (quais andam) e §9 (sem chão, a borda e o fundo). Pela letra da §3, uma célula coberta por inteiro sem textura em cima não teria nenhuma. Nenhum dos 49 mapas tem uma célula assim, e o Nexum a recusa;
- **a luz do chão e as duas opções das encostas:** `docs/specs/formatos/chao-do-mapa-map.md`, §6 e §11.3; e `docs/specs/render/luz-e-materiais-dos-modelos.md`, §3;
- **o número do Battle Castle:** a central não o diz numa frase só. A spec do chão, §6, chama esse mapa pelo nome e também de cerco. A spec dos atributos (`docs/specs/formatos/atributos-de-terreno-att.md`, "Visão geral" e §5.1) põe a grade do cerco e as muralhas do castelo dele na pasta 31, que é a do mapa 30 ([MU: World](mu-world.md)). E os dados iniciais do OpenMU, base `b53c704c6`, têm o cerco no mapa 30;
- **a câmera, o zoom e o alcance do mouse:** `docs/specs/formatos/chao-do-mapa-map.md`, §5 e §10; e a spec de referência, I.4 e IV.8.

Três perguntas para a central estão [no plano da fatia 10](../../specs/0010-chao-em-3d/plan.md#para-levar-à-central-sem-segurar-a-fatia): duas sobre os exemplos da §10, e uma sobre a luz das encostas noutros mapas. Nenhuma muda um número daqui.

A central diz também que certas montarias sobem a câmera em 30 unidades e que os tremores mudam o ângulo dela. Os dois chegam com as montarias e com os efeitos.

## Invariantes relevantes

- **INV-03:** é aqui que ficam os números do MU, para o kit não saber de nenhum.
- **INV-05:** a conta do zoom vale para o tick de 40 ms, e a compilação confere que ele é esse.
- **INV-12:** as camadas e os atributos são conferidos contra o tamanho do mapa, e as texturas, contra a lista do jogo. A imagem de luz é conferida contra o tamanho do mapa antes de virar a luz dos cantos, e uma opção desconhecida vale a padrão.
- **INV-13:** o `CameraTargetAt` e o `SlopeRuleOf` não pedem memória.

## Testes

No `muonline_tests`, com um mapa feito no próprio teste (`GroundOfTests.hpp`):

- **`GroundCameraTest.cpp`:** a posição da câmera, os cinco pontos da central nos pixels que ela dá, o ângulo vertical em três janelas, os dois planos, o zoom, o ponto que a câmera segue, os quatro cliques de exemplo e o alcance do mouse. A folga de cada um é meia unidade da última casa que a central escreve;
- **`GroundHeightsTest.cpp`:** as alturas de exemplo, dentro e fora do mapa;
- **`GroundCellsTest.cpp`:** as células de exemplo da central, com as duas texturas, a mistura no meio e os lugares nas imagens; cada canto sozinho; o mapa sintético dela inteiro, contra a regra escrita de novo no teste; os quatro casos da água; as células sem chão; e cada recusa, com o motivo;
- **`GroundDrawingTest.cpp`:** a corrente inteira, das células à imagem da placa. Num mapa com morros, uma torre mais alta que a câmera e células de altura especial, a imagem só com as partes que a câmera vê é igual à de todas elas, em seis lugares, na distância mais perto e na mais longe. E o fundo aparece fora do mapa, na borda e nos buracos, ponto por ponto, e em mais nenhum lugar;
- **`GroundLightTest.cpp`:** os quatro cantos de exemplo da central, com a cor exata nas duas opções, e as encostas da tabela dela; o fim do mapa, que dá a volta; o Battle Castle, com contas à mão; os nomes e o padrão; a troca da opção, de ida e volta; e a linha e o tamanho da imagem.

## Itens provisórios

- [TD-0089](../TECH_DEBT.md): a grama não é desenhada, e o campo aparece só com a textura do chão.
