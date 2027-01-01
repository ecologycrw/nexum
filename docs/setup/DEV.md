# Ambiente de desenvolvimento

## Requisitos

No Windows:

- Windows 10/11 64 bits.
- Visual Studio 2022 ou 2026, com a carga de trabalho **Desenvolvimento para desktop com C++** e o componente **Ferramentas do C++ Clang** (traz o `clang-format` e o `clang-tidy`).
- CMake 3.28 ou mais novo e Ninja. O mínimo do projeto é o 3.28, mas o build com os detectores de erro de memória no Linux exige o 3.29 (veja abaixo). Num computador novo, instale logo o 3.29 ou mais novo.
- vcpkg, com a variável de ambiente `VCPKG_ROOT` apontando para a pasta dele.
- Python 3.12 ou mais novo.
- Git e GitHub CLI (`gh`).

No Windows, as bibliotecas do vcpkg entram dentro dos próprios programas (o triplet `x64-windows-static-md`), e não existe nenhuma DLL para copiar. Por isso, os presets desligam o passo do vcpkg que copia as DLLs para perto de cada programa (`VCPKG_APPLOCAL_DEPS=OFF`): ele não fazia nada e, na CI, às vezes parava o build com um arquivo em uso. Se um dia uma biblioteca vier como DLL, o programa nem abre e os testes falham; aí é preciso copiar essa DLL pelo CMake ou religar a opção.

No Linux (usado na CI): Clang, GCC, CMake, Ninja, vcpkg e Python 3. O SDL precisa também das bibliotecas de janela (X11 e Wayland) e de um driver Vulkan. Sem placa de vídeo, o driver por software (lavapipe) serve. Sem tela, os testes rodam dentro do Xvfb, como na CI:

```bash
sudo apt-get install ninja-build clang g++ libvulkan1 mesa-vulkan-drivers \
  libx11-dev libxext-dev libwayland-dev libxkbcommon-dev libegl1-mesa-dev xvfb
xvfb-run --auto-servernum --server-args="-screen 0 1280x1024x24 -noreset" python3 scripts/dev.py verify
```

O `-noreset` impede a tela do Xvfb de recomeçar cada vez que o último programa ligado a ela sai ([P-0086](../PROPOSALS.md)).

O build com os detectores de erro de memória no Linux exige o CMake 3.29 ou mais novo e o lavapipe (`libvulkan_lvp.so`, do pacote `mesa-vulkan-drivers`). Sem o lavapipe, a configuração para com um erro, para a checagem de vazamentos nunca passar em silêncio. No Linux, os testes abrem janelas só no X11 ([TD-0010](../TECH_DEBT.md)), e o teste `muclient_draws_300_frames_and_closes` confere isso no log (CA-10 da fatia 0). Numa sessão Wayland, o SDL pode escolher o Wayland mesmo dentro do Xvfb: rode os testes sem a variável `WAYLAND_DISPLAY` (`env -u WAYLAND_DISPLAY xvfb-run ...`).

No macOS (usado na CI): as ferramentas de linha de comando do Xcode (Clang), CMake, Ninja, vcpkg e Python 3.

## Primeira vez num clone

Ative os hooks do Git, uma vez por clone:

```bash
git config core.hooksPath .githooks
```

A identidade dos commits da IA e a assinatura estão no [guia do GitHub](GITHUB.md).

A primeira compilação baixa e compila as bibliotecas externas e leva alguns minutos. As seguintes usam o cache do vcpkg. No Windows, o vcpkg baixa sozinho o NASM, só para compilar a `libjpeg-turbo`. No build de desenvolvimento do Windows, ele traz também as ferramentas de shader da opção `shader-tools` (o DXC pronto, com cerca de 31 MB, e o código do `SDL_shadercross`, do `SPIRV-Cross` e do `SPIRV-Headers`), que só o dev usa ([ADR 0048](../adr/0048-shaders-compilados-no-windows.md)).

## Comandos do dia a dia

Tudo passa por um comando só. No Linux e no macOS, use `python3` no lugar de `py`.

