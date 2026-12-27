# Módulo: MU, Rules

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

As regras do jogo do lado do cliente. Hoje, só as do andar: os números do original, o caminho de um clique, a ordem do jogador de ir até uma célula, dividida em pedidos ao servidor, e o andar dos outros jogadores e dos monstros na visão. As contas são do kit ([Kit: Movement](kit-movement.md)), que não conhece o MU: aqui ficam os números e as escolhas. A área **não** sabe o que é um pacote, um clique na tela nem um evento do mundo: recebe e devolve células.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Rules` |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Rules/`: `WalkNumbers.hpp`, `ClickPath.hpp`, `HeroWalk.hpp` e `WalksInView.hpp`. Das áreas do módulo, usa só a [World](mu-world.md) (o `Games/MuOnline/areas.txt`), pela regra de andar do servidor, pela zona segura, pelo tamanho de um comando e pelo id de um objeto.

## Conceitos

- **Os números** (`WalkNumbers.hpp`): os custos, a estimativa, a ordem das vizinhas, os limites das duas buscas, os 13 passos de um pedido, o tamanho dos passos e o que se anda num tick, cada um com a fonte ao lado. Os limites da previsão (4 pedidos sem resposta e 10 segundos de espera) são regras do Nexum.
- **`WalkGround`** (`ClickPath.hpp`): o mapa onde todos andam: a grade, quem está em cada célula e a busca, sempre do mesmo tamanho. É criado uma vez, quando a grade do mapa chega, porque pede a memória ali. Quem o tem apaga e marca as pessoas a cada tick, sem o personagem.
- **`FindClickPath`:** o caminho de um clique, com as duas buscas do original:
  - a primeira vai até o alvo e examina até 500 células. Paredes e pessoas bloqueiam;
  - se ela não achar um caminho, a segunda examina até 50 e para na célula mais próxima do alvo. Se a origem ou o alvo estiver na zona segura e não houver ninguém no alvo, as pessoas deixam de bloquear.
- **`FindWholePath`:** só a primeira busca. É a de um andar que o servidor contou, que precisa terminar onde ele disse. A `FindWholePathThroughPeople` é a mesma, sem parar nas pessoas: o servidor não confere quem está no caminho.
- **`HeroWalk`:** a ordem de ir até uma célula, por cima da previsão do kit. O `GoTo` dá a ordem, e o `NextRequest`, chamado uma vez por tick, devolve as células do pedido a mandar agora, ou nenhuma. O personagem já começa a andar por elas. Num replay, o `Repeat` toma o lugar dos dois: ele recebe as células de um comando da gravação.
- **`WalksInView`:** o andar de cada um dos outros na visão, pelo id dele. O `Obey` recebe a origem e o destino que o servidor disse, o `Place`, a célula em que ele o pôs, e o `Leave`, a saída da visão. O `Advance` anda um tick de todos, e o `MarkOn` marca a célula em que cada um está agora. O `WalkOf` mostra o andar de um deles, ou nada, se ele não está ali.

**A regra das células é a do servidor** em todas as buscas ([ADR 0056](../adr/0056-andar-do-personagem.md)): o caminho desvia de uma célula em que só o cliente original andaria.

As regras da ordem:

