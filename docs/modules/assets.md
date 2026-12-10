# Módulo: Assets

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

Os formatos do cache, que só a engine define: o modelo (`.nxmodel`), a textura (`.ktx2`) e o índice do cache (`cache.nxindex`), com a escrita e a leitura de cada um ([ADR 0044](../adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md)). A leitura confere o arquivo inteiro antes de devolver qualquer coisa. Cada recusa tem o motivo exato, e nenhuma pede mais memória do que os bytes que restam podem conter. O módulo não sabe o que é MU nem conhece os formatos originais. Quem converte os originais é o [muimport](muimport.md). Desde a fatia 4, o módulo também tem o VFS (`Vfs.hpp`), com a fonte de uma pasta (`FolderSource.hpp`), a única parte que abre arquivos, pelo [Platform](platform.md), e a carga de um modelo em duas fases (`ModelLoader.hpp`): um worker do [Jobs](../ARCHITECTURE.md) lê e confere o modelo e as texturas pelo VFS, e a thread principal os envia à placa pelo [Render](render.md), um pouco a cada quadro. Esta página ganha a descrição completa dos dois no fim da fatia. Os grupos de vida e a contagem de referências chegam com os mapas ([TD-0049](../TECH_DEBT.md)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_assets` (`Nexum::Assets`) | Engine | biblioteca; liga o `Nexum::Core` e, para a carga, o `Nexum::Jobs`, o `Nexum::Render` e o `Nexum::Time`; por dentro, o `Nexum::Platform` |
| `nexum_assets_tests` | Engine | os testes dos três formatos e do VFS |
| `nexum_assets_loading_tests` | Engine | os testes da carga, com os workers e a placa de vídeo |
| `nexum_assets_allocation_tests` | Engine | as leituras sem pedir memória além do arquivo, com o contador de memória |
| `nexum_assets_model`, `nexum_assets_texture` e `nexum_assets_cache_index` | Engine | os alvos de fuzzing das três leituras |

Cabeçalhos públicos em `Engine/Assets/Public/Nexum/Assets/`: `Model.hpp`, `Texture.hpp`, `CacheIndex.hpp`, `Vfs.hpp`, `FolderSource.hpp` e `ModelLoader.hpp`.

## Conceitos

- **Um só jeito de escrever.** Cada conteúdo vira sempre os mesmos bytes. Por isso, ler um arquivo válido e escrevê-lo de novo dá o mesmo arquivo, e o fuzzing confere isso. A escrita recusa um conteúdo que quebra uma regra do formato com o mesmo motivo que a leitura daria.
- **A ordem da leitura:** primeiro a forma dos bytes (a marca, as versões, os tamanhos e cada contagem contra os bytes que restam, antes de pedir memória para ela), depois os bytes que sobram no fim, e só então as regras do conteúdo, as mesmas da escrita. A recusa diz a primeira coisa errada que achou, com o lugar no arquivo, pelo `ByteReader` do [Core](core.md).
- **As duas versões.** A **versão do formato** muda quando a disposição dos bytes muda. A **versão da conversão** muda quando a mesma fonte passa a dar outro resultado. O modelo, a textura e o índice guardam a da conversão, e uma importação com outra versão refaz tudo.
- **Os significados injetados.** As marcas de um material são 32 bits que a engine só guarda. Quem sabe o que cada bit quer dizer é o jogo, como as marcas do MU ([MU: Assets](mu-assets.md)).

### As regras comuns dos três formatos

Tudo em little-endian. Os `float` têm 32 bits e são números finitos. Um **texto curto** é 1 byte com o tamanho (de 0 a 255) e os bytes. Um **texto longo** usa 2 bytes para o tamanho (até 4.096). Os dois são UTF-8 válido, sem caracteres de controle. Bits e campos reservados valem 0. Bytes que sobram depois do fim são recusados.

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

### O índice do cache (`cache.nxindex`), versão 1

`ParseCacheIndex` e `WriteCacheIndex` (`CacheIndex.hpp`). Diz o que cada arquivo de origem de uma importação virou, para a próxima refazer só o que mudou e para o relatório continuar completo quando um arquivo não é refeito.

| Parte | Conteúdo |
|---|---|
| cabeçalho, 20 bytes | a marca `4E 58 43 41 43 48 45 1A` (`NXCACHE` e o byte `1A`), a versão do formato (2, com o valor `1`), o reservado (2), a versão da conversão (4) e a quantidade de entradas (4) |
| cada entrada | o caminho da fonte (texto longo), o tamanho (8) e o SHA-256 (32) dela; a situação (1); o tipo do resultado (1), o caminho dele (texto longo) e o tamanho (8); as contagens; e as mensagens |
| contagens | a quantidade (2) e, para cada uma, o nome (texto curto) e o valor (8) |
| mensagens | a quantidade (2) e cada mensagem (texto longo), na ordem em que apareceram |

- **As situações** (`CacheOutcome`): `1` convertido, `2` outro conteúdo (o arquivo não tem o que o nome diz), `3` recusado por uma regra (o jogo a usa para o que o original também recusa) e `4` falhou. **Os tipos do resultado:** `0` nenhum, `1` modelo e `2` textura. Só uma entrada convertida tem resultado, e sempre tem.
- **A ordem:** as entradas seguem os bytes do caminho da fonte, cada fonte uma vez, e dois resultados nunca têm o mesmo caminho. As contagens seguem os bytes do nome, cada nome uma vez.
- **Os caminhos** (`CheckCachePath`) são relativos, com `/`. São recusados o caminho vazio e os que têm `\`, `:` ou uma parte vazia, `.` ou `..`: um caminho do índice nunca sai da pasta a que se refere. As ferramentas conferem os nomes do cache com essa mesma função antes de gravar.
- **O limite:** um índice tem no máximo 64 MiB (`kLargestCacheIndex`). A leitura confere isso primeiro, e a escrita também.

## Como usar

O [muimport](muimport.md) escreve os três formatos na importação e lê o modelo e as texturas no `export`, sempre pelo `WriteModel`, `WriteTexture`, `WriteCacheIndex` e as leituras correspondentes. Antes de reaproveitar um resultado, ele confere a origem no cabeçalho, pelo `ParseModelOrigin` e pelo `ParseTextureOrigin`. O código de referência de um formato próprio com cada recusa e o motivo exato é o `Engine/Assets/Private/ModelReading.cpp`, com os testes em `Engine/Assets/Tests/ModelTest.cpp` ([CONVENTIONS](../CONVENTIONS.md#código-de-referência)).

## Fontes da central

Não se aplica: os três formatos são do próprio Nexum. O KTX 2.0 e o *Khronos Data Format* 1.3 são normas públicas da Khronos.

## Invariantes relevantes

- **INV-03:** a linha vermelha. O módulo não tem nenhum nome do MU nem dos formatos originais. O primeiro byte de UTF-8 de dois bytes é também um código da rede, que a checagem `terms` recusa em hexadecimal e em binário. Ele fica escrito em binário (`Private/Text.cpp`), numa exceção da própria checagem, com o motivo (`scripts/checks/terms_exceptions.txt`, [P-0031](../PROPOSALS.md)).
- **INV-08:** o jogo só vai abrir estes formatos, pelo VFS.
- **INV-12:** cada leitura confere o arquivo inteiro antes do uso, nunca pede memória além dos bytes que restam e passa por fuzzing.
- **INV-14:** os erros voltam por valor (`Result`).

## Testes

Em `Engine/Assets/Tests/`:

- **`nexum_assets_tests`:** `ModelTest.cpp`, `TextureTest.cpp` e `CacheIndexTest.cpp`. Cada formato tem os bytes fixos de um arquivo pequeno, iguais nos 3 sistemas e conferidos com uma conta feita à parte em Python (um modelo de 340 bytes, a textura de 2 × 2 com 332 bytes e um índice de 5 entradas com 396 bytes), a ida e a volta, e cada recusa com o motivo exato.
- **`nexum_assets_allocation_tests`:** `ModelAllocationTest.cpp`, `TextureAllocationTest.cpp` e `CacheIndexAllocationTest.cpp`. Um arquivo pequeno que declara contagens enormes, ou uma imagem de 1 GiB num arquivo de 316 bytes, é recusado sem pedir a memória declarada. É um programa próprio, porque o contador troca as funções de memória do programa inteiro.
- **`nexum_assets_loading_tests`:** `ModelLoaderTest.cpp`, a carga com os workers e a placa de vídeo de verdade (por software, na CI). Os arquivos lidos fora da thread principal; a leitura atrasada em 2 segundos, com os quadros seguindo no ritmo; o orçamento do quadro, com um envio por quadro no orçamento 0; o xadrez magenta da textura que falta; os arquivos cortados e inválidos recusados com o nome e o motivo; e a placa que recusa uma malha, com o que já foi enviado solto.
- **O fuzzing:** `ModelFuzzTest.cpp`, `TextureFuzzTest.cpp` e `CacheIndexFuzzTest.cpp`, que leem qualquer sequência de bytes e, quando ela é válida, escrevem de novo e conferem os mesmos bytes. As sementes ficam em `FuzzSeeds/Model` (15), `FuzzSeeds/Texture` (18) e `FuzzSeeds/CacheIndex` (23), todas de conteúdo próprio.

## Itens provisórios

- [TD-0042](../TECH_DEBT.md): as texturas em RGBA de 8 bits, sem a compressão BCn e sem mipmaps, até o M3.
- [TD-0044](../TECH_DEBT.md): os alvos de fuzzing rodam 60 segundos na CI; a rodada de 1 hora por alvo acontece antes de o M1 fechar.
- [TD-0049](../TECH_DEBT.md): a carga leva um modelo por vez, sem os grupos de vida e sem a contagem de referências, até o M3.
