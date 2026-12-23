# Módulo: Kit, Grid

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A grade de um mapa: um valor por célula, que diz o que a célula permite, e a resposta a "dá para andar aqui?" por uma regra que o jogo passa. Ela **não** sabe o que um valor significa, nem de que jogo, arquivo ou servidor ele veio. Também não lê arquivos: os valores chegam prontos, por exemplo da grade de células do cache ([Assets](assets.md#a-grade-de-células-nxcells-versão-1)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Grid` |

O cabeçalho público é o `Kit/GridRpg/Public/Nexum/GridRpg/Grid/AttributeGrid.hpp`. A área não usa nenhuma outra do kit (o `Kit/GridRpg/areas.txt`), e o kit usa só o [Core](core.md).

## Conceitos

- **`GridCell`:** uma célula, pela coluna (x) e pela linha (y). Os números têm sinal, para o vizinho de uma célula da borda também ter nome: ele só está fora da grade.
- **`AttributeGrid`:** as colunas, as linhas e um valor de 0 a 255 por célula, linha por linha: a célula (x, y) é o valor `y × colunas + x`. O `FromValues` recusa, com o motivo, uma quantidade de valores que não bate com o tamanho.
- **`WalkRule`:** a regra de andar, em dois números que o jogo dá: os bits que ela ignora e o primeiro valor que bloqueia. Uma célula é andável quando o valor, sem os bits ignorados, é menor que o primeiro que bloqueia. Uma regra que ninguém preencheu não deixa andar em lugar nenhum.
- **As perguntas:** o `At` dá o valor de uma célula, ou nada para uma célula fora da grade. O `IsWalkable` aplica a regra a uma célula, e uma fora da grade nunca é andável. O `CountWalkable` conta as células andáveis pela regra. Para um valor solto, há o `WalkRule::Allows`.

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
- **INV-12:** a quantidade de valores é conferida antes de a grade existir, e uma célula fora dela nunca lê memória.
- **INV-13:** nenhuma das perguntas pede memória. Só criar a grade pede.

## Testes

Em `Kit/GridRpg/Tests/AttributeGridTest.cpp` (`nexum_gridrpg_tests`): o valor de cada célula no lugar certo, a recusa de cada tamanho errado com o motivo, as células fora da grade, a regra com o primeiro valor que bloqueia e com os bits ignorados, e a contagem. Em `tests/architecture/OtherGame/OtherGameTest.cpp` (`other_game_tests`), a mesma grade com a regra de outro jogo.

## Itens provisórios

Nenhum. Só a camada estática existe, a que vem do arquivo do mapa. As mudanças que o servidor manda e a ocupação das células são as outras duas camadas da [IV.7.2 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md), e chegam com os sistemas que precisam delas.
