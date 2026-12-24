# Módulo: MU, MapTool

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A ferramenta do mapa do modo de autoria, que mostra um mapa do cache visto de cima. A área nasceu na fatia 8 e é montada por partes. Hoje, ela tem a lista dos mapas do cache e a abertura de um deles, as duas lidas num worker, e três painéis: o Mapa, que mostra o mapa aberto, com o zoom e o arrasto; o Mapas, que lista os mapas e abre um; e o Camadas, com as cores, as contagens e as chaves. Um clique no mapa escolhe uma célula, e o Inspetor da casca mostra os dados dela, ou os de um objeto da visão do mundo. As marcas dos objetos no mapa, o painel Em volta e o `--map` do `MuClient` ainda não existem. Só os painéis e os inspetores usam o ImGui. A área só existe no build de desenvolvimento (INV-19). Ela não lê nenhum arquivo original, só o cache (INV-08), e nunca vê um pacote.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/MapTool`, só no build de desenvolvimento; usa o `Nexum::Jobs`, pelos workers, o `Nexum::Assets`, pelo VFS, pelo índice e pela grade de células, o `Nexum::GridRpg`, pela grade do mapa, o `Nexum::Render`, pela textura da imagem, e o `Nexum::Authoring`, pelos painéis, pela escolha e pelos inspetores |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/MapTool/`: `MapList.hpp`, `MapOpening.hpp`, `MapLayers.hpp`, `MapView.hpp`, `MapImage.hpp`, `MapPanel.hpp`, `MapsPanel.hpp`, `LayersPanel.hpp`, `MapChoice.hpp`, `CellInspector.hpp`, `ObjectInspector.hpp` e `ObjectNames.hpp`. O código fica em `Games/MuOnline/Private/MapTool/`. O `Games/MuOnline/areas.txt` deixa a área usar `Assets`, `Characters`, `Online` e `World`; hoje, só a `Online` ainda não é usada.

## Conceitos

- **A lista dos mapas** (`MapList`): ao nascer, ela dá a um worker a leitura do `cache.nxindex`, que é conferido inteiro (`ParseCacheIndex`). Os mapas são as entradas com o resultado "células" cujo caminho o `AttributeGridCacheName` do [MU: Assets](mu-assets.md) dá, cada um pelos dois números desse caminho: o da pasta e o da grade. Uma grade de células com outro nome fica fora, com um aviso no log, e não derruba a lista.
- **A ordem da lista:** pelo número da pasta, então a 9 vem antes da 10. Dentro da pasta, vem primeiro a grade base, a que tem o número da pasta, e depois as variantes de estado, na ordem dos números delas.
- **O mapa pedido** (`MapOpening` e `AskedMap`): o `Open` pede um mapa, e o `Asked` mostra o último que foi pedido e em que pé ele está: nenhum, lendo, aberto ou recusado. Um worker lê a grade, confere (`ParseCellField`), conta as células de cada camada (`AskedMap::counts`) e a entrega como a `AttributeGrid` do kit ([Kit: Grid](kit-grid.md)), sem copiar as células. Pedir de novo o mapa aberto, ou o que está sendo lido, não lê nada; pedir de novo um recusado lê outra vez. Cada abertura tem um número (`AskedMap::opening`): o mesmo mapa, aberto de novo depois de outro, é lido de novo e pode ter outras células. Por isso, o que se faz com uma grade, como a imagem dela, se reconhece por esse número, e não pelos do mapa.
- **Trocar de mapa:** o anterior sai na hora, com a grade dele. Uma leitura que ainda estava em andamento não tem mais a quem se entregar, então um mapa que chega atrasado nunca aparece com o número de outro. Se ela ainda estava na fila, nem é feita.
- **Fechar a ferramenta com uma leitura pendente:** é o mesmo caso. O que o worker leu sai junto com a tarefa, no próximo `Poll` ou quando os workers param, e nada vai para o log. Quem faz isso, para a lista e para o mapa, é o `CacheReading`, em `Private/MapTool`: a tarefa olha para quem espera por ela sem segurá-lo.
- **As camadas de cor** (`MapLayers.hpp`): um lugar só para as cores do mapa, a ordem delas e os nomes dos atributos em português. Cada atributo com cor é uma camada: sem chão, sem passagem, água, altura especial, ação e zona segura, nessa ordem. Uma célula tem a cor do primeiro atributo dela com a camada ligada (`LayersOn`), ou a do chão. A marca de personagem e a câmera alta não têm cor, só nome. Há mais duas camadas:
  - **o chão,** que também se desliga: uma célula sem nenhuma camada ligada fica então sem cor (`kNoColor`), e o fundo do painel aparece. Assim dá para ver, por exemplo, só a água;
  - **"só o cliente anda",** as células que a regra do cliente aceita e a do servidor não (`OnlyClientWalks`, do [MU: World](mu-world.md)). Ela pinta por cima de todas as cores e começa desligada, porque as esconderia.
