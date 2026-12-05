# Plano da fatia 3: O importador de modelos e texturas

## Resumo para o dono

Primeiro vêm as checagens, para o importador já nascer com as regras certas, e as três correções pequenas. Depois, as bibliotecas, as peças da engine e os formatos do cache. Em seguida, os leitores do `muimport`, a conversão, o cache com o relatório e a exportação para glTF, cada parte com os seus testes. No fim, eu confiro os seus arquivos reais, começando pelo `check`, que não grava nada, e você abre três modelos no Blender.

## Abordagem

1. **As checagens** ([TD-0041](../../docs/TECH_DEBT.md), trava `scripts/checks/`). Esta é a primeira tarefa, antes de qualquer código do importador:
   - uma função única em `repository.py` diz se um caminho fica em `Games/<Jogo>/Tools/`. Ela compara as partes do caminho, porque o `*` dos padrões de hoje também aceita barras e liberaria pastas como `Games/MuOnline/Private/Tools/`;
   - a `terms` ganha uma exceção, válida só nessa pasta, para os nomes dos formatos originais. As outras palavras não mudam. O comentário do `forbidden_terms.txt` é atualizado;
   - a `cpp-rules` aceita `throw` e os relógios do sistema nessa pasta;
   - a `architecture` descobre as ferramentas e os jogos pelas pastas, e os alvos deles pelos `CMakeLists.txt`, sem uma lista escrita à mão. Ela passa a ler também `Tools/`, mas só para impedir que essa pasta dependa da ferramenta de um jogo. As ferramentas dos jogos continuam seguindo os donos das bibliotecas (INV-10). Entram o dono da `libjpeg-turbo` e o da `cgltf`, e a GLM passa a ser aceita no cabeçalho de matemática do Core;
   - a `structure` confere as ferramentas dos jogos (os cabeçalhos em `Public/<Ferramenta>/`, os testes e a entrada no build) e exige o bloco `if(NEXUM_AUTHORING)` para as ferramentas das duas pastas;
   - a docstring da `structure` passa a citar o ADR 0041, e os exemplos de `Tools/MuImport` nos testes das checagens passam para a pasta nova ou para outra ferramenta, conforme o caso.
2. **As três correções:**
   - **P-0024:** a `docs` lê também os `.py` e `.cmake` das pastas de teste, inclusive `scripts/checks/tests/`. No `.py`, ela usa o módulo `ast` do Python, que separa uma docstring de verdade de um texto de exemplo. Isso importa porque os testes da própria checagem têm etiquetas nos exemplos;
   - **P-0021:** a função que escreve as falhas como texto sai do `DoctestMain.cpp` para um arquivo comum, e o `FuzzSeedMain.cpp` também passa a usá-la. Um programa de teste com uma semente que falha de propósito tem limite de 30 segundos;
   - **P-0023:** eu listo no `tasks.md` todos os testes de recusa das fatias 0 e 1 e digo quais funções devolvem um motivo (`Result`) e quais não devolvem (`std::optional`). Só os primeiros mudam.
