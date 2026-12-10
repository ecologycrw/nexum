# Módulo: MU, Assets

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O que os assets do MU significam para o jogo, e onde eles ficam no cache:

- **As marcas dos materiais:** o que o nome da textura de uma malha pede ao desenho. O [muimport](muimport.md) lê as marcas do nome uma vez e as grava no modelo do cache, onde a engine as guarda como 32 bits, sem saber o que querem dizer ([Assets](assets.md)). As fatias que desenharem os modelos decidem quando cada marca vale, com as tabelas da central.
- **Os nomes do cache:** onde ficam um modelo e uma textura no cache, e onde o importador e o jogo os procuram. A regra saiu do `muimport` na fatia 4 (decisão 6 da spec), porque o jogo não pode depender de uma ferramenta (INV-02). Ela só conhece o cache: qual arquivo original dá cada nome continua no `muimport`, e os formatos originais nem aparecem aqui (INV-08, checagem `terms`).

A área não lê nenhum arquivo e não converte nada.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Assets` e liga, por dentro, o `Nexum::Assets`, que confere os caminhos do cache |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Assets/`: `MaterialTags.hpp` e `CacheNames.hpp`. O código fica em `Games/MuOnline/Private/Assets/`.

## Conceitos

**As marcas** (`MaterialTags.hpp`), um bit cada. Os valores dos bits são do próprio Nexum; os bits que não estão aqui ficam em 0.

| Bit | Constante | Vem do nome | O que pede |
|---|---|---|---|
| 0 | `kMaterialMayGlow` | a letra `R`, e o nome exato `mu_rgb_lights.jpg` | a malha pode brilhar |
| 1 | `kMaterialHiddenInSomeDrawings` | `H` | alguns desenhos deixam a malha de fora |
| 2 | `kMaterialNoReflections` | `N` | sem reflexos |
| 3 | `kMaterialMovingTexture` | `S` | a textura pode se mover |
| 4 | `kMaterialBlackCopy` | `DC` | uma segunda cópia da malha, em preto, sem textura |
| 5 | `kMaterialTexturedCopy` | `DT` | uma segunda cópia da malha, com a textura |
| 6 | `kMaterialHiddenMesh` | o prefixo `hid`, em minúsculas | a malha não tem textura e fica escondida |

As letras são as que vêm depois do primeiro `_` do nome, até 4 caracteres e antes de um `.`. Qualquer outro caractere ali, inclusive uma letra minúscula, cancela todas as marcas das letras. O prefixo `hid` é uma leitura à parte: `hid_R.jpg` dá as duas marcas. As letras são lidas do nome original, antes de o `muimport` trocar os bytes fora do ASCII por `%XX`. O cache só guarda quais marcas o nome tem. O `export` do `muimport` já usa a marca `hid` para deixar essas malhas fora do glTF.

**Os nomes do cache** (`CacheNames.hpp`) são do próprio Nexum (o plano da fatia 3, "Os nomes no cache"). Todo caminho é relativo ao cache, em UTF-8, com `/`, e só as letras ASCII viram minúsculas; os outros bytes ficam como estão, como no VFS.

| Função | O que dá |
|---|---|
| `SmallAsciiLetters` | o texto com as letras ASCII minúsculas e os outros bytes como estão |
| `ModelCacheName` e `TextureCacheName` | o caminho de um modelo (`models/<nome>.nxmodel`) e o de uma textura (`textures/<nome>.ktx2`, com o nome da textura com a extensão que os modelos pedem, como `monster/pele.jpg`), sem conferir nada; o `muimport` grava o cache com eles |
| `ModelPathOf` e `ModelNameOf` | o caminho de um modelo a partir do nome, conferido (`monster/monster01` dá `models/monster/monster01.nxmodel`), e o nome de volta, sem `models/` e sem a terminação |
| `TextureFolderPathOf` | o caminho de uma pasta de texturas (`textures/<nome>`, sem a `/` do fim) |
| `CanLookForTexture` e `TexturePathIn` | se a textura de um material pode ser procurada numa pasta sem sair dela (não, com `/`, `\` ou `:` no nome, ou com o nome `.` ou `..`), e onde ela é procurada: `<pasta>/<nome>.ktx2` |

O `ModelPathOf` e o `TextureFolderPathOf` recusam, com o motivo, um nome que não forma um caminho do cache (`CheckCachePath` do [Assets](assets.md)).

## Como usar

O `ReadMaterialTags` do `muimport` (`MuImport/Convert/MaterialTagReading.hpp`) dá as marcas de um nome, e o `ConvertModel` as grava em cada material do modelo. O jogo vai ler o mesmo número do modelo do cache, com estas constantes.

O `muimport` usa os nomes para gravar o cache e para o `export`; ele diz qual arquivo original dá cada nome e recusa os nomes repetidos (`MuImport/App/CacheNames.hpp`). O visualizador vai usar os mesmos nomes no `--model` e no `--textures`.

## Fontes da central

| Comportamento | Fonte na central | Base |
|---|---|---|
| As letras no nome e o prefixo `hid` | `docs/specs/formatos/texturas-ozj-ozt.md` ("Achar o arquivo", só o prefixo `hid`, e "Texture Script", com os vetores) | `c405ae907` |

Os nomes do cache não reproduzem nada do original: são uma regra própria do Nexum.

## Invariantes relevantes

- **INV-03:** os significados são injetados. A engine guarda as marcas sem saber o que querem dizer, e só o módulo MU tem estes nomes.
- **INV-16:** as letras, o nome `mu_rgb_lights.jpg` e o prefixo `hid` vêm da spec da central, com os vetores dela.
- **INV-02 e INV-08:** os nomes do cache ficam no módulo MU, e não numa ferramenta, para o jogo usá-los sem depender do `muimport`; eles só dão caminhos do cache, e os formatos originais ficam no `muimport`.

## Testes

- **Os nomes do cache:** `Games/MuOnline/Tests/CacheNamesTest.cpp` (`muonline_tests`): as letras minúsculas, os caminhos de um modelo e de uma textura, o teste dos nomes dados ao `export`, que veio do `muimport` (etiqueta `[0003-CA-13]`), as recusas com o motivo exato e a busca da textura de um material. Que o nome da textura de um material acha o resultado da fonte dela é testado com o `muimport`, que conhece os formatos originais (`Tools/MuImport/Tests/CacheNamesTest.cpp`).
- **As marcas:** a área só tem as constantes. A leitura das marcas, com os vetores da central e os exemplos do plano da fatia 3, fica em `Games/MuOnline/Tools/MuImport/Tests/MaterialTagReadingTest.cpp` (`muimport_tests`).

## Itens provisórios

Nenhum. Quando cada marca vale no desenho fica para as fatias que desenharem os modelos.