- **As contagens** (`CountLayers` e `LayerCounts`): quantas células cada camada tem, contadas uma vez, no worker que lê o mapa, porque um mapa pode ter 16 milhões delas. O número de um atributo é o de todas as células que o têm, e não só o das que mostram a cor dele: uma célula com a zona segura e sem passagem conta nas duas, então a soma das linhas pode passar do total do mapa. O do chão é o das células sem nenhum atributo com cor. As chaves não mudam as contagens.
- **A vista do mapa** (`MapView`): o que o painel mostra, sem nada do ImGui: quantos pixels tem cada célula, que ponto do mapa está no meio, as camadas ligadas e as contas entre a célula e a tela, que tudo o que for desenhado sobre o mapa usa (`PlaceOf`, `MiddleOf` e `CellAt`). X cresce para a direita, e Y, para cima.
  - **o zoom** vai do mapa inteiro no painel até 32 pixels por célula, em torno do ponteiro. Um mapa tão pequeno que caiba inteiro com 32 fica com 32. O mapa inteiro fica no meio e segue o tamanho do painel;
  - **o meio do painel é sempre um ponto do mapa,** então nem o arrasto nem o zoom o perdem de vista, e qualquer célula pode ir para o meio (`CenterOn`);
  - **as bordas em pixels inteiros:** com um número inteiro de pixels por célula, o canto do mapa fica num pixel inteiro, e nenhuma borda corta um pixel. Fora disso ele não é arredondado, porque o erro se somaria a cada passo do zoom;
  - um mapa aberto aparece inteiro, e as camadas ligadas continuam de um mapa para o outro.
