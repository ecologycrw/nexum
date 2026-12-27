# Plano da fatia 9: O andar

## Resumo para o dono

Primeiro, os consertos e as regras que você já aceitou, para valerem durante a própria fatia. Depois, o andar de baixo para cima: a busca de caminho e os passos no Kit, as regras do MU, o comando que vai ao servidor e a gravação nova. Em seguida, a ferramenta do mapa, com o clique e a cena de prova para você aprovar. No fim, os 30 minutos no OpenMU local e a hora de fuzzing, que fecham o M2.

## Abordagem

As tarefas seguem esta ordem. Cada uma termina com o teste, o `verify` e um commit.

1. **A P-0072** (travas `scripts/dev.py`, `.claude/hooks/` e `tests/hooks/`): o comando para um alvo ou um teste só, e a guarda que recusa o jeito errado.
2. **A P-0062 e a P-0065** (travas `scripts/dev.py` e `scripts/checks/`): o aviso do parâmetro com o nome de um campo, com o nome trocado no `TextInputTest.cpp`, e a ordem das duas perguntas da `terms`.
3. **A P-0068:** o nome de cada caso escrito antes de ele começar.
4. **A P-0070** (trava `.claude/skills/fechar/`): o passo a passo do dono rodado antes.
5. **A P-0071:** o resumo dos tempos de quadro da sessão.
6. **A P-0063:** o código de erro do replay que falha ao fechar.
7. **A P-0022:** a trava da impressão do estado e o roteiro dos valores fixos.
8. **A camada de ocupação e a busca de caminho no Kit,** com o "outro jogo" (trava `tests/architecture/OtherGame/`).
9. **Os passos no Kit:** o ritmo, a célula e a posição entre duas células.
10. **A previsão no Kit:** os trechos pedidos, confirmados, encurtados e corrigidos.
11. **A área `Rules` do módulo MU:** os números do original, as duas buscas de um clique, a ordem de andar até uma célula e os trechos de até 13 passos. Entra a P-0067, com as linhas novas do `areas.txt`.
12. **O comando no contrato do servidor,** o pacote de andar e o ADR 0055.
13. **O andar no tick do cliente online,** com a grade do mapa do personagem, e o ADR 0056.
14. **O `.mucap` versão 2:** a escrita, a leitura, as recusas e as sementes do `muonline_recording`.
15. **Os comandos na gravação e no replay.**
16. **Os outros andando** passo a passo, com a mesma busca (TD-0074).
17. **As marcas em movimento** na ferramenta do mapa, com o traço da direção, no painel Mapa, no Em volta e no Inspetor.
18. **O clique com o botão direito,** o caminho, o destino e os avisos.
19. **O `--walk`** e o resumo do andar no fim da sessão.
20. **A memória do quadro** com todos andando.
21. **A cena de prova nova,** que para e espera o seu "sim" na imagem (trava `tests/visual/approved/`).
22. **O teste de integração no OpenMU local** e o roteiro que lê o log do servidor.
23. **A gravação de referência nova,** com uma caminhada.
24. **Os 30 minutos andando** (CA-20).
25. **A hora de fuzzing** dos 8 alvos (CA-21), depois de todo o código dos leitores. Se a revisão mudar um leitor, o alvo dele roda de novo.
26. **A documentação viva** (CA-22).

Depois, o `/revisar`, o `/fechar`, o seu teste e a `/retrospectiva`. Na retrospectiva, com o M2 fechado, a checagem `docs` passa a recusá-lo como destino, como foi com o M1 (trava `scripts/checks/`, decisão 9).

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `scripts/dev.py` (trava) | o `-Wshadow-all` só na análise estática (P-0062) e o comando para um alvo, um caso ou um rótulo do CTest (P-0072), com os testes em `scripts/checks/tests/test_dev.py` |
| `scripts/checks` (trava) | a `terms`, com a ordem certa das duas perguntas e o teste novo (P-0065); o teste dos valores do roteiro da P-0022 (T07); e os testes do roteiro que lê o log do servidor (T22) |
| `.claude/hooks/guard-bash.ps1` e `tests/hooks/` (travas) | as recusas novas, com os casos que passam e os que não passam (P-0072) |
| `.claude/skills/fechar/SKILL.md` (trava) | o passo do report (P-0070) |
| `CMakePresets.json` (trava, fora da decisão 9) | o limite de tempo de cada teste, de 300 para 600 s, só no build do Windows com os sanitizers (T16, P-0077) |
| `.github/workflows/ci.yml` (trava, fora da decisão 9) | uma frase de um comentário, que dizia que a hora de fuzzing ainda faltava (T26) |
| `nexum_test_main`, `nexum_test_main_tests`, `nexum_unfinished_case_program` (novo, desde a T03) | o filtro do `--case`, lido da variável `NEXUM_TEST_CASE`, porque o CTest não passa argumentos aos programas (P-0072, desde a T01), com o teste `nexum_test_main_takes_the_filter_of_the_environment`; e o nome do caso escrito antes de ele começar (P-0068), com o programa que não chega ao fim, à parte porque ele nunca roda sozinho, e o roteiro `tests/support/CheckUnfinishedCase.cmake`, que o roda nos testes `nexum_test_main_names_the_case_that_stopped` e `nexum_test_main_names_the_case_that_crashed` |
| `nexum_platform_tests` | o nome trocado no `TextInputTest.cpp` (P-0062) |
| `nexum_gridrpg`, `nexum_gridrpg_tests` | na área `Grid`, a camada de ocupação, que conta quantos há em cada célula (T16), e o cabeçalho comum das células (T08); na área nova `Movement`, a busca, os passos e a previsão, com o ponto entre dois ticks exato num eixo em que ninguém se moveu (T17) e a conta dos passos que cada um começou, para o resumo do andar (T19) |
| `nexum_gridrpg_allocation_tests` (novo) | a busca, os passos e a previsão (T10) sem pedir memória |
| `other_game`, `other_game_tests` (trava) | a mesma busca com outros custos e outra regra |
| `MuOnline` | `Mu/World` (o comando de andar e o número da direção de um passo); a área nova `Mu/Rules`; `Mu/Translate` (o pacote de andar); `Mu/Session` (o envio de uma mensagem do jogo, só no mundo, desde a T12); `Mu/Online` (o contrato, o servidor ao vivo, o replay e o tick e, desde a T18, a pergunta se uma ordem seria aceita e a conta das correções, desde a T19, a linha do resumo do andar e, desde a T22, a ordem que espera o servidor mostrar o personagem no mapa); `Mu/Recording` (a versão 2 e a trava da impressão); `Mu/Foundation` (o resumo dos tempos); e, só no build de desenvolvimento, `Mu/MapTool`, que na T18 ganhou o `HeroOrders`, com a ordem do clique, o caminho, o destino e os motivos, na T19, o `WalkRound`, com a volta do `--walk`, e, na T21, um cliente online na cena de prova, com um servidor que diz os eventos dela |
| `MuClient` | a opção `--walk`, a grade do mapa do personagem entregue ao cliente online, os andares e a parte do tick entregues à ferramenta do mapa (T17), os ticks depois do fim da sessão, para o personagem acabar o passo começado (T13), o código de saída da P-0063 e, para o teste dele, o quadro da tela da fundação com a hora dada (T06), o resumo do andar no log, o pedido do resumo dos tempos no fim de cada janela (T05), e os comandos da gravação no fim da sessão e na linha do `--record` (T15) |
| `muonline_tests`, `muonline_frame_allocation_tests` | os testes de cada peça nova; o primeiro compila também as fontes da tela da fundação e da janela do visualizador, que são do `MuClient`, para fechá-las de cada jeito (T05); o segundo ganhou o servidor local do `Engine/Net`, para medir o envio pela conexão de verdade (T20) |
| `muonline_real_cache_tests` | a caminhada de 39 células da central sobre a grade de Lorencia do cache do dono, pulada sem ele |
| `muonline_recording` | o alvo lê a versão 2, com sementes novas e as antigas refeitas; uma da versão 1 fica, como recusa |
| `tests/visual` | a cena `visual_proof_0009_map_tool`, no lugar da `visual_proof_0008_map_tool`; e a etiqueta `visual-proof` em todas as cenas, para o `one --label` (P-0072, desde a T01) |
| `tests/integration/openmu`, `openmu_wrong_walk` (novo, T22) | o teste `openmu_muclient_walks` e o roteiro que lê o log do servidor, com os testes dele em `scripts/checks`; o programa que faz o pedido errado de propósito, à parte porque o `MuClient` nunca o faz; e a contagem dos comandos nas linhas que o `RecordAndReplay.cmake` compara (T15) |

