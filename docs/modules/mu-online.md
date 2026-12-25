# Módulo: MU, Online

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O que liga o servidor ao quadro do `MuClient`. O cliente online roda a fila de eventos e a [visão do mundo](mu-world.md), e fala com o servidor só por um contrato, o adaptador de servidor ([ADR 0035](../adr/0035-adaptador-de-servidor-gravacao-e-replay.md) e, para os comandos do jogador, [ADR 0055](../adr/0055-comandos-no-contrato-e-mucap-2.md)). Esse contrato tem duas implementações: o OpenMU ao vivo, que junta o transporte, a [sessão](mu-session.md) e a [tradução](mu-translate.md), e o replay de uma [gravação](mu-recording.md). Também ficam aqui o transporte de verdade e as opções da linha de comando do `MuClient` (`Mu/App`). Nada aqui lê relógio: cada chamada traz a hora do quadro.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Online` e `Mu/App` |
| `MuClient` | Games | o programa, em `Games/MuOnline/App` |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Online/` e `Games/MuOnline/Public/Mu/App/ClientOptions.hpp`.

## Conceitos

- **`ServerAdapter`** (`ServerAdapter.hpp`): o contrato entre o cliente online e o servidor.
  - `Start(now)` começa a sessão.
  - `TakeEvents(now, fila)`, no passo 2 do quadro, põe na fila os eventos que chegaram, cada um com a época, sem nunca esperar pela rede ou pelo disco.
  - `AdvanceClock(now)`, no passo 3, roda os relógios de parede do servidor.
  - `Walk(comando, now)`, dentro do tick e depois dos eventos, manda o personagem andar. O comando é um valor neutro ([MU: World](mu-world.md)). A resposta diz se ele saiu: não sai fora do mundo, quando a conexão o recusa (e a sessão termina com o motivo) nem num replay.
  - `TickEnded(visão, contagens, now)` é o aviso do fim de cada tick que teve algo, depois dos comandos: quantos eventos ele tirou da fila (aplicados ou descartados), quantos comandos saíram e como a visão ficou.
  - `CurrentEpoch()`, `Status()` e `Summary(now)` dão a época atual, o estado e as palavras do servidor para a última linha.

  O estado é um de quatro: conectando, no mundo, terminou ou falhou, este com o motivo. O painel Em volta da ferramenta do mapa mostra esse estado ([MU: MapTool](mu-maptool.md)). O contrato não sabe de bytes, de conexões nem de arquivos, e nunca vê a conta nem a senha.
- **`LiveServer`** (`LiveServer.hpp`): o OpenMU 106.3 ao vivo. Recebe as opções da sessão (com a conta e a senha) e o `Transport` quando nasce. Entrega os eventos da rede à sessão, entra no mundo quando os dados do personagem chegam e traduz as mensagens do mundo. O comando de andar vira o pacote ([MU: Translate](mu-translate.md)) e sai pela fila única da sessão. Com um `Recorder` ([MU: Recording](mu-recording.md)), avisa o gravador da entrada no mundo, de cada mensagem do mundo antes da tradução, de cada mudança de época e de cada tick com eventos. O gravador ainda não é avisado dos comandos ([TD-0038](../TECH_DEBT.md)): um tick só com um comando não entra na gravação. O `Summary` dá os pings enviados.
- **`ReplayServer`** (`ReplayServer.hpp`): o replay de uma gravação já lida e conferida, que precisa viver mais que ele. Os registros vêm em grupos, cada um terminado pela entrada no mundo, por um tick ou pelo fim. Cada grupo é entregue no passo 2 do primeiro quadro em que chegou a hora do seu último registro, contada desde o `Start`: as mensagens vão para a mesma tradução, e as mudanças de época mudam a época atual. Depois de um grupo com tick, o replay espera o tick seguinte do cliente. Nesse tick, ele confere a quantidade de eventos e, quando o registro seguinte é um ponto de controle, a impressão do estado, os objetos e os itens. Só então entrega o próximo grupo. Assim, o agrupamento por tick é o da sessão gravada, seja qual for o ritmo dos quadros.
  - Nada sai de um replay: uma ordem de andar durante ele não faz nada.
  - Uma diferença vira o estado "falhou", com a mensagem no log (categoria `replay`), como "the tick 2 at 340000 us took N events in the recording, but M in the replay".
  - O fim da gravação vira o estado "terminou": "the replay reached the end of the recording, where the client ended it: every tick and checkpoint matched".
  - O `Summary` dá "the replay checked N messages, N ticks and N checkpoints". Os ticks depois do fim não são conferidos. Entregar e conferir os registros não pede memória: só uma diferença monta a sua mensagem, uma vez.
