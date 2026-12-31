# Módulo: MuImport

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O importador do MU, a ferramenta do dev ([ADR 0042](../adr/0042-conversao-offline-pelo-dev.md) e [ADR 0043](../adr/0043-ferramentas-de-cada-jogo.md)). O `muimport` lê os modelos (`.bmd`), as texturas (`.OZJ` e `.OZT`), as alturas dos mapas (`TerrainHeight.OZB`), desde a fatia 8, os atributos das células dos mapas (`EncTerrain{M}.att`) e, desde a fatia 10, o chão deles (`EncTerrain{N}.map`), da instalação do jogo, converte cada um para os formatos da engine ([Assets](assets.md)) e grava o cache, com o índice e o relatório. Desde a fatia 7, ele também confere as tabelas de dados e identifica os áudios, que ficam só no índice e no relatório: nada deles é convertido nem copiado. E ele exporta um modelo do cache para glTF, para conferir no Blender. Ele nunca escreve na instalação, não desenha nada e só existe no build de desenvolvimento: o jogador recebe os assets já convertidos ([ADR 0041](../adr/0041-assets-por-conta-do-dev.md)). Dos outros arquivos, ele só olha o nome, o tamanho e a data, sem abrir nada. Os outros arquivos dos mapas, a conversão das tabelas e a cópia dos áudios chegam nas fatias deles.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `muimport_formats` | Ferramentas do jogo | as leituras dos arquivos originais, sem converter nada (`Formats`); liga só o `Nexum::Core` e, por dentro, a `libjpeg-turbo` |
| `muimport_output` | Ferramentas do jogo | o que a engine escreve e lê, sem nada do MU (`Output`): a pasta do cache, as normais aproximadas e o glTF; liga o `Nexum::Assets`, o `Nexum::Core` e o `Nexum::Platform` e, por dentro, o `Nexum::Animation`, que dá a pose de uma chave |
| `muimport_tool` | Ferramentas do jogo | a conversão (`Convert`), o relatório (`Report`) e os comandos (`App`); liga as duas anteriores e o `MuOnline`, pelas marcas dos materiais, pelos nomes do cache e pelas regras de andar |
| `muimport` | Ferramentas do jogo | o programa (`Private/App/Main.cpp`) |
| `muimport_tests`, `muimport_gltf_tests`, `muimport_link_tests` e `muimport_allocation_tests` | Ferramentas do jogo | os testes |
| `muimport_real_data_tests` | Ferramentas do jogo | o teste dos arquivos reais, só no computador do dev |
| `muimport_model`, `muimport_ozj`, `muimport_ozt`, `muimport_ozb`, `muimport_att`, `muimport_map`, `muimport_tables` e `muimport_audio` | Ferramentas do jogo | os alvos de fuzzing das oito leituras dos arquivos originais |

Pasta `Games/MuOnline/Tools/MuImport/`, só dentro do bloco `if(NEXUM_AUTHORING)` do `CMakeLists.txt` principal. Os cabeçalhos públicos ficam em `Public/MuImport/`, nas mesmas áreas de `Private/`:

```
Formats/Crypto      a cifra de mapa e a BUX
Formats/Model       a abertura do .bmd e a leitura do corpo
Formats/Texture     as leituras do .OZJ e do .OZT e o marcador MUX
Formats/Height      a leitura do TerrainHeight.OZB e o modo de cada pasta
Formats/Attributes  a leitura do EncTerrain{M}.att
Formats/Ground      a leitura do EncTerrain{N}.map
Formats/Table       os perfis das tabelas, o checksum e a conferência
Formats/Audio       a identificação do WAV, do MP3 e do Ogg pelo cabeçalho
Convert             do formato do MU para os dados da engine, um arquivo inteiro por vez
Output              a pasta do cache, as normais aproximadas e o glTF
Report              o resumo e o relatório completo
App                 as opções, a instalação, os nomes do cache, o hash das pastas de áudio e os comandos
Text                o texto comum das mensagens de todas as áreas, só um cabeçalho
```

`Formats` e `Output` não se conhecem: só o `Convert` e o `App` juntam os dois.

O texto que as mensagens de todas as áreas escrevem igual fica num cabeçalho só, o `Text/MessageText.hpp`: o "um / vários" (`Counted`), a quantidade de bytes (`BytesText`) e o hexadecimal (`HexText` e `BytesHexText`). Ele não usa nada das áreas, por isso o `Formats`, o `Output`, o `Report` e o `App` o usam sem se conhecerem. O que só as leituras usam fica em `Private/Formats/`: o byte e o inteiro numa posição, no `ByteAt.hpp`, e os dois textos que as leituras dos atributos e do chão dividem, no `MapFileText.hpp`: a célula, "(x, y)", e o número do mapa que não é o da pasta. Um código novo usa os deles, em vez de escrever os seus.

## Conceitos

### Os comandos

| Comando | O que faz |
|---|---|
| `muimport check --data PASTA` | lê, confere e converte cada arquivo, como o `import`, e mostra o tamanho que o cache teria, sem gravar nada |
| `muimport import --data PASTA --cache PASTA` | converte para o cache, grava cada resultado, o índice e o relatório |
| `muimport export --cache PASTA --model NOME [--textures PASTA]... --out ARQUIVO` | grava o `.glb` de um modelo, lendo só o cache |

