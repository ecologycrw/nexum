# Módulo: MU, Viewer

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O visualizador de modelos do modo de autoria: o `MuClient --authoring` abre um modelo do cache convertido, ou nenhum, desenha-o com as texturas e toca as animações dele, comandado pelo teclado e pelo mouse, que chamam os comandos dele, e troca de modelo com o programa aberto. Ele também faz a captura da cena de prova da fatia 4 e de um modelo do cache, sem janela. Desde a fatia 5, a área tem a lista dos modelos do cache, lida do índice num worker, e os painéis Modelos, Animações e Controles, painéis da casca das ferramentas ([ADR 0049](../adr/0049-imgui-no-engine-authoring.md)). A área só existe no build de desenvolvimento, e o build de jogador recusa as opções dela (INV-19). Ela junta as peças da engine ([Jobs](jobs.md), [Assets](assets.md), [Animation](animation.md), [Render](render.md) e a casca do `Engine/Authoring`) com as regras do MU de [MU: Assets](mu-assets.md); não lê nenhum arquivo original, só o cache (INV-08). A casca ainda não aparece na janela do `MuClient` (a T22 da fatia 5 a liga), e os inspetores e a velocidade de cada ação vinda dos dados do jogo ainda não existem.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Viewer` e só entra no build de desenvolvimento (`NEXUM_AUTHORING`). Nos dois builds, o `MuOnline` liga o `Nexum::Animation`, pelas regras dos clipes de `Mu/Assets`, e, por dentro, o `Nexum::Assets` e o `Nexum::Platform`. Só no build de desenvolvimento, o visualizador torna os dois públicos e liga também o `Nexum::Jobs` e o `Nexum::Authoring`, pelos painéis |
| `MuClient` | Games | o programa: a janela do visualizador (`App/Private/ViewerApp.cpp`) e a captura (`App/Private/ProofCapture.cpp`) |
| `muonline_viewer_test_cache` | Games | grava na pasta de build o cache que os testes do `MuClient` abrem, com os arquivos de `Tests/ViewerTestCache.hpp` |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Viewer/`: `ModelViewer.hpp`, `ModelList.hpp`, `ModelsPanel.hpp`, `AnimationsPanel.hpp`, `ControlsPanel.hpp`, `ViewerCamera.hpp` e `ViewerCapture.hpp`. O código fica em `Games/MuOnline/Private/Viewer/`.

## Conceitos

