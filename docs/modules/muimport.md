# Módulo: MuImport

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O importador do MU, a ferramenta do dev ([ADR 0042](../adr/0042-conversao-offline-pelo-dev.md) e [ADR 0043](../adr/0043-ferramentas-de-cada-jogo.md)). O `muimport` lê os modelos (`.bmd`) e as texturas (`.OZJ` e `.OZT`) da instalação do jogo, converte cada um para os formatos da engine ([Assets](assets.md)) e grava o cache, com o índice e o relatório. Ele também exporta um modelo do cache para glTF, para conferir no Blender. Ele nunca escreve na instalação, não desenha nada e só existe no build de desenvolvimento: o jogador recebe os assets já convertidos ([ADR 0041](../adr/0041-assets-por-conta-do-dev.md)). Das outras extensões, ele só olha o nome, o tamanho e a data, sem abrir nada. As alturas, as tabelas, os áudios, o `.att` e os mapas chegam nas fatias deles.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `muimport_formats` | Ferramentas do jogo | as leituras dos arquivos originais, sem converter nada (`Formats`); liga só o `Nexum::Core` e, por dentro, a `libjpeg-turbo` |
| `muimport_output` | Ferramentas do jogo | o que a engine escreve e lê, sem nada do MU (`Output`): a pasta do cache, as normais aproximadas e o glTF; liga o `Nexum::Assets`, o `Nexum::Core` e o `Nexum::Platform` e, por dentro, o `Nexum::Animation`, que dá a pose de uma chave |
| `muimport_tool` | Ferramentas do jogo | a conversão (`Convert`), o relatório (`Report`) e os comandos (`App`); liga as duas anteriores e o `MuOnline`, pelas marcas dos materiais e pelos nomes do cache |
| `muimport` | Ferramentas do jogo | o programa (`Private/App/Main.cpp`) |
| `muimport_tests`, `muimport_gltf_tests`, `muimport_link_tests` e `muimport_allocation_tests` | Ferramentas do jogo | os testes |
| `muimport_model`, `muimport_ozj` e `muimport_ozt` | Ferramentas do jogo | os alvos de fuzzing dos três arquivos originais |

Pasta `Games/MuOnline/Tools/MuImport/`, só dentro do bloco `if(NEXUM_AUTHORING)` do `CMakeLists.txt` principal. Os cabeçalhos públicos ficam em `Public/MuImport/`, nas mesmas áreas de `Private/`:

```
Formats/Crypto    a cifra de mapa
Formats/Model     a abertura do .bmd e a leitura do corpo
Formats/Texture   as leituras do .OZJ e do .OZT e o marcador MUX
Convert           do formato do MU para os dados da engine, um arquivo inteiro por vez
Output            a pasta do cache, as normais aproximadas e o glTF
Report            o resumo e o relatório completo
App               as opções, a instalação, os nomes do cache e os comandos
```

`Formats` e `Output` não se conhecem: só o `Convert` e o `App` juntam os dois.

## Conceitos

### Os comandos

| Comando | O que faz |
|---|---|
| `muimport check --data PASTA` | lê, confere e converte cada arquivo, como o `import`, e mostra o tamanho que o cache teria, sem gravar nada |
| `muimport import --data PASTA --cache PASTA` | converte para o cache, grava cada resultado, o índice e o relatório |
| `muimport export --cache PASTA --model NOME [--textures PASTA]... --out ARQUIVO` | grava o `.glb` de um modelo, lendo só o cache |

**Os códigos de saída** (`App/Commands.hpp`):

- **0:** o comando terminou, e nenhum arquivo falhou.
- **1:** algum arquivo falhou (inclusive um modelo `0x0E`), o comando não terminou ou a instalação mudou durante ele. No `export`: o cache não tem o modelo, ou o modelo ou uma textura do cache não abre ou é inválido.
- **2:** a linha de comando está errada: um comando ou uma opção desconhecida, uma instalação que não é pasta ou um cache que é a instalação, fica dentro dela ou a contém. No `export`: um cache que não existe, um nome que não forma um caminho do cache ou um `.glb` que ficaria dentro do cache.

