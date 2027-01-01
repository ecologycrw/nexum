# Módulo: MU, Assets

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O que os assets do MU significam para o jogo, e onde eles ficam no cache:

- **As marcas dos materiais:** o que o nome da textura de uma malha pede ao desenho. O [muimport](muimport.md) lê as marcas do nome uma vez e as grava no modelo do cache, onde a engine as guarda como 32 bits, sem saber o que querem dizer ([Assets](assets.md)).
- **Os nomes do cache:** onde ficam um modelo, uma textura e, de um mapa, a grade de alturas (desde a fatia 7), as de atributos (desde a fatia 8) e a do chão (desde a fatia 10) no cache, e onde o importador e o jogo os procuram. A regra saiu do `muimport` na fatia 4 (decisão 6 da spec), porque o jogo não pode depender de uma ferramenta (INV-02). Ela só conhece o cache: qual arquivo original dá cada nome continua no `muimport`, e os formatos originais nem aparecem aqui (INV-08, checagem `terms`).
- **O desenho das malhas no Classic:** o estado de cada malha, a partir das marcas, do canal alfa da textura e dos dados da figura (a malha escondida e a malha de brilho de um monstro), e a luz dos modelos, dos monstros (o chão mais a luz do nível visual) e dos personagens (a luz do próprio jogador, com o pulso do cabelo), com as regras da central. A engine recebe só um material neutro e os números da luz, sem saber que são do MU (INV-03). Os números de cada figura vêm do arquivo de dados, pelo leitor do `Mu/Characters` (`Games/MuOnline/Public/Mu/Characters/CharactersData.hpp`), e esta área só os recebe. O brilho e a força decididos pelos dados de cada item e de cada objeto dos mapas ficam de fora ([TD-0058](../TECH_DEBT.md) e [TD-0059](../TECH_DEBT.md)).
- **As regras das animações no Classic:** os números com que os clipes de todo modelo do MU tocam, que a engine recebe pelo `ClipRules` do [Animation](animation.md) sem saber que são do MU (INV-03). Saíram da engine na revisão da fatia 4.

A área não lê nenhum arquivo e não converte nada.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Assets`; usa o `Nexum::Render`, pelo material e pela luz neutros, o `Nexum::Animation`, pelas regras dos clipes, o `Nexum::Time`, pela duração do tick no pulso do cabelo, e o `Nexum::Assets`, que confere os caminhos do cache |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Assets/`: `MaterialTags.hpp`, `CacheNames.hpp`, `MeshDrawing.hpp` e `ModelAnimation.hpp`. O código fica em `Games/MuOnline/Private/Assets/`.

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

**Os nomes do cache** (`CacheNames.hpp`) são do próprio Nexum (o plano da fatia 3, "Os nomes no cache"; para as alturas, o da fatia 7, "As alturas no `muimport`"; para os atributos, o da fatia 8, "Os atributos no `muimport`"; e, para o chão, o da fatia 10, "O chão no cache"). Todo caminho é relativo ao cache, em UTF-8, com `/`, e só as letras ASCII viram minúsculas; os outros bytes ficam como estão, como no VFS.

