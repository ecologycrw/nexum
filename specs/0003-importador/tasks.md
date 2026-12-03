# Tarefas da fatia 3

Este arquivo é a memória entre sessões: quem chegar depois lê aqui o que foi feito e continua daqui. Por isso ele é curto. O detalhe de cada tarefa vai para a mensagem do commit, e as provas, para o report.

Legenda: `[ ]` pendente · `[~]` em andamento · `[x]` concluída · `[!]` bloqueada

Cada tarefa tem a primeira linha no formato abaixo, que o hook do início da sessão lê, e no máximo 2 linhas depois dela: o resultado em uma frase e o commit.

- [x] T01: A pasta das ferramentas de cada jogo nas checagens (TD-0041, trava `scripts/checks/`): a função única do `repository.py`, que compara as partes do caminho, a exceção da `terms` só em `Games/<Jogo>/Tools/`, com o comentário do `forbidden_terms.txt`, e a `cpp-rules` aceitando `throw` e os relógios do sistema ali (CA-01). Verificação: testes `[0003-CA-01]` das checagens, com a sabotagem, e todas as checagens no repositório.
  - O `is_game_tool` compara as partes do caminho; a `terms` aceita `; allowed: Games/<Game>/Tools` só nos 7 nomes de formatos, e a `cpp-rules` libera relógios e `throw` nas duas pastas de ferramentas; 12 casos novos, com 2 sabotagens. Commit: este.
- [x] T02: A `architecture` e a `structure` com as ferramentas de cada jogo (TD-0041, trava `scripts/checks/`): ferramentas e jogos descobertos pelas pastas e pelos `CMakeLists.txt`, `Tools/` sem depender de um jogo, os donos da `libjpeg-turbo`, da `cgltf` e da GLM, o formato das ferramentas dos jogos e o bloco `if(NEXUM_AUTHORING)`; a docstring cita o ADR 0041, os exemplos de `Tools/MuImport` mudam, e sai o TD-0041 (CA-01). Verificação: testes `[0003-CA-01]`, com a sabotagem, e todas as checagens no repositório.
  - A `architecture` acha jogos, ferramentas, cabeçalhos e alvos pelas pastas e pelo CMake, sem lista à mão, e a `structure` exige cada ferramenta só dentro do `if(NEXUM_AUTHORING)`; saiu o TD-0041; 20 casos novos, com 8 sabotagens. Commit: este.
- [x] T03: A `docs` procura as etiquetas nos testes `.py` (docstring, pelo `ast`) e `.cmake` (comentário só dela) de `tests/`, `Tests/` e `scripts/checks/tests/` (P-0024, trava `scripts/checks/`) (CA-04). Verificação: testes `[0003-CA-04]` em `test_docs_check.py`, com a sabotagem.
  - A `docs` lê a etiqueta que abre a docstring de um teste em Python e a que está sozinha num comentário de CMake, fora dos textos e dos colchetes; 7 casos novos, 11 sabotagens, e o exemplo antigo de `Tools/MuImport` saiu. Commit: este.
- [x] T04: As falhas como texto num arquivo comum de `tests/support`, usado pelo `DoctestMain.cpp` e pelo `FuzzSeedMain.cpp`, e o teste da semente que falha de propósito, com limite de 30 s (P-0021) (CA-02). Verificação: o teste `[0003-CA-02]` no `verify` e a CI nos 3 sistemas.
  - Os dois `main` usam o `FailuresAsText.hpp`, o das sementes diz o nome de cada uma, e o `nexum_failing_seed_ends_its_test_at_once` termina em 0,1 s; sabotado, a janela abriu e ele falhou aos 30 s. Commit: este.
- [x] T05: Os testes de recusa das fatias 0 e 1 (P-0023): a lista de cada um, com `Result` ou `std::optional`, e o motivo exato nos que devolvem `Result`, com a sabotagem onde houver risco real (CA-03). Verificação: `verify`; a lista vai no corpo do commit e no report.
  - 28 testes em C++, os testes gerados dos 613 pacotes e 7 recusas do `test_packetgen.py` passaram a conferir o motivo exato; um teste do transporte passava pelo motivo errado (a porta 0) e foi corrigido; 4 sabotagens; a função do caminho em UTF-8 foi para o `tests/support`. Commit: `b407c25`.
  - Depois, com o "sim" do dono, os testes de recusa das travas em Python (os ganchos do Git e o GCC do `dev.py`); com os ganchos quebrados, os testes antigos passavam e os novos falharam. Commit: este.
