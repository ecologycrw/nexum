# Convenções

> Aqui fica só o que as ferramentas não verificam sozinhas. Formatação, avisos, funções proibidas, nomes e dependências entre camadas são garantidos por `.clang-format`, `.clang-tidy`, sanitizers e `scripts/checks`. Este documento faz o papel do `CODING_RULES.md` citado na spec ([ADR 0003](adr/0003-linguagem-build-e-dependencias.md), [ADR 0038](adr/0038-convencoes-mao-direita-e-euler.md)).

## Idiomas

A regra dos idiomas fica no [`AGENTS.md`](../AGENTS.md#idiomas). Aqui fica só o complemento: os nomes de arquivos, pacotes e campos de formato do MU ficam como no original, para conseguir comparar com as specs da central.

## Nomes

| O quê | Padrão | Exemplo |
|---|---|---|
| Pastas do produto e módulos | `PascalCase` | `Engine/Platform`, `Kit/GridRpg` |
| Pastas da infraestrutura | minúsculas | `scripts/checks`, `tests/architecture` |
| Alvos do build da engine e do kit | `nexum_<módulo>`, com o alias `Nexum::<Módulo>` | `nexum_core` / `Nexum::Core` |
| Alvos do módulo MU | `MuOnline` (biblioteca), `MuClient` (executável) | — |
| Namespaces | `nexum::<módulo>` na engine, `nexum::gridrpg` no kit, `mu::<área>` no módulo MU | `nexum::core`, `mu::protocol` |
| Arquivos C++ | `PascalCase`, com `.hpp` e `.cpp`, e o nome do tipo principal | `TickClock.hpp` |
| Includes públicos | `Nexum/<Módulo>/<Arquivo>.hpp`, `Nexum/GridRpg/<Área>/<Arquivo>.hpp`, `Mu/<Área>/<Arquivo>.hpp` | `Nexum/Core/Result.hpp` |
| Tipos | `PascalCase` | `TickClock` |
| Funções | `PascalCase` | `AdvanceTime` |
| Variáveis e parâmetros | `camelCase` | `elapsedTicks` |
| Membros privados e protegidos | `m_camelCase` | `m_elapsed` |
| Membros públicos de structs simples | `camelCase` | `major` |
| Constantes (`constexpr`, globais, estáticas) | `kPascalCase` | `kTickMilliseconds` |
| Macros (evitar) | `NEXUM_MAIUSCULAS` | `NEXUM_ASSERT` |
| Identificadores | tipos fortes, nunca `int` cru | `EntityId`, `ServerObjectId`, `MapEpoch` |
| Testes | `<Módulo>/Tests/<Arquivo>Test.cpp` | `Engine/Core/Tests/VersionTest.cpp` |
| Specs | `specs/NNNN-nome-em-kebab-case/` | `specs/0000-fundacao/` |
| ADRs | `docs/adr/NNNN-nome-em-kebab-case.md`, em ASCII | `docs/adr/0005-tick-fixo-de-25-hz.md` |

Funções que a linguagem exige em minúsculas (`begin`, `end`, `size`, `data`, `empty`, `swap`) ficam em minúsculas.

## Convenções do mundo

| Tema | Convenção |
|---|---|
| Eixos | X e Y no chão, **Z para cima** |
| Unidades | as do MU: **100 unidades = 1 célula** |
| Ângulos | graus nos dados e nas ferramentas; radianos no código (nos modelos originais, os ângulos de Euler estão em radianos) |
| Ordem de Euler | `Rz × Ry × Rx`; o importador cria os quaternions **e** guarda os ângulos de Euler, usados no giro da cabeça ([ADR 0038](adr/0038-convencoes-mao-direita-e-euler.md)) |
| Texturas | origem no canto superior esquerdo; o importador inverte o que vier de baixo para cima |
| Tempo | simulação em ticks inteiros; relógio de parede em segundos (`double`) |
| Texto | UTF-8 em tudo; conversão só na borda com o sistema operacional |
| Caminhos | sempre pelo VFS, com barra normal |
| Lateralidade do mundo | **mão direita**; sem rotação, a frente dos modelos normalmente é −Y e a direita é −X (exceção: os boids, que voam para +X local). Conferida nos modelos na fatia 4: o "F" da cena de prova e os modelos reais, no visualizador e no Blender, apareceram sem espelhar ([report](../specs/0004-visualizador/report.md)). O chão dos mapas foi conferido na fatia 10: o "F" da cena `visual_proof_0010_ground`, os pontos que a central dá para a câmera e a cor de uma célula de Lorencia numa foto do MuMain. Faltam os objetos dos mapas, ainda no M3 ([ADR 0038](adr/0038-convencoes-mao-direita-e-euler.md)) |

## Commits

Formato: `tipo(escopo): descrição curta em inglês`

- `tipo`: `feat`, `fix`, `docs`, `test`, `refactor`, `perf`, `build`, `ci` ou `chore`.
- `escopo`: o número da fatia (`0000`) ou a área (`prep`, `docs`, `ci`, `consolidation`).
- Dentro de uma fatia, a descrição começa pela tarefa: `feat(0000): T03 add the tick clock`.
- O fim da mensagem segue o [`CLAUDE.md`](../CLAUDE.md#commits-e-prs).

## Padrões da casa

- **O servidor decide.** Ações do jogador são pedidos; o resultado vem de volta como evento neutro.
- **Significados injetados.** O kit recebe regras do módulo MU (o que bloqueia o andar, o tamanho do inventário). Ele não as conhece.
- **Cada área declara o que usa.** No Kit e em cada jogo, uma área nova ganha a linha dela no `areas.txt` do módulo no mesmo commit em que nasce, com as áreas que ela usa, e o plano da fatia as cita. A checagem `architecture` recusa o resto ([ARCHITECTURE](ARCHITECTURE.md#regras-de-dependência), [ADR 0053](adr/0053-areas-declaradas-e-vigiadas.md)).
- **Cada área do Kit serve também a outro jogo** ([P-0084](PROPOSALS.md)). No mesmo commit em que uma área nova do Kit nasce, o "outro jogo" dos testes (`tests/architecture/OtherGame`) passa a usá-la com os números dele, e o teste dele mostra um caso em que os números do MU dariam outro resultado. Sem essa diferença, o teste passaria também com o MU escondido dentro do Kit. Para conferir, troque os números dele pelos do MU: o teste tem de falhar. A checagem `architecture` recusa a área que ele não usa, mas só vê o `#include`: o caso é de quem escreve o teste, e o revisor o confere. O exemplo é a busca de caminho em `tests/architecture/OtherGame/OtherGameTest.cpp`.
- **O desenho recebe um retrato** e não tem como escrever no mundo.
- **Referência por handle ou ID**, e não por ponteiro direto entre objetos de sistemas diferentes.
- **Dados onde há motivo para ajustar** (itens, monstros, parâmetros de efeitos, sons); código onde não há.
- **A interface pensa no destino, a implementação pensa no agora.**
- **Threads só nas fronteiras.** Rede e carga de arquivos rodam em segundo plano e conversam com a thread principal por filas.
- **Dependências explícitas:** cada objeto recebe o que precisa no construtor.

## Regras de C++

- **C++20**, sem extensões de compilador e sem módulos do C++20. Um recurso do C++23 só entra por ADR, quando os três compiladores o suportarem bem.
- **Memória com dono claro (RAII).** Use `std::unique_ptr` e containers. `new`, `delete`, `malloc` e `free` soltos são proibidos. `std::shared_ptr` só com um motivo escrito.
- **Handles geracionais** para o que pode morrer (entidades, recursos, vozes). Um handle velho é detectado, nunca acessa memória inválida.
- **Ponteiro cru e referência nunca são donos** de nada.
- **Erros por valor:** funções que podem falhar de forma esperada devolvem `Result<T>`. `assert` e log para bugs. **`throw` é proibido no runtime** (`Engine/`, `Kit/`, `Games/`); exceções só nas ferramentas offline (`Tools/` e `Games/<Jogo>/Tools/`, que não faz parte do runtime). Exceções de bibliotecas externas são tratadas na fronteira com elas.
- **`[[nodiscard]]`** em toda função cujo resultado não pode ser ignorado.
- **Buffers com tamanho:** use `std::span`, `std::string_view` e `std::array`. Funções de C sem limite de tamanho, como `strcpy` e `sprintf`, são proibidas.
- **Conversões explícitas:** nada de conversão de inteiros que possa perder valor sem checar.
- **Dados externos passam por um leitor com limites.** Nunca transforme bytes de rede ou de arquivo em struct com `reinterpret_cast` ou `memcpy` direto. Num formato binário novo, use o `ByteReader` do Core, que confere os bytes que restam antes de cada acesso, e chame o `CheckFits` antes de pedir memória para uma contagem lida: o arquivo nunca pede mais memória do que os bytes dele podem conter.
- **Matemática pelo Core.** Use os tipos e as funções de `Nexum/Core/Math.hpp`, nunca `glm::` direto. Os tipos em `float` são o que a engine guarda; as contas que só se arredondam no fim, como a conversão de um modelo, usam os tipos em `double` (`DVec3`, `DQuat` e `DMat4`). A troca entre os dois é sempre escrita no código.
- **Sem estado global mutável.** O clang-tidy recusa variáveis globais que podem mudar (`cppcoreguidelines-avoid-non-const-global-variables`) no código da engine, do kit, dos jogos e das ferramentas; nas pastas de testes, a análise procura só os avisos do compilador, com as opções do build do Linux ([P-0040](PROPOSALS.md)) e o `-Wshadow-all` no lugar do `-Wshadow`, para recusar também um parâmetro de construtor com o nome de um campo ([P-0062](PROPOSALS.md)). Uma exceção só existe quando uma biblioteca de fora não deixa outro caminho, com um `NOLINTNEXTLINE` e o motivo num comentário na linha de cima, como o `currentLaunch` de `Engine/Platform/Private/Application.cpp` (o SDL chama a primeira função do programa sem nenhum dado próprio) e os pontos do profiler em `Engine/Debug/Private/Profiler.cpp` (o Tracy guarda o endereço de cada ponto até o fim do programa). O código do profiler só compila com `NEXUM_PROFILER=ON`, e a análise estática roda sem ele: uma global nova ali passa sem aviso, e fica com a revisão ([TD-0012](TECH_DEBT.md)). Vale para todo `NOLINT`: a checagem `cpp-rules` recusa um que não diga entre parênteses cada regra que desliga, ou que não tenha o motivo na linha de cima, e o resumo de segurança do PR lista cada `NOLINT` novo para o dono ([P-0015](PROPOSALS.md)).
- **Tempo e sorteios** vêm das fontes da engine. Relógios do sistema só em `Engine/Time` e nas ferramentas (`Tools/` e `Games/<Jogo>/Tools/`); `rand` e `srand` são proibidos em todo lugar ([ADR 0015](adr/0015-aleatoriedade-deterministica.md)).
- **O caminho quente não pede memória.** Arenas por quadro e por tick; reserve ao criar e reutilize. Uma função entregue a um `std::function` a cada quadro leva no máximo dois ponteiros, ou vai por referência (`std::cref`): o Linux e o macOS pedem memória para mais que isso, e o Windows, não, então só a CI vê o engano (`MapApp::Frame`).

## Antipadrões proibidos

- Singletons e "managers" globais.
- Herança profunda. Componentes são structs simples; sistemas são funções numa ordem fixa.
- Uma interface para cada classe "por precaução", e camadas sem motivo.
- Abstração antes da necessidade, inclusive um ECS genérico onde uma função direta resolve.
- Lógica de jogo dentro das funções de desenho.
- Thread nova, render graph ou cache sem uma medição que justifique.

## Régua de qualidade

O que um revisor sênior recusaria no Nexum, mesmo com o build e os testes verdes:

- **Função longa:** uma função que faz várias etapas em sequência. Cada etapa vira uma função com nome.
- **Classe com mais de uma responsabilidade:** se a descrição da classe precisa de "e também", ela se divide.
- **Código repetido:** na terceira cópia, vira uma função só (ver a [regra de três](#regra-de-três)). A checagem `cpp-rules` recusa a terceira cópia com o mesmo nome e o mesmo corpo num módulo, fora dos testes ([P-0057](PROPOSALS.md)); a cópia escrita com outras palavras fica com o revisor.
- **Comentário que diz outra coisa que o código:** um comentário diz só o que o código faz hoje. Quem muda um número, um tamanho ou um comportamento procura o valor antigo no repositório inteiro (código, comentários, testes e páginas) e corrige cada lugar antes do commit ([P-0052](PROPOSALS.md)).
- **Tratamento de erro que esconde o problema:** um erro ignorado, ou um `catch` que engole o que não sabe tratar.
- **Nome vago:** `Manager`, `Helper`, `Data`, `Info`, `Util`, `Handler`, `temp`. O nome diz o que a coisa é ou faz.
- **Teste que verifica a implementação e não o comportamento.** Para formatos binários e pacotes, os bytes são fixados no teste.
- **Número mágico sem fonte:** toda constante que reproduz o original cita a spec de onde veio.

Uma parte é verificada por máquina: o clang-tidy limita a complexidade das funções. O resto é conferido pelo revisor, na lista obrigatória dele.

## Regra de três

Uma abstração só nasce quando o mesmo problema aparece pela terceira vez. Na primeira vez, resolve-se direto. Na segunda, nota-se a repetição. Na terceira, abstrai-se, já sabendo o que de fato se repete. As fronteiras entre camadas ([ARCHITECTURE](ARCHITECTURE.md#fronteiras-entre-camadas)) são a exceção, porque são requisitos do produto.

## Código de referência

A IA imita o código que já existe. Por isso, os melhores exemplos de cada padrão são listados aqui conforme surgem.

| Para... | Siga |
|---|---|
| declarar uma biblioteca, um programa ou testes | `cmake/NexumModule.cmake`, com o exemplo em `Engine/Core/CMakeLists.txt` |
| ler dados externos com validação e devolver erros por valor | `Engine/Core/Private/Version.cpp` |
| testar uma leitura com dados inválidos | `Engine/Core/Tests/VersionTest.cpp` |
| esconder uma biblioteca externa atrás do módulo dono | `Engine/Platform/Private/PlatformInfo.cpp`; com objetos da biblioteca, `Engine/Render/Public/Nexum/Render/GpuDevice.hpp` e `Engine/Render/Private/GpuDevice.cpp` |
| guardar objetos que podem morrer por handle geracional, num pool que não cresce | `Engine/Core/Public/Nexum/Core/HandlePool.hpp`, com os testes em `Engine/Core/Tests/HandlePoolTest.cpp` |
| receber o tempo de quem chama, sem relógio dentro, e simular minutos em milissegundos no teste | `Engine/Time/Public/Nexum/Time/TickClock.hpp` e `Engine/Time/Tests/TickClockTest.cpp` |
| receber a saída no construtor, sem estado global | `Engine/Debug/Public/Nexum/Debug/Logger.hpp`, com o log em memória dos testes em `tests/support/Public/Nexum/TestSupport/MemoryLogSink.hpp` |
| montar um quadro sem pedir memória e provar isso | `Engine/Core/Public/Nexum/Core/FrameArena.hpp` e `Games/MuOnline/Tests/FrameAllocationTest.cpp` |
| separar o estado que muda no tick do retrato que o desenho só lê | `Games/MuOnline/Public/Mu/Foundation/FoundationScreen.hpp` |
| testar que um programa falha com a mensagem certa | `Engine/Core/Tests/CMakeLists.txt` (o teste `nexum_core_assert_failure_tests`) |
| juntar a captura e a comparação de uma cena num teste da prova visual | `tests/visual/CMakeLists.txt` |
| falar com a rede sem a thread principal esperar: a engine só vê bytes, e o jogo dá a transformação | `Engine/Net/Public/Nexum/Net/Connection.hpp` e `MessageCodec.hpp`, com o servidor de teste `LoopbackServer.hpp` |
| uma máquina de estados alimentada por mensagens e pelo tempo, testada sem rede | `Games/MuOnline/Public/Mu/Session/Session.hpp` e `Games/MuOnline/Tests/SessionTest.cpp` |
| testar com os vetores da central, cada um com a fonte | `Games/MuOnline/Tests/CipherTest.cpp` |
| um alvo de fuzzing cujas sementes rodam nos testes comuns | `cmake/NexumFuzzing.cmake` e `Games/MuOnline/Tests/FrameReaderFuzzTest.cpp` |
| pôr uma fronteira atrás de um contrato com duas implementações, e provar com uma terceira, de teste, que quem usa não sabe qual é | `Games/MuOnline/Public/Mu/Online/ServerAdapter.hpp`, com o `LiveServer.hpp` e o `ReplayServer.hpp`, e o adaptador de teste em `Games/MuOnline/Tests/OnlineClientTest.cpp` |
| um formato binário próprio, com versão desde o primeiro byte, escrito num espaço reservado e lido com cada recusa e o motivo exato | `Games/MuOnline/Private/Recording/Recording.cpp`, com os bytes fixos e as recusas em `Games/MuOnline/Tests/RecordingTest.cpp` |
| um formato binário com um só jeito de ser escrito, lido pelo `ByteReader` com a forma dos bytes primeiro e as regras do conteúdo depois, iguais às da escrita | `Engine/Assets/Private/ModelReading.cpp` e `ModelRules.cpp`, com os bytes fixos e as recusas em `Engine/Assets/Tests/ModelTest.cpp` |
| provar que uma leitura não pede memória além dos bytes do arquivo | `Engine/Assets/Tests/ModelAllocationTest.cpp`, num programa próprio com o contador de memória |
| um alvo de fuzzing que, além de ler, escreve de novo e confere a ida e a volta | `Engine/Assets/Tests/ModelFuzzTest.cpp`; com a conversão no meio, `Games/MuOnline/Tools/MuImport/Tests/ModelFuzzTest.cpp` |
| uma ferramenta de um jogo dividida em alvos que não se conhecem (as leituras, a parte da engine e o que junta as duas) | `Games/MuOnline/Tools/MuImport/CMakeLists.txt` |
| um programa de linha de comando testado sem terminal: a saída e os erros vêm de quem chama | `Games/MuOnline/Tools/MuImport/Public/MuImport/App/Commands.hpp`, com os testes em `Games/MuOnline/Tools/MuImport/Tests/CommandsTest.cpp` |
| um quadro em 3D na ordem da ARCHITECTURE: as cargas concluídas dentro do orçamento, os ticks, e o desenho que só lê, com a pose entre dois ticks, sem pedir memória | `Games/MuOnline/Public/Mu/Viewer/ModelViewer.hpp` e `Games/MuOnline/Private/Viewer/ModelViewer.cpp` (o `Frame`, o `RunTicks` e o `Draw`), com os testes em `Games/MuOnline/Tests/ModelViewerTest.cpp` e a medição da memória em `Games/MuOnline/Tests/ViewerFrameAllocationTest.cpp`. Siga o quadro, e não o tamanho da classe, que junta responsabilidades demais ([P-0053](PROPOSALS.md)) |
| um trabalho pesado longe da thread principal: lido e conferido num worker e entregue à principal, que envia à placa um pouco a cada quadro | `Engine/AssetLoading/Public/Nexum/AssetLoading/ModelLoader.hpp` e `Engine/AssetLoading/Private/ModelLoader.cpp`, com os testes em `Engine/AssetLoading/Tests/ModelLoaderTest.cpp`; num jogo, com várias peças por quadro e o relógio dado por quem chama, `Games/MuOnline/Public/Mu/Ground/GroundLoading.hpp`, com os testes em `Games/MuOnline/Tests/GroundLoadingTest.cpp` |
| traduzir uma regra do jogo em escolhas neutras da engine, sem a engine saber de onde vêm | `Games/MuOnline/Public/Mu/Assets/MeshDrawing.hpp`, que dá o `MeshMaterial` e a `MeshLight` do `Engine/Render` |
| dar ao kit uma regra do jogo como dado, sem o kit saber o que ela significa | `Kit/GridRpg/Public/Nexum/GridRpg/Grid/AttributeGrid.hpp` (a `WalkRule`) e `Games/MuOnline/Public/Mu/World/MapAttributes.hpp`, com os testes em `Kit/GridRpg/Tests/AttributeGridTest.cpp` e a regra de outro jogo em `tests/architecture/OtherGame/OtherGameTest.cpp` |
| andar antes da resposta do servidor e obedecer a ela, com a conta em números inteiros, para o replay dar sempre o mesmo, e os números do jogo conferidos na compilação | `Kit/GridRpg/Public/Nexum/GridRpg/Movement/PredictedWalk.hpp` e `Games/MuOnline/Public/Mu/Rules/WalkNumbers.hpp`, com os testes em `Kit/GridRpg/Tests/PredictedWalkTest.cpp` e `Games/MuOnline/Tests/HeroWalkTest.cpp` |
| conferir uma busca rápida contra outra, simples e lenta, escrita no próprio teste a partir da descrição, em milhares de casos sorteados com uma semente fixa | `Kit/GridRpg/Tests/GroundRayTest.cpp`, da busca em `Kit/GridRpg/Private/Grid/GroundRay.cpp` |
| pôr uma biblioteca de leitura atrás de um leitor neutro, que confere o texto antes de entregá-lo a ela e devolve o motivo do Nexum, com a linha e a coluna | `Engine/Core/Public/Nexum/Core/Json.hpp` e `Engine/Core/Private/Json.cpp`, com os testes em `Engine/Core/Tests/JsonTest.cpp` |
| ler um arquivo de dados próprio, com cada recusa pelo caminho do campo e o motivo | `Games/MuOnline/Private/Characters/CharactersData.cpp`, com uma recusa por caso em `Games/MuOnline/Tests/CharactersDataTest.cpp` |
| conferir o arquivo de dados do repositório contra as tabelas da central, escritas no teste a partir das seções, à parte do arquivo | `Games/MuOnline/Tests/CharactersFileTest.cpp` |
| um teste que precisa de algo do computador do dev e aparece como pulado sem ele, nunca como passado | `Games/MuOnline/Tests/RealCacheTest.cpp`, com o `SKIP_REGULAR_EXPRESSION` em `Games/MuOnline/Tests/CMakeLists.txt` |
| comparar o desenho da placa com a mesma cena calculada na CPU, em cada backend | `Engine/Render/Tests/SceneDrawTest.cpp`, com as peças comuns em `Engine/Render/Tests/GpuFixture.hpp` |
| um painel das ferramentas de autoria de um jogo: os comandos sem nada do ImGui, e só o desenho com o ImGui, pelo cabeçalho único | `Games/MuOnline/Public/Mu/Viewer/ModelsPanel.hpp` e `Games/MuOnline/Private/Viewer/ModelsPanel.cpp` ([Authoring](modules/authoring.md)) |
| testar um painel com cliques de mentira onde ele desenhou cada controle, lendo o texto que ele mostra | `Games/MuOnline/Tests/ViewerShell.hpp`, com os testes em `Games/MuOnline/Tests/ViewerPanelsTest.cpp` |
| ligar uma biblioteca de terceiros às peças neutras da engine por uma ponte própria, sem pedir memória depois dos primeiros quadros | `Engine/Authoring/Private/InputBridge.cpp` e `Engine/Authoring/Private/DrawBridge.cpp`, com os testes de memória em `Engine/Authoring/Tests/InputBridgeAllocationTest.cpp` e `DrawBridgeAllocationTest.cpp` |

## Testes

- O framework é o **doctest**. O nome do teste descreve o comportamento: `"the tick clock runs 25 ticks per second"`.
- Um teste que prova um critério de aceitação leva a etiqueta `[NNNN-CA-xx]`, e a checagem `docs` a procura nas pastas `tests/`, `Tests/` e `scripts/checks/tests/` ([P-0024](PROPOSALS.md)) e em todo `CMakeLists.txt` ([P-0082](PROPOSALS.md)):
  - em C++, no começo do nome: `TEST_CASE("[0000-CA-04] ...")`;
  - em Python, no começo da docstring de uma função de teste (`test...`): `"""[0003-CA-01] ..."""`. Uma etiqueta num texto de exemplo, num comentário ou no meio da docstring não conta;
  - em CMake, num comentário de linha só de etiquetas, logo antes do comando que declara o teste: `# [0003-CA-02]`, ou `# [0005-CA-15] [0006-CA-13]` num teste que prova dois critérios. Num comentário que tem também outras palavras, a checagem recusa a etiqueta, porque ela não contaria para teste nenhum. Dentro de um texto entre aspas ou entre colchetes (`[[ ]]`), ela não conta.
- A etiqueta vai só nos testes dos programas (ou dos arquivos, nos testes em Python e nas cenas de prova) que o quadro "Testes" do plano lista como prova do critério. Um teste que só ajuda o critério leva um comentário que diz a que critério ele serve, sem a etiqueta: senão, o critério parece provado onde não é, como um teste que roda na CI no lugar de um que a CI pula ([P-0050](PROPOSALS.md)). A checagem `docs` confere isso no plano de cada fatia concluída, a partir da 7: o programa de um teste em C++ é o `nexum_add_tests(`, o `nexum_add_fuzz_target(` (pelo nome do alvo ou pelo programa `_seeds`) ou o `target_sources(` do `CMakeLists.txt` da pasta dele que cita o arquivo pelo nome, com os nomes escritos, sem variáveis; e uma etiqueta num comentário de CMake vale pelo primeiro argumento do comando logo depois dela (num `add_test(`, o nome depois de `NAME`). Uma cena de prova que toma o lugar da de outra fatia leva só as etiquetas da fatia nova, e o critério antigo continua provado pelos outros testes dele.
- **Durante a fatia** ([P-0082](PROPOSALS.md)), a checagem `docs` faz as mesmas perguntas para cada critério assim que todas as tarefas que o citam estão `[x]`: se a etiqueta existe e se está onde o plano diz. Uma tarefa cita o critério na primeira linha dela no `tasks.md`, fora das crases, como em "(CA-01)". Um critério provado à mão começa a coluna "Como é provado" com "verificação manual" e fica para o report. Se a coluna cita antes um programa, a etiqueta é cobrada.
- Tempo e sorteios nos testes vêm das fontes injetadas, nunca do sistema.
- **Um teste que grava arquivos** grava numa pasta dentro da pasta de build do seu programa, pela `FreshFolder` de `tests/support/Public/Nexum/TestSupport/OutputFolder.hpp`, nunca a partir da pasta atual (`std::filesystem::current_path()`), que muda conforme o lugar de onde o programa roda ([P-0033](PROPOSALS.md)).
- Todo leitor de dados externos tem testes com dados inválidos.
- **Um dado de fora que vai para uma biblioteca de terceiros é conferido pelo Nexum antes,** porque o leitor da biblioteca pode confiar no texto e parar o programa. O exemplo é a arrumação das janelas, que a casca confere antes de o ImGui ler qualquer coisa: a soma, que pega a mudança por acidente, e o encaixe, nó por nó, porque uma soma certa não diz que o conteúdo faz sentido (`Engine/Authoring`). O plano lista cada dado de fora da fatia na tabela "Dados de fora (INV-12)", com a conferência e o alvo de fuzzing ([P-0046](PROPOSALS.md)).
- **O teste de um critério olha o efeito onde o critério diz** (a janela, o arquivo gravado, o log, o pacote enviado), e não um valor que ele calcula com o mesmo código do programa. Um teste que compara um valor com ele mesmo não pode falhar ([P-0045](PROPOSALS.md)).
- **Um teste de recusa confere o motivo exato** (a mensagem ou o código do erro), nunca só que falhou. Um teste que só espera "falhou" passa também quando a recusa vem de outro lugar ([P-0020](PROPOSALS.md)).
- **Um teste que diz que algo não acontece** (não aparece, não anda, para de desenhar) mostra primeiro, no mesmo caso, que a mesma conferência vê a coisa quando ela acontece, ou confere que a situação que ele descreve existe. Quem procura no lugar errado, ou sem a situação criada, também não acha nada. A sabotagem dele faz a coisa acontecer. O exemplo é o teste da moldura das marcas, em `Games/MuOnline/Tests/MapMarksTest.cpp` ([P-0069](PROPOSALS.md)).
- **A sabotagem**, onde há risco real de o teste passar pelo motivo errado: nos critérios críticos, nos testes de integração, nos leitores de dados de fora, nos checksums e na cifra, e nas medições de memória. Quando o teste nasce, a conferência que ele prova é desligada de propósito, o teste tem de falhar, e a conferência volta. O resultado vai no corpo do commit da tarefa. Para a sabotagem valer, recompile depois de desligar a conferência, rode o caso pelo nome exato e confira que foi ele que falhou, pelo motivo esperado. Se falhar outro caso, ou nenhum, a sabotagem é refeita ([P-0034](PROPOSALS.md)). A sabotagem muda o programa no caminho que o critério descreve, e nunca algo que o próprio teste também lê: se ela muda o valor esperado junto com o resultado, não prova nada ([P-0045](PROPOSALS.md)). Quando não dá para desligar o que o teste mede, porque não é código do Nexum (a memória que o SDL pede, por exemplo), o teste ganha um caso de controle, que só passa se o instrumento enxergar o que mede. Os testes unitários simples, cujo resultado se confere à vista, dispensam a sabotagem.
- **Um teste que o sistema pode não deixar rodar,** como criar um link simbólico numa conta do Windows sem esse privilégio, fica num programa próprio que diz que pulou, e o CTest o conta como pulado (`SKIP_REGULAR_EXPRESSION`), nunca como aprovado. O exemplo é o `muimport_link_tests`, em `Games/MuOnline/Tools/MuImport/Tests/CMakeLists.txt`.
- **Os programas de teste rodam ao mesmo tempo** no computador do dev ([P-0060](PROPOSALS.md)): um teste não divide com outro programa um arquivo, uma pasta ou uma porta de rede. Se dois programas precisam do mesmo recurso, os dois ganham o mesmo `RESOURCE_LOCK`. Um teste que falha quando algo passa de um tempo deixa o programa dele com `RUN_SERIAL TRUE`, porque um computador ocupado pode atrasá-lo; os exemplos são o `nexum_asset_loading_tests` e o `nexum_platform_tests`. A checagem `timed-tests` recusa os casos que reconhece com segurança ([P-0061](PROPOSALS.md)); os outros, e os dois programas com o mesmo recurso, são conferidos na revisão.
- **Um teste do módulo MU que desenha sem janela** pede o dispositivo de vídeo à `OpenGpu`, de `Games/MuOnline/Tests/GpuOfTests.hpp`, em vez de abrir o seu ([P-0077](PROPOSALS.md)). Com o driver de uma placa de verdade, abrir um dispositivo demora mais que quase todo caso, e com os detectores de memória, cerca de 5 vezes mais. No `muonline_tests`, os casos de um mesmo arquivo dividem um dispositivo, que fecha antes do primeiro caso de outro arquivo e depois de um caso que falha. Só ele é dividido: os depósitos, os alvos e o resto são de cada caso, que os cria e os destrói. Continuam abrindo o seu os testes das janelas do `MuClient`, os das capturas, que provam uma imagem feita do zero, e os da memória do quadro.
- **Um programa de teste de memória que usa a placa roda duas vezes no Windows** ([P-0051](PROPOSALS.md)): a primeira com o backend que o computador escolhe (o Vulkan, no computador do dono), e a segunda, o teste `<programa>_direct3d12` do CTest, com o Vulkan escondido, no Direct3D 12 que a CI do Windows usa. O `CMakeLists.txt` da pasta declara a segunda rodada com a `nexum_add_direct3d12_run`, de `tests/support/Direct3D12Run.cmake`. O programa liga a `nexum_test_gpu_backend` e tem um caso que confere o backend do dispositivo com a `CheckExpectedGpuBackend`, de `tests/support/Public/Nexum/TestSupport/ExpectedGpuBackend.hpp`: na segunda rodada, ele falha dizendo em que backend o dispositivo abriu. Assim, o `verify` pega aqui o que antes só a CI do Windows pegava; o Metal do macOS continua só na CI. Os programas de hoje são o `nexum_render_allocation_tests`, o `nexum_authoring_allocation_tests` e o `muonline_frame_allocation_tests`.
- Decodificadores de pacote são conferidos contra os vetores dos documentos da central: os testes do próprio OpenMU e as capturas reais. O programa em C# que geraria vetores com a biblioteca do OpenMU ainda não existe ([TD-0035](TECH_DEBT.md)).
- **Enganos já vistos** (fatias 8 a 10):
  - um `return` dentro de um `SUBCASE` faz o doctest nunca rodar os que vêm depois dele: cada um vira um caso próprio;
  - um teste que espera por algo numa janela conta ticks ou quadros, e não segundos: uma espera longa sem ler os eventos aparece na tela como um programa que não responde;
  - um teste do cliente online não conta tudo o que a sessão enviou, porque o ping sai pelo relógio: ele conta só o que quer provar;
  - um lugar na tela comparado com 0 tem folga em pixels, porque cada sistema arredonda as somas de um jeito, e uma cor é lida longe da borda de uma célula, onde cada placa escolhe um lado;
  - o GCC da CI recusa somar um `a == b ? 0 : 1` a um contador sem sinal, e nada avisa no Windows: use um `if`;
  - um número do `std::mt19937` tem 64 bits no Linux e 32 no Windows: numa conta em `double`, a conversão é escrita, com um `static_cast`, ou os três jobs do Linux param, sem nenhum aviso aqui ([P-0089](PROPOSALS.md));
  - um teste que compila um projeto de exemplo põe os programas numa subpasta: os da primeira pasta, no Linux e no macOS, o CMake não lista pelo nome, e o teste não compila nada.
- **Muitas sabotagens num build só:** cada uma fica atrás de um número lido de uma variável de ambiente. O passo a passo com o `one`, e os cuidados com o filtro dos casos, estão nas [notas da fatia 9](../specs/0009-andar/tasks.md#notas-para-a-próxima-sessão). No fim, as fontes voltam ao que eram.
- Um teste nunca é apagado ou enfraquecido para "fazer passar".

## Documentação

- Curta. Aponta para outro documento em vez de repetir o que está nele.
- **Um número medido** (uma contagem, um tamanho ou um tempo), num documento ou num commit, é copiado da saída do comando que o mediu, nunca escrito de memória ([P-0032](PROPOSALS.md)).
- **Uma página viva não copia uma contagem que muda com o código** e que uma pasta ou um comando já diz, como quantas sementes ou quantos testes existem: ela aponta para o lugar. E um tempo ou um tamanho prometido, numa spec ou num passo a passo, vem da última medição, com o link, ou diz que é uma estimativa ([P-0059](PROPOSALS.md)).
- Diagramas Mermaid quando ajudarem:

| Tipo | Para quê |
|---|---|
| `flowchart LR` | fluxos e processos |
| `flowchart TB` | camadas e hierarquias |
| `sequenceDiagram` | quem fala com quem, e em que ordem |
| `stateDiagram-v2` | estados e transições |

- No máximo cerca de 15 elementos por diagrama, uma ideia por diagrama.
- O diagrama complementa o texto: toda regra importante também fica escrita.

## Scripts

- Ferramentas internas em Python 3, só com a biblioteca padrão, em `scripts/`.
- Hooks do Git em `sh` (rodam no Windows, pelo Git, e no Linux e no macOS).
- Hooks do Claude Code em PowerShell 5.1, salvos em UTF-8 com BOM.

## Conteúdo de terceiros

- **Sala limpa:** nada do código do MuMain, nem copiado nem adaptado. Nomes de variáveis, comentários e estruturas dele também não ([WORKFLOW](WORKFLOW.md#sala-limpa)).
- **OpenMU (MIT):** código, XML de pacotes e documentos podem ser reaproveitados, com o aviso da licença junto do arquivo.
- **Linha vermelha:** nomes do MU (mapas, classes, itens, códigos de pacote, o namespace `mu`) nunca em `Engine/` nem em `Kit/`, e os números do jogo também não, nem nos testes. A checagem `terms` recusa os de 1.000 para cima que também estão no código do jogo; os menores ficam com o plano e com o revisor ([P-0056](PROPOSALS.md)). Os nomes dos formatos originais (`.bmd`, `.ozj`...) só nas ferramentas (`Tools/` e `Games/<Jogo>/Tools/`).
- **Nada do MuMain no repositório público:** nenhum modelo, textura, som, tabela ou imagem com a arte do jogo. O conteúdo de teste é próprio: hoje ele fica junto dos testes e, a partir do M3, também na pasta `Content/`.
- Bibliotecas externas ficam registradas, com a licença, em [THIRD_PARTY.md](THIRD_PARTY.md).