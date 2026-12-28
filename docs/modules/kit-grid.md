# Módulo: Kit, Grid

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A grade de um mapa: um valor por célula, que diz o que a célula permite, e a resposta a "dá para andar aqui?" por uma regra que o jogo passa. Ela **não** sabe o que um valor significa, nem de que jogo, arquivo ou servidor ele veio. Também não lê arquivos: os valores chegam prontos, por exemplo da grade de células do cache ([Assets](assets.md#a-grade-de-células-nxcells-versão-1)). Uma camada à parte diz em quais células há alguém.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Grid` |

Cabeçalhos públicos em `Kit/GridRpg/Public/Nexum/GridRpg/Grid/`: `GridCell.hpp`, `AttributeGrid.hpp` e `OccupancyGrid.hpp`. A área não usa nenhuma outra do kit (o `Kit/GridRpg/areas.txt`), e o kit usa só o [Core](core.md).

## Conceitos

- **`GridCell`:** uma célula, pela coluna (x) e pela linha (y). Os números têm sinal, para o vizinho de uma célula da borda também ter nome: ele só está fora da grade.
- **`GridStep` e `GridSize`:** o passo de uma célula até uma das oito vizinhas, e o tamanho de uma grade, em colunas e linhas. `para - de` é o passo de uma célula até outra, e `de + passo`, a célula onde ele termina. A conta não confere se as duas são vizinhas: isso é de quem a usa. O tamanho diz se uma célula está dentro e o lugar dela entre todas, linha por linha: `y × colunas + x`.
- **`AttributeGrid`:** as colunas, as linhas e um valor de 0 a 255 por célula, linha por linha. O `FromValues` recusa, com o motivo, uma quantidade de valores que não bate com o tamanho.
- **`WalkRule`:** a regra de andar, em dois números que o jogo dá: os bits que ela ignora e o primeiro valor que bloqueia. Uma célula é andável quando o valor, sem os bits ignorados, é menor que o primeiro que bloqueia. Uma regra que ninguém preencheu não deixa andar em lugar nenhum.
- **As perguntas:** o `At` dá o valor de uma célula, ou nada para uma célula fora da grade. O `IsWalkable` aplica a regra a uma célula, e uma fora da grade nunca é andável. O `CountWalkable` conta as células andáveis pela regra. Para um valor solto, há o `WalkRule::Allows`.
- **`OccupancyGrid`:** a camada de ocupação, com quantos há em cada célula. O jogo a apaga (`Clear`) e marca cada um de novo (`Mark`) a cada tick, e ela nunca é gravada. O `Unmark` tira um só: serve a quem procura um caminho e não é obstáculo para si mesmo, e os outros da mesma célula ficam. Quem conta como alguém é uma regra do jogo. Uma célula fora da grade não marca nada.

A mesma grade responde a várias regras. Um jogo pode ter, por exemplo, a do cliente e a do servidor, e comparar as duas.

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

## Fontes da central

Não se aplica: o kit só guarda e compara números. Os valores e as regras de cada jogo ficam no módulo dele, com as fontes.

## Invariantes relevantes

- **INV-03:** o significado dos valores e as regras vêm do jogo. Nenhum valor tem nome aqui.
- **INV-12:** a quantidade de valores é conferida antes de a grade existir, e uma célula fora dela nunca lê nem escreve memória.
- **INV-13:** nenhuma das perguntas pede memória, nem refazer a ocupação. Só criar as grades pede.

## Testes

Em `Kit/GridRpg/Tests/GridCellTest.cpp` (`nexum_gridrpg_tests`), o passo entre duas células. No `AttributeGridTest.cpp`, do mesmo programa: o valor de cada célula no lugar certo, a recusa de cada tamanho errado com o motivo, as células fora da grade, a regra com o primeiro valor que bloqueia e com os bits ignorados, e a contagem. No `OccupancyGridTest.cpp`, do mesmo programa, as marcas, quem sai de uma célula com mais gente, a limpeza e as células fora da grade; a memória dela está no `PathFinderAllocationTest.cpp` (`nexum_gridrpg_allocation_tests`). Em `tests/architecture/OtherGame/OtherGameTest.cpp` (`other_game_tests`), a mesma grade com a regra de outro jogo.

## Itens provisórios

Das três camadas da [IV.7.2 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md), existem a estática, que vem do arquivo do mapa, e a de ocupação. A dinâmica, das células que o servidor muda, é o [TD-0075](../TECH_DEBT.md).
