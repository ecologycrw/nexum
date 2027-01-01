# Arquitetura

> Documento vivo: descreve como o Nexum é **agora** e para onde vai. É atualizado no mesmo PR do código que muda o que ele descreve. A fonte é a Parte III da [especificação de referência](referencia/especificacao-engine-propria-caminho-b.md#parte-iii--arquitetura).

**Como é agora (fatia 10, o chão em 3D):** a engine tem estas peças:

- a base (`nexum_core`), com a matemática, as câmeras, o SHA-256, a leitura e a escrita de bytes com limites e o leitor de JSON, com o `yyjson` por trás ([ADR 0050](adr/0050-dados-dos-personagens-e-dos-monstros.md));
- o tempo e o laço de ticks (`nexum_time`);
- os workers, com a fila de tarefas e a fila de conclusões (`nexum_jobs`);
- o log e o profiler (`nexum_debug`);
- a plataforma com a janela, o teclado e o mouse, o texto digitado, a pasta de usuário e a pasta do próprio programa, e o caminho que uma variável de ambiente dá (`nexum_platform`);
- a placa de vídeo pelo SDL GPU, com as cenas em 3D, o chão delas, a lista 2D desenhada por cima, as contagens de cada um à parte e os shaders próprios (`nexum_render`);
- as conexões TCP (`nexum_net`);
- os formatos do cache: o modelo, a textura, a grade de alturas ([ADR 0052](adr/0052-grade-de-alturas-e-valores-novos-do-indice.md)), a grade de células ([ADR 0054](adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md)), a grade do chão ([ADR 0058](adr/0058-grade-do-chao-e-versao-3-da-conversao.md)) e o índice, e o VFS, que acha um arquivo pelo nome nas fontes que recebe (`nexum_assets`);
- a carga: uma pasta do disco como fonte do VFS, e um modelo levado até a placa em duas fases, num módulo próprio acima dos formatos ([ADR 0059](adr/0059-carga-num-modulo-proprio.md), `nexum_asset_loading`);
- as animações: o esqueleto, o avanço por tick, a pose mostrada, a paleta de ossos e a conferência de que uma peça cabe no esqueleto de outro modelo, com as três regras de escolha das chaves do Classic ([ADR 0051](adr/0051-regras-de-escolha-das-chaves-no-engine-animation.md), `nexum_animation`);
- a casca das ferramentas de autoria, dona do Dear ImGui, só no build de desenvolvimento: os painéis, o menu "Ferramentas", a escolha única com o Inspetor e a arrumação das janelas de cada ferramenta, salva ([ADR 0049](adr/0049-imgui-no-engine-authoring.md), `nexum_authoring`).

Acima da engine, já existe isto:

- **o kit** (`nexum_gridrpg`), com cinco áreas: a [Grid](modules/kit-grid.md), a grade de atributos de um mapa, com a regra de andar que o jogo passa, as células onde há alguém e as alturas do chão, com a célula que um raio atinge; a [Movement](modules/kit-movement.md), a busca de um caminho (o A\*), os passos no tempo e a previsão do andar, que obedece ao servidor; a [Camera](modules/kit-camera.md), a câmera aérea, com o zoom e o ponto debaixo do mouse; a [Light](modules/kit-light.md), a luz de cada canto do chão, com a regra das encostas que o jogo passa; e a [Terrain](modules/kit-terrain.md), o chão em partes prontas para desenhar e as que uma câmera vê;
- **o módulo MU,** que fala o protocolo do cliente 106.3, com o código dos pacotes gerado pelo `packetgen` a partir dos XML do OpenMU. Com `--connect`, o `MuClient` entra num OpenMU sem modificações, fica no mundo e conta no log o que vê. A janela dele ainda mostra o cartão de teste da fatia 0 e só abre com o primeiro quadro pronto;
- **só no build de desenvolvimento,** a gravação de uma sessão e o replay dela sem servidor (`--record` e `--replay`, [MU: Recording](modules/mu-recording.md)), a prova visual (`--capture`, com o `visualproof`) e duas ferramentas de autoria: o visualizador dos modelos, dos personagens e dos monstros (`--authoring`, [MU: Viewer](modules/mu-viewer.md)) e a ferramenta do mapa (`--authoring --map`, [MU: MapTool](modules/mu-maptool.md)), com o chão de Lorencia em 3D e o mapa visto de cima, e nos dois um clique manda o personagem andar;
- **o `muimport`,** a ferramenta do dev, que converte para o cache os modelos, as texturas e, dos mapas, as alturas, os atributos e o chão, confere as tabelas de dados, identifica os áudios e exporta um modelo para glTF ([muimport](modules/muimport.md));
- **os dados do jogo** em JSON próprio: hoje, o `characters.json`, das classes e dos monstros do M1, que o build copia para a pasta `data` ao lado do programa ([ADR 0050](adr/0050-dados-dos-personagens-e-dos-monstros.md)).

Cada módulo da engine, cada ferramenta, cada área do kit e cada área do módulo MU com uma peça de verdade do jogo têm a sua página em [docs/modules](modules/README.md). Todo o resto desta página é o destino.

## Visão geral

```mermaid
flowchart LR
    U["arquivos da instalação<br/>do dev"] -->|no PC do dev| I["muimport<br/>(Games/MuOnline/Tools)"]
    I --> C["cache convertido<br/>formatos da engine"]
    C --> G["MuClient"]
    S["OpenMU<br/>sem modificações"] <-->|TCP, dialeto 106.3| G
    G --> T["tela, som, entrada"]
```

O desenho mostra o desenvolvimento: o dev converte os arquivos da própria instalação, e o `MuClient` lê só o cache convertido. O jogador não importa nada: ele recebe o jogo com os assets dos formatos suportados da engine, num pacote ainda a definir ([ADR 0041](adr/0041-assets-por-conta-do-dev.md)). O servidor é o OpenMU, sem nenhuma mudança.

## Camadas

```mermaid
flowchart TB
    subgraph TOOLS["Ferramentas: nunca entram no build de jogador"]
        T["Tools/<br/>visualproof · packetgen · parity"]
        GT["Games/MuOnline/Tools/<br/>muimport"]
        GT --> T
    end
    subgraph GAME["Games/MuOnline: módulo MU"]
        G["Protocol · Session · Translate · Online · Recording · Assets · Rules<br/>Characters · Items · Effects · World · Ground · Ui · Viewer · MapTool · Foundation · App"]
    end
    subgraph KIT["Kit/GridRpg: kit do gênero"]
        K["Grid · Movement · Camera · Light · Terrain<br/>Inventory · FloatingText · Cursor · Minimap"]
    end
    subgraph ENG["Engine/: a engine Nexum"]
        E["Core · Platform · Time · Jobs · Assets · AssetLoading<br/>World · Render · Animation · Vfx · Audio · Net · Ui · Debug · Authoring"]
    end
    TOOLS -.-> GAME
    GAME -->|"usa só Public/"| KIT
    KIT -->|"usa só Public/"| ENG
```

O diagrama omite a seta direta do módulo MU para a engine, que também é permitida.

| Camada | Pasta | Sabe | Não sabe |
|---|---|---|---|
| **Engine (Nexum)** | `Engine/` | janela, GPU, recursos, entidades, animação, VFX, áudio, bytes de rede, host de UI, diagnóstico, a casca das ferramentas de autoria | grade, inventário, MU |
| **Kit do gênero** | `Kit/GridRpg/` | RPG de ação em grade: grade com camadas de atributos, coordenada dupla, A*, passos com predição e correção, câmera aérea, grade de luz, inventário em grade, texto flutuante, cursor contextual, minimapa | o que cada flag ou cursor **significa** no MU |
| **Módulo MU** | `Games/MuOnline/` | tudo do MU e do OpenMU | — |
| **Ferramentas gerais** | `Tools/` | o que precisarem das três camadas | as ferramentas de um jogo |
| **Ferramentas de cada jogo** | `Games/<Jogo>/Tools/` | o que precisarem da Engine, do Kit, do módulo do jogo e de `Tools/`, inclusive os formatos originais | — |

**Como o kit fica neutro:** os significados são **injetados**. O módulo MU registra, por exemplo, "o bit 0x04 bloqueia o andar" ou "este inventário tem 8×8 células". O kit executa essas regras sem saber de onde elas vêm ([ADR 0002](adr/0002-tres-camadas.md)).

### Regras de dependência

`Games` é o código do jogo, sem a pasta de ferramentas dele.

| De → Para | Engine | Kit | Games | Tools | Ferramentas do jogo |
|---|---|---|---|---|---|
| **Engine** | sim | **não** | **não** | **não** | **não** |
| **Kit** | sim | sim | **não** | **não** | **não** |
| **Games** | sim | sim | sim | **não** | **não** |
| **Tools** | sim | sim | sim | sim | **não** |
| **Ferramentas do jogo** | sim | sim | sim, só o próprio jogo | sim | sim, só as do próprio jogo |

São vigiadas de três formas:

1. cada módulo é um alvo do CMake, que só expõe a pasta `Public/`;
2. a checagem `architecture` recusa `#include` e ligações de alvo que cruzem a fronteira;
3. a checagem `terms` recusa, dentro de `Engine/` e `Kit/`, os nomes do MU e os números de 1.000 para cima que também estão no código de `Games/`. É a regra da "linha vermelha". O que ela não vê está no [guia do dev](setup/DEV.md#as-checagens-do-repositório).

A checagem `architecture` acha os jogos e as ferramentas pelas pastas, sem uma lista escrita à mão, e confere as duas colunas da direita desta tabela ([ADR 0043](adr/0043-ferramentas-de-cada-jogo.md)). Só a pasta exata `Games/<Jogo>/Tools/` conta como ferramenta: `Games/<Jogo>/Private/Tools/`, por exemplo, é código do jogo. A checagem `structure` exige que o `CMakeLists.txt` principal junte cada ferramenta, das duas pastas, só dentro do bloco `if(NEXUM_AUTHORING)`.

**As áreas dentro de um módulo.** O Kit e cada jogo são um alvo só, então o build não separa as áreas deles. Quem separa é o arquivo `areas.txt`, na raiz do módulo ([do módulo MU](../Games/MuOnline/areas.txt) e [do Kit](../Kit/GridRpg/areas.txt)): uma linha por área, com as áreas que ela usa. A checagem `architecture` recusa um uso que a lista não declara, uma área fora da lista, uma área que não existe e uma lista com volta. Assim, por exemplo, a visão do mundo (`World`) nunca usa os pacotes (`Protocol`). Uma ligação nova é uma decisão do plano da fatia ([ADR 0053](adr/0053-areas-declaradas-e-vigiadas.md)). No Kit, a checagem recusa também uma área que o "outro jogo" dos testes não usa ([P-0084](PROPOSALS.md)).

## Estrutura do repositório

Cada módulo segue o mesmo formato:

- `Public/`: só os cabeçalhos que formam a API do módulo;
- `Private/`: a implementação e as dependências pesadas;
- `Tests/`: os testes;
- `CMakeLists.txt`;
- `areas.txt`, só no Kit e nos jogos: as áreas do módulo e quem usa quem.

| Pasta | O que guarda | Alvos do build | Camada |
|---|---|---|---|
| `Engine/Core` | tipos básicos, `Result`, versão, `NEXUM_ASSERT`, handles geracionais e pools, a arena do quadro, a imagem RGBA, o FNV-1a de 64 bits, a matemática com os nomes da engine para a GLM, o SHA-256, a leitura e a escrita de bytes com limites e o leitor de JSON, com o `yyjson` só em `Private/` ([ADR 0050](adr/0050-dados-dos-personagens-e-dos-monstros.md)) | `nexum_core` (`Nexum::Core`), `nexum_core_tests`, `nexum_core_assert_failure_program`, `nexum_core_assert_failure_tests`, os alvos de fuzzing `nexum_core_parse_version` e `nexum_core_json` | Engine |
| `Engine/Time` | o relógio de ticks, os temporizadores de parede e de tick, o diagnóstico do laço e o relógio monotônico | `nexum_time` (`Nexum::Time`), `nexum_time_tests` | Engine |
| `Engine/Jobs` | os workers (N = núcleos − 1, de 1 a 8), a fila de tarefas e a fila de conclusões, que a thread principal lê a cada quadro sem esperar | `nexum_jobs` (`Nexum::Jobs`), `nexum_jobs_tests` | Engine |
| `Engine/Debug` | o log com categorias e níveis, a linha de log montada sem pedir memória (`LogLine`) e as marcações do profiler (o Tracy, opcional) | `nexum_debug` (`Nexum::Debug`), `nexum_debug_tests`, `nexum_debug_terminal_log_tests`, `nexum_debug_profiler_*` | Engine |
| `Engine/Platform` | a fronteira com o SDL3 e o sistema operacional: a entrada pelos *main callbacks*, o teclado e o mouse, o texto digitado, o vídeo, a janela, a espera precisa, a linha do terminal lida sem eco, o PNG em arquivo e na memória, a leitura e a escrita de um arquivo inteiro, também por um arquivo novo que toma o lugar dele, a lista dos arquivos de uma pasta, o estado de um caminho, a pasta de usuário do programa, a pasta do próprio programa, o caminho que uma variável de ambiente dá, as falhas escritas como texto nos testes e, só nos programas de teste, a troca das funções de memória do SDL | `nexum_platform` (`Nexum::Platform`), `nexum_platform_tests`, `nexum_platform_file_bytes_allocation_tests`, `nexum_platform_sdl_memory_tests`, `nexum_platform_link_tests`, `nexum_platform_hidden_line_program`, `nexum_platform_hidden_line_tests`, o alvo de fuzzing `nexum_platform_load_png` | Engine |
| `Engine/Render` | a placa de vídeo pelo SDL GPU: o dispositivo e a escolha do backend, o alvo da janela, o alvo sem janela com a leitura dos pixels, as texturas e as malhas por handle, a lista de cópias, a cena em 3D (a câmera, a profundidade, os ossos, a luz, os materiais e a ordem de desenho), o chão dela (as partes, as texturas numa pilha só e a luz por canto, à parte), a lista 2D desenhada por cima da cena, com cada textura suave ou nítida, os shaders em HLSL compilados pelo dev e gravados no repositório ([ADR 0048](adr/0048-shaders-compilados-no-windows.md)), as estatísticas do quadro, com o chão, a cena e a lista 2D à parte, e o cartão de teste | `nexum_render` (`Nexum::Render`), `nexum_render_shaders`, `nexum_render_tests` e `nexum_render_allocation_tests`, com o teste `nexum_render_shaders_match` do CTest | Engine |
| `Engine/Net` | as conexões TCP, cada uma numa thread própria com o Asio, com a fila de entrada, a única fila de saída e a interface da transformação de bytes que o jogo implementa; um servidor TCP local, só para os testes | `nexum_net` (`Nexum::Net`), `nexum_net_test_server` (`Nexum::NetTestServer`), `nexum_net_tests` | Engine |
| `Engine/Assets` | os formatos do cache, com a escrita e a leitura: o modelo (`.nxmodel`), a textura (`.ktx2`), a grade de alturas (`.nxheight`), a grade de células (`.nxcells`), a grade do chão (`.nxtiles`) e o índice (`cache.nxindex`) ([ADR 0044](adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md), [ADR 0052](adr/0052-grade-de-alturas-e-valores-novos-do-indice.md), [ADR 0054](adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md) e [ADR 0058](adr/0058-grade-do-chao-e-versao-3-da-conversao.md)); e o VFS, com as montagens em ordem de prioridade. Liga só o Core | `nexum_assets` (`Nexum::Assets`), `nexum_assets_tests`, `nexum_assets_allocation_tests`, os alvos de fuzzing `nexum_assets_*` | Engine |
| `Engine/AssetLoading` | o que abre os arquivos do cache e os leva até a placa ([ADR 0059](adr/0059-carga-num-modulo-proprio.md)): a pasta do disco como fonte do VFS e a carga de um modelo, lido num worker e enviado à placa pela thread principal com um orçamento por quadro | `nexum_asset_loading` (`Nexum::AssetLoading`), `nexum_asset_loading_tests` | Engine |
| `Engine/Animation` | o esqueleto de um modelo do cache, com a ordem em que os ossos são postos, a pose de uma chave, que veio do importador, o avanço de um clipe por tick, a pose mostrada entre dois ticks, a paleta de ossos da placa e a conferência de que uma peça cabe no esqueleto de outro modelo | `nexum_animation` (`Nexum::Animation`), `nexum_animation_tests` | Engine |
| `Engine/Authoring` | a casca das ferramentas de autoria e o dono do Dear ImGui ([ADR 0049](adr/0049-imgui-no-engine-authoring.md)): o contexto do ImGui, as pontes da entrada e do desenho, os painéis com o menu "Ferramentas" e o fundo com encaixe, a escolha única com o painel Inspetor e a arrumação das janelas, própria de cada ferramenta; só no build de desenvolvimento | `nexum_authoring` (`Nexum::Authoring`), `nexum_authoring_tests`, `nexum_authoring_allocation_tests`, o alvo de fuzzing `nexum_authoring_layout` | Engine |
| `Kit/GridRpg` | o kit do gênero: hoje, a grade de atributos de um mapa, a regra de andar, as células onde há alguém e as alturas do chão, na área `Grid`; a busca de um caminho, os passos no tempo e a previsão do andar, na área `Movement`; a câmera aérea e o zoom dela, na área `Camera`; a luz de cada canto do chão, na área `Light`; e o chão em partes prontas para desenhar, com as que uma câmera vê, na área `Terrain` | `nexum_gridrpg` (`Nexum::GridRpg`), `nexum_gridrpg_tests`, `nexum_gridrpg_allocation_tests` | Kit |
| `Games/MuOnline` | o módulo MU: o protocolo do 106.3 (`Mu/Protocol`, com os pacotes gerados), um item como o jogo o conhece (`Mu/Items`), a sessão (`Mu/Session`), a tradução em eventos neutros (`Mu/Translate`), a visão do mundo, o significado dos atributos de uma célula, as duas regras de andar e a pasta de cada mapa (`Mu/World`), as regras do andar, com os números do original, a ordem do personagem e o andar dos outros na visão (`Mu/Rules`), os números do chão, da luz dele e da câmera em cima, com o que cobre cada célula, o andar da água, as duas opções da luz das encostas, o ponto que a câmera segue, a carga do chão de um mapa até a placa e o que uma câmera vê dele na cena (`Mu/Ground`), o cliente online com o adaptador de servidor e o replay (`Mu/Online`), a gravação `.mucap` (`Mu/Recording`), a aparência de um personagem, os dados dos personagens e dos monstros (o leitor do `characters.json`), os estados de cada figura e o desenho de um monstro pelos dados (`Mu/Characters`), as marcas dos materiais, os nomes do cache e o estado e a luz de cada malha (`Mu/Assets`), o visualizador de modelos, com a lista dos modelos, os personagens e os monstros, os painéis, os inspetores e as ferramentas sobre a casca, e as cenas de prova dele, só no build de desenvolvimento (`Mu/Viewer`), a lista e a abertura dos mapas da ferramenta do mapa, o chão em 3D, com a câmera em cima dele e a captura, a escolha de uma célula ou de um objeto, com os inspetores, e os painéis que os mostram e que mandam o personagem andar, juntos na casca, e a volta que ele faz sozinho com o `--walk`, também só nele (`Mu/MapTool`), a tela da fundação, a cena de prova dela, os relatórios do laço e o trabalho do processador por quadro (`Mu/Foundation`) e as opções da linha de comando (`Mu/App`) | `MuOnline`, `muonline_tests`, `muonline_packet_tests`, `muonline_frame_allocation_tests`, `muonline_real_cache_tests`, `muonline_viewer_test_cache`, `muonline_map_test_cache`, os alvos de fuzzing `muonline_*` | Games |
| `Games/MuOnline/App` | o ponto de entrada do jogo, e a cópia dos arquivos de dados para a pasta `data` ao lado dele | `MuClient`, `muonline_data`, `muclient_*` | Games |
| `Games/MuOnline/Data` | só JSON próprio, com as fontes ([ADR 0040](adr/0040-pasta-de-dados-do-modulo-mu.md)): desde a fatia 6, o `characters.json`, com os dados dos personagens e dos monstros ([ADR 0050](adr/0050-dados-dos-personagens-e-dos-monstros.md)); no M7, o catálogo de sons. O build o copia para a pasta `data` ao lado do `MuClient` | — | Games |
| `Games/MuOnline/Tools/MuImport` | o importador do dev: lê os modelos, as texturas e, dos mapas, as alturas, os atributos e o chão da instalação e grava o cache, confere as tabelas de dados, identifica os áudios e exporta glTF ([ADR 0042](adr/0042-conversao-offline-pelo-dev.md)); só no build de desenvolvimento | `muimport_formats`, `muimport_output`, `muimport_tool`, `muimport`, `muimport_tests`, `muimport_gltf_tests`, `muimport_link_tests`, `muimport_allocation_tests`, `muimport_real_data_tests`, os alvos de fuzzing `muimport_model`, `muimport_ozj`, `muimport_ozt`, `muimport_ozb`, `muimport_att`, `muimport_map`, `muimport_tables` e `muimport_audio` | Ferramentas do jogo |
| `Tools/PacketGen` | o gerador do codec, em Python, que todo build roda pelo `cmake/NexumPacketGen.cmake`; a pasta do build só tem os testes do gerador, no build de desenvolvimento | `packetgen_tests`, `packetgen_script_tests` | Tools |
| `Tools/VisualProof` | a comparação de imagens da prova visual; só no build de desenvolvimento | `visualproof_comparison`, `visualproof`, `visualproof_tests` | Tools |
| `third_party/openmu` | os XML de pacotes e o esquema do OpenMU (MIT), da base `b53c704c6`, com o aviso da licença | — | terceiros |
| `tests/architecture` | provas de arquitetura: um "outro jogo" que usa só a Engine e o Kit, o contador de alocações do quadro e os canários dos sanitizers | `other_game`, `other_game_tests`, `nexum_test_allocation_counter`, `sanitizer_canary_*`, `sanitizers_catch_*` | testes |
| `tests/integration/openmu` | o servidor de teste (o OpenMU 0.10.1 no Docker) e os testes de integração do `MuClient`, inclusive o que grava e reproduz, o da ferramenta do mapa e o que anda e lê o log do servidor, que só rodam com o endereço do servidor configurado | `openmu_muclient_*`, `openmu_wrong_walk` | testes |
| `tests/support` | o `main` comum dos testes, que escreve o nome de cada caso antes de ele começar ([P-0068](PROPOSALS.md)) e lê do ambiente o filtro do `--case` ([P-0072](PROPOSALS.md)), o log em memória, os caminhos dos testes (em UTF-8, e a pasta de saída dentro da pasta de build), o `main` que roda as sementes de cada alvo de fuzzing, as falhas como texto dos dois `main`, o teste da semente que falha de propósito, os testes do caso que não chega ao fim, o teste da pasta de saída e o backend esperado da segunda rodada, com o Direct3D 12, dos testes de memória com a placa ([P-0051](PROPOSALS.md)) | `nexum_test_main`, `nexum_test_main_tests`, `nexum_test_main_takes_the_filter_of_the_environment`, `nexum_test_log`, `nexum_test_paths`, `nexum_test_gpu_backend`, `nexum_fuzz_seed_main`, `nexum_test_failures`, `nexum_failing_seed_program`, `nexum_failing_seed_ends_its_test_at_once`, `nexum_unfinished_case_program`, `nexum_test_main_names_the_case_that_stopped`, `nexum_test_main_names_the_case_that_crashed`, `nexum_test_output_stays_in_the_build_folder` | testes |
| `tests/fuzz` | o pedido da hora de fuzzing (`one-hour.txt`), com os alvos que o fluxo `fuzz-hour` do GitHub roda por 1 hora cada ([guia de desenvolvimento](setup/DEV.md#a-hora-de-fuzzing)) | — | testes |
| `tests/visual` | os testes da prova visual e as imagens aprovadas pelo dono (`approved/`, uma trava) | `visual_proof_0000_test_card`, `visual_proof_0004_model_viewer`, `visual_proof_0006_authoring_shell`, `visual_proof_0006_puppet_parts`, `visual_proof_0010_ground`, `visual_proof_0010_map_tool` | testes |
| `scripts/` | comando único (`dev.py`) e checagens em Python | — | infraestrutura |
| `cmake/` | as funções que declaram módulos, programas, testes, alvos de fuzzing e o código gerado dos pacotes | — | infraestrutura |
| `docs/`, `specs/`, `templates/` | documentação, fatias e modelos | — | — |

Pastas que ainda não existem e quando entram:

| Pasta | O que vai guardar | Marco |
|---|---|---|
| `Engine/World` | a fachada sobre o EnTT | na primeira fatia que precisar de entidades, no máximo no M4 ([TD-0029](TECH_DEBT.md)) |
| `Tools/Parity`, `Content/` | cenas de referência; conteúdo próprio de teste, sem nada do MuMain (o jogo convertido fica no cache, fora do Git: [ADR 0042](adr/0042-conversao-offline-pelo-dev.md)) | M3 |
| `Engine/Vfx`, `Engine/Ui`, `Engine/Audio` | partículas e rastros; host do RmlUi; miniaudio | M5 a M7 |

Uma pasta só nasce na fatia que precisa dela ([ADR 0022](adr/0022-organizacao-do-repositorio.md)). A gravação e o replay ficaram no módulo MU, e não em `Tools/CaptureReplay`, porque o próprio `MuClient` grava e reproduz; esse programa à parte só nasce quando houver uma necessidade dele ([ADR 0035](adr/0035-adaptador-de-servidor-gravacao-e-replay.md)). As ferramentas de um jogo ficam em `Games/<Jogo>/Tools/` ([ADR 0043](adr/0043-ferramentas-de-cada-jogo.md)); o `PacketGen` continua em `Tools/`, como exceção. As pastas de ferramentas também usam PascalCase, como os módulos; o programa pode ter um nome em minúsculas (`Tools/VisualProof` gera o `visualproof`).

## O quadro

```mermaid
flowchart TB
    A["1. Entrada (a cada quadro)<br/>eventos do SDL, UI, câmera, cursor"] --> B["2. Rede<br/>retira os eventos traduzidos, sem aplicar"]
    B --> C["3. Relógios de parede<br/>ping, prazos, reconexão"]
    C --> D["4. Cargas concluídas<br/>envios à GPU, até 2 ms"]
    D --> E{"5. Acumulador ≥ 40 ms?<br/>no máximo 5 ticks por quadro"}
    E -->|sim| F["Tick: guarda o estado anterior → aplica os eventos em ordem<br/>→ executa os comandos → sistemas"]
    F --> E
    E -->|não| G["6. Desenho (só lê)<br/>retrato interpolado → passes → UI → cursor"]
```

- Tudo o que **muda o jogo** acontece dentro do laço de ticks. Fora dele, só entrada, rede (retirar, não aplicar), relógios de parede e desenho.
- Os eventos do servidor são aplicados **antes** dos comandos e dos sistemas, para o tick ver o mundo já corrigido.
- O desenho recebe um **retrato** interpolado com α e não tem como escrever no mundo.
- Comandos de jogo nunca são repetidos para "recuperar" ticks; o excesso de atraso é descartado ([ADR 0005](adr/0005-tick-fixo-de-25-hz.md)).
- Hoje, o laço do `MuClient` já segue essa ordem. Com `--connect` ou `--replay`, a rede, os relógios de parede e o começo de cada tick rodam o cliente online (`Mu/Online`). No visualizador (`Mu/Viewer`), as ferramentas da casca rodam no passo 1, com a entrada: os eventos vão primeiro à casca, os painéis desenham e podem chamar os comandos do visualizador, e a lista 2D delas fica pronta; o passo 4 completa as tarefas dos workers e envia à placa o que eles leram, até 2 ms por quadro; e o desenho mostra a pose entre dois ticks com o α e, por cima, a lista 2D das ferramentas, que ele só lê; a ferramenta do mapa (`Mu/MapTool`) segue a mesma ordem, com a lista e o mapa que os workers leram no passo 4 e, com uma sessão, o mesmo cliente online: os passos 2 e 3 até a sessão terminar, e os ticks também depois, para o personagem acabar o passo começado, e os outros, o caminho deles. As marcas de quem anda aparecem entre dois ticks, com o α em que o quadro anterior parou. A câmera do chão em 3D também, para o chão e as marcas serem do mesmo momento; o zoom dela anda nos ticks, e o desenho põe o chão que ela vê por baixo da lista 2D, com a água no tempo do relógio do programa. O chão de um mapa vai à placa no passo 4, dentro dos mesmos 2 ms. O clique que manda o personagem andar chega no passo 1, e a ordem sai nos ticks do mesmo quadro ou do primeiro que tiver um. A volta do `--walk` dá a ordem dela logo antes de cada tick, no passo 5. Antes, no passo 4, a ferramenta do mapa entrega ao cliente online a grade do mapa do personagem, para o andar; na tela da fundação, o passo das cargas continua marcado no código, vazio.
- O cliente online fala com o servidor só pelo **adaptador de servidor**, que tem duas implementações: o OpenMU ao vivo e o replay de uma gravação `.mucap`. O cliente não sabe de onde vêm os eventos. Cada evento leva a época da sua mensagem, e o tick descarta os de uma época velha antes de aplicar os outros ([ADR 0035](adr/0035-adaptador-de-servidor-gravacao-e-replay.md)). Os comandos do jogador saem pelo mesmo contrato, dentro do tick e depois dos eventos, como valores neutros de tamanho fixo; o primeiro é o andar ([ADR 0055](adr/0055-comandos-no-contrato-e-mucap-2.md)). Num replay, eles vêm da gravação, no tick em que saíram, e o personagem os repete. O tick do cliente online roda nesta ordem: os eventos, um a um, na visão do mundo e no andar de quem eles dizem; os comandos; os passos de todos; quem está em cada célula; e o aviso do fim ao servidor. A visão guarda só o que o servidor disse. A célula em que cada um está agora, entre a origem e o destino que ele disse, fica no andar, e a do personagem vai à frente dele ([ADR 0056](adr/0056-andar-do-personagem.md)).

## Threads e filas

| Thread | Faz | Não faz |
|---|---|---|
| Principal | eventos do SDL, ticks, desenho e envio à GPU, UI, comandos de áudio | bloquear em disco ou rede |
| Rede (uma por conexão) | ler e escrever no socket, enquadrar, cifrar e decifrar | tocar no estado do jogo |
| Workers (N = núcleos − 1, de 1 a 8) | ler, descompactar, decodificar texturas, montar malhas; avaliar poses em paralelo quando há muitos personagens | enviar dados para a GPU |
| Áudio (interna do miniaudio) | mixagem | — |

As poses dos esqueletos são avaliadas na fase de desenho do quadro, com o α ([ADR 0005](adr/0005-tick-fixo-de-25-hz.md)): a principal pode dividir esse trabalho entre os workers e espera o resultado antes de enviar o quadro à GPU. O que os workers calculam é só do desenho e nunca muda o estado do jogo (INV-04).

Hoje, os workers do `Engine/Jobs` já funcionam assim: a principal lê a fila de conclusões no passo 4 do quadro, sem esperar, e as filas reservam a memória quando os workers começam. O trabalho deles é ler e conferir arquivos do cache: um modelo com as texturas dele, para a carga do `Engine/AssetLoading`, o índice, para a lista de cada ferramenta de autoria, a grade de um mapa, com as contagens dela (`Mu/MapTool`), e o chão de um mapa inteiro, já montado como a placa o recebe (`Mu/Ground`); as tarefas não têm prioridade, e as poses são calculadas só na principal ([TD-0048](TECH_DEBT.md)).

A rede entrega à principal uma fila de mensagens já decifradas. A principal entrega à rede **uma única fila de saída**: a cifra e o contador são aplicados só na thread de rede. Não existe thread de simulação até que uma medição mostre o tick passando de 8 ms com frequência ([ADR 0006](adr/0006-modelo-de-threads.md)).

Hoje, a `Connection` do `Engine/Net` já funciona assim. As duas filas reservam a memória quando a conexão abre e são trocadas sob mutex. A thread de rede roda o Asio em passos de 5 ms e olha a fila de saída entre um passo e outro. Acordá-la pelo próprio Asio pediria memória na thread principal a cada mensagem.

## Memória e ciclo de vida

- **Por quadro** e **por tick:** arenas zeradas a cada ciclo. Nada de alocações soltas no caminho quente.
- **Pools** de tamanho fixo para partículas, efeitos e rastros. Quando um pool enche, o mais velho é descartado e uma métrica é registrada.
- **Grupos de vida** dos recursos: global, por mapa e por cena. Trocar de mapa libera o grupo do mapa anterior. Hoje, o chão de um mapa já é uma peça só, solta inteira quando outro é pedido ([MU: Ground](modules/mu-ground.md#a-carga-de-um-mapa)); os grupos chegam com os objetos do mapa ([TD-0049](TECH_DEBT.md)).
- **Handles geracionais** em vez de ponteiros para tudo o que pode morrer: entidades, recursos, vozes de áudio.

## Fronteiras entre camadas

Interfaces conceituais. Os nomes finais nascem nas fatias.

| Fronteira | O que a camada de baixo vê | Decisão |
|---|---|---|
| Rede | só bytes. O módulo MU implementa a transformação (tamanho da mensagem, abrir, fechar): o `MessageCodec` do `Engine/Net`, que o `ClientCodec` do `Mu/Protocol` implementa | [ADR 0010](adr/0010-rede-adaptador-em-camadas.md) |
| Recursos | só formatos da engine, pelo VFS; carga assíncrona com handles. Os formatos do modelo, da textura, das três grades de um mapa (alturas, células e chão) e do índice e o VFS já estão no `Engine/Assets`, e a carga de um modelo em duas fases, no `Engine/AssetLoading`; o jogo dá só os nomes das texturas a tentar. A do chão de um mapa segue as mesmas fases e fica no módulo MU (`Mu/Ground`) | [ADR 0042](adr/0042-conversao-offline-pelo-dev.md), [ADR 0044](adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md), [ADR 0052](adr/0052-grade-de-alturas-e-valores-novos-do-indice.md), [ADR 0054](adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md), [ADR 0058](adr/0058-grade-do-chao-e-versao-3-da-conversao.md) e [ADR 0059](adr/0059-carga-num-modulo-proprio.md) |
| Kit | regras injetadas: "andável", "zona segura", tamanho do inventário, tipos de texto flutuante. Hoje, as do andar, das alturas, da câmera, da luz e do que cobre o chão: o módulo MU dá os números de cada regra à grade do kit ([Kit: Grid](modules/kit-grid.md)), os custos, os limites e o ritmo à busca, aos passos e à previsão ([Kit: Movement](modules/kit-movement.md)), os ângulos, as distâncias e o ritmo do zoom à câmera ([Kit: Camera](modules/kit-camera.md)), o sol e a soma das encostas à grade de luz ([Kit: Light](modules/kit-light.md)), e as texturas de cada célula às partes do chão ([Kit: Terrain](modules/kit-terrain.md)) | [ADR 0002](adr/0002-tres-camadas.md) |
| Desenho | o jogo descreve (malha, pilha de passes, pose, transformação, luz); o render decide. Hoje, o módulo MU traduz as marcas e o canal alfa de cada malha num material neutro (a mistura, os lados, a profundidade e o recorte) e dá os números da luz; do chão, ele dá as texturas de cada célula, a mistura, a luz de cada canto e quanto a água andou. O `Engine/Render` não sabe que são do MU | [ADR 0057](adr/0057-render-forward-e-luz-das-encostas.md) |

## Modos de operação

| Recurso | Runtime (jogador) | Authoring (desenvolvimento) |
|---|---|---|
| Executável | `MuClient` (Release) | `MuClient` (Dev) com `--authoring` |
| Rede | conectada ao OpenMU | conectada, offline ou reproduzindo uma gravação |
| Escrita em disco | no destino, só a configuração e os logs (M7); hoje, nada | hoje, o cache convertido, as gravações `.mucap`, as capturas em PNG e a arrumação das janelas; no M15, também o `.att` do servidor |
| Ferramentas | nenhuma (removidas na compilação) | ImGui: inspetores, editores, console, profiler. Hoje, a casca do `Engine/Authoring`, com os painéis e o Inspetor do visualizador e os da ferramenta do mapa |

A opção do CMake `NEXUM_AUTHORING` liga o modo de autoria no build de desenvolvimento e o desliga no build de jogador. Hoje o `MuClient --version` já diz qual dos dois é, e um teste procura nos bytes do `MuClient` as duas marcas do modo de autoria, textos que só o código do visualizador e o da casca das ferramentas têm: o build de desenvolvimento tem as duas, e o de jogador, nenhuma (CA-19 da fatia 4 e CA-03 da fatia 5). O visualizador de modelos (`--authoring`) e a ferramenta do mapa (`--authoring --map`), com as ferramentas da casca, a captura da prova visual (`--capture`, com o `--tools`, o `--parts`, o `--map` e o `--ground`), a gravação e o replay (`--record`, `--server-version` e `--replay`), o lugar da câmera e a volta do personagem na ferramenta do mapa (`--at` e `--walk`), o `Tools/VisualProof` e o `muimport` só existem no build de desenvolvimento, e o build de jogador recusa as opções.

## Invariantes

Regras que nunca mudam sem um ADR. A coluna **Garantia** diz quem confere cada uma.

| ID | Invariante | Garantia |
|---|---|---|
| INV-01 | **O servidor manda.** O cliente pede e encena; prevê só a apresentação (começar a animação, começar a andar), nunca resultado (dano, HP, posição final, item), e aceita a correção | revisão; testes da visão do mundo, só com eventos neutros (`Games/MuOnline/Tests/WorldViewTest.cpp`), e da previsão do andar, com cada resposta do servidor (`Kit/GridRpg/Tests/PredictedWalkTest.cpp` e `Games/MuOnline/Tests/OnlineWalkTest.cpp`) |
| INV-02 | **Três camadas, dependência só desce:** Games → Kit → Engine. A Engine funciona sem o Kit, e o Kit sem o módulo MU. As ferramentas, em `Tools/` e em `Games/<Jogo>/Tools/`, nunca entram no build de jogador, e nenhuma camada depende delas. `Tools/` não depende das ferramentas de um jogo ([ADR 0043](adr/0043-ferramentas-de-cada-jogo.md)) | checagem `architecture` (includes e CMake, com os jogos e as ferramentas achados pelas pastas), o "outro jogo" de `tests/architecture/OtherGame` e a checagem `structure` (cada ferramenta só dentro do bloco `if(NEXUM_AUTHORING)`) |
| INV-03 | **Linha vermelha:** Engine e Kit não sabem o que é MU (nomes, números, códigos de pacote, o namespace `mu`). Os significados são injetados | checagem `terms` (os nomes e os números de 1.000 para cima que também estão no jogo), checagem `architecture` (cada área do Kit usada também pelo "outro jogo" de `tests/architecture/OtherGame`) e revisão (também do [caso em que os números do MU dariam outro resultado](CONVENTIONS.md#padrões-da-casa)) |
| INV-04 | **O desenho só lê:** nada que acontece durante o desenho muda o estado do jogo | revisão; checagem de escrita no build Dev (M3) |
| INV-05 | **Tempo fixo:** a lógica anda em ticks de 40 ms, sem fator por quadro; o desenho interpola; relógios de parede são monotônicos e independentes de quadros e ticks | testes do laço (`Engine/Time/Tests/TickClockTest.cpp`); checagem `cpp-rules` (relógios do sistema só em `Engine/Time/Private` e nas ferramentas, em `Tools/` e `Games/<Jogo>/Tools/`) |
| INV-06 | **O quadro nunca espera** por rede ou disco | testes e revisão |
| INV-07 | **Aleatoriedade determinística:** gerador próprio, com fluxos separados para simulação, desenho e UI; o `rand()` do sistema é proibido | checagem `cpp-rules` e testes |
| INV-08 | **O jogo nunca abre um arquivo original:** só os formatos da engine, pelo VFS. Só o `muimport` lê os originais. A única exceção à conversão são os áudios: o `muimport` os copia sem recodificar, e o jogo abre só a cópia do cache ([ADR 0042](adr/0042-conversao-offline-pelo-dev.md)) | checagem `terms` (recusa os nomes de formato na Engine, no Kit e no resto de `Games/`, e os aceita só nas ferramentas, em `Tools/` e `Games/<Jogo>/Tools/`) e revisão |
| INV-09 | **Rede em ordem:** os eventos recebidos são aplicados um a um, na ordem de chegada, com a época; toda saída passa por uma única fila, e a cifra e o contador só existem na thread de rede | testes e o replay das gravações `.mucap` (desde a fatia 2) |
| INV-10 | **Cada biblioteca externa tem um dono declarado** e só aparece nele: SDL em Platform e Render (o SDL GPU só no Render); Asio em Net; EnTT em World; RmlUi em Ui; Tracy em Debug; ImGui no `Engine/Authoring`, que só existe no build de desenvolvimento; miniaudio em Audio; o `yyjson` no Core, só na pasta `Private/`, atrás do leitor neutro de JSON; a `libjpeg-turbo` no `MuImport`, só em `Private/Formats/Texture/`; e a `cgltf` só nos testes do `MuImport`. Os cabeçalhos públicos não a expõem. A exceção são os **tipos de vocabulário** (`tl::expected` e GLM): cada um aparece num único cabeçalho do Core, que lhes dá nomes da engine (`Result.hpp` e `Math.hpp`); a GLM também aparece na pasta `Private/` do Core. O ImGui tem uma exceção parecida, o cabeçalho único `Nexum/Authoring/Gui.hpp`, pelo qual os painéis das ferramentas de cada jogo o usam; o `imgui_internal.h` só aparece na pasta `Private/` do `Engine/Authoring`. Os donos das bibliotecas planejadas estão no [ADR 0033](adr/0033-dono-de-cada-biblioteca-externa.md); o [ADR 0043](adr/0043-ferramentas-de-cada-jogo.md) só muda a pasta do `MuImport` nessa tabela, para `Games/MuOnline/Tools/MuImport`, e o [ADR 0049](adr/0049-imgui-no-engine-authoring.md), o dono do ImGui, do `Engine/Debug` para o `Engine/Authoring`; o [ADR 0050](adr/0050-dados-dos-personagens-e-dos-monstros.md) escolhe o `yyjson` como a biblioteca JSON, com o dono que o ADR 0033 reservou | checagem `architecture` |
| INV-11 | **Memória com dono claro:** RAII; handles geracionais para tudo o que pode morrer; sem `new` e `delete` soltos | checagem `cpp-rules`, clang-tidy e sanitizers |
| INV-12 | **Dados de fora não são confiáveis:** todo dado de rede ou de arquivo é validado, com limites, antes do uso; leitores e decodificadores passam por fuzzing | testes com dados inválidos, testes de memória das leituras, sanitizers e fuzzing (60 segundos por alvo na CI, e 1 hora por alvo antes de fechar um marco, a pedido, no fluxo `fuzz-hour`: feita nos 13 alvos do M1, na fatia 7, nos leitores novos ou mudados das fatias 8 e 10 e, na fatia 9, nos 8 que faltavam, os da rede e o da gravação entre eles) |
| INV-13 | **Caminho quente sem alocação solta:** arenas por quadro e por tick; pools com orçamento | testes de alocação do quadro (`Games/MuOnline/Tests/FrameAllocationTest.cpp`, no visualizador, `Games/MuOnline/Tests/ViewerFrameAllocationTest.cpp` e, na ferramenta do mapa, `Games/MuOnline/Tests/MapAppFrameAllocationTest.cpp` e, com todos andando, `MapWalkFrameAllocationTest.cpp`, com o chão em 3D, `GroundFrameAllocationTest.cpp`, com a janela das ferramentas em `ToolWindowFrameAllocationTest.cpp`, com o contador de `tests/architecture/frame_allocations`) e revisão |
| INV-14 | **Erros esperados por valor** (`Result`); exceções só nas ferramentas offline, nunca atravessando um módulo do runtime | checagem `cpp-rules` (`throw` só nas ferramentas, em `Tools/` e `Games/<Jogo>/Tools/`, e nos testes de `tests/`) e revisão |
| INV-15 | **Três compiladores, três sistemas:** o código compila em MSVC, Clang e GCC, e os testes rodam em Windows, Linux e macOS | CI |
| INV-16 | **Sala limpa:** nada do código do MuMain; o comportamento vem de specs da central, com fontes; toda constante vem de uma spec que cita a origem | hook `guard-central`, seção "Fontes da central usadas" no plano, seção "Sala limpa" no relatório e revisão |
| INV-17 | **Nada do MuMain no repositório público:** modelos, texturas, sons, tabelas e imagens de referência ficam na máquina do dev | checagem `structure` (extensões e nomes dos arquivos originais) e revisão |
| INV-18 | **Nenhum segredo no repositório;** a senha nunca vai para o disco, e o log de pacotes mascara credenciais | hook de pre-commit, detecção do GitHub e revisão |
| INV-19 | **O build de jogador** não tem modo de autoria, socket de automação nem inspetor de pacotes | teste do `MuClient --version` no build Release, teste da marca do modo de autoria nos bytes do `MuClient`, nos dois builds, e a checagem `structure` (o `Engine/Authoring`, dono do ImGui, só dentro do bloco `if(NEXUM_AUTHORING)` do `CMakeLists.txt` principal: [ADR 0049](adr/0049-imgui-no-engine-authoring.md)) |
| INV-20 | **Paridade se mede, não se declara:** um nível P0–P3 só é atingido quando o teste dele passa | vetores do OpenMU (M2), replays e imagens de referência (M3) |
