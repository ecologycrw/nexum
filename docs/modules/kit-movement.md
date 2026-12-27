# Módulo: Kit, Movement

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O andar numa grade, célula por célula: a busca de um caminho entre duas células (o A\*), quem anda por ele, tick a tick, e a previsão, que é o personagem do jogador andando antes de o servidor responder. A área **não** sabe quanto custa ou quanto mede um passo, o que bloqueia, até onde procurar, a velocidade de ninguém, quanto esperar por uma resposta nem o que é um pacote: tudo isso chega do jogo, como dados.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Movement` |

Cabeçalhos públicos em `Kit/GridRpg/Public/Nexum/GridRpg/Movement/`: `PathFinder.hpp`, `GridWalk.hpp` e `PredictedWalk.hpp`. A área usa só a [Grid](kit-grid.md) (o `Kit/GridRpg/areas.txt`).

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
- **`CellsAhead`:** as células do caminho cujo passo ainda não começou.
- **`PointBetweenTicks`:** o ponto a desenhar entre dois ticks, contado em células: a célula (x, y) fica no ponto (x, y). É a única conta com fração, e nada aqui a recebe de volta. Num eixo em que a pessoa não se moveu, o número é exato em qualquer parte do tick: um desenho que o arredonda não treme.

As regras do andar:

- **a célula muda no começo do passo,** e a posição desliza até ela. O `Cell` é a célula para as regras do jogo, e é dela que sai um caminho novo;
- **a sobra passa para o passo seguinte,** também quando ele é de outro caminho, se esse caminho chegar antes do próximo `Advance`. Um tick inteiro parado gasta a sobra: quem estava parado sempre começa do zero;
- **um caminho novo no meio de um passo** espera o passo acabar, no tempo dele, e recebe a sobra. O `Stop` também deixa o passo acabar;
- **o `Place` põe a pessoa numa célula na hora,** parada, sem o caminho, a sobra nem a direção. A posição do tick anterior também muda, para o desenho não deslizar;
- **o `SkipTo` põe a pessoa numa célula de onde o próximo caminho sai.** Se o caminho que ela já anda passa por essa célula, ela vai para o começo do passo que chega lá, e não salta uma célula inteira. Senão, é um `Place`. Quem já está nela não muda;
- **um avanço maior que um passo** termina quantos passos couberem no tick;
- **um caminho recusado não muda nada.** O `FollowOutcome` diz por quê: não tem nenhum passo (está vazio ou só tem uma célula), tem mais células que o espaço reservado, não sai da célula de quem anda ou pula uma célula;
- **a direção** é a do passo, ou a do último passo de quem parou. Antes do primeiro, desde que a pessoa foi criada ou posta numa célula, não há direção: o jogo usa a que ele conhece;
- **o `StepsBegun` conta os passos** que a pessoa começou desde que foi criada, ou seja, quantas células ela andou. Uma célula em que ela foi posta não conta. Os passos que o `SkipTo` pula contam, porque ela os andou na outra rodada.

O jogo chama o `Advance` em todo tick, também para quem está parado. Sem isso, a posição do tick anterior fica velha, e o desenho repete o fim do último passo.

### A previsão

- **`PredictedWalk`:** o andar do personagem do jogador, com os pedidos que ainda esperam resposta. Ele tem um `GridWalk` dentro, que o `Walk` mostra. O `Ask` começa a andar na hora e guarda o pedido.
- **`PredictionLimits`:** os números do jogo: quantos pedidos podem esperar ao mesmo tempo, por quantos ticks, quantas células tem o maior pedido e quantas tem o maior caminho. O `AreComplete` diz se eles servem.
- **`ServerWalk`:** um andar que o servidor contou, da origem ao destino. O jogo o entrega ao `Answer`, que diz o que ele é (`AnswerOutcome`).
- **`RequestCounts`:** quantos pedidos saíram e como cada um terminou. Quem ainda espera, ou esperava quando a sessão caiu, só conta como pedido.

| O que o servidor conta | O que o jogo chama | O que acontece |
|---|---|---|
| o andar inteiro que foi pedido | `Answer`, que diz `Confirmed` | nada muda no andar |
| um destino menor, no meio do caminho pedido | `Answer`, que diz `Shortened` | o andar termina nele, sem saltar. Quem já passou volta pelas mesmas células. A ordem do jogo acaba |
| a resposta de um pedido que outro já trocou, também com um destino menor | `Answer`, que diz `Confirmed` | o caminho novo não muda |
| um andar que não combina com nenhum pedido | `Answer`, que diz `Unasked` e não muda nada; o jogo procura o caminho e chama o `Obey` | o personagem vai na hora para a origem, sem saltar se já estiver nela, e anda até o destino. Sem um caminho que sirva, vai direto ao destino |
| uma posição corrigida | `Place` | o personagem vai para lá na hora |
| nada, por tempo demais | o `Advance` diz `GaveUp` | o personagem volta na hora para a última célula confirmada |

As regras da previsão:

- **a busca é de quem chama.** Só um caso pede um caminho novo, o do andar sem pedido, e quem tem a grade, a ocupação e a regra é o jogo. A volta de um andar encurtado não pede busca: são as células do próprio pedido;
- **as respostas chegam na ordem dos pedidos,** e o servidor pode pular um. Por isso, um andar é a resposta do primeiro pedido que combina: o que tem a mesma origem e passa pelo destino. Os que vieram antes dele ficam sem resposta. Quando dois combinam, vale o primeiro, também se o segundo combinar melhor;
- **só o último pedido é o caminho de agora.** Um pedido novo troca o caminho, e os anteriores só esperam a resposta deles;
- **o `Obey`, o `Place` e o tempo esgotado acabam com todos os pedidos que esperam.** Uma resposta que chegue depois é um andar sem pedido, e o personagem obedece a ele;
- **a última célula confirmada** é o destino do último andar que o servidor contou, ou a célula da última correção. Um pedido que o servidor ignora não para o andar anterior dele;
- **o tempo é contado em ticks,** desde o tick de cada pedido, e o pedido mais antigo decide. Uma resposta que chega no tick em que o prazo acaba, antes do `Advance`, ainda vale;
- **o próximo trecho de um caminho longo** só pode sair quando o `IsSettled` diz que sim: o personagem parou no fim, nenhum pedido espera e o servidor já o tem ali. Um clique novo no meio do caminho não espera por isso, só pelo limite de pedidos, que o `MayAsk` diz;
- **uma resposta que atrasa** diz que o servidor começou a andar atrasado, então ele pode ainda estar no meio do caminho quando o personagem chega ao fim. O `IsServerBehind` diz isso, para quem está parado. Desde a resposta, conta-se o que o servidor tem para andar até começar o último passo, porque aí a célula dele já é a do fim. Um pedido feito antes disso começaria longe de onde o servidor tem o personagem, e ele o corrigiria: foi o que o OpenMU de verdade fez no ensaio dos 30 minutos, com um pedido atrasado em cerca de 1,8 segundo (T24 da fatia 9). Ninguém sabe se atrasou o pedido ou a resposta, então a conta supõe que foi o pedido. Mesmo assim, ela não é exata: o servidor ainda pode levar até um passo a mais, uma diferença que cabe na tolerância que ele dá a quem anda. Quando o servidor diz onde o personagem está, ou quando a sessão cai, não há mais o que esperar;
- **o `Stop`** é o da sessão que cai: o passo começado termina, e nenhum pedido espera mais;
- **o `Repeat`** é o do replay: ele pede de novo um caminho que já foi andado em outra sessão, mais ou menos no tick em que saiu lá. Um tick a mais ou a menos pode deixar a pessoa em outra célula, ou com pedidos que lá já tinham desistido. Por isso, ele a põe na primeira célula do caminho (`SkipTo`), e os pedidos anteriores continuam esperando a resposta deles. Sem lugar para mais um, os que esperam ficam sem resposta, porque na outra sessão havia lugar. Só o tamanho do caminho é recusado antes de mudar alguma coisa.

A cada tick, a ordem é: o que o servidor contou, os pedidos e o `Advance`. Assim, um trecho pedido no tick seguinte à chegada recebe a sobra do anterior, e o caminho leva os mesmos ticks de um só.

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

```cpp
PredictedWalk hero(cell, kLengths, kLimits); // uma vez, na entrada no mundo
// Em cada tick: primeiro, o que o servidor contou,
const ServerWalk told{.from = origin, .to = target};
if (hero.Answer(told) == AnswerOutcome::Unasked) {
    hero.Obey(told, finder.Find(grid, occupancy, queryFor(told)).cells);
}
// depois, os pedidos,
if (hero.MayAsk() && hero.Ask(path.cells) == AskOutcome::Asked) {
    // o jogo manda o pedido ao servidor
}
// e, no fim, o passo.
if (hero.Advance(kPerTick) == TickOutcome::GaveUp) {
    // o jogo avisa que o servidor não respondeu
}
```

## Fontes da central

A ordem da busca vem da spec do protocolo do M2 (`docs/specs/protocolo/protocolo-106-3-m2.md`, §8.2) e do achado que a detalha (`knowledge/gameplay/2026-11-22-astar-do-cliente-e-checagens-do-servidor.md`), base `c405ae907`. Os números do original não estão no kit: eles são do módulo MU.

O ritmo dos passos vem da [spec de referência, I.13.8](../referencia/especificacao-engine-propria-caminho-b.md), e a célula que muda no começo do passo e o caminho novo que espera o passo acabar, do `Walker.cs` do OpenMU (MIT), base `b53c704c6`. Nenhum código dele foi copiado.

O que o servidor responde a cada pedido vem da mesma spec do protocolo (§8 e §8.2) e do `PlayerMovement.cs` do OpenMU, na mesma base: a resposta parte da origem do pedido, um destino menor é uma célula do caminho pedido, e um pedido ignorado não para o andar anterior. O prazo e a volta à última célula confirmada são regras do Nexum ([plano da fatia 9](../../specs/0009-andar/plan.md#o-andar-no-módulo-mu)).

## Invariantes relevantes

- **INV-01 e INV-07:** o caminho é uma previsão do cliente, e quem decide é o servidor: tudo o que ele conta vale na hora, também quando ninguém pediu. A conta só tem números inteiros e nenhum sorteio: a mesma pergunta dá sempre o mesmo caminho, e o mesmo caminho nos mesmos ticks dá sempre os mesmos lugares.
- **INV-03:** os custos, a estimativa, a ordem, os limites, a regra, o tamanho dos passos, o avanço de cada tick e os limites da previsão vêm do jogo. O que uma mensagem quer dizer também: aqui só chegam células.
- **INV-04 e INV-05:** o andar só muda no tick, pelo `Advance`, pelo `Place`, pelo `SkipTo` e, na previsão, pelo `Obey` e pelo `Repeat`. O prazo de um pedido é contado em ticks, sem nenhum relógio. O desenho recebe um ponto calculado e não tem como devolvê-lo.
- **INV-12:** uma origem ou um alvo fora da grade, e uma grade ou uma ocupação de outro tamanho, são recusados antes de qualquer leitura.
- **INV-13:** a memória é pedida uma vez, quando o `PathFinder` é criado, para a maior busca que o tamanho permite. Ele não pode ser copiado, só movido, porque uma cópia perderia essa reserva. O `GridWalk` também a pede uma vez, quando é criado, e guarda nela a sua cópia do caminho. O `PredictedWalk` faz o mesmo com as células de cada pedido que espera.

## Testes

- **`Kit/GridRpg/Tests/PathFinderTest.cpp`** (`nexum_gridrpg_tests`): os caminhos num campo aberto e em volta de paredes e de pessoas; um mapa desenhado para cada regra e para cada número da busca, em que o caminho muda se ele se perder; os limites; as recusas, com o motivo; e as regras incompletas. Os números são só dos testes (`PathBoard.hpp`), e os caminhos vêm de um roteiro à parte, escrito só da descrição: com os números do MU, um deles fixado no kit passaria sem ninguém ver. Os exemplos do [plano da fatia 9](../../specs/0009-andar/plan.md#comportamento-a-busca-do-caminho) ficam em [MU: Rules](mu-rules.md#testes).
- **`Kit/GridRpg/Tests/PathFinderAllocationTest.cpp`** (`nexum_gridrpg_allocation_tests`): a busca que abre todas as células de uma grade, o caminho que passa por ela inteira e uma recusa, sem pedir memória.
- **`Kit/GridRpg/Tests/GridWalkTest.cpp`** (`nexum_gridrpg_tests`): a célula, a posição e a direção tick a tick, com a sobra entre dois passos e entre dois caminhos, e cada regra acima. Os lugares esperados vêm de um roteiro à parte, menos os do `SkipTo`, contados à mão. Os números não são os do MU, que ficam nos testes do módulo dele.
- **`Kit/GridRpg/Tests/GridWalkAllocationTest.cpp`** (`nexum_gridrpg_allocation_tests`): o maior caminho andado até o fim, uma troca no meio de um passo, uma parada e uma recusa, sem pedir memória.
- **`Kit/GridRpg/Tests/PredictedWalkTest.cpp`** (`nexum_gridrpg_tests`): cada linha da tabela da previsão, com o lugar em cada tick, as duas ordens entre a resposta e o fim do trecho, dois pedidos que combinam com a mesma resposta e cada regra acima. Os lugares esperados vêm de um roteiro à parte, escrito só da tabela, menos os do `Repeat` e os da espera por um servidor atrasado, contados à mão.
- **`Kit/GridRpg/Tests/PredictedWalkAllocationTest.cpp`** (`nexum_gridrpg_allocation_tests`): tudo o que pode acontecer com um pedido, com os maiores caminhos, sem pedir memória.
- **`tests/architecture/OtherGame/OtherGameTest.cpp`** (`other_game_tests`): a mesma busca com os números de outro jogo.

## Itens provisórios

- [TD-0084](../TECH_DEBT.md): um pedido novo no meio do caminho não espera um servidor atrasado, porque o `IsServerBehind` só vale para quem está parado. O momento do passo em que ele sai é do jogo ([MU: Rules](mu-rules.md#conceitos)).