**Os códigos de saída** (`App/Commands.hpp`):

- **0:** o comando terminou, e nenhum arquivo falhou. Uma tabela diferente do perfil dela e um áudio com aviso não são falhas.
- **1:** algum arquivo falhou (inclusive um modelo `0x0E`, uma altura, os atributos ou o chão de um mapa), o comando não terminou ou a instalação mudou durante ele. No `export`: o cache não tem o modelo, ou o modelo ou uma textura do cache não abre ou é inválido.
- **2:** a linha de comando está errada: um comando ou uma opção desconhecida, uma instalação que não é pasta ou um cache que é a instalação, fica dentro dela ou a contém. No `export`: um cache que não existe, um nome que não forma um caminho do cache ou um `.glb` que ficaria dentro do cache.

A saída nunca mostra a pasta da instalação: os caminhos são sempre relativos a ela, e as mensagens do sistema não a citam.

### A instalação

- **A lista** (`App/Installation.hpp`) é ordenada pelos bytes dos caminhos e não segue nenhum link, de pasta ou de arquivo, nem as junções do Windows: eles vão para a lista do que não foi seguido. Assim, o importador nunca lê fora da pasta da instalação.
- **O que é aberto,** sem diferenciar maiúsculas (`SourceKindOf`, em `App/CacheNames.hpp`): os `.bmd`, que são tabelas de dados no caminho de um perfil e modelos em qualquer outro; os `.ozj` e os `.ozt`; só o `World{N}/TerrainHeight.OZB` logo abaixo da pasta de dados, e nenhum outro `.ozb`; só o `World{N}/EncTerrain{M}.att` logo abaixo dela, e nenhum outro `.att` (`AttributeFileNumbersOf`); só o `World{N}/EncTerrain{N}.map` logo abaixo dela, com o número do arquivo igual ao da pasta, e nenhum outro `.map` (`GroundFileNumberOf`); os `.cws`; e os `.wav`, `.mp3` e `.ogg`, em qualquer pasta. O resto fica fechado e é só contado por extensão, inclusive todo arquivo de texto. Cada arquivo aberto tem no máximo 128 MiB, conferidos antes de qualquer byte ser lido.
- **O número de um caminho** segue uma regra só, nas pastas `World{N}`, no `EncTerrain{M}` e nos minimapas (`TakePathNumber`, em `Formats/PathNumber.hpp`): em decimal, como o jogo o escreve, sem zero na frente e que caiba em 32 bits. As pastas e os `EncTerrain` contam a partir de 1.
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

### A leitura das alturas

O `ReadHeightFile` (`Formats/Height/HeightFile.hpp`) lê o `TerrainHeight.OZB`, com uma altura para cada célula de um mapa de 256 × 256. A pasta decide como ele é lido (`HeightModeOfFolder`), e nunca o cabeçalho:

| Pasta | Cada célula | Tamanho mínimo |
|---|---|---|
| `World43`, `World64` e `World67` | 24 bits: 3 bytes a partir do byte 58, o mais alto primeiro, menos 500 | 196.666 bytes |
| `World56` (o mapa 55) | 8 bits: 1 byte a partir do byte 1.084, × 3,0 | 66.620 bytes |
| qualquer outra `World{N}` | 8 bits: 1 byte a partir do byte 1.084, × 1,5 | 66.620 bytes |

As alturas ficam linha por linha a partir de y = 0, a primeira linha do arquivo, sem inverter. Um arquivo menor que o tamanho do modo é recusado e conta como falha, também no de 24 bits, que o original não confere. São avisos, nesta ordem: os bytes que sobram, o cabeçalho que não é o de um BMP com os bits do modo e a grade com um valor só.

### A leitura dos atributos

O `ReadAttributeFile` (`Formats/Attributes/AttributeFile.hpp`) lê o `World{N}/EncTerrain{M}.att`, com um atributo para cada célula de um mapa de 256 × 256. Ele recebe os dois números, que os comandos tiram do caminho (`AttributeFileNumbersOf`), e não diz o que um atributo significa. O M costuma ser o N. As variantes de estado de alguns mapas têm outro, e só quatro delas o jogo abre: a `312`, a `351`, a `352` e a `401`, cada uma na pasta do seu mapa.

- **A ordem:** o tamanho; a cifra de mapa e depois a BUX contínua, as duas no arquivo inteiro (`Formats/Crypto`); o cabeçalho; e as células, linha por linha a partir de y = 0: a célula (x, y) é a de índice `y × 256 + x`.
- **O tamanho decide os bytes de cada célula:** 65.540 bytes, com 1 por célula, ou 131.076, com 2. Só o byte baixo é o atributo.
- **As recusas,** que contam como falha, cada uma com o motivo: outro tamanho; a versão do cabeçalho diferente de 0; a largura ou a altura, menos 1, diferente de 255; e um byte baixo de 128 para cima, com a primeira célula que o tem.
- **Os avisos,** nesta ordem: quantas células têm o byte alto diferente de 0; o número do mapa no cabeçalho diferente do N da pasta; e, nas pastas 1 a 5, a célula de controle com outro valor, comparada inteira, com o byte alto. Nos dois últimos, o aviso termina com o que o original faz: ele fecha num arquivo que abre (o `EncTerrain{N}` da pasta e as quatro variantes), e nunca abre qualquer outro. Numa variante, o original só compara o número do mapa ao carregar o mapa, e não quando um evento troca a grade. Aqui os dois só avisam, como a central recomenda.

