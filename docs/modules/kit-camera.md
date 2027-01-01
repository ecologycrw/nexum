# Módulo: Kit, Camera

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A câmera aérea de um jogo: ela segue um ponto do mapa, sempre com os mesmos ângulos, e diz onde cada coisa aparece na tela e que ponto do mundo está debaixo do mouse. E o zoom, que chega aos poucos à distância pedida.

Ela **não** sabe os ângulos, as distâncias nem quem ela segue: tudo isso chega do jogo, como dados. Também não desenha, não lê o mouse e não procura o chão: a busca do chão é da [Grid](kit-grid.md#o-chão-que-um-raio-atinge).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Camera` |

Cabeçalhos públicos em `Kit/GridRpg/Public/Nexum/GridRpg/Camera/`: `AerialCamera.hpp` e `CameraZoom.hpp`. A área não usa nenhuma outra do kit (o `Kit/GridRpg/areas.txt`), e o kit usa só o [Core](core.md).

## Conceitos

- **`AerialCameraRules`:** os números do jogo, conferidos por ele na compilação com o `AreComplete`. Os ângulos são em graus, e os comprimentos, na unidade do mapa:
  - **a inclinação e o giro do olho.** Sem nenhum dos dois, ele olha reto para baixo, com o +Y para cima na tela. A inclinação levanta o olhar na direção do horizonte, que fica em 90° e nunca é alcançado. Depois, o giro o leva em volta do Z, no sentido anti-horário para quem vê de cima;
  - **a altura do olho sobre o alvo:** uma parte da distância mais um número fixo. Os ângulos não dependem dela: o alvo só fica no meio da tela na distância em que os dois combinam;
  - **o ângulo horizontal, numa imagem de uma proporção de referência.** Dele sai o ângulo vertical, que é o mesmo em toda janela. Uma janela mais larga mostra mais dos lados e não estica nada;
  - **os dois planos:** o que está mais perto que o primeiro ou mais longe que o segundo não é desenhado.
- **`AerialCamera`:** a câmera de um quadro, feita com os números, o alvo e a distância, e que não muda mais. A distância é medida pelo chão: do alvo até o ponto debaixo do olho.
- **`View` e `Projection`:** as duas matrizes do desenho, nas convenções do [Core](core.md).
- **`PointSeenAt`:** o ponto do mundo que aparece num lugar da imagem, a uma profundidade dada. O raio do mouse vai do `Eye` até ele. A profundidade é medida reto para a frente do olho, e não ao longo do raio, que é mais comprido longe do meio da tela. O lugar é em pixels, a partir do canto de cima à esquerda.
- **`ZoomRules` e `CameraZoom`:** a lista de distâncias do jogo, onde a câmera começa e a parte do que falta que ela anda a cada tick. O `Step` pede uma distância mais longe ou mais perto e para na última de cada lado. Só o `Advance`, chamado a cada tick, move a câmera. O `DistanceAt` dá a distância entre os dois últimos ticks, só para o desenho.

**Por que as contas são em `double`:** um mapa grande tem dezenas de milhares de unidades de lado. Lá, um `float` anda em passos de cerca de 0,002 unidade, o que mudaria o ponto debaixo do mouse. Quem entrega as matrizes à placa de vídeo as arredonda, uma vez só. Os lugares na imagem chegam em `float`, que guarda qualquer pixel sem erro.

**O que acontece com um número ruim:**

| O que chega | A resposta |
|---|---|
| uma imagem sem nenhum pixel, como a de uma janela minimizada | a projeção é a de um quadrado, e nenhum lugar dela mostra nada |
| um lugar fora da imagem, ou que não é um número finito | nada |
| uma profundidade que não fica à frente do olho, ou que não é um número finito | nada |
| um alvo ou uma distância com um número que não é finito, ou que não cabe num `float` | esse número vale 0, e as matrizes continuam finitas |
| uma parte do tick fora de 0 a 1 no `DistanceAt` | vale a do tick mais próximo; o que não é um número vale 0 |

## Como usar

```cpp
constexpr AerialCameraRules kCamera{.tiltDegrees = 35.0, .turnDegrees = -60.0,
                                    .heightPerDistance = 1.5, .heightAdded = 2.0,
                                    .referenceFieldOfViewXDegrees = 70.0, .referenceAspect = 16.0 / 9.0,
                                    .nearDistance = 0.5, .farDistance = 90.0};
static_assert(kCamera.AreComplete());

CameraZoom zoom(kZoom); // uma vez
zoom.Step(1);           // a roda do mouse, a qualquer momento
zoom.Advance();         // a cada tick

// A cada quadro:
const AerialCamera camera(kCamera, target, zoom.DistanceAt(alpha));
const core::Mat4 drawing{camera.Projection(image) * camera.View()};
if (const auto farthest = camera.PointSeenAt(mouse, image, reach)) {
    const auto hit = FindGround(heights, {.start = camera.Eye(), .end = *farthest});
}
```

O exemplo completo é o "outro jogo" dos testes de arquitetura (`tests/architecture/OtherGame`), com a câmera em metros. Os números do MU estão na [MU: Ground](mu-ground.md).

## Fontes da central

A conta segue a spec do chão (`docs/specs/formatos/chao-do-mapa-map.md`, §10, base `c405ae907`) e a [spec de referência, I.4 e IV.8](../referencia/especificacao-engine-propria-caminho-b.md): a posição que cresce com a distância, os dois giros, o ângulo vertical travado pela proporção de referência, o alcance do mouse medido para a frente e o zoom que anda uma parte do que falta. Os números não estão aqui: eles são do módulo MU.

A mistura do zoom entre dois ticks é do Nexum. No original, a distância muda a cada 40 ms, e a imagem dá um passo por vez.

## Invariantes relevantes

- **INV-03:** todos os números vêm do jogo, e nenhum tem um valor padrão que sirva.
- **INV-04 e INV-05:** a câmera só responde, e o zoom anda por tick. O desenho lê uma distância entre dois ticks e não devolve nada.
- **INV-12:** o quadro acima, com a resposta de cada número ruim.
- **INV-13:** nada aqui pede memória.

## Testes

Todos com números só dos testes. No `nexum_gridrpg_tests`:

- **`AerialCameraTest.cpp`:** a posição do olho, o lugar de um ponto à direita, à esquerda, em cima e embaixo, as janelas de várias formas, os dois planos, o ponto debaixo do mouse, cada lugar comparado com o que o desenho põe ali, a câmera que olha reto para baixo e cada número ruim. Os ângulos são os de triângulos de lados 3, 4 e 5, então os valores esperados saíram de contas à mão;
- **`CameraZoomTest.cpp`:** os níveis e os dois fins da lista, a parte de cada tick, a volta no meio do caminho e a distância entre dois ticks.

O `AerialCameraAllocationTest.cpp` (`nexum_gridrpg_allocation_tests`) mede a memória. Em `tests/architecture/OtherGame/OtherGameTest.cpp` (`other_game_tests`), a câmera de outro jogo, com um valor esperado que cada número do MU mudaria. Os exemplos da central ficam nos testes da [MU: Ground](mu-ground.md#testes).

## Itens provisórios

Nenhum. A câmera orbital e a livre, da IV.8 da spec de referência, chegam quando uma tela precisar delas.