- [x] T06: O ADR 0044 (os três formatos do cache, o KTX2 sem a KTX-Software e as texturas sem compressão nem mipmaps até o M3, com o item provisório) e o ADR 0045 (a recusa da `0x0E`), com o índice dos ADRs (CA-17). Verificação: a checagem `docs` no `verify`.
  - O ADR 0044 traz também as bibliotecas da decisão 2; entrou o TD-0042 (as texturas sem compressão), e a linha das bibliotecas planejadas do THIRD_PARTY deixou de citar a KTX-Software e a `stb_image`. Commit: este.
- [x] T07: As bibliotecas (trava `vcpkg.json`): `libjpeg-turbo`, `glm` e `cgltf`, com as licenças lidas nos pacotes instalados e o THIRD_PARTY (com a `zlib` e a `libspng`); no CMake, a `libjpeg-turbo` e a `cgltf` só dentro de `if(NEXUM_AUTHORING)`, e a GLM só pelos cabeçalhos (CA-01, CA-17). Verificação: `verify`, com o build de jogador.
  - As versões e as licenças batem com a spec; a parte TurboJPEG liga a `libspng` e a `zlib`, e no Windows o vcpkg baixa o NASM 3.01 só para compilar. Nenhum alvo usa as três ainda. Commit: este.
- [x] T08: `Nexum/Core/Math.hpp` (os nomes da engine para a GLM) e o `Sha256` escrito à mão, com os valores de teste publicados (CA-08). Verificação: `verify`.
  - O `Math.hpp` dá os tipos em `float` e `double` e as operações da pose (Euler `Rz × Ry × Rx`, `T × R`, o ângulo preciso para a normal), com as quatro opções da GLM no CMake do Core; o SHA-256 bate com os valores da FIPS 180-2 e do NIST; 15 casos, 6 sabotagens. Commit: este.
- [x] T09: O `ByteReader` e o `ByteWriter` do Core, em little-endian, com os limites conferidos antes de cada acesso (CA-08). Verificação: `verify`, com a sabotagem nos limites.
  - O leitor confere os bytes que restam antes de cada acesso, dá o lugar do corte e não anda quando recusa, lê partes (blocos) com o lugar no arquivo inteiro e confere contagens sem multiplicar; o escritor cresce o próprio espaço; 12 casos, 2 sabotagens. Commit: este.