- **A imagem do mapa** (`MapImage`): um pixel por célula, já com o Y para cima, enviada ao depósito como textura nítida ([Render](render.md#conceitos)). Ela só é refeita quando a abertura ou as camadas mudam, e a textura antiga volta ao depósito antes da nova. Sem um mapa aberto, não há imagem.
- **O painel Mapa** (`MapPanel.hpp`): um painel da casca, de nome fixo `Map`, com o texto "Mapa" no menu, no centro da arrumação padrão. A roda do mouse aproxima e afasta, e arrastar com o botão esquerdo move o mapa. Um aperto que nunca passou do limite de arrasto do ImGui é um clique: ele escolhe a célula onde o botão subiu, a mesma que a linha de baixo diz. Um arrasto não escolhe nada, nem quando volta ao ponto de onde saiu ou é tão rápido que acaba no mesmo quadro; um clique ao lado do mapa também não, e a escolha de antes fica. A partir de 8 pixels por célula, aparecem as linhas da grade. A linha de baixo diz a célula sob o ponteiro ("Célula (130, 128), valor 5: sem passagem, zona segura"), com todos os atributos, também os de camadas desligadas; sem uma célula sob o ponteiro, o tamanho do mapa. Sem mapa, o painel diz por quê, e nada do mapa anterior aparece.
- **O painel Mapas** (`MapsPanel.hpp`): de nome fixo `Maps`, no lado esquerdo. Diz quantos mapas a lista tem e mostra uma linha por mapa, na ordem da lista, com a pasta e o número da grade ("World31, grade 311"). Só as linhas à vista são desenhadas. Um clique abre o mapa (`Choose`), e a linha do último que foi pedido fica marcada, também enquanto ele é lido ou se foi recusado: o painel Mapa diz o resto. Clicar de novo num mapa recusado o lê outra vez.
- **O painel Camadas** (`LayersPanel.hpp`): de nome fixo `Layers`, embaixo do Mapas. Diz quantas células o mapa tem e mostra uma linha por camada, na ordem das cores: um quadrado com a cor, a chave com o nome e a contagem. As cores, os nomes e as contagens são os do `MapLayers.hpp`, os mesmos do mapa. Cada chave muda só a camada dela na vista, para este mapa e para os próximos. Embaixo, o painel explica o "só o cliente anda" e por que a soma pode passar do total. Sem um mapa aberto, não há contagens, e as chaves continuam valendo.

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
| os dados dos personagens faltam ou são inválidos | Inspetor de um monstro | o da leitura, no `Result` que o programa dá | o do [MU: Characters](mu-characters.md), depois do número do tipo |
| a placa ou o depósito de texturas recusa a imagem | painel Mapa | `Open` | o do [Render](render.md); só é pedida de novo quando o mapa ou as camadas mudam |

Os textos dos painéis são em português, pelo estado, com o motivo depois. No Mapa: "O mapa não abriu: ...". No Mapas: "Nenhum cache aberto, e a lista dos mapas vem dele: ...", "O cache não tem nenhum mapa: ..." e "Sem a lista dos mapas: ...".

O log usa a categoria `map`: quantos mapas a lista tem, o mapa que abriu, com o tamanho dele, e cada problema, também o da imagem.

## Como usar

```cpp
mu::maptool::MapList list(jobs, &cache, log);
mu::maptool::MapOpening opening(jobs, &cache, log);
// A cada quadro, depois do JobSystem::Poll:
if (list.State() == mu::maptool::MapListState::Listed && nothingAskedYet) {
    opening.Open(list.Maps().front());
}
if (const auto& grid = opening.Asked().grid) {
    const auto walkable = grid->CountWalkable(mu::world::kServerWalkRule);
}
```

Os dois tipos da escolha e os painéis entram na casca antes do primeiro quadro, o Mapa com o depósito de texturas que a casca usa para desenhar. O primeiro tipo traz o Inspetor. A vista é de quem cria os painéis, porque o Camadas e o programa também a mudam. Sem uma sessão, a visão do mundo é uma vazia:

```cpp
mu::maptool::MapView view;
const auto cellKind = shell.AddSelectionKind(mu::maptool::kCellKindTitle,
                                             std::make_unique<mu::maptool::CellInspector>(opening));
const auto objectKind = shell.AddSelectionKind(
    mu::maptool::kObjectKindTitle, std::make_unique<mu::maptool::ObjectInspector>(world, characters));
mu::maptool::MapChoice choice(shell.Choice(), *cellKind, *objectKind);
shell.AddPanel(mu::maptool::MapPanel::kEntry,
               std::make_unique<mu::maptool::MapPanel>(opening, view, choice, textures, log));
shell.AddPanel(mu::maptool::MapsPanel::kEntry, std::make_unique<mu::maptool::MapsPanel>(list, opening));
shell.AddPanel(mu::maptool::LayersPanel::kEntry, std::make_unique<mu::maptool::LayersPanel>(opening, view));
// Depois que o painel desenhou o mapa, ou depois de view.Follow(opening.Asked()):
view.SetPixelsPerCell(8.0F);
view.CenterOn({.x = 128, .y = 128});
// A cada quadro, depois do JobSystem::Poll e antes do BeginFrame da casca:
choice.DropGone(opening.Asked(), world);
```

O sistema de workers para antes de o VFS ser destruído, porque um worker ainda pode estar lendo dele. A lista e o `MapOpening` podem sair antes, com uma leitura pendente.

## Fontes da central

Não se aplica: a ferramenta não existe no original. As cores, o zoom, a marca e os painéis são escolhas próprias. O significado dos números de uma grade está em [MU: World](mu-world.md), e o dos números de um jogador, como a pose, em [MU: Characters](mu-characters.md), com as fontes.

## Invariantes relevantes

- **INV-04:** os painéis e os inspetores leem a grade e a visão do mundo e nunca as mudam.
- **INV-06:** nem o índice nem uma grade é lido no quadro. O `Open` só põe a leitura na fila, e o resultado chega num `Poll`, já com as contagens.
- **INV-12:** o índice e a grade são conferidos inteiros antes de valer, e o caminho de cada grade, que também vem de fora, só conta quando é exatamente o que o `AttributeGridCacheName` dá. Nada supõe o tamanho de um mapa: cada lado vai de 1 a 4.096 células. O nome de um jogador é conferido byte a byte antes de aparecer.
- **INV-13:** os painéis e os inspetores não pedem memória num quadro em que nem o mapa nem as camadas mudaram.
- **INV-14:** cada problema é um valor, com o motivo.
- **INV-19:** a área não entra no build de jogador.

## Testes

Em `Games/MuOnline/Tests/` (`muonline_tests`), com a etiqueta `[0008-CA-13]` e um cache que os próprios testes escrevem (`MapTestCache.hpp`): em `MapListTest.cpp`, a ordem, só as grades de mapa na lista, cada índice com problema e a lista fechada durante a leitura; em `MapOpeningTest.cpp`, a grade aberta célula por célula, cada mapa com problema, a maior grade do formato, a troca de mapa durante uma leitura, com um e com dois workers, e a ferramenta fechada com uma leitura na fila, em andamento e já terminada. Uma leitura espera até o teste deixá-la seguir (`GatedSource.hpp`), então a ordem não depende da velocidade do computador. Os números a partir do nome estão em `CacheNamesTest.cpp`. Com a mesma etiqueta, os dois painéis da esquerda, numa casca de verdade com o Mapa ao lado, com cliques de mentira, o texto mostrado e os pixels lidos da placa: em `MapsPanelTest.cpp`, a ordem das linhas, o clique que abre, a marca, os quadros que seguem durante a leitura, cada problema com o motivo e só as linhas à vista desenhadas; em `LayersPanelTest.cpp`, as contagens de um mapa contado à mão, as cores iguais às do mapa, cada chave mudando só as células dela, "só o cliente anda" sobre os 128 valores que um arquivo pode ter e as camadas mantidas de um mapa para o outro. As contas sem o ImGui estão em `MapLayersTest.cpp`. Em `CellInspectorTest.cpp`, o clique que escolhe a célula do primeiro ao último pixel dela, cada jeito de arrastar, que não escolhe, a marca lida da placa, com o zoom, o arrasto e uma célula menor que um pixel, os dados da célula e as duas regras nos 14 valores do plano, com as camadas ligadas e desligadas, e a troca de mapa; em `MapChoiceTest.cpp`, sem a placa, o número de uma célula e quando a escolha some.

Com a etiqueta `[0008-CA-14]`, com uma visão do mundo alimentada por eventos escritos no teste (`WorldEvents.hpp`): em `ObjectInspectorTest.cpp`, o personagem da sessão, outro jogador e os monstros, com o `characters.json` do repositório e sem ele, os nomes que significam algo para o ImGui, o objeto que anda, é corrigido e sai, e o identificador dado a outro; em `ObjectNamesTest.cpp`, os nomes que não são UTF-8, byte a byte; e, em `MapChoiceTest.cpp`, a escolha de um objeto.

Com a etiqueta `[0008-CA-12]`: em `MapLayersTest.cpp`, a cor e o nome de cada atributo e a ordem das cores; em `MapViewTest.cpp`, as contas da vista, com os números do plano, sem o ImGui e sem a placa; e em `MapPanelTest.cpp`, o painel numa casca de verdade, desenhado pela placa e lido de volta, com cliques, arrastos e giros da roda de mentira (`MapShell.hpp`). Em `MapPanelFrameAllocationTest.cpp` (`muonline_frame_allocation_tests`), os quadros que não pedem memória, do Mapa com o Inspetor de uma célula e de cada tipo de objeto e dos três painéis juntos.

## Itens provisórios

- [TD-0073](../TECH_DEBT.md): os mapas aparecem pela pasta e pelo número, sem o nome (M4).
