# Módulo: MU, Ground

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O que o chão de um mapa e a câmera em cima dele têm do MU: os números do original, cada um com a fonte, e o ponto que a câmera segue. As contas são do kit ([Kit: Grid](kit-grid.md) e [Kit: Camera](kit-camera.md)), que não conhece o MU.

A área cresce durante a [fatia 10](../../specs/0010-chao-em-3d/plan.md#o-chão-no-módulo-mu): faltam a luz, as escolhas de cada célula, a água e a carga de um mapa. Hoje, só os testes a usam.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Ground` e existe nos dois builds |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Ground/`: `GroundNumbers.hpp` e `CameraTarget.hpp`. Das áreas do módulo, usa só a [World](mu-world.md) (o `Games/MuOnline/areas.txt`), pelo bit da altura especial.

## Conceitos

- **`kHeightRules`:** as alturas de um mapa. Uma célula tem 100 unidades de lado. Um ponto antes do mapa tem altura 0, e um depois dele, 1.200, que é também a das células com o bit da altura especial. Os cantos que faltam na última coluna e na última linha são os do outro lado do mapa.
- **`kCameraRules`:** a câmera do jogo. O olho fica na direção de +X e −Y do personagem, à distância do zoom pelo chão e 150 unidades menos que ela para cima. Ele olha 41,5° para baixo do horizonte. O ângulo é de 40° na horizontal numa imagem de 4:3, o que dá 30,54° na vertical em toda janela. O chão é desenhado de 20 a 4.200 unidades à frente.
- **`kZoomRules`:** as 8 distâncias, de 1.000 a 1.700, a de 1.300 no começo, e um terço do que falta a cada tick. No original, o zoom vem travado: deixar ou não o jogador mudá-lo é de cada tela.
- **`kMouseReach`:** até onde o mouse acha o chão, 3.000 unidades para a frente da câmera. O desenho vai mais longe, e por isso há chão na tela que o clique não alcança, como no original.
- **`CameraTargetAt`:** o ponto que a câmera segue quando alguém está num lugar do mapa: os pés dele. Numa célula de altura especial, a altura é a própria do original, 1.201.

## Como usar

```cpp
CameraZoom zoom(kZoomRules);
const AerialCamera camera(kCameraRules, CameraTargetAt(heights, place), zoom.DistanceAt(alpha));
const auto farthest = camera.PointSeenAt(mouse, image, kMouseReach);
```

## Fontes da central

Todas na base `c405ae907`:

- **as alturas:** `docs/specs/formatos/heightmap-ozb.md`, "Altura num ponto qualquer"; e a [spec de referência](../referencia/especificacao-engine-propria-caminho-b.md), I.3.1, com o valor da altura especial;
- **a câmera, o zoom e o alcance do mouse:** `docs/specs/formatos/chao-do-mapa-map.md`, §5 e §10; e a spec de referência, I.4 e IV.8.

Duas perguntas sobre os exemplos da §10 estão [no plano da fatia 10](../../specs/0010-chao-em-3d/plan.md#para-levar-à-central-sem-segurar-a-fatia). Nenhuma muda um número daqui.

A central diz também que certas montarias sobem a câmera em 30 unidades e que os tremores mudam o ângulo dela. Os dois chegam com as montarias e com os efeitos.

## Invariantes relevantes

- **INV-03:** é aqui que ficam os números do MU, para o kit não saber de nenhum.
- **INV-05:** a conta do zoom vale para o tick de 40 ms, e a compilação confere que ele é esse.
- **INV-13:** o `CameraTargetAt` não pede memória.

## Testes

No `muonline_tests`, com um mapa feito no próprio teste (`GroundOfTests.hpp`):

- **`GroundCameraTest.cpp`:** a posição da câmera, os cinco pontos da central nos pixels que ela dá, o ângulo vertical em três janelas, os dois planos, o zoom, o ponto que a câmera segue, os quatro cliques de exemplo e o alcance do mouse. A folga de cada um é meia unidade da última casa que a central escreve;
- **`GroundHeightsTest.cpp`:** as alturas de exemplo, dentro e fora do mapa.

## Itens provisórios

Nenhum, por enquanto.