A saída nunca mostra a pasta da instalação: os caminhos são sempre relativos a ela, e as mensagens do sistema não a citam.

### A instalação

- **A lista** (`App/Installation.hpp`) é ordenada pelos bytes dos caminhos e não segue nenhum link, de pasta ou de arquivo, nem as junções do Windows: eles vão para a lista do que não foi seguido. Assim, o importador nunca lê fora da pasta da instalação.
- **Só três extensões são abertas,** sem diferenciar maiúsculas: `.bmd`, `.ozj` e `.ozt`. Cada arquivo tem no máximo 128 MiB, conferidos antes de qualquer byte ser lido.
- **Um arquivo por vez:** cada um é lido, convertido e descartado antes do próximo, então a memória não cresce com o tamanho da instalação.
- **A impressão da instalação** (`App/InstallationFingerprint.hpp`): no começo e no fim, o `check` e o `import` calculam uma impressão da lista, dos tamanhos e das datas de todos os arquivos, sem abrir nenhum, pelo `ReadPathStatus` do [Platform](platform.md). Ela só aparece no terminal. Se mudar, o comando termina com 1.

### A leitura dos modelos

- **A abertura** (`Formats/Model/ModelFile.hpp`): o arquivo começa com `BMD` e a versão. A `0x0A` vem em claro, e a `0x0C` vem cifrada com a cifra de mapa (`Formats/Crypto`), conferida com os vetores da central. A versão `0x0E` é recusada com uma mensagem própria ([ADR 0045](../adr/0045-recusa-dos-modelos-da-versao-0x0e.md)). Um `.bmd` sem a marca `BMD` não é um modelo e conta como "outro conteúdo", e não como falha.
- **O corpo** (`Formats/Model/SourceModel.hpp`): as malhas, as ações e os ossos. Cada contagem é conferida contra os bytes que restam antes de pedir memória, e cada recusa diz o lugar ("in the body, ..."). São recusados os triângulos sem 3 cantos ou com um índice fora da lista, um pai inválido ou um ciclo, um índice de textura de outra malha que não existe e um vértice, uma normal ou um UV que não seja um número finito.
- **Os casos incomuns** seguem a central. Com aviso: os triângulos degenerados com um osso inválido, que são descartados; o índice de textura diferente do da malha; os pais depois dos filhos; os bytes que sobram; um infinito ou NaN na posição ou na rotação de uma chave, trocado pelo valor da chave anterior (na chave 0, pelo da primeira seguinte em que ele é finito, ou por 0); e um número de chave acima de 1.000.000 em módulo, que fica como está. Esses avisos dos números das chaves aparecem um por um só até 100 em cada modelo; os outros são contados num aviso só, depois deles, para que um arquivo cheio desses números não encha a memória nem o índice do cache (regra própria do Nexum, da revisão da fatia 3). Sem aviso: várias raízes, ossos e pais vazios, malhas sem triângulos e nomes sem o zero no fim.

### A leitura das texturas

- **O `.OZT`** (`OpenTgaTexture`): um TGA sem compressão de 32 bits por pixel, depois dos 4 bytes do prefixo. A linha de cima fica primeiro. São recusados os arquivos com identificação, paleta, outro tipo ou outra origem, cortados ou com outro tamanho de pixel. A marca "tem buracos" liga com um alfa de 0 a 63; ela não liga o recorte, porque o jogo recorta toda textura com transparência.
- **O `.OZJ`** (`OpenJpegTexture`): um JPEG depois dos 24 bytes do prefixo, aberto pela `libjpeg-turbo`, que só aparece em `Private/Formats/Texture/`. O tamanho vem do cabeçalho e é conferido antes de pedir a memória da imagem. O decodificador para no primeiro aviso e tem limites de etapas (500), de memória (128 MiB) e de pixels. CMYK e YCCK são recusados. O alfa é sempre 255.
- **O aumento:** cada lado aumenta até a potência de 2 seguinte, com a imagem no canto superior esquerdo e bordas pretas e opacas no `.OZJ` e transparentes no `.OZT`. O marcador `MUX`, no começo do prefixo, aumenta o limite dos lados e divide o tamanho lógico. A textura do cache guarda o tamanho original e o lógico.
- **O canal alfa** segue o tipo do arquivo: todo `.OZT` tem, mesmo opaco, e nenhum `.OZJ`, porque o jogo desenha os dois de jeitos diferentes.