3. **Os ADRs:** o 0044 (os formatos do cache e o KTX2 sem a KTX-Software) e o 0045 (a recusa da `0x0E`).
4. **As bibliotecas:** o `vcpkg.json` (trava) e o THIRD_PARTY mudam juntos, porque a checagem `structure` compara os dois. Antes, eu leio as licenças nos pacotes instalados. No CMake, a `libjpeg-turbo` e a `cgltf` só são procuradas dentro de `if(NEXUM_AUTHORING)`. Da GLM, só são usados os cabeçalhos (`glm::glm-header-only`).
5. **As peças da engine:**
   - `Engine/Core`: o cabeçalho `Nexum/Core/Math.hpp`, com os nomes da engine para os tipos e as operações da GLM usados aqui; o `Sha256`, escrito à mão e conferido com valores de teste publicados; e o `ByteReader` e o `ByteWriter`, em little-endian, que conferem os limites antes de cada acesso. Com os leitores desta fatia, o mesmo código apareceria mais de três vezes ([Regra de três](../../docs/CONVENTIONS.md#regra-de-três)). A gravação `.mucap` e o protocolo ficam como estão;
   - `Engine/Platform`: o `EncodePng`, que grava um PNG na memória, com os mesmos limites do `SavePng`.
6. **O `Engine/Assets`,** que só depende do Core: o modelo, a textura e o índice, com a escrita, a leitura e um alvo de fuzzing cada. O formato aceita uma só forma de gravar cada conteúdo. Por isso, ler e escrever de novo um arquivo válido dá os mesmos bytes, e o fuzzing confere isso.
7. **A leitura dos modelos** (`Formats/Crypto` e `Formats/Model`): a cifra de mapa, a abertura do arquivo, a leitura do corpo e todas as conferências, sem converter nada.
8. **A conversão dos modelos** (`Convert`): os vértices com os dois ossos, os clipes e as marcas do material. As contas usam `double` e só são arredondadas para `float` na hora de gravar. Os números das marcas ficam em `Mu/Assets/MaterialTags.hpp`, no módulo MU, porque o jogo também vai usá-los. A pose de uma chave (`Output/KeyPose`) serve para achar as normais aproximadas e para exportar o glTF.
9. **As texturas** (`Formats/Texture` e `Convert`): o marcador `MUX`, os dois leitores, o recorte e o aumento até potência de 2. A `libjpeg-turbo` fica escondida em `Private/Formats/Texture`. Ela lê o cabeçalho primeiro, para em qualquer aviso, usa o cálculo mais preciso e tem limites de etapas, de memória e de pixels. A API dela não converte CMYK nem YCCK para RGB, por isso esses arquivos são recusados.
10. **Os comandos `check` e `import`:**
    - a lista dos arquivos é ordenada e não segue links de pasta. O programa só abre `.bmd`, `.OZJ` e `.OZT`, sem diferenciar maiúsculas. Dos outros, olha só o nome, o tamanho e a data;
    - o tamanho máximo de um arquivo de origem é de 128 MiB;
    - cada arquivo é convertido por uma função que só recebe bytes e devolve o resultado, um arquivo por vez. Assim, a memória usada não cresce com o tamanho da instalação;
    - o reaproveitamento usa o SHA-256 da fonte, a versão da conversão, a existência do resultado e o tamanho dele. As mensagens e as contagens ficam no índice, para o relatório continuar completo quando o arquivo não é refeito. Um índice inválido é recusado com o motivo e não apaga nada;
    - no começo e no fim, o `import` calcula uma impressão da lista, dos tamanhos e das datas dos arquivos da instalação. Ela só aparece no terminal. Se mudar, o programa termina com 1.
11. **O comando `export`** (`Output/GltfExport`): ele lê só o cache, então a conferência no Blender passa pelo formato da engine. As regras estão em "O glTF", abaixo.
12. **Os arquivos reais.** Primeiro o `check`, que mostra o tamanho do cache. Se passar de 10 GiB, eu paro e trago opções. Depois vêm as duas importações do CA-15 e a comparação das contagens. A única ferramenta que acessa a pasta é o `muimport`, e a sua saída não mostra o caminho dela. Uma diferença que dependa de como o original funciona para a fatia e vira pergunta para a central.
13. **As ferramentas da Khronos,** se a decisão 8 for aprovada. Elas conferem as amostras de conteúdo próprio e os três modelos do CA-16. Os arquivos feitos com os dados reais ficam só em pastas ignoradas pelo Git.
14. **A documentação** do CA-17.

## A organização do `MuImport`

As áreas sugeridas na [P-0026](../../docs/PROPOSALS.md) ficam dentro do formato dos módulos ([ADR 0022](../../docs/adr/0022-organizacao-do-repositorio.md) e [ADR 0043](../../docs/adr/0043-ferramentas-de-cada-jogo.md)):

```
Games/MuOnline/Tools/MuImport/
├── CMakeLists.txt
├── Public/MuImport/        os cabeçalhos, nas mesmas áreas de Private/
├── Private/
│   ├── Formats/
│   │   ├── Crypto/         a cifra de mapa
│   │   ├── Model/          a leitura do .bmd, sem converter
│   │   └── Texture/        as leituras do .OZJ e do .OZT e o marcador MUX
│   ├── Convert/            do formato do MU para os dados da engine
│   ├── Output/             o cache, a pose de uma chave e o glTF
│   ├── Report/             o resumo e o relatório
│   └── App/                as opções, os comandos e o Main.cpp
└── Tests/                  os testes e as sementes de fuzzing
```

- **As dependências:** `Formats` usa só o Core e a `libjpeg-turbo`. `Output` usa só a engine, sem nada do MU. `Convert` liga os dois, e `App` junta tudo. `Formats` e `Output` são alvos separados do CMake, e nenhum dos dois é ligado ao `MuOnline`. A revisão confere também que nenhum inclui cabeçalhos do outro.
- **`App`** não estava na sugestão. Ela separa as opções e os comandos da conversão.
- **As outras pastas** (`Terrain`, `Tables` e `Audio`) só nascem nas fatias delas.
- **Os nomes são do Nexum,** e não repetem os nomes de arquivos, classes e funções do MuMain que os achados citam como fontes (sala limpa).

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `nexum_core` | `Math`, `Sha256`, `ByteReader` e `ByteWriter`, com os testes |
| `nexum_platform` | `EncodePng`, com os testes |
| `nexum_assets` (novo, `Nexum::Assets`) | os três formatos do cache, com `nexum_assets_tests` e os alvos de fuzzing `nexum_assets_model`, `nexum_assets_texture` e `nexum_assets_cache_index` |
| `MuOnline` | `Mu/Assets/MaterialTags.hpp`, só com os números das marcas |
| `muimport_formats`, `muimport_output` e `muimport_tool` (novos) | as bibliotecas do `muimport`: as leituras; o cache e o glTF; e a conversão, o relatório e os comandos |
| `muimport` (novo) | o programa, só no build de desenvolvimento |
| `muimport_tests` e `muimport_gltf_tests` (novos) | os testes do `muimport`; o segundo lê o glTF com a `cgltf` |
| `muimport_model`, `muimport_ozj` e `muimport_ozt` (novos) | os alvos de fuzzing dos arquivos originais |
| `tests/support` | as falhas como texto, comuns ao `DoctestMain.cpp` e ao `FuzzSeedMain.cpp`, e o teste da semente que falha |
| testes das fatias 0 e 1 | os motivos exatos da P-0023 |
| `scripts/checks` (trava) | as checagens `architecture`, `terms`, `cpp-rules`, `structure` e `docs`, o `repository.py`, o `forbidden_terms.txt` e os testes |
| `vcpkg.json` (trava) e `CMakeLists.txt` | as três bibliotecas, o `Engine/Assets` e o `MuImport` dentro de `if(NEXUM_AUTHORING)` |

## Os formatos do cache

Tudo em little-endian. Os `float` têm 32 bits e são números finitos. Nos formatos do Nexum, um **texto curto** é um byte com o tamanho (de 0 a 255) e os bytes. Um **texto longo** usa 2 bytes para o tamanho (até 4.096). Os dois são UTF-8 válido, sem caracteres de controle. Bits e campos reservados valem 0. A leitura recusa qualquer outra coisa, inclusive bytes que sobram no fim.

### O modelo (`.nxmodel`), versão 1

**Cabeçalho (52 bytes):**

| Campo | Tamanho | Valor |
|---|---|---|
| marca | 8 | `4E 58 4D 4F 44 45 4C 1A` (`NXMODEL` e o byte `1A`) |
| versão do formato | 2 | `1` |
| reservado | 2 | `0` |
| versão da conversão | 4 | aumenta quando a mesma fonte passa a dar outro resultado |
| SHA-256 da fonte | 32 | do arquivo original inteiro |
| quantidade de blocos | 4 | `4` |

**Blocos,** nesta ordem, cada um com o tipo (4 letras ASCII), o tamanho do conteúdo (4 bytes) e o conteúdo:

| Bloco | Conteúdo |
|---|---|
| `SKEL` | a quantidade de ossos (2 bytes, até 1.024). Para cada osso: as opções (1 byte; o bit 0 diz que o osso é vazio), o pai (2 bytes, com sinal; −1 = raiz) e o nome (texto curto) |
| `CLIP` | a quantidade de clipes (2). Para cada clipe: as opções (1; o bit 0 trava X e Y da raiz) e a quantidade de chaves N (2). Depois, para cada osso que não é vazio, na ordem: N posições (3 `float`), N quaternions (x, y, z, w) e N ângulos de Euler (x, y, z, em radianos) |
| `MATL` | a quantidade de materiais (2). Para cada material: as marcas (4) e o nome da textura (texto curto) |
| `MESH` | a quantidade de malhas (2). Para cada malha: o material (2), a quantidade de vértices (4) e a de índices (4). Depois, os vértices, de 36 bytes cada: posição (3 `float`), normal (3 `float`), U e V, osso da posição (2) e osso da normal (2). No fim, os índices (4 bytes cada) |

**A leitura confere,** além das regras gerais:

- a marca, as versões, a quantidade, a ordem e o tamanho exato dos blocos;
- cada contagem contra os bytes que restam, antes de reservar memória;
- o pai de cada osso (−1 ou um osso da lista, sem ciclo). Um osso vazio é sempre raiz e não tem chaves;
- o material de cada malha, os dois ossos de cada vértice, a quantidade de índices (múltipla de 3) e cada índice.

As posições e as normais ficam no espaço do próprio osso. As marcas são 32 bits que a engine só guarda (significados injetados). O modelo sintético da central tem de ocupar **414 bytes**: 52 do cabeçalho, 22 do `SKEL`, 176 do `CLIP`, 24 do `MATL` e 140 do `MESH`. Cada total de bloco inclui os 8 bytes do tipo e do tamanho.

**As marcas do MU** (`Mu/Assets/MaterialTags.hpp`):

| Bit | Vem de | Marca |
|---|---|---|
| 0 | `R` e o nome exato `mu_rgb_lights.jpg` | pode dar brilho |
| 1 | `H` | escondida em alguns desenhos |
| 2 | `N` | sem reflexos |
| 3 | `S` | a textura pode se mover |
| 4 | `DC` | cópia em preto, sem textura |
| 5 | `DT` | cópia com textura |
| 6 | prefixo `hid` (minúsculas) | malha sem textura, escondida |

O cache só guarda quais marcas o nome tem. Quando cada uma vale no desenho fica para as fatias que desenharem, com as tabelas da central. As letras são lidas do nome original, antes da troca dos bytes por `%XX`.

### A textura (`.ktx2`)

É um subconjunto do [KTX 2.0](https://registry.khronos.org/KTX/specs/2.0/ktxspec.v2.html):

| Parte | Onde começa | Valor |
|---|---|---|
| identificador e cabeçalho | 0 | `vkFormat` 37 (`R8G8B8A8_UNORM`), `typeSize` 1, largura e altura de 1 a 16.384, `pixelDepth` 0, `layerCount` 0, `faceCount` 1, `levelCount` 1 e `supercompressionScheme` 0 |
| índice | 48 | as posições e os tamanhos das partes seguintes, sem dados de supercompressão |
| índice dos níveis | 80 | um nível, com o tamanho exato de largura × altura × 4 |
| descritor do formato (DFD) | 104 | 92 bytes: RGBA de 8 bits, cores primárias BT.709, transferência linear e alfa não multiplicado. A norma do KTX2 diz que um formato UNORM como este não deve usar a transferência sRGB. O linear indica que a placa não converte as cores, porque o Classic usa as texturas como estão (IV.9.2) |
| dados próprios (KVD) | 196 | 120 bytes, com as chaves nesta ordem: `KTXorientation` (`rd`, a origem no canto superior esquerdo), `KTXwriter` (`Nexum`) e `NexumTexture` |
| pixels | 316 | RGBA, linha por linha, de cima para baixo |

A norma exige as chaves em ordem, com um zero depois de cada nome, e alinha as entradas a 4 bytes. Os valores exatos do DFD vêm do *Khronos Data Format*, que será lido na implementação. O `ktx validate` confere o resultado, se a decisão 8 for aprovada.

**A chave `NexumTexture` (56 bytes):** versão dos dados (2, com o valor `1`); opções (2: bit 0, tem canal alfa; bit 1, liga o recorte); largura e altura da imagem original (4 cada); largura e altura lógicas (4 cada); versão da conversão (4); e SHA-256 da fonte (32).

A leitura só aceita esse formato exato. A imagem original e o tamanho lógico têm pelo menos 1 pixel de cada lado e cabem na imagem aumentada. O recorte só pode ligar numa textura com canal alfa. Uma textura de 2 × 2 tem de ocupar **332 bytes**. O canal alfa segue o tipo do arquivo: todo `.OZT` tem, mesmo opaco, e o `.OZJ` não, porque isso muda o desenho no original. A repetição e o filtro não entram, porque dependem de quem carrega a textura. As coordenadas ficam como no arquivo, mesmo fora de 0 a 1.

### O índice (`cache.nxindex`), versão 1

| Parte | Conteúdo |
|---|---|
| cabeçalho (20 bytes) | a marca `4E 58 43 41 43 48 45 1A` (`NXCACHE` e o byte `1A`), a versão (2, com o valor `1`), o reservado (2), a versão da conversão (4) e a quantidade de entradas (4) |
| cada entrada | o caminho da fonte (texto longo), o tamanho (8) e o SHA-256 dela (32), a situação (1), o tipo do resultado (1), o caminho (texto longo) e o tamanho (8) do resultado, as contagens e as mensagens |
| contagens | a quantidade (2). Para cada uma, o nome (texto curto) e o valor (8), na ordem dos nomes e sem repetição |
| mensagens | a quantidade (2). Cada uma é um texto longo, na ordem em que apareceu |

- **As situações:** `1` convertido, `2` outro conteúdo, `3` recusado por uma regra e `4` falhou. O módulo MU usa a `3` para "recusado como no original". **Os tipos:** `0` nenhum, `1` modelo e `2` textura. Só uma entrada convertida tem um resultado.
- **A ordem:** as entradas seguem os bytes do caminho da fonte, sem repetição. Os caminhos dos resultados também não se repetem.
- **Os caminhos** são relativos, com `/`. São recusados os que têm partes vazias, `.`, `..`, `:`, `\` ou caracteres de controle. O limite de leitura do índice é de 64 MiB.

**Os nomes no cache:** `models/<pasta>/<nome>.nxmodel` e `textures/<pasta>/<nome>.<jpg ou tga>.ktx2`. As letras ASCII ficam minúsculas, como no VFS de destino. O `.OZJ` vira `.jpg` e o `.OZT` vira `.tga`, que são as extensões que o modelo pede. Assim, dois arquivos com o mesmo nome e tipos diferentes não se misturam.

## O glTF

- **A conversão dos eixos,** da central: `(x, y, z)` vira `(x, z, −y)`, e o quaternion `(x, y, z, w)` vira `(x, z, −y, w)`. Ela vale para vértices, normais, ossos e chaves e não espelha o modelo. A escala não muda.
- **A pose de referência** é a primeira chave da primeira ação com chaves. Sem chaves, todos os ossos ficam na identidade. Os vértices vão para o espaço do modelo nessa pose, e cada matriz inversa de ligação (`inverseBindMatrices`) é a inversa do osso nela. Isso equivale a usar a identidade com os vértices no espaço dos ossos, que a central diz ser uma forma possível: `M × M_ref⁻¹ × (M_ref × v) = M × v`. Assim, o modelo aparece inteiro também em programas que não aplicam o esqueleto. A central recomenda não usar as posições cruas para calcular a caixa do modelo, e esta forma segue isso.
- **A normal** vai para o espaço do modelo girada pelo osso **dela**. Depois, ela segue o osso do vértice, como na fórmula da central, `Rvᵀ × Rn × n`. O glTF pede normais de tamanho 1: elas são normalizadas só na exportação, e uma normal nula vira (0, 1, 0), com aviso.
- **Os ossos** viram nós com os mesmos índices, abaixo de um nó raiz comum. Os ossos vazios são raízes na identidade. Um pai depois do filho segue a árvore normal. No caso conhecido, nenhuma malha usa esses ossos, e eles não têm filhos.
- **As animações** têm um canal de posição e um de rotação para cada osso que não é vazio. Cada chave dura 0,1 segundo. Quando o produto escalar de dois quaternions seguidos dá negativo, o segundo troca de sinal, só na exportação, para o giro ir pelo caminho mais curto.
- **Os materiais** usam o nome da textura. As imagens repetem e usam o filtro NEAREST, o padrão do MuMain para os modelos, segundo a central. Nas texturas com canal alfa, os dois lados aparecem. O recorte usa o limite 0,25. Sem recorte, o material é opaco.
- **Os nomes de textura** que tenham `/`, `\` ou `:`, ou que sejam `.` ou `..`, não são procurados. O terminal avisa, e a busca nunca sai do cache.

## Visão de destino

- **O `Engine/Assets`** ganha o VFS, a carga em segundo plano e os grupos de vida (IV.4), usando estes leitores. O `MuClient` nunca vê um formato original.
- **O modelo** já tem os dois ossos que o shader vai usar e os ângulos de Euler do giro da cabeça. A velocidade e o modo de fim ficam nos dados próprios ([ADR 0037](../../docs/adr/0037-dados-do-jogo-e-animacoes.md)). Mudanças no formato sobem a versão dele, e mudanças só no resultado, a da conversão. Nos dois casos, o dev importa de novo. O formato não guarda os índices originais dos vértices nem os vértices sem uso. Se um efeito precisar deles, eles entram numa versão nova.
- **As texturas** continuam em KTX2, e a compressão e os mipmaps entram na mesma estrutura, sem mudar os nomes. O tamanho original já fica guardado para quem não usar as bordas. A regra de aumento fora dos modelos é uma lacuna da central para depois do M1.
- **O `muimport`** recebe uma pasta nova em `Formats` para cada tipo de arquivo: as alturas e o relatório das tabelas e dos áudios ainda no M1, o `.att` na parte 2 do M2, os mapas no M3 e os áudios no M7. Como cada arquivo é convertido sozinho, a importação pode usar vários núcleos depois, sem mudar o resultado.
- **A pose de uma chave** passa para o `Engine/Animation` quando ele nascer, e o glTF passa a usá-la de lá.
- **A escolha automática da textura** nasce com o visualizador. Ler os JSONs da pasta liberada pede uma decisão sua antes, porque eles podem ser do MuMain.

## Simplificações provisórias

| Item provisório | Por que é provisório | Destino |
|---|---|---|
| As texturas em RGBA8, sem BCn nem mipmaps, e a leitura do KTX2 só para esse formato | a perda da compressão só se mede com a comparação de imagens, e os mipmaps dependem do desenho. O ADR 0042 continua valendo (decisão 4) | M3 |
| O fuzzing de 1 hora por alvo do importador ainda não roda; a CI roda 60 segundos | o M1 pede 1 hora antes de fechar, e ele ainda terá outras fatias. O TD-0026 continua cuidando dos alvos da rede, no M2 | M1 |
| A exportação só procura as texturas nas pastas pedidas | a regra depende da família do modelo, do mapa e da fase, e nasce com o visualizador | M1 |
| A pose de uma chave fica no `MuImport` | o `Engine/Animation` ainda não existe, e a exportação só usa chaves exatas | M1 |
| A importação usa um núcleo só, no build sem otimização | é mais simples e repetível. O report traz o tempo medido. Os workers nascem no M1, e os mapas, no M3, aumentam o trabalho | M3 |

## Decisões e dependências

- **ADRs novos:** o 0044 (decisões 2, 3 e 4) e o 0045 (decisão 1). O 0044 registra que a KTX-Software, prevista no [ADR 0033](../../docs/adr/0033-dono-de-cada-biblioteca-externa.md), não é usada agora. O ADR 0042 não muda.
- **Bibliotecas externas novas:** `libjpeg-turbo`, `glm` e `cgltf`, com os donos do ADR 0033 e a pasta do ADR 0043. A `zlib` e a `libspng` vêm junto com a `libjpeg-turbo`. O vcpkg baixa e compila o código delas. Na linha de base do vcpkg, o Linux não exige o NASM, então a CI não muda. No Windows, o próprio vcpkg o baixa se for preciso.
- **Formatos da engine:** os três desta página (decisão 3).
- **Contrato de rede:** não muda.
- **Travas:** `scripts/checks/` e `vcpkg.json` (decisão 6). Cada mudança ainda pede a sua confirmação na hora. As pastas `cmake/` e `.github/` e os presets não mudam: a CI lê a lista de alvos de fuzzing da pasta de build.
- **Downloads fora do projeto:** as ferramentas da Khronos, só com a decisão 8.
- **A trava da central:** a `guard-central` bloqueou uma busca do terminal, mas foi um alarme falso: um "C:" solto na mensagem foi lido como a pasta da busca. A trava não muda nesta fatia, e o plano não usa buscas do terminal na pasta real.

## Fontes da central usadas

Todas com a base do cliente `c405ae907` e a do servidor `b53c704c6`. Nenhum achado usado está como `revisar` ou `obsoleto`. Nenhum código do OpenMU é usado. As partes de opinião ("Para uma engine moderna") não são fonte de comportamento. As escolhas próprias do Nexum estão nas decisões e nos formatos acima.

| Comportamento | Fonte na central | Base |
|---|---|---|
| Abrir o `.bmd` e decifrar a versão `0x0C` | `docs/specs/formatos/modelos-bmd.md` ("Começo do arquivo", "Leitura passo a passo" e "Versão `0x0C`") e `docs/specs/formatos/atributos-de-terreno-att.md` (§4.1 e §4.3) | `c405ae907` |
| Ler e conferir o corpo do modelo | `docs/specs/formatos/modelos-bmd.md` ("Estrutura", "Leitura passo a passo", "Cuidados com os arquivos reais" e "Modelo sintético completo") e `knowledge/formatos/2026-12-01-bmd-bytes-cifras-e-casos-reais.md` (`consolidado`) | `c405ae907` |
| Pose, normal e frente dos triângulos | `docs/specs/formatos/modelos-bmd.md` ("Eixos e rotações", "Da chave à posição do vértice" e os vetores) e `knowledge/render/2026-12-01-pose-normal-uv-e-frente.md` (`valido`) | `c405ae907` |
| Ler as texturas, aumentá-las e o sentido do V | `docs/specs/formatos/texturas-ozj-ozt.md` ("Estrutura", "Ler a imagem", "Aumentar até potência de 2", "Vetores" e "Medições e casos incomuns") e `knowledge/formatos/2026-12-01-texturas-ozj-ozt.md` (`consolidado`) | `c405ae907` |
| As letras no nome e o prefixo `hid` | `docs/specs/formatos/texturas-ozj-ozt.md` ("Achar o arquivo", só o prefixo `hid`, e "Texture Script", com os vetores) | `c405ae907` |
| As contagens dos arquivos reais (CA-15) | as duas specs e os três achados acima | `c405ae907` |
| Os números que não são finitos: a troca nas chaves, o aviso acima de 1.000.000 e a recusa nos vértices, nas normais e nos UVs (desde a T27) | `docs/specs/formatos/modelos-bmd.md` ("Leitura passo a passo", com o `trocar_nao_finitos`, e "Cuidados com os arquivos reais", com o `Item/dark_05.bmd`) e `knowledge/formatos/2026-12-04-bmd-numeros-nao-finitos-dark-05.md` (`valido`) | `c405ae907` |
| Os nomes com bytes fora do ASCII: a codificação CP949, onde o original usa os nomes e por que o `%XX` não muda o jogo (desde a T27) | `docs/specs/formatos/modelos-bmd.md` ("Leitura passo a passo", com o `ler_nome`, "Cuidados com os arquivos reais" e "Nomes: codificação e uso") e `knowledge/formatos/2026-12-04-bmd-nomes-coreanos-cp949.md` (`valido`) | `c405ae907` |

## Suficiência das descrições

Em 2026-12-01, um script temporário, feito só com as descrições e dados sintéticos, refez os exemplos desta seção que têm valores calculados. **As 36 conferências bateram.** Nenhum arquivo do jogo foi lido. O script ficou fora do repositório, e os exemplos viram testes no `/implementar`.

**Dois casos não têm descrição,** e o Nexum usa regras próprias, que não imitam o original:

- avisos do decodificador de JPEG;
- JPEG em CMYK ou YCCK.

Os dois contam como falha. Se um arquivo real tiver qualquer um deles, a fatia para nesse ponto, e a pergunta vai para a central. Na T27, nenhum arquivo real teve.

**Os bytes fora do ASCII nos nomes** eram o terceiro caso. Na T27, 10 nomes de ossos tinham esses bytes, a fatia parou, e a central descreveu o caso em 2026-12-04 (veja "Fontes da central usadas"): os nomes estão em CP949, o original só procura ossos por nomes ASCII escritos no código, e nada muda no jogo se o importador guardar os bytes como `%XX` ou convertê-los para UTF-8. A spec da central sugere converter, e diz que o `%XX` em todos os bytes fora do ASCII "também é correto, só que ilegível". Com o "sim" do dono, o Nexum mantém a regra do CA-07 (cada byte fora do ASCII e cada `%` viram `%XX`, sem perda e com aviso), e a conversão para UTF-8 ficou numa proposta. O nome do modelo, com coreano em 1.622 arquivos reais e às vezes com nomes de pessoas, não é guardado, como a central recomenda.

**Os números infinitos ou NaN** eram o quarto caso. Na T27, o `Item/dark_05.bmd` tinha um, a fatia parou, e a central descreveu o caso em 2026-12-04 (veja "Fontes da central usadas"). O original lê as chaves sem conferir, mas nunca carrega esse arquivo, que não tem malhas. A regra é a que a spec da central dá ao importador, com o "sim" do dono: cada componente de uma chave (posição ou rotação) que não é finito toma o valor da chave anterior do mesmo osso e da mesma ação; na chave 0, o da primeira chave seguinte em que ele é finito; sem nenhuma, 0. Cada troca gera um aviso. Um componente finito acima de 1.000.000 ou abaixo de −1.000.000 fica como está, com aviso. Um vértice, uma normal ou um UV que não é finito continua recusado. As posições da raiz de uma ação travada continuam puladas, então não são conferidas.

### Comportamento: abrir o `.bmd` e decifrar a versão `0x0C`

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entra o arquivo; sai o corpo em claro | "Começo do arquivo" |
| Ordem dos passos | conferir a assinatura e a versão. Na `0x0A`, o corpo começa no byte 4. Na `0x0C`, ler o tamanho no byte 4 e decifrar a partir do byte 8, guardando cada byte cifrado para a chave seguinte. Não há Xor3 | "Leitura passo a passo" e §4.1 |
| Tempos (por tick, por quadro ou relógio de parede) | não se aplica: a conversão é offline | — |
| Limites e casos de erro | o arquivo tem pelo menos 4 bytes. Na `0x0C`, o tamanho fica entre 38 e o que resta do arquivo. Sem `BMD`, é outro conteúdo. Outra versão é erro. A `0x0E` é recusada pelo Nexum (decisão 1) | "Leitura passo a passo" |
| Números (tamanhos, offsets, tempos, códigos) | a chave fixa de 16 bytes, o começo `5E` e a soma `3D` | §4.1 |

Exemplos esperados, escritos só a partir da descrição (viram testes no `/implementar`):

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| `00 01 02 … 0F`, decifrados | `73 35 12 B6 96 5E 8B DD F2 61 0D F3 F3 75 9F 62` | central (§4.3), refeito |
| o modelo sintético nas versões `0x0A` e `0x0C` | 402 e 406 bytes, com os SHA-256 da central e o mesmo corpo de 398 bytes | central, refeito |
| um `0x0C` com o tamanho 37, ou 1 byte maior que o resto do arquivo | recusa do tamanho | calculado pela descrição |

### Comportamento: ler e conferir o corpo do modelo

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entra o corpo; saem as malhas, as ações e os ossos | "Estrutura" |
| Ordem dos passos | o cabeçalho, as malhas (vértices, normais, UVs, triângulos e nome), as ações e os ossos. Cada osso traz as posições e depois as rotações de cada ação. `Positions` é pulado. As conferências dos ossos e dos triângulos vêm no fim | "Estrutura" e "Leitura passo a passo" |
| Tempos (por tick, por quadro ou relógio de parede) | as chaves não têm tempo. A velocidade e o modo de fim não estão no arquivo | "Para que serve" |
| Limites e casos de erro | até 50 malhas, 200 ossos e 15.000 vértices por malha; nenhuma contagem negativa; 3 cantos por triângulo; índices válidos e nenhum ciclo entre os ossos. Cada caso incomum tem uma regra | "Leitura passo a passo" e "Cuidados com os arquivos reais" |
| Números (tamanhos, offsets, tempos, códigos) | 38 bytes no cabeçalho, 10 no da malha, 16 por vértice, 20 por normal, 8 por UV, 64 por triângulo e 32 por nome | "Estrutura" |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o corpo sintético | 398 bytes, as ações no byte 236 e os ossos no 266. `Positions`, com o valor 9, não aparece no resultado | central, refeito |
| um triângulo com os cantos `0, 0, 0` e o osso −8888 | o triângulo é descartado, com aviso, e a malha continua na lista | calculado pela descrição |
| um triângulo com os cantos `0, 1, 2` e o osso −8888 | recusa: um triângulo com área usa um osso inválido | calculado pela descrição |

### Comportamento: a pose, a normal e a frente dos triângulos

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram a chave, o vértice e a normal, cada um com o seu osso; saem a posição e a normal no espaço do modelo | "Pose dos ossos" e "Osso da normal" |
| Ordem dos passos | `R = Rz × Ry × Rx`, a matriz local é `T × R`, e a matriz do modelo é `pai × local`. O osso vazio usa a identidade. A normal usa só a rotação do osso dela | "Eixos e rotações", "Pose dos ossos" e "Osso da normal" |
| Tempos (por tick, por quadro ou relógio de parede) | a conversão e a pose usam uma chave exata, sem mistura | "Pose dos ossos" |
| Limites e casos de erro | a `BodyHeight`, a trava da raiz e o giro da cabeça não entram nesta pose. O pai depois do filho gera aviso. A frente segue `(p1 − p0) × (p2 − p0)`, sem olhar a normal | "Pose dos ossos", "Cuidados com os arquivos reais" e "Frente do triângulo" |
| Números (tamanhos, offsets, tempos, códigos) | ângulos em radianos, escala 1 e tolerância de 0,0001 nos testes da pose. O aviso da normal usa 0,1°, comparado com a ação 0, chave 0 | "Pose dos ossos", "Pose de três ossos" e "Osso da normal" |

Se a ação 0 não tiver chaves, a referência é a primeira ação que tiver. Essa extensão é do Nexum e só afeta o glTF e o aviso da normal.

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o vértice `(1, 2, 3)` no neto, na pose de três ossos | `(13,548101; 24,365706; 32,589994)` e, em glTF, `(13,548101; 32,589994; −24,365706)` | central, refeito |
| a normal `(0, 0, 1)` no filho, com o vértice no neto | no modelo, `(−0,642600; −0,038324; 0,765242)`; convertida para o neto, `(−0,783327; 0,445916; 0,433080)`; em glTF, na pose de referência, `(−0,642600; 0,765242; 0,038324)` | a primeira, da central; as outras, calculadas pela descrição |
| o modelo sintético, ação 0, chave 1, vértice `(1, 0, 0)` | `(0,877583; 2,479426; 0)` e, em glTF, `(0,877583; 0; −2,479426)` | calculado pela descrição |
| o triângulo sintético, na ação 0, chave 0 | frente para `(0, 0, 1)`; em glTF, para `(0, 1, 0)` | a primeira, da central; a outra, calculada pela descrição |

### Comportamento: ler as texturas e aumentá-las

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entra o arquivo; saem a imagem RGBA já aumentada, o tamanho lógico e o recorte | "Ler a imagem" |
| Ordem dos passos | ler o marcador, conferir o limite, abrir a imagem, calcular o recorte, aumentar até potência de 2 e calcular o tamanho lógico. O `.OZT` inverte as linhas uma vez, e o `.OZJ`, nenhuma. V = 0 é a linha de cima | "Ler a imagem", "Aumentar até potência de 2" e "Sentido do U e do V" |
| Tempos (por tick, por quadro ou relógio de parede) | não se aplica: a conversão é offline | — |
| Limites e casos de erro | 1.024 pixels por lado, vezes 2 ou 4 com o `MUX`. O `.OZJ` precisa ter mais de 24 bytes. O `.OZT` precisa de 22 bytes, 32 bits por pixel e todos os pixels. Um `.OZT` diferente dos reais gera erro ou aviso; o Nexum usa erro | "Estrutura" e "Ler a imagem" |
| Números (tamanhos, offsets, tempos, códigos) | prefixos de 24 e 4 bytes, pixels a partir do byte 22, recorte com alfa até 63 e bordas `(0, 0, 0, 255)` ou `(0, 0, 0, 0)` | "Estrutura", "Ler a imagem" e "Aumentar até potência de 2" |

Não há vetor de pixels para o JPEG, e a central explica por quê. O teste grava uma imagem própria em JPEG e a abre de novo, com tolerância. Isso confere o caminho da leitura, e não as cores do original.

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o `.OZT` de 2 × 2 da central | 38 bytes, com o SHA-256 da central. Saída `09 08 07 3F 0C 0B 0A 00 03 02 01 FF 06 05 04 40`, com o recorte ligado | central, refeito |
| (U, V) = (0,25; 0,25) nessa imagem | `09 08 07 3F` | central; confere com a saída refeita |
| 2.048 × 100 com `MUX` 2, e 1.025 × 10 sem marcador | 2.048 × 128, com tamanho lógico de 1.024 × 64; e recusa | central, refeito |
| 3 × 2, sem marcador | 4 × 2, com tamanho lógico de 4 × 2 | calculado pela descrição |
| os dois prefixos de `.OZJ` da central | os mesmos 40 bytes depois do prefixo | central, refeito |

### Comportamento: as letras no nome e o prefixo `hid`

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entra o nome da textura; saem os códigos. O prefixo `hid` é conferido à parte | "Texture Script" e "Achar o arquivo" |
| Ordem dos passos | achar o primeiro `_`, pegar até 4 caracteres antes do primeiro `.` e ler da esquerda para a direita. Um erro cancela todos os códigos | "Texture Script" |
| Tempos (por tick, por quadro ou relógio de parede) | não se aplica: o nome é lido na conversão. A textura que se move é do desenho | "Texture Script" |
| Limites e casos de erro | só valem letras maiúsculas. Um `_` sem código não dá marca. O nome exato `mu_rgb_lights.jpg` tem o efeito de `R`. Onde cada efeito vale fica para o desenho | "Texture Script" |
| Números (tamanhos, offsets, tempos, códigos) | `R`, `H`, `S` e `N` usam 1 caractere, e `DC` e `DT` usam 2, num total de até 4. O prefixo é `hid`, em minúsculas | "Texture Script" e "Achar o arquivo" |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| `a_DCR.tga` | `DC` e `R` | central, refeito |
| `a_RHSD.tga`, `a_r.jpg` e `corpo_azul_R.tga` | nenhum código | central, refeito |
| `a_R`, `a_DT.tga`, `a_.jpg` e `a_DX.tga` | `R`, `DT`, nenhum e nenhum | calculado pela descrição |
| `mu_rgb_lights.jpg` | só a marca "pode dar brilho" | direto da exceção descrita |
| `hid_a.jpg` e `Hid_a.jpg` | a marca da malha escondida só no primeiro; nenhum código de letra nos dois | direto da descrição |

Perguntas abertas para a central: nenhuma

## Riscos

- **Os arquivos reais terem casos que a central não mediu.** Ela leu todos os modelos, mas o achado das texturas não diz que os JPEGs foram abertos. O `check` mostra cada falha antes de gravar o cache, e nenhuma é aceita só para as contagens baterem.
- **Uma contagem diferente por causa do limite de 0,1° ou de um critério da central.** A conta usa `double`. Antes de concluir que há um erro, eu confiro o critério e os valores perto do limite. Os testes nunca são ajustados só para dar o número esperado.
- **O cache ficar grande.** O `check` mostra o tamanho antes de gravar, e acima de 10 GiB eu paro (decisão 4).
- **A importação demorar no build sem otimização.** O report traz o tempo medido. Se o `check` passar de 15 minutos, eu paro e trago opções antes de importar.
- **Um bit diferente entre os sistemas.** O seno e o cosseno podem variar entre as bibliotecas dos sistemas. As contas em `double` reduzem esse risco, mas não o eliminam. O teste dos bytes fixos roda nos 3 sistemas e, se divergir, eu paro e trago opções. A regra "a mesma entrada dá os mesmos arquivos" vale para o mesmo programa no mesmo sistema. As cores do JPEG não têm essa garantia entre sistemas.
- **A `libjpeg-turbo` sem os detectores do fuzzing.** O vcpkg a compila sem eles. O fuzzing vê melhor o nosso código do que o dela. Os limites, a parada no primeiro aviso e os testes com dados inválidos reduzem o risco, e o item de 1 hora antes de fechar o M1 cobre também esse leitor.
- **O código da `cgltf` acusar avisos ou erros nos detectores.** Ela só entra nos testes, como cabeçalho externo. Se um detector apontar um defeito nela, eu não desligo a checagem: paro e pergunto.
- **O nosso KTX2 fugir da norma.** A leitura e a escrita são nossas e podem repetir o mesmo erro. Por isso a decisão 8. Sem ela, o report registra esse limite.
- **O glTF ter a mesma falha na escrita e no teste.** A `cgltf` lê o arquivo com outro código, os valores esperados vêm da central, e o Blender é mais uma conferência independente.
- **Apagar o arquivo errado no cache.** Só saem os resultados do índice anterior, depois de conferir o caminho e resolver os links de pasta. Os testes tentam `..`, caminhos absolutos, links para fora e caches dentro e acima da instalação. Onde o sistema não deixar criar links, o teste conta como pulado, e não como aprovado.
- **As checagens liberarem demais, ou acusarem o código de hoje.** Cada regra tem casos aceitos e recusados, inclusive pastas com nomes parecidos, e a sabotagem onde houver risco real. Todas as checagens rodam no repositório antes do código do importador.
- **O material cliente do MuMain ou o caminho da pasta vazar.** O cache e os `.glb` ficam em `cache/` e `build/`, que o Git ignora. Antes de cada commit, eu confiro os arquivos incluídos. As sementes e os testes usam só conteúdo próprio, e os arquivos `.bmd`, `.OZJ` e `.OZT` dos testes só existem numa pasta temporária.
- **A CI ficar mais longa.** São 6 alvos de fuzzing novos, cerca de 6 minutos a mais, além da primeira compilação das bibliotecas. O report mede o tempo.
- **A fatia ser grande.** As tarefas são pequenas e seguem a ordem acima. Se um critério não couber, eu paro e proponho dividir a fatia, sem adiar nada em silêncio.

## Testes

| Critério | Como é provado |
|---|---|
| CA-01 | testes `[0003-CA-01]` em `scripts/checks/tests/`, com a sabotagem, e as checagens no repositório inteiro |
| CA-02 | o teste do CTest com a semente que falha, em `tests/support`, com a etiqueta `[0003-CA-02]` no script `.cmake` e limite de 30 s, nos 3 sistemas |
| CA-03 | os testes revistos, a lista no report e a sabotagem nos commits (verificação manual) |
| CA-04 | testes `[0003-CA-04]` em `scripts/checks/tests/test_docs_check.py`, com a sabotagem |
| CA-05 e CA-06 | testes `[0003-CA-05]` e `[0003-CA-06]` do leitor, com os vetores da central, cada recusa com o motivo exato e a sabotagem nas conferências de limites |
| CA-07 | testes `[0003-CA-07]` da conversão, da pose, da normal e das marcas, com os exemplos deste plano |
| CA-08 | testes `[0003-CA-08]` do modelo em `Engine/Assets/Tests`: os bytes fixos, a ida e a volta, as recusas e a sabotagem. As peças novas do Core, com os valores publicados do SHA-256, também levam essa etiqueta. A checagem `terms` confere a linha vermelha |
| CA-09 | testes `[0003-CA-09]` dos leitores de textura, do `MUX`, do recorte e do aumento, com a sabotagem nas conferências de limites |
| CA-10 | testes `[0003-CA-10]` da textura: os bytes fixos, a ida e a volta, as recusas e a sabotagem. O `ktx validate` é a verificação manual |
| CA-11 | testes `[0003-CA-11]` dos comandos numa instalação sintética, numa pasta temporária: a repetição, a atualização, a limpeza, os links, a proteção da instalação e o `check` sem nenhum arquivo gravado. Também testam o formato do índice e as recusas dele, com a sabotagem na proteção dos caminhos |
| CA-12 | testes `[0003-CA-12]` do relatório, dos arquivos reaproveitados e de cada código de saída |
| CA-13 | testes `[0003-CA-13]` com a `cgltf`: a pose, as chaves, as normais, as malhas, as texturas e os avisos. O `EncodePng` tem testes próprios, com a mesma etiqueta, em `Engine/Platform/Tests` |
| CA-14 | as sementes dos 6 alvos nos 3 sistemas e o passo "Fuzzing" da CI, como verificação manual no report |
| CA-15 | verificação manual com os arquivos reais, registrada no report sem o caminho da pasta |
| CA-16 | verificação manual no Blender e no glTF Validator, se a decisão 8 for aprovada |
| CA-17 | verificação manual dos documentos no fechamento e as checagens `docs` e `structure` em todo `verify` |

Os testes que precisarem de uma permissão do sistema, como criar links, dizem quando forem pulados. O report conta esses casos à parte.

## Diagramas

O caminho de um arquivo. O `check` para antes de gravar o cache, e o `export` só lê o cache:

```mermaid
flowchart LR
    A["arquivos originais<br/>(só leitura)"] --> F["Formats<br/>lê e confere"]
    F --> C["Convert<br/>MU → engine"]
    C --> O["Output<br/>grava o cache"]
    O --> K["cache/mu<br/>nxmodel · ktx2 · índice"]
    C --> R["Report<br/>resumo e relatório"]
    K --> E["Output<br/>exporta glTF"]
    E --> B["Blender"]
```

As dependências. O jogo nunca depende da ferramenta:

```mermaid
flowchart TB
    APP["MuImport: App, Convert e Report"] --> FMT["MuImport: Formats"]
    APP --> OUT["MuImport: Output"]
    APP --> MU["MuOnline<br/>marcas dos materiais"]
    FMT --> JPG["libjpeg-turbo"]
    FMT --> CORE["Engine/Core"]
    OUT --> ASSETS["Engine/Assets"]
    OUT --> PLAT["Engine/Platform"]
    MU --> CORE
    ASSETS --> CORE
    PLAT --> CORE
    CORE --> GLM["GLM<br/>só no cabeçalho de matemática"]
```
