# Módulo: Assets

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

Os formatos do cache, que só a engine define: o modelo (`.nxmodel`), a textura (`.ktx2`), a grade de alturas (`.nxheight`), a grade de células (`.nxcells`), a grade do chão (`.nxtiles`) e o índice do cache (`cache.nxindex`), com a escrita e a leitura de cada um ([ADR 0044](../adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md), [ADR 0052](../adr/0052-grade-de-alturas-e-valores-novos-do-indice.md), [ADR 0054](../adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md) e [ADR 0058](../adr/0058-grade-do-chao-e-versao-3-da-conversao.md)). A leitura confere o arquivo inteiro antes de devolver qualquer coisa. Cada recusa tem o motivo exato, e nenhuma pede mais memória do que os bytes que restam podem conter. O módulo não sabe o que é MU nem conhece os formatos originais. Quem converte os originais é o [muimport](muimport.md). Desde a fatia 4, o módulo também tem o VFS (`Vfs.hpp`), que acha um arquivo pelo nome nas fontes que recebe. Ele nunca abre um arquivo, não usa threads e não fala com a placa: quem faz isso, a fonte de uma pasta e a carga de um modelo, é o [AssetLoading](asset-loading.md), que fica acima dele desde a fatia 10 ([ADR 0059](../adr/0059-carga-num-modulo-proprio.md)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_assets` (`Nexum::Assets`) | Engine | biblioteca; liga só o `Nexum::Core` |
| `nexum_assets_tests` | Engine | os testes dos formatos e do VFS |
| `nexum_assets_allocation_tests` | Engine | as leituras sem pedir memória além do arquivo, com o contador de memória |
| `nexum_assets_model`, `nexum_assets_texture`, `nexum_assets_height_field`, `nexum_assets_cell_field`, `nexum_assets_tile_field` e `nexum_assets_cache_index` | Engine | os alvos de fuzzing das leituras |

Cabeçalhos públicos em `Engine/Assets/Public/Nexum/Assets/`: `Model.hpp`, `Texture.hpp`, `HeightField.hpp`, `CellField.hpp`, `TileField.hpp`, `Origin.hpp`, `CacheIndex.hpp` e `Vfs.hpp`.

## Conceitos

- **Um só jeito de escrever.** Cada conteúdo vira sempre os mesmos bytes. Por isso, ler um arquivo válido e escrevê-lo de novo dá o mesmo arquivo, e o fuzzing confere isso. A escrita recusa um conteúdo que quebra uma regra do formato com o mesmo motivo que a leitura daria.
- **A ordem da leitura:** primeiro a forma dos bytes (a marca, as versões, os tamanhos e cada contagem contra os bytes que restam, antes de pedir memória para ela), depois os bytes que sobram no fim, e só então as regras do conteúdo, as mesmas da escrita. A recusa diz a primeira coisa errada que achou, com o lugar no arquivo, pelo `ByteReader` do [Core](core.md).
- **As duas versões.** A **versão do formato** muda quando a disposição dos bytes muda. A **versão da conversão** muda quando a mesma fonte passa a dar outro resultado. O modelo, a textura, as três grades e o índice guardam a da conversão, e uma importação com outra versão refaz tudo.
- **Os significados injetados.** As marcas de um material são 32 bits que a engine só guarda. Quem sabe o que cada bit quer dizer é o jogo, como as marcas do MU ([MU: Assets](mu-assets.md)).

### As regras comuns dos formatos

Tudo em little-endian. Os `float` têm 32 bits e são números finitos. Um **texto curto** é 1 byte com o tamanho (de 0 a 255) e os bytes. Um **texto longo** usa 2 bytes para o tamanho (até 4.096). Os dois são UTF-8 válido, sem caracteres de controle. Bits e campos reservados valem 0. Bytes que sobram depois do fim são recusados.

O cabeçalho do modelo, o do índice e o das três grades começam com os mesmos campos: a marca, a versão do formato, o reservado, a versão da conversão e, menos no índice, o SHA-256 da fonte. Um lugar só os lê e os escreve, com as mesmas recusas e nesta ordem (`Engine/Assets/Private/HeaderStart.hpp`), e um formato novo do cache começa por ele. A textura fica de fora, porque é um KTX2.

As três grades têm o cabeçalho inteiro igual, de 52 bytes: depois desse começo vêm as colunas e as linhas, cada uma de 1 a 4.096. Um lugar só o lê, o escreve e confere os lados (`Engine/Assets/Private/GridHeader.hpp`), e uma grade nova o usa também. O que vem depois é de cada formato.

### O modelo (`.nxmodel`), versão 1

`ParseModel` e `WriteModel` (`Model.hpp`). O `ParseModelOrigin` lê só o cabeçalho (`kModelHeaderSize`, 52 bytes) e dá a origem do modelo (`Origin.hpp`): a versão da conversão e o SHA-256 da fonte. Ele confere o cabeçalho como o `ParseModel`, com os mesmos motivos.

**Cabeçalho, 52 bytes:**

| Campo | Bytes | Valor |
|---|---|---|
| marca | 8 | `4E 58 4D 4F 44 45 4C 1A` (`NXMODEL` e o byte `1A`, que faz um leitor de texto parar) |
| versão do formato | 2 | `1` |
| reservado | 2 | `0` |
| versão da conversão | 4 | a do programa que converteu |
| SHA-256 da fonte | 32 | do arquivo original inteiro |
| quantidade de blocos | 4 | `4` |

**Os blocos,** sempre os quatro, nesta ordem. Cada um tem o tipo (4 letras ASCII), o tamanho do conteúdo (4 bytes) e o conteúdo, que termina exatamente ali:

| Bloco | Conteúdo |
|---|---|
| `SKEL` | a quantidade de ossos (2, até 1.024). Para cada osso: as opções (1; bit 0, o osso é vazio), o pai (2, com sinal; −1 para uma raiz) e o nome (texto curto) |
| `CLIP` | a quantidade de clipes (2). Para cada clipe: as opções (1; bit 0, a raiz guarda o X e o Y), a quantidade de chaves N (2) e, para cada osso que não é vazio, na ordem dos ossos, N posições (3 `float`), N quaternions (x, y, z, w) e N ângulos de Euler (x, y, z, em radianos) |
| `MATL` | a quantidade de materiais (2). Para cada material: as marcas (4) e o nome da textura (texto curto) |
| `MESH` | a quantidade de malhas (2). Para cada malha: o material (2), a quantidade de vértices (4) e a de índices (4); depois os vértices, de 36 bytes cada (a posição e a normal, 3 `float` cada; U e V; o osso da posição, 2; e o osso da normal, 2); e no fim os índices, de 4 bytes cada |

**As regras do conteúdo:** o pai de cada osso é −1 ou um osso da lista, sem ciclo, e pode vir depois do filho; um osso vazio só guarda a numeração dos ossos, é sempre raiz e não tem chaves; as chaves de cada clipe batem com os ossos que não são vazios; cada malha aponta para um material, para ossos e para vértices que existem, com uma quantidade de índices múltipla de 3. A posição fica no espaço do osso dela, e a normal no espaço do osso **dela**, que pode ser outro. As chaves não têm tempo: a velocidade de cada clipe e o modo de fim são dados do jogo ([ADR 0037](../adr/0037-dados-do-jogo-e-animacoes.md)). A rotação de cada chave fica duas vezes, em quaternion e em ângulos de Euler, girados `Rz × Ry × Rx` ([ADR 0038](../adr/0038-convencoes-mao-direita-e-euler.md)).

### A textura (`.ktx2`)

`ParseTexture` e `WriteTexture` (`Texture.hpp`). É um pedaço do [KTX 2.0](https://registry.khronos.org/KTX/specs/2.0/ktxspec.v2.html), então as ferramentas da Khronos também a abrem. Os nomes dos campos são os da norma, e as recusas os usam.

| Começa em | Parte | Valor |
|---|---|---|
| 0 | identificador e cabeçalho | `vkFormat` 37 (`R8G8B8A8_UNORM`), `typeSize` 1, `pixelWidth` e `pixelHeight` de 1 a 16.384, `pixelDepth` 0, `layerCount` 0, `faceCount` 1, `levelCount` 1 e `supercompressionScheme` 0 |
| 48 | índice | o descritor em 104, com 92 bytes; os dados próprios em 196, com 120 bytes; sem dados de supercompressão |
| 80 | índice dos níveis | um nível, em 316, com largura × altura × 4 bytes, sem compressão |
| 104 | descritor do formato (DFD) | o bloco básico do *Khronos Data Format* 1.3, com 4 amostras de 8 bits (vermelho, verde, azul e alfa), as cores primárias BT.709, a transferência linear e o alfa não multiplicado. Linear quer dizer que a placa usa os valores como estão |
| 196 | dados próprios (KVD) | as chaves em ordem: `KTXorientation` (`rd`, a primeira linha é a de cima), `KTXwriter` (`Nexum`) e `NexumTexture`. Cada entrada é completada com zeros até um múltiplo de 4 |
| 316 | pixels | RGBA, linha por linha, de cima para baixo |

**A chave `NexumTexture`, 56 bytes:** a versão dos dados (2, com o valor `1`); as opções (2; bit 0, a fonte tem canal alfa; bit 1, a textura tem buracos); a largura e a altura da imagem original (4 cada); a largura e a altura lógicas (4 cada); a versão da conversão (4); e o SHA-256 da fonte (32).

**As regras do conteúdo:** o tamanho original e o lógico têm pelo menos 1 pixel de cada lado e cabem na imagem; só uma textura com canal alfa tem buracos. A marca "tem buracos" não muda o desenho das malhas: ela vai servir às camadas dos itens, num marco futuro, e até a fatia 4 se chamava "recorte", no mesmo bit. Uma textura de 2 × 2 ocupa 332 bytes. A repetição e o filtro não ficam no arquivo, porque dependem de quem carrega a textura. A compressão e os mipmaps ainda não existem ([TD-0042](../TECH_DEBT.md)). O `ktx validate` só avisa da chave `NexumTexture`, porque a norma recomenda o prefixo do fabricante nas chaves próprias. O `ParseTextureOrigin` lê só os bytes antes dos pixels (`kTextureHeaderSize`, 316 bytes) e dá a origem da textura, conferindo esses bytes como o `ParseTexture`, com os mesmos motivos. O `kLargestTextureFile` é o maior arquivo de textura possível.

### A grade de alturas (`.nxheight`), versão 1

`ParseHeightField` e `WriteHeightField` (`HeightField.hpp`, [ADR 0052](../adr/0052-grade-de-alturas-e-valores-novos-do-indice.md), fatia 7). Uma altura para cada célula de uma grade de colunas por linhas:

| Começa em | Campo | Bytes | Valor |
|---|---|---|---|
| 0 | marca | 8 | `4E 58 48 45 49 47 48 1A` (`NXHEIGH` e o byte `1A`) |
| 8 | versão do formato | 2 | `1` |
| 10 | reservado | 2 | `0` |
| 12 | versão da conversão | 4 | a do programa que converteu |
| 16 | SHA-256 da fonte | 32 | do arquivo original inteiro |
| 48 | colunas | 2 | de 1 a 4.096 (`kLargestHeightFieldSide`) |
| 50 | linhas | 2 | de 1 a 4.096 |
| 52 | alturas | colunas × linhas × 4 | um `float` por célula, linha por linha: a célula (x, y) é a altura y × colunas + x |

- **O cabeçalho** são os primeiros 52 bytes (`kHeightFieldHeaderSize`). O `ParseHeightFieldOrigin` lê só ele e dá a origem da grade, com os mesmos motivos do `ParseHeightField`.
- **As recusas da leitura,** nesta ordem: menos bytes que o cabeçalho, a marca, a versão do formato, o reservado, um lado fora de 1 a 4.096, as alturas que faltam, os bytes que sobram e uma altura que não é um número finito, com a célula dela. Os lados são conferidos antes da conta do tamanho, e o tamanho, antes de pedir memória. A escrita recusa os lados, uma quantidade de alturas diferente de colunas × linhas e a altura que não é finita.
- **O tamanho:** uma grade de 256 × 256 ocupa 262.196 bytes.
- **Sem nada de um jogo (INV-03):** a grade não sabe de onde vieram as alturas nem o tamanho de uma célula. O `muimport` a escreve, uma por mapa, e a carga do chão ([MU: Ground](mu-ground.md#a-carga-de-um-mapa)) a lê.

### A grade de células (`.nxcells`), versão 1

`ParseCellField` e `WriteCellField` (`CellField.hpp`, [ADR 0054](../adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md), fatia 8). Um número de 0 a 255 para cada célula de uma grade de colunas por linhas:

| Começa em | Campo | Bytes | Valor |
|---|---|---|---|
| 0 | marca | 8 | `4E 58 43 45 4C 4C 53 1A` (`NXCELLS` e o byte `1A`) |
| 8 | versão do formato | 2 | `1` |
| 10 | reservado | 2 | `0` |
| 12 | versão da conversão | 4 | a do programa que converteu |
| 16 | SHA-256 da fonte | 32 | do arquivo original inteiro |
| 48 | colunas | 2 | de 1 a 4.096 (`kLargestCellFieldSide`) |
| 50 | linhas | 2 | de 1 a 4.096 |
| 52 | células | colunas × linhas | um byte por célula, linha por linha: a célula (x, y) é o byte y × colunas + x |

- **O cabeçalho** são os primeiros 52 bytes (`kCellFieldHeaderSize`). O `ParseCellFieldOrigin` lê só ele e dá a origem da grade, com os mesmos motivos do `ParseCellField`.
- **As recusas da leitura,** nesta ordem: menos bytes que o cabeçalho, a marca, a versão do formato, o reservado, um lado fora de 1 a 4.096, as células que faltam e os bytes que sobram. Os lados são conferidos antes da conta do tamanho, e o tamanho, antes de pedir memória. A escrita recusa os lados e uma quantidade de valores diferente de colunas × linhas. Qualquer número de 0 a 255 é aceito numa célula.
- **O tamanho:** uma grade de 256 × 256 ocupa 65.588 bytes.
- **Sem nada de um jogo (INV-03):** a grade não sabe o que cada número significa nem o tamanho de uma célula. O `muimport` a escreve, uma para cada arquivo de atributos dos mapas, e a ferramenta do mapa ([MU: MapTool](mu-maptool.md)) e a carga do chão ([MU: Ground](mu-ground.md#a-carga-de-um-mapa)) a leem. O significado dos números é do jogo ([MU: World](mu-world.md)).

### A grade do chão (`.nxtiles`), versão 1

`ParseTileField` e `WriteTileField` (`TileField.hpp`, [ADR 0058](../adr/0058-grade-do-chao-e-versao-3-da-conversao.md), fatia 10). O que cobre o chão de uma grade de colunas por linhas: para cada célula, o número do desenho de baixo, o do de cima e quanto o de cima cobre:

| Começa em | Campo | Bytes | Valor |
|---|---|---|---|
| 0 | marca | 8 | `4E 58 54 49 4C 45 53 1A` (`NXTILES` e o byte `1A`) |
| 8 | versão do formato | 2 | `1` |
| 10 | reservado | 2 | `0` |
| 12 | versão da conversão | 4 | a do programa que converteu |
| 16 | SHA-256 da fonte | 32 | do arquivo original inteiro |
| 48 | colunas | 2 | de 1 a 4.096 (`kLargestTileFieldSide`) |
| 50 | linhas | 2 | de 1 a 4.096 |
| 52 | camada de baixo | colunas × linhas | o número do desenho de baixo |
| depois dela | camada de cima | colunas × linhas | o número do desenho de cima; 255 = nenhum (`kNoUpperTile`) |
| no fim | mistura | colunas × linhas | quanto o de cima cobre no **canto** (x, y) da célula (x, y): 0 = só o de baixo, 255 = só o de cima |

Cada uma das três partes tem um byte por célula, linha por linha: a célula (x, y) é o byte y × colunas + x da parte.

- **O cabeçalho** são os primeiros 52 bytes (`kTileFieldHeaderSize`). O `ParseTileFieldOrigin` lê só ele e dá a origem da grade, com os mesmos motivos do `ParseTileField`.
- **As recusas da leitura,** nesta ordem: menos bytes que o cabeçalho, a marca, a versão do formato, o reservado, um lado fora de 1 a 4.096, a parte cortada, com o nome dela, e os bytes que sobram. A memória das três partes só é pedida depois de o arquivo inteiro estar conferido. A escrita recusa os lados e uma parte com uma quantidade de valores diferente de colunas × linhas.
- **Qualquer número de 0 a 255 é aceito em cada parte,** também o 255 na camada de baixo, onde ele não quer dizer "nenhum". Quais desenhos existem é do jogo.
- **O tamanho:** uma grade de 256 × 256 ocupa 196.660 bytes.
- **Sem nada de um jogo (INV-03):** a grade não sabe que imagem é um número, que tamanho tem uma célula nem quais células andam como água. O `muimport` a escreve, uma por mapa, e a carga do chão ([MU: Ground](mu-ground.md#a-carga-de-um-mapa)) a lê. O que cada número quer dizer é do jogo.

### O índice do cache (`cache.nxindex`), versão 1

`ParseCacheIndex` e `WriteCacheIndex` (`CacheIndex.hpp`). Diz o que cada arquivo de origem de uma importação virou, para a próxima refazer só o que mudou e para o relatório continuar completo quando um arquivo não é refeito. O arquivo fica no alto da pasta do cache, com o nome `kCacheIndexName`; o `muimport` o grava, o visualizador o lê para a lista dos modelos ([MU: Viewer](mu-viewer.md)), e a ferramenta do mapa, para a dos mapas ([MU: MapTool](mu-maptool.md)).

| Parte | Conteúdo |
|---|---|
| cabeçalho, 20 bytes | a marca `4E 58 43 41 43 48 45 1A` (`NXCACHE` e o byte `1A`), a versão do formato (2, com o valor `1`), o reservado (2), a versão da conversão (4) e a quantidade de entradas (4) |
| cada entrada | o caminho da fonte (texto longo), o tamanho (8) e o SHA-256 (32) dela; a situação (1); o tipo do resultado (1), o caminho dele (texto longo) e o tamanho (8); as contagens; e as mensagens |
| contagens | a quantidade (2) e, para cada uma, o nome (texto curto) e o valor (8) |
| mensagens | a quantidade (2) e cada mensagem (texto longo), na ordem em que apareceram |

- **As situações** (`CacheOutcome`): `1` convertido, `2` outro conteúdo (o arquivo não tem o que o nome diz), `3` recusado por uma regra (o jogo a usa para o que o original também recusa), `4` falhou e `5` conferido (o arquivo foi lido e conferido, e só a entrada fica no cache). **Os tipos do resultado:** `0` nenhum, `1` modelo, `2` textura, `3` altura, `4` células e `5` chão. Só uma entrada convertida tem resultado, e sempre tem. A situação `5` e o tipo `3` chegaram na fatia 7 ([ADR 0052](../adr/0052-grade-de-alturas-e-valores-novos-do-indice.md)), o tipo `4`, na fatia 8 ([ADR 0054](../adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md)), e o tipo `5`, na fatia 10 ([ADR 0058](../adr/0058-grade-do-chao-e-versao-3-da-conversao.md)), sem mudar a disposição dos bytes, então a versão do formato continua `1`; um valor acima deles é recusado.
- **A ordem:** as entradas seguem os bytes do caminho da fonte, cada fonte uma vez, e dois resultados nunca têm o mesmo caminho. As contagens seguem os bytes do nome, cada nome uma vez.
- **Os caminhos** (`CheckCachePath`) são relativos, com `/`. São recusados o caminho vazio e os que têm `\`, `:` ou uma parte vazia, `.` ou `..`: um caminho do índice nunca sai da pasta a que se refere. As ferramentas conferem os nomes do cache com essa mesma função antes de gravar.
- **O limite:** um índice tem no máximo 64 MiB (`kLargestCacheIndex`). A leitura confere isso primeiro, e a escrita também.

### O VFS

O sistema de arquivos virtual ([IV.4 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md#iv4-recursos-engineassets)): o jogo pede um arquivo pelo nome e nunca sabe de onde ele vem.

- **As fontes** (`VfsSource`, `Vfs.hpp`): cada montagem é uma fonte, que conhece os seus arquivos quando nasce e nunca muda depois. O `Files` dá o nome de cada arquivo, e o `Read(índice, limite)`, o conteúdo inteiro de um deles, recusando antes de ler um arquivo maior que o limite. As fontes de hoje são uma pasta, a `FolderSource` do [AssetLoading](asset-loading.md#uma-pasta-como-fonte-do-vfs), e, só nas cenas de prova do módulo MU, arquivos em memória (`Mu/ProofFiles.hpp`). O pacote de assets da [P-0030](../PROPOSALS.md) vira outra fonte, com a mesma interface, sem mudar quem lê.
- **Os nomes:** relativos, com `/`, conferidos pelo `CheckCachePath`, a mesma regra dos caminhos do índice. O `Find` e o `Read` acham o nome sem diferenciar as letras ASCII maiúsculas e minúsculas; os outros bytes têm de ser iguais. Um nome recusado, ou que nenhuma montagem tem, é recusado com o motivo e o nome, antes de qualquer leitura.
- **A prioridade:** o `Mount(fonte, prioridade)` monta uma fonte com um número, e, de duas montagens com o mesmo nome, vence a de número maior, qualquer que seja a ordem das montagens. O `Mount` recusa, sem montar nada: uma prioridade que já está montada (um nome nunca tem dois vencedores), um nome que o `CheckCachePath` recusa e dois nomes da fonte que só diferem nas maiúsculas, com os dois nomes. No destino, os mods ficam por cima do cache convertido, e o cache por cima do conteúdo próprio ([D-08](../referencia/especificacao-engine-propria-caminho-b.md#d-08--assets-conversão-offline-para-formatos-próprios)); hoje, as ferramentas do `MuClient` montam o cache por cima da pasta `data` do programa.
- **As threads:** o `Mount` roda antes de a leitura começar. Depois, o `Find` e o `Read` só leem o que as montagens guardam, então rodam em qualquer thread ao mesmo tempo, como a carga nos workers, enquanto nenhum `Mount` roda. Ler um arquivo espera pelo disco, então nunca acontece dentro do quadro (INV-06).

## Como usar

O [muimport](muimport.md) escreve o modelo, a textura, a grade de alturas, a de células, a do chão e o índice na importação e lê o modelo e as texturas no `export`, sempre pelo `WriteModel`, `WriteTexture`, `WriteHeightField`, `WriteCellField`, `WriteTileField`, `WriteCacheIndex` e as leituras correspondentes. Antes de reaproveitar um resultado, ele confere a origem no cabeçalho, pelo `ParseModelOrigin`, pelo `ParseTextureOrigin`, pelo `ParseHeightFieldOrigin`, pelo `ParseCellFieldOrigin` e pelo `ParseTileFieldOrigin`. O código de referência de um formato próprio com cada recusa e o motivo exato é o `Engine/Assets/Private/ModelReading.cpp`, com os testes em `Engine/Assets/Tests/ModelTest.cpp` ([CONVENTIONS](../CONVENTIONS.md#código-de-referência)).

O visualizador ([MU: Viewer](mu-viewer.md)) monta no VFS a pasta do `--cache` e carrega os modelos pelo [AssetLoading](asset-loading.md#como-usar). A ferramenta do mapa ([MU: MapTool](mu-maptool.md)) lê o índice e uma grade de células por vez, com o `ParseCacheIndex` e o `ParseCellField`, num worker. A carga do chão ([MU: Ground](mu-ground.md#a-carga-de-um-mapa)) lê, também num worker, as três grades de um mapa, a imagem de luz e as texturas.

## Fontes da central

Não se aplica: os formatos e o VFS são do próprio Nexum. O KTX 2.0 e o *Khronos Data Format* 1.3 são normas públicas da Khronos.

## Invariantes relevantes

- **INV-02:** o módulo liga só o Core. Um programa que só lê um formato não leva a placa, o SDL nem os workers, e o `scripts/checks/tests/test_asset_modules.py` vigia isso (`[0010-CA-09]`).
- **INV-03:** a linha vermelha. O módulo não tem nenhum nome do MU nem dos formatos originais. Os textos são conferidos pelo UTF-8 do [Core](core.md) (`Utf8.hpp`), e os caracteres de controle, pelo número de cada caractere (`Private/Text.cpp`), sem escrever o primeiro byte de UTF-8 de dois bytes, que é também um código da rede, recusado pela checagem `terms` em hexadecimal e em binário ([P-0031](../PROPOSALS.md)).
- **INV-06:** ler pelo VFS espera pelo disco, então nunca acontece dentro do quadro.
- **INV-08:** o jogo só abre estes formatos, pelo VFS.
- **INV-12:** cada leitura confere o arquivo inteiro antes do uso, nunca pede memória além dos bytes que restam e passa por fuzzing. Cada leitura do VFS tem um limite de bytes.
- **INV-14:** os erros voltam por valor (`Result`).

## Testes

Em `Engine/Assets/Tests/`:

- **`nexum_assets_tests`:** `ModelTest.cpp`, `TextureTest.cpp`, `HeightFieldTest.cpp` (`[0007-CA-03]`), `CellFieldTest.cpp` (`[0008-CA-05]`), `TileFieldTest.cpp` (`[0010-CA-11]`) e `CacheIndexTest.cpp`; e o `HeaderStartTest.cpp` (`[0010-CA-06]`), que pede aos cinco formatos os mesmos bytes e os mesmos motivos no começo do cabeçalho, cortado em cada byte. Cada formato tem os bytes fixos de um arquivo pequeno, iguais nos 3 sistemas e conferidos com uma conta feita à parte em Python (um modelo de 340 bytes, a textura de 2 × 2 com 332 bytes, a grade de alturas de 3 × 2 com 76 bytes, a grade de células de 3 × 2 com 58 bytes, a grade do chão de 3 × 2 com 70 bytes e um índice de 5 entradas com 396 bytes), a ida e a volta, e cada recusa com o motivo exato. Os valores novos do índice, com o índice de 5 entradas lido igual ao de antes, são os casos `[0007-CA-04]`; os do tipo `4`, com os índices das fatias 3 e 7 lidos iguais, os casos `[0008-CA-06]`; e os do tipo `5`, também com o da fatia 8, os casos `[0010-CA-11]`. `VfsTest.cpp` (CA-06 da fatia 4): os nomes achados sem diferenciar as letras ASCII, e só elas; a prioridade maior que vence, em qualquer ordem; a prioridade repetida; o nome que nenhuma montagem tem e o nome recusado antes de qualquer leitura; e os dois nomes que só diferem nas maiúsculas. Os casos com uma pasta do disco estão no [AssetLoading](asset-loading.md#testes).
- **`nexum_assets_allocation_tests`:** `ModelAllocationTest.cpp`, `TextureAllocationTest.cpp`, `HeightFieldAllocationTest.cpp`, `CellFieldAllocationTest.cpp`, `TileFieldAllocationTest.cpp` e `CacheIndexAllocationTest.cpp`. Um arquivo pequeno que declara contagens enormes, uma imagem de 1 GiB num arquivo de 316 bytes ou uma grade de 4.096 × 4.096 sem as alturas, sem as células ou sem as camadas é recusado sem pedir a memória declarada. Uma grade do chão cortada na última parte também não pede a das partes de antes. É um programa próprio, porque o contador troca as funções de memória do programa inteiro.
- **O fuzzing:** `ModelFuzzTest.cpp`, `TextureFuzzTest.cpp`, `HeightFieldFuzzTest.cpp`, `CellFieldFuzzTest.cpp`, `TileFieldFuzzTest.cpp` e `CacheIndexFuzzTest.cpp`, que leem qualquer sequência de bytes e, quando ela é válida, escrevem de novo e conferem os mesmos bytes; os das três grades conferem também a origem lida só do cabeçalho. As sementes ficam em `FuzzSeeds/Model`, `FuzzSeeds/Texture`, `FuzzSeeds/HeightField`, `FuzzSeeds/CellField`, `FuzzSeeds/TileField` e `FuzzSeeds/CacheIndex`, todas de conteúdo próprio. No fim do M1, cada alvo que já existia rodou 1 hora sem falha, e, na fatia 8, também o da grade de células, que é novo, e de novo o do índice, que mudou ([como pedir](../setup/DEV.md#a-hora-de-fuzzing)).

## Itens provisórios

- [TD-0042](../TECH_DEBT.md): as texturas em RGBA de 8 bits, sem a compressão BCn e sem mipmaps, até o M3.
