# Módulo: Kit, Terrain

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O chão de um mapa pronto para ser desenhado: dividido em partes, cada uma com os cantos das células dela e uma caixa em volta. E a resposta, a cada quadro, de quais partes podem aparecer na imagem de uma câmera, para só elas irem à placa de vídeo.

Ela **não** sabe que desenho é cada textura, o que é água nem por que uma célula não tem chão: o jogo diz tudo isso, célula por célula. Também não desenha, não conhece a placa e não lê arquivos.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Terrain` |

Cabeçalhos públicos em `Kit/GridRpg/Public/Nexum/GridRpg/Terrain/`: `GroundParts.hpp` e `ViewVolume.hpp`. Das áreas do kit, usa só a [Grid](kit-grid.md) (o `Kit/GridRpg/areas.txt`), pelas alturas. O kit usa só o [Core](core.md).

## Conceitos

**As partes do chão** (`GroundParts.hpp`):

- **`CellSurface`:** o que cobre uma célula, na palavra do jogo: se ela tem chão, a textura de baixo, a de cima, se houver, e se cada uma anda com o tempo.
- **`GroundCover`:** o que o jogo diz do mapa inteiro: um `CellSurface` por célula, quanto da textura de cima se vê em cada canto (de 0 a 255) e quanto da imagem de cada textura uma célula cobre.
- **`GroundCorner`:** um canto de uma célula, com a posição no mundo, o lugar dele nas duas texturas, o canto da grade de luz ([Kit: Light](kit-light.md)), os números das texturas, quanto da de cima se vê ali e quais andam. O lugar nas texturas sai da posição no mapa inteiro, e não da parte: por isso não há emenda entre duas células, nem entre duas partes.
- **`GroundPart`:** uma parte, de até 16 × 16 células (`kGroundPartSide`). Tem quatro cantos por célula, em volta dela, na ordem que o [Render](render.md) pede, e a caixa em volta do que é desenhado, nem maior nem menor.
- **`MakeGroundParts`:** faz as partes de um mapa. As alturas são as do chão desenhado, também com a altura especial ([Kit: Grid](kit-grid.md#as-alturas-do-chão)). O que não é desenhado não entra em nenhuma parte: uma célula sem chão, e a última coluna e a última linha do mapa, que não têm os quatro cantos. Uma parte sem nenhuma célula não existe.

**O que a câmera vê** (`ViewVolume.hpp`):

- **`WorldBox`:** uma caixa no mundo, com os lados ao longo dos eixos.
- **`ViewVolume`:** o pedaço do mundo que cabe numa imagem, feito com a matriz da câmera, a projeção vezes a vista. São seis lados: a esquerda, a direita, embaixo, em cima, o plano de perto e o de longe.
- **`MaySee`:** se algo dentro de uma caixa pode aparecer. **O "não" é certo:** nada daquela caixa aparece. **O "sim" pode ser à toa:** uma caixa que passa por fora de um canto da imagem, ou que algo esconde, vai para a placa sem precisar, e a imagem é a mesma.

**Por que o "não" é certo:** uma caixa só sai quando está inteira do lado de fora de um dos seis lados. A conta não divide nada, então vale também para uma caixa atrás do olho, em volta dele ou maior que tudo o que se vê. Ela é feita em `double`, e a placa faz a dela em `float`, com a matriz arredondada: por isso há uma folga, do tamanho do que esse arredondamento pode mover um ponto. Uma caixa que só encosta na borda da imagem fica.

**O que é recusado, com o motivo:** uma quantidade de células ou de cantos que não é a do mapa, um passo de textura que não é um número finito, e uma célula desenhada com uma textura que o jogo não deu. O que não é desenhado não é olhado.

## Como usar

```cpp
// Na carga, também num worker:
const auto parts = MakeGroundParts(heights, {.surfaces = surfaces, .topAlphas = alphas, .textureSteps = steps});
if (!parts) {
    return tl::unexpected(parts.error());
}

// A cada quadro:
const ViewVolume volume(camera.Projection(image) * camera.View());
for (const GroundPart& part : *parts) {
    if (volume.MaySee(part.box)) {
        // desenha a parte
    }
}
```

Depois que os cantos vão para a placa, só a caixa é usada. O exemplo completo é o "outro jogo" dos testes de arquitetura (`tests/architecture/OtherGame`), com uma ilha de areia e um mar que anda. As escolhas do MU estão na [MU: Ground](mu-ground.md).

## Fontes da central

A diagonal da célula, a ordem dos cantos, o lugar na textura pela posição no mapa inteiro e a última coluna e a última linha que não são desenhadas vêm da spec do chão (`docs/specs/formatos/chao-do-mapa-map.md`, §4, §5 e §9, base `c405ae907`). A divisão em partes de 16 × 16 é a que a central recomenda para uma engine nova. O corte do que a câmera não vê é do Nexum. Os números não estão aqui: eles são do módulo MU.

## Invariantes relevantes

- **INV-03:** as texturas, os passos delas, o que anda e onde há chão vêm do jogo. O 16 é uma escolha do Nexum, e não um número do MU.
- **INV-04:** o corte só lê.
- **INV-12:** o que o jogo dá é conferido, e um erro não deixa nenhuma parte pronta. Um lado da imagem com números que não são finitos não tira nada.
- **INV-13:** escolher as partes não pede memória. Fazer as partes pede, e é da carga. Nada fica guardado entre duas chamadas, então um worker pode fazê-las.

## Testes

Todos com números só dos testes. No `nexum_gridrpg_tests`:

- **`GroundPartsTest.cpp`:** as células de cada parte, os cantos com todos os números de contas à mão, a célula sem chão, a parte que não existe, a caixa com um morro, um buraco e a altura especial, a textura no fim de um mapa grande e cada recusa, com o motivo;
- **`ViewVolumeTest.cpp`:** cada um dos seis lados, com a caixa que encosta nele e a que passa dele; a caixa atrás do olho, em volta dele e maior que a imagem; a borda longe da origem, onde a placa arredonda mais; e as partes de terrenos sorteados, vistas de 160 câmeras, contra outra conta, que corta cada triângulo pelas bordas da imagem.

O `ViewVolumeAllocationTest.cpp` (`nexum_gridrpg_allocation_tests`) mede a memória. Em `tests/architecture/OtherGame/OtherGameTest.cpp` (`other_game_tests`), o chão de outro jogo, com um valor esperado que cada número do MU mudaria. A imagem com e sem o corte, na placa, está nos testes da [MU: Ground](mu-ground.md#testes), que juntam o kit e a engine.

## Itens provisórios

Nenhum. O corte vale para uma caixa qualquer: os objetos do mapa, numa fatia seguinte do M3, podem usá-lo.