- [ ] T10: O `EncodePng` (`Engine/Platform`), que grava um PNG na memória com os limites do `SavePng` (CA-13). Verificação: testes `[0003-CA-13]` no `verify`.
- [ ] T11: O módulo `Engine/Assets` e o modelo `.nxmodel` versão 1: a escrita, a leitura com cada recusa do plano e o motivo exato, os bytes fixos e o alvo de fuzzing `nexum_assets_model` (CA-08, CA-14). Verificação: `verify`, com as sementes e a sabotagem.
- [ ] T12: A textura `.ktx2`: a escrita, a leitura só do subconjunto do plano, os 332 bytes da textura de 2 × 2 e o alvo `nexum_assets_texture` (CA-10, CA-14). Verificação: `verify`, com as sementes e a sabotagem.
- [ ] T13: O índice `cache.nxindex` versão 1: a escrita, a leitura com as regras dos caminhos e da ordem, e o alvo `nexum_assets_cache_index` (CA-11, CA-14). Verificação: `verify`, com as sementes e a sabotagem.
- [ ] T14: O esqueleto do `MuImport` (os alvos dentro de `if(NEXUM_AUTHORING)` e o `muimport_tests`), a cifra de mapa e a abertura do `.bmd` (`Formats/Crypto`): as versões `0x0A` e `0x0C`, a recusa da `0x0E`, "não é modelo" sem `BMD` e os vetores da central (CA-05). Verificação: testes `[0003-CA-05]` no `verify`, com a sabotagem.
- [ ] T15: A leitura do corpo do modelo (`Formats/Model`): a estrutura, os limites antes de reservar memória, as conferências, o infinito e o NaN, e os casos incomuns com e sem aviso (CA-05, CA-06). Verificação: testes `[0003-CA-05]` e `[0003-CA-06]` no `verify`, com a sabotagem.
- [ ] T16: As marcas dos materiais (`Mu/Assets/MaterialTags.hpp`) e a leitura das letras do nome, a exceção `mu_rgb_lights.jpg`, o prefixo `hid` e os nomes fora do ASCII com `%XX` (CA-07). Verificação: testes `[0003-CA-07]` com os exemplos do plano.
- [ ] T17: A conversão do modelo (`Convert`): os dois ossos de cada vértice, um vértice por combinação, os clipes com quaternions (`Rz × Ry × Rx`) e ângulos de Euler, a trava da raiz e as ações sem chaves, com as contas em `double` (CA-07). Verificação: testes `[0003-CA-07]` no `verify`.
- [ ] T18: A pose de uma chave (`Output/KeyPose`): a pose dos três ossos e a normal num osso diferente, com os exemplos do plano, os 5 erros de pose e os 3 de normal, e o aviso da normal aproximada (0,1°) (CA-07, CA-13). Verificação: testes `[0003-CA-07]` no `verify`.
- [ ] T19: O alvo de fuzzing `muimport_model`, que lê, converte, grava e lê de novo, com as sementes próprias (CA-14). Verificação: as sementes no `verify`.
- [ ] T20: O marcador `MUX`, a leitura do `.OZT`, o recorte por transparência e o aumento até potência de 2, com os exemplos da central (CA-09). Verificação: testes `[0003-CA-09]` no `verify`, com a sabotagem nos limites.
- [ ] T21: A leitura do `.OZJ` com a `libjpeg-turbo` em `Private/Formats/Texture`: o cabeçalho primeiro, a parada no primeiro aviso, o cálculo mais preciso, os limites e a recusa de CMYK e YCCK (CA-09). Verificação: testes `[0003-CA-09]` no `verify`, com a sabotagem.
- [ ] T22: A conversão das texturas para o KTX2 e os alvos `muimport_ozj` e `muimport_ozt`, com as sementes próprias (CA-09, CA-10, CA-14). Verificação: `verify`, com as sementes.
- [ ] T23: As opções e o comando `check` (`App`): a lista ordenada, sem seguir links de pasta, só as três extensões abertas, o limite de 128 MiB, um arquivo por vez, os nomes do cache, as colisões e o tamanho que o cache teria, sem gravar nada (CA-11). Verificação: testes `[0003-CA-11]` numa instalação sintética.
- [ ] T24: O comando `import`: o cache e o índice por último, o reaproveitamento, a limpeza só dentro do cache, a recusa do cache dentro ou acima da instalação e a impressão da instalação no começo e no fim (CA-11). Verificação: testes `[0003-CA-11]`, com a sabotagem na proteção dos caminhos.
- [ ] T25: O relatório (`Report`): o resumo no terminal, o `import-report.txt`, as contagens do CA-15, os arquivos não abertos por extensão, os reaproveitados e os códigos de saída 0, 1 e 2 (CA-12). Verificação: testes `[0003-CA-12]` no `verify`.
- [ ] T26: O comando `export` (`Output/GltfExport`): o `.glb` com os eixos, a pose de referência, as normais, as animações, os materiais, as texturas em PNG pelas pastas de `--textures` e as malhas `hid` de fora; o `muimport_gltf_tests` com a `cgltf` (CA-13). Verificação: testes `[0003-CA-13]` no `verify`.
- [ ] T27: Os arquivos reais: o `check` primeiro (acima de 10 GiB ou de 15 minutos, eu paro), as duas importações, as contagens e a repetição do CA-15 (CA-15). Verificação: manual, com os números no corpo do commit, sem o caminho da pasta.
- [ ] T28: As ferramentas da Khronos (decisão 8): as licenças e os tamanhos antes de baixar, o `ktx validate` nas amostras e o glTF Validator no modelo sintético e nos três modelos; o Blender fica para o teste do dono (CA-10, CA-16). Verificação: manual, registrada no report.
- [ ] T29: A documentação: ARCHITECTURE, CONVENTIONS, as páginas `assets`, `mu-assets`, `muimport`, `core` e `platform`, o guia de desenvolvimento, o glossário, o TECH_DEBT e as propostas (P-0021, P-0023 e P-0024) (CA-17). Verificação: checagens `docs` e `structure` no `verify`.

## Etapas

Depois das tarefas, cada etapa do ciclo marca a sua linha quando termina, com a data e, na revisão, o commit. O hook do início da sessão lê esta lista para dizer a etapa e o próximo passo (`docs/WORKFLOW.md`).

- [ ] Revisão (`/revisar`)
- [ ] Fechamento (`/fechar`)
- [ ] Teste do dono
- [ ] Retrospectiva (`/retrospectiva`)