A visão do mundo (`WorldView`) não ganha campo nenhum: ela continua sendo o que o servidor disse. O que o cliente encena, como a célula de agora e o caminho, fica à parte. Por isso, a impressão do estado continua na versão 1. A P-0022 entra mesmo assim, como você decidiu, para o M4 já nascer com ela.

## Os consertos e as regras

- **P-0072, o comando:** `py scripts/dev.py one <alvo>` compila o alvo, no ambiente certo, e roda os testes dele. As opções: `--case TEXTO`, para um caso do doctest; `--sanitize`, para o build com sanitizers; `--repeat N`, que para na primeira falha e diz em que volta foi; e `--label NOME`, no lugar do alvo, para os testes que pedem o servidor ou os arquivos reais. A variável que evita as janelas de erro do Windows vai sempre ligada. Desde a T01, o nome de um teste do CTest também serve no lugar do alvo, para os que não são um programa, como uma cena da prova visual. Um pedido em que nenhum caso roda, ou em que todos os testes são pulados, é uma falha.
- **P-0072, a guarda:** ela divide a linha nos comandos separados por `;`, `&&`, `||` e `|` e olha só o começo de cada um. São recusados o `cmake` com `--build`, o `ctest` e um `.exe` de teste de `build/`. O `MuClient`, o `muimport` e o `visualproof` não são testes e passam. O guia do dev troca os comandos dele pelo `dev.py`, menos os do fuzzing no Linux e os do profiler, que continuam como estão e ganham um caso que passa. Os testes têm também uma mensagem de commit, uma busca e um texto entre aspas que citam os nomes.
- **P-0068:** o `main` comum liga um ouvinte do doctest que escreve o nome do caso, e o arquivo dele, e esvazia a saída antes de o caso começar. O teste para um programa no meio de um caso e derruba outro, e lê o nome na saída.
- **P-0071:** o `TickReports` soma os próprios relatórios, com o último pedaço que não chegou a 5 segundos, e escreve o resumo quando a janela pede, uma vez só. Quem pede é o destrutor de cada janela, por onde passa todo jeito de terminar. O texto é montado sem pedir memória, como os relatórios.
- **P-0063:** o fim da sessão pergunta de novo o estado depois de aplicar o que esperava um tick, e uma sessão que falhou dá sempre o código de erro. O teste usa a semente `tick-difference.bin`, que a T14 refaz na versão 2.
- **P-0022, a forma da trava:** a impressão lê cada struct por uma decomposição com o nome de todos os campos (*structured binding*). Um campo a mais ou a menos não compila em nenhum dos três compiladores, e o comentário ao lado diz o que fazer: tratar o campo e subir a versão da impressão. Não depende do tamanho da struct, que muda de um compilador para outro. O limite: um contador novo dentro da própria `WorldView`, que é uma classe, continua com o revisor. A decomposição lê pela posição, então dois campos do mesmo tipo que trocam de lugar na struct ainda compilam: os testes do lugar de cada campo no formato pegam isso (T07).
- **P-0022, o roteiro:** `Games/MuOnline/Tests/state_digest_values.py` calcula os dois valores fixos sem dividir código com o cliente. Um teste em Python confere que eles são os que o `StateDigestTest.cpp` usa.
- **P-0070:** o passo do report no `/fechar` manda rodar antes cada passo de "O que você deve testar", copiar do que foi visto o que deve aparecer e dizer quais passos não deram para rodar. O teste do ambiente da IA (`tests/hooks/test_claude_environment.py`) confere que o texto está lá.

## O andar no Kit

Tudo aqui é neutro: os custos, os limites, a ordem das vizinhas e as regras chegam do jogo, como dados. O exemplo é a `WalkRule` da fatia 8.

