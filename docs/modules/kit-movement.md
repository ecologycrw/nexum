# Módulo: Kit, Movement

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O andar numa grade, célula por célula: a busca de um caminho entre duas células (o A\*) e quem anda por ele, tick a tick. A área **não** sabe quanto custa ou quanto mede um passo, o que bloqueia, até onde procurar nem a velocidade de ninguém: tudo isso chega do jogo, como dados.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Movement` |

Cabeçalhos públicos em `Kit/GridRpg/Public/Nexum/GridRpg/Movement/`: `PathFinder.hpp` e `GridWalk.hpp`. A área usa só a [Grid](kit-grid.md) (o `Kit/GridRpg/areas.txt`).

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

### Os passos no tempo

- **`StepLengths`:** quanto mede um passo reto e um na diagonal, na unidade que o jogo escolher. O `AreComplete` diz se eles servem.
- **`GridWalk`:** o andar de uma pessoa. O `Follow` dá um caminho, e o `Advance`, chamado a cada tick, anda por ele a distância que o jogo mandar, na mesma unidade.
- **`WalkPosition`:** onde ela está, em números inteiros: quanto já andou do passo entre duas células. O `Position` dá a do último tick, e o `PositionBefore`, a do tick anterior. Quem está parado tem a mesma célula dos dois lados.
- **`PointBetweenTicks`:** o ponto a desenhar entre dois ticks, contado em células: a célula (x, y) fica no ponto (x, y). É a única conta com fração, e nada aqui a recebe de volta.

As regras do andar:

- **a célula muda no começo do passo,** e a posição desliza até ela. O `Cell` é a célula para as regras do jogo, e é dela que sai um caminho novo;
- **a sobra passa para o passo seguinte,** também quando ele é de outro caminho, se esse caminho chegar antes do próximo `Advance`. Um tick inteiro parado gasta a sobra: quem estava parado sempre começa do zero;
- **um caminho novo no meio de um passo** espera o passo acabar, no tempo dele, e recebe a sobra. O `Stop` também deixa o passo acabar;
- **o `Place` põe a pessoa numa célula na hora,** parada, sem o caminho, a sobra nem a direção. A posição do tick anterior também muda, para o desenho não deslizar;
- **um avanço maior que um passo** termina quantos passos couberem no tick;
- **um caminho recusado não muda nada.** O `FollowOutcome` diz por quê: não tem nenhum passo (está vazio ou só tem uma célula), tem mais células que o espaço reservado, não sai da célula de quem anda ou pula uma célula;
- **a direção** é a do passo, ou a do último passo de quem parou. Antes do primeiro, desde que a pessoa foi criada ou posta numa célula, não há direção: o jogo usa a que ele conhece.

O jogo chama o `Advance` em todo tick, também para quem está parado. Sem isso, a posição do tick anterior fica velha, e o desenho repete o fim do último passo.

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

```cpp
GridWalk walk(hero, kLengths, kMostCells); // uma vez, com o espaço do maior caminho
if (walk.Follow(path.cells) == FollowOutcome::Following) {
    // anda a partir do próximo tick; as células foram copiadas
}
walk.Advance(kPerTick); // a cada tick
const core::Vec2 point = PointBetweenTicks(walk.PositionBefore(), walk.Position(), alpha); // só no desenho
```

## Fontes da central

A ordem da busca vem da spec do protocolo do M2 (`docs/specs/protocolo/protocolo-106-3-m2.md`, §8.2) e do achado que a detalha (`knowledge/gameplay/2026-11-22-astar-do-cliente-e-checagens-do-servidor.md`), base `c405ae907`. Os números do original não estão no kit: eles são do módulo MU.

O ritmo dos passos vem da [spec de referência, I.13.8](../referencia/especificacao-engine-propria-caminho-b.md), e a célula que muda no começo do passo e o caminho novo que espera o passo acabar, do `Walker.cs` do OpenMU (MIT), base `b53c704c6`. Nenhum código dele foi copiado.

## Invariantes relevantes

- **INV-01 e INV-07:** o caminho é uma previsão do cliente, e quem decide é o servidor. A conta só tem números inteiros e nenhum sorteio: a mesma pergunta dá sempre o mesmo caminho, e o mesmo caminho nos mesmos ticks dá sempre os mesmos lugares.
- **INV-03:** os custos, a estimativa, a ordem, os limites, a regra, o tamanho dos passos e o avanço de cada tick vêm do jogo.
- **INV-04 e INV-05:** o andar só muda no tick, pelo `Advance` e pelo `Place`. O desenho recebe um ponto calculado e não tem como devolvê-lo.
- **INV-12:** uma origem ou um alvo fora da grade, e uma grade ou uma ocupação de outro tamanho, são recusados antes de qualquer leitura.
- **INV-13:** a memória é pedida uma vez, quando o `PathFinder` é criado, para a maior busca que o tamanho permite. Ele não pode ser copiado, só movido, porque uma cópia perderia essa reserva. O `GridWalk` também a pede uma vez, quando é criado, e guarda nela a sua cópia do caminho.

## Testes

- **`Kit/GridRpg/Tests/PathFinderTest.cpp`** (`nexum_gridrpg_tests`): os exemplos do [plano da fatia 9](../../specs/0009-andar/plan.md#comportamento-a-busca-do-caminho) que cabem numa busca só; um mapa desenhado para cada regra da busca, em que o caminho muda se ela se perder; os limites; as recusas, com o motivo; e as regras incompletas.
- **`Kit/GridRpg/Tests/PathFinderAllocationTest.cpp`** (`nexum_gridrpg_allocation_tests`): a busca que abre todas as células de uma grade, o caminho que passa por ela inteira e uma recusa, sem pedir memória.
- **`Kit/GridRpg/Tests/GridWalkTest.cpp`** (`nexum_gridrpg_tests`): a célula, a posição e a direção tick a tick, com a sobra entre dois passos e entre dois caminhos, e cada regra acima. Os lugares esperados vêm de um roteiro à parte. Os números não são os do MU, que ficam nos testes do módulo dele.
- **`Kit/GridRpg/Tests/GridWalkAllocationTest.cpp`** (`nexum_gridrpg_allocation_tests`): o maior caminho andado até o fim, uma troca no meio de um passo, uma parada e uma recusa, sem pedir memória.
- **`tests/architecture/OtherGame/OtherGameTest.cpp`** (`other_game_tests`): a mesma busca com os números de outro jogo.

## Itens provisórios

Nenhum. A previsão do andar entra nesta área ainda na [fatia 9](../../specs/0009-andar/plan.md#o-andar-no-kit).