### A conversão

- **O modelo** (`Convert/ModelConversion.hpp`): cada vértice guarda o osso da posição e o da normal, e cada combinação de vértice, normal e UV vira um vértice só, na ordem em que aparece. U, V e a ordem dos cantos não mudam. Cada chave guarda a posição, o quaternion (`Rz × Ry × Rx`) e os ângulos de Euler, e as ações sem chaves continuam na lista. Há um material por malha, com as marcas lidas do nome da textura ([MU: Assets](mu-assets.md)). As contas usam `double` e só viram `float` na hora de gravar.
- **Os nomes com bytes fora do ASCII,** como os nomes de ossos em coreano (CP949) de alguns modelos reais, ficam guardados sem perda: cada um desses bytes vira `%XX`, um `%` do próprio nome vira `%25`, e o relatório avisa. A conversão para UTF-8 é a [P-0029](../PROPOSALS.md).
- **A pose de uma chave** põe cada osso, vértice e normal no lugar numa chave exata. Desde a fatia 4, ela fica no `Engine/Animation` (`Nexum/Animation/KeyPose.hpp`), de onde o glTF a usa. Com ela, o `Output/ApproximateNormals.hpp` conta os **cantos com a normal aproximada**: aqueles em que o giro entre o osso do vértice e o da normal muda mais de 0,1° em alguma chave. O glTF dá a cada vértice um osso só, então a normal desses cantos só fica exata na pose de referência. O `import` e o `export` dizem quantos são.
- **A versão da conversão** (`Convert/ConversionVersion.hpp`) é uma só para os modelos e as texturas. Quando ela muda, a importação seguinte refaz tudo.

### O cache

- **Os nomes** (`App/CacheNames.hpp`): `models/<caminho>.nxmodel` para um modelo e `textures/<caminho>.jpg.ktx2` ou `textures/<caminho>.tga.ktx2` para uma textura. O `<caminho>` é o da fonte sem a extensão, com as letras ASCII minúsculas, como no VFS de destino. Dois arquivos que dariam o mesmo nome no cache são recusados, com os dois caminhos. Desde a fatia 4, a regra do lado do cache (as pastas, as terminações e as letras minúsculas) fica no [MU: Assets](mu-assets.md) (`Mu/Assets/CacheNames.hpp`), para o importador e o jogo usarem a mesma; o `muimport` só diz qual arquivo original dá cada nome, e a terminação `.jpg` ou `.tga` de cada textura é a extensão que os modelos pedem.
- **O reaproveitamento:** um arquivo é refeito quando o SHA-256 dele, a versão da conversão, a existência ou o tamanho do resultado mudam, e também quando o cabeçalho do resultado diz outra fonte ou outra versão da conversão. O cabeçalho é lido com só algumas centenas de bytes, pelo `ParseModelOrigin` e pelo `ParseTextureOrigin` do [Assets](assets.md). Ele pega o resultado que uma importação interrompida regravou com o mesmo tamanho, sob o índice anterior (achado da revisão da fatia 3). As mensagens e as contagens ficam no índice, então o relatório continua completo quando o arquivo não é refeito. A segunda importação da mesma instalação não regrava nenhum modelo nem textura; o índice e o relatório são gravados de novo, iguais.
- **A segurança** (`Output/CacheFolder.hpp`): o cache não pode ser a instalação, ficar dentro dela nem contê-la, depois de resolver os links e sem diferenciar maiúsculas. O importador só apaga os resultados que o índice anterior aponta. Antes de ler, gravar ou apagar um resultado, ele resolve a pasta do resultado, que tem de ficar dentro do cache, e nunca segue um link no lugar do próprio resultado. Um índice anterior inválido para a importação antes de qualquer mudança.
- **A ordem da gravação:** primeiro os resultados, depois o índice, num arquivo próprio (`cache.nxindex.new`) que toma o lugar do anterior, e por último o relatório. Uma importação interrompida deixa o índice anterior inteiro e é refeita na próxima vez.

