# Módulo: Time

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O tempo da engine: o relógio monotônico, o laço de ticks fixos de 40 ms, os temporizadores de parede e de tick, e o diagnóstico do laço. O relógio de ticks não lê relógio nenhum: quem o usa entrega o tempo de cada quadro, e por isso ele é testado com tempos exatos. O módulo não depende do SDL.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_time` (`Nexum::Time`) | Engine | biblioteca; sem dependências, só o `std::chrono` |

Cabeçalhos públicos em `Engine/Time/Public/Nexum/Time/`.

## Conceitos

- **`Seconds`** (`Seconds.hpp`): o tempo de parede em segundos, com `double` ([ADR 0038](../adr/0038-convencoes-mao-direita-e-euler.md)). Por dentro, as somas usam nanossegundos inteiros, sempre arredondando, nunca cortando.
- **`MonotonicClock`** (`MonotonicClock.hpp`): lê o `std::chrono::steady_clock`, que nunca volta. O `Elapsed` dá o tempo desde o início, e o `Lap` dá o tempo desde a volta anterior, que é o tempo do quadro.
- **`TickClock`** (`TickClock.hpp`): o laço do [ADR 0005](../adr/0005-tick-fixo-de-25-hz.md).
  - `AdvanceFrame(tempo do quadro)` diz quantos ticks rodar e quanto tempo foi descartado.
  - No máximo 5 ticks por quadro (`kMaxTicksPerFrame`); o tempo acima disso é descartado e contado, nunca vira ticks depois.
  - `Alpha()` é o resto do acumulador dividido por 40 ms (`kTickDuration`), para o desenho ficar entre dois ticks.
  - `Pause` e `Resume`: pausado, não roda nenhum tick, o α fica parado e o tempo pausado é descartado. Essa é uma decisão da engine, não do original.
  - `RequestStep`: com a simulação pausada, roda exatamente um tick por pedido.
  - `UntilNextTick(tempo desde o quadro)` diz quanto falta para o próximo tick, entre zero e um tick. O laço que ninguém vê espera esse tempo antes do quadro seguinte e roda um tick por quadro, sem perder nenhum ([plano da fatia 1](../../specs/0001-rede-ate-o-mundo/plan.md), item 14). Pausado, conta um tick inteiro desde o último quadro, ou zero se há um pedido de passo esperando.
  - Um tempo negativo, que não é número ou infinito conta como zero.
- **`WallTimer`** (`WallTimer.hpp`): dispara a cada período de tempo de parede, também com a simulação pausada. Depois de uma parada longa, dispara uma vez só e continua no mesmo ritmo.
- **`TickTimer`** (`TickTimer.hpp`): dispara a cada N ticks e não sabe nada do tempo de parede.
- **`TickDiagnostics`** (`TickDiagnostics.hpp`): soma os quadros e os ticks e entrega o relatório (`TickReport`): ticks por segundo, ticks descartados, número de quadros, tempo médio, pior 1% e maior quadro, e o histograma do tempo de cada tick nas faixas até 1, 2, 4 e 8 ms e acima de 8 ms. Cada relatório cobre só o que veio depois do anterior, e nada pede memória.

## Como usar

A tela da fundação (`Games/MuOnline/Private/Foundation/FoundationScreen.cpp`) segue a ordem do quadro do III.4 da spec: relógios de parede, ticks e desenho com o α. Com a janela fora da tela, o `MuClient` (`Games/MuOnline/App/Private/FoundationApp.cpp`) espera o `UntilNextTick` no fim de cada quadro, e as ferramentas de autoria fazem o mesmo com o relógio delas. As três escrevem o relatório dos ticks no log a cada 5 segundos, com o `TickReports` (`Mu/Foundation/TickReports.hpp`), que roda os ticks do quadro e mede cada um. No fim, cada uma escreve também [o resumo de todos os quadros](#o-resumo-no-fim) e [o trabalho do processador neles](#o-trabalho-do-processador). O "outro jogo" dos testes de arquitetura (`tests/architecture/OtherGame/`) usa o mesmo relógio, sem nada do MU.

### O resumo no fim

Quando a janela fecha, o log ganha uma linha com todos os quadros, do primeiro ao último ([P-0071](../PROPOSALS.md)), para ninguém juntar os relatórios à mão:

```text
time: the whole run: 615 frames, mean frame 16.6 ms, worst 1% of the reports from 17.0 to 19.4 ms, longest frame 32.0 ms, 0.00 ticks dropped
```

- **O último pedaço conta em tudo.** Ele não chegou a 5 segundos e por isso não tem linha própria, mas entra na soma como mais um relatório.
- **A média** é a de todos os quadros (o tempo somado dividido pelos quadros), e não a média das médias.
- **O pior 1%** é a menor e a maior marca entre os relatórios, e não o pior 1% da sessão, que pediria o tempo de cada quadro guardado. Um último pedaço de poucos quadros pode dar uma das duas marcas.
- **O maior quadro** é o da sessão inteira, também o do começo, quando a janela ainda está abrindo.
- **Uma sessão com menos de 5 segundos** só tem o último pedaço, e as duas marcas do pior 1% são iguais. **Sem nenhum quadro,** a linha é "the whole run: no frames", sem tempos.
- **Uma vez só, em qualquer jeito de terminar:** quem pede a linha é o destrutor de cada janela (`FoundationApp`, `ViewerApp` e `MapApp`), que a plataforma chama uma vez, depois do último quadro. Por isso ela vem depois do resumo da sessão com o servidor e, na [ferramenta do mapa](mu-maptool.md), conta também os quadros desenhados depois que a sessão acabou. Um programa que o sistema derruba não a escreve. As capturas não têm janela e também não a escrevem.

A soma (`Mu/Foundation/RunTotals.hpp`) e o texto não pedem memória.

### O trabalho do processador

Logo depois do resumo, o log ganha uma segunda linha, com quanto o processador trabalhou em cada quadro ([TD-0024](../TECH_DEBT.md)). O tempo do quadro não diz isso: numa tela de 60 Hz, ele é sempre perto de 16,7 ms, e quase tudo é espera.

```text
time: the processor worked on 599 frames after the first, mean 1.7 ms, worst 1% 5.1 ms, longest 8.8 ms, without the wait for the screen
```

- **O que conta:** do começo do quadro até ele estar a caminho da placa, menos a espera pela tela, que o `WindowTarget::LastScreenWait` do [Render](render.md#conceitos) diz. Entram os painéis, a rede, as cargas, os ticks e o desenho. O trabalho da placa não entra, porque os dois andam ao mesmo tempo.
- **Só os quadros que a janela mostrou.** O primeiro fica fora, porque ele também abre a janela, e com ela minimizada não há quadro.
- **O pior 1%** aqui é o da sessão inteira, com a mesma conta do relatório, arredondado para cima ao próximo 0,1 ms. As cargas de um mapa entram nele: numa sessão curta, é delas que ele fala.
- **Sem nenhum quadro depois do primeiro,** a linha é "the processor worked on no frame after the first".

Quem mede é o `ProcessorTimes` (`Mu/Foundation/ProcessorTimes.hpp`), com um relógio monotônico próprio, e cada janela o usa nos dois pontos: na tela da fundação, o `FoundationApp`; nas ferramentas, a janela delas (`ToolWindow`). Ele não pede memória.

## Fontes da central

- O ritmo de 25 ticks por segundo vem do original: I.2 e D-05 da [spec de referência](../referencia/README.md).
- As regras do laço (até 5 ticks por quadro, o descarte, o α e os relógios de parede) são decisões da spec: D-05, III.4 e IV.2. A faixa de 8 ms do histograma vem da D-06.
- As fontes ficam registradas no [plano da fatia 0](../../specs/0000-fundacao/plan.md).

## Invariantes relevantes

- **INV-05:** tick fixo de 40 ms e relógios monotônicos. O teste de 10 minutos simulados prova o ritmo exato.
- **INV-13:** o diagnóstico, o relatório, o resumo no fim e a linha do processador não pedem memória.
- **INV-01:** o laço só move a apresentação; o servidor continua mandando.

## Testes

Em `Engine/Time/Tests/` (`nexum_time_tests`): `TickClockTest.cpp` (o teste de tempo da spec e os exemplos do plano), `TimersTest.cpp`, `TickDiagnosticsTest.cpp` e `MonotonicClockTest.cpp`.

Os do relatório e do resumo, com a etiqueta `[0009-CA-05]`, em `Games/MuOnline/Tests/`: `TickReportsTest.cpp` (a soma, com tempos escolhidos), `TickReportTextTest.cpp` (o texto), `WindowRunSummaryTest.cpp` e `MapSessionTest.cpp` (a linha uma vez só nas três janelas, em cada jeito de terminar, e a do processador logo depois) e `FrameAllocationTest.cpp` (a memória). A linha do processador, com a etiqueta `[0010-CA-24]`: em `ProcessorTimesTest.cpp`, as contas, com tempos escolhidos e com um relógio que anda; em `ToolWindowTest.cpp`, a espera pela tela fora dela, numa janela de verdade; e, nos dois das janelas, o começo de cada quadro. Os testes `muclient_*` com a mesma etiqueta, em `Games/MuOnline/App/CMakeLists.txt`, leem a linha no log do programa inteiro.

## Itens provisórios

Nenhum.
