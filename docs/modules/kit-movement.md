# Módulo: Kit, Movement

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O andar numa grade, célula por célula. Por enquanto, só a busca de um caminho entre duas células (o A\*). Ela **não** sabe quanto custa um passo, o que bloqueia nem até onde procurar: tudo isso chega do jogo, como dados.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Movement` |

O cabeçalho público é o `Kit/GridRpg/Public/Nexum/GridRpg/Movement/PathFinder.hpp`. A área usa só a [Grid](kit-grid.md) (o `Kit/GridRpg/areas.txt`).

## Conceitos

- **`PathRules`:** os números da busca, os mesmos em todos os caminhos de um jogo: o custo do passo reto e o do diagonal, a estimativa do que falta (`PathEstimate`), a ordem em que as oito vizinhas são olhadas, e a primeira coluna e a primeira linha de onde um caminho pode sair. O `AreComplete` diz se eles servem, e o jogo o confere na compilação, com um `static_assert`.
- **`PathQuery`:** um pedido de caminho: a origem, o alvo, a regra de andar (`WalkRule`), se uma célula ocupada bloqueia, quantas células a busca pode examinar e se ela aceita parar na mais próxima do alvo.
- **`PathFinder`:** a busca, feita para as grades de um tamanho. O `Find` devolve um `Path`: como a busca terminou e as células, da origem ao fim, as duas incluídas. As células são do `PathFinder` e valem até a próxima busca.
- **`PathOutcome`:** como a busca terminou. Só o `Found` (chegou ao alvo) e o `Nearest` (parou na célula mais próxima) têm um caminho. Os outros dizem por que não há um: o alvo é a própria origem, nenhuma célula fica mais perto, o alvo está bloqueado, não há ligação, o limite de células acabou, a origem foi recusada, uma célula está fora da grade ou a grade tem outro tamanho.

**A ordem faz parte do resultado.** O caminho nem sempre é o mais barato, de propósito, para sair igual ao do original:

- a próxima célula examinada é a de menor soma entre a estimativa dela e o custo da célula que a abriu, sem contar o passo entre as duas. No empate, sai a que foi aberta primeiro;
- cada célula é aberta uma vez só. O custo dela e a célula anterior são decididos quando ela é examinada, pela mais barata das vizinhas já examinadas, e não mudam mais. No empate, vale a ordem das vizinhas;
- um passo na diagonal só confere a célula em que termina: o caminho pode passar entre duas células bloqueadas que se tocam pela quina;
- a célula da origem não é conferida: quem anda já está nela.

## Como usar

```cpp
PathFinder finder(grid.Size(), kRules); // uma vez, quando a grade chega
const Path path = finder.Find(grid, occupancy,
                              {.origin = hero, .target = clicked, .walk = kWalk, .mostExamined = 100});
if (path.outcome == PathOutcome::Found) {
    // path.cells, até a próxima busca
}
```

O exemplo completo é o "outro jogo" dos testes de arquitetura (`tests/architecture/OtherGame`), com os custos e a ordem dele.

## Fontes da central

A ordem da busca vem da spec do protocolo do M2 (`docs/specs/protocolo/protocolo-106-3-m2.md`, §8.2) e do achado que a detalha (`knowledge/gameplay/2026-11-22-astar-do-cliente-e-checagens-do-servidor.md`), base `c405ae907`. Os números do original não estão no kit: eles são do módulo MU.

## Invariantes relevantes

- **INV-01 e INV-07:** o caminho é uma previsão do cliente, e quem decide é o servidor. A conta só tem números inteiros e nenhum sorteio: a mesma pergunta dá sempre o mesmo caminho.
- **INV-03:** os custos, a estimativa, a ordem, os limites e a regra vêm do jogo.
- **INV-12:** uma origem ou um alvo fora da grade, e uma grade ou uma ocupação de outro tamanho, são recusados antes de qualquer leitura.
- **INV-13:** a memória é pedida uma vez, quando o `PathFinder` é criado, para a maior busca que o tamanho permite. Ele não pode ser copiado, só movido, porque uma cópia perderia essa reserva.

## Testes

- **`Kit/GridRpg/Tests/PathFinderTest.cpp`** (`nexum_gridrpg_tests`): os exemplos do [plano da fatia 9](../../specs/0009-andar/plan.md#comportamento-a-busca-do-caminho) que cabem numa busca só; um mapa desenhado para cada regra da busca, em que o caminho muda se ela se perder; os limites; as recusas, com o motivo; e as regras incompletas.
- **`Kit/GridRpg/Tests/PathFinderAllocationTest.cpp`** (`nexum_gridrpg_allocation_tests`): a busca que abre todas as células de uma grade, o caminho que passa por ela inteira e uma recusa, sem pedir memória.
- **`tests/architecture/OtherGame/OtherGameTest.cpp`** (`other_game_tests`): a mesma busca com os números de outro jogo.

## Itens provisórios

Nenhum. Os passos no tempo e a previsão do andar entram nesta área ainda na [fatia 9](../../specs/0009-andar/plan.md#o-andar-no-kit).