| O quê | Comando |
|---|---|
| **Verificar tudo** | `py scripts/dev.py verify` |
| Verificação rápida (a mesma do commit) | `py scripts/dev.py quick` |
| Compilar | `py scripts/dev.py build` |
| Rodar os testes | `py scripts/dev.py test` |
| Rodar os testes com os detectores de erro de memória | `py scripts/dev.py sanitize` |
| Compilar e testar o build de jogador | `py scripts/dev.py release` |
| Compilar um alvo e rodar só os testes dele | `py scripts/dev.py one muonline_tests` ([abaixo](#um-alvo-ou-um-teste-só)) |
| Conferir a formatação | `py scripts/dev.py format` |
| Corrigir a formatação | `py scripts/dev.py format --fix` |
| Análise estática | `py scripts/dev.py tidy` |
| Checagens do repositório | `py scripts/dev.py checks` |
| Testes das checagens e dos hooks | `py scripts/dev.py pytests` |

No Linux, `--compiler gcc` troca o Clang pelo GCC: `python3 scripts/dev.py --compiler gcc test`.

Fora da CI, os comandos mostram só um resumo de cada passo: os testes que passaram, o nome de cada teste pulado, que nunca conta como aprovado, os passos de compilação e as linhas com aviso. A saída completa fica em `build/dev-last.log`, e um comando que falha aparece inteiro na tela. Para ver tudo, como a CI sempre mostra, use `--full`: `py scripts/dev.py --full verify`.

**O que deixa o `verify` mais rápido** ([P-0060](../PROPOSALS.md)), só fora da CI, que continua rodando tudo, um programa de teste por vez:

- **Os testes em paralelo:** 4 programas de teste rodam ao mesmo tempo (`TEST_JOBS`, no `scripts/dev.py`). Se um teste falhar só às vezes, rode o programa dele sozinho para comparar (`py scripts/dev.py one <alvo> --repeat 20`), e procure a causa: um arquivo, uma porta ou um tempo que ele divide com outro.
- **A ordem sorteada** ([P-0061](../PROPOSALS.md)): cada rodada começa os testes numa ordem diferente, para dois programas que se atrapalham aparecerem mais cedo. O comando mostra o número do sorteio ("test order: seed N") e como repetir: `py scripts/dev.py --seed N test` (ou `sanitize`, ou `release`) começa os testes na mesma ordem. O momento exato em que cada um termina ainda varia. Um CTest antigo, sem essa opção, roda na ordem de sempre.
- **O commit logo depois do `verify`:** o `verify` que passa inteiro anota em `build/verified-content.txt` o conteúdo exato que aprovou. O `quick` do commit compara: se nada mudou, roda só as checagens do repositório. Qualquer diferença, mesmo num documento, roda tudo. Por isso, atualize os documentos e o `tasks.md` antes do `verify`, e não depois.

O `scripts/dev.py` encontra o Visual Studio sozinho, então os comandos funcionam em qualquer terminal, com o mesmo resultado ([P-0076](../PROPOSALS.md)):

- **As mensagens do compilador em inglês:** é numa linha delas que o ninja descobre quais cabeçalhos cada arquivo inclui. Com acentos, os bytes dessa linha mudam com a página de código do console, e um objeto compilado em outro console ficava velho para sempre. Por isso, o `dev.py` pede o inglês (`VSLANG=1033`), seja qual for a língua do Visual Studio. Uma pasta de build configurada antes disso é configurada do zero uma vez, sozinha, sem recompilar tudo.
- **A conferência:** depois de cada compilação, o `dev.py` pergunta ao ninja se um objeto que inclui cabeçalhos ficou sem eles. Se ficou, ele falha e diz qual ([Quando o `verify` cai sem erro no código](#quando-o-verify-cai-sem-erro-no-código)).

**Um comando por vez na pasta de build** ([P-0075](../PROPOSALS.md)): dois builds ao mesmo tempo estragariam um ao outro. Por isso, um comando que compila põe uma marca em `build/in-use.txt` do começo ao fim, e um segundo para antes de tocar em nada e diz qual está lá, com o número do processo e a hora. Espere o primeiro terminar e rode de novo. O sistema tira a marca quando o processo termina, mesmo que ele caia, então ninguém precisa apagar o arquivo. O `format`, o `checks` e o `pytests` não compilam e rodam a qualquer momento.

### Um alvo ou um teste só

O `one` compila só o que pediram e roda só os testes disso, no mesmo ambiente dos outros comandos ([P-0072](../PROPOSALS.md)):

```powershell
py scripts/dev.py one muonline_tests
py scripts/dev.py one muonline_tests --case "[0008-CA-17]"
py scripts/dev.py one nexum_core_tests --sanitize
py scripts/dev.py one nexum_net_tests --repeat 31
py scripts/dev.py one visual_proof_0010_map_tool
py scripts/dev.py one --label visual-proof
```

| O que vai depois do `one` | O que faz |
|---|---|
| um alvo do build | compila o alvo e roda todo teste que usa o programa dele: o próprio, a segunda rodada com o Direct3D 12 e os que o abrem por um roteiro. O `MuClient` tem dezenas deles e leva cerca de 1 minuto. Um alvo sem teste só é compilado, e o comando diz que nada foi testado |
| o nome de um teste do CTest | compila os programas que ele usa e roda só ele, com os testes que preparam algo para ele, como o cache de teste |
| `--label NOME`, no lugar do alvo | roda os testes com a etiqueta: `visual-proof`, [`openmu`](#o-servidor-de-teste-do-openmu), [`real-cache`](#o-teste-do-cache-real) e [`real-data`](#o-teste-dos-arquivos-reais) |
| `--case TEXTO` | roda só os casos do doctest com esse texto no nome, sem diferenciar maiúsculas. Nenhum caso com o texto é uma falha |
| `--sanitize` | usa o build com os detectores de erro de memória |
| `--repeat N` | roda N vezes, para na primeira falha e diz em que volta foi |

Quando todos os testes pedidos são pulados, como os do servidor sem o endereço dele, o comando falha e diz isso. Uma pasta de build que já existe não é configurada de novo, o que deixa o comando mais rápido. Se uma opção do `CMakePresets.json` mudar, rode antes o `py scripts/dev.py configure`.

**Nunca chame direto** o `cmake --build`, o `ctest` ou um programa de teste da pasta `build/`. Fora do ambiente que o `scripts/dev.py` prepara, eles já apagaram a configuração de uma pasta de build e já abriram janelas de erro do Windows. Para a IA, o hook do terminal (`.claude/hooks/guard-bash.ps1`) recusa os três e diz o comando certo. O `MuClient`, o `muimport` e o `visualproof` não são testes e rodam direto. O [profiler](#profiler) e o [fuzzing no Linux](#fuzzing) não têm comando no `scripts/dev.py`, e os comandos deles, nas seções abaixo, passam. Um teste chamado na pasta do profiler é recusado com o comando dela. O hook olha o começo de cada comando da linha, também dentro do texto que outro terminal roda, como o de um `bash -c`, de um `powershell -Command` ou de um `docker exec`, e deixa passar quem só cita um nome, como uma mensagem de commit ou uma busca. **O limite:** ele não vê o que um roteiro gravado num arquivo chama, nem um comando guardado numa variável.

### Profiler

O profiler (Tracy) vem desligado e só existe no build de desenvolvimento: o build de jogador recusa a opção. Para ligar, configure uma pasta de build própria com `NEXUM_PROFILER=ON`. O vcpkg instala o Tracy na primeira vez. No Windows, num PowerShell, com as duas primeiras linhas preparando o Visual Studio em 64 bits:

```powershell
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
$env:VSLANG = "1033"
cmake --fresh --preset windows-dev -B build/windows-profiler -DNEXUM_PROFILER=ON "-DCMAKE_CXX_COMPILER_LAUNCHER=cmake;-E;env;VSLANG=1033"
cmake --build build/windows-profiler
```

O `VSLANG` e o fim da linha do `--fresh` fazem o que o `dev.py` faz nas pastas dele: o compilador escreve em inglês, e nenhum objeto fica velho, seja qual for o console ([P-0076](../PROPOSALS.md)). Eles ficam gravados na pasta: para compilar de novo, em outro terminal, bastam as duas primeiras linhas e a última.

No Linux e no macOS, bastam `cmake --preset linux-dev -B build/profiler -DNEXUM_PROFILER=ON` e `cmake --build build/profiler`, com o preset `linux-dev`, `linux-gcc-dev` ou `macos-dev`. Ligado, cada programa abre uma porta de rede para o visualizador do Tracy, e o Windows pede a liberação do firewall. O código marca o trabalho com as macros de `Nexum/Debug/Profiler.hpp`, nunca com o Tracy direto. Ainda não há comando no `scripts/dev.py` ([TD-0012](../TECH_DEBT.md)).

### O MuClient e a prova visual

O programa fica na pasta de build do preset, como `build/windows-dev/Games/MuOnline/App/MuClient.exe`:

| O quê | Opção |
|---|---|
| Ver a versão e o tipo de build | `--version` |
| Desenhar N quadros e fechar sozinho | `--frames N` |
| Escolher o backend da placa de vídeo (no Windows, o padrão é o Vulkan) | `--gpu-driver vulkan`, `direct3d12` ou `metal` |
| Gravar a cena de prova sem janela (só no build de desenvolvimento) | `--capture ARQUIVO.png` |
| Entrar num OpenMU: o Connect Server e a conta. A senha é pedida no terminal, sem aparecer, e nunca vem pela linha de comando | `--connect HOST:PORTA --account NOME` |
| Escolher o servidor e o personagem (sem as opções, o primeiro da lista) | `--server ID`, `--character NOME` |
| Encerrar com sucesso depois de N segundos no mundo | `--world-seconds N` |
| Gravar a sessão no mundo num arquivo `.mucap`, com a versão do servidor no cabeçalho (só no build de desenvolvimento; vem com `--connect`) | `--record ARQUIVO.mucap [--server-version TEXTO]` |
| Reproduzir uma gravação sem servidor (só no build de desenvolvimento; sem as opções do caminho até o mundo, `--record` e `--capture`) | `--replay ARQUIVO.mucap` |
| Abrir o visualizador, com um modelo do cache ou sem nenhum (só no build de desenvolvimento; sem `--connect`, `--replay` e `--record`) | `--authoring --cache PASTA [--model NOME] [--textures NOME]... [--user-folder PASTA]` |
| Abrir a ferramenta do mapa, com os mapas do cache em 3D e vistos de cima (só no build de desenvolvimento; sem as opções do visualizador) | `--authoring --map --cache PASTA [--user-folder PASTA]` |
| O mesmo, sem uma sessão, com a câmera do chão começando sobre uma célula, com os números de 0 a 255 | as opções acima, com `--at X,Y` |
| O mesmo, com uma sessão ao vivo, que também pode ser gravada, ou com uma gravação | as opções acima, com `--connect` e as opções dele, ou com `--replay ARQUIVO.mucap` |
| O mesmo, ao vivo, com o personagem andando sozinho em voltas por 1 a 32 células (só no build de desenvolvimento; sem `--replay` e `--capture`) | as opções acima, com `--connect`, e `--walk X,Y` uma vez para cada célula |
| Gravar sem janela a cena de prova do visualizador, com as ferramentas por cima ou sem elas, a mesma cena com o boneco em peças, ou um modelo do cache (só no build de desenvolvimento) | `--capture ARQUIVO.png --authoring [--tools \| --parts]` ou `--capture ARQUIVO.png --authoring --cache PASTA --model NOME [--textures NOME]...` |
| Gravar sem janela a cena de prova da ferramenta do mapa, com um mapa e uma sessão próprios (só no build de desenvolvimento; sem `--cache` e sem sessão) | `--capture ARQUIVO.png --authoring --map` |
| Gravar sem janela só o chão em 3D: a cena de prova dele, com um mapa próprio, ou, com um cache, o primeiro mapa da lista, sobre uma célula ou o meio do mapa (só no build de desenvolvimento) | `--capture ARQUIVO.png --authoring --map --ground [--cache PASTA [--at X,Y]]` |

Os testes `visual_proof_0000_test_card` (o cartão de teste), `visual_proof_0004_model_viewer` (o boneco do visualizador), `visual_proof_0006_authoring_shell` (o boneco com as ferramentas da casca por cima, em 1280 × 768, com os painéis Personagens e Monstros), `visual_proof_0006_puppet_parts` (o boneco em peças sobre um esqueleto sem malhas, comparado com a imagem da fatia 4), `visual_proof_0010_ground` (só o chão em 3D de um mapa próprio, em 1280 × 768) e `visual_proof_0010_map_tool` (a ferramenta do mapa, em 1280 × 768, com a aba Chão na frente e o personagem e um monstro andando) fazem a captura e a comparam com a imagem aprovada da cena, em `tests/visual/approved/`: `py scripts/dev.py one --label visual-proof`, ou `one` com o nome de um deles. As capturas ficam em `build/windows-dev/tests/visual/`, com o nome da imagem aprovada; a da cena das peças, que usa a imagem da fatia 4, se chama `0006-puppet-parts.png`. A comparação sozinha é `visualproof CAPTURA.png APROVADA.png --tolerance NÍVEIS [--pixels-beyond QUANTOS]`, que termina com 0 quando aprova, 1 quando recusa e 2 quando a linha de comando está errada. A folga de cada cena (o `--pixels-beyond`) está no `tests/visual/CMakeLists.txt`. Só o dono põe imagens em `tests/visual/approved/` ([VISUAL](../VISUAL.md#prova-visual)).

### O visualizador de modelos

O visualizador lê só o cache feito pelo `muimport` ([abaixo](#o-importador-muimport)). Com o build de desenvolvimento compilado e o cache em `cache\mu`:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/monster01
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/monster01 --textures monster
```

O `--model` é o caminho do modelo no cache, sem `models/` e sem a terminação, como no `export` do `muimport`; sem ele, o visualizador abre sem nenhum modelo, só com a cor de fundo. Sem `--textures`, as texturas de cada modelo são procuradas na pasta dele; com a opção, só nas pastas pedidas, na ordem pedida. Uma textura que o cache não tem aparece como um xadrez magenta, e o log diz os nomes procurados. Um cache ou um modelo que não existe termina com 1, antes de abrir a janela. Um modelo que existe, mas não abre (um arquivo estragado, por exemplo), deixa a janela aberta só com a cor de fundo, e o log diz qual modelo não abriu e por quê; só a captura desse modelo termina com 1. As teclas e o mouse estão na página [MU: Viewer](../modules/mu-viewer.md); o título da janela é fixo, e o que a tela mostra fica nos painéis.

A janela tem as ferramentas da casca por cima da cena: o menu "Ferramentas" no alto; à esquerda, as abas Modelos, Personagens e Monstros e, embaixo delas, as Animações; o Inspetor à direita e os Controles embaixo. Os painéis se arrastam, encaixam, empilham em abas ou soltam. Os painéis Personagens e Monstros abrem as figuras com os dados do `characters.json`, que o build copia para a pasta `data` ao lado do programa ([MU: Viewer](../modules/mu-viewer.md)); se o arquivo falta ou é recusado, os dois painéis mostram o motivo, e os modelos soltos continuam abrindo. O teclado e o mouse vão primeiro para os painéis: com o ponteiro sobre um deles, a câmera não se mexe, e com o cursor na busca, as letras vão para a busca, e não para os atalhos. A arrumação das janelas é lida ao abrir e gravada ao fechar, no `authoring-layout.ini` da pasta de usuário do programa (no Windows, `%APPDATA%\Nexum\MuClient`); para voltar à arrumação padrão, apague esse arquivo com o programa fechado. Uma arrumação gravada antes da fatia 6 não tem os painéis Personagens e Monstros, que aparecem soltos até você apagar o arquivo ou encaixá-los. O `--user-folder PASTA` usa outra pasta no lugar dessa, como fazem os testes do `MuClient`, que assim nunca mexem na sua arrumação. Essa pasta precisa existir, porque o programa não a cria: sem ela, as ferramentas abrem na arrumação padrão e, ao fechar, o log só avisa que a arrumação não foi gravada ("the arrangement of the tools was not kept").

Uma captura de um modelo do cache (`--capture ARQUIVO.png --authoring --cache ... --model ...`) é de um modelo do jogo: grave-a fora do repositório e nunca a ponha num commit (INV-17).

### A ferramenta do mapa

A ferramenta do mapa mostra os mapas do mesmo cache, em 3D e vistos de cima, sem servidor:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu
```

O primeiro mapa da lista, o `World1`, que é Lorencia, abre sozinho. No meio há duas abas:

- **Chão,** a que abre na frente: o chão em 3D, com as texturas, a luz e a água do jogo, pela câmera dele. Arrastar com o botão esquerdo anda pelo mapa, e a roda passa pelas 8 distâncias do original. A célula embaixo do ponteiro fica marcada no chão, também numa encosta, e um clique a escolhe, como na aba Mapa. A luz das encostas se troca na chave "Sombra nas encostas (2021)", no alto do painel Camadas. Ainda são só o chão: as casas, as árvores, a grama e os bonecos vêm depois. Num mapa que não abre em 3D, a aba diz por quê;
- **Mapa:** o mesmo mapa visto de cima, cada célula na cor do atributo dela. A roda aproxima, arrastar move, e um clique escolhe uma célula, que o Inspetor, à direita, descreve.

À esquerda ficam os Mapas, que abrem outro nas duas abas, e as Camadas, com as cores, as contagens e as chaves; embaixo do Inspetor, o Em volta, que mostra a sessão e, sem uma, só diz isso. O `Esc` fecha. O que cada painel mostra está na página [MU: MapTool](../modules/mu-maptool.md).

**Para começar em outro lugar do chão,** dê a célula com o `--at X,Y`. Aqui, a ponte leste de Lorencia:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --at 166,127
```

**Com uma sessão,** a ferramenta abre o mapa do personagem. Na aba Chão, a câmera fica sobre ele até você arrastar, e o botão "Seguir o personagem" a leva de volta. Na aba Mapa, ele fica no meio. Nas duas, ele e os objetos em volta aparecem como marcas. Com o [servidor de teste](#o-servidor-de-teste-do-openmu) no ar, entre com a `test0` (a senha é `test0`) e, se quiser, grave a sessão com o `--record`. Um clique com o **botão direito**, em qualquer das duas abas, manda o personagem andar até a célula, e aparecem o caminho e uma cruz no destino:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0 --record build\mapa.mucap
```

**Para andar sem ninguém clicando,** dê os pontos de uma volta com o `--walk X,Y`, uma vez para cada um. O personagem vai de um ao outro, na ordem pedida, e recomeça, até o programa fechar. Aqui, por 60 segundos, entre as duas pontas da caminhada de Lorencia que a central mediu:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0 --world-seconds 60 --walk 134,151 --walk 132,112
```

O log avisa de um ponto a que ele não chegou, e a volta segue para o próximo. Um clique com o botão direito é só um desvio: depois dele, a volta continua. No fim de toda sessão em que o personagem entrou no mundo, a linha "client: the walk of the hero:" diz quantas células ele andou, quantos pedidos saíram e como cada um terminou ([o que cada número quer dizer](../modules/mu-online.md#conceitos)).

Para ver a mesma sessão de novo, sem o servidor:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --replay build\mapa.mucap
```

Serve qualquer gravação, também a de referência do repositório (`Games\MuOnline\Tests\Recordings\openmu-two-players.mucap`). Num replay, o personagem repete as caminhadas gravadas, e o botão direito não faz nada: a aba diz por quê. Quando a sessão termina, cai ou é recusada, a janela continua aberta, e o Em volta diz o estado e o motivo. O programa fecha quando você quiser, com 1 se a sessão falhou. A gravação só vai para o arquivo quando a janela fecha ([TD-0039](../TECH_DEBT.md)). Com `--frames` ou `--world-seconds`, o programa termina sozinho junto com a sessão. A cada 5 segundos, o log diz os ticks por segundo, os perdidos e o tempo médio, o do pior 1% e o do maior quadro, na linha que começa com "time:", também sem uma sessão. Quando a janela fecha, a linha "time: the whole run:" dá os mesmos números para todos os quadros. Para um commit ou um report, copie essa linha, e não junte os relatórios à mão ([o que cada número quer dizer](../modules/time.md#o-resumo-no-fim)). A tela da fundação e o visualizador escrevem as mesmas linhas.

Um cache importado antes da fatia 10 não tem o chão em 3D: a aba Chão diz isso, e o mapa em 2D abre como sempre. Uma captura do chão de um mapa do jogo (`--ground --cache ...`) fica fora do repositório (INV-17).

Um cache importado antes da fatia 8 não tem nenhum mapa: a janela abre, e o painel Mapas diz isso e o que fazer, que é [importar a pasta do jogo de novo](#o-importador-muimport) para o mesmo cache. O mesmo vale para um cache sem o índice ou com um índice inválido. Só uma pasta que não existe termina com 1, antes da janela.

A arrumação das janelas fica no `map-layout.ini`, na mesma pasta do `authoring-layout.ini` do visualizador, e uma ferramenta não mexe na da outra. Para voltar à arrumação padrão, apague esse arquivo com o programa fechado.

### Os shaders

Os shaders do `Engine/Render` ficam em HLSL em `Engine/Render/Private/Shaders/`, e o resultado compilado para os três formatos (SPIR-V, DXIL e MSL) fica gravado ao lado, nos arquivos `.inc`, que o build só embute ([ADR 0048](../adr/0048-shaders-compilados-no-windows.md)). Depois de mudar um HLSL, rode, no build de desenvolvimento do Windows, o único com as ferramentas de shader:

```powershell
py scripts/dev.py configure
py scripts/dev.py one nexum_render_shaders
```

O `configure` traz as ferramentas de shader de volta, porque configurar o build de jogador (o `verify` faz isso) as tira da pasta `vcpkg_installed`, que os presets dividem; elas voltam do cache do vcpkg em segundos. Grave os `.inc` novos no mesmo commit do HLSL: o teste `nexum_render_shaders_match` compila os shaders de novo e falha quando um `.inc` gravado não bate (`py scripts/dev.py one nexum_render_shaders_match`, também depois do `configure`). No Linux e no macOS, as ferramentas não existem, e esse teste aparece como pulado. O programa precisa ser compilado e aberto de novo para usar um shader novo ([TD-0047](../TECH_DEBT.md)).

### O servidor de teste do OpenMU

O teste de integração usa um OpenMU de verdade, sem modificações, no Docker: a imagem `munique/openmu:0.10.1`, fixada pela impressão digital, no modo `-demo`. Nesse modo, os dados e as contas de teste são criados de novo a cada início. A senha de cada conta é o próprio nome, de `test0` a `test9`. Na primeira vez, o Docker baixa cerca de 425 MB. As portas só abrem em 127.0.0.1, e o contêiner usa os processadores 0 a 5 (`tests/integration/openmu/compose.yaml`). As contas são públicas: nunca exponha esse servidor. O servidor do laboratório da central usa as mesmas portas, então só um dos dois fica ligado por vez.

```powershell
docker compose -f tests/integration/openmu/compose.yaml up -d
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --connect 127.0.0.1:44406 --account test0
docker compose -f tests/integration/openmu/compose.yaml logs
docker compose -f tests/integration/openmu/compose.yaml down
```

O servidor fica pronto em poucos segundos, quando o log mostra "Client Listener started, Port 44406". Os testes com a etiqueta `openmu` só rodam quando a variável `NEXUM_OPENMU_ADDRESS` diz o endereço do Connect Server. Sem ela, como no `verify` e na CI, o CTest os marca como pulados ([TD-0034](../TECH_DEBT.md)). Com o servidor no ar, eles rodam um de cada vez, porque usam a mesma conta, e levam cerca de 6 minutos: 3 minutos no mundo, a senha errada, 10 segundos na ferramenta do mapa (`openmu_muclient_map_tool`, com o cache de teste), 20 segundos gravados e reproduzidos (`openmu_muclient_records_and_replays`) e a caminhada (`openmu_muclient_walks`). Os três últimos só existem no build de desenvolvimento. A caminhada precisa também do cache de verdade, na mesma variável do [teste do cache real](#o-teste-do-cache-real): sem ela, só esse teste é pulado:

```powershell
$env:NEXUM_OPENMU_ADDRESS = "127.0.0.1:44406"
$env:NEXUM_REAL_CACHE = (Resolve-Path cache\mu).Path
py scripts/dev.py one --label openmu
```

**A caminhada** ([CA-19 da fatia 9](../../specs/0009-andar/spec.md)) leva cerca de 1 minuto. Primeiro, um programa só dos testes, o `openmu_wrong_walk`, entra com a `test2` e pede, uma vez, um andar que começa a 6 células de onde ela está. O servidor escreve um aviso no log, e o roteiro que lê o log precisa recusá-lo. Depois, a `test0` anda por quatro pontos, dentro e fora da zona segura, sem nenhuma correção. O programa fecha no meio de um caminho, entra de novo e anda mais, e o mesmo roteiro não pode achar nada no que veio depois do pedido errado. O roteiro pede o log ao Docker, então o servidor precisa ser o do `compose.yaml`. Num servidor recém-ligado, este teste pode falhar sem defeito no andar: cerca de 1 em cada 7 personagens nasce numa célula bloqueada ([P-0079](../PROPOSALS.md)). Nesse caso, desligue o servidor (`down`), ligue-o de novo (`up -d`) e repita o teste.

**O log do servidor.** Num andar sem problema, o OpenMU não escreve nada. O roteiro recusa qualquer aviso ou erro, de qualquer assunto, porque a linha não diz de qual conta ela é, e também a linha informativa do excesso de velocidade. Ele termina com 0 se não há nada a recusar, com 1 se há, mostrando as linhas, e com 2 se o log não serve de prova: sem as linhas do começo do servidor, por exemplo. Para ler o log inteiro, desde que o servidor ligou:

```powershell
py tests/integration/openmu/server_log.py
```

Para olhar só uma parte, guarde o log antes e leia só o que veio depois:

```powershell
py tests/integration/openmu/server_log.py --save build\server-log.txt
py tests/integration/openmu/server_log.py --after build\server-log.txt
```

### Gravar e reproduzir uma sessão

Só o build de desenvolvimento grava e reproduz ([MU: Recording](../modules/mu-recording.md)). A gravação começa na entrada no mundo e guarda o que chega do servidor e as ordens de andar, nunca os bytes que o cliente envia, então a conta e a senha nunca vão para o arquivo. Ela fica na memória, com até 16 MiB, e o arquivo é escrito quando o cliente termina ([TD-0039](../TECH_DEBT.md)). Com o servidor de teste no ar, grave 60 segundos e reproduza com o servidor desligado:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --connect 127.0.0.1:44406 --account test0 --world-seconds 60 --record build\sessao.mucap --server-version "OpenMU 0.10.1"
docker compose -f tests/integration/openmu/compose.yaml down
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --replay build\sessao.mucap
```

A gravação termina com a linha "client: wrote the recording to ...: N messages, N commands, N ticks and N checkpoints". O replay roda no ritmo gravado e confere cada tick e cada ponto de controle. Sem diferença, ele termina com 0 e a linha "the replay checked N messages, N commands, N ticks and N checkpoints". Uma diferença termina com 1, e a mensagem diz em qual tick ou ponto de controle ela aconteceu, com o valor gravado e o do replay. Um replay interrompido antes do fim, com a janela fechada ou pelo `--frames`, também termina com 1, com a linha "the replay stopped before the end of the recording": ele conferiu só uma parte da gravação. Uma gravação de antes da fatia 9 não abre mais: o formato mudou, e a mensagem diz que ela é da versão 1 e manda gravar de novo. As linhas `world:` dos dois terminais são as mesmas: os mesmos objetos entram na visão e saem dela, na mesma ordem.

### Refazer a gravação de referência

A gravação de referência (`Games/MuOnline/Tests/Recordings/openmu-two-players.mucap`) tem uma caminhada da `test0Dk`, com a `test1Dk` entrando na visão e saindo. Ela muda quando uma mudança legítima na tradução, na visão do mundo ou no formato muda o que o replay confere: o replay acusa a diferença, e a gravação é refeita contra o servidor de teste, em poucos minutos. Uma diferença que ninguém esperava é um defeito, e trocar a gravação só o esconde: ache a causa antes.

É preciso ter o build de desenvolvimento e o [cache de verdade](#o-importador-muimport), porque o personagem só anda com o mapa. As duas sessões pedem a senha, que é o nome da conta. Sem ninguém para digitar, ela também entra pelo `|`, no PowerShell 7 (`"test0" | .\build\...`). No PowerShell 5.1, num console em UTF-8, isso põe 3 bytes a mais na frente dela, e o servidor recusa a senha.

1. Ligue o servidor de novo, mesmo que ele já esteja no ar: assim a gravação começa com a primeira entrada, e nada de uma sessão de antes fica nela.

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml down
   docker compose -f tests/integration/openmu/compose.yaml up -d
   docker compose -f tests/integration/openmu/compose.yaml logs | Select-String "Client Listener started, Port 44406"
   ```

   Repita a última linha até ela mostrar o servidor pronto. Uns 5 segundos depois, guarde o log até aqui, porque o servidor às vezes escreve um erro dele mesmo ao ligar, sobre um evento do jogo (Castle Siege):

   ```powershell
   py tests/integration/openmu/server_log.py --save build\server-log.txt
   ```

2. Grave 20 segundos com a `test0`, digitando `test0` como senha. Ela anda entre dois pontos no meio da cidade. A volta é curta de propósito: dela se vê toda a área em que a `test1Dk` pode nascer.

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0 --world-seconds 20 --walk 140,124 --walk 144,130 --record Games\MuOnline\Tests\Recordings\openmu-two-players.mucap --server-version "OpenMU 0.10.1"
   ```

3. Uns 3 segundos depois, num segundo terminal, entre com a `test1` por 8 segundos, digitando `test1` como senha:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --connect 127.0.0.1:44406 --account test1 --world-seconds 8
   ```

4. Confira no primeiro terminal a linha "the player test1Dk (...) appeared at", que sai quando a `test1` entra, e a "left the view", que só pode sair quando o segundo programa fecha. Num servidor recém-ligado, cerca de 1 em cada 7 personagens nasce numa célula bloqueada, como a estátua do meio da cidade. O servidor o tira de lá com a mensagem da troca de mapa, que o cliente ainda não lê ([TD-0078](../TECH_DEBT.md)): a `test0Dk` não anda, ou a `test1Dk` some assim que aparece. Nos dois casos, a linha "ignored a packet the client does not know, C3 1C" sai no terminal dela, e é preciso gravar de novo, do passo 1. Na linha do andar, todos os pedidos precisam estar em `confirmed`, e tudo o que vem depois, em 0. No log do servidor, nada pode ter aparecido:

   ```powershell
   py tests/integration/openmu/server_log.py --after build\server-log.txt
   ```

5. Copie o arquivo para a semente do fuzzing, que tem os mesmos bytes, e desligue o servidor:

   ```powershell
   Copy-Item Games\MuOnline\Tests\Recordings\openmu-two-players.mucap Games\MuOnline\Tests\FuzzSeeds\Recording\openmu-two-players.bin
   docker compose -f tests/integration/openmu/compose.yaml down
   ```

6. Reproduza a gravação. O replay precisa terminar com "every tick and checkpoint matched", e as linhas `world:` dele são as da sessão:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --replay Games\MuOnline\Tests\Recordings\openmu-two-players.mucap
   ```

7. Mude os números que os testes conferem. Tire cada um da gravação e do log da sessão, e confira que ele faz sentido. Na linha do andar, fixe os pedidos, e não as células andadas, que mudam com o ritmo dos quadros:

   - `Games/MuOnline/Tests/ReplayServerTest.cpp`: as contagens, os pedidos, os objetos na visão no fim, o id e a posição da `test1Dk` e as células de cada caminhada. Entre os dois pontos, o caminho é sempre o mesmo: só o primeiro muda, da célula de entrada até (140, 124);
   - `Games/MuOnline/Tests/AroundPanelTest.cpp`: o personagem e a lista de quem está em volta, quando a `test1Dk` aparece e no fim;
   - `Games/MuOnline/App/CMakeLists.txt`: as mesmas contagens e linhas, nos testes do `MuClient`;
   - o [README da gravação](../../Games/MuOnline/Tests/Recordings/README.md), que diz o que ela tem.

8. Rode os testes que a leem. O primeiro confere também que nem a conta nem a senha estão no arquivo: todo texto com `test0` ou `test1` dentro dele é o nome do personagem.

   ```powershell
   py scripts/dev.py one muonline_tests --case "reference recording"
   py scripts/dev.py one MuClient
   ```

### O importador (`muimport`)

O `muimport` só existe no build de desenvolvimento ([muimport](../modules/muimport.md)). Ele lê a pasta `Data` de uma instalação do jogo, que nunca entra no repositório, e grava o cache em `cache\mu`, que o `.gitignore` deixa fora do Git. Os arquivos de texto da pasta nunca são abertos; a página do módulo diz [o que ele abre](../modules/muimport.md#a-instalação). Troque `CAMINHO_DA_PASTA` pelo caminho da pasta, com as aspas, e nunca o escreva num arquivo do projeto:

```powershell
.\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe check --data "CAMINHO_DA_PASTA"
.\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
.\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe export --cache cache\mu --model monster/monster01 --textures monster --out build\monstro.glb
```

O `check` confere tudo sem gravar e mostra o tamanho que o cache teria. O `import` grava o cache, o índice e o relatório completo em `cache\mu\import-report.txt`; a segunda importação só refaz o que mudou. No build de desenvolvimento, com uma instalação inteira, a primeira leva cerca de 7 minutos, e a segunda, de 2 a 4, porque lê cada arquivo de novo para saber se ele mudou: o programa não travou. Um cache feito antes da fatia 10 é refeito inteiro uma vez, porque a versão da conversão mudou. Se o `import` disser que o índice do cache não é válido (por exemplo, depois de uma queda de energia ou de copiar o cache pela metade), ele não muda nada no cache: apague a pasta do cache, ou escolha outra, e importe de novo. O `export` lê só o cache e grava o `.glb` de um modelo, procurando as texturas nas pastas do cache pedidas com `--textures`. Os três terminam com 0 quando dá tudo certo, 1 quando algum arquivo falhou e 2 quando a linha de comando está errada. Uma tabela diferente do perfil dela e um áudio com aviso aparecem no relatório e não mudam esse número. Para abrir o `.glb` no Blender, use **File > Import > glTF 2.0**; a velocidade da animação é de 10 chaves por segundo e não é a do jogo.

Rodado à mão, o `muimport` mostra a janela de falha do Windows num assert. Para ver a falha como texto, ligue a variável antes, no mesmo terminal: `$env:NEXUM_FAILURES_AS_TEXT = "1"`. Os testes que gravam arquivos criam as instalações e os caches em `muimport_test_output/`, dentro da pasta de build dos testes, de qualquer pasta de onde o programa de testes rode.

### O teste do cache real

O teste `muonline_real_cache_tests` (etiqueta `real-cache`) confere o cache feito pelo `muimport` contra os números que a central mediu nos arquivos do jogo: as 90 peças das 18 formas do `characters.json`, com os vértices e os triângulos de cada malha e os ossos delas contra o `player/player`, o corpo do Skeleton e as chaves das ações do `player/player` e dos 17 modelos de monstro (CA-14 da [fatia 6](../../specs/0006-classes-e-monstros/spec.md)); e, na grade de atributos de Lorencia, a caminhada de 39 células que a central mediu (CA-08 da [fatia 9](../../specs/0009-andar/spec.md)). Do chão de Lorencia, ele confere a contagem dos cantos que as encostas escurecem, a célula sob o mouse em 100 pontos da tela e a cor da célula (163, 129) ao lado da ponte, contra a da foto do MuMain (CA-14, CA-15 e CA-24 da [fatia 10](../../specs/0010-chao-em-3d/spec.md)). Essa parte carrega o mapa e o desenha, então usa a placa de vídeo. Ele lê só o cache, pelo VFS, como o visualizador. Só roda quando a variável `NEXUM_REAL_CACHE` diz a pasta do cache, com o caminho completo. Sem ela, como no `verify` e na CI, o CTest o marca como pulado, e pulado nunca conta como aprovado. Uma pasta que não é um cache do `muimport` (sem o `cache.nxindex`) faz o teste falhar, com o motivo. Com o cache em `cache\mu`, ele leva poucos segundos depois de compilado:

```powershell
$env:NEXUM_REAL_CACHE = (Resolve-Path cache\mu).Path
py scripts/dev.py one --label real-cache
```

O caminho do cache fica só no terminal, nunca num arquivo do projeto.

### O teste dos arquivos reais

O teste `muimport_real_data_tests` (etiqueta `real-data`) confere uma instalação do jogo contra os números que a central mediu: as 48 alturas, com os 6 avisos esperados; as 97 tabelas com perfil (96 `.bmd` e o `World74/CWScript74.cws`), com os tamanhos, as quantidades, os checksums e os SHA-256; os 61 arquivos sem perfil; os 958 áudios, com o hash das pastas `Sound` e `Music` (CA-11 da [fatia 7](../../specs/0007-fim-do-m1/spec.md)); e as 59 grades de atributos dos mapas, com os bytes por célula, os avisos de cada arquivo, as 5 células de controle, a marca de personagem e o maior valor (CA-19 da [fatia 8](../../specs/0008-mapa-em-2d/spec.md)); e o chão dos 49 mapas, com as texturas de cada camada, os `.map` que ficam fechados e, de Lorencia, as células de cada textura e de cada tipo de mistura (CA-12 da [fatia 10](../../specs/0010-chao-em-3d/spec.md)). O chão também é importado duas vezes, para um cache que o teste cria na pasta de build e apaga no fim. Os modelos e as texturas ficam de fora, porque a conversão deles leva minutos. O teste só lê a pasta e não abre nenhum arquivo de texto dela.

Só roda quando a variável `NEXUM_REAL_DATA` diz a pasta `Data` da instalação, com o caminho completo. Sem ela, como no `verify` e na CI, o CTest o marca como pulado, e pulado nunca conta como aprovado. Uma pasta que não existe faz o teste falhar com o motivo, e uma cópia do jogo diferente da que a central mediu também falha. Depois de compilado, ele leva pouco mais de 1 minuto:

```powershell
$env:NEXUM_REAL_DATA = "CAMINHO_DA_PASTA"
py scripts/dev.py one --label real-data
```

O caminho da pasta fica só no terminal, nunca num arquivo do projeto, e nenhuma mensagem do teste o mostra.

### Fuzzing

Cada leitor de dados de fora tem um alvo de fuzzing (`cmake/NexumFuzzing.cmake`): um arquivo `*FuzzTest.cpp` e uma pasta de sementes em `Tests/FuzzSeeds/`. Em todo build, as sementes rodam como um teste comum (`*_seeds`). O fuzzing de verdade, com o libFuzzer, só existe no Linux com Clang, pelo preset `linux-fuzz`. Ele é compilado com a otimização `-O1`, para testar mais em menos tempo, mas continua no tipo Debug, com os asserts e os sanitizers ligados ([P-0088](../PROPOSALS.md)). A CI roda cada alvo por 60 segundos, e, antes de um marco fechar, cada alvo dele roda [1 hora](#a-hora-de-fuzzing). As sementes são sempre de conteúdo próprio, nunca um arquivo do jogo. Para rodar no Linux, como a CI:

```bash
cmake --preset linux-fuzz
cmake --build --preset linux-fuzz --target nexum_fuzz_targets
```

Os programas ficam em `build/linux-fuzz/fuzz/`, e o `targets.txt` dessa pasta diz a pasta de sementes de cada um.

### A hora de fuzzing

O fluxo `fuzz-hour` (`.github/workflows/fuzz-hour.yml`) roda por 1 hora, no GitHub, cada alvo que o arquivo `tests/fuzz/one-hour.txt` pede. Todos os alvos de hoje já tiveram a hora deles: os 13 do M1, na fatia 7; os dois novos da fatia 8, o `muimport_att` e o `nexum_assets_cell_field`, na própria fatia; os oito que faltavam, os da rede, o da gravação, o da versão e o do PNG, na fatia 9; e os dois novos da fatia 10, o `nexum_assets_tile_field` e o `muimport_map`, nela. Ainda não há uma rodada toda noite ([TD-0072](../TECH_DEBT.md)).

1. **Pedir.** No `tests/fuzz/one-hour.txt`, deixe só os alvos que vão rodar, um por linha, com o nome do `nexum_add_fuzz_target(`, e diga o motivo no comentário. O envio dessa mudança para uma branch `fatia/**` começa a rodada. Um envio que não muda o arquivo não começa outra nem cancela a que está rodando. Um nome desconhecido ou repetido, ou um pedido vazio, falha antes de compilar. Ele também pode ser pedido à mão, na aba "Actions".
2. **Conferir.** Cada alvo tem um job, `fuzz-hour (<alvo>)`, e todos rodam ao mesmo tempo: a rodada dos 13 levou 1 h 3 min. A prova são todos os jobs verdes, e um job cancelado não conta. No fim do registro de cada um, a linha "Done N runs in N second(s)" diz quanto tempo ele rodou.
3. **Se um alvo falhar,** os outros continuam, e a entrada que falhou fica no artefato `failing-input-<alvo>-<tentativa>` da rodada. Ela vira uma semente na pasta `FuzzSeeds` do alvo, a correção leva um teste, e um pedido novo, só com esse alvo, roda a hora de novo. Um alvo cujo leitor mudar depois da rodada também roda de novo.

**Que alvo uma mudança alcança,** além do leitor que dá o nome a ele:

- **`muonline_recording`:** faz o replay inteiro de cada gravação válida. Ele alcança a gravação, a tradução, a visão do mundo, o cliente online, as regras do andar e as áreas `Grid` e `Movement` do Kit: quase toda mudança no andar;
- **`muonline_dialect_packets`:** lê também o item e a aparência, traduz a mensagem e a aplica na visão do mundo;
- **`nexum_authoring_layout`:** desenha as ferramentas depois de ler a arrumação, com três painéis comuns. Uma mudança no desenho da casca, como no `ToolPanels.cpp`, também o alcança;
- **o `PacketFields.hpp`** alcança o `muonline_frame_reader`, o `muonline_cipher`, o `muonline_dialect_packets` e o `muonline_recording`;
- **o `CellText.hpp`,** da raiz do módulo MU, alcança o `muonline_dialect_packets` e o `muonline_recording`, pelas linhas do log da visão do mundo, e o `CountText.hpp`, só o `muonline_recording`;
- **o `MessageText.hpp` do `muimport`** alcança todos os alvos dele, e o `ByteAt.hpp`, o `muimport_att`, o `muimport_audio`, o `muimport_map`, o `muimport_ozb`, o `muimport_ozt` e o `muimport_tables`;
- **o `PathNumber.hpp` do `muimport`,** o número num caminho, alcança o `muimport_ozb` e o `muimport_tables`;
- **o `MapCipher.hpp` do `muimport`,** a cifra de mapa, alcança o `muimport_att`, o `muimport_map` e o `muimport_model`, e o `MapFileText.hpp`, o `muimport_att` e o `muimport_map`;
- **o `HeaderStart.hpp` do Assets,** o começo do cabeçalho dos formatos do cache, alcança o `nexum_assets_model`, o `nexum_assets_cache_index`, o `nexum_assets_height_field`, o `nexum_assets_cell_field` e o `nexum_assets_tile_field` e, no `muimport`, os quatro que gravam e leem de novo um desses formatos: o `muimport_model`, o `muimport_ozb`, o `muimport_att` e o `muimport_map`;
- **o `GridHeader.hpp` do Assets,** o cabeçalho das três grades, alcança o `nexum_assets_height_field`, o `nexum_assets_cell_field`, o `nexum_assets_tile_field`, o `muimport_ozb`, o `muimport_att` e o `muimport_map`.

Com o número da rodada, estes comandos mostram os jobs, baixam a entrada que falhou e pedem de novo só os jobs que falharam ou foram cancelados, com os programas já compilados, que ficam guardados por 7 dias:

```powershell
gh run view NUMERO_DA_RODADA
```

```powershell
gh run download NUMERO_DA_RODADA --pattern "failing-input-*" --dir build\fuzz-failures
```

```powershell
gh run rerun NUMERO_DA_RODADA --failed
```

### Testes sem as janelas de falha do Windows

No Windows, um assert da biblioteca do C++, um `abort` ou uma queda abrem uma janela que deixa o programa parado até alguém clicar. Nos testes, isso nunca acontece:

- **Os programas de teste** escrevem essas falhas como texto e terminam na hora, sempre, pelo doctest e pela função comum `ReportFailuresAsText` (`tests/support/Public/Nexum/TestSupport/FailuresAsText.hpp`), chamada no começo dos dois `main` de `tests/support`: o dos testes comuns (`DoctestMain.cpp`) e o que roda as sementes do fuzzing (`FuzzSeedMain.cpp`). Este último também escreve o nome de cada semente antes de rodá-la, então a falha diz qual semente foi. O teste `nexum_failing_seed_ends_its_test_at_once` roda uma semente que falha de propósito e confere que o teste termina com erro em até 30 segundos, com a falha escrita ([P-0021](../PROPOSALS.md)).
- **O `MuClient`, o `visualproof` e o `muimport`** fazem o mesmo quando a variável de ambiente `NEXUM_FAILURES_AS_TEXT` está ligada (`Nexum/Platform/FailureReports.hpp`). Os presets de teste a ligam, e o `one` do `scripts/dev.py` também. Rodando um deles à mão, a janela continua aparecendo, porque ela ajuda a investigar.
- **Tempo limite:** os presets de teste dão a cada teste no máximo 300 segundos, e o `windows-asan`, no máximo 600, porque o `muonline_tests` com os sanitizers passava de 300 no computador do dono. A causa foi corrigida na fatia 10, e a folga ficou ([P-0077](../PROPOSALS.md)). Um teste que travar por outro motivo é encerrado e aparece como falha, em vez de parar a verificação e a CI.
- **O caso em que o programa parou:** o `main` dos testes comuns escreve `running the case <nome> (<arquivo>)` antes de cada caso começar e entrega a saída na hora. Num teste encerrado pelo tempo limite, ou que caiu sem explicação, a última linha dessas diz qual caso foi ([P-0068](../PROPOSALS.md)). Os testes `nexum_test_main_names_the_case_that_stopped` e `nexum_test_main_names_the_case_that_crashed` param um programa no meio de um caso, derrubam outro e conferem o nome na saída.

A variável e o tempo limite ficam no `CMakePresets.json`, que é uma trava.

### Quando o `verify` cai sem erro no código

As duas recusas do próprio `dev.py` sobre os cabeçalhos ([P-0076](../PROPOSALS.md)) e os casos já vistos no computador do dono, nas fatias 7 a 9. Antes de rodar de novo, copie do `build/dev-last.log` o que falhou, porque cada comando o reescreve.

| O que aparece | O que é | O que fazer |
|---|---|---|
| `Ninja does not know the headers of these objects` | esses objetos incluem cabeçalhos, mas o ninja não sabe quais: mudar um cabeçalho não os refaria | rode o mesmo comando de novo. O `dev.py` já os apagou, e eles são refeitos. Se a falha voltar, a linha `msvc_deps_prefix`, no `CMakeFiles/rules.ninja` da pasta de build, não é a que o compilador escreve |
| `The compiler has no messages in English` | o Visual Studio não tem as mensagens em inglês, e com as outras o resultado mudaria com o console | acrescente o pacote de idioma inglês no Visual Studio Installer, na aba "Pacotes de idiomas" |
| `LLVM ERROR: out of memory` na análise estática, ou o erro `C1060` do compilador | a memória virtual do computador está quase cheia, em geral por causa de outro programa | feche o que a sessão abriu, não rode mais nada junto e use `PYTHON_CPU_COUNT=5`, que faz 5 análises por vez. Ela não limita a compilação: se faltar memória também nela, o dono reinicia o computador |
| `Process not started`, `BAD_COMMAND`, ou "ended with unknown error" em todos os testes de um programa | o programa de teste sumiu ou não abriu. Nos 2 dias em que isso aconteceu, o antivírus do Windows o tinha posto em quarentena, por engano ([P-0087](../PROPOSALS.md)): o "Histórico de proteção" da Segurança do Windows mostra | compile só ele com o `one` e rode o `verify` outra vez. A IA não mexe na quarentena nem no antivírus |
| `(Timeout)` | um teste parado, ou um computador ocupado demais | a última linha `running the case` diz qual caso era. Rode esse programa sozinho, com o `one`, para comparar |

Uma falha que volta depois disso é um defeito: ache a causa, e não repita até passar.

## O que roda automaticamente

| Quando | O quê | Onde |
|---|---|---|
| Antes de cada commit | busca de segredos; com código: `quick`, que só repete as checagens quando o `verify` acabou de aprovar o mesmo conteúdo; só com docs: checagens de docs e de termos | `.githooks/pre-commit` |
| Ao escrever a mensagem de commit | formato `tipo(escopo): descrição` | `.githooks/commit-msg` |
| Antes de cada push | bloqueia envio para `main` e `master` | `.githooks/pre-push` |
| A cada PR e a cada push na `main` | tudo de novo, em Windows, Linux (Clang e GCC) e macOS, mais o build de jogador, a análise estática, os diagramas e o resumo de segurança do PR | `.github/workflows/ci.yml` |
| A cada envio de uma branch `fatia/**` que muda o `tests/fuzz/one-hour.txt` | [1 hora de fuzzing](#a-hora-de-fuzzing) de cada alvo pedido | `.github/workflows/fuzz-hour.yml` |

## As checagens do repositório

O `scripts/checks` confere o que o compilador não confere:

| Checagem | O que recusa |
|---|---|
| `docs` | links quebrados, arquivos citados pelo caminho nas páginas dos módulos e no código de referência da CONVENTIONS que não existem, specs incompletas, critério de aceitação sem prova (a etiqueta do critério é procurada nos testes em C++, em Python e em CMake, também nos `CMakeLists.txt`), a etiqueta de um critério num teste que o quadro "Testes" do plano não lista como prova dele, nas fatias concluídas a partir da 7 ([P-0050](../PROPOSALS.md)), essas duas coisas já durante a fatia, para cada critério cujas tarefas terminaram, menos os de verificação manual ([P-0082](../PROPOSALS.md)), uma etiqueta no meio do texto de um comentário de CMake, seções "Prova visual", "Fontes da central usadas", "Suficiência das descrições", "Sala limpa" e "Travas alteradas e testes removidos" ausentes (esta última pode estar dividida em duas nos relatórios antigos), um passo numerado de "O que você deve testar" sem a linha dele na tabela "O ensaio do seu teste", nas fatias concluídas a partir da 10 ([P-0083](../PROPOSALS.md)), plano aprovado com perguntas abertas para a central, alvo de fuzzing citado na tabela "Dados de fora (INV-12)" do plano de uma fatia concluída que não está em nenhum `nexum_add_fuzz_target(` de um `CMakeLists.txt`, um "Agora" do STATUS com mais de 3.000 caracteres, ADRs fora de sequência, item provisório sem destino ou com um destino que já passou (uma fatia com a spec concluída, ou um marco já fechado: hoje, o M0, o M1 e o M2), e um item que já saiu do TECH_DEBT citado num documento vivo ou no código ([P-0085](../PROPOSALS.md)) |
| `structure` | arquivos obrigatórios faltando, módulos e ferramentas fora do padrão, uma ferramenta que o `CMakeLists.txt` principal junta fora do bloco `if(NEXUM_AUTHORING)`, nomes de arquivo errados, biblioteca do `vcpkg.json` (das principais ou das opções) sem licença registrada no THIRD_PARTY, ou registrada sem estar nele, arquivos originais do jogo no repositório |
| `architecture` | dependência proibida entre camadas e ferramentas, e bibliotecas externas ou o sistema operacional fora do módulo dono. Também, dentro do Kit e de cada jogo, o que foge do `areas.txt` do módulo: um `#include` de uma área para outra que a linha dela não declara, uma área que existe na pasta e não está no arquivo, uma área declarada que não existe, uma lista com volta, uma linha que não dá para ler, um arquivo da raiz do módulo que usa uma área, e um módulo com mais de uma área sem o arquivo. A mensagem diz o arquivo, a linha e as áreas. Os testes, o programa do jogo e as ferramentas podem usar todas. **O limite:** a checagem não vê um nome que chega por meio de outro cabeçalho, nem uma ligação declarada que ninguém usa mais ([ADR 0053](../adr/0053-areas-declaradas-e-vigiadas.md)). Por fim, uma área do Kit que o "outro jogo" dos testes (`tests/architecture/OtherGame/`) não usa: algum arquivo dele precisa incluir um cabeçalho público da área. A mensagem diz a área e o que fazer ([P-0084](../PROPOSALS.md)). **O limite:** ela só vê o `#include`. Não vê se o jogo usa o que está no cabeçalho, se o build compila aquele trecho, nem se os números do MU dariam outro resultado no teste dele, o que [quem cria a área mostra](../CONVENTIONS.md#padrões-da-casa) e o revisor confere. Também não vê uma peça nova numa área que ele já usa, nem a Engine |
| `cpp-rules` | `new` e `delete` soltos (o `#include <new>` é aceito), funções perigosas de C, `rand`, relógios do sistema fora de `Engine/Time/Private` e das ferramentas (`Tools/` e `Games/<Jogo>/Tools/`), `reinterpret_cast` fora de `Engine/Platform/Private`, `throw` no runtime. A troca do `operator new` global só é aceita no contador de `tests/architecture/frame_allocations/`. Em todo o código, inclusive nos testes e em `Tools/`, um `NOLINT`, `NOLINTNEXTLINE` ou `NOLINTBEGIN` que não diga entre parênteses cada regra que desliga, sem `*`, ou que não tenha um comentário com o motivo na linha de cima. Fora dos testes, a função com o mesmo nome e o mesmo corpo em três ou mais arquivos de um módulo (a pasta com `CMakeLists.txt` mais próxima que declara uma biblioteca ou um programa), sem contar os espaços e os comentários; a mensagem diz a função e os arquivos. Não conta a função que só mostra um dado da própria classe, como `return m_ticks;` ([P-0057](../PROPOSALS.md)) |
| `cmake-scripts` | um roteiro do CMake rodado com `-P` cujo primeiro comando não é o `cmake_minimum_required` do `CMakeLists.txt` principal (sem ele, o CMake 3 lê o roteiro com as regras mais antigas, e o CMake 4 não tem mais essas regras: o roteiro passa no Windows e falha na CI do Linux), e um `-P` cujo roteiro a checagem não consegue achar no repositório ([P-0040](../PROPOSALS.md)) |
| `terms` | a linha vermelha: nomes do MU em `Engine/` e `Kit/`, e nomes dos formatos originais fora das ferramentas (`Tools/` e `Games/<Jogo>/Tools/`). Também, no código de `Engine/` e `Kit/`, inclusive nos testes, um número inteiro de 1.000 para cima que também está no código de `Games/`, em decimal ou hexadecimal; a mensagem diz o arquivo, a linha, o número e o primeiro lugar dele no jogo. Não contam as potências de dois, os vizinhos delas (mais e menos 1) e os múltiplos de 1.000. Um uso com outro significado vai para `scripts/checks/terms_exceptions.txt` (`caminho:linha ; número ; motivo`), e a linha da lista muda junto com o código. **O limite:** a checagem não vê os números pequenos, as frações nem os que estão em comentários e em textos entre aspas, onde ela recusaria até os números das normas públicas, como a RFC 3629. Esses continuam com o revisor ([P-0056](../PROPOSALS.md)) |
| `timed-tests` | um teste que falha quando um tempo do relógio real (o `Elapsed()` ou o `Lap()` de um `MonotonicClock`) passa de um máximo, num programa sem `RUN_SERIAL TRUE` no `CMakeLists.txt` da pasta dele. A mensagem diz o arquivo, a linha, o programa e o que fazer. Não conta um tempo mínimo, a paciência de um laço, dois tempos reais comparados entre si nem um tempo inventado pelo teste. O que ela não vê está na [P-0061](../PROPOSALS.md) |

## Central de conhecimento

A central existe só no computador do dono ([ADR 0027](../adr/0027-central-de-conhecimento-e-sala-limpa.md)). Para ligá-la, crie o arquivo `.claude/central.local.json`, que fica fora do Git:

```json
{ "path": "C:/caminho/para/a/central" }
```

Sem esse arquivo, a skill `/consultar-central` só avisa que a central não está disponível, e o hook de acesso não restringe nada.

A IA lê esse arquivo só com a ferramenta de leitura. Pelo terminal, o hook (`.claude/hooks/guard-central.ps1`) recusa o comando que o abre, porque o caminho lido levaria à central ([P-0074](../PROPOSALS.md)). Uma mensagem de commit ou uma busca que só cite o nome dele passa.

Abra o Nexum e a central em **sessões separadas**.

## Se um hook bloquear

Leia a mensagem: ela diz o que corrigir. **Nunca** use `--no-verify` para pular uma checagem. Se a regra parecer errada, registre uma proposta (ver [WORKFLOW.md](../WORKFLOW.md#propostas-como-as-necessidades-aparecem)).
