# Módulos

> Documentos vivos: cada página nasce na fatia que cria o sistema, a partir de `templates/module.md`, e é atualizada no mesmo PR que muda o sistema ([WORKFLOW](../WORKFLOW.md)).

| Módulo | Camada | O que faz | Desde |
|---|---|---|---|
| [Core](core.md) | Engine | assert, erros por valor, handles, memória do quadro, imagem RGBA, o FNV-1a, a matemática, o SHA-256, a leitura e a escrita de bytes com limites e o leitor de JSON | preparação; peças das fatias 0, 2, 3 e 6 |
| [Time](time.md) | Engine | relógio monotônico, laço de ticks de 40 ms, temporizadores e diagnóstico | fatia 0 |
| [Debug](debug.md) | Engine | log por categoria e nível, a linha de log sem pedir memória e o profiler Tracy atrás de macros | fatia 0; o `LogLine` da fatia 1 |
| [Jobs](jobs.md) | Engine | os workers, a fila de tarefas e a fila de conclusões, que a thread principal lê sem esperar | fatia 4 |
| [Platform](platform.md) | Engine | entrada do programa, eventos, o teclado e o mouse, o texto digitado, janela (também aberta escondida), vídeo, espera, linha sem eco, PNG em arquivo e na memória, arquivo inteiro (também trocado por um arquivo novo), a lista dos arquivos de uma pasta, o estado de um caminho, a pasta de usuário do programa, a pasta do próprio programa, o caminho de uma variável de ambiente, o log do SDL e, só nos testes, a troca das funções de memória do SDL | preparação; peças das fatias 0 a 6 |
| [Assets](assets.md) | Engine | os formatos do cache: o modelo, a textura, a grade de alturas, a grade de células e o índice, com a escrita e a leitura; o VFS e a carga de um modelo em duas fases | fatia 3; o VFS e a carga da fatia 4; a grade de alturas da fatia 7; a grade de células da fatia 8 |
| [Animation](animation.md) | Engine | o esqueleto, a pose de uma chave, o avanço por tick, a pose mostrada, a paleta de ossos e a conferência de que uma peça cabe num esqueleto | fatia 4; a peça sobre o esqueleto da fatia 6 |
| [Render](render.md) | Engine | placa de vídeo pelo SDL GPU, texturas, lista de cópias e alvos; as malhas, os shaders próprios, as cenas em 3D com a câmera, os ossos, a luz e os materiais, a lista 2D desenhada por cima da cena e as estatísticas do quadro | fatia 0; as cenas em 3D da fatia 4; a lista 2D da fatia 5; a textura nítida nela, da fatia 8 |
| [Authoring](authoring.md) | Engine | a casca das ferramentas de autoria e o dono do Dear ImGui, só no build de desenvolvimento: as pontes da entrada e do desenho, os painéis com o menu "Ferramentas" e o fundo com encaixe, a escolha única com o painel Inspetor e a arrumação das janelas de cada ferramenta, salva | fatia 5; a arrumação própria de cada ferramenta da fatia 8 |
| [Net](net.md) | Engine | conexões TCP numa thread própria, com as filas e a transformação de bytes do jogo | fatia 1 |
| [Kit: Grid](kit-grid.md) | Kit | a grade de atributos de um mapa, um valor por célula, a regra de andar que o jogo passa e a camada das células com alguém | fatia 8; a ocupação da fatia 9 |
| [Kit: Movement](kit-movement.md) | Kit | a busca de um caminho entre duas células (o A\*), com os custos, a ordem e os limites que o jogo passa, e quem anda por ele tick a tick | fatia 9 |
| [MU: Protocol](mu-protocol.md) | Games | enquadramento, cifra, dialeto 106.3, item e aparência estendidos | fatia 1 |
| [MU: Session](mu-session.md) | Games | a conversa com o OpenMU até "No mundo", os prazos, a época e o ping | fatia 1 |
| [MU: Translate](mu-translate.md) | Games | os pacotes do mundo viram eventos neutros | fatia 1 |
| [MU: World](mu-world.md) | Games | os eventos neutros e a visão do mundo montada com eles; os atributos das células de um mapa, as duas regras de andar e a pasta de cada mapa | fatia 1; os atributos, as regras e as pastas da fatia 8 |
| [MU: Online](mu-online.md) | Games | o cliente online no quadro, o adaptador de servidor (o OpenMU ao vivo e o replay), o transporte de verdade e as opções do `MuClient` | fatia 1; o adaptador e o replay da fatia 2; as opções do visualizador da fatia 4 e as da ferramenta do mapa da fatia 8 |
| [MU: Recording](mu-recording.md) | Games | o formato `.mucap`, a impressão do estado do mundo e o gravador | fatia 2 |
| [MU: Characters](mu-characters.md) | Games | a aparência de um personagem, os dados dos personagens e dos monstros (o `characters.json` e o leitor dele), os estados de cada figura e o desenho de um monstro pelos dados | fatia 1; os dados, os estados e o desenho dos monstros da fatia 6 |
| [MU: Assets](mu-assets.md) | Games | os números das marcas dos materiais dos modelos, os nomes do cache, e o estado e a luz de cada malha | fatia 3; os nomes, os estados e a luz da fatia 4; os dados das figuras e a luz dos personagens e dos monstros da fatia 6; o nome das alturas da fatia 7; o dos atributos, nos dois sentidos, da fatia 8 |
| [MU: Viewer](mu-viewer.md) | Games | o visualizador de modelos do modo de autoria, com a lista dos modelos, os personagens e os monstros, os painéis, os inspetores e as ferramentas sobre a casca, e a captura das cenas de prova dele, só no build de desenvolvimento | fatia 4; as ferramentas da fatia 5; os personagens e os monstros da fatia 6 |
| [MU: MapTool](mu-maptool.md) | Games | a ferramenta do mapa do modo de autoria (`MuClient --authoring --map`), só no build de desenvolvimento: a lista dos mapas do cache e a abertura de um, lidas num worker, os painéis que mostram o mapa visto de cima com o personagem e os objetos em volta dele, numa sessão ao vivo ou gravada, a lista, as camadas de cor e quem está em volta, e os inspetores de uma célula e de um objeto | fatia 8 |
| [MuImport](muimport.md) | Ferramentas do jogo | o `muimport`: lê os modelos, as texturas, as alturas e os atributos dos mapas da instalação e grava o cache, confere as tabelas de dados, identifica os áudios e exporta glTF | fatia 3; as alturas, as tabelas e os áudios da fatia 7; os atributos da fatia 8 |
| [PacketGen](packetgen.md) | Tools | gera do XML do OpenMU o código de todos os pacotes | fatia 1 |
| [VisualProof](visualproof.md) | Tools | compara a captura com a imagem aprovada | fatia 0 |

No módulo MU (`Games/MuOnline`), cada área com uma peça de verdade do jogo tem a sua página, com o nome "MU:". As ferramentas do jogo (`Games/MuOnline/Tools/`) têm a página com o nome da pasta, como as de `Tools/`. A tela da fundação continua provisória ([TD-0014](../TECH_DEBT.md)) e não tem página. No kit (`Kit/GridRpg`, alvo `nexum_gridrpg`), cada área também tem a sua página, com o nome "Kit:". A identificação do kit (`KitIdentity`), que o "outro jogo" dos testes de arquitetura usa, não tem página.