- **A linha de comando** (as opções ficam em [MU: Online](mu-online.md)): `MuClient --authoring --cache PASTA [--model NOME] [--textures NOME]...`. O `NOME` do modelo é o caminho dele no cache sem `models/` e sem a terminação (`monster/monster01`), como no `export` do `muimport`; sem o `--model`, o visualizador abre sem nenhum modelo (CA-13 da fatia 5). Cada `--textures` acrescenta uma pasta de texturas do cache (`monster` dá `textures/monster`), na ordem pedida, e vale para todo modelo aberto; sem a opção, as texturas de cada modelo são procuradas na pasta dele (`TextureFolderOfModel`). O `--authoring` não combina com `--connect`, `--replay` nem `--record`: a rede no modo de autoria chega com a parte 2 do M2.
- **O começo** (`App/Private/ViewerApp.cpp`): antes da janela, o `MuClient` monta o `--cache` no VFS e, com o `--model`, confere que o modelo existe; um cache ou um modelo que não existe termina com 1, sem abrir a janela. Depois ele abre a janela (960 × 720 pontos, escondida até o primeiro quadro), a placa de vídeo, os depósitos (256 malhas e 257 texturas, para um modelo de cada vez), os workers, a carga e a tela, nessa ordem, e abre o modelo do `--model`. Sem ele, o log diz que o visualizador abriu sem modelo.
- **`ModelViewer`** (`ModelViewer.hpp`), a tela:
  - o `Start` faz a tela sem modelo, que mostra só a cor de fundo (`kBackground`), e o `Open` manda a carga de um modelo, pelo nome, para um worker. Enquanto ela não termina, a tela mostra só a cor de fundo, e o `Loading()` responde que sim;
  - **a troca de modelo** (o `Open` com um modelo na tela): as malhas e as texturas do modelo mostrado voltam ao carregador na hora, e a tela fica só com a cor de fundo até o novo aparecer. O carregador lê um modelo de cada vez: um modelo pedido durante uma carga espera a carga acabar, e o modelo que carregou volta ao carregador sem aparecer; um pedido durante a espera toma o lugar do que esperava. O clipe volta ao primeiro e a câmera enquadra o modelo novo; a pausa, a velocidade, o fim e a luz continuam. O log diz cada passo. O xadrez das texturas que faltam é do carregador e fica;
  - cada quadro segue a ordem da [ARCHITECTURE](../ARCHITECTURE.md#o-quadro): os eventos vão ao `OnEvent`, e o `Frame` completa as tarefas dos workers que acabaram (`Poll`, todas as do programa, como a leitura da lista dos modelos), envia à placa o que foi lido, dentro do orçamento de 2 ms (`Step`), roda os ticks e monta o desenho, que só lê. O `Scene()` vai para o `WindowTarget::PresentScene`;
  - **um modelo que não abre** (um arquivo inválido ou que não se lê, a placa que recusa uma malha ou uma textura, mais malhas do que uma cena desenha, ou os workers que recusam a carga) deixa o visualizador aberto e sem modelo, só com a cor de fundo, como antes do pedido. O log avisa qual modelo não abriu e por quê ("could not open the model ..."), a leitura `Failure()` guarda o nome e o motivo até o próximo `Open`, e um modelo que esperava a vez carrega depois dele. Foi a decisão do dono na T19 da fatia 5; até ali, como na fatia 4, o `MuClient` terminava com 1. Só a captura continua terminando com erro;
  - cada malha recebe o estado e a luz do [MU: Assets](mu-assets.md) (`StateOfMesh` e `DrawingOfMesh`), com o `hasAlpha` e o `hasHoles` da textura carregada; as malhas `hid` e `H` ficam fora do desenho. A luz é a `kModelLight`, e a luz do corpo, 0,7 ([TD-0050](../TECH_DEBT.md));
  - a cada tick, o cursor do clipe anda com o `AdvanceCursor`; no desenho, a pose entre dois ticks vem do `CursorBetweenTicks` e do `DisplayedPose`, e a paleta, do `WritePalette` ([Animation](animation.md)), sempre com as regras dos clipes do MU (`kModelClipRules`, [MU: Assets](mu-assets.md)). Um tick que não moveu a animação (antes do primeiro, na pausa ou com a velocidade 0) é desenhado como está.
- **Os clipes de 0 ou 1 chave** (central, spec das animações, seção 7.1): um clipe de 1 chave mostra a própria chave 0. Nenhum arquivo real tem um clipe sem chaves, e o original fecharia ao desenhá-lo: o visualizador o lista, o log avisa quando o modelo carrega (com o número de cada clipe assim, contado a partir de 1), e o modelo fica na pose de referência, nunca com os ossos na identidade. Se nenhum clipe do modelo tem chaves, o modelo não é desenhado, e o log avisa só isso.
- **Os comandos** (`ModelViewer.hpp`): o que o visualizador faz com o modelo, a animação, a luz e a câmera fica num lugar só, nas funções públicas do `ModelViewer`: `Open` (o modelo pelo nome, como o `--model`), `ChooseClip` (o clipe pelo número, contado a partir de 0), `SetPaused`, `StepOneTick`, `SetSpeedSteps`, `SetEnd`, `SetLightOn` e `ResetCamera`. As teclas chamam esses comandos, e os painéis da casca chamam os mesmos (fatia 5). Só o `Open` pede memória; um comando da animação ou da câmera antes de o modelo aparecer não muda nada, e um clipe que o modelo não tem também não. O estado fica nas leituras: `Loading`, `ModelShown`, `ModelName` (o último modelo pedido), `Clips` (os clipes do modelo mostrado), `Clip`, `Cursor`, `SpeedSteps`, `Speed`, `End`, `Paused`, `LightOn` e `Camera`.
- **As teclas e o mouse** (fixos no código, [TD-0053](../TECH_DEBT.md)):

  | Entrada | O que faz |
  |---|---|
  | botão esquerdo e arrastar | gira a câmera em volta do modelo |
  | roda do mouse | aproxima e afasta |
  | `→` e `←` | próximo e anterior clipe; o novo começa na chave 0, sem mistura ([TD-0054](../TECH_DEBT.md)) |
  | Espaço | pausa e continua |
  | `.` | com a pausa, avança um tick |
  | `+` e `-` | a velocidade 0,05 chave por tick maior ou menor, de 0 a 5; começa em 0,25 ([TD-0055](../TECH_DEBT.md)) |
  | `E` | troca o fim do clipe entre `Repeat` e `StopAtEnd` |
  | `L` | liga e desliga o fator de direção da luz; desligado, a cor fica chapada |
  | `Home` | a câmera de volta ao começo |
  | `Esc` | fecha o visualizador |

  As teclas valem pela posição no teclado, qualquer que seja o layout ([Platform](platform.md)). Uma tecla segurada só repete a troca de clipe e a velocidade.
- **`ViewerCamera`** (`ViewerCamera.hpp`): gira em volta do centro do modelo na pose de referência, começa olhando a frente dele (do lado −Y, porque a frente do MU é −Y) 20° acima, com o Z para cima, e se afasta o bastante para o modelo caber. Ela não passa de 85° acima ou abaixo do centro, e a roda a deixa entre um décimo e 20 vezes a distância do começo. A câmera e os números dela são do próprio Nexum: o original não tem visualizador.
- **O título da janela** é fixo, "Nexum: model viewer" (`ModelViewer::Title`), em inglês, como os outros textos do programa. O `MuClient` o dá uma vez, antes de o primeiro quadro mostrar a janela, e nenhum quadro o muda (CA-13 da fatia 5). O que ele mostrava na fatia 4 (o modelo, o clipe, a chave, a velocidade, o fim, a pausa e a luz) fica nas leituras do `ModelViewer`, para os painéis.
- **A captura** (`ViewerCapture.hpp`): `MuClient --capture ARQUIVO.png --authoring` desenha sem janela, em 640 × 480, no tick 10 com α 0,5 e com a câmera do começo. Sem `--model`, o modelo é a cena de prova (CA-18): um boneco próprio, feito no código (`Private/Viewer/ProofPuppet.cpp`), com o tronco, o braço e a mão, um clipe de 4 chaves que levanta o braço e uma malha em cada estado (o tronco opaco, com o "F" que mostra uma imagem espelhada, o braço com furos que recorta e mistura, e o brilho somado na mão). Com `--cache` e `--model`, um modelo do cache, cuja captura fica fora do repositório (INV-17); a captura do cache sem o `--model` é recusada. A captura espera a carga por no máximo 60 s e grava a imagem num `.new` ao lado, que toma o lugar dela no fim (o `ReplaceFileBytes` do [Platform](platform.md)). Um modelo que não abre termina a captura com o motivo, e o `MuClient` com 1, para a prova falhar de verdade. A comparação com a imagem aprovada fica no teste `visual_proof_0004_model_viewer` ([VisualProof](visualproof.md)).
- **A lista dos modelos** (`ModelList.hpp`): ao nascer, ela dá a um worker a leitura do `cache.nxindex` pelo VFS, e o worker confere o índice inteiro (`ParseCacheIndex` do [Assets](assets.md)), então o quadro nunca espera pelo disco (INV-06). Os modelos são as entradas convertidas com resultado de modelo, cada uma com o nome que o `--model` aceita para o caminho dela (`ModelNameOfPath`, a regra do [MU: Assets](mu-assets.md) no sentido contrário), na ordem dos bytes dos nomes, e não na das fontes do índice. Um caminho que não dá um nome aceito, como `models/test/.nxmodel`, fica fora, com um aviso no log. A lista fica pronta quando um `Poll` da thread principal completa a tarefa (o do `ModelViewer::Frame`), e o log diz quantos modelos ela tem ("the list of models has N models, read from cache.nxindex"). Um índice que falta, que não se lê ou que é inválido, e os workers que recusam a tarefa, deixam a lista recusada (`Refused`), com o motivo (`Refusal`) no log e no painel, e o programa continua. A lista é lida uma vez: o VFS também lista os arquivos do cache uma vez só, ao abrir.
- **O painel Modelos** (`ModelsPanel.hpp`): um painel da casca, de nome fixo `Models`, com o texto "Modelos" no menu "Ferramentas", do lado esquerdo da arrumação padrão. De cima para baixo, ele mostra o modelo que não abriu e o motivo, a lista sendo lida ou o motivo de não haver lista e, com a lista, a busca, quantos modelos ela mostra ("2 de 2 modelos") e uma linha por modelo, marcada para o último modelo pedido (`ModelName`). A busca filtra por um trecho do nome, sem diferenciar as maiúsculas do ASCII, até 127 bytes, e só as linhas à vista são desenhadas (o `ImGuiListClipper` do ImGui). Um clique numa linha abre o modelo pelo `Open`, no lugar do anterior, e o escolhe na casca, com o tipo "Modelo" e o lugar dele na lista como valor; o modelo que já aparece ou carrega só é escolhido, e um que não abriu é aberto de novo. Os textos do painel são em português, como o menu da casca; os motivos vêm em inglês, com o nome do arquivo. Os comandos do painel (`Search` e `Choose`) não têm nada do ImGui, e só o `Draw` usa o ImGui, pelo `Nexum/Authoring/Gui.hpp`. Depois do primeiro quadro com a lista, que reserva o lugar das linhas, um quadro do painel não pede memória (INV-13).
- **O painel Animações** (`AnimationsPanel.hpp`): um painel da casca, de nome fixo `Animations`, com o texto "Animações" no menu, do lado esquerdo da arrumação padrão, em aba com o painel Modelos. Sem modelo na tela, ele diz "Nenhum modelo na tela."; com um, quantas animações o modelo tem e uma linha por clipe, contado a partir de 1, como no log, com as chaves ("Animação 2 (sem chaves)"), marcada para o clipe que toca. Só as linhas à vista são desenhadas. Um clique numa linha (o `Choose`) toca o clipe a partir da chave 0, como as setas (`ChooseClip`), e o escolhe na casca, com o tipo "Animação" (`kAnimationKindTitle`) e o número do clipe, contado a partir de 0, como valor. A escolha de um clipe é do modelo dele: quando o visualizador mostra outro modelo, ou nenhum, o painel a desfaz no quadro seguinte em que é desenhado, e uma escolha de outro tipo fica. Um quadro do painel não pede memória (INV-13).
- **O painel Controles** (`ControlsPanel.hpp`): um painel da casca, de nome fixo `Controls`, com o texto "Controles" no menu, embaixo da cena na arrumação padrão. No alto, o clipe que toca e a chave ("Animação 1 de 3, chave 0.25 de 4"), ou que não há modelo na tela; embaixo, um controle para cada tecla, que chama o mesmo comando dela: "Pausa" (Espaço), "Um tick" (`.`), "-" e "+" com a velocidade em chaves por tick (repetidos enquanto o botão fica apertado, como a tecla segurada), "Repetir" e "Parar no fim" (`E`), "Luz pela direção" (`L`) e "Câmera ao começo" (`Home`). Um controle cujo comando não mudaria nada aparece, mas não aceita o clique: "Um tick" sem a pausa, "-" na velocidade 0, "+" na maior e "Câmera ao começo" sem modelo. A pausa, a velocidade, o fim e a luz valem também sem modelo, como as teclas. O `Middle` dá o meio de cada controle no último quadro, onde os testes clicam. Um quadro do painel não pede memória (INV-13).
- **A marca do modo de autoria:** o `ModelViewer::Start` escreve no log um texto que só o build de desenvolvimento define (`NEXUM_AUTHORING_MARK`, em `Games/MuOnline/CMakeLists.txt`). Um teste o procura nos bytes do `MuClient`: o build de desenvolvimento o tem, e o de jogador não (CA-19 da fatia 4).

## Como usar

No Windows, com o build de desenvolvimento compilado e um cache feito pelo `muimport` ([guia de desenvolvimento](../setup/DEV.md#o-visualizador-de-modelos)):

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/monster01
```

O código de referência do quadro em 3D, com a carga nos workers, os ticks e o desenho que só lê, sem pedir memória, é o `ModelViewer` ([CONVENTIONS](../CONVENTIONS.md#código-de-referência)).

## Fontes da central

Todas com a base do cliente `c405ae907`, como no [plano da fatia 4](../../specs/0004-visualizador/plan.md#fontes-da-central-usadas):

| Comportamento | Fonte na central |
|---|---|
| Os clipes de 0 ou 1 chave e a pose de um clipe sem chaves | `docs/specs/render/animacoes.md` ("7.1 Ações com 0 ou 1 chave", recomendações 2, 3, 5 e 6) e `knowledge/render/2026-12-10-acoes-com-zero-ou-uma-chave.md` |
| Os eixos: Z para cima e a frente em −Y | `docs/specs/formatos/modelos-bmd.md` ("Eixos e rotações") |
| A pasta das texturas: a do modelo na maioria dos itens, e `Player` nos corpos | `docs/specs/formatos/texturas-ozj-ozt.md` ("Pastas por família de modelo") e `knowledge/formatos/2026-12-01-pastas-das-texturas-por-familia.md` |

As regras das animações e dos estados das malhas estão nas páginas do [Animation](animation.md) e do [MU: Assets](mu-assets.md). A câmera, as teclas, a velocidade padrão, a troca de clipe sem mistura, a textura de "falta" e a cena de prova são do próprio Nexum e não prometem o visual do original; a comparação de imagem com o original fica para o M3.

## Invariantes relevantes

- **INV-19:** a área só existe no build de desenvolvimento, e o teste da marca prova que o código dela não chega ao build de jogador.
- **INV-08 e INV-17:** o visualizador lê só o cache, e nenhuma captura de um modelo real entra no repositório.
- **INV-06:** o cache é montado antes da janela, e a leitura do modelo fica num worker; o quadro nunca espera pelo disco.
- **INV-13:** com o modelo na tela, um quadro não pede memória, a não ser o relatório do laço no log (CA-17 da fatia 4).
- **INV-04:** o desenho só lê o estado dos ticks.
- **INV-03:** as regras do MU ficam aqui e em `Mu/Assets`; a engine recebe só materiais e números neutros.

## Testes

- Em `Games/MuOnline/Tests/` (`muonline_tests`, só no build de desenvolvimento): `ModelViewerTest.cpp` (a carga com só o fundo, a câmera de frente, o `L`, as setas, o clipe sem chaves na pose de referência, a pausa, o `.`, o `+`, o `-`, o `E`, o mouse, o `Home`, o `Esc`, o modelo sem nenhum clipe com chaves, os comandos chamados direto, com a etiqueta `[0005-CA-12]`; com a `[0005-CA-13]`, o título igual por 100 ticks com o clipe tocando, a tela sem modelo, a troca que devolve as malhas e as texturas, as pastas de texturas de cada modelo e a troca pedida durante uma carga; e, com a `[0005-CA-11]`, o modelo inválido que deixa o visualizador aberto, o modelo que esperava por ele e os workers que recusam a carga), `ModelListTest.cpp` (`[0005-CA-11]`: a lista lida num worker que espera, em ordem e com os nomes do `--model`, a busca, o modelo escolhido que abre e fica escolhido para o Inspetor, o modelo que não abre no painel, o índice que falta, o índice cortado e só as linhas à vista desenhadas), `ViewerPanelsTest.cpp` (`[0005-CA-12]`: os clipes do modelo no painel Animações, o clipe escolhido que toca como pelas setas e fica escolhido para o Inspetor, a escolha desfeita quando o modelo muda, e cada controle do painel Controles, clicado onde o painel o desenhou, chamando o comando da tecla, com e sem modelo), `ViewerCameraTest.cpp` e `ViewerCaptureTest.cpp` (o boneco, o tick 10 com α 0,5, o tamanho da captura e, com a `[0005-CA-11]`, a captura de um modelo que não abre). A montagem comum fica em `ViewerSetup.hpp`, com o cache em memória; a do visualizador com a casca, que lê o texto dos painéis e dá os cliques de mentira, em `ViewerShell.hpp`; e o cache de teste do visualizador, em `ViewerTestCache.hpp`; o `ClientOptionsTest.cpp` confere a linha de comando sem o `--model` (`[0005-CA-13]`).
- `Games/MuOnline/Tests/ViewerFrameAllocationTest.cpp` (`muonline_frame_allocation_tests`, CA-17): depois de 3 quadros de aquecimento, 1.000 quadros com um modelo animando e um evento a cada 25 quadros, sem pedir memória.
- Os testes do `MuClient` em `Games/MuOnline/App/CMakeLists.txt` (CA-15, CA-18 e CA-19), com o cache que o `muonline_viewer_test_cache` grava (o `test/model`, o `test/broken`, que não é válido, a textura e o `cache.nxindex`): o visualizador abre e desenha, abre sem modelo (`[0005-CA-13]`), continua aberto com um modelo que não abre, cuja captura termina com 1 (`[0005-CA-11]`), procura as texturas nas pastas pedidas, na ordem, e só nelas, termina sem janela com um modelo ou um cache que não existe, recusa as combinações de opções, captura a cena de prova e um modelo do cache, e o build de jogador recusa as opções. O `muclient_has_the_authoring_mark_only_in_the_development_build` procura a marca nos dois builds.
- A prova visual `visual_proof_0004_model_viewer` (`tests/visual`), com a imagem aprovada pelo dono e até 30 pixels acima da tolerância ([TD-0056](../TECH_DEBT.md)).

## Itens provisórios

- [TD-0050](../TECH_DEBT.md): a luz do corpo fixa em 0,7, sem mapa.
- [TD-0051](../TECH_DEBT.md), [TD-0058](../TECH_DEBT.md) e [TD-0059](../TECH_DEBT.md): o brilho só pela letra `R`, sem os dados de cada monstro (M1), objeto (M3) e item (M8).
- [TD-0053](../TECH_DEBT.md): as teclas fixas no código.
- [TD-0054](../TECH_DEBT.md): a troca de clipe sem mistura.
- [TD-0055](../TECH_DEBT.md): a velocidade escolhida no visualizador.
- [TD-0056](../TECH_DEBT.md): a cena de prova aceita até 30 pixels acima da tolerância.
- [TD-0046](../TECH_DEBT.md): sem `--textures`, só a pasta do próprio modelo; a escolha certa de cada família ainda não existe.
