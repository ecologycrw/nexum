# Módulo: MU, Assets

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O que os assets do MU significam para o jogo. Hoje são só os números das marcas dos materiais: o que o nome da textura de uma malha pede ao desenho. O [muimport](muimport.md) lê as marcas do nome uma vez e as grava no modelo do cache, onde a engine as guarda como 32 bits, sem saber o que querem dizer ([Assets](assets.md)). As fatias que desenharem os modelos decidem quando cada marca vale, com as tabelas da central. A área não lê nenhum arquivo e não converte nada.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Assets`, só com o cabeçalho |

Cabeçalho público em `Games/MuOnline/Public/Mu/Assets/MaterialTags.hpp`.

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

## Como usar

O `ReadMaterialTags` do `muimport` (`MuImport/Convert/MaterialTagReading.hpp`) dá as marcas de um nome, e o `ConvertModel` as grava em cada material do modelo. O jogo vai ler o mesmo número do modelo do cache, com estas constantes.

## Fontes da central

| Comportamento | Fonte na central | Base |
|---|---|---|
| As letras no nome e o prefixo `hid` | `docs/specs/formatos/texturas-ozj-ozt.md` ("Achar o arquivo", só o prefixo `hid`, e "Texture Script", com os vetores) | `c405ae907` |

## Invariantes relevantes

- **INV-03:** os significados são injetados. A engine guarda as marcas sem saber o que querem dizer, e só o módulo MU tem estes nomes.
- **INV-16:** as letras, o nome `mu_rgb_lights.jpg` e o prefixo `hid` vêm da spec da central, com os vetores dela.

## Testes

A área não tem testes próprios: ela só tem as constantes. A leitura das marcas, com os vetores da central e os exemplos do plano da fatia 3, fica em `Games/MuOnline/Tools/MuImport/Tests/MaterialTagReadingTest.cpp` (`muimport_tests`).

## Itens provisórios

Nenhum. Quando cada marca vale no desenho fica para as fatias que desenharem os modelos.
