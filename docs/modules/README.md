# Módulos

> Documentos vivos: cada página nasce na fatia que cria o sistema, a partir de `templates/module.md`, e é atualizada no mesmo PR que muda o sistema ([WORKFLOW](../WORKFLOW.md)).

| Módulo | Camada | O que faz | Desde |
|---|---|---|---|
| [Core](core.md) | Engine | assert, erros por valor, handles, memória do quadro, imagem RGBA, o FNV-1a, a matemática, o SHA-256 e a leitura e a escrita de bytes com limites | preparação; peças das fatias 0, 2 e 3 |
| [Time](time.md) | Engine | relógio monotônico, laço de ticks de 40 ms, temporizadores e diagnóstico | fatia 0 |
| [Debug](debug.md) | Engine | log por categoria e nível, a linha de log sem pedir memória e o profiler Tracy atrás de macros | fatia 0; o `LogLine` da fatia 1 |
| [Platform](platform.md) | Engine | entrada do programa, eventos, janela, vídeo, espera, linha sem eco, PNG em arquivo e na memória, arquivo inteiro, o estado de um caminho e o log do SDL | preparação; peças das fatias 0 a 3 |
| [Assets](assets.md) | Engine | os formatos do cache: o modelo, a textura e o índice, com a escrita e a leitura | fatia 3 |
| [Render](render.md) | Engine | placa de vídeo pelo SDL GPU, texturas, lista de desenho e alvos | fatia 0 |
| [Net](net.md) | Engine | conexões TCP numa thread própria, com as filas e a transformação de bytes do jogo | fatia 1 |
| [MU: Protocol](mu-protocol.md) | Games | enquadramento, cifra, dialeto 106.3, item e aparência estendidos | fatia 1 |
| [MU: Session](mu-session.md) | Games | a conversa com o OpenMU até "No mundo", os prazos, a época e o ping | fatia 1 |
| [MU: Translate](mu-translate.md) | Games | os pacotes do mundo viram eventos neutros | fatia 1 |
| [MU: World](mu-world.md) | Games | os eventos neutros e a visão do mundo montada com eles | fatia 1 |
| [MU: Online](mu-online.md) | Games | o cliente online no quadro, o adaptador de servidor (o OpenMU ao vivo e o replay), o transporte de verdade e as opções do `MuClient` | fatia 1; o adaptador e o replay da fatia 2 |
| [MU: Recording](mu-recording.md) | Games | o formato `.mucap`, a impressão do estado do mundo e o gravador | fatia 2 |
| [MU: Assets](mu-assets.md) | Games | os números das marcas dos materiais dos modelos | fatia 3 |
| [MuImport](muimport.md) | Ferramentas do jogo | o `muimport`: lê os modelos e as texturas da instalação, grava o cache e exporta glTF | fatia 3 |
| [PacketGen](packetgen.md) | Tools | gera do XML do OpenMU o código de todos os pacotes | fatia 1 |
| [VisualProof](visualproof.md) | Tools | compara a captura com a imagem aprovada | fatia 0 |

No módulo MU (`Games/MuOnline`), cada área com uma peça de verdade do jogo tem a sua página, com o nome "MU:". As ferramentas do jogo (`Games/MuOnline/Tools/`) têm a página com o nome da pasta, como as de `Tools/`. A tela da fundação continua provisória ([TD-0014](../TECH_DEBT.md)) e não tem página. O kit (`Kit/GridRpg`, alvo `nexum_gridrpg`) está no mesmo caso: hoje ele só tem a identificação do kit (`KitIdentity`), que o "outro jogo" dos testes de arquitetura usa, e a página dele nasce com o primeiro sistema do gênero.