### A leitura do chão

O `ReadGroundFile` (`Formats/Ground/GroundFile.hpp`) lê o `World{N}/EncTerrain{N}.map`, que diz o que cobre cada célula de um mapa de 256 × 256. Ele recebe os bytes e o N da pasta, e não diz que imagem é um número nem conhece o formato do cache.

- **O arquivo** tem sempre 196.610 bytes, todos sob a cifra de mapa (`Formats/Crypto`), sem a BUX dos atributos: a versão, o número do mapa e três partes com 1 byte por célula, linha por linha a partir de y = 0:

  | Parte | Começa no byte | O que diz |
  |---|---|---|
  | a camada de baixo | 2 | o número da textura, de 0 a 29 |
  | a camada de cima | 65.538 | o número da textura, ou 255, nenhuma |
  | a mistura | 131.074 | quanto a de cima cobre no **canto** (x, y) da célula: de 0, nada, a 255, tudo |

- **As recusas,** que contam como falha, cada uma com o motivo, nesta ordem: outro tamanho, conferido antes de decifrar e de pedir memória, e que o original não confere; e o número do mapa diferente do N da pasta, em que o original fecha. Um arquivo sem a cifra, ou com a BUX por baixo, cai nesta segunda.
- **Os avisos,** nesta ordem: a versão diferente de 0; as células da camada de baixo com um número acima de 29, também o 255; e as da camada de cima com um número acima de 29 que não é o 255. Os dois últimos dizem quantas células são e a primeira delas. O original não confere nada disso, e a leitura entrega cada número como ele está no arquivo.

### A conferência das tabelas