- **`Transport`** (`Transport.hpp`): o que o `LiveServer` precisa da rede: a `SessionLink` da sessão e um jeito de entregar à sessão os eventos que chegaram (`Deliver`). Os testes trazem o seu, com as mensagens na memória (`Tests/ScriptedTransport.hpp`).
- **`NetworkTransport`** (`NetworkTransport.hpp`): o transporte de verdade. Abre uma `Connection` do [Net](net.md) para cada endereço, cada uma com um `ClientCodec` novo, e guarda a época de cada uma. Só uma conexão fica aberta por vez.
- **`OnlineClient`** (`OnlineClient.hpp`): fica só com o que é do jogo: a fila de eventos, a visão do mundo e o tempo pedido no mundo. No passo 2 do quadro (`TakeEvents`), tira os eventos do servidor, sem aplicar. No passo 3 (`AdvanceClock`), roda os relógios do servidor. Em cada tick, a janela chama o `Tick`, que roda as partes dele em ordem:
  - o `ApplyEvents` aplica os eventos em ordem. Antes disso, descarta e conta cada evento de uma época mais velha que a `CurrentEpoch()` do servidor, e o log registra o descarte uma vez por tick;
  - o `Walk` dá um comando ao servidor e o conta, se ele saiu. Hoje, o jogo ainda não manda nenhum: só os testes o chamam;
  - o `EndTick` avisa o servidor do fim do tick, se houve algum evento ou comando.

  O `Status` diz se o servidor falhou ou terminou, ou se o cliente já ficou no mundo o tempo pedido. O `Summary` é a última linha do log, como "the session ends: 180 s in the world, pings sent: 9, objects in view: 6".
- **As opções do `MuClient`** (`ClientOptions.hpp`):
  - `--connect HOST:PORT` (o Connect Server; vem com `--account`), `--account NOME`, `--server ID` e `--character NOME` (sem eles, o primeiro da lista) e `--world-seconds N` (encerra com sucesso depois de N segundos no mundo);
  - só no build de desenvolvimento: `--record ARQUIVO` (grava a sessão no mundo; vem com `--connect`), `--server-version TEXTO` (de 1 a 64 bytes, para o cabeçalho; vem com `--record`) e `--replay ARQUIVO` (reproduz sem servidor; não vem com as opções do caminho até o mundo, nem com `--record` ou `--capture`). O build de jogador recusa as três, como recusa o `--capture`;
  - também só no build de desenvolvimento, o visualizador de modelos ([MU: Viewer](mu-viewer.md)): `--authoring` (sem valor; vem com `--cache`, e sem `--connect`, `--replay` e `--record`), `--cache PASTA` (a pasta do cache convertido), `--model NOME` (o caminho do modelo no cache sem `models/` e sem a terminação, como `monster/monster01`; sem ele, o visualizador abre sem nenhum modelo), `--textures NOME`, uma vez para cada pasta de texturas do cache, na ordem pedida, para todos os modelos abertos, e `--user-folder PASTA`, a pasta onde a janela do visualizador lê e grava a arrumação das ferramentas, no lugar da pasta de usuário do programa (os testes a usam; a captura não a aceita). Com `--capture`, o `--authoring` captura o modelo, que então precisa do `--cache` e do `--model`, ou, sem `--cache`, `--model` e `--textures`, a cena de prova do visualizador; com o `--tools` (sem valor; só com `--capture` e `--authoring`, sem `--cache`, `--model` e `--textures`), a cena de prova com as ferramentas do visualizador por cima; e, com o `--parts` (sem valor; só com `--capture` e `--authoring`, sem `--cache`, `--model`, `--textures` e `--tools`), a cena de prova com o boneco em peças sobre um esqueleto sem malhas (CA-07 da fatia 6). Os nomes do modelo e das pastas precisam formar caminhos do cache ([MU: Assets](mu-assets.md)). Um erro nessas opções termina com 2, e o build de jogador recusa as sete;
  - também só no build de desenvolvimento, a ferramenta do mapa ([MU: MapTool](mu-maptool.md)): `--map` (sem valor; vem com `--authoring` e `--cache`), que a abre no lugar do visualizador. Com ele, o `--authoring` aceita também uma sessão: as opções do caminho até o mundo, o `--record`, o `--server-version` e o `--replay`, com as mesmas regras entre elas e os mesmos motivos de recusa. Aceita ainda o `--user-folder`, o `--frames` e o `--gpu-driver`, e recusa, cada uma pelo nome, as opções do visualizador (`--model`, `--textures`, `--tools` e `--parts`). Com o `--capture`, sai a cena de prova da ferramenta do mapa, com um mapa e uma sessão próprios: vem sem `--cache`, `--user-folder`, `--frames` e as opções de uma sessão.

  A senha nunca vem pela linha de comando: o `MuClient` a lê com o `ReadHiddenLine` do [Platform](platform.md), sem eco (`ReadSessionOptions`, em `App/Private/ClientSession.hpp`). Uma senha vazia ou com mais de 20 bytes é recusada antes de qualquer conexão.