- **um pedido tem até 13 passos** e parte da célula em que o personagem está, também no meio de um passo. Um caminho maior é guardado inteiro e pedido em trechos (o `CellsToAsk` diz o que falta pedir);
- **o primeiro pedido de uma ordem nova, no meio de outro caminho,** sai na segunda metade do passo em que o personagem está. Ele espera mais só se já houver 4 pedidos sem resposta. Na primeira metade, o servidor pode ainda não ter dado esse passo: ele adota a célula do pedido, começa o caminho novo sem esperar o tempo do passo, fica à frente e corrige a volta seguinte. Foi o que o OpenMU de verdade fez com dois cliques a cerca de 0,4 segundo um do outro (revisão da fatia 9). O personagem só vira no fim do passo de qualquer jeito, então a espera não aparece nele;
- **qualquer outro pedido,** também o primeiro de quem está parado, espera o personagem parar no fim do anterior e o servidor responder;
- **depois de uma resposta atrasada,** quem está parado espera também o servidor ter tido tempo de chegar ao fim do anterior ([Kit: Movement](kit-movement.md#a-previsão)). Com a resposta no tempo normal, de um tick, ninguém espera: a folga é de cerca de um passo. No meio do caminho, um clique não espera um servidor atrasado ([TD-0084](../TECH_DEBT.md));
- **o personagem continua sozinho:** no fim de um caminho que não chegou ao alvo, ele procura outro. A ordem acaba quando não há caminho: ele chegou, ou nenhuma célula fica mais perto. Isso sempre acaba, porque a segunda busca só aceita uma célula mais próxima que a de partida;
- **sem um caminho no meio de outro andar,** a ordem espera e procura de novo no tick seguinte, de onde o personagem estiver. É o caso de um clique na própria célula, com ele andando: ele volta para ela;
- **a ordem acaba** quando o servidor encurta o andar, conta um andar que ninguém pediu ou corrige a posição, e quando ele não responde a tempo;
- **uma ordem que ainda não pediu nada não acaba nesses casos.** Ela é mais nova que a resposta do servidor, e sai de onde ele pôs o personagem. Só o fim da sessão (`Stop`) acaba com ela também;
- **um pedido repetido** (`Repeat`), que vem de uma gravação, é andado sem buscar o caminho e sem precisar do mapa, e espera a resposta como os outros. Ele aceita o maior comando que existe, de 15 passos, e acaba com qualquer ordem. Se um tick a mais ou a menos deixou o personagem em outra célula, ele vai na hora para a primeira do pedido ([Kit: Movement](kit-movement.md#a-previsão));
- **um andar que ninguém pediu** segue o caminho da `FindWholePath`. Sem um caminho, ou sem o mapa, o personagem vai direto ao destino.

As regras do andar dos outros:

- **da origem ao destino que o servidor disse,** no mesmo ritmo do personagem. O servidor não diz o caminho, então cada cliente procura o seu, e ele pode ser outro. O original usa só o destino, e não a origem;
- **um andar novo no meio de outro** parte da origem que o servidor disse. Se quem anda já está nela, acaba o passo antes. Se ela está à frente no caminho, ele vai para o começo do passo que chega lá. Em qualquer outra célula, vai para ela na hora, e a marca dá um pulo ([TD-0085](../TECH_DEBT.md));
- **o caminho desvia das paredes e das pessoas,** mas ninguém é obstáculo para si mesmo, mesmo com a marca do tick anterior à frente. O personagem do jogador não está entre as pessoas;
- **se as pessoas não deixam outro caminho,** como com alguém parado no destino, ele passa por elas, passo a passo: no servidor, duas pessoas podem estar na mesma célula;
- **ele vai direto ao destino** quando não dá para saber o caminho: sem o mapa, com uma célula fora dele, com as paredes fechando tudo ou quando todo caminho passa de 32 passos (`kMostPathCellsOfOthers`). O servidor anda no máximo 16 de uma vez, e quem desse uma volta maior que o dobro chegaria muito depois dele;
- **um caminho novo sempre espera o passo acabar.** No servidor, o de um monstro começa na hora. A diferença é menor que um passo e some no andar seguinte ([TD-0080](../TECH_DEBT.md)).

O original pede 13 passos, anda 14 e para no fim do primeiro caminho. Aqui, só se anda o que foi pedido, e o personagem continua. As duas diferenças, e a regra das células, são de propósito ([ADR 0056](../adr/0056-andar-do-personagem.md)).

## Como usar

```cpp
WalkGround ground(grid);  // uma vez, com a grade do mapa do personagem
HeroWalk hero(cell);      // uma vez, na entrada no mundo

hero.GoTo(clicked); // um clique, a qualquer momento

// Em cada tick: o que o servidor contou,
hero.Obey({.from = origin, .to = target}, &ground);
// o pedido,
if (const auto request = hero.NextRequest(&ground); !request.empty()) {
    // as células viram um comando neutro (WalkCommand::Through), que o jogo dá ao servidor
}
// o passo,
if (hero.Advance() == TickOutcome::GaveUp) {
    // o jogo avisa que o servidor não respondeu
}
// e quem está em cada célula.
ground.people.Clear();
```

Os outros entram nos mesmos lugares do tick:

```cpp
WalksInView others(world::kReservedObjects); // uma vez

others.Obey(id, {.from = origin, .to = target}, &ground); // o que o servidor contou
others.Advance();                                         // os passos
ground.people.Clear();
others.MarkOn(ground.people);                             // e quem está em cada célula
```

O mapa pode ser nulo (`nullptr`) enquanto o jogo não o tem: nenhuma ordem sai. Ele não muda no meio de uma ordem. No jogo, quem faz tudo isso é o tick do cliente online ([MU: Online](mu-online.md#conceitos)).

## Fontes da central

Base: o cliente `c405ae907` e o servidor `b53c704c6`, como no [plano da fatia 9](../../specs/0009-andar/plan.md#fontes-da-central-usadas).

| Comportamento | Fonte na central |
|---|---|
| Os números da busca, as duas tentativas e os 13 passos | `docs/specs/protocolo/protocolo-106-3-m2.md`, §8.2 (a tabela e o `caminho_do_clique`), e `knowledge/gameplay/2026-11-22-astar-do-cliente-e-checagens-do-servidor.md` |
| O andar dos outros: uma mensagem com a origem e o destino, o caminho refeito no cliente e o servidor que não confere pessoas | a mesma spec, §8 (`ObjectWalkedExtended`) e §8.2 ("O servidor não confere"), e `knowledge/protocolo/2026-11-18-fluxo-de-sessao-cliente-servidor.md`, §6 |
| Quantos passos o servidor anda de uma vez | a mesma spec, §8 (15 pelo formato e 16 no servidor), e o `Monster.cs` do OpenMU (MIT) |
| A caminhada de 39 células em Lorencia | o mesmo achado, "Confirmado ao vivo em 2026-11-22" |
| O ritmo dos passos | a [spec de referência, I.13.8](../referencia/especificacao-engine-propria-caminho-b.md), e o `GetStepDelay` do `PlayerMovement.cs` do OpenMU (MIT) |

Nenhum código foi copiado.

## Invariantes relevantes

- **INV-01:** o personagem anda antes da resposta, mas obedece a tudo o que o servidor conta. Os outros só andam pelo que ele disse, e param onde ele disse.
- **INV-03:** os números e as escolhas do MU ficam aqui; o kit os recebe como dados.
- **INV-05 e INV-07:** o ritmo e a espera são contados em ticks, em números inteiros. A mesma ordem, com as mesmas respostas nos mesmos ticks, dá sempre os mesmos pedidos.
- **INV-12:** uma célula de fora do mapa, como origem ou como alvo, não tem caminho e nunca é lida.
- **INV-13:** a memória é pedida quando o `WalkGround`, o `HeroWalk` e o `WalksInView` são criados. O último já nasce com o lugar de cada pessoa, e só cresce se passar deles, como a visão do mundo.

## Testes

Em `Games/MuOnline/Tests/` (`muonline_tests`), com mapas feitos no código (`WalkTestMap.hpp`):

- **`WalkNumbersTest.cpp`:** cada número contra a tabela da central, escrita no teste à parte, e os ticks em que cada passo termina, os do plano;
- **`ClickPathTest.cpp`:** os exemplos do plano, com as duas buscas em seguida, a zona segura e as células em que só o cliente andaria;
- **`HeroWalkTest.cpp`:** os pedidos de uma ordem, a continuação e o que cada resposta do servidor faz com ela; a volta dos 30 minutos com um servidor que anda no próprio ritmo, com as regras do OpenMU para a origem de um pedido, e um em cada três pedidos chegando atrasado, também com alguém que clica assim que o personagem para, sem nenhuma correção; cliques sorteados no meio do caminho, com o mesmo servidor em dia; um personagem que repete os pedidos de outro, sem o mapa, com os dois no mesmo lugar em cada tick; e milhares de pedidos sorteados, em mapas sorteados e com um servidor que responde de todo jeito. Cada um tem até 13 passos, parte da célula do personagem e só pisa em células que o servidor aceita;
- **`WalksInViewTest.cpp`:** o exemplo do plano, com o lugar em cada tick, e cada regra do andar dos outros. Os caminhos esperados vêm de um roteiro à parte, escrito só da descrição.

A memória dos três no quadro, com cada resposta do servidor e mais de duzentas pessoas andando, é medida no `FrameAllocationTest.cpp` (`muonline_frame_allocation_tests`, `[0009-CA-17]`), descrito em [MU: Online](mu-online.md#testes).

Em `RealCacheTest.cpp` (`muonline_real_cache_tests`), a caminhada de 39 células sobre a grade de Lorencia do cache do dono, com os três pedidos que o cliente original mandou. Ela é pulada sem o cache ([guia do dev](../setup/DEV.md#o-teste-do-cache-real)).

## Itens provisórios

- [TD-0080](../TECH_DEBT.md): todos andam no ritmo básico, também os monstros.
- [TD-0084](../TECH_DEBT.md): um clique no meio do caminho não espera um servidor atrasado, e pode ser corrigido.
- [TD-0085](../TECH_DEBT.md): os outros vão na hora para a célula que o servidor diz, sem deslizar, e a marca deles pode dar pulos.