- **O perfil vem do caminho** (`TableIdentityOf`, em `Formats/Table/TableProfile.hpp`). São 31: as 21 tabelas que o jogo abre, o caminho da câmera do login (`World74/CWScript74.cws`) e 9 formatos antigos. Dezesseis têm um arquivo por idioma (`Eng`, `Por` e `Spn`), com o mesmo idioma na pasta e no nome, e o `MasterSkillTooltip` só existe em `Eng`. O [plano da fatia 7](../../specs/0007-fim-do-m1/plan.md#as-tabelas-no-muimport) tem o quadro com o caminho, o tamanho, a cifra e o checksum de cada um.
- **A conferência** (`CheckTable`, em `Formats/Table/TableCheck.hpp`): primeiro o tamanho, com as quantidades de que ele depende, em 64 bits e contra os bytes que restam, sem pedir memória por elas. Depois, nos 14 perfis que o têm, o checksum gravado nos 4 bytes finais contra o calculado sobre os bytes ainda cifrados. A BUX, a cifra das tabelas, só é desfeita numa cópia pequena, onde uma quantidade ou um tamanho está cifrado. Os textos não são lidos ([TD-0070](../TECH_DEBT.md)). Um arquivo sem nenhum byte nunca é igual ao perfil, também no `QuestWords` e no `ServerList`, que não têm cabeçalho, e um `movereq` com a contagem 0 é uma diferença, como a central recomenda.
- **Uma diferença é um aviso** com o motivo, nunca uma falha (decisão 3 da fatia 7), porque as tabelas ainda não são convertidas. Depois de uma diferença no tamanho, o checksum não é conferido, e o aviso diz isso. No `Filter`, o aviso do checksum diz que a chave não vem do código do jogo: a central a achou testando todas.
- **Sem perfil:** um `.bmd` é um modelo ou "outro conteúdo", e todo `.cws` que não é o do mapa 74 é "outro conteúdo".

### A identificação dos áudios

O `IdentifyAudio` (`Formats/Audio/AudioFile.hpp`) dá o tipo pelo conteúdo, nunca pela extensão, só com o cabeçalho. Nada é decodificado, e nenhuma biblioteca lê o arquivo ([TD-0071](../TECH_DEBT.md)):

| Tipo | Como é reconhecido | Os números |
|---|---|---|
| WAV de PCM, WAV de ADPCM ou outro WAV | `RIFF` e `WAVE`, e os pedaços até o `fmt ` e o `data`, no máximo 1.000. O formato 1, e o `0xFFFE` com o subformato PCM, é PCM; o 2 e o `0x11` são ADPCM | os canais, a taxa, o formato e os bits por amostra |
| MP3 | depois da etiqueta ID3v2, se houver, o primeiro quadro MPEG-1 ou MPEG-2 nos primeiros 64 KiB, com um segundo cabeçalho válido onde ele termina | os canais, a taxa, a versão e a camada |
| Ogg Vorbis ou outro Ogg | `OggS`, e a identificação do Vorbis no primeiro pacote da primeira página | os canais e a taxa, só no Vorbis |
| desconhecido | nenhum dos anteriores | nenhum |

- **Os avisos:** outro WAV, outro Ogg, o tipo desconhecido, o cabeçalho cortado e o conteúdo que é de outra extensão. As amostras cortadas e os bytes a mais no fim não dão aviso, porque nada depois do cabeçalho é conferido.
- **O hash de cada pasta com áudios** logo abaixo da pasta de dados (`AudioFoldersOf`, em `App/AudioFolders.hpp`): o SHA-256 de um texto com uma linha por áudio, com `data/`, o caminho em minúsculas, um TAB, o SHA-256 do arquivo e o fim de linha LF, na ordem dos bytes do caminho. Ele diz se os áudios são os da cópia que a central mediu, e nenhuma outra instalação precisa dar o mesmo.

### A conversão

- **O modelo** (`Convert/ModelConversion.hpp`): cada vértice guarda o osso da posição e o da normal, e cada combinação de vértice, normal e UV vira um vértice só, na ordem em que aparece. U, V e a ordem dos cantos não mudam. Cada chave guarda a posição, o quaternion (`Rz × Ry × Rx`) e os ângulos de Euler, e as ações sem chaves continuam na lista. Há um material por malha, com as marcas lidas do nome da textura ([MU: Assets](mu-assets.md)). As contas usam `double` e só viram `float` na hora de gravar.
- **Os nomes com bytes fora do ASCII,** como os nomes de ossos em coreano (CP949) de alguns modelos reais, ficam guardados sem perda: cada um desses bytes vira `%XX`, um `%` do próprio nome vira `%25`, e o relatório avisa. A conversão para UTF-8 é a [P-0029](../PROPOSALS.md).
- **A pose de uma chave** põe cada osso, vértice e normal no lugar numa chave exata. Desde a fatia 4, ela fica no `Engine/Animation` (`Nexum/Animation/KeyPose.hpp`), de onde o glTF a usa. Com ela, o `Output/ApproximateNormals.hpp` conta os **cantos com a normal aproximada**: aqueles em que o giro entre o osso do vértice e o da normal muda mais de 0,1° em alguma chave. O glTF dá a cada vértice um osso só, então a normal desses cantos só fica exata na pose de referência. O `import` e o `export` dizem quantos são.
- **As alturas** (`Convert/HeightConversion.hpp`) viram uma grade `.nxheight` de 256 × 256 do [Assets](assets.md), já com o fator do modo. O tamanho de uma célula e a altura especial ficam com o jogo.
- **Os atributos** (`Convert/AttributeConversion.hpp`) viram uma grade `.nxcells` de 256 × 256 do [Assets](assets.md), com um byte por célula, também quando o arquivo original tem 2. O que cada atributo significa fica com o jogo; a conversão só usa as duas regras de andar dele, para as contagens do índice (`CountAttributes`).
- **O chão** (`Convert/GroundConversion.hpp`) vira uma grade `.nxtiles` de 256 × 256 do [Assets](assets.md), com as três partes na mesma ordem e sem mudar nenhum número: o 255 da camada de cima é "nenhuma" nos dois lados. Que imagem é um número fica com o jogo. A conversão só usa uma regra do original, para uma das contagens do índice (`CountGround`): quando as duas texturas de uma célula aparecem juntas.
- **A versão da conversão** (`Convert/ConversionVersion.hpp`) é uma só para tudo. Quando ela muda, a importação seguinte refaz tudo. É a `3` desde a fatia 10, porque o índice guarda os avisos, e o dos atributos que o jogo nunca abre mudou ([P-0064](../PROPOSALS.md)). A `2` veio na fatia 7, quando as tabelas passaram de "outro conteúdo" a "conferido" ([ADR 0052](../adr/0052-grade-de-alturas-e-valores-novos-do-indice.md)).

### O cache

- **Os nomes** (`App/CacheNames.hpp`): `models/<caminho>.nxmodel` para um modelo, `textures/<caminho>.jpg.ktx2` ou `textures/<caminho>.tga.ktx2` para uma textura, `heights/<caminho>.nxheight` para as alturas de um mapa, em qualquer modo, `attributes/world{N}/terrain{M}.nxcells` para os atributos, só com os dois números do caminho, e `ground/world{N}.nxtiles` para o chão, só com o número dele. O `<caminho>` é o da fonte sem a extensão, com as letras ASCII minúsculas, como no VFS de destino. Dois arquivos que dariam o mesmo nome no cache são recusados, com os dois caminhos. Desde a fatia 4, a regra do lado do cache (as pastas, as terminações e as letras minúsculas) fica no [MU: Assets](mu-assets.md) (`Mu/Assets/CacheNames.hpp`), para o importador e o jogo usarem a mesma; o `muimport` só diz qual arquivo original dá cada nome, e a terminação `.jpg` ou `.tga` de cada textura é a extensão que os modelos pedem.
- **O que só é conferido** não tem nome no cache: uma tabela com perfil e um áudio ficam no índice com a situação "conferido", sem resultado, com os avisos nas mensagens e estes números nas contagens:
  - **uma tabela:** `checksum` (o gravado) e `records` (os registros ou os textos), cada um onde o perfil o tem;
  - **um áudio:** `audio kind` (1 WAV de PCM, 2 WAV de ADPCM, 3 outro WAV, 4 MP3, 5 Ogg Vorbis, 6 outro Ogg e 7 desconhecido), `channels`, `samples per second`, `bits per sample`, `format of the WAV`, `layer of the MPEG audio` e `version of the MPEG audio`, cada um só quando o cabeçalho o tem.

  Das que são convertidas, a entrada de uma altura guarda a contagem `bits` (8 ou 24), e a dos atributos de um mapa, três: `bytes per cell` (1 ou 2, os do arquivo original), `client walks` e `server walks`, quantas células a regra do cliente e a do servidor deixam andar. As duas regras são do [MU: World](mu-world.md), e quem conta é a grade do kit ([Kit: Grid](kit-grid.md)).

  A entrada do chão de um mapa guarda uma contagem para cada textura que ele usa, com quantas células a têm: `lower texture 000` é a textura 0 na camada de baixo, `upper texture 013`, a 13 na de cima, e `upper texture 255`, as células sem textura em cima. O número tem sempre três algarismos, para a ordem dos nomes ser a dos números. A última contagem é `mixed cells`: as células em que o original desenha a de cima sobre a de baixo. São as que têm uma textura em cima, que cobre alguma coisa em pelo menos um dos quatro cantos, mas não tudo nos quatro. A última coluna e a última linha não entram, porque não são desenhadas. A regra é a do jogo, num lugar só (`SurfaceOf`, da [MU: Ground](mu-ground.md)), como a de andar na contagem dos atributos.
- **O reaproveitamento:** um arquivo é refeito quando o SHA-256 dele, a versão da conversão, a existência ou o tamanho do resultado mudam, e também quando o cabeçalho do resultado diz outra fonte ou outra versão da conversão. O cabeçalho é lido com só algumas centenas de bytes, pelo `ParseModelOrigin`, pelo `ParseTextureOrigin`, pelo `ParseHeightFieldOrigin`, pelo `ParseCellFieldOrigin` e pelo `ParseTileFieldOrigin` do [Assets](assets.md). Ele pega o resultado que uma importação interrompida regravou com o mesmo tamanho, sob o índice anterior (achado da revisão da fatia 3). As mensagens e as contagens ficam no índice, então o relatório continua completo quando o arquivo não é refeito. A segunda importação da mesma instalação não regrava nenhum resultado; o índice e o relatório são gravados de novo, iguais. Mesmo assim ela leva minutos, porque lê cada arquivo inteiro de novo para calcular o SHA-256.
- **A segurança** (`Output/CacheFolder.hpp`): o cache não pode ser a instalação, ficar dentro dela nem contê-la, depois de resolver os links e sem diferenciar maiúsculas. O importador só apaga os resultados que o índice anterior aponta. Antes de ler, gravar ou apagar um resultado, ele resolve a pasta do resultado, que tem de ficar dentro do cache, e nunca segue um link no lugar do próprio resultado. Um índice anterior inválido para a importação antes de qualquer mudança.
- **A ordem da gravação:** primeiro os resultados, depois o índice, num arquivo próprio (`cache.nxindex.new`) que toma o lugar do anterior, e por último o relatório. Uma importação interrompida deixa o índice anterior inteiro e é refeita na próxima vez.

### O relatório

O `check` e o `import` mostram um resumo no terminal, e o `import` grava o relatório completo em `import-report.txt`, no cache (`Report/ImportReport.hpp`). Ele mostra, por extensão e no total, quantos arquivos foram convertidos, reaproveitados, conferidos, eram outro conteúdo, foram recusados como no original ou falharam; cada recusa, falha e aviso com o arquivo, inclusive os dos reaproveitados; os arquivos não abertos, por extensão; e as contagens que a central mediu nos arquivos reais, que cada modelo guarda no índice (`Convert/ModelCounts.hpp`). A mesma importação dá o mesmo relatório, byte a byte: ele não tem hora nem a impressão da instalação.

Os dois textos têm mais cinco partes, antes do tamanho do cache, nesta ordem: três desde a fatia 7, a dos atributos desde a fatia 8 e a do chão desde a fatia 10.

- **as alturas:** as convertidas, as reaproveitadas e as que falharam, por modo; os arquivos de 8 e de 24 bits; e os avisos de cada arquivo;
- **os atributos dos mapas:** as grades convertidas, as reaproveitadas e as que falharam, com 1 e com 2 bytes por célula. O tamanho do arquivo diz os bytes por célula, então um arquivo que falhou também entra por eles; um de outro tamanho, ou que não foi lido, sai como `not known`. O resumo mostra só esses totais. O relatório completo mostra também uma linha por mapa, na ordem dos números da pasta e do arquivo, com o que aconteceu com ele, os bytes por célula, quantas células o cliente anda (`client walks`), quantas o servidor deixa (`server walks`) e quantas só o cliente anda (`only the client walks`, a diferença, calculada só no relatório), e os avisos de cada arquivo. Um mapa que falhou, ou reaproveitado de um cache de antes das contagens de andar, sai sem elas: a versão da conversão não mudou ([ADR 0054](../adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md)), e só um cache novo as traz para ele;
- **o chão dos mapas:** as grades convertidas, as reaproveitadas e as que falharam. O resumo mostra só esses totais. O relatório completo mostra também cada mapa, na ordem do número da pasta: o que aconteceu com ele, em quantas células as duas texturas se misturam (`the two textures mix in`) e, numa linha para cada camada, quantas células têm cada textura; e os avisos de cada arquivo. Um mapa que falhou sai sem as contagens;
- **as tabelas:** quantas são iguais ao perfil, têm diferenças ou falharam; os perfis e idiomas sem arquivo, menos os minimapas; e os `.bmd` e `.cws` sem perfil que não são modelos. O resumo mostra só as contagens, e o relatório completo lista cada tabela, com o tamanho, as quantidades, os dois checksums e "the same as its profile" ou cada diferença;
- **os áudios:** quantos de cada tipo, por canais e por taxa, os avisos de cada arquivo e o hash de cada pasta.

No código, cada parte tem o seu arquivo em `Private/Report/`: os arquivos e as mensagens (`FilesPart`), as contagens dos modelos (`CountsPart`), as alturas (`HeightsPart`), os atributos (`AttributesPart`), o chão (`GroundPart`), as tabelas (`TablesPart`) e os áudios (`AudioPart`). O `ReportText` tem o que elas escrevem igual, inclusive as contagens de convertidas, reaproveitadas e falhas das alturas, dos atributos e do chão (`ConversionOutcomes`), o que aconteceu com um arquivo (`EndText`) e a busca de uma contagem do índice pelo nome (`CountOf`). O `MapFiles` tem o que as partes dos atributos e do chão fazem igual: achar os arquivos dos mapas pelo número do caminho, pô-los nessa ordem e juntar os avisos. E o `ImportReport.cpp` só põe as partes na ordem dos três textos. Uma parte que guarda contagens próprias no índice também diz quais são, para o `CountsPart` não as somar às dos modelos.

**A exceção das tabelas:** o relatório de um arquivo reaproveitado sai do que o índice guardou dele, menos o de uma tabela. O índice não guarda o checksum calculado nem as quantidades do cabeçalho, então toda importação confere de novo os bytes de cada tabela, também a reaproveitada (`InstallationCheck::tables`; escolha do dono na T17 da fatia 7).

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

O `CAMINHO_DA_PASTA` é a pasta `Data` de uma instalação do jogo. O caminho nunca entra num arquivo do projeto, e nada dessa pasta entra no repositório. O [guia de desenvolvimento](../setup/DEV.md#o-importador-muimport) tem os detalhes. Nos arquivos reais medidos na fatia 7 (14.003 arquivos abertos), com o build de desenvolvimento, o `check` levou 6 min 54 s, a primeira importação, 7 min 23 s, e a segunda, 4 min 3 s; o cache ocupou 1,11 GiB. Na fatia 8, com as 59 grades de atributos a mais (14.062 arquivos abertos), a importação por cima desse cache levou 3 min 48 s, e a seguinte, 3 min 24 s. Na fatia 10, com os 49 mapas do chão a mais (14.111 arquivos abertos), a que refez tudo levou 6 min 35 s, e a seguinte, 2 min 30 s; o cache ocupa 1,13 GiB. Para ver um modelo do cache animando, com as texturas, use o visualizador do `MuClient` ([MU: Viewer](mu-viewer.md)).

## Fontes da central

Todas com a base do cliente `c405ae907`, como nos planos da [fatia 3](../../specs/0003-importador/plan.md#fontes-da-central-usadas), da [fatia 4](../../specs/0004-visualizador/plan.md#fontes-da-central-usadas), da [fatia 7](../../specs/0007-fim-do-m1/plan.md#fontes-da-central-usadas), da [fatia 8](../../specs/0008-mapa-em-2d/plan.md#fontes-da-central-usadas) e da [fatia 10](../../specs/0010-chao-em-3d/plan.md#fontes-da-central-usadas):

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
| Ler as alturas dos mapas, no modo de cada pasta | `docs/specs/formatos/heightmap-ozb.md` ("Visão geral", "Estrutura", "Leitura passo a passo" e os vetores) e `knowledge/formatos/2026-12-01-heightmap-ozb.md` ("Quem escolhe o modo" e "Pasta de cada mapa") |
| Ler os atributos dos mapas: a cifra, a BUX (o Xor3), o cabeçalho, os dois tamanhos e as células de controle | `docs/specs/formatos/atributos-de-terreno-att.md` ("Visão geral", "Estrutura", "Leitura passo a passo", "Sentinelas" e §4) e `knowledge/formatos/2026-11-22-arquivo-encterrain-att.md` |
| Quais arquivos de atributos o jogo abre | `docs/specs/formatos/atributos-de-terreno-att.md` ("Visão geral", "Quem abre cada variante") e `knowledge/formatos/2026-11-22-arquivo-encterrain-att.md` ("Quais arquivos o cliente abre") |
| Ler o chão dos mapas: o tamanho, a cifra, o cabeçalho, as três partes e o que o original faz com um arquivo errado | `docs/specs/formatos/chao-do-mapa-map.md` ("Visão geral", §1, §2 e o vetor da §11.1), `docs/specs/formatos/atributos-de-terreno-att.md` (§4.1) e `knowledge/formatos/2026-12-27-chao-de-lorencia-map-e-desenho.md` ("Arquivo") |
| Quando as duas texturas de uma célula aparecem juntas, para a contagem, e a última coluna e a última linha fora do desenho | `docs/specs/formatos/chao-do-mapa-map.md` (§3 e §9) |
| As duas regras de andar das contagens | as do [MU: World](mu-world.md#fontes-da-central) |
| Os perfis das tabelas, a BUX e o checksum | `docs/specs/formatos/tabelas-de-dados.md` ("Visão geral", "Estrutura", "Formatos antigos", "Leitura passo a passo" e "Criptografia e ofuscação", com os vetores) e `knowledge/formatos/2026-12-01-tabelas-de-dados.md` (2.1, 2.3 e A.4; também com a base `b53c704c6` do OpenMU) |
| O hash de cada pasta de áudio | `docs/specs/audio/sons-e-musicas.md` ("Vetores dos áudios") |

As regras que a central não descreve, como os limites do decodificador do JPEG, são do próprio Nexum e estão no report da fatia 3. Os cabeçalhos dos áudios e o do BMP das alturas seguem as normas públicas de cada formato, listadas no plano da fatia 7.

## Invariantes relevantes

- **INV-02 e INV-19:** fica em `Games/MuOnline/Tools/`, só no build de desenvolvimento, e nenhuma camada depende dele.
- **INV-08:** é o único programa que abre os arquivos originais, e só os da lista de [A instalação](#a-instalação).
- **INV-10:** a `libjpeg-turbo` só aparece em `Private/Formats/Texture/`, e a `cgltf` só nos testes.
- **INV-12:** cada leitura confere os limites antes de pedir memória, e as oito passam por fuzzing.
- **INV-14:** as exceções seriam permitidas numa ferramenta, mas o `muimport` usa erros por valor, como a engine.
- **INV-16:** cada comportamento do original vem das fontes acima, sem nada do código do MuMain.
- **INV-17:** nenhum arquivo original entra no repositório. As sementes do fuzzing e os arquivos dos testes são de conteúdo próprio, escritos pelos testes (como `Tests/SyntheticModel.hpp`, `Tests/JpegWriter.hpp`, `Tests/KnowledgeCenterHeights.hpp`, `Tests/KnowledgeCenterAttributes.hpp`, `Tests/KnowledgeCenterGround.hpp`, `Tests/TableFiles.hpp` e `Tests/AudioFiles.hpp`). O teste dos arquivos reais guarda só os números que a central mediu.

## Testes

Em `Games/MuOnline/Tools/MuImport/Tests/`. Os testes que gravam arquivos criam as instalações e os caches na pasta de build dos testes, em `muimport_test_output/`, de qualquer pasta de onde o programa rode.

- **`muimport_tests`:** a cifra com os vetores da central (`MapCipherTest.cpp`), a abertura e o corpo do modelo, com o modelo sintético da central (`ModelFileTest.cpp` e `SourceModelTest.cpp`), as marcas e os nomes (`MaterialTagReadingTest.cpp` e `NameEscapingTest.cpp`), a conversão e as contagens (`ModelConversionTest.cpp`, que põe o modelo sintético na pose do `Engine/Animation`, `ModelCountsTest.cpp` e `FileConversionTest.cpp`), as normais aproximadas (`ApproximateNormalsTest.cpp`), as texturas (`TgaTextureTest.cpp`, `JpegTextureTest.cpp` e `TextureConversionTest.cpp`), as alturas, com os dois arquivos sintéticos da central (`HeightFileTest.cpp` e `HeightConversionTest.cpp`), os atributos dos mapas, também com os dois arquivos sintéticos da central (`AttributeFileTest.cpp` e `AttributeConversionTest.cpp`), o chão deles, com o arquivo sintético da central, em claro e cifrado (`GroundFileTest.cpp`, `[0010-CA-10]`, e `GroundConversionTest.cpp`, `[0010-CA-12]`), as tabelas, com os vetores da central e um arquivo de cada perfil (`BuxTest.cpp`, `TableChecksumTest.cpp`, `TableProfileTest.cpp`, `TableCheckTest.cpp` e `TableQuantityTest.cpp`), os áudios (`WavFileTest.cpp`, `Mp3FileTest.cpp`, `OggFileTest.cpp`, `AudioFileTest.cpp` e `AudioFoldersTest.cpp`), a linha de comando, a instalação, a impressão, os nomes, o número de um caminho, a pasta do cache, o `check` e o `import` (`OptionsTest.cpp`, `InstallationTest.cpp`, `InstallationFingerprintTest.cpp`, `CacheNamesTest.cpp`, `PathNumberTest.cpp`, `CacheFolderTest.cpp`, `InstallationCheckTest.cpp` e `InstallationImportTest.cpp`), o relatório (`ImportReportTest.cpp`), o texto comum das mensagens (`MessageTextTest.cpp`) e os códigos de saída (`CommandsTest.cpp`). As junções do Windows são testadas aqui.
- **`muimport_gltf_tests`:** o `.glb` lido pela `cgltf`, que o valida, com os valores da central nos eixos do glTF e, em cada chave de cada clipe, os ossos onde a pose do `Engine/Animation` os põe (`GltfExportTest.cpp`), e o comando `export` (`ModelExportTest.cpp`).
- **`muimport_link_tests`:** os links simbólicos na instalação e no lugar de um resultado (`InstallationLinkTest.cpp` e `CacheLinkTest.cpp`). Num Windows em que a conta não pode criar links simbólicos, o programa diz que pulou, e o CTest o conta como pulado, nunca como aprovado.
- **`muimport_allocation_tests`:** a leitura do corpo do modelo e das duas texturas sem pedir memória antes de conferir as contagens e o tamanho, com o contador de memória.
- **`muimport_real_data_tests`** (`RealDataTest.cpp`, `[0007-CA-11]`, `[0008-CA-19]` e `[0010-CA-12]`): as alturas, os atributos e o chão dos mapas, as tabelas e os áudios de uma instalação de verdade contra os números que a central mediu; e o chão importado duas vezes, para um cache do próprio teste, que ele apaga no fim. Só roda com a variável `NEXUM_REAL_DATA`; sem ela, como no `verify` e na CI, o CTest o conta como pulado, nunca como aprovado. Como rodar está no [guia de desenvolvimento](../setup/DEV.md#o-teste-dos-arquivos-reais).
- **O fuzzing:** um alvo por leitura. Todos, menos o `muimport_map`, que terá a hora dele na fatia 10, rodaram 1 hora sem falha na fatia 8, que mudou as leituras antigas e trouxe a dos atributos ([como pedir](../setup/DEV.md#a-hora-de-fuzzing)):
  - `ModelFuzzTest.cpp` abre, lê, converte, grava e lê de novo cada modelo, que tem de voltar igual, e também exporta o glTF. `TgaTextureFuzzTest.cpp` e `JpegTextureFuzzTest.cpp` fazem o mesmo com as texturas (`TextureFuzzChecks.hpp`), e `HeightFuzzTest.cpp`, com as alturas, nos três modos;
  - `TableFuzzTest.cpp` confere quaisquer bytes nos 31 perfis, e `AudioFuzzTest.cpp` os identifica: cada um confere o que o cabeçalho da leitura promete;
  - `AttributeFuzzTest.cpp` lê quaisquer bytes em caminhos que o jogo abre e que ele nunca abre, em pastas com e sem célula de controle, e compara o que foi aceito e cada célula com uma conta à parte. Cada leitura aceita também é convertida, gravada como a grade de células e lida de novo, e tem de voltar igual, com as contagens de andar iguais às da conta à parte;
  - `GroundFuzzTest.cpp` lê o chão. Como só um tamanho passa da primeira conferência, uma entrada de outro tamanho é recusada e depois espalhada por um arquivo inteiro, que é cifrado e lido: assim, uma semente de poucos bytes chega a todas as partes. Cada byte das três, cada motivo e cada aviso é comparado com uma conta à parte. Cada leitura aceita também é convertida, gravada como a grade do chão e lida de novo, e tem de voltar igual, com as contagens iguais às da conta à parte.

  As sementes ficam em `FuzzSeeds/Model`, `FuzzSeeds/TgaTexture`, `FuzzSeeds/JpegTexture`, `FuzzSeeds/Height`, `FuzzSeeds/Attributes`, `FuzzSeeds/Ground`, `FuzzSeeds/Table` e `FuzzSeeds/Audio`.

Os modelos e as texturas reais e as ferramentas da Khronos foram conferidos à mão, e os números estão no report da fatia 3.

## Itens provisórios

- [TD-0013](../TECH_DEBT.md): no Windows, os argumentos chegam na página de código do sistema; um nome com letras fora dela, como os nomes em coreano, não é achado pelo `export`.
- [TD-0042](../TECH_DEBT.md): as texturas sem compressão nem mipmaps, até o M3.
- [TD-0045](../TECH_DEBT.md): um arquivo por vez, num núcleo só, medido no build sem otimização.
- [TD-0046](../TECH_DEBT.md): o `export` só procura as texturas nas pastas pedidas.
- [TD-0070](../TECH_DEBT.md): as tabelas só conferidas, sem os textos, até a conversão de cada uma (M5).
- [TD-0071](../TECH_DEBT.md): os áudios só identificados pelo cabeçalho, sem o teste até o fim nem a cópia (M7).
- [P-0029](../PROPOSALS.md): os nomes em UTF-8, convertidos de CP949, em vez do `%XX`.