- **`Grid/GridCell.hpp`** (T08): a célula, que já existia, o passo até uma vizinha e o tamanho da grade, num cabeçalho só. Sem ele, a ocupação e a busca fariam a segunda e a terceira cópia da conta do lugar de uma célula.
- **`Grid/OccupancyGrid.hpp`:** a camada de ocupação, uma marca por célula, apagada e refeita a cada tick, e nunca gravada. É a terceira camada da IV.7.2 da spec de referência. Desde a T16, ela conta quantos há em cada célula: quem procura um caminho sai da conta, e os outros da mesma célula ficam.
- **`Movement/PathFinder.hpp`:** a busca. Recebe a grade, a ocupação, a regra de andar, se as células ocupadas bloqueiam, a origem, o alvo, quantas células pode examinar e se aceita parar na mais próxima. Devolve as células do caminho, num espaço reservado. A memória é pedida uma vez, quando a grade chega. Os números que não mudam de um pedido para outro entram nessa hora, e a primeira coluna e a primeira linha de onde um caminho pode sair estão entre eles (T08). Sem caminho, ela diz o motivo.
- **`Movement/GridWalk.hpp`:** quem anda por uma lista de células. A cada tick, avança o que o jogo mandar. Dá a célula, a posição entre as duas células, com a do tick anterior para o desenho interpolar, e a direção do passo. O que ele faz em cada caso de borda (um caminho trocado no meio de um passo, uma parada, uma recusa, um avanço maior que um passo) está na [página do módulo](../../docs/modules/kit-movement.md#os-passos-no-tempo) (T09).
- **`Movement/PredictedWalk.hpp`:** a previsão, com os trechos pedidos que ainda esperam resposta. Não sabe o que é um pacote. A busca do andar sem um pedido que combine é de quem chama, que tem a grade: a previsão só recebe as células. O que ela faz em cada caso de borda (dois pedidos que combinam com a mesma resposta, um pedido que o servidor pulou, uma resposta atrasada) está na [página do módulo](../../docs/modules/kit-movement.md#a-previsão) (T10).
- **Um pedido repetido** (T15): o `GridWalk::SkipTo` e o `PredictedWalk::Repeat`, para o replay. Os ticks sem nada não são gravados, então o replay pode chegar a um comando com um tick a mais ou a menos, e o personagem, uma célula antes ou depois. Ele retoma da célula do comando, sem perder os pedidos que ainda esperam resposta.

**A célula muda no começo do passo,** e a posição desliza até ela. É como o servidor faz: ele põe o personagem na célula nova e só depois espera o tempo do passo. Assim, a origem de um pedido no meio do caminho é a célula em que o servidor também está, ou a vizinha.

**A conta do ritmo é em números inteiros,** para o replay dar sempre o mesmo: um passo reto tem 100.000 unidades, um na diagonal tem 141.421, e cada tick anda 12.000. O que sobra de um passo passa para o seguinte, também entre dois trechos. Quem ficou um tick inteiro parado começa sem sobra, porque os ticks do CA-09 são os de quem sai do zero (T09).

## O andar no módulo MU

**A área nova `Mu/Rules`** (a da IV.15 da spec de referência) usa só a `World` e o Kit:

| Peça | O que faz |
|---|---|
| `WalkNumbers` | os números do original, com as fontes: os custos 5 e 7, os limites de 500 e 50 células, a ordem das vizinhas, os 13 passos e o ritmo 12 |
| `ClickPath` | as duas buscas de um clique: a primeira, até o alvo; se ela falhar, a segunda, até a célula mais próxima. A grade, a ocupação e a busca, que nascem juntas, ficam num lugar só, o `WalkGround`; e o andar que o servidor contou usa só a primeira busca (T11). A mesma busca, sem parar nas pessoas, serve ao andar dos outros (T16) |
| `HeroWalk` | a ordem de andar até uma célula, dividida em trechos de até 13 passos, com a previsão do Kit |
| `WalksInView` | os outros jogadores e os monstros, que andam da origem ao destino que o servidor disse. Se as pessoas não deixam outro caminho, eles passam por elas; sem o mapa, com uma célula fora dele, com as paredes fechando o caminho ou com mais de 32 passos, eles vão direto ao destino (T16) |

- **A regra das células é a do servidor** (`kServerWalkRule`) em todas as buscas, a mais rígida das duas. É diferente do que o plano da fatia 8 previa, que era calcular com a do cliente e conferir com a do servidor: assim, a busca já desvia das células em que as duas discordam, em vez de parar na frente delas. Nas células em que as duas concordam, o caminho é o do original.
- **Continuar sozinho:** ao fim de um caminho que não chegou ao alvo, o personagem procura de novo, da célula em que parou. Ele para quando chega ou quando a busca não o leva mais perto. A segunda busca só aceita uma célula mais próxima que a de partida, então isso sempre acaba. Um clique sem caminho com o personagem ainda andando, como na própria célula dele, procura de novo a cada tick, até ele parar (T11).
- **Um caminho maior que 13 passos** é guardado inteiro e pedido em trechos. Só se anda o que foi pedido. O original anda um passo a mais do que pede, e o servidor tolera; aqui, essa sobra não existe.
- **A primeira ordem depois da entrada no mundo** espera o servidor mostrar o personagem no mapa, na mensagem em que ele entra na visão (T22). O primeiro andar no OpenMU de verdade mostrou por quê: a ordem saiu antes dessa mensagem, e a entrada, com o personagem parado, desfez os dois primeiros pedidos. A ordem não se perde: ela sai no tick em que a mensagem chega, da célula que ela diz.
- **Uma resposta que atrasa** (T24): o servidor começou a andar atrasado, então o personagem, parado no fim do trecho, espera ele ter tido tempo de chegar também. A conta vai da resposta até o começo do último passo do servidor, quando a célula dele já é a do fim. Sem isso, o pedido seguinte saía com o servidor ainda no meio do caminho, e o OpenMU de verdade corrigiu o personagem no ensaio dos 30 minutos, com um pedido atrasado em cerca de 1,8 segundo. A resposta normal chega em um tick, e ninguém espera.
- **Um clique novo no meio do caminho** sai na segunda metade do passo em que o personagem está, da célula em que esse passo termina (revisão). Antes disso, o servidor pode ainda não ter dado o passo: ele adota a célula do pedido, começa o caminho novo sem esperar o tempo do passo, fica à frente do personagem e corrige o clique seguinte. O OpenMU de verdade fez isso com dois cliques a cerca de 0,4 segundo um do outro. O personagem só vira no fim do passo, com a espera ou sem ela, então ela não aparece nele. **Com ele parado,** o clique espera a resposta do pedido anterior (revisão) e, se ela atrasou, o fim da espera acima (T24). Há no máximo 4 pedidos sem resposta; o quinto clique espera um deles. Um clique que ainda não pediu nada é mais novo que as respostas do servidor: ele não acaba nos casos da tabela abaixo, e sai de onde o servidor pôs o personagem. Só a sessão que cai acaba com ele (T11).
- **A ocupação** marca a célula de cada objeto na visão, menos a do próprio personagem. É a célula em que ele está agora, e não a de destino, e ninguém é obstáculo no próprio caminho (T16).

**As áreas** (`areas.txt`), com as ligações novas:

| Área | Usa |
|---|---|
| Kit: `Movement` (nova) | `Grid` |
| MU: `Rules` (nova) | `World` |
| MU: `Online` | as de hoje e a `Rules` |
| MU: `MapTool` | as de hoje, a `Rules` e a `Session`, só a época ([P-0067](../../docs/PROPOSALS.md)) |

**A previsão, caso a caso.** O exemplo parte de um pedido de 13 passos retos, de (100, 100) a (100, 113):

| O que chega | O que o personagem faz |
|---|---|
| o andar dele de (100, 100) a (100, 113) | o trecho está confirmado; ele segue |
| o andar dele de (100, 100) a (100, 105), com ele em (100, 102) | o servidor encurtou: ele para em (100, 105), sem saltar, e a ordem acaba |
| o mesmo, com ele já em (100, 107) | ele volta andando até (100, 105) |
| uma correção para (98, 100) | vai para lá na hora, e o caminho, a ordem e os pedidos pendentes acabam |
| o andar dele de (98, 100) a (100, 104), sem um pedido que combine | é a verdade do servidor: ele anda de lá até lá, pela busca, e a ordem e os pedidos pendentes acabam (T10) |
| a resposta de um pedido que já foi trocado por outro | conta como confirmada, e não muda o caminho novo |
| nada, por 10 segundos | volta na hora para a última célula confirmada, com um aviso no log e no painel, e a ordem e os pedidos pendentes acabam (T10) |

Os 10 segundos são os mesmos das outras esperas da sessão ([TD-0027](../../docs/TECH_DEBT.md)).

**O contrato do servidor** (`ServerAdapter`) ganha quatro coisas:

- `Walk(comando, agora)`: o jogo manda andar. O comando tem a célula de origem e até 15 direções, num tamanho fixo. Ele só nasce das células de um caminho, e o que um pedido não consegue levar é recusado ali, com o motivo (T12). O servidor ao vivo monta o pacote, envia pela fila única da sessão e avisa o gravador. A resposta diz se ele saiu, porque o aviso do fim do tick só conta os que saíram (T12);
- os comandos que vêm da gravação, que o replay entrega no tick em que saíram (`TakeCommand`, T15). Com um servidor assim, o clique não manda nada;
- o aviso do fim do tick passa a dizer também quantos comandos saíram nele. Ele toma o lugar do aviso de hoje, que só conta os eventos e vem antes dos comandos. O tick do cliente online tem partes separadas, e o fim da sessão usa só os eventos e o aviso (T12) e, num replay, os comandos da gravação: sem eles, fechar entre os eventos e o tick deles pareceria uma diferença (T15);
- uma pergunta, se o servidor aceita ordens do jogador. No replay, não, e o cliente recusa o clique antes de o personagem dar um passo (T13).

**A ordem do tick,** a da [ARCHITECTURE](../../docs/ARCHITECTURE.md#o-quadro): os eventos, um a um, na visão do mundo e nos andares; os comandos; os passos; a ocupação; e o aviso ao servidor, se houve algo.

**A grade do mapa do personagem** é uma cópia que a ferramenta entrega ao cliente online quando esse mapa abre. Abrir outro mapa pela lista não a troca, e só vale a grade base da pasta do mapa, a que a sessão abre (T13). Sem ela, ninguém anda passo a passo: o clique diz por quê, e os outros vão direto ao destino, como hoje.

## O `.mucap`, versão 2

Vale tudo da [versão 1](../0002-gravacao-e-replay/plan.md#o-formato-mucap), com estas mudanças:

| O que | Versão 2 |
|---|---|
| a versão do formato | `2`; a da impressão do estado continua `1` |
| o registro 4, o tick | tempo (8), eventos (4), comandos (4) |
| o registro 7, novo, o comando | tempo (8), tipo (1, só o `1`, andar), x e y da origem (1 cada), passos (1, de 1 a 15) e uma direção por byte (de 0 a 7) |

- **A ordem:** as mensagens e as mudanças de época, os comandos, o tick que os levou e, se for a hora, o ponto de controle. Um tick sem eventos e com um comando também é gravado.
- **As recusas novas:** a versão 1; um tipo de comando desconhecido; uma quantidade de passos fora de 1 a 15, ou que não bate com o tamanho; uma direção maior que 7; um passo que sai das células de 0 a 255; um comando antes da entrada no mundo; um tick com outra contagem de comandos; e um comando sem o tick dele.
- **O maior comando:** o jogo pede até 13 passos, mas o formato leva 15, e o replay encena os 15 (T15).
- **As linhas do log** da gravação e do replay passam a contar também os comandos, entre as mensagens e os ticks (T15).
- **O replay** confere, em cada tick, os eventos e os comandos, e a visão do mundo nos pontos de controle, como hoje. A célula encenada não é conferida: ela depende da grade do mapa, que o computador da CI não tem.
- **O espaço que enche** entre um comando e a marca do tick dele tira os comandos desse tick da gravação, que continua válida (T14).
- **A conta e a senha** continuam fora do arquivo: o comando é um valor neutro, e o gravador nunca vê o que a sessão envia.

## A ferramenta do mapa

- **O botão direito:** um aperto e uma soltura sem arrastar, sobre uma célula. Sobre a marca de alguém, o alvo é a célula dele, e o personagem para ao lado. A marca do próprio personagem não conta, e vale um botão por vez, o que desceu primeiro (T18).
- **O que aparece:** o caminho que falta, como uma linha por cima das cores e por baixo das marcas, e o destino com uma marca própria, uma cruz. Os dois têm a cor do personagem. Num replay, só há o caminho, porque a gravação não guarda o clique (T18).
- **As marcas** ficam entre as duas células, interpoladas entre dois ticks, com o traço na direção do passo. O número máximo de marcas não muda. A vista que segue o personagem desliza com ele, e o Inspetor diz também a célula de destino de quem anda (T17). Sem um cliente online, como na cena de prova até a T21, a marca continua no destino, com a linha desde a origem. Desde a T21, a cena tem um cliente, e só alguns testes usam isso ([P-0078](../../docs/PROPOSALS.md)).
- **Os avisos do painel Mapa:** por que não dá para andar agora, depois de um clique e até o motivo passar (T18), quantas vezes o servidor corrigiu a posição e quantos pedidos ficaram sem resposta. O Em volta diz para onde o personagem vai, e, para ele, o Inspetor também mostra a célula da ordem, e não a do último pedido (T18).
- **O `--walk X,Y`:** de 1 a 32 pontos, cada um de 0 a 255. O personagem vai de um ao outro e recomeça. Um ponto a que ele não chega é avisado no log, e a volta segue para o próximo. O aviso de cada ponto sai uma vez, até ele chegar lá de novo: sem isso, uma volta sem saída escreveria 12 linhas por segundo (T19).
- **O clique no meio da volta** é um desvio (T19): o personagem vai até o clique, e a volta segue para o ponto a que ia. O CA-16 decide isso, porque diz que ela segue "até o programa fechar", e a ordem mais nova já tomava o lugar da outra. Com a sessão terminada, a volta para, mesmo com a janela aberta.
- **O resumo do andar** sai no fim de toda sessão em que o personagem entrou no mundo, também nas janelas sem o mapa e num replay (T19). Além do que o CA-16 pede, ele diz quantos pedidos ainda esperavam a resposta, para a soma fechar, e quantas vezes o servidor corrigiu a posição, que é o que o CA-20 precisa.

## Visão de destino

- **A busca, os passos e a previsão** já moram no Kit, onde a spec de referência os põe. No M4, os objetos viram entidades com a coordenada dupla (IV.6), e o `GridWalk` é a peça que a preenche.
- **O clique:** no M4, o clique no chão em 3D (o *picking* do M3) dá a mesma ordem de andar até uma célula. O `HeroWalk` não sabe de onde ela veio.
- **O ritmo** é um número que entra em cada passo. No M4, ele passa a vir dos itens, da classe e do efeito de cada um, sem mudar a conta.
- **A ocupação** ganha, no M4, a escolha de quem conta. A camada dinâmica, das células que o servidor muda, entra ao lado dela, com o TD-0075.
- **O contrato:** o ataque, no M5, é outro comando de tamanho fixo ao lado do andar. O `.mucap` cresce com outro valor no tipo do comando.
- **A parada e a virada** (o pacote com zero passos) usam o mesmo caminho até o servidor. Quando elas entrarem, o aviso da 0.10.1 volta a ser possível.

## Simplificações provisórias

| Item provisório | Por que é provisório | Destino |
|---|---|---|
| Todos andam no ritmo básico (12) ([TD-0080](../../docs/TECH_DEBT.md), T11). No servidor, quem tem botas +5 ou mais, asas, montaria, ou é Magic Gladiator, Dark Lord ou Rage Fighter anda mais rápido. Num caminho sem clique novo, os dois se encontram no fim de cada trecho; um clique no meio pode ser corrigido, com um aviso no servidor. Os monstros também têm ritmo próprio | o servidor não envia a velocidade, e a conta com itens é uma lacuna da spec de referência, marcada para o M4 | M4 |
| Todo objeto na visão conta como obstáculo, também as armadilhas e os mortos, que o original não conta ([TD-0081](../../docs/TECH_DEBT.md), T13) | o cliente ainda não sabe quais tipos são armadilhas nem quem morreu. O servidor não confere personagens no caminho, então só o desvio muda | M4 |
| Segurar o botão para seguir o ponteiro, a curva suave entre as células, parar no meio e virar sem andar não existem ([TD-0083](../../docs/TECH_DEBT.md), T18) | são do andar em 3D, com a câmera e as animações | M4 |
| A morte e o renascer não são traduzidos: o personagem que morre só volta a andar entrando de novo ([TD-0082](../../docs/TECH_DEBT.md), T13) | chegam com o combate | M5 |
| Um clique no meio do caminho só espera a metade do passo, e não um servidor atrasado, que pode corrigi-lo ([TD-0084](../../docs/TECH_DEBT.md), T24) | esperar atrasaria os cliques de quem joga com uma conexão lenta: é uma escolha para fazer com o andar em 3D | M4 |
| Os outros vão na hora para a célula que o servidor diz, sem deslizar, e a marca deles pode dar pulos ([TD-0085](../../docs/TECH_DEBT.md), teste do dono) | muda junto com o ritmo de cada um e com a curva suave, por escolha do dono | M4 |

**Saem do TECH_DEBT:** o TD-0026 (a hora dos 8 alvos), o TD-0038 (os comandos e o `.mucap` 2, na T15) e o TD-0074 (o andar passo a passo, na T17). **Mudam de destino,** com o seu "sim": o TD-0072, do M2 para o M7, e o TD-0009, do M2 para o M3.

## Decisões e dependências

- **ADRs novos:** o 0055, com o comando no contrato do servidor e o `.mucap` versão 2, que completa o item 5 do [ADR 0035](../../docs/adr/0035-adaptador-de-servidor-gravacao-e-replay.md); e o 0056, com o andar do personagem: a previsão, a busca do original no Kit com os números do jogo, e as diferenças de propósito (a regra do servidor, só andar o que foi pedido e continuar sozinho).
- **Bibliotecas externas novas:** nenhuma.
- **Formatos da engine:** o `.mucap` versão 2 (decisão 5).
- **Contrato de rede:** o contrato entre o jogo e o servidor cresce (decisão 5). O pacote de andar é o do OpenMU, gerado dos XML dele desde a fatia 1.
- **Travas:** as da decisão 9 da spec, cada mudança explicada antes da edição. Fora dela, o dono aprovou em 2026-12-26 uma linha no `CMakePresets.json`, na T16, e uma frase de um comentário no `.github/workflows/ci.yml`, na T26 ([Decisões do dono](tasks.md#decisões-do-dono)).
- **O cache do dono:** a caminhada de 39 células lê a grade de Lorencia de `cache\mu`, no computador dele. Nenhum dado dela entra no repositório: os testes comuns usam paredes feitas no código.

## Fontes da central usadas

Base: o cliente `c405ae907` e o servidor `b53c704c6`. A imagem 0.10.1 é o `766da9a12`. Os achados citados estão `consolidado` ou `valido` no índice da central.

| Comportamento | Fonte na central | Base |
|---|---|---|
| As direções, a rotação e os bytes do pedido de andar, com os vetores V1 a V6 | `docs/specs/protocolo/protocolo-106-3-m2.md`, §8 (`WalkRequest`) e §8.1; `knowledge/protocolo/2026-11-22-direcoes-do-walkrequest.md` | `c405ae907` e `b53c704c6` |
| A busca do caminho e as duas tentativas | a mesma spec, §8.2; `knowledge/gameplay/2026-11-22-astar-do-cliente-e-checagens-do-servidor.md`, "Cliente: o algoritmo", "o que bloqueia", "as duas tentativas" e "tamanho do caminho" | `c405ae907` |
| A caminhada de 39 células medida ao vivo | o mesmo achado, "Confirmado ao vivo em 2026-11-22" | `c405ae907` |
| O que o servidor confere em cada pedido, e a resposta a cada caso | a mesma spec, §8.2, "O que o servidor confere"; `knowledge/protocolo/2026-11-18-fluxo-de-sessao-cliente-servidor.md`, §4 e §5 | `b53c704c6` |
| O ritmo de cada passo | a spec de referência, I.13.8; `Server/src/GameLogic/PlayerMovement.cs` (`GetStepDelay`), `Walker.cs` e, para os monstros, `NPC/Monster.cs`, do OpenMU (MIT) | `b53c704c6` |
| O eco, a correção e o andar dos outros | a spec do protocolo, §8 (`ObjectWalkedExtended` e `ObjectMoved`); o achado das direções, "O eco" | `c405ae907` e `b53c704c6` |
| O caminho dos outros, refeito no cliente, e quantos passos o servidor anda de uma vez (T16) | a spec do protocolo, §8 (os limites de passos e o `ObjectWalkedExtended`) e §8.2 ("O servidor não confere" e a última linha das regras); o fluxo de sessão, §6 ("Movimento dos outros"); `NPC/Monster.cs` do OpenMU (MIT), `WalkToAsync` | `c405ae907` e `b53c704c6` |
| O próprio personagem entrando na visão (T13), sempre depois dos dados dele, e o que o servidor faz com um pedido antes disso (T22) | a spec do protocolo, §6.12 (a ordem e o item 8) e §8.2 (`AddCharacterToScopeExtended`); o fluxo de sessão, §3 ("Ordem no primeiro ingresso"), §5 (a primeira linha da tabela) e §6 ("Aparecer traz estado") | `c405ae907` e `b53c704c6` |
| Os avisos de posição da imagem 0.10.1 | `knowledge/protocolo/2026-11-21-versao-docker-para-testes.md`, §2; `knowledge/protocolo/2026-11-21-capturas-reais-sessao-106-3.md`, §4, item 4 | `766da9a12` e `b53c704c6` |
| As condições exatas de cada aviso | `PlayerMovement.cs` do OpenMU (MIT), lido no GitHub no commit da imagem, e `PlugIns/WalkSpeedCheck.cs`, na central; e, na T22, os textos que estão dentro da imagem 0.10.1 | `766da9a12` e `b53c704c6` |

## Suficiência das descrições

### Comportamento: o pedido de andar

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | as células do caminho; os bytes do pacote | §8.1, "Montar o `WalkRequest`" |
| Ordem dos passos | a direção de cada par de células; a rotação é a do último passo; o 1º passo no meio byte alto | §8.1 |
| Tempos | não se aplica: um pacote por trecho | — |
| Limites e casos de erro | de 1 a 15 passos no formato, 13 no original; uma direção acima de 7 faz o servidor descartar o pacote inteiro | §8.1 e §9 |
| Números | `C1`, o código `D4`, 6 bytes mais um a cada dois passos; a tabela das oito direções | §8 e §8.1 |
| Camada (INV-03) | a tabela em `Mu/World`; os bytes em `Mu/Translate`, com o pacote gerado; nada no Kit | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| V1: de (147, 120), passos 3, 3, 4, 4 | `C1 08 D4 93 78 44 33 44`, até (151, 122) | calculado; bate com a central |
| V2: de (145, 123), passos 6, 5, 5 | `C1 08 D4 91 7B 53 65 50`, até (144, 126) | calculado; bate com a central |
| V6: de (100, 100), 13 passos | `C1 0D D4 64 64 4D 01 23 45 67 01 23 40`, até (102, 98) | calculado; bate com a central |
| de (100, 100), 20 passos para +Y | dois pedidos: `C1 0D D4 64 64 5D 55 55 55 55 55 55 50` e, de (100, 113), `C1 0A D4 64 71 57 55 55 55 50` | calculado pela descrição |

### Comportamento: a busca do caminho

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | a grade, os personagens, a origem e o alvo; a lista de células | §8.2, `buscar` e `caminho_do_clique` |
| Ordem dos passos | a menor prioridade sai primeiro, e o empate é por ordem de chegada; o custo e o pai são decididos quando a célula sai; uma célula nunca volta à lista | §8.2, a tabela e o pseudocódigo |
| Tempos | uma busca por clique e por andar dos outros, dentro do tick | §8.2 |
| Limites e casos de erro | 500 células na primeira busca e 50 na segunda; o alvo bloqueado desiste na hora; a origem na linha ou na coluna 0 não tem caminho; menos de 2 células não é um caminho | §8.2 |
| Números | os custos 5 e 7; a estimativa com 3/4; a ordem das vizinhas; o limiar 2, ou 4 na zona segura | §8.2 |
| Camada (INV-03) | a busca em `Kit/GridRpg/Movement`, com todos os números como dados: os custos, a fração, a ordem, os limites e a regra. As duas tentativas, a zona segura e os números em `Mu/Rules` | este plano |

Os exemplos foram calculados só com a descrição, num roteiro próprio fora do repositório, em 2026-12-25. Na grade de Lorencia do cache do dono, a mesma busca deu os três pedidos das capturas e os três trechos medidos no laboratório, com a regra do cliente e com a do servidor.

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| campo livre, de (145, 123) a (144, 126) | direções 6, 5, 5 | calculado; é o V2, um pedido real |
| campo livre, de (133, 104) a (134, 101) | direções 1, 1, 2 | calculado; é o V4, um pedido real |
| uma parede de x 137 a 140 e y 113 a 115, de (138, 116) a (135, 115) | direções 7, 0, 7 | calculado; é o V3, um pedido real. Sem a parede, sai 0, 7, 7 |
| campo livre, de (100, 100) a (104, 101) | direções 3, 3, 3, 4 | calculado pela descrição |
| uma parede em x 102, y de 98 a 102, de (100, 100) a (104, 100) | direções 1, 2, 2, 4, 5, 4 | calculado pela descrição |
| duas paredes que se tocam pela quina, (101, 100) e (100, 101), de (100, 100) a (101, 101) | direção 4: o canto pode ser cortado | calculado pela descrição |
| alguém no alvo, de (100, 100) a (105, 100) | direções 2, 3, 3, 3, até (104, 99) | calculado pela descrição |
| o alvo no meio de um bloco de 3 × 3, de (100, 100) a (105, 100) | direções 3, 3, 3, até (103, 100); de lá, nenhum caminho | calculado pela descrição |
| campo livre, de (100, 100) a (140, 120) | três caminhos seguidos: 8 passos até (108, 104), 8 até (116, 108) e 24 até o alvo | calculado pela descrição e pela regra de continuar |
| a própria célula; todas as vizinhas bloqueadas; a origem (0, 100) | nenhum caminho | calculado pela descrição |
| Lorencia, de (134, 151) a (132, 112), a cada 14 células | 13 passos até (134, 138); de (134, 137), 13 até (134, 124); de (134, 123), 11 até (132, 112) | medido ao vivo pela central |

### Comportamento: o ritmo dos passos

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | a direção do passo; o tempo que ele leva | spec de referência, I.13.8; `GetStepDelay` |
| Ordem dos passos | o servidor muda a célula no começo do passo e espera o tempo dele | `Walker.cs` |
| Um pedido novo no meio de um passo (T09) | o do jogador não encurta o passo que já começou: o primeiro passo novo espera, desde o último, o tempo dele mesmo. Aqui, o passo começado termina no próprio tempo. As duas esperas só diferem quando um passo é reto e o outro é na diagonal, em 138 ms, menos que o tempo de um passo. O dos monstros começa na hora. Conferido só neste commit, e não no da imagem 0.10.1 | `Walker.cs` (`_paceFirstStepAcrossWalks`), `PlayerMovement.cs` e `NPC/Monster.cs` |
| Tempos | 100 × a distância ÷ 12 × 40 ms | as mesmas |
| Limites e casos de erro | a velocidade nunca é menor que 12; acima dela, é a lacuna do M4 | as mesmas |
| Números | 100, 12, 40 ms e a raiz de 2 | as mesmas |
| Camada (INV-03) | a conta em `Kit/GridRpg/Movement`; os números em `Mu/Rules` | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| 13 passos retos | terminam nos ticks 9, 17, 25, 34, 42, 50, 59, 67, 75, 84, 92, 100 e 109 | calculado pela descrição |
| 3 passos na diagonal | terminam nos ticks 12, 24 e 36 | calculado pela descrição |
| os passos do V1 (dois retos e dois na diagonal) | terminam nos ticks 9, 17, 29 e 41 | calculado pela descrição |

### Comportamento: a resposta do servidor

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o pedido; o eco com a origem e o destino, a correção ou nada | §8 e §8.2; fluxo de sessão, §5 |
| Ordem dos passos | o eco sai antes do 1º passo; os eventos chegam na ordem em que o servidor os mandou | §8; fluxo de sessão, §4 |
| O próprio personagem entrando na visão (T13) | a mensagem traz a célula em que ele está e, se ele anda, o destino. Parado, vale como uma correção; andando, como um andar que o servidor contou. Na primeira entrada, ela sempre vem, depois dos dados do personagem, quando o servidor o põe no mapa, e sem mapa ele não responde a um pedido: nenhum sai antes dela (T22) | §6.12 e §8.2 (`AddCharacterToScopeExtended`); fluxo de sessão, §6 |
| O andar dos outros (T16) | uma mensagem só, no começo, com a origem e o destino, sem os passos: cada cliente procura o caminho. O original usa só o destino; aqui, ele parte da origem que o servidor disse, como o personagem. O servidor não confere quem está no caminho nem no destino, e manda de novo, parado, quem saltou para outro lugar | §8 e §8.2; fluxo de sessão, §6; `ObjectMovedPlugIn.cs` (`ObjectMovedAsync`) |
| De qual pedido é uma resposta (T10) | não há número de sequência. O servidor trata um pedido por vez, na ordem, e o eco parte da origem do pedido, que ele adota antes de andar. Um pedido ignorado não para o andar anterior. Conferido só neste commit, e não no da imagem 0.10.1 | fluxo de sessão, §5; §8.2; `PlayerMovement.cs` (`WalkToAsync`) |
| Tempos | nenhum prazo na descrição: os 10 segundos são regra nossa | este plano |
| Limites e casos de erro | o 1º passo bloqueado ou a origem longe dão correção; um passo depois dele, um destino menor; congelado, atordoado ou dormindo, nada | §8.2 |
| Números | a tolerância da origem: 1,5 célula sempre, e até 5 fora de um caminho em andamento | §8.2; `PlayerMovement.cs`, nos dois commits |
| Camada (INV-03) | a previsão em `Kit/GridRpg/Movement`, sem pacote; o que cada resposta quer dizer em `Mu/Rules` | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o eco real `C1 0A D4 02 00 91 7B 90 7E 30`, depois do V2 | o objeto 0x0200 vai de (145, 123) a (144, 126), e o trecho está confirmado | fornecido pela central; é uma captura real |
| as sete linhas da tabela da previsão, acima | as sete respostas dela | calculado pela descrição e pelas regras deste plano |
| um andar de outro jogador de (133, 104) a (134, 101) | ele passa por (133, 103), (133, 102) e (134, 101), nos ticks 9, 17 e 29 | calculado pela descrição |

### Comportamento: o que o servidor escreve no log sobre o andar

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o pedido ou a parada; a linha do log | `PlayerMovement.cs` e `WalkSpeedCheck.cs` |
| Ordem dos passos | a origem é conferida depois do terreno de cada passo | §8.2 |
| Tempos | a velocidade é medida em 15 segundos, só nos passos que o servidor deu, e recomeça na zona segura | `WalkSpeedCheck.cs`; spec de referência, I.13.12 |
| Limites e casos de erro | há aviso quando a origem passa da tolerância ou cai numa célula bloqueada, e quando a parada não bate. O excesso de velocidade, no padrão, é uma linha informativa, e não um aviso | os mesmos |
| Números | na 0.10.1, num caminho em andamento, a tolerância é o maior entre 1,5 célula e 1 mais o atraso em passos | `PlayerMovement.cs` no `766da9a12` |
| Camada (INV-03) | não se aplica: só o roteiro do teste de integração lê o log | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| um clique novo no meio do caminho, com o servidor uma célula atrás, na diagonal (1,41) | nenhum aviso | calculado pela descrição; na revisão, 783 cliques sorteados no OpenMU 0.10.1, sem nenhum |
| dois cliques no mesmo passo na diagonal, um no começo e outro no fim, com o servidor em dia | na 0.10.1, um aviso e uma correção se o primeiro sai antes da metade do passo; nenhum, se sai depois | medido na revisão: 22 correções em 404 pedidos sem a espera, e nenhuma em 411 com ela |
| um pedido com a origem a 6 células da posição do servidor | um aviso e uma correção | calculado pela descrição |
| uma parada na diagonal, logo depois de um passo | na 0.10.1, um aviso; esta fatia não envia paradas | fornecido pela central, na captura |

O roteiro procura as linhas de aviso e de erro e também a linha informativa do excesso de velocidade, porque ela não sai como aviso. São as de todas as contas e de qualquer assunto, porque a linha não diz de qual conta ela é (T22). Num andar sem problema, a 0.10.1 não escreve nenhuma linha.

Perguntas abertas para a central: nenhuma

## Riscos

- **O tamanho:** cerca de 26 tarefas. Se a fatia crescer, sai o andar passo a passo dos outros (tarefa 16), com o seu "sim".
- **O personagem morrer na volta dos 30 minutos.** Parte dela fica fora da zona segura, porque dentro dela o servidor não mede a velocidade. Os pontos são escolhidos num trecho sem monstros por perto, testados antes por 5 minutos, com o `test0Dk`, que não tem item de velocidade. Se ele morrer, a volta muda e os 30 minutos recomeçam.
- **O relógio do servidor atrasar** com o computador ocupado: a origem pode ficar uma célula à frente da dele. As duas versões toleram uma célula vizinha. Os 30 minutos rodam sem nenhum build ao mesmo tempo.
- **Um pedido chegar atrasado ao servidor** (T24). Aconteceu no primeiro ensaio, sem nenhum build, e deu uma correção: o caminho até o servidor de teste às vezes para por 1 a 2 segundos, e não se sabe se a pausa nasce no Docker, no Windows ou no servidor. O personagem agora espera o servidor, e o teste segura pedidos de propósito.
- **O personagem nascer numa célula bloqueada** (T23). Num servidor recém-ligado, isso acontece em cerca de 1 em cada 7 entradas: o servidor o tira de lá com a mensagem da troca de mapa, que é do M4, e ele não anda ([P-0079](../../docs/PROPOSALS.md)). Quem grava, testa ou roda os 30 minutos confere antes que essa linha não saiu no log e, se saiu, liga o servidor de novo.
- **Uma célula que o servidor bloqueia e o arquivo do cliente não mostra.** A central contou 13 em Lorencia, longe da cidade. A volta não passa por lá, e fora dela a correção faz o seu papel.
- **O teste que procura um aviso e não acha nada** passaria também com o log errado. Por isso, o CA-19 provoca o aviso antes.
- **A guarda nova atrapalhar um uso legítimo.** Os testes dela têm os usos do guia do dev. Se uma sessão travar num uso certo, isso vira um caso novo, e não uma exceção à mão.
- **Uma placa por software da CI desenhar um pixel diferente** na cena nova: a diferença vai para você, sem eu mudar a tolerância.
- **O GitHub sem máquina do macOS:** um job cancelado não conta e é pedido de novo.
- **A interrupção:**
  - **a gravação** continua com o limite do [TD-0039](../../docs/TECH_DEBT.md): se o programa travar, ela se perde. Um arquivo cortado é recusado com o motivo, também no meio de um comando. O teste corta a gravação em cada registro novo;
  - **o programa fechado no meio de um caminho** não envia nada a mais: o servidor termina o trecho pedido, de até 13 passos. O teste de integração fecha andando e entra de novo;
  - **a sessão que cai no meio de um caminho** para o personagem na célula em que está, e o clique diz por que não anda. O teste derruba a sessão durante um trecho. Os outros acabam o caminho que o servidor já tinha dito (T16);
  - **os 30 minutos interrompidos** recomeçam do zero: não se somam pedaços;
  - **a captura da cena** só troca o arquivo quando a imagem está inteira, como hoje.

## Dados de fora (INV-12)

| Dado | Conferência do Nexum | Alvo de fuzzing |
|---|---|---|
| O andar e a correção que o servidor manda | a leitura de hoje; antes da busca, a origem e o destino são conferidos contra a grade aberta, e uma célula fora dela leva a marca direto ao destino. No Kit, a busca a recusa com o motivo, e a ocupação não a marca (T08). Desde a T13, vale para o personagem, e, desde a T16, para os outros | `muonline_dialect_packets` |
| O `.mucap` versão 2 | as recusas da versão 1 e as novas da seção do formato, tudo antes de entregar o primeiro registro | `muonline_recording` |
| A grade de células do cache, usada pela busca | a leitura da fatia 8, sem mudança. Numa grade maior que 256 células de lado, um caminho por uma célula que um pedido não consegue dizer não sai, e a ordem acaba, com o motivo no log (T13) | `nexum_assets_cell_field` |
| A linha de comando, com o `--walk` | `ParseClientOptions`: cada valor é uma célula de 0 a 255, no máximo 32 pontos, e cada combinação errada é recusada com o motivo | não se aplica |
| O log do servidor, só no teste de integração | lido como texto pelo roteiro, que falha se o log não tiver as linhas do começo do servidor ou, ao ler só uma parte, se ele não começar pela cópia guardada antes (T22) | não se aplica |
| As variáveis `NEXUM_OPENMU_ADDRESS` e `NEXUM_REAL_CACHE`, só nos testes | as de hoje | não se aplica |
| A variável `NEXUM_TEST_CASE`, só nos programas de teste (T01) | o `dev.py` a escreve no `one --case`, confere que algum caso rodou e a apaga do ambiente dos outros comandos | não se aplica |

**A hora do CA-21** roda os 8 alvos do TD-0026: `muonline_frame_reader`, `muonline_cipher`, `muonline_extended_item`, `muonline_extended_appearance`, `muonline_dialect_packets`, `muonline_recording`, `nexum_core_parse_version` e `nexum_platform_load_png`.

## Testes

| Critério | Como é provado | Onde o efeito é observado |
|---|---|---|
| CA-01 | `scripts/checks/tests/test_dev.py` (o comando, as opções e a repetição) e `tests/hooks/guard-bash.tests.ps1` (cada recusa e cada uso que passa); a etiqueta fica no primeiro | os comandos que o `dev.py` roda e a resposta da guarda |
| CA-02 | `scripts/checks/tests/test_dev.py` (um exemplo mínimo recusado pela análise) e `scripts/checks/tests/test_terms_check.py`, com a sabotagem | a saída da análise e a da checagem |
| CA-03 | `nexum_test_main_names_the_case_that_stopped` e `nexum_test_main_names_the_case_that_crashed` (o `nexum_unfinished_case_program`, parado no meio de um caso e caindo em outro), com a sabotagem | a saída do programa |
| CA-04 | `muonline_tests` (o replay que acha a diferença ao fechar, com a semente, nas duas janelas, e a sessão que falha ao terminar com a ferramenta do mapa aberta), com a sabotagem | o código de saída e o log |
| CA-05 | `muonline_tests` (o resumo com tempos escolhidos e as três janelas, em cada jeito de terminar), `muonline_frame_allocation_tests` (a soma e o texto sem pedir memória) e os testes do `MuClient`: `muclient_draws_300_frames_and_closes`, `muclient_replays_the_reference_recording`, `muclient_reports_the_difference_of_a_replay`, `muclient_opens_the_model_viewer`, `muclient_map_tool_opens_a_map`, `muclient_map_tool_replays_the_reference_recording` e `muclient_map_tool_reports_the_difference_of_a_replay`, com a sabotagem | a linha do log e a memória contada |
| CA-06 | `muonline_tests` (os valores fixos de hoje, sem mudar, e o lugar de cada campo no formato) e `scripts/checks/tests/test_state_digest_values.py`; a sabotagem acrescenta um campo e mostra que não compila | a compilação e os valores |
| CA-07 | verificação manual no fechamento, com `tests/hooks/test_claude_environment.py` e a checagem `architecture` | o texto da skill e o `areas.txt` |
| CA-08 | `nexum_gridrpg_tests` (cada regra e cada número da busca, com números só dos testes, desde a revisão), `nexum_gridrpg_allocation_tests`, `other_game_tests` e `muonline_tests` (os exemplos do plano e as duas tentativas); a caminhada de Lorencia em `muonline_real_cache_tests`, numa rodada com o cache do dono | as células do caminho e a memória contada |
| CA-09 | `nexum_gridrpg_tests` (a conta), `nexum_gridrpg_allocation_tests` (sem pedir memória, desde a T09) e `muonline_tests` (com os números do MU) | a célula e a posição em cada tick, e a memória contada |
| CA-10 | `nexum_gridrpg_tests` (cada linha da tabela), `nexum_gridrpg_allocation_tests` (sem pedir memória, desde a T10) e `muonline_tests` (com as mensagens do servidor em memória e, desde a T24, com um servidor que anda no próprio ritmo e recebe pedidos atrasados e, desde a revisão, cliques no meio do caminho) | a célula em cada tick, a memória contada e os pedidos enviados |
| CA-11 | `muonline_tests` (os vetores e as propriedades de cada pedido, com a sabotagem) | os bytes que chegam ao transporte |
| CA-12 | `muonline_tests` (ao vivo, no replay e com um servidor de teste), `nexum_gridrpg_tests` (o pedido repetido de outra célula, T15) e `nexum_gridrpg_allocation_tests` (sem pedir memória, T15) | os bytes enviados, a gravação, a célula encenada em cada tick e a memória contada |
| CA-13 | `muonline_tests` (os bytes fixos, as recusas e a sabotagem), as sementes do `muonline_recording`, o `muclient_replays_the_reference_recording`, o `muclient_refuses_a_recording_of_the_previous_version` (T14) e o `muclient_replays_the_walks_of_a_recording` (T15). Desde a T23, o `muonline_tests` confere também a caminhada da gravação de referência, porque o replay não compara onde o personagem está nem para onde vai cada ordem | o arquivo gravado, o motivo devolvido, o log e as células por onde o personagem passa no replay |
| CA-14 | `muonline_tests` (cliques de mentira no painel) | o que o painel desenhou e os bytes enviados |
| CA-15 | `muonline_tests` (eventos escritos no teste, tick a tick) | o lugar das marcas e o texto dos painéis |
| CA-16 | `muonline_tests` (as opções, cada recusa, a volta e o resumo) e, desde a T19, `nexum_gridrpg_tests` (a conta dos passos) e os testes do `MuClient`: `muclient_map_tool_walks_only_with_a_live_session`, `muclient_map_tool_takes_the_cells_of_walk`, `muclient_replays_the_walks_of_a_recording` e, no build de jogador, `muclient_player_build_refuses_walk`, com a sabotagem | a mensagem, o log, o código de saída e os pedidos enviados |
| CA-17 | `muonline_frame_allocation_tests`, nas duas rodadas do Windows, com a sabotagem: o cliente online, também no build de jogador, a conexão de verdade e a ferramenta do mapa, gravando e reproduzindo (T20) | a memória contada, e o que o cliente e o painel mostraram em cada quadro |
| CA-18 | `visual_proof_0009_map_tool` e, desde a T21, `muonline_tests` (quem anda na cena e o que a captura mostra dele), com a sabotagem | a imagem capturada, comparada com a aprovada, e os pixels dela |
| CA-19 | verificação manual minha, com o servidor no ar: o `openmu_muclient_walks`, o roteiro do log e o aviso provocado, com a saída no report; e, sem o servidor, `scripts/checks/tests/test_openmu_server_log.py` (o roteiro, com logs de exemplo e a sabotagem, T22) | o log do cliente e o do servidor |
| CA-20 | verificação manual minha, com os comandos e a saída copiados no report | o resumo do cliente e o log do servidor |
| CA-21 | verificação manual: a rodada do fluxo `fuzz-hour`, com o link no report | os jobs da rodada |
| CA-22 | verificação manual no fechamento | os documentos |

A etiqueta `[0009-CA-xx]` vai só nos programas e nos arquivos da coluna "Como é provado" (P-0050).

## Diagramas

```mermaid
sequenceDiagram
    participant D as Dono
    participant M as Ferramenta do mapa
    participant C as Cliente online (tick)
    participant S as Servidor ou replay
    D->>M: botão direito numa célula
    M->>C: andar até a célula
    C->>C: busca o caminho e corta em até 13 passos
    C->>S: comando de andar
    Note over C: começa a andar já
    alt o servidor aceita
        S-->>C: andar da origem ao destino
        C->>C: trecho confirmado, o próximo sai no fim dele
    else o servidor encurta
        S-->>C: andar até um destino menor
        C->>C: para nele, sem saltar
    else o servidor corrige
        S-->>C: posição corrigida
        C->>C: vai para lá, e o caminho acaba
    end
    C-->>M: a célula, a posição e o caminho, só para ler
```