| Função | O que dá |
|---|---|
| `SmallAsciiLetters` | o texto com as letras ASCII minúsculas e os outros bytes como estão |
| `ModelCacheName` e `TextureCacheName` | o caminho de um modelo (`models/<nome>.nxmodel`) e o de uma textura (`textures/<nome>.ktx2`, com o nome da textura com a extensão que os modelos pedem, como `monster/pele.jpg`), sem conferir nada; o `muimport` grava o cache com eles |
| `HeightFieldCacheName` | o caminho da grade de alturas de um mapa (`heights/<nome>.nxheight`; `heights/world1/terrainheight.nxheight` para `World1/TerrainHeight`), sem conferir nada; o `muimport` a grava com ele, e o chão em 3D a pede pelo mesmo nome ([MU: Ground](mu-ground.md#a-carga-de-um-mapa)) |
| `AttributeGridCacheName` | o caminho de uma grade de atributos de um mapa a partir de dois números, o da pasta do mapa e o da grade nela (`attributes/world1/terrain1.nxcells` para 1 e 1). Os dois costumam ser iguais; as variantes de estado de alguns mapas têm outro número de grade. O `muimport` a grava com ele, e a ferramenta do mapa a pede pelo mesmo nome |
| `AttributeGridNumbersOf` | o contrário: os dois números a partir do caminho, como ele vem do índice do cache. Só vale o caminho que o `AttributeGridCacheName` dá de volta para esses números; um zero na frente, um número que não cabe em 32 bits ou uma letra maiúscula não dá nenhum. A lista dos mapas o usa ([MU: MapTool](mu-maptool.md)) |
| `GroundGridCacheName` | o caminho da grade do chão de um mapa a partir do número da pasta dele (`ground/world1.nxtiles` para 1). Cada mapa tem uma só. O `muimport` a grava com ele, e o chão em 3D a pede pelo mesmo nome |
| `ModelPathOf` e `ModelNameOf` | o caminho de um modelo a partir do nome, conferido (`monster/monster01` dá `models/monster/monster01.nxmodel`), e o nome de volta, sem `models/` e sem a terminação |
| `ModelPathOfName` e `ModelNameOfPath` | a regra do nome que o `--model`, o visualizador e a lista dos modelos aceitam, nos dois sentidos (fatia 5): o caminho a partir do nome, que recusa também o nome vazio e o terminado em `/` (que nomeia uma pasta), com o motivo começado por quem pede o nome (`--model needs the name of a model...`); e o nome de volta a partir de um caminho do índice do cache, ou nenhum, quando o caminho não está em `models/`, não termina em `.nxmodel` ou não dá um nome aceito |
| `TextureFolderPathOf` | o caminho de uma pasta de texturas (`textures/<nome>`, sem a `/` do fim) |
| `TextureFolderOfModel` | a pasta de texturas da própria pasta do modelo (`textures/monster` para `monster/monster01`, e `textures` para um modelo no alto da pasta dos modelos), onde o visualizador procura quando não recebe o `--textures` |
| `CanLookForTexture` e `TexturePathIn` | se a textura de um material pode ser procurada numa pasta sem sair dela (não, com `/`, `\` ou `:` no nome, ou com o nome `.` ou `..`), e onde ela é procurada: `<pasta>/<nome>.ktx2` |
| `TexturePathsIn` | os lugares onde a textura de um material é procurada, um em cada pasta, na ordem delas; nenhum quando o nome sairia da pasta |

O `ModelPathOf` e o `TextureFolderPathOf` recusam, com o motivo, um nome que não forma um caminho do cache (`CheckCachePath` do [Assets](assets.md)). A regra do nome de um modelo fica num lugar só, o `ModelPathOfName`, usado pela linha de comando, pelo `Open` do visualizador e pela lista dos modelos ([MU: Viewer](mu-viewer.md)).

**O estado de cada malha** (`MeshDrawing.hpp`). O `StateOfMesh(malha, alfa do objeto, dados)` recebe a malha (`MeshOfModel`: o lugar dela no modelo, o índice da textura, que o importador guarda como o material, as marcas e o que o arquivo da textura diz) e o que os dados da figura decidem (`MeshesOfData`: a malha escondida, pelo lugar, e a de brilho, pelo índice da textura; vazio num modelo solto), e decide, nesta ordem, a da central (seções 5, 6 e 8.2 da spec de luz e materiais):

| Estado | Quando | Como é desenhada |
|---|---|---|
| `LeftOut` | o prefixo `hid` (a malha não tem textura), a letra `H` ou a malha escondida dos dados (o lugar da malha no modelo) | fora do desenho do corpo |
| `Glow` | a letra `R`, o nome `mu_rgb_lights.jpg` ou a malha de brilho dos dados (a malha cuja textura tem esse índice; nos modelos reais, o índice da própria malha), qualquer que seja a textura e o alfa do objeto | somada à imagem, os dois lados, testa e não grava a profundidade, sem o fator de direção; o alfa do vértice é 1 |
| `CutAndBlend` | a textura tem canal alfa, ou o objeto está abaixo de 0,99 de alfa (`kOpaqueObjectAlpha`) | misturada pelo alfa; o pixel com alfa (o do texel vezes o do vértice) até 0,25 some (`kCutAlpha`: o byte 63 some, e o 64 fica); os dois lados; grava e testa a profundidade, mesmo nas bordas semitransparentes |
| `Opaque` | o resto | sem mistura e sem recorte, só a frente, grava e testa a profundidade |

O estado vem do canal alfa da textura (`MeshTexture::hasAlpha`), nunca da marca "tem buracos" (`hasHoles`), que vai servir às camadas dos itens num marco futuro. A textura de "falta" da carga não tem canal alfa, então a malha sem textura no cache fica opaca. As marcas `N` e `S` não mudam nada aqui; `DC` e `DT` também não, e o `AsksForSecondCopy` diz quando quem desenha escreve um aviso no log, porque nenhum desenho faz a segunda cópia ainda e nenhum arquivo real tem essas marcas.

**A luz dos modelos.** O `DrawingOfMesh(estado, luz)` dá o `MeshMaterial` e a `MeshLight` de uma malha para a `SceneList` do [Render](render.md); ele recusa o `LeftOut` com um assert.

```
fator(N)        = max(0,8 × (N · L) + 0,4; 0,2)        // L = (1,3; 0; 2), fixo no mundo, sem normalizar
luz             = limitar(luz_do_corpo, 0, 1)          // o corte antes, como a placa de vídeo do original
cor_do_vértice  = limitar(luz × fator(N), 0, 1)        // com a luz do objeto ligada; desligada, só a luz
pixel           = textura × cor_do_vértice             // também no alfa
```

- A `kModelLight` tem a direção e os três números do fator, para a luz da cena. A conta é feita em espaço gama, como no Classic, e a luz não segue a câmera.
- O `ModelLighting` traz o que vem do mapa, do objeto e dos dados dele: a luz do corpo em cada cor (num modelo solto, 0,7, `kViewerBodyLight`: um monstro de nível 0 no chão do visualizador), a força do brilho (`BlendMeshLight`, 1 no desenho comum), o alfa do objeto (1 quando ele não está sumindo) e se a luz do objeto está ligada. Desligada, o fator de direção fica de fora e a cor fica chapada.
- No brilho, a cor é a luz do corpo vezes a força do brilho, sem o fator de direção, e o alfa é 1. Nas outras malhas, o alfa do vértice é o alfa do objeto. O corte da luz em [0, 1] fica na engine.

**A luz das figuras no visualizador** (seção 3 da spec de luz e materiais). O visualizador não tem mapa: a luz do chão é fixa em 0,5 nas três cores (`kViewerFloorLight`), como a central recomenda para o visualizador do M1 ([TD-0050](../TECH_DEBT.md)).

| Figura | Função | Luz do corpo | Força do brilho |
|---|---|---|---|
| monstro | `ViewerMonsterLighting(nível visual, força)` | o chão mais a luz do nível (`kLookLevelLights`, pelo `LightOfLookLevel`): nível 0, 0,2 (0,7 no total); nível 1, −0,4 (0,1); nível 3, 1,5 (2,0, cortada em 1 na engine) | a dos dados |
| personagem | `ViewerCharacterLighting(pulsa, ticks, α)` | a do próprio jogador, (1; 1; 1) (`kOwnPlayerLight`) | 1, ou o pulso do cabelo |

- Só os níveis 0, 1 e 3 têm luz na tabela, que é a única lista: o leitor do arquivo de dados recusa os outros por ela. Para um nível fora dela, o `ViewerMonsterLighting` não dá luz nenhuma.
- **O pulso do cabelo** (`HairGlowStrength(ticks, α)`, seção 9 da spec das animações): 0,7 + 0,1 × sen(0,001 × t), com t em milissegundos contado pelos ticks, 40 ms cada, mais a fração α do quadro. Os mesmos ticks e o mesmo α dão a mesma força: o desenho continua só lendo (INV-04). O pulso segue os ticks, e não o cursor da animação: no visualizador, a pausa segura a animação, e o cabelo continua pulsando. A conta é em `double`, para os milissegundos guardarem a fração depois de horas de ticks.

**As regras dos clipes** (`ModelAnimation.hpp`). O `kModelClipRules` dá ao `ClipRules` da engine os números da central para todo modelo do MU:

| Regra | Valor | O que faz |
|---|---|---|
| `stopBeforeEnd` | 0,01 | o clipe que para no fim fica em N − 0,01 |
| `frameAtZeroJumpsToEnd` | ligada | o quadro que termina o tick em 0 ou abaixo ganha N − 1: um clipe no 0 com velocidade 0 pula para N − 1 |
| `sameRotation` | 0,001 | a rotação da chave de baixo fica quando os 4 componentes das duas rotações diferem até 0,001 |
| `shortestBlend` | 0,000001 | a rotação da chave de baixo fica também quando a soma da mistura tem comprimento ao quadrado até 0,000001 |

## Como usar

O `ReadMaterialTags` do `muimport` (`MuImport/Convert/MaterialTagReading.hpp`) dá as marcas de um nome, e o `ConvertModel` as grava em cada material do modelo. O jogo lê o mesmo número do modelo do cache, com estas constantes.

O `muimport` usa os nomes para gravar o cache e para o `export`; ele diz qual arquivo original dá cada nome e recusa os nomes repetidos (`MuImport/App/CacheNames.hpp`). O visualizador ([MU: Viewer](mu-viewer.md)) usa os mesmos nomes no `--model` e no `--textures`, e o `TexturePathsIn` dá os nomes que a carga do [AssetLoading](asset-loading.md) tenta para cada textura.

O visualizador chama o `StateOfMesh` para cada malha, com o lugar dela, o material e o `hasAlpha` e o `hasHoles` da textura que a carga achou, sem dados de figura num modelo solto, num personagem e no corpo do Skeleton, e com a malha escondida e a de brilho dos dados num modelo de monstro, que o `MeshesOfMonster` do `Mu/Characters` dá (`Games/MuOnline/Public/Mu/Characters/MonsterDrawing.hpp`); deixa as malhas `LeftOut` fora da lista, põe a `kModelLight` na luz da cena e o `DrawingOfMesh` em cada `MeshDraw`, com a luz de um modelo solto, a do `ViewerCharacterLighting` num personagem ou a do `ViewerMonsterLighting` num monstro, com o nível visual e a força do brilho dele (`GlowStrengthOfMonster`, 1 sem malha de brilho). A tecla `L` desliga o `ModelLighting::lightOn`. Ele passa o `kModelClipRules` no `ClipTiming` de cada tick e no `DisplayedPose`. O leitor do arquivo de dados (`Games/MuOnline/Public/Mu/Characters/CharactersData.hpp`) aceita só os níveis visuais do `kLookLevelLights`, e o alvo `muonline_characters_data` confere essa promessa.

## Fontes da central

Todas com a base do cliente `c405ae907`:

| Comportamento | Fonte na central |
|---|---|
| As letras no nome e o prefixo `hid` | `docs/specs/formatos/texturas-ozj-ozt.md` ("Achar o arquivo", só o prefixo `hid`, e "Texture Script", com os vetores) |
| O efeito de cada letra no desenho (`hid`, `H`, `R`; `N`, `S`, `DC` e `DT`) | `docs/specs/formatos/texturas-ozj-ozt.md` ("Achar o arquivo" e "Texture Script") e `knowledge/render/2026-12-01-texture-script-animacao-e-skinning.md` ("efeito de cada código") |
| A luz dos modelos: L fixo no mundo, o fator de direção, o corte da luz do corpo antes de multiplicar, a luz desligada e a luz do corpo do visualizador | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seções 1 a 4 e os vetores) e `knowledge/render/2026-12-05-luz-e-materiais-dos-modelos-no-classic.md` |
| Os três estados das malhas, o limite 0,25 com "maior que", a profundidade de cada um, o alfa do objeto abaixo de 0,99 e a força do brilho | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seções 5 a 7 e "Valores comuns de `BlendMesh` e `BlendMeshLight`") |
| As regras dos clipes: a parada em N − 0,01, o salto do quadro 0 para N − 1 e os dois limites do pulo da mistura das rotações | `docs/specs/render/animacoes.md` ("2. O avanço e o modo de fim", "7. A mistura das poses" e os vetores do avanço a 25 FPS e do NLERP, atualizada em 2026-12-05 no commit `37a1ceb` da central) |
| A marca "tem buracos" (alfa até 63) não liga o recorte | `docs/specs/formatos/texturas-ozj-ozt.md` (a correção de 2026-12-05 em "Marca 'tem buracos'") |
| A malha escondida e a malha de brilho dos dados, na ordem do estado | `docs/specs/formatos/modelos-glb-e-json.md` ("Monstros por número") e `docs/specs/render/luz-e-materiais-dos-modelos.md` (seções 5, 6 e 8.2) |
| A luz do nível visual, a do próprio jogador e o chão de 0,5 do visualizador | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seção 3, os vetores e "Para uma engine moderna") |
| A força do brilho dos 3 monstros com brilho | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seção 6.1) e `knowledge/render/2026-12-16-respostas-da-fatia-6-laboratorio-e-original.md` |
| O pulso do cabelo do Dark Lord e do Lord Emperor | `docs/specs/render/animacoes.md` (seção 9 e os exemplos) e `docs/specs/render/luz-e-materiais-dos-modelos.md` (seção 8.5) |
| O que fica de fora: o brilho decidido pelos dados de cada item e objeto, os outros modos de mistura e os passes por situação | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seção 8) e `knowledge/render/2026-12-06-modos-de-mistura-fora-dos-tres-estados.md` |

Os nomes do cache não reproduzem nada do original: são uma regra própria do Nexum. A central avisa que nada da luz e dos materiais foi testado no jogo: a comparação de imagem com o original fica para o M3.

## Invariantes relevantes

- **INV-03:** os significados são injetados. A engine guarda as marcas sem saber o que querem dizer e recebe só o material, a luz e as regras dos clipes neutros; só o módulo MU tem estes nomes e números.
- **INV-16:** as letras, o nome `mu_rgb_lights.jpg`, o prefixo `hid`, os estados e a luz vêm das specs da central, com os vetores delas.
- **INV-02 e INV-08:** os nomes do cache ficam no módulo MU, e não numa ferramenta, para o jogo usá-los sem depender do `muimport`; eles só dão caminhos do cache, e os formatos originais ficam no `muimport`.

## Testes

- **Os nomes do cache:** `Games/MuOnline/Tests/CacheNamesTest.cpp` (`muonline_tests`): as letras minúsculas, os caminhos de um modelo, de uma textura e, de um mapa, da grade de alturas e da do chão, o teste dos nomes dados ao `export`, que veio do `muimport` (etiqueta `[0003-CA-13]`), as recusas com o motivo exato, o nome do `--model` nos dois sentidos (`[0005-CA-11]`), os números de uma grade de atributos a partir do caminho (`[0008-CA-13]`), a pasta do próprio modelo e a busca da textura de um material. Que o nome da textura de um material acha o resultado da fonte dela é testado com o `muimport`, que conhece os formatos originais, assim como o nome das alturas em cada modo (`Games/MuOnline/Tools/MuImport/Tests/CacheNamesTest.cpp`, `[0007-CA-06]`).
- **As marcas:** a área só tem as constantes. A leitura das marcas, com os vetores da central e os exemplos do plano da fatia 3, fica em `Games/MuOnline/Tools/MuImport/Tests/MaterialTagReadingTest.cpp` (`muimport_tests`).
- **O estado e a luz:** `Games/MuOnline/Tests/MeshDrawingTest.cpp` (`muonline_tests`): o `hid` e o `H` fora do desenho, o estado pelo canal alfa e nunca pela marca "tem buracos", o brilho do `R`, o objeto abaixo de 0,99, as marcas que não mudam o estado, a tabela da central de cada estado e o recorte em 63, 64 e 127 (CA-13 da fatia 4); os fatores da luz da central, a luz do monstro de nível 0, o corte da luz antes do fator, o brilho e a luz desligada (CA-21); e, com os monstros e as classes do arquivo de dados do repositório (CA-10 da fatia 6), a malha escondida antes do brilho, a malha de brilho pelo índice da textura, com os dados de cada monstro como o jogo os passa (`MeshesOfMonster` e `GlowStrengthOfMonster`, com a força 1 sem malha de brilho e o Skeleton sem as duas malhas), a luz do nível visual (a Ice Queen e o Elite Goblin), a luz do próprio jogador e o pulso do cabelo pelos ticks e pela fração do quadro.

- **As regras dos clipes:** `Games/MuOnline/Tests/ModelAnimationTest.cpp` (`muonline_tests`): a tabela da central do avanço a 25 FPS (CA-10), a parada em N − 0,01, o salto do quadro 0, também com a trava, e os vetores do NLERP com o pulo em 0,001 (CA-11), pela engine com o `kModelClipRules`.

## Itens provisórios

- [TD-0050](../TECH_DEBT.md): a luz do chão fixa em 0,5, sem mapa, o personagem sem as tintas dos efeitos e o objeto sem sumir.
- [TD-0058](../TECH_DEBT.md) e [TD-0059](../TECH_DEBT.md): o brilho dos objetos (M3) e dos itens (M8) só pela letra `R` e pelo `mu_rgb_lights.jpg`, sem os dados de cada um. O dos monstros já vem dos dados, e o visualizador o usa desde a fatia 6; num modelo solto, só a letra `R` e o nome valem, e os reflexos e os passes de cada situação ficam de fora ([TD-0051](../TECH_DEBT.md)).
- [TD-0066](../TECH_DEBT.md) e [TD-0067](../TECH_DEBT.md): o brilho do Ice Monster parado, sem rolar a textura (M3), e a força do brilho sem cair depois do fade-in (M4).