### O relatório

O `check` e o `import` mostram um resumo no terminal, e o `import` grava o relatório completo em `import-report.txt`, no cache (`Report/ImportReport.hpp`). Ele mostra, por extensão e no total, quantos arquivos foram convertidos, reaproveitados, conferidos, eram outro conteúdo, foram recusados como no original ou falharam; cada recusa, falha e aviso com o arquivo, inclusive os dos reaproveitados; os arquivos não abertos, por extensão; e as contagens que a central mediu nos arquivos reais, que cada modelo guarda no índice (`Convert/ModelCounts.hpp`). A mesma importação dá o mesmo relatório, byte a byte: ele não tem hora nem a impressão da instalação.

**Recusado como no original** são só os casos que, segundo a central, o jogo original também recusa: o `.OZJ` sem um JPEG depois dos 24 bytes, a imagem acima do limite dos lados e o `.OZT` que não tem 32 bits por pixel. Qualquer outra recusa é uma falha.

### O glTF

O `export` grava um `.glb` (glTF 2.0 num arquivo só) a partir do modelo do cache (`Output/GltfExport.hpp`, sem nada do MU, e `App/ModelExport.hpp`):

- **Os eixos:** `(x, y, z)` vira `(x, z, −y)`, e o quaternion `(x, y, z, w)` vira `(x, z, −y, w)`. Isso não espelha o modelo, e a escala não muda.
- **A pose de referência** é a primeira chave da primeira ação com chaves. Os vértices vão para o espaço do modelo nessa pose, e cada matriz inversa de ligação é a inversa do osso nela, então o modelo aparece inteiro também num programa que ignora o esqueleto.
- **As animações** usam 10 chaves por segundo, uma velocidade só para conferir: o terminal avisa que ela não é a do jogo.
- **As malhas `hid`** ficam de fora, e o terminal diz quantas são.
- **As texturas** vão dentro do arquivo, em PNG (`EncodePng` do [Platform](platform.md)). Elas são procuradas pelo nome do material só nas pastas pedidas com `--textures`, na ordem pedida (`textures/<pasta>/<nome>.ktx2`, pela regra do [MU: Assets](mu-assets.md)). Sem a pasta certa, o material vai sem imagem, e o terminal avisa ([TD-0046](../TECH_DEBT.md)). Uma textura com canal alfa mostra os dois lados dos triângulos e corta abaixo do alfa 0,25, com buracos ou sem. O glTF não sabe recortar e misturar ao mesmo tempo, e o recorte é o que mais se parece com o original.
- **A recusa:** um modelo em que a posição de um vértice ou a matriz inversa de um osso não cabe num `float` na pose de referência é recusado com o motivo, e o `export` termina com 1. As chaves são `float` finitos, mas a pose as soma ao longo dos ossos e pode passar do maior `float`.

As ferramentas oficiais da Khronos (o `ktx validate` e o glTF Validator) conferiram as texturas e os modelos que o importador grava, inclusive os dos arquivos reais. Elas ficam fora do projeto, e o resultado está no report da fatia 3.

## Como usar

No Windows, com o build de desenvolvimento compilado (`py scripts/dev.py build`). O cache fica em `cache\mu`, que o `.gitignore` deixa fora do Git:

```powershell
.\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe check --data "CAMINHO_DA_PASTA"
.\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
.\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe export --cache cache\mu --model monster/monster01 --textures monster --out build\monstro.glb
```

