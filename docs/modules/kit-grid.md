# Módulo: Kit, Grid

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A grade de um mapa: um valor por célula, que diz o que a célula permite, e a resposta a "dá para andar aqui?" por uma regra que o jogo passa. Uma camada à parte diz em quais células há alguém. E as alturas do chão, uma por célula: a altura de qualquer ponto, e a célula que um raio atinge, como o do mouse.

Ela **não** sabe o que um valor significa, nem de que jogo, arquivo ou servidor ele veio. Também não lê arquivos: os valores e as alturas chegam prontos, por exemplo das grades do cache, a de células ([Assets](assets.md#a-grade-de-células-nxcells-versão-1)) e a de alturas ([Assets](assets.md#a-grade-de-alturas-nxheight-versão-1)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Grid` |

Cabeçalhos públicos em `Kit/GridRpg/Public/Nexum/GridRpg/Grid/`: `GridCell.hpp`, `AttributeGrid.hpp`, `OccupancyGrid.hpp`, `HeightGrid.hpp` e `GroundRay.hpp`. A área não usa nenhuma outra do kit (o `Kit/GridRpg/areas.txt`), e o kit usa só o [Core](core.md).

## Conceitos

- **`GridCell`:** uma célula, pela coluna (x) e pela linha (y). Os números têm sinal, para o vizinho de uma célula da borda também ter nome: ele só está fora da grade.
- **`GridStep` e `GridSize`:** o passo de uma célula até uma das oito vizinhas, e o tamanho de uma grade, em colunas e linhas. `para - de` é o passo de uma célula até outra, e `de + passo`, a célula onde ele termina. A conta não confere se as duas são vizinhas: isso é de quem a usa. O tamanho diz se uma célula está dentro e o lugar dela entre todas, linha por linha: `y × colunas + x`.
- **`AttributeGrid`:** as colunas, as linhas e um valor de 0 a 255 por célula, linha por linha. O `FromValues` recusa, com o motivo, uma quantidade de valores que não bate com o tamanho.
- **`WalkRule`:** a regra de andar, em dois números que o jogo dá: os bits que ela ignora e o primeiro valor que bloqueia. Uma célula é andável quando o valor, sem os bits ignorados, é menor que o primeiro que bloqueia. Uma regra que ninguém preencheu não deixa andar em lugar nenhum.
- **As perguntas:** o `At` dá o valor de uma célula, ou nada para uma célula fora da grade. O `IsWalkable` aplica a regra a uma célula, e uma fora da grade nunca é andável. O `CountWalkable` conta as células andáveis pela regra. Para um valor solto, há o `WalkRule::Allows`.
- **`OccupancyGrid`:** a camada de ocupação, com quantos há em cada célula. O jogo a apaga (`Clear`) e marca cada um de novo (`Mark`) a cada tick, e ela nunca é gravada. O `Unmark` tira um só: serve a quem procura um caminho e não é obstáculo para si mesmo, e os outros da mesma célula ficam. Quem conta como alguém é uma regra do jogo. Uma célula fora da grade não marca nada.

A mesma grade responde a várias regras. Um jogo pode ter, por exemplo, a do cliente e a do servidor, e comparar as duas.

### As alturas do chão

- **`HeightGrid`:** uma altura por célula, a do canto (x, y) dela. O `FromHeights` recebe também a `AttributeGrid` do mapa, que dá o tamanho e diz quais células são especiais. Ele recusa, com o motivo, outra quantidade de alturas e uma que não é um número finito.
- **`HeightRules`:** os números do jogo: o lado da célula, a altura de um ponto antes da primeira coluna ou linha, a de um ponto depois da última, os bits que tornam uma célula especial, a altura especial, e o que fica no lugar dos cantos que faltam na última coluna e na última linha (`FarCorners`: o último canto de novo, ou o primeiro do outro lado, como se o mapa desse a volta).
- **A altura de quem está num ponto** (`HeightAt`): a mistura dos 4 cantos da célula, primeiro em Y e depois em X. Numa célula especial, a altura especial vale na célula inteira. As células em volta dela usam a altura própria de cada canto. O `IsSpecialAt` diz se um ponto está numa delas: a altura sozinha não diz, porque pode ser igual à de fora do mapa.
- **O chão desenhado** (`GroundOf` e `CornerHeight`): dois triângulos planos por célula, que se encontram na diagonal de (x, y) a (x + 1, y + 1). Aqui, a altura especial vale só no canto da célula especial. A última coluna e a última linha não têm os 4 cantos, então não têm chão. As partes que vão para a placa usam esse chão ([Kit: Terrain](kit-terrain.md)).
- **A altura própria de um canto** (`OwnCornerHeight`): a que veio com a grade, também numa célula especial, e a dos cantos que faltam na última coluna e na última linha, pela regra do `FarCorners`. A luz das encostas usa essa ([Kit: Light](kit-light.md)).
- **As duas alturas são diferentes de propósito:** dentro de uma célula torta, a mistura não coincide com os triângulos, e ao lado de uma célula especial, menos ainda. É assim no original: o personagem usa a primeira, e o mouse, a segunda.

### O chão que um raio atinge

- **`GroundRay`:** uma linha reta de um ponto a outro. Até onde ela vai é do jogo. A do mouse vai do olho da câmera ao ponto que ela mostra ali ([Kit: Camera](kit-camera.md)).
- **`FindGround`:** o primeiro ponto em que o raio desce no chão desenhado, e a célula dele. Percorre só as células debaixo do raio, uma depois da outra, sempre para o mesmo lado: nunca são mais que as colunas e as linhas da grade somadas.
- **Só a face de cima conta.** Um raio que começa debaixo do chão primeiro sai dele, sem acertar nada, e um que corre exatamente em cima de um chão plano não desce nele. Uma célula sem 4 cantos, o lado de fora do mapa e um raio com um número que não é finito não dão nada.
- **A diferença de propósito em relação ao original:** a busca dele só aceita um ponto estritamente dentro de um triângulo, então um raio que passa exatamente em cima de uma aresta não acha nada ali, ou acha o chão de trás. Aqui, a aresta e o canto contam, e nenhum raio que desce no chão passa entre dois triângulos, com qualquer arredondamento: o fim de um trecho do raio é o começo do seguinte, com a mesma altura. Fora da aresta, a célula e o ponto são os mesmos da busca triângulo por triângulo.
- **Onde o arredondamento ainda decide:** uma crista em que o raio só encosta, sem descer, e um ponto exatamente na borda do mapa, que só tem triângulo de um lado.

## Como usar

```cpp
auto grid = AttributeGrid::FromValues(columns, rows, std::move(values));
if (!grid) {
    return tl::unexpected(grid.error());
}
constexpr WalkRule kRule{.ignoredBits = 0x80, .firstBlocked = 4};
const bool free = grid->IsWalkable({.x = 3, .y = 1}, kRule);
```

O exemplo completo é o "outro jogo" dos testes de arquitetura (`tests/architecture/OtherGame`): nele, o valor é a profundidade da água, e um bit diz que há mato alto, que não atrapalha o andar.

As alturas usam a grade de atributos, e os números são constantes do jogo, conferidos na compilação:

```cpp
constexpr HeightRules kHeights{.cellSide = 2.0F, .heightBefore = -5.0F, .heightAfter = -5.0F,
                               .specialBits = 0x10, .specialHeight = 12.0F,
                               .farCorners = FarCorners::RepeatLast};
static_assert(kHeights.AreComplete());

auto heights = HeightGrid::FromHeights(*grid, std::move(cornerHeights), kHeights);
if (!heights) {
    return tl::unexpected(heights.error());
}
const float height = heights->HeightAt({3.0F, 1.0F});
if (const auto hit = FindGround(*heights, {.start = eye, .end = farthestPoint})) {
    // hit->cell e hit->point
}
```

## Fontes da central

Para os atributos e a ocupação, não se aplica: o kit só guarda e compara números. Os valores e as regras de cada jogo ficam no módulo dele, com as fontes.

A mistura dos 4 cantos, a ordem dela, os casos de fora do mapa e os da altura especial vêm da spec das alturas (`docs/specs/formatos/heightmap-ozb.md`, "Altura num ponto qualquer"). A diagonal, os dois triângulos, a face de cima e a busca sob o mouse vêm da spec do chão (`docs/specs/formatos/chao-do-mapa-map.md`, §5), base `c405ae907`. O percurso só pelas células debaixo do raio é a recomendação da [spec de referência, IV.7.5](../referencia/especificacao-engine-propria-caminho-b.md). Os números do original não estão aqui: eles são do módulo MU ([MU: Ground](mu-ground.md)).

## Invariantes relevantes

- **INV-03:** o significado dos valores e as regras vêm do jogo, e também o tamanho da célula, as alturas de fora, a especial e até onde um raio vai. Nenhum valor tem nome aqui.
- **INV-12:** a quantidade de valores é conferida antes de a grade existir, e uma célula fora dela nunca lê nem escreve memória. Um ponto ou um raio com qualquer número tem resposta, e o número de células que um raio percorre tem limite.
- **INV-13:** nenhuma das perguntas pede memória, nem a altura de um ponto, a busca de um raio ou refazer a ocupação. Só criar as grades pede.

## Testes

Em `Kit/GridRpg/Tests/GridCellTest.cpp` (`nexum_gridrpg_tests`), o passo entre duas células. No `AttributeGridTest.cpp`, do mesmo programa: o valor de cada célula no lugar certo, a recusa de cada tamanho errado com o motivo, as células fora da grade, a regra com o primeiro valor que bloqueia e com os bits ignorados, e a contagem. No `OccupancyGridTest.cpp`, do mesmo programa, as marcas, quem sai de uma célula com mais gente, a limpeza e as células fora da grade; a memória dela está no `PathFinderAllocationTest.cpp` (`nexum_gridrpg_allocation_tests`). Em `tests/architecture/OtherGame/OtherGameTest.cpp` (`other_game_tests`), a mesma grade com a regra de outro jogo, e o chão com as alturas dele.

O chão, no `nexum_gridrpg_tests`, com números só dos testes (`GroundMaps.hpp`):

- **`HeightGridTest.cpp`:** a altura de um ponto, com um caso em que a ordem da mistura muda o resultado; os pontos de fora, na ordem em que valem; a altura especial na célula inteira e só no canto do desenho; os cantos que faltam na última coluna e na última linha; a altura própria de um canto; a diagonal; e cada recusa, com o motivo.
- **`GroundRayTest.cpp`:** a comparação com outra busca, escrita no próprio teste a partir da descrição, que testa todos os triângulos: 30.000 raios sorteados em 120 mapas. Mais 8.000 raios sorteados que passam por uma aresta ou por um canto. A semente de cada mapa aparece quando algo falha, e o sorteio é igual nos três sistemas. E, um por um, os casos difíceis: vertical, ao longo do chão, uma aresta, um degrau que esconde a célula de trás, o começo dentro do mapa ou debaixo do chão, a vinda de fora, o raio que não chega, o mais longo que uma grade permite e os números que não são finitos.
- **`GroundRayAllocationTest.cpp`** (`nexum_gridrpg_allocation_tests`): a altura e o raio, sem pedir memória.

Os exemplos da central, com os números do MU, ficam nos testes da [MU: Ground](mu-ground.md#testes).

## Itens provisórios

Das três camadas da [IV.7.2 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md), existem a estática, que vem do arquivo do mapa, e a de ocupação. A dinâmica, das células que o servidor muda, é o [TD-0075](../TECH_DEBT.md).
