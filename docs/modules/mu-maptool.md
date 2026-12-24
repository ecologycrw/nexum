# Módulo: MU, MapTool

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A ferramenta do mapa do modo de autoria, que mostra um mapa do cache visto de cima. O `MuClient --authoring --map` a abre numa janela, no lugar do visualizador de modelos ([TD-0077](../TECH_DEBT.md)), sozinha, com uma sessão ao vivo ou com uma gravação. A área nasceu na fatia 8 e tem a lista dos mapas do cache e a abertura de um deles, as duas lidas num worker, e quatro painéis: o Mapa, que mostra o mapa aberto, com o zoom, o arrasto e, numa sessão, a marca do personagem e a de cada objeto em volta dele; o Mapas, que lista os mapas e abre um; o Camadas, com as cores, as contagens e as chaves; e o Em volta, com o estado da sessão, o personagem e a lista dos objetos. Um clique no mapa escolhe um objeto ou uma célula, e o Inspetor da casca mostra os dados do que foi escolhido. Só os painéis e os inspetores usam o ImGui. A área só existe no build de desenvolvimento (INV-19). Ela não lê nenhum arquivo original, só o cache (INV-08), e nunca vê um pacote.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/MapTool`, só no build de desenvolvimento; usa o `Nexum::Jobs`, pelos workers, o `Nexum::Assets`, pelo VFS, pelo índice e pela grade de células, o `Nexum::GridRpg`, pela grade do mapa, o `Nexum::Render`, pela textura da imagem, e o `Nexum::Authoring`, pelos painéis, pela arrumação, pela escolha e pelos inspetores |
| `MuClient` | Games | o programa: a ferramenta na janela (`App/Private/MapApp.cpp`), com a janela e os arquivos que toda ferramenta de autoria usa (`App/Private/ToolWindow.hpp` e `ToolFiles.hpp`, na página [MU: Viewer](mu-viewer.md#conceitos)) a sessão que a tela da fundação também usa (`App/Private/ClientSession.hpp`, na página [MU: Online](mu-online.md#como-usar)) e a captura da cena de prova (`App/Private/ProofCapture.cpp`, com as outras duas) |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/MapTool/`: `MapList.hpp`, `MapOpening.hpp`, `MapLayers.hpp`, `MapView.hpp`, `MapImage.hpp`, `MapPanel.hpp`, `MapsPanel.hpp`, `LayersPanel.hpp`, `MapChoice.hpp`, `CellInspector.hpp`, `ObjectInspector.hpp`, `ObjectNames.hpp`, `SessionMap.hpp`, `ObjectMarks.hpp`, `AroundPanel.hpp`, `MapArrangement.hpp`, `MapTools.hpp` e `MapCapture.hpp`. O código fica em `Games/MuOnline/Private/MapTool/`. O `Games/MuOnline/areas.txt` deixa a área usar `Assets`, `Characters`, `Online` e `World`. Da `Online`, ela só usa o estado do servidor (`ServerAdapter`).

## Conceitos

- **As ferramentas juntas** (`MapTools.hpp`): a casca com os quatro painéis, o Inspetor, os dois tipos de escolha, a lista e a abertura. É o que a janela do `MuClient` mostra, e os testes rodam o mesmo sem janela. Um quadro dela (`Frame`) faz, nesta ordem: abre o primeiro mapa, segue o mapa da sessão (`FollowWorld`), solta a escolha que sumiu (`DropGone`) e desenha os painéis na lista 2D.
  - **o primeiro mapa da lista abre sozinho,** quando ela chega e ninguém pediu um mapa. Com uma sessão, não: quem diz o mapa é o personagem;
  - **o `Esc`** fecha a ferramenta, menos quando a casca usa a tecla, como com o menu "Ferramentas" aberto, que ele então fecha (`OnEvent`);
  - **o mapa na tela** (`ShownMap`) é o último pedido, quando a imagem dele está no último quadro das ferramentas. Ele chega um quadro depois da leitura, porque os painéis desenham antes.