O `CAMINHO_DA_PASTA` é a pasta `Data` de uma instalação do jogo. O caminho nunca entra num arquivo do projeto, e nada dessa pasta entra no repositório. O [guia de desenvolvimento](../setup/DEV.md#o-importador-muimport) tem os detalhes. Nos arquivos reais medidos na fatia 3, cada comando levou de 2 a 6 minutos, e o cache ocupou 1,10 GiB. Para ver um modelo do cache animando, com as texturas, use o visualizador do `MuClient` ([MU: Viewer](mu-viewer.md)).

## Fontes da central

Todas com a base do cliente `c405ae907`, como no [plano da fatia 3](../../specs/0003-importador/plan.md#fontes-da-central-usadas) e, desde a fatia 4, no [plano da fatia 4](../../specs/0004-visualizador/plan.md#fontes-da-central-usadas):

| Comportamento | Fonte na central |
|---|---|
| Abrir o `.bmd` e decifrar a versão `0x0C` | `docs/specs/formatos/modelos-bmd.md` ("Começo do arquivo", "Leitura passo a passo" e "Versão `0x0C`") e `docs/specs/formatos/atributos-de-terreno-att.md` (§4.1 e §4.3) |
| Ler e conferir o corpo do modelo | `docs/specs/formatos/modelos-bmd.md` ("Estrutura", "Leitura passo a passo", "Cuidados com os arquivos reais" e "Modelo sintético completo") e `knowledge/formatos/2026-12-01-bmd-bytes-cifras-e-casos-reais.md` |
| A pose, a normal e a frente dos triângulos | `docs/specs/formatos/modelos-bmd.md` ("Eixos e rotações", "Da chave à posição do vértice" e os vetores) e `knowledge/render/2026-12-01-pose-normal-uv-e-frente.md` |
| Ler as texturas, aumentá-las e o sentido do V | `docs/specs/formatos/texturas-ozj-ozt.md` ("Estrutura", "Ler a imagem", "Aumentar até potência de 2", "Vetores" e "Medições e casos incomuns") e `knowledge/formatos/2026-12-01-texturas-ozj-ozt.md` |
| As letras no nome e o prefixo `hid` | `docs/specs/formatos/texturas-ozj-ozt.md` ("Achar o arquivo", só o prefixo `hid`, e "Texture Script") |
| A marca "tem buracos" (alfa até 63), que não liga o recorte | `docs/specs/formatos/texturas-ozj-ozt.md` (a correção de 2026-12-05 em "Marca 'tem buracos'") |
| Os números que não são finitos nas chaves, nos vértices, nas normais e nos UVs | `docs/specs/formatos/modelos-bmd.md` ("Leitura passo a passo" e "Cuidados com os arquivos reais") e `knowledge/formatos/2026-12-04-bmd-numeros-nao-finitos-dark-05.md` |
| Os nomes com bytes fora do ASCII (CP949) | `docs/specs/formatos/modelos-bmd.md` ("Leitura passo a passo", "Cuidados com os arquivos reais" e "Nomes: codificação e uso") e `knowledge/formatos/2026-12-04-bmd-nomes-coreanos-cp949.md` |

As regras que a central não descreve, como os limites do decodificador do JPEG, são do próprio Nexum e estão no report da fatia 3.

## Invariantes relevantes

- **INV-02 e INV-19:** fica em `Games/MuOnline/Tools/`, só no build de desenvolvimento, e nenhuma camada depende dele.
- **INV-08:** é o único programa que abre os arquivos originais, e só as três extensões.
- **INV-10:** a `libjpeg-turbo` só aparece em `Private/Formats/Texture/`, e a `cgltf` só nos testes.
- **INV-12:** cada leitura confere os limites antes de pedir memória, e as três passam por fuzzing.
- **INV-14:** as exceções seriam permitidas numa ferramenta, mas o `muimport` usa erros por valor, como a engine.
- **INV-16:** cada comportamento do original vem das fontes acima, sem nada do código do MuMain.
- **INV-17:** nenhum arquivo original entra no repositório. As sementes do fuzzing e os arquivos dos testes são de conteúdo próprio, escritos pelos testes (`Tests/SyntheticModel.hpp`, `Tests/ModelBodyWriter.hpp` e `Tests/JpegWriter.hpp`).

## Testes

Em `Games/MuOnline/Tools/MuImport/Tests/`. Os testes que gravam arquivos criam as instalações e os caches na pasta de build dos testes, em `muimport_test_output/`, de qualquer pasta de onde o programa rode.

- **`muimport_tests`:** a cifra com os vetores da central (`MapCipherTest.cpp`), a abertura e o corpo do modelo, com o modelo sintético da central (`ModelFileTest.cpp` e `SourceModelTest.cpp`), as marcas e os nomes (`MaterialTagReadingTest.cpp` e `NameEscapingTest.cpp`), a conversão e as contagens (`ModelConversionTest.cpp`, que põe o modelo sintético na pose do `Engine/Animation`, `ModelCountsTest.cpp` e `FileConversionTest.cpp`), as normais aproximadas (`ApproximateNormalsTest.cpp`), as texturas (`TgaTextureTest.cpp`, `JpegTextureTest.cpp` e `TextureConversionTest.cpp`), a linha de comando, a instalação, a impressão, os nomes, a pasta do cache, o `check` e o `import` (`OptionsTest.cpp`, `InstallationTest.cpp`, `InstallationFingerprintTest.cpp`, `CacheNamesTest.cpp`, `CacheFolderTest.cpp`, `InstallationCheckTest.cpp` e `InstallationImportTest.cpp`), o relatório (`ImportReportTest.cpp`) e os códigos de saída (`CommandsTest.cpp`). As junções do Windows são testadas aqui.
- **`muimport_gltf_tests`:** o `.glb` lido pela `cgltf`, que o valida, com os valores da central nos eixos do glTF e, em cada chave de cada clipe, os ossos onde a pose do `Engine/Animation` os põe (`GltfExportTest.cpp`), e o comando `export` (`ModelExportTest.cpp`).
- **`muimport_link_tests`:** os links simbólicos na instalação e no lugar de um resultado (`InstallationLinkTest.cpp` e `CacheLinkTest.cpp`). Num Windows em que a conta não pode criar links simbólicos, o programa diz que pulou, e o CTest o conta como pulado, nunca como aprovado.
- **`muimport_allocation_tests`:** a leitura do corpo do modelo e das duas texturas sem pedir memória antes de conferir as contagens e o tamanho, com o contador de memória.
- **O fuzzing:** `ModelFuzzTest.cpp` abre, lê, converte, grava e lê de novo cada modelo, que tem de voltar igual, e também exporta o glTF; `TgaTextureFuzzTest.cpp` e `JpegTextureFuzzTest.cpp` fazem o mesmo com as texturas (`TextureFuzzChecks.hpp`). As sementes ficam em `FuzzSeeds/Model` (34), `FuzzSeeds/TgaTexture` (21) e `FuzzSeeds/JpegTexture` (26).

Os arquivos reais e as ferramentas da Khronos foram conferidos à mão, e os números estão no report da fatia 3.

## Itens provisórios

- [TD-0013](../TECH_DEBT.md): no Windows, os argumentos chegam na página de código do sistema; um nome com letras fora dela, como os nomes em coreano, não é achado pelo `export`.
- [TD-0042](../TECH_DEBT.md): as texturas sem compressão nem mipmaps, até o M3.
- [TD-0044](../TECH_DEBT.md): os alvos de fuzzing rodam 60 segundos na CI; a rodada de 1 hora fica para antes de o M1 fechar.
- [TD-0045](../TECH_DEBT.md): um arquivo por vez, num núcleo só, medido no build sem otimização.
- [TD-0046](../TECH_DEBT.md): o `export` só procura as texturas nas pastas pedidas.
- [P-0029](../PROPOSALS.md): os nomes em UTF-8, convertidos de CP949, em vez do `%XX`.