## Como usar

A sessão do programa é a `ClientSession` (`Games/MuOnline/App/Private/ClientSession.hpp`), a mesma para as duas janelas que podem ter uma: a tela da fundação (`FoundationApp.cpp`) e a [ferramenta do mapa](mu-maptool.md) (`MapApp.cpp`). O `MakeOnlineParts` monta o servidor (o `LiveServer` com o transporte que recebe, ou o `ReplayServer` que o `RecordingTools` dá) e o `OnlineClient`, e a janela roda os passos dele no quadro: a tela da fundação, pelo `FoundationScreen::Attach`, e o mapa, no próprio `Iterate`. Depois de cada quadro, o `Check` diz se a sessão acabou e com que resposta. O `End` a termina, uma vez só: aplica os eventos que ainda esperam um tick e dá ao servidor o aviso do fim dele, sem nenhum comando, pergunta de novo o estado, termina a gravação e escreve o resumo. Uma sessão que falhou dá sempre o código de erro, mesmo quando só esses últimos eventos mostram a falha, como no replay que acha a diferença ao fechar ([P-0063](../PROPOSALS.md)). Um replay que o cliente encerra antes do fim da gravação, pelo `--frames` ou com a janela fechada, conferiu só uma parte dela: o cliente encerra com erro, com a linha "the replay stopped before the end of the recording, so it checked only a part of it". A ligação com o `--record` e o `--replay` fica em `Games/MuOnline/App/Private/RecordingTools.cpp`, compilado só com `NEXUM_AUTHORING`: antes da senha, ele lê a gravação do `--replay` ou escreve o cabeçalho do `--record`, e, depois do último quadro, escreve o arquivo e dá a última linha, como "client: wrote the recording to PATH: 23 messages, 6 ticks and 2 checkpoints". Para entrar num OpenMU local, gravar e reproduzir, siga o [DEV.md](../setup/DEV.md#o-servidor-de-teste-do-openmu).

**A janela sem a tela preta** ([P-0010](../PROPOSALS.md)): o `MuClient` liga a placa de vídeo antes de abrir a janela, abre-a escondida (`OpenHiddenWindow`, em `Games/MuOnline/App/Private/ClientStart.hpp`) e, no primeiro quadro, o `ShowWithFirstFrame` tenta desenhar nela ainda escondida. Se a placa desenha (o Direct3D 12 no Windows), a janela aparece com a imagem pronta; se ela pula o quadro (o Vulkan no Windows), a janela aparece e o mesmo quadro é enviado logo em seguida. Depois do primeiro quadro, o laço volta à regra de não enviar quadro à janela que não aparece. A tela da fundação e as ferramentas de autoria, pela janela delas ([MU: Viewer](mu-viewer.md#conceitos)), começam assim.

## Fontes da central

O cliente online e o replay não reproduzem nada novo: eles só põem a sessão, a tradução e a visão no quadro da [ARCHITECTURE](../ARCHITECTURE.md#o-quadro), e o replay é do próprio Nexum ([MU: Recording](mu-recording.md)). As fontes de cada peça estão nas páginas delas. O servidor de teste segue a spec de protocolo, §10, e o achado `2026-11-21-versao-docker-para-testes.md`: a imagem 0.10.1 fixada pela impressão digital, o `-demo`, o resolvedor de IP e as contas de teste.

## Invariantes relevantes

- **INV-06:** o quadro nunca espera pela rede nem pelo disco: o transporte só tira e põe nas filas, e a gravação é lida antes da janela e escrita depois do último quadro.
- **INV-04 e a ordem do quadro:** os eventos são aplicados no tick, antes dos sistemas; o desenho só lê.
- **INV-09:** os eventos são aplicados em ordem, com a época, e os de uma época velha são descartados antes de chegar à visão. Um comando sai pela mesma fila única do ping, e só no mundo.
- **INV-18:** o contrato e o gravador nunca veem os bytes que a sessão envia.
- **INV-13:** o quadro com mensagens de rede chegando, gravando ou reproduzindo não pede memória (CA-11 da fatia 1 e CA-10 da fatia 2).
- **CA-12 da fatia 1:** a senha não passa pela linha de comando, pelo disco nem pelo log.

## Testes

- Em `Games/MuOnline/Tests/` (`muonline_tests`): `OnlineClientTest.cpp` (o cliente com o `LiveServer` e um transporte de teste, um adaptador de teste que prova que o cliente aplica os eventos em ordem sem saber de onde vêm, o descarte pela época e, na fatia 9, os bytes de cada pedido de andar no transporte, contra os vetores da central, e o comando e o fim do tick pelo contrato), `ReplayServerTest.cpp` (o ritmo, os grupos, as diferenças com a mensagem certa, o fim, a repetição e a gravação de referência), `NetworkTransportTest.cpp`, com o servidor local do [Net](net.md), e `ClientOptionsTest.cpp`, inclusive as opções do visualizador, as da ferramenta do mapa e as combinações recusadas. O `MapSessionTest.cpp` prova a `ClientSession` na janela do mapa ([MU: MapTool](mu-maptool.md#testes)), e o `SessionEndTest.cpp`, com a etiqueta `[0009-CA-04]`, prova nas duas janelas o código de saída e o log do replay que acha a diferença só ao fechar, no último quadro do `--frames` ou a pedido do sistema. Para parar entre a chegada dos eventos e o tick deles, os quadros do teste têm a hora dada (`FoundationApp::Frame` e `MapApp::Frame`).
- `Games/MuOnline/Tests/FrameAllocationTest.cpp` (`muonline_frame_allocation_tests`): 1.000 quadros com 5 mensagens do mundo em cada um, gravando e reproduzindo, sem pedir memória. No Windows, ele roda também uma segunda vez, `muonline_frame_allocation_tests_direct3d12`, com o Vulkan escondido, e o caso `[0007-CA-02]` do `FrameAllocationTest.cpp` confere que o dispositivo abriu no Direct3D 12 ([CONVENTIONS](../CONVENTIONS.md#testes), P-0051).
- Os testes do `MuClient` em `Games/MuOnline/App/CMakeLists.txt`: a senha lida da entrada, a senha longa demais, a recusa de `--password`, a gravação de uma sessão que não chega ao mundo e o replay dela, o replay de duas sementes do fuzzing e o da gravação de referência, as recusas de um caminho que não dá para escrever e de um arquivo que não é uma gravação, e, no build de jogador, a recusa das três opções. Os testes do visualizador estão na página [MU: Viewer](mu-viewer.md).
- **A gravação de referência** (`Games/MuOnline/Tests/Recordings/openmu-two-players.mucap`): cerca de 20 s no OpenMU 0.10.1 local, com a `test1Dk` entrando na visão e saindo. É reproduzida nos 3 sistemas, num teste da biblioteca, sem relógio de parede, e no `muclient_replays_the_reference_recording`, no ritmo gravado. Para refazê-la, veja o [DEV.md](../setup/DEV.md#refazer-a-gravação-de-referência).
- **Contra um OpenMU de verdade** (`tests/integration/openmu`, etiqueta `openmu`): 3 minutos no mundo com a conta `test0`, a senha errada com a `test1`, e o `openmu_muclient_records_and_replays`, que grava 20 s com a `test0` e reproduz sem servidor, com as mesmas contagens, as mesmas linhas do mundo e a conta fora do arquivo. O `openmu_muclient_map_tool`, só no build de desenvolvimento, fica 10 s no mundo com a `test0` na [ferramenta do mapa](mu-maptool.md) e confere pelo log que o mapa do personagem abriu, com ele e os objetos em volta. Eles só rodam quando a variável `NEXUM_OPENMU_ADDRESS` diz o endereço do Connect Server; sem ela, como na CI, o CTest os marca como pulados.

## Itens provisórios

- [TD-0032](../TECH_DEBT.md): a conta, o servidor e o personagem vêm da linha de comando, e a senha do terminal, até a tela de login do M6.
- [TD-0033](../TECH_DEBT.md): o mapa é dado por pronto assim que os dados do personagem chegam.
- [TD-0034](../TECH_DEBT.md): o teste de integração roda só no computador do dono.
- [TD-0038](../TECH_DEBT.md): os comandos do jogador saem ao vivo, mas ainda não entram na gravação nem vêm dela no replay.
- [TD-0040](../TECH_DEBT.md): o `LiveServer` avisa o gravador da época só no passo 2 do quadro, o único em que ela muda hoje. Se ela mudar em outro passo (a troca de mapa ou a reconexão), o aviso também precisa vir antes de cada tick.