- **O programa** (`App/Private/MapApp.cpp`): antes da janela, o `MuClient` monta o `--cache`; uma pasta que não existe termina com 1, sem abrir a janela. A janela tem 1.280 × 768 pontos, o tamanho para o qual a arrumação foi escolhida, e o título "Nexum: map tool". O quadro segue a ordem da [ARCHITECTURE](../ARCHITECTURE.md#o-quadro): as ferramentas no passo 1, a rede e os relógios de parede da sessão no 2 e no 3, as leituras dos workers no 4, os ticks, que aplicam os eventos, no 5, e o desenho no 6. Por isso, o que um tick traz aparece nos painéis do quadro seguinte. Uma janela fora da tela espera o próximo tick, e a sessão segue no ritmo dela. Sem uma sessão, a visão do mundo fica vazia. No fim, as ferramentas param primeiro, depois os workers, que esperam uma leitura que ainda corre, a sessão, que fecha a conexão, e só então o cache e a janela.
- **A captura** (`MapCapture.hpp`): `MuClient --capture ARQUIVO.png --authoring --map` desenha sem janela, em 1280 × 768, as ferramentas de verdade, na arrumação padrão, sobre uma cena de prova feita no código (`Private/MapTool/ProofMap.cpp`), sem nada do jogo. Ela vem sem `--cache`, sem sessão e sem `--user-folder`.
  - **o mapa** tem 45 × 41 células, com uma região de cada atributo, quatro células com dois atributos, o desenho em forma de "F" e o personagem na célula do meio. Ele chega às ferramentas como o de um cache: a cena monta um índice e uma grade em memória (`Mu/ProofFiles.hpp`, que o boneco do visualizador também usa), e a lista e a abertura os leem nos workers. Na largura, ele é um pouco maior que o painel: um mapa que coubesse inteiro ficaria do tamanho do painel, e não com 16 pixels por célula;
  - **a sessão** é um servidor que só diz que está no mundo e uma visão do mundo com os eventos da cena: o personagem, outro jogador, um monstro parado e um andando. Os nomes também são da cena, e não do `characters.json`;
  - **a célula do personagem** é escolhida sem o ponteiro (`MapTools::ChooseCell`), porque um clique ali escolheria a marca dele;
  - **sempre a mesma imagem:** o primeiro quadro pede o mapa, a captura espera os workers sem desenhar, por no máximo 60 s, e depois desenha 6 quadros de 40 ms. Nada depende da hora, do computador, da pasta ou de um arquivo. Sem o mapa no último quadro, ela termina com o motivo, e o `MuClient`, com 1.
- **O que pede memória** (INV-13): nenhum quadro comum, com a sessão andando, os painéis abertos e a pessoa usando o mapa. Ficam fora dessa regra, porque só acontecem uma vez ou quando algo muda: o começo do programa; abrir um mapa, com a leitura e a imagem dele, também quando o personagem troca de mapa; mudar uma camada, que refaz a imagem; os primeiros quadros de cada janela, texto ou gesto; mais objetos na visão, ou mais linhas numa lista, do que já houve; e o fim da sessão, com o resumo no log.
- **O quadro com a hora dada** (`MapApp::Frame`): o `Iterate` só lê o relógio e o chama. Os testes o chamam com os tempos deles e, na medição da memória, com outro desenho no lugar do da janela.
- **A sessão no programa** (`--connect` ou `--replay`): o cache é aberto antes de tudo, então um que não abre termina o programa sem perguntar a senha nem mexer no arquivo do `--record`. O resto é igual ao da tela da fundação: a senha no terminal, a gravação, o resumo no log e o código de saída.
  - **a sessão que acaba não fecha a janela:** se ela cai, é recusada ou chega ao fim da gravação, os painéis ficam como ela os deixou, e o Em volta diz o estado e o motivo. A gravação e o resumo terminam nessa hora, e não quando a janela fecha. Quem fecha é a pessoa, e o código de saída é o da sessão: 1 se ela falhou, 0 se não;
  - **com `--frames` ou `--world-seconds`,** que pedem para o programa terminar sozinho, o fim da sessão também o termina, como na tela da fundação. É assim que os testes o rodam sem ninguém na frente;
  - **fechar no meio** termina a sessão: ao vivo, com 0; um replay antes do fim da gravação, com 1, porque só conferiu uma parte dela.
- **A lista dos mapas** (`MapList`): ao nascer, ela dá a um worker a leitura do `cache.nxindex`, que é conferido inteiro (`ParseCacheIndex`). Os mapas são as entradas com o resultado "células" cujo caminho o `AttributeGridCacheName` do [MU: Assets](mu-assets.md) dá, cada um pelos dois números desse caminho: o da pasta e o da grade. Uma grade de células com outro nome fica fora, com um aviso no log, e não derruba a lista.
- **A ordem da lista:** pelo número da pasta, então a 9 vem antes da 10. Dentro da pasta, vem primeiro a grade base, a que tem o número da pasta, e depois as variantes de estado, na ordem dos números delas.
- **O mapa pedido** (`MapOpening` e `AskedMap`): o `Open` pede um mapa, e o `Asked` mostra o último que foi pedido e em que pé ele está: nenhum, lendo, aberto ou recusado. Um worker lê a grade, confere (`ParseCellField`), conta as células de cada camada (`AskedMap::counts`) e a entrega como a `AttributeGrid` do kit ([Kit: Grid](kit-grid.md)), sem copiar as células. Pedir de novo o mapa aberto, ou o que está sendo lido, não lê nada; pedir de novo um recusado lê outra vez. Cada abertura tem um número (`AskedMap::opening`): o mesmo mapa, aberto de novo depois de outro, é lido de novo e pode ter outras células. Por isso, o que se faz com uma grade, como a imagem dela, se reconhece por esse número, e não pelos do mapa.
- **Trocar de mapa:** o anterior sai na hora, com a grade dele. Uma leitura que ainda estava em andamento não tem mais a quem se entregar, então um mapa que chega atrasado nunca aparece com o número de outro. Se ela ainda estava na fila, nem é feita.
- **Fechar a ferramenta com uma leitura pendente:** é o mesmo caso. O que o worker leu sai junto com a tarefa, no próximo `Poll` ou quando os workers param, e nada vai para o log. Quem faz isso, para a lista e para o mapa, é o `CacheReading`, em `Private/MapTool`: a tarefa olha para quem espera por ela sem segurá-lo.
- **As camadas de cor** (`MapLayers.hpp`): um lugar só para as cores do mapa, a ordem delas e os nomes dos atributos em português. As cores são uma escolha do dono, aprovada na imagem da cena de prova, e se distinguem também para quem tem daltonismo; as marcas se distinguem pela forma. Cada atributo com cor é uma camada: sem chão, sem passagem, água, altura especial, ação e zona segura, nessa ordem. Uma célula tem a cor do primeiro atributo dela com a camada ligada (`LayersOn`), ou a do chão. A marca de personagem e a câmera alta não têm cor, só nome. Há mais duas camadas:
  - **o chão,** que também se desliga: uma célula sem nenhuma camada ligada fica então sem cor (`kNoColor`), e o fundo do painel aparece. Assim dá para ver, por exemplo, só a água;
  - **"só o cliente anda",** as células que a regra do cliente aceita e a do servidor não (`OnlyClientWalks`, do [MU: World](mu-world.md)). Ela pinta por cima de todas as cores e começa desligada, porque as esconderia.
- **As contagens** (`CountLayers` e `LayerCounts`): quantas células cada camada tem, contadas uma vez, no worker que lê o mapa, porque um mapa pode ter 16 milhões delas. O número de um atributo é o de todas as células que o têm, e não só o das que mostram a cor dele: uma célula com a zona segura e sem passagem conta nas duas, então a soma das linhas pode passar do total do mapa. O do chão é o das células sem nenhum atributo com cor. As chaves não mudam as contagens.
- **A vista do mapa** (`MapView`): o que o painel mostra, sem nada do ImGui: quantos pixels tem cada célula, que ponto do mapa está no meio, as camadas ligadas e as contas entre a célula e a tela, que tudo o que for desenhado sobre o mapa usa (`PlaceOf`, `MiddleOf` e `CellAt`). X cresce para a direita, e Y, para cima.
  - **o zoom** vai do mapa inteiro no painel até 32 pixels por célula, em torno do ponteiro. Um mapa tão pequeno que caiba inteiro com 32 fica com 32. O mapa inteiro fica no meio e segue o tamanho do painel;
  - **o meio do painel é sempre um ponto do mapa,** então nem o arrasto nem o zoom o perdem de vista, e qualquer célula pode ir para o meio (`CenterOn`);
  - **as bordas em pixels inteiros:** com um número inteiro de pixels por célula, o canto do mapa fica num pixel inteiro, e nenhuma borda corta um pixel. Fora disso ele não é arredondado, porque o erro se somaria a cada passo do zoom;
  - um mapa aberto aparece inteiro, e as camadas ligadas continuam de um mapa para o outro;
  - **o lugar vazio** (`FollowEmpty`): para a grade que falta no mapa da sessão, a vista tem 256 × 256 células sem nenhum atributo, todas as que o servidor pode dizer, porque ele manda cada lado num byte.
- **A imagem do mapa** (`MapImage`): um pixel por célula, já com o Y para cima, enviada ao depósito como textura nítida ([Render](render.md#conceitos)). Ela só é refeita quando a abertura ou as camadas mudam, e a textura antiga volta ao depósito antes da nova. Sem um mapa aberto, não há imagem.
- **O painel Mapa** (`MapPanel.hpp`): um painel da casca, de nome fixo `Map`, com o texto "Mapa" no menu, no centro da arrumação padrão. A roda do mouse aproxima e afasta, e arrastar com o botão esquerdo move o mapa. Um aperto que nunca passou do limite de arrasto do ImGui é um clique: ele escolhe a célula onde o botão subiu, a mesma que a linha de baixo diz. Um arrasto não escolhe nada, nem quando volta ao ponto de onde saiu ou é tão rápido que acaba no mesmo quadro; um clique ao lado do mapa também não, e a escolha de antes fica. A partir de 8 pixels por célula, aparecem as linhas da grade. A linha de baixo diz a célula sob o ponteiro ("Célula (130, 128), valor 5: sem passagem, zona segura"), com todos os atributos, também os de camadas desligadas; sem uma célula sob o ponteiro, o tamanho do mapa. Sem mapa, o painel diz por quê, e nada do mapa anterior aparece. As marcas da sessão estão descritas abaixo.
- **O painel Mapas** (`MapsPanel.hpp`): de nome fixo `Maps`, no lado esquerdo. Diz quantos mapas a lista tem e mostra uma linha por mapa, na ordem da lista, com a pasta e o número da grade ("World31, grade 311"). Só as linhas à vista são desenhadas. Um clique abre o mapa (`Choose`), e a linha do último que foi pedido fica marcada, também enquanto ele é lido ou se foi recusado: o painel Mapa diz o resto. Clicar de novo num mapa recusado o lê outra vez.
- **O painel Camadas** (`LayersPanel.hpp`): de nome fixo `Layers`, embaixo do Mapas. Diz quantas células o mapa tem e mostra uma linha por camada, na ordem das cores: um quadrado com a cor, a chave com o nome e a contagem. As cores, os nomes e as contagens são os do `MapLayers.hpp`, os mesmos do mapa. Cada chave muda só a camada dela na vista, para este mapa e para os próximos. Embaixo, o painel explica o "só o cliente anda" e por que a soma pode passar do total. Sem um mapa aberto, não há contagens, e as chaves continuam valendo.
- **O mapa da sessão** (`SessionMap.hpp`, sem nada do ImGui): quando o personagem entra no mundo ou muda de mapa, a ferramenta abre a grade base da pasta do mapa dele (`MapFolderOf`, do [MU: World](mu-world.md)), a 16 pixels por célula, com ele no meio. As variantes de estado só abrem pela lista ([TD-0076](../TECH_DEBT.md)).
  - **seguir o personagem** (`FollowsHero`) começa ligado quando ele entra no mundo: a vista o mantém no meio, também durante o zoom. Um arrasto, um objeto mostrado pelo Em volta ou um mapa de outra pasta aberto na lista desligam. Ligar de novo traz o mapa dele de volta;
  - **mostrar um objeto** (`ShowObject`) o põe no meio uma vez, no mapa do personagem, que volta se outro estiver aberto;
  - **o mapa é o do personagem** (`ShowsObjects`) quando a pasta dele é a mesma, em qualquer estado. Num mapa de outra pasta, nenhuma marca aparece, porque as células dos objetos não são dele.
- **As marcas dos objetos** (`ObjectMarks.hpp`, sem nada do ImGui): quem tem uma, de que tipo e em que célula. São três, cada uma com a forma e a cor dela: o personagem da sessão é um círculo maior com um ponto no meio, os outros jogadores são círculos, e os NPCs e os monstros, losangos. Todas têm um anel claro e uma borda escura, para aparecer sobre qualquer cor, e o mesmo tamanho em qualquer zoom.
  - **o lugar:** a célula onde o objeto está ou, se ele anda, a de destino, com uma linha desde a origem na cor da marca ([TD-0074](../TECH_DEBT.md)). O personagem tem a marca desde que os dados dele chegam, antes de o objeto dele entrar na visão;
  - **a direção:** um traço curto sai da marca para onde o objeto está virado, pela tabela do `Directions.hpp` ([MU: World](mu-world.md)). Um número que não é uma direção não desenha nada;
  - **a ordem:** as dos jogadores ficam por cima das dos monstros, e a do personagem, por cima de todas;
  - **o que fica sem marca:** um objeto numa célula que o mapa não tem, e os que passam de 512, porque o desenho de um quadro tem um limite. O personagem e os jogadores têm a preferência. O painel Mapa diz quantos são;
  - **o clique** numa marca escolhe o objeto, antes da célula embaixo dela. Entre duas marcas, vale a de centro mais próximo e, na mesma célula, a de cima. A do objeto escolhido ganha as duas molduras da célula escolhida.
- **As células que o servidor muda** não são repintadas ([TD-0075](../TECH_DEBT.md)). O painel Mapa diz quantas vezes ele mudou células nesta sessão, pelo contador da visão do mundo.
- **O painel Em volta** (`AroundPanel.hpp`): de nome fixo `Around`, embaixo do Inspetor. Mostra o estado da sessão (entrando, no mundo, terminou ou falhou, com o motivo), pelo contrato do servidor ([MU: Online](mu-online.md)); o personagem, com o nome e a célula; a chave "Seguir o personagem"; e a lista dos objetos, cada um com a marca, o nome, a célula, que é a da marca, e os passos até o personagem.
  - **os passos** (`StepsBetween`) são a distância: quantos passos tem o menor caminho entre as duas células sem nada no meio, com a diagonal valendo um, ou seja, o maior entre a diferença em X e a em Y. É uma escolha própria, e não uma regra do servidor;
  - **a ordem** é fixa, para uma linha não pular quando alguém anda: os jogadores primeiro, depois os NPCs e monstros, cada grupo pelo identificador;
  - **um clique** numa linha escolhe o objeto e o põe no meio do mapa. Só as linhas à vista são desenhadas.
- **A arrumação** (`MapArrangement.hpp`): o `kMapToolArrangement` é o que a ferramenta dá à casca, com o arquivo `map-layout.ini` e as proporções dos lados, que dão o maior espaço ao mapa e deixam caber, numa janela de 1.280 pixels, as linhas do Camadas e o maior nome de monstro do `characters.json`.

- **A escolha** (`MapChoice.hpp`): a da casca ([Authoring](authoring.md#conceitos)), com dois tipos, a célula (`kCellKindTitle`) e o objeto (`kObjectKindTitle`), então escolher um tira o outro. A casca guarda só um número, e o que ele nomeia pode sumir:
  - **uma célula** leva no número a abertura do mapa dela (`ValueOfCell`). Com outro mapa, ou com o mesmo aberto de novo, ela não vale mais, e ninguém a lê como uma célula do mapa novo (`ChosenCellOf`);
  - **um objeto** é o identificador do servidor, que depois o dá a outro. Por isso, a ferramenta chama o `DropGone` a cada quadro, antes dos painéis: a escolha some no primeiro quadro em que o objeto não está na visão, e o próximo com o mesmo identificador não nasce escolhido. Se um sai e outro entra com o mesmo identificador entre dois quadros, a visão não guarda nada que os diferencie, e a escolha continua.
- **A marca da célula escolhida:** duas molduras em volta dela, uma clara e uma escura, para aparecer sobre todas as cores. Elas ficam fora dos pixels da célula, cuja cor continua à vista, e têm a mesma largura em qualquer zoom: até uma célula menor que um pixel aparece marcada.
- **O Inspetor de uma célula** (`CellInspector.hpp`): a posição, o mapa, o valor, em decimal e em hexadecimal, todos os atributos por extenso, mesmo com a camada desligada, o que a regra do cliente e a do servidor dizem, e o aviso de quando só o cliente anda.
- **O Inspetor de um objeto** (`ObjectInspector.hpp`): o que a visão do mundo sabe dele ([MU: World](mu-world.md)), que é o que o servidor disse. De todos, o nome, o identificador, a célula, ou as duas do passo, e a direção; de um NPC ou monstro, o número do tipo; de um jogador, a classe, a pose, as marcas, os efeitos e os itens que ele veste; e do personagem da sessão, também o mapa e os valores (vida, mana e os outros). A classe, a direção e os itens aparecem pelos números do servidor.
- **Os nomes dos objetos** (`ObjectNames.hpp`, sem nada do ImGui, para todo painel): o de um monstro vem do `characters.json` ([MU: Characters](mu-characters.md)), pelo número do tipo; sem ele, aparece o número ("tipo 257"). O de um jogador vem de fora: cada byte que não é UTF-8 e cada caractere de controle, como um fim de linha, aparece como `?`, e um nome vazio, como "sem nome". Um nome só é mostrado como texto, nunca como formato nem identificador do ImGui.

**Os problemas,** cada um com um estado e o motivo pronto para um painel, em inglês, como os outros motivos da engine. Nenhum fecha o programa.

| Problema | Onde aparece | Estado | Motivo |
|---|---|---|---|
| nenhum cache aberto | lista e mapa | `NoCache`; no mapa, `Refused` | `no cache is open` |
| o índice não tem nenhum mapa, como o de um cache de antes da fatia 8 | lista | `NoMaps` | `cache.nxindex has no attribute grid of a map` |
| o índice falta ou não se lê | lista | `Refused` | `could not read cache.nxindex: ...` |
| o índice é inválido | lista | `Refused` | `cache.nxindex is not valid: ...` |
| a grade falta, não se lê ou é maior que a maior do formato | mapa | `Refused` | `could not read the map attributes/world1/terrain1.nxcells: ...` |
| a grade é inválida | mapa | `Refused` | `the map attributes/world1/terrain1.nxcells is not valid: ...` |
| os workers recusam a leitura | lista e mapa | `Refused` | `could not start reading ...` |
| o cache não tem a grade do mapa do personagem | painel Mapa | `Refused` | o da grade que falta, depois da pasta e do número dela; as marcas aparecem sobre o lugar vazio |
| a sessão falhou | painel Em volta | o do servidor, `Failed` | o do servidor ([MU: Online](mu-online.md)) |
| os dados dos personagens faltam ou são inválidos | Inspetor de um monstro | o da leitura, no `Result` que o programa dá | o do [MU: Characters](mu-characters.md), depois do número do tipo |
| a placa ou o depósito de texturas recusa a imagem | painel Mapa | `Open` | o do [Render](render.md); só é pedida de novo quando o mapa ou as camadas mudam |

Os textos dos painéis são em português, pelo estado, com o motivo depois. No Mapa: "Nenhum mapa aberto. A lista está no painel Mapas.", "O mapa não abriu: ..." e, no mapa da sessão, "Falta a grade do mapa do personagem (World1, grade 1): ...". No Mapas: "Nenhum cache aberto, e a lista dos mapas vem dele: ...", "O cache não tem nenhum mapa: ..." e "Sem a lista dos mapas: ...". Os dois últimos dizem também o que fazer: importar de novo a pasta do jogo com o `muimport`, para o mesmo cache.

O log usa a categoria `map`: se a ferramenta abriu com uma sessão ou sem, se a janela continua aberta depois do fim dela, quantos mapas a lista tem, o mapa que abriu, pela grade dele no cache ("the map attributes/world1/terrain1.nxcells is open, with 256 x 256 cells"), o primeiro quadro que o mostra e cada problema, também o da imagem. A pasta do cache só aparece nas linhas que o visualizador também tem, quando ela não abre ou tem algo que o programa não segue, como um link; a de usuário, nunca.

## Como usar

No Windows, com um cache feito pelo `muimport` ([guia de desenvolvimento](../setup/DEV.md#a-ferramenta-do-mapa)):

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu
```

Com o `--connect` e as opções dele, ou com o `--replay`, a mesma ferramenta mostra uma sessão ([MU: Online](mu-online.md#conceitos)).

No código, quem mostra a ferramenta cria o `MapTools` e o roda a cada quadro. O `SessionInView` diz o que ela mostra de uma sessão: sem uma, o servidor é nulo, e a visão do mundo é uma vazia. O depósito de texturas é o mesmo com que a lista 2D é desenhada:

```cpp
mu::maptool::MapTools tools(jobs, &cache, {.server = server, .world = &world}, characters, textures, log);
tools.Shell().ReadLayout(folder);
// A cada quadro: as ferramentas no passo 1, as leituras no 4 e os ticks no 5. As ferramentas do quadro seguinte
// veem o que as leituras e os ticks trouxeram.
const auto drawn = tools.Frame(windowSize, sincePrevious);
jobs.Poll();
// No passo 6, por cima de uma cena vazia:
target.PresentScene(scene, meshes, textures, tools.Overlay());
// Cada evento da janela:
if (tools.OnEvent(event) == mu::maptool::MapToolAnswer::Close) {
    // Esc: fecha.
}
```

Os testes de cada painel montam as mesmas peças à mão, no `MapShell.hpp`, para mexer em cada uma. A vista e o `SessionMap` são de quem cria os painéis, porque mais de um os usa, e um zoom ou um centro (`SetPixelsPerCell` e `CenterOn`) só vale depois que o painel desenhou o mapa.

O sistema de workers para antes de o VFS ser destruído, porque um worker ainda pode estar lendo dele. A lista e o `MapOpening` podem sair antes, com uma leitura pendente.

## Fontes da central

Não se aplica: a ferramenta não existe no original. As cores, o zoom, as marcas, os passos e os painéis são escolhas próprias. O significado dos números de uma grade, as direções e a pasta de cada mapa estão em [MU: World](mu-world.md), e o dos números de um jogador, como a pose, em [MU: Characters](mu-characters.md), com as fontes.

## Invariantes relevantes

- **INV-04:** os painéis e os inspetores leem a grade e a visão do mundo e nunca as mudam.
- **INV-06:** nem o índice nem uma grade é lido no quadro. O `Open` só põe a leitura na fila, e o resultado chega num `Poll`, já com as contagens.
- **INV-12:** o índice e a grade são conferidos inteiros antes de valer, e o caminho de cada grade, que também vem de fora, só conta quando é exatamente o que o `AttributeGridCacheName` dá. Nada supõe o tamanho de um mapa: cada lado vai de 1 a 4.096 células. O nome de um jogador é conferido byte a byte antes de aparecer. A célula, a direção e a quantidade dos objetos e o número do mapa também vêm de fora: cada célula é conferida contra o mapa aberto antes de ter uma marca.
- **INV-13:** um quadro comum do programa não pede memória, dos painéis à rede, aos ticks e ao desenho. O que fica fora está nos [Conceitos](#conceitos).
- **INV-14:** cada problema é um valor, com o motivo.
- **INV-19:** a área não entra no build de jogador, que recusa o `--map`.

## Testes

Em `Games/MuOnline/Tests/` (`muonline_tests`), com a etiqueta `[0008-CA-13]` e um cache que os próprios testes escrevem (`MapTestCache.hpp`): em `MapListTest.cpp`, a ordem, só as grades de mapa na lista, cada índice com problema e a lista fechada durante a leitura; em `MapOpeningTest.cpp`, a grade aberta célula por célula, cada mapa com problema, a maior grade do formato, a troca de mapa durante uma leitura, com um e com dois workers, e a ferramenta fechada com uma leitura na fila, em andamento e já terminada. Uma leitura espera até o teste deixá-la seguir (`GatedSource.hpp`), então a ordem não depende da velocidade do computador. Os números a partir do nome estão em `CacheNamesTest.cpp`. Com a mesma etiqueta, os dois painéis da esquerda, numa casca de verdade com o Mapa ao lado, com cliques de mentira, o texto mostrado e os pixels lidos da placa: em `MapsPanelTest.cpp`, a ordem das linhas, o clique que abre, a marca, os quadros que seguem durante a leitura, cada problema com o motivo e só as linhas à vista desenhadas; em `LayersPanelTest.cpp`, as contagens de um mapa contado à mão, as cores iguais às do mapa, cada chave mudando só as células dela, "só o cliente anda" sobre os 128 valores que um arquivo pode ter e as camadas mantidas de um mapa para o outro. As contas sem o ImGui estão em `MapLayersTest.cpp`. Em `CellInspectorTest.cpp`, o clique que escolhe a célula do primeiro ao último pixel dela, cada jeito de arrastar, que não escolhe, a marca lida da placa, com o zoom, o arrasto e uma célula menor que um pixel, os dados da célula e as duas regras nos 14 valores do plano, com as camadas ligadas e desligadas, e a troca de mapa; em `MapChoiceTest.cpp`, sem a placa, o número de uma célula e quando a escolha some.

Com a etiqueta `[0008-CA-14]`, com uma visão do mundo alimentada por eventos escritos no teste (`WorldEvents.hpp`): em `ObjectInspectorTest.cpp`, o personagem da sessão, outro jogador e os monstros, com o `characters.json` do repositório e sem ele, os nomes que significam algo para o ImGui, o objeto que anda, é corrigido e sai, e o identificador dado a outro; em `ObjectNamesTest.cpp`, os nomes que não são UTF-8, byte a byte; em `MapChoiceTest.cpp`, a escolha de um objeto; em `ObjectMarksTest.cpp`, sem a placa, quem tem marca, onde e qual está num lugar da tela, com as células e as direções que não servem; em `SessionMapTest.cpp`, também sem a placa, o mapa que abre sozinho, o que liga e desliga o seguir e a troca de mapa; em `MapMarksTest.cpp`, o que o painel Mapa desenhou, lido da placa: os exemplos do plano, as oito direções, o objeto que entra, anda, é corrigido e sai, as marcas sobre cada cor, o clique, a grade que falta e os avisos; e, em `AroundPanelTest.cpp`, o texto e os cliques do Em volta, com 2.000 objetos e com a gravação de referência, tocada pelo cliente online. As cores das marcas estão no `MapLayersTest.cpp`, e o lugar vazio, no `MapViewTest.cpp`.

Com a etiqueta `[0008-CA-12]`: em `MapLayersTest.cpp`, a cor e o nome de cada atributo e a ordem das cores; em `MapViewTest.cpp`, as contas da vista, com os números do plano, sem o ImGui e sem a placa; e em `MapPanelTest.cpp`, o painel numa casca de verdade, desenhado pela placa e lido de volta, com cliques, arrastos e giros da roda de mentira (`MapShell.hpp`). Em `MapPanelFrameAllocationTest.cpp` (`muonline_frame_allocation_tests`), os quadros que não pedem memória, do Mapa com o Inspetor de uma célula e de cada tipo de objeto, dos três painéis do mapa juntos e das marcas de 204 objetos com o Em volta em uso.

Com a etiqueta `[0008-CA-15]`, a ferramenta inteira, sem uma sessão, em `MapToolsTest.cpp`: o primeiro mapa que abre sozinho uma vez só, e nunca com uma sessão, cada cache com problema, com o que fazer na tela, o `Esc`, a ferramenta fechada durante uma leitura e a janela de verdade do `MapApp`, com as linhas do log. No mesmo arquivo, com a `[0008-CA-11]`, a ferramenta do mapa e o visualizador na mesma pasta, cada um com a arrumação dele. Com a mesma `[0008-CA-15]`, a ferramenta com uma sessão, em `MapSessionTest.cpp`, na janela de verdade e sem nenhum servidor de verdade: a ordem dos passos do quadro; um servidor em memória em que o personagem entra, troca de mapa, cai e termina; cada jeito de fechar; o `LiveServer` sobre um transporte em memória, gravado e depois reproduzido na mesma ferramenta; um login recusado, sem a senha no log, na tela nem no arquivo; o replay interrompido e o que tem uma diferença; e o programa fechado com a conexão e uma leitura pendentes. A espera da janela fora da tela não tem teste automático, porque os testes não conseguem minimizá-la. As opções e cada recusa estão no `ClientOptionsTest.cpp`. Os testes do programa inteiro (`Games/MuOnline/App/CMakeLists.txt`, os `muclient_map_tool_*`) leem o log e o código de saída, com o cache que o `muonline_map_test_cache` grava; o `muclient_map_tool_replays_the_reference_recording` reproduz a gravação de referência inteira, no ritmo dela.

Com a etiqueta `[0008-CA-16]`, em `MapAppFrameAllocationTest.cpp` (`muonline_frame_allocation_tests`): o `MapApp` de verdade, com a janela, os workers e um replay, roda 1.000 quadros sem pedir memória, contando o ImGui e o SDL. A gravação é feita antes, pelo próprio teste, com 26 objetos e um monstro que entra, anda e sai. Dentro da conta, 658 ticks da gravação são aplicados e conferidos, enquanto a pessoa usa a roda, clica numa célula e num jogador, arrasta o mapa, volta a seguir o personagem e rola as duas listas. O teste confere que cada quadro desenhou os cinco painéis e a imagem do mapa. No Windows, ele roda também com o Direct3D 12.

- **O aquecimento** são duas voltas da pessoa, como no visualizador, com a espera pela placa entre elas. A abertura do mapa vem antes, na janela, com o tempo parado: o replay fica sempre no mesmo ponto, por mais que um worker demore.
- **O tempo** é o do teste, então nada depende da velocidade do computador.
- **O desenho contado** vai para um alvo sem janela da mesma placa. A janela deixa dois quadros na fila, e o SDL às vezes precisa de uma terceira lista de comandos, que no Metal pede memória depois do aquecimento ([Render](render.md#conceitos)): o teste falharia só às vezes. Por isso, ficam fora da conta o `ToolWindow::Draw`, com o envio à janela, e a leitura do relógio. O resto da janela está na conta e também no `ToolWindowFrameAllocationTest.cpp`.
- **Os nomes dos monstros** não aparecem nele, porque o programa de teste não tem a pasta `data` ao lado. O `MapPanelFrameAllocationTest.cpp` os mede.

Com a etiqueta `[0008-CA-17]`, em `MapCaptureTest.cpp`, a cena de prova e a captura dela: o que o mapa e a sessão têm, cada célula do mapa na cor dela, o "F" de pé e sem espelhar, a borda nítida entre duas cores, as marcas, os textos dos painéis, as cores do Camadas e duas capturas iguais; em `MapToolsTest.cpp`, a célula escolhida sem um clique; e, em `ClientOptionsTest.cpp`, nos dois builds, as opções da captura e cada recusa. A comparação com a imagem aprovada é o teste `visual_proof_0008_map_tool` ([VisualProof](visualproof.md)).

## Itens provisórios

- [TD-0073](../TECH_DEBT.md): os mapas aparecem pela pasta e pelo número, sem o nome (M4).
- [TD-0074](../TECH_DEBT.md): um objeto que anda aparece direto no destino, com uma linha desde a origem (fatia 9).
- [TD-0075](../TECH_DEBT.md): as células que o servidor muda só são contadas, sem repintar (M4).
- [TD-0076](../TECH_DEBT.md): a sessão abre sempre a grade base da pasta do mapa (M11).
- [TD-0077](../TECH_DEBT.md): a ferramenta do mapa e o visualizador de modelos são duas telas, escolhidas na linha de comando (M3).