## Decisões do dono

Cada escolha que o dono fez durante a fatia, com as palavras dele e a tarefa: o que mudou e por quê. Nenhuma decisão do dono fica só no meio do texto de uma tarefa.

- **2026-12-03, antes da lista de tarefas:** "Sim, começar". O `/implementar` começou na mesma sessão do `/situacao`.
- **2026-12-03, antes da T01:** "Nesta sessão" e "Sim, ligue". A T01 foi feita nesta sessão, e o aviso automático da CI (Auto-fix) do PR #17 foi ligado nesta sessão.
- **2026-12-03, antes da T02:** "Nesta sessão". A T02 foi feita nesta sessão.
- **2026-12-03, entre a T02 e a T03:** "Em outra sessão (eu abro)". A T03 começa numa sessão nova, aberta pelo dono; lá, o aviso automático da CI (Auto-fix) do PR #17 precisa ser ligado de novo.
- **2026-12-03, antes da T03, na sessão nova:** "Sim, começar". A T03 foi feita nesta sessão, e o aviso automático da CI (Auto-fix) do PR #17 foi ligado de novo nela.
- **2026-12-03, entre a T03 e a T04:** "Nesta sessão". A T04 foi feita na mesma sessão da T03.
- **2026-12-03, entre a T04 e a T05:** "Em sessão nova". A T05 começa numa sessão nova, aberta pelo dono; lá, o aviso automático da CI (Auto-fix) do PR #17 precisa ser ligado de novo. Depois, "Sim, desligue": o aviso foi desligado na sessão da T03 e da T04, para só a sessão nova cuidar do PR.
- **2026-12-03, antes da T05, na sessão nova:** "Sim, comece", depois do `/situacao`, que perguntava se o aviso automático da CI seria ligado e a T05 começaria aqui. A T05 é feita nesta sessão, e o aviso automático da CI (Auto-fix) do PR #17 foi ligado nela.
- **2026-12-03, depois da T05:** "Corrigir agora (Recomendado)", sobre os testes em Python das travas que só conferiam que houve recusa (`scripts/checks/tests/test_dev.py` e `tests/hooks/test_git_hooks.py`). Eles foram corrigidos num segundo commit da T05, com a confirmação do dono em cada edição das travas.
- **2026-12-03, entre a T05 e a T06:** "Em outra sessão (eu abro)". A T06 começa numa sessão nova, aberta pelo dono; lá, o aviso automático da CI (Auto-fix) do PR #17 precisa ser ligado de novo. Depois, "Sim, desligue": o aviso foi desligado na sessão da T05, para só a sessão nova cuidar do PR.
- **2026-12-03, antes da T06, na sessão nova:** "Sim, comece", depois do `/situacao`, que perguntava se o aviso automático da CI seria ligado e a T06 começaria aqui. A T06 é feita nesta sessão, e o aviso automático da CI (Auto-fix) do PR #17 foi ligado nela.
- **2026-12-03, entre a T06 e a T07:** "Nesta sessão". A T07 é feita na mesma sessão da T06, e a mudança no `vcpkg.json` (trava) foi confirmada pelo dono na edição.
- **2026-12-03, entre a T07 e a T08:** "Em outra sessão (eu abro)". A T08 começa numa sessão nova, aberta pelo dono; lá, o aviso automático da CI (Auto-fix) do PR #17 precisa ser ligado de novo. Depois, "Deixe ligado": o aviso continua ligado também na sessão da T06 e da T07.
- **2026-12-03, antes da T08, na sessão nova:** "Sim, comece", depois do `/situacao`, que perguntava se o aviso automático da CI seria ligado e a T08 começaria aqui. A T08 é feita nesta sessão, e o aviso automático da CI (Auto-fix) do PR #17 foi ligado nela.
- **2026-12-03, entre a T08 e a T09:** "Em outra sessão (eu abro)". A T09 começa numa sessão nova, aberta pelo dono; lá, o aviso automático da CI (Auto-fix) do PR #17 precisa ser ligado de novo. Depois, "Deixe ligado": o aviso continua ligado também na sessão da T08.
- **2026-12-03, antes da T09, na sessão nova:** "Sim, comece", depois do `/situacao`, que perguntava se o aviso automático da CI seria ligado e a T09 começaria aqui. A T09 é feita nesta sessão, e o aviso automático da CI (Auto-fix) do PR #17 foi ligado nela.
- **2026-12-03, depois da T07, sobre a queda da P-0028:** "Registrar na P-0028". O plano de investigação (a pilha de chamadas numa queda, os símbolos no build da CI e a reprodução no WARP) fica na proposta, e o destino é decidido na `/retrospectiva` da fatia 3. Nada dele entra na fatia 3 por enquanto.

