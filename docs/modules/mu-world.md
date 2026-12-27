# Módulo: MU, World

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

Os eventos neutros do mundo e o que o cliente sabe do mundo, montado só com eles: o herói, os objetos na visão, o inventário e as mudanças do terreno. Os eventos são o contrato estável entre o protocolo e os sistemas do jogo. A visão não conhece pacote nem rede, e nunca adivinha: um evento é a verdade (INV-01).

Desde a fatia 8, também o que os atributos das células de um mapa significam no MU, as duas regras de andar (a do cliente e a do servidor), o número da pasta de cada mapa e as oito direções. Desde a fatia 9, o comando de andar, que faz o caminho contrário ao dos eventos: do jogo para o servidor.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/World` |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/World/`.

## Conceitos

- **Os eventos** (`WorldEvent.hpp`, com a `Cell`, a célula como o servidor a diz, e o `GridCellOf`, que a dá como o kit a usa): valores simples, de tamanho fixo, como `HeroLoaded`, `ObjectEntered`, `HeroStatsChanged` e os de saída da visão, de andar e de posição corrigida. A tradução os monta a partir dos pacotes, ao vivo e no replay, com as mesmas mensagens ([MU: Recording](mu-recording.md)).
- **`EventQueue`** (`EventQueue.hpp`): os eventos que esperam o tick, cada um com a época da sua mensagem (`SessionEpoch`, de `Mu/Session/SessionEpoch.hpp`). O espaço é reservado uma vez. Se passar do espaço, a fila cresce em vez de descartar, porque a ordem importa. O `Drain` entrega cada evento com a época, na ordem. A visão não sabe de época.
- **`WorldView`** (`WorldView.hpp`): aplica os eventos um a um, dentro do tick. Hoje é uma tabela por id, sem entidades, porque o jogo ainda não desenha o mundo: só a ferramenta do mapa mostra os objetos. Ela é só o que o servidor disse: a célula em que cada um está agora, no meio de um andar, fica fora dela ([MU: Online](mu-online.md#conceitos)). O espaço dos objetos (`kReservedObjects`) é reservado uma vez; se passar dele, a tabela cresce, com um aviso. Um id desconhecido é ignorado e registrado. Cada mudança vira uma linha na categoria `world`, como "the NPC or monster of type 257 (0x0212) came into view at (130, 128)", montada no lugar, sem pedir memória.
- **Os atributos de uma célula** (`MapAttributes.hpp`): os oito bits, com o nome de cada um. O arquivo de um mapa só traz os de `0x01` a `0x40`.
- **As duas regras de andar** (`kClientWalkRule` e `kServerWalkRule`, no mesmo cabeçalho): dados para a grade do kit ([Kit: Grid](kit-grid.md)), que compara e conta. As duas bloqueiam a partir do valor 2. O servidor olha o valor inteiro, então só aceita 0 e 1. O cliente ignora a ação, a altura especial, a câmera alta e a marca de personagem gravada no arquivo, que ele apaga a cada quadro. Toda célula que o servidor aceita, o cliente também aceita; o contrário não vale, e nessas o servidor recusaria o passo: o `OnlyClientWalks` diz se um valor é assim.
- **A pasta de um mapa** (`MapFolderOf`, em `MapFolders.hpp`): do número do mapa no servidor para o N da pasta `World{N}`: o mapa + 1, menos nos mapas que dividem a pasta de outro. Os números das grades de atributos no cache saem dela ([MU: Assets](mu-assets.md)).
- **As direções** (`Directions.hpp`): para que célula vizinha vai cada um dos oito números, de 0 a 7. O mesmo número diz um passo do andar e para onde um objeto está virado. O `StepOf` não dá nada para um número de fora da tabela. O `DirectionOf` faz o contrário: dá o número de um passo, ou nada para um que não vai a uma vizinha. A ferramenta do mapa ([MU: MapTool](mu-maptool.md)) e o comando de andar usam a mesma tabela.
- **O comando de andar** (`WalkCommand`, em `WalkCommand.hpp`): a célula de origem e a direção de cada passo, de 1 a 15, num valor de tamanho fixo, sem nada de pacote ([ADR 0055](../adr/0055-comandos-no-contrato-e-mucap-2.md)). O `WalkCommand::Through` o faz das células do caminho, da origem à última, e recusa com o motivo o que um pedido não consegue levar: um caminho sem passos ou com mais de 15, uma célula fora de 0 a 255 e um passo para uma célula que não é vizinha. O `WalkCommand::Along` o faz da origem e das direções, como uma gravação as guarda ([MU: Recording](mu-recording.md)): ele monta as células e passa pelo `Through`, com as mesmas recusas e mais uma, a de um número que não é uma direção. Não há outro jeito de fazer um, então um comando que existe sempre vira um pacote. O `CellsIn` faz o contrário: escreve as células do andar num espaço de quem chama, para o replay o encenar.

## Como usar

No começo de cada tick, o `OnlineClient` chama o `Drain` da fila e entrega cada evento ao `WorldView::Apply` ([MU: Online](mu-online.md)). Um evento de uma época mais velha que a atual do servidor é descartado e contado antes, sem chegar à visão. O resumo do fim da sessão conta os objetos da visão (`WorldView::Objects`), e o Inspetor da ferramenta do mapa mostra um deles ([MU: MapTool](mu-maptool.md)). A impressão do estado da gravação e do replay (`StateDigestOf`, do [MU: Recording](mu-recording.md)) lê a visão inteira: o herói, os objetos, o inventário e as duas contagens (`TerrainChanges` e `IgnoredEvents`). Por isso, um campo novo na visão pede uma versão nova da impressão, e não só um valor novo nos testes. Num campo novo de uma struct, o código não compila até a impressão tratá-lo; uma contagem nova na própria `WorldView` compila, e quem confere é a revisão ([MU: Recording](mu-recording.md#um-campo-novo-na-visão-do-mundo)).

Para saber se dá para andar numa célula, passe uma das regras à grade do kit: `grid.IsWalkable(cell, kServerWalkRule)`, ou `CountWalkable`, que o relatório do [muimport](muimport.md) usa. A busca do caminho usa a do servidor ([MU: Rules](mu-rules.md)). O módulo MU nunca escreve a comparação de novo.

## Fontes da central

Os eventos seguem a IV.14.4 da spec de referência. O que cada evento carrega vem dos pacotes descritos na spec de protocolo, §6.11, §6.12 e §8, pela [tradução](mu-translate.md). O herói se vê sempre com o id `0x0200` (§6.5).

Os atributos, as regras, as pastas e as direções vêm da central (base `c405ae907` do cliente e `b53c704c6` do servidor), como no [plano da fatia 8](../../specs/0008-mapa-em-2d/plan.md#fontes-da-central-usadas):

| Comportamento | Fonte na central |
|---|---|
| Os bits e o nome de cada um, e a marca de personagem apagada a cada quadro | `docs/specs/formatos/atributos-de-terreno-att.md` ("Estrutura") |
| Como cada lado decide se dá para andar | a mesma spec (seção 5) e `docs/specs/protocolo/protocolo-106-3-m2.md` (§8.2, "O que o servidor confere" e a linha "Bloqueio") |
| A pasta de cada mapa | `docs/specs/formatos/heightmap-ozb.md` ("Visão geral", "A pasta de cada mapa") |
| A tabela das direções e o limite de 15 passos de um pedido | `docs/specs/protocolo/protocolo-106-3-m2.md` (§8 e §8.1) |

## Invariantes relevantes

- **INV-01:** a visão só aplica o que o servidor disse.
- **INV-03:** o significado dos bits, as duas regras, as pastas e as direções ficam aqui. O kit só recebe dois números por regra.
- **INV-09:** os eventos são aplicados um a um, na ordem de chegada, dentro do tick.
- **INV-12:** um caminho que um pedido não leva é recusado antes de virar um comando.
- **INV-13:** aplicar um evento não pede memória, enquanto o espaço reservado durar. Fazer um comando também não: só uma recusa monta o texto dela.

## Testes

Em `Games/MuOnline/Tests/WorldViewTest.cpp` (`muonline_tests`), só com eventos (os do `WorldEvents.hpp`, que os testes da ferramenta do mapa também usam), sem rede: a entrada e a saída da visão, o andar, a correção, os stats, o inventário, o terreno, o id desconhecido e a fila de eventos, com a época de cada um. Em `MapAttributesTest.cpp`, cada bit, as duas regras nos valores da tabela do plano da fatia 8 e nos 256 valores possíveis, e os valores da tabela em que só o cliente anda; em `MapFoldersTest.cpp`, cada mapa que divide uma pasta e os vizinhos deles; em `DirectionsTest.cpp`, cada direção da tabela, os números que não são uma, quatro caminhos da central, de célula em célula, e o número de cada passo; em `WalkCommandTest.cpp`, o comando de um caminho, o da origem e das direções, as células de volta e cada recusa, com o motivo.

## Itens provisórios

- [TD-0029](../TECH_DEBT.md): a visão é uma tabela por id no módulo MU, sem entidades; no M4, os objetos viram entidades do `Engine/World`.