## Bloqueios

*(nenhum)*

## Prova visual

Não se aplica: a janela do `MuClient` continua com o cartão de teste da fatia 0. Os modelos são conferidos no Blender (CA-16).

## Revisão

Achados do revisor e o que foi feito com cada um, uma linha por achado. Preenchido pelo `/revisar`.

## Notas para a próxima sessão

- **Os arquivos reais:** só o `muimport` e os testes dele os leem, e só `.bmd`, `.OZJ` e `.OZT`. Os arquivos de texto da pasta podem ser do MuMain e nunca são abertos. O caminho da pasta nunca entra num arquivo do projeto, num commit ou no report. O dono dá o caminho na T27.
- **As travas:** a T01, a T02 e a T03 mudam `scripts/checks/`, e a T07 muda o `vcpkg.json` (decisão 6 da spec). Cada mudança ainda pede a confirmação do dono na hora.
- **Os itens provisórios do plano** entram no TECH_DEBT na tarefa que os cria: as texturas sem compressão (T06, já é o TD-0042), a pose no `MuImport` (T18), o fuzzing de 60 s (T19), um núcleo só (T24) e a busca das texturas só nas pastas pedidas (T26).
- **Downloads:** as ferramentas da Khronos (T28) só depois de dizer ao dono os tamanhos e as licenças.
- **As etiquetas fora do C++** (desde a T03): em Python, no começo da docstring da função de teste (`"""[0003-CA-01] ..."""`); em CMake, sozinha num comentário de linha (`# [0003-CA-02]`), como diz o `docs/CONVENTIONS.md` ("Testes"). A T04 usa a de CMake no teste da semente que falha.
- **A sobra do TD-0041 foi corrigida na T03:** o exemplo `Tools/MuImport/Tests/ATest.cpp` do `test_docs_check.py` virou `Games/MuOnline/Tools/MuImport/Tests/ATest.cpp` e `Tools/VisualProof/Tests/ATest.cpp`. O report registra isso. O caminho `Tools/MuImport/A.cpp` do `test_repository.py` fica: ali ele é de propósito o caso de uma pasta que não é ferramenta de jogo.
- **Onde parou (2026-12-03):** T01 a T09 feitas e enviadas ao [PR #17](https://github.com/ecologycrw/nexum/pull/17), em rascunho. A próxima é a T10, o `EncodePng`. O aviso automático da CI (Auto-fix) do PR #17 está ligado na sessão da T06 e da T07, na da T08 e na da T09, então mais de uma sessão pode ser acordada pela mesma falha: antes de corrigir algo da CI, confira com `git pull` se outra já não enviou a correção.
- **O `ByteReader` e o `ByteWriter` (desde a T09):** cada leitura dá o nome do campo, e a recusa diz o lugar ("the data is cut in the bone count: 4 bytes from byte 0, but the data ends at byte 3"); quem precisa de mais contexto põe um prefixo na mensagem. Antes de reservar memória para uma contagem lida, use `CheckFits`; para um bloco de tamanho conhecido, `ReadPart`, que mantém o lugar no arquivo inteiro, e `CheckEnd` no fim de cada bloco e do arquivo. O leitor devolve os `float` como vieram: o infinito e o NaN são decisão do formato.
- **A sabotagem em C++ (desde a T09):** o script da pasta temporária da sessão carrega o `vcvars64.bat`, compila só o alvo de testes e roda os casos pelo arquivo (`--source-file="*Nome*"`), não pelo nome: na T09, o filtro `--test-case="*byte*"` pegava outros testes e escondeu uma sabotagem na primeira tentativa.
- **Um texto desatualizado no STATUS, para a T29:** a seção "Agora" ainda diz que a cópia da spec de referência está na versão `f200d26`; ela foi trocada pela versão de 2026-12-03 (P-0027, commit `9cd1b2d`). O dono foi avisado no `/situacao` da T09 e a correção ficou para a documentação da fatia. A CI do commit da T07 (`f3ed20f`) foi cancelada pelo envio seguinte. Das execuções seguintes, que já tinham o código dela, a do `8e2b07f` e a do `204ca6e` passaram nos 10 checks, e as outras duas caíram por motivos fora da T07 (o PNG do fuzzing e a P-0028): a primeira compilação das três bibliotecas no Linux e no macOS deu certo.
- **A GLM (desde a T08):** só o `Math.hpp` e o `Engine/Core/Private/` escrevem `glm::`; o resto usa `core::Vec3`, `core::DQuat` e as funções do cabeçalho, e os operadores (`+`, `*`) vêm da GLM. As quatro opções ficam no `Engine/Core/CMakeLists.txt`: a troca entre `double` e `float` é sempre escrita (`Vec3{valorDouble}`), o quaternion se escreve x, y, z, w, e um vetor sem valores começa em zero.
- **A pasta de build e o ambiente do Visual Studio:** não rode `cmake --build` num terminal sem o ambiente do Visual Studio. O CMake se reconfigura sem ele e estraga a pasta de build: falta o `rules.ninja` e, depois, o SDL3 não é achado. O conserto é apagar `build/windows-dev/CMakeCache.txt` e `build/windows-dev/CMakeFiles` num comando separado, porque a `guard-bash` bloqueia o comando que também cita o `dev.py`, e depois rodar `py scripts/dev.py configure`. O script das sabotagens carrega o `vcvars64.bat`, como faz o `dev.py`.
- **As bibliotecas no CMake (desde a T07):** o `CMakeLists.txt` principal acha a GLM sempre, e a `libjpeg-turbo` e a `cgltf` só dentro de `if(NEXUM_AUTHORING)`. Os alvos são `glm::glm-header-only` (Core, T08), `libjpeg-turbo::turbojpeg-static` (só ele existe no triplet estático do Windows; T21) e a pasta `CGLTF_INCLUDE_DIRS` (testes do glTF, T26). A parte TurboJPEG liga a `libspng` e a `zlib`; a parte libjpeg (`libjpeg-turbo::jpeg-static`) não.
- **A CI do macOS na fila do GitHub:** desde a T01, os jobs do macOS às vezes são cancelados depois de 15 minutos sem máquina ("The job was not acquired by Runner of type hosted", falta de capacidade do GitHub), sem rodar nenhum passo. Na T01 e na T03 caíram os dois; na T02, só o `release (macos)`. Linux e Windows passaram em todas. Confira os do macOS no PR antes do `/fechar`.
- **A sabotagem da T04 abre uma janela no Windows** por até 30 s, que fecha sozinha. Avise o dono antes de repetir algo assim.
- **O que a T05 deixou para o report (CA-03):** a lista completa dos testes de recusa das fatias 0 e 1, com o que mudou em cada um, as 4 sabotagens e o teste do transporte que passava pelo motivo errado estão no corpo do commit da T05. Dois desvios do plano: a função do caminho em UTF-8 saiu de 3 testes da fatia 2 para o `tests/support` (regra de três), e o modelo dos testes gerados do `packetgen.py` também mudou. Os testes em Python das travas (`scripts/checks/tests/test_dev.py` e `tests/hooks/test_git_hooks.py`) foram corrigidos no segundo commit da T05, com o "sim" do dono: o report lista as duas travas alteradas e a sabotagem dos ganchos, que está no corpo desse commit.
- **Uma correção da CI fora das tarefas (2026-12-03, sessão da T06 e da T07):** o fuzzing de 60 s do leitor de PNG da fatia 0 (`nexum_platform_load_png`) achou, no Linux, um arquivo de 84 bytes cujo segundo bloco IDAT declara 1 GiB, e o SDL pediu 2 GiB. O `Engine/Platform` passou a percorrer os blocos antes do SDL e a recusar um bloco maior que o resto do arquivo ou um arquivo sem o IEND inteiro. O teste, a semente e a sabotagem estão no corpo do commit; o report lista a correção.
- **Uma queda intermitente na CI (P-0028):** no commit dessa correção, o teste do replay sem memória (`muonline_frame_allocation_tests`) caiu uma vez no `release (windows)`, sem relação com a fatia 3, e não se reproduziu no computador do dono. Se voltar, anote o commit e o job na P-0028.
- **As travas pelo terminal:** a `guard-bash` bloqueia qualquer mudança numa trava pelo terminal. Use a ferramenta de edição, que pede a confirmação do dono.
- **A sabotagem das checagens** roda na memória, com um script na pasta temporária da sessão que troca a função no módulo e roda os testes; nenhum arquivo da trava é mexido. O resultado vai no corpo do commit.
