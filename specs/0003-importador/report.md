# Relatório da fatia 3: O importador de modelos e texturas

## Resumo para o dono

O `muimport` existe. É a ferramenta do dev e só entra no build de desenvolvimento. Ele lê os modelos (`.bmd`) e as texturas (`.OZJ` e `.OZT`) da instalação do jogo, sem mudar nada nela, e grava tudo nos formatos da engine, numa pasta só dele (o cache). No fim, mostra um relatório com o que foi convertido, o que foi recusado e por quê. O comando `export` grava um modelo do cache em glTF (`.glb`), que abre no Blender com os ossos, as animações e as texturas.

Nos arquivos reais da pasta que você liberou, todos os números batem com a central: 5.179 modelos, 5.828 `.OZJ` e 1.819 `.OZT` convertidos, as 13 recusas que o jogo original também faz e nenhuma falha. Dois caches feitos do zero ficaram iguais byte a byte, com 1,10 GiB, e cada comando levou de 2 a 6 minutos. As duas ferramentas oficiais da Khronos aprovaram as texturas e os modelos gravados.

Por baixo, a fatia trouxe o módulo `Engine/Assets` (os três formatos do cache), a matemática, o SHA-256 e a leitura de bytes com limites no Core, a gravação de PNG na memória no Platform, as marcas dos materiais no módulo MU, seis alvos de fuzzing e as checagens que conhecem as ferramentas de cada jogo (saiu o TD-0041). Trouxe também as três correções aceitas (P-0021, P-0023 e P-0024). A janela do `MuClient` continua com o cartão de teste: desenhar os modelos fica para as próximas fatias do M1.

## Critérios de aceitação

As provas automáticas rodam em todo `py scripts/dev.py verify` e na CI. A última execução da CI antes do fechamento foi a [47513939468](https://github.com/ecologycrw/nexum/actions/runs/47513939468), do commit `0eed310`, com todo o código da fatia e as correções da revisão: verde nos 10 checks, com o fuzzing. O `verify` do fechamento, nesta sessão, está no fim desta seção.

| CA | Prova | Resultado |
|---|---|---|
| CA-01 | 29 testes com a etiqueta `[0003-CA-01]` em `scripts/checks/tests`: 6 em `test_terms_check.py`, 4 em `test_cpp_rules_check.py`, 2 em `test_repository.py`, 11 em `test_architecture_check.py` e 6 em `test_structure_check.py`. Eles cobrem a pasta exata `Games/<Jogo>/Tools/` (e `Games/MuOnline/Private/Tools/` com as regras do jogo), os nomes dos formatos só nas ferramentas, as exceções e os relógios do sistema, cada dependência proibida nos `#include` e nos alvos do CMake, os donos da GLM, da `libjpeg-turbo` e da `cgltf`, e o bloco `if(NEXUM_AUTHORING)`. A T01 teve 2 sabotagens e a T02, 8, todas falharam como deviam (corpo dos commits `48aac2e` e `e203441`). As checagens rodam no repositório inteiro em todo `verify` | passou |
| CA-02 | o teste `nexum_failing_seed_ends_its_test_at_once` (etiqueta `[0003-CA-02]` em `tests/support/CheckFailingSeed.cmake`) termina em 0,1 s, com a falha escrita no terminal e sem janela. Sabotado, a janela abriu e ele falhou aos 30 s (commit `3149cfd`). Roda nos 3 sistemas, na CI | passou |
| CA-03 | verificação manual na T05, com a lista em "A revisão dos testes de recusa (CA-03)", abaixo: 28 testes em C++, os testes gerados dos 613 pacotes e 7 recusas do `test_packetgen.py` passaram a conferir o motivo exato, e as recusas dos ganchos do Git e do `dev.py` também. Um teste da fatia 1 passava pelo motivo errado e foi corrigido. 5 sabotagens, todas registradas nos commits `b407c25` e `aa2b607`. Nenhum teste foi removido nem enfraquecido | confirmado |
| CA-04 | 7 testes com a etiqueta `[0003-CA-04]` em `scripts/checks/tests/test_docs_check.py`: a etiqueta que abre a docstring de um teste em Python e a que está sozinha num comentário de CMake valem; dentro de um texto de exemplo, de uma string ou de colchetes, não. 11 sabotagens (commit `2963529`). Desde então, a checagem `docs` acha as provas do CA-01, do CA-02 e do CA-04 desta fatia, que estão em Python e em CMake | passou |
| CA-05 | 29 testes com a etiqueta `[0003-CA-05]`: 3 em `MapCipherTest.cpp` (os 2 vetores da cifra da central), 10 em `ModelFileTest.cpp` (as versões `0x0A` e `0x0C` do modelo sintético da central, com os mesmos SHA-256 e o corpo de 398 bytes; a recusa própria da `0x0E`; o tamanho cifrado inválido; o arquivo sem `BMD` como outro conteúdo), 14 em `SourceModelTest.cpp` (cada recusa do corpo com o motivo exato) e 2 em `SourceModelAllocationTest.cpp` (nada é reservado antes de conferir as contagens). Os testes ficam em `Games/MuOnline/Tools/MuImport/Tests` | passou |
| CA-06 | 15 testes com a etiqueta `[0003-CA-06]` em `SourceModelTest.cpp`: cada caso incomum, com e sem aviso, inclusive a troca dos números das chaves que não são finitos e o número acima de 1.000.000, que fica (a mudança no CA-05 e no CA-06 aprovada na T27, commit `eb09d14`), e, desde a revisão, o limite de 100 avisos desses números por modelo (commit `d5fd4b9`) | passou |
| CA-07 | 26 testes com a etiqueta `[0003-CA-07]`: 5 em `MaterialTagReadingTest.cpp` (as marcas, com os vetores da central, `mu_rgb_lights.jpg` e o prefixo `hid`), 5 em `NameEscapingTest.cpp` (o `%XX` sem perda), 9 em `ModelConversionTest.cpp` (o modelo sintético dá 414 bytes, com o SHA-256 de uma conta feita à parte em Python, os dois ossos de cada vértice e os quaternions) e 7 em `KeyPoseTest.cpp` (a pose dos três ossos da central com tolerância de 0,0001, a normal num osso diferente, e os 5 erros de pose e os 3 de normal dando os valores errados da central) | passou |
| CA-08 | 41 testes com a etiqueta `[0003-CA-08]`: em `Engine/Assets/Tests`, 12 em `ModelTest.cpp` (os bytes fixos de um modelo de 340 bytes, iguais nos 3 sistemas, e cada recusa do plano com o motivo exato) e 2 em `ModelAllocationTest.cpp` (nenhuma reserva além dos bytes que restam); em `Engine/Core/Tests`, 9 em `ByteReaderTest.cpp`, 3 em `ByteWriterTest.cpp`, 10 em `MathTest.cpp` e 5 em `Sha256Test.cpp` (os valores da FIPS 180-2 e do NIST). A checagem `terms` confere em todo `verify` que o `Engine/Assets` não tem nenhum nome do MU nem dos formatos originais | passou nos 3 sistemas |
| CA-09 | 30 testes com a etiqueta `[0003-CA-09]`: 13 em `TgaTextureTest.cpp` (os pixels e as quatro amostras do `.OZT` de 2 × 2 da central, as recusas, o recorte com alfa até 63), 15 em `JpegTextureTest.cpp` (os dois prefixos da central dando os mesmos 40 bytes, alfa 255, o tamanho conferido antes da imagem, o aviso, CMYK e YCCK como falha) e um teste de memória para cada leitor. Os 7 exemplos do aumento e do `MUX` passam nos dois | passou |
| CA-10 | 15 testes com a etiqueta `[0003-CA-10]`: 10 em `Engine/Assets/Tests/TextureTest.cpp` (os 332 bytes de uma textura de 2 × 2, escrita e lida de novo, e cada recusa fora do subconjunto), 1 em `TextureAllocationTest.cpp` e 4 em `TextureConversionTest.cpp`. E a verificação manual com o `ktx validate` da Khronos (T28), em "As ferramentas da Khronos", abaixo | passou; o `ktx validate` aprovou |
| CA-11 | 63 testes com a etiqueta `[0003-CA-11]`. Em `Engine/Assets/Tests`, o índice (`CacheIndexTest.cpp`, 16, e `CacheIndexAllocationTest.cpp`, 2) e a origem no cabeçalho dos resultados (1 em `ModelTest.cpp` e 1 em `TextureTest.cpp`, da revisão). Em `Engine/Platform/Tests`, o `ReadPathStatus` (3) e o começo de um arquivo (2). No `MuImport`, o `check` e o `import` numa instalação sintética: a lista, os links e as junções, os nomes do cache e as colisões, a impressão da instalação, o reaproveitamento, a limpeza só dentro do cache e o cache dentro ou acima da instalação (`InstallationTest.cpp`, `InstallationCheckTest.cpp`, `InstallationImportTest.cpp`, `InstallationFingerprintTest.cpp`, `CacheFolderTest.cpp`, `CacheNamesTest.cpp`, `OptionsTest.cpp` e os testes de links). A verificação manual nos arquivos reais está no CA-15 | passou |
| CA-12 | 27 testes com a etiqueta `[0003-CA-12]`: 8 em `CommandsTest.cpp` (os códigos de saída 0, 1 e 2, inclusive a instalação que muda durante o comando), 6 em `ImportReportTest.cpp` (o resumo e o relatório completo), 5 em `FileConversionTest.cpp`, 4 em `ModelCountsTest.cpp` (as contagens do CA-15) e os outros nas texturas, nas opções e nos links | passou |
| CA-13 | 30 testes com a etiqueta `[0003-CA-13]`: 13 em `GltfExportTest.cpp`, que lê o `.glb` com a `cgltf` e confere a pose, a normal, as malhas, a frente do triângulo e as texturas com os valores da central nos eixos do glTF; 6 em `ModelExportTest.cpp` (o comando `export`, as pastas de `--textures` e as malhas `hid`); 4 em `KeyPoseTest.cpp` (a normal aproximada); 3 em `CacheFolderTest.cpp`; 3 em `Engine/Platform/Tests/PngTest.cpp` (o `EncodePng`); e 1 em `OptionsTest.cpp` | passou |
| CA-14 | os 6 alvos: `nexum_assets_model`, `nexum_assets_texture` e `nexum_assets_cache_index` (com 15, 18 e 23 sementes) e `muimport_model`, `muimport_ozj` e `muimport_ozt` (com 34, 26 e 21 sementes), todas de conteúdo próprio. O alvo do modelo converte, grava, lê de novo e, desde a T28, também exporta o glTF de cada entrada válida. As sementes rodam em todo `verify` e nos 3 sistemas. Verificação manual do passo "Fuzzing" da CI citada acima, no Linux com Clang: cada alvo rodou 61 s, sem falha, com 437.688, 1.171.981, 307.364, 76.875, 280.502 e 153.838 entradas | passou |
| CA-15 | verificação manual na T27, em "Os arquivos reais (CA-15)", abaixo | confirmado |
| CA-16 | verificação manual na T28: o glTF Validator não acha erro nem aviso nos três modelos (`monster/monster01`, `object1/tree01` e `item/sword01`) nem no modelo sintético. O teste no Blender é seu, nos passos 5 a 7 de "O que você deve testar" | o glTF Validator aprovou; no seu teste (2026-12-05), os três modelos abriram no Blender: "ambos carregaram corretamente, inclusive as texturas e a animação de cada um que foi exportada" |
| CA-17 | verificação manual dos documentos na T29 e de novo no fechamento, e as checagens `docs` e `structure` em todo `verify`: os ADRs [0044](../../docs/adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md) e [0045](../../docs/adr/0045-recusa-dos-modelos-da-versao-0x0e.md), com as linhas no índice; a [ARCHITECTURE](../../docs/ARCHITECTURE.md), com as ferramentas de cada jogo nas garantias das invariantes, e a [CONVENTIONS](../../docs/CONVENTIONS.md); as páginas novas [Assets](../../docs/modules/assets.md), com os três formatos byte a byte, [MU: Assets](../../docs/modules/mu-assets.md) e [MuImport](../../docs/modules/muimport.md), e as páginas `core` e `platform`; o [guia de desenvolvimento](../../docs/setup/DEV.md), com a seção do `muimport`, o [THIRD_PARTY](../../docs/THIRD_PARTY.md), com as cinco bibliotecas, e o [glossário](../../docs/GLOSSARY.md); o [TECH_DEBT](../../docs/TECH_DEBT.md), sem o TD-0041 e com o TD-0042 a TD-0046, cada um com destino; e as [propostas](../../docs/PROPOSALS.md), com o resultado da P-0021, da P-0023 e da P-0024 e os destinos das decisões 9 e 10. No fechamento, a conferência achou um número errado: o tamanho do cache estava como 1,13 GiB no STATUS, na página `muimport` e no `tasks.md`, e são 1,10 GiB (1.183.868.945 bytes); os três foram corrigidos | confirmado |

### Os arquivos reais (CA-15)

Na T27, em 2026-12-04, com o build de desenvolvimento no Windows e a pasta `Data` que você liberou. O caminho dela não aparece aqui, e nada da pasta entrou no repositório. A primeira rodada parou duas vezes para perguntar à central (ver "Desvios do plano"). Os números abaixo são os da segunda rodada (commit `39d8579`), que fechou a T27 (`d94e191`).

**Os comandos.** Em cada um, a impressão da instalação ficou igual no começo e no fim, e nada foi escrito no erro padrão:

| Comando | Tempo | Resultado |
|---|---|---|
| `check` | 4 min 54 s | terminou com 0; o cache teria 1.183.820.534 bytes |
| `import` num cache novo (A) | 5 min 41 s | terminou com 0; 12.826 arquivos convertidos |
| `import` num cache novo (B) | 5 min 57 s | terminou com 0 |
| `import` de novo no cache A | 2 min 6 s | terminou com 0; nenhum convertido, 12.995 reaproveitados, nenhum modelo nem textura regravado |

**Os resultados,** iguais nos quatro comandos e iguais aos da central: 12.995 arquivos abertos e 1.960 não abertos, nenhum link.

| Extensão | Convertidos | Outro conteúdo | Recusados como no original | Falhas |
|---|---|---|---|---|
| `.bmd` | 5.179 | 156 | 0 | 0 |
| `.OZJ` | 5.828 | 0 | 12 (8 sem JPEG depois do prefixo e 4 com mais de 1.024 pixels de lado) | 0 |
| `.OZT` | 1.819 | 0 | 1 (24 bits por pixel) | 0 |

**As medições dos modelos,** todas iguais às da central: 1.096 modelos `0x0A` e 4.083 `0x0C`; 9.225 malhas, em 5.163 arquivos, 147 delas com o prefixo `hid`; as marcas R 754, H 20, N 15, S 1, DC 0 e DT 0 (mais 12 malhas que brilham pelo nome `mu_rgb_lights.jpg`); 1.736.575 triângulos, 64 deles descartados, em 4 arquivos; 175.563 cantos com ossos diferentes, em 428 arquivos; 11.415 cantos com a normal aproximada, em 124 arquivos; raízes além da primeira em 987 arquivos; ossos vazios em 708; ossos com o pai vazio em 4; 2 ossos antes do pai, em 1 arquivo; e bytes depois do último osso em 65 arquivos.

**Os 215 avisos,** em 205 arquivos, todos de casos que a central descreve: 124 de normais aproximadas (um por arquivo), 65 de bytes que sobram, 12 dos 4 arquivos com o osso −8888 (triângulos, vértices e normais descartados), 2 de pais depois dos filhos, 10 de nomes de ossos fora do ASCII e 2 do `Item/dark_05.bmd` (o NaN trocado e o número de 2,03 × 10^34, que fica).

**A repetição:** os caches A e B ficaram iguais byte a byte, com 12.828 arquivos cada (12.826 resultados, o índice de 2.139.549 bytes e o relatório de 48.411 bytes), 1.183.868.945 bytes no total (1,10 GiB). A segunda importação no cache A só regravou o índice e o relatório, e o índice saiu igual byte a byte. A instalação não mudou.

**O tamanho:** 1,10 GiB, bem abaixo do limite de 10 GiB da decisão 4.

### As ferramentas da Khronos (CA-10 e CA-16)

Na T28, com o seu "sim" depois de ver os tamanhos e as licenças. As duas rodaram só neste computador, em pastas fora do projeto, sem instalar nada:

- **o `ktx` 4.4.2** (KTX-Software, Apache 2.0): a versão para Windows só vem como instalador, então a versão para Linux rodou descompactada no WSL. O SHA-1 publicado bate;
- **o glTF Validator 2.0.0-dev.3.10** (Apache 2.0, uma versão de pré-lançamento), para Windows.

**`ktx validate` (CA-10):** as 20 texturas convertidas das sementes do `.OZT` e do `.OZJ` e as 7.647 texturas do cache da T27 deram "Validation successful", cada uma só com o aviso `warning-7010` ("Custom key NexumTexture"), que é a chave dos dados próprios do Nexum e estava previsto desde a T12. Das 18 sementes da textura da engine, as 2 válidas passam. Das 16 feitas para o Nexum recusar, o `ktx` recusa 9 e aceita 7: o defeito dessas 7 está nos dados próprios do Nexum, nos bytes depois do fim ou nos pixels, que o `ktx validate` 4.4.2 não confere.

**glTF Validator (CA-16):** nenhum erro nem aviso nos 13 modelos próprios que o `export` aceita, com o sintético nas versões `0x0A` e `0x0C`, nem nos três modelos reais com as texturas (`monster/monster01`, `object1/tree01` e `item/sword01`, em `cache/t28`, fora do Git). Além do plano, os 5.178 modelos reais exportados sem texturas também passaram sem erro nem aviso. Ficaram só mensagens informativas: a coordenada de textura sem imagem, os ossos de um modelo sem malhas e 1.265 triângulos com um canto repetido, em 92 arquivos, que vêm dos próprios arquivos. O 5.179º modelo tem dois caracteres coreanos no nome, que chegam ao `muimport` como `??` ([TD-0013](../../docs/TECH_DEBT.md)), e por isso o `export` não o acha. A T28 também achou um defeito, corrigido (ver "Desvios do plano").

### A revisão dos testes de recusa (CA-03)

A T05 reviu todos os testes de recusa das fatias 0 e 1 que estavam na `main` no merge da fatia 1. Onde a função devolve um motivo, o teste confere o motivo exato. Onde o resto do texto vem do sistema (do SDL, do sistema operacional ou da biblioteca padrão), ele confere o texto inteiro até ali.

- **Mudaram** (conferiam nada ou só uma parte do motivo): `FrameArenaTest` (4 casos), `HandlePoolTest` (a reserva sem espaço), `VersionTest` (os 12 textos inválidos), `ConnectionTest` (a porta 0), `PngTest` (o arquivo e a pasta que não existem, o arquivo que não é PNG, a imagem vazia ou grande demais, o PNG enorme), `WindowTest`, `OffscreenTargetTest` e `TextureStoreTest` (o tamanho vazio ou grande demais), `CipherTest` (o bloco de 9 bytes), `ClientCodecTest` (o contador errado), `PacketExamplesTest` (a senha longa demais), `SessionTest` (o mapa antes dos dados do personagem), `FoundationScreenTest` (o depósito sem espaço), `NetworkTransportTest` (o Game Server que some e o Connect Server que recusa), os testes gerados dos 613 pacotes do OpenMU, o `PacketGenTest` (6 casos), o `ImageComparisonTest` (o pixel além da tolerância e o arquivo ilegível) e as 7 recusas do `test_packetgen.py`.
- **Já conferiam o motivo exato** e não mudaram: os outros casos com `Result`, listados no corpo do commit `b407c25`.
- **Ficaram com o começo do texto,** porque o resto vem do sistema: três casos do `ConnectionTest` (o servidor ausente, o host que não existe e a exceção da linha de rede).
- **Não devolvem motivo** (`bool`, `std::optional` ou campos): sem nada a conferir. A lista está no corpo do mesmo commit.
- **As travas em Python,** com o seu "sim" ("Corrigir agora (Recomendado)"): cada recusa dos ganchos do Git em `tests/hooks/test_git_hooks.py` conferia só o código de saída e passou a conferir também o texto exato; em `scripts/checks/tests/test_dev.py`, a recusa do GCC fora do Linux ou do build de desenvolvimento passou a conferir o texto exato (commit `aa2b607`).

**O teste que passava pelo motivo errado:** "[0001-CA-07] a Connect Server that refuses the connection ends the session with the reason" pedia a porta depois de o servidor de teste parar, e recebia 0. A sessão nem tentava conectar e terminava com "a connection needs a host and a port". Agora ele pega a porta antes e confere "could not connect to 127.0.0.1:PORT".

**As sabotagens:** sem a conferência da contagem, do cabeçalho ou do tamanho, o `FrameArena`, o `PacketFields` e o `Png` continuavam recusando, mas por outro motivo: os testes antigos teriam passado, e os novos falharam. Sem a conferência do contador, o `Cipher` aceitava a mensagem, e o teste falhou. Com os ganchos do Git quebrados numa cópia, os 6 testes antigos de recusa passaram e os 15 casos novos falharam.

### O `verify` do fechamento

Rodado em 2026-12-05, no Windows, sobre o código final e os documentos do fechamento, com `py scripts/dev.py verify`: tudo passou.

| Passo | Resultado |
|---|---|
| Formatação | OK |
| Build e testes (MSVC) | 64 passaram e 4 foram pulados, de 68 |
| Build e testes com sanitizers | 65 passaram e 4 foram pulados, de 69 |
| Build de jogador e testes | 48 passaram e 2 foram pulados, de 50 |
| Análise estática | 114 arquivos, nenhum problema |
| Checagens do repositório | OK: `docs`, `structure`, `architecture`, `cpp-rules` e `terms` |
| Testes das checagens e dos hooks | 220 e 33 testes em Python; `guard-bash` 128 de 128, `guard-central` 65 de 65, `session-start` 27 de 27 |

Os testes pulados não contam como aprovados. São o `muimport_link_tests`, porque a conta deste Windows não cria links simbólicos (a CI do Linux e do macOS o roda), e os testes `openmu_*`, que precisam do OpenMU de teste ligado e não são desta fatia. O Linux (Clang e GCC) e o macOS só são conferidos pela CI do PR.

## Paridade

A fatia não mede um nível novo. Ela prepara o **P2 (visual clássico)**: a leitura dos modelos e das texturas é conferida contra os exemplos e as medições da central. Resultado: todos os vetores batem nos testes (CA-05 a CA-07 e CA-09), e todas as medições dos 5.179 modelos e das 7.660 texturas reais batem (CA-15). Ainda não há comparação com imagens do original, que começa no M3. As cores do JPEG não têm vetor na central, porque cada decodificador pode dar uma cor um pouco diferente: essa diferença também será medida a partir do M3.

## Prova visual

Não se aplica: a janela do `MuClient` continua com o cartão de teste da fatia 0, e a prova visual dele (`visual_proof_0000_test_card`) continua passando nos 3 sistemas. A imagem aprovada não mudou. Os modelos são conferidos no Blender (CA-16), e essas imagens ficam fora do repositório público.

## Sala limpa

A fatia reproduz comportamento do original nas tarefas do `muimport` e das marcas dos materiais: a abertura e a cifra do `.bmd` (T14), o corpo do modelo e os casos incomuns (T15), as marcas do nome da textura (T16), a conversão (T17), a pose e a normal (T18), o fuzzing do modelo (T19), as duas texturas, o `MUX` e o aumento (T20 a T22), as recusas como no original (T23 a T25), o glTF com os eixos e a pose (T26) e os arquivos reais (T27 e T28). As outras tarefas são das checagens (T01 a T05), dos ADRs (T06), das bibliotecas (T07), da engine sem nada do MU (T08 a T13) e da documentação (T29). A checklist foi conferida para a T14 a T28:

- [x] Escrito a partir de specs e achados da central, listados no `plan.md`, e não do código do MuMain. O [plano](plan.md#fontes-da-central-usadas) lista as fontes, todas da base do cliente `c405ae907`: as specs `modelos-bmd.md`, `texturas-ozj-ozt.md` e `atributos-de-terreno-att.md` (a cifra de mapa) e os achados `consolidado` ou `valido` de 2026-12-01 e 2026-12-04. Nenhum achado usado está como `revisar` ou `obsoleto`.
- [x] Nenhum código do MuMain aberto durante a escrita. O hook `guard-central` bloqueia a pasta `Client/` da central. As consultas da T27 leram só as specs e os achados, pelo `/consultar-central`.
- [x] Nenhum nome de variável, comentário ou estrutura copiado do MuMain. Os nomes são do Nexum (`OpenModelFile`, `ReadModelBody`, `SourceModel`, `ConvertModel`, `PoseOfKey`, `OpenTgaTexture`, `OpenJpegTexture` e os outros). O nome do modelo, com coreano em 1.622 arquivos reais e às vezes com nomes de pessoas, não é guardado, como a central recomenda.
- [x] Constantes numéricas com a fonte citada numa spec. As versões `0x0A`, `0x0C` e `0x0E`, a chave da cifra de mapa, os prefixos de 24 e 4 bytes, o limite dos lados e o `MUX`, o alfa até 63 do recorte, as letras das marcas, o prefixo `hid`, o nome `mu_rgb_lights.jpg` e o limite de 1.000.000 nas chaves vêm das specs da central, citadas no plano. Os limites próprios (os 128 MiB de um arquivo e da memória do decodificador, as 500 etapas do JPEG, os 0,1° da normal aproximada, as 10 chaves por segundo do glTF e os 100 avisos por modelo) são escolhas da spec, do plano ou da revisão, e não imitam o original.
- [x] Código ou XML do OpenMU com o aviso da licença MIT. Nenhum código nem XML do OpenMU foi usado.
- [x] Nenhum asset do MuMain no commit. Nenhum `.bmd`, `.OZJ` ou `.OZT` está no Git, e o `cache/` fica fora dele (`.gitignore`). As sementes do fuzzing e os arquivos dos testes são de conteúdo próprio, escritos pelos testes (`Tests/SyntheticModel.hpp`, `Tests/ModelBodyWriter.hpp` e `Tests/JpegWriter.hpp`). O caminho da pasta dos arquivos reais não está em nenhum arquivo do projeto, e os arquivos de texto dela nunca foram abertos.
- [x] Lacunas levadas à central antes de implementar. No `/planejar`, as cinco perguntas foram respondidas pela central antes da spec, e 36 conferências dos exemplos bateram. Na T27, a fatia parou duas vezes (o NaN do `Item/dark_05.bmd` e os nomes de ossos em CP949), e só seguiu depois da resposta da central e da sua decisão. Os dois casos que a central não descreve (os avisos do decodificador de JPEG e o JPEG em CMYK ou YCCK) contam como falha, e nenhum arquivo real os tem.

## O que você deve testar

No Windows, com um terminal do PowerShell aberto na pasta do Nexum, na branch `fatia/0003-importador`. Nos passos 2 e 3, troque `CAMINHO_DA_PASTA` pelo caminho da pasta `Data` que você liberou. Mantenha as aspas e não ponha esse caminho em nenhum arquivo do projeto. Você também precisa do [Blender](https://www.blender.org/download/), que é gratuito.

1. Compile o build de desenvolvimento. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Confira os arquivos sem gravar nada. Leva uns 5 minutos:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe check --data "CAMINHO_DA_PASTA"
   ```

   No fim, confira:
   - `muimport check: 12995 files opened, 1960 not opened, 0 links and other entries not followed`;
   - na linha `bmd:`, `5179 converted, 156 another content`; na `ozj:`, `5828 converted` e `12 refused as the original game refuses them`; na `ozt:`, `1819 converted` e `1 refused`; e na `in all:`, `0 failed`;
   - a lista `Refused and failed files:`, com 13 linhas, todas `refused as the original game refuses it`;
   - `Warnings: 215, in 205 files.`;
   - `The cache would have 1183820534 bytes (1128.9 MiB). Nothing was written.`

3. Importe. Leva uns 6 minutos. No fim aparece o mesmo resumo, com `converted in this import: 12826`, e o relatório completo fica em `cache\mu\import-report.txt`:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
   ```

4. Rode o comando do passo 3 de novo. Agora leva uns 2 minutos, e o resumo mostra `converted in this import: 0` e `kept from the previous import, without converting them again: 12995`, porque nada mudou. Confira com o comando abaixo que o programa terminou bem. O número que aparece é 0:

   ```powershell
   $LASTEXITCODE
   ```

5. Exporte um monstro, um objeto de mapa e um item. Cada um termina com uma linha `The glTF was written, with ...`: o monstro tem 45 ossos, 14 malhas, 7 animações e 14 imagens; a árvore, 16 ossos, 2 malhas, 1 animação e 2 imagens; e a espada, 1 osso, 1 malha, 1 animação e 1 imagem. Antes dela, o terminal avisa que as animações tocam a 10 chaves por segundo, que não é a velocidade do jogo:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe export --cache cache\mu --model monster/monster01 --textures monster --out build\monstro.glb
   ```

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe export --cache cache\mu --model object1/tree01 --textures object1 --out build\arvore.glb
   ```

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe export --cache cache\mu --model item/sword01 --textures item --out build\espada.glb
   ```

   Os mesmos três arquivos, já conferidos pelo glTF Validator, também estão em `cache\t28`, se você quiser pular os passos 2 a 5.

6. No Blender, apague o cubo inicial. Depois, use **File > Import > glTF 2.0 (.glb/.gltf)** e escolha `build\monstro.glb`. Com o mouse sobre a cena, aperte `Home` para ver o modelo inteiro. Para ver as texturas, escolha **Material Preview** no canto superior direito da cena. Aperte a barra de espaço para tocar a animação.
7. Confira se o modelo está inteiro, em pé e com as texturas no lugar, e se a animação do monstro toca. Compare com o que você lembra do jogo e me conte qualquer parte espelhada, torta ou trocada. Repita com a árvore e a espada, cada uma num arquivo novo do Blender.
8. Teste uma pasta errada. O `muimport` recusa gravar o cache dentro da pasta de origem e mostra `muimport: the cache is the folder of the installation or is inside it, and the importer never writes in the installation`. Este teste usa a pasta `docs` do Nexum no lugar da instalação, e nada é gravado:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data docs --cache docs\cache
   ```

   Depois, o `$LASTEXITCODE` dá 2.

9. No [PR #17](https://github.com/ecologycrw/nexum/pull/17), confira que os 10 checks estão verdes. Antes de aprovar, leia o "Resumo de segurança do PR" (a página "Summary" da execução da CI). Ele lista as travas e os documentos explicados em "Travas alteradas e testes removidos", abaixo, "Testes removidos: 1" (um teste trocado por outro mais amplo, explicado na mesma seção) e nenhum `NOLINT` novo.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela. Basta contar o que viu. Se quiser, apague a pasta `cache\mu` no fim. Para usá-la de novo, é só importar outra vez. As pastas `cache\t27-a`, `cache\t27-b` e `cache\t28` são da T27 e da T28 e também podem ser apagadas depois do seu teste.

## Desvios do plano

- **A troca dos números das chaves que não são finitos** (T27, commit `eb09d14`). A spec recusava qualquer infinito ou NaN. O `Item/dark_05.bmd` tem um NaN numa chave, e a fatia parou para perguntar à central. Com a resposta e o seu "Aprovo, seguir a central", o CA-05 e o CA-06 mudaram: o número da chave toma o valor da chave anterior, com aviso, e um número acima de 1.000.000 fica como está, com aviso. Vértices, normais e UVs que não são finitos continuam recusados.
- **Os nomes de ossos em coreano ficam com `%XX`** (T27). A fatia parou de novo, e a central disse que eles estão em CP949 e que o original só procura ossos por nomes ASCII. Você escolheu "Manter o %XX e fechar a T27", e a conversão para UTF-8 virou a [P-0029](../../docs/PROPOSALS.md).
- **O `export` recusa a pose além do maior `float`** (T28, commit `b46cd73`). O glTF Validator rodou nas sementes, e o `export` de uma delas parava o programa: a pose soma as chaves ao longo dos ossos e pode passar do maior `float`. Agora o modelo é recusado com o motivo, e o `export` termina com 1. O alvo `muimport_model` também passou a exportar o glTF.
- **Peças fora do plano** (achado M3 da revisão):
  - o `ReadPathStatus` do `Engine/Platform` (T24), para ler o tamanho e a data dos arquivos sem abri-los, porque as funções do `std::filesystem` disparam um alarme falso da análise estática no MSVC;
  - a conferência dos blocos do PNG antes do SDL (commit `237ccf2`, fora das tarefas): o fuzzing da CI achou um PNG de 84 bytes que fazia o leitor da fatia 0 pedir 2 GiB;
  - o `ReadFileStart` do Platform e o `ParseModelOrigin` e o `ParseTextureOrigin` do Assets (revisão, commit `9afbec8`), para o `import` conferir a origem no cabeçalho de um resultado antes de reaproveitá-lo, sem mudar os formatos.
- **Regras próprias, além da central e do plano,** todas descritas nas páginas dos módulos:
  - no modelo: um aviso para os bytes depois do corpo cifrado da `0x0C` (T14); um aviso para cada vértice ou normal removido com um osso que não existe, e a trava da raiz diferente de 0 e de 1 conta como travada (T15); os caracteres de controle também viram `%XX` (T16); a malha usa a textura do seu próprio índice (T17); a pose usa o quaternion e calcula o pai depois do filho antes dele, e a normal aproximada é decidida por par de ossos (T18); no máximo 100 avisos dos números das chaves em cada modelo (revisão);
  - nas texturas: os campos do `.OZT` que o CA-09 não lista não são conferidos, e os bytes depois dos pixels são aceitos sem aviso (T20); os limites do decodificador do JPEG (500 etapas, 128 MiB e o número de pixels do cabeçalho), o JPEG só com tabelas recusado e o JPEG de 12 bits como falha (T21); uma versão da conversão só para modelos e texturas, e o canal alfa decidido pela leitura (T22); desde a revisão, o `.OZT` confere primeiro o que o original lê (os bits por pixel e os lados);
  - nos comandos: os links de arquivo também não são seguidos, uma instalação que não é pasta termina com 2, e a leitura nunca mostra a pasta da instalação (T23); a comparação do cache com a instalação não diferencia maiúsculas ASCII, e o índice novo é gravado num arquivo próprio antes de tomar o lugar do anterior (T24); o relatório é gravado depois do índice (T25); no glTF, o material não é metal, as ações sem chaves e as malhas sem triângulos ficam de fora, e cada animação se chama `clip N` (T26).
- **Outras mudanças de lugar ou de nome:** a função do caminho em UTF-8 dos testes foi para `tests/support` (T05, regra de três); o modelo dos testes gerados do `packetgen.py` também mudou (T05); o programa `muimport_allocation_tests` não estava na tabela de alvos do plano (T15); a textura de 2 × 2 da central, com quatro cópias nos testes, foi para `Tests/KnowledgeCenterTexture.hpp` (T24).
- **Nenhum ADR além do 0044, do 0045 e do 0046.** As outras decisões seguem a spec de referência ou são detalhes da implementação, registrados aqui e no [tasks.md](tasks.md).

## Revisão

A revisão independente (2026-12-05, sobre o commit `6d11bd4`) foi dividida entre três revisores com contexto limpo, porque o diff tinha 382 arquivos. Nenhum achou nada crítico. Eles acharam 3 importantes e 17 menores. Os dois importantes de código foram corrigidos, com testes e sabotagem. O importante da documentação foi resolvido com a sua decisão e o ADR 0046. Dos menores, 10 foram corrigidos, 1 foi corrigido em parte, 1 virou proposta, 1 foi feito neste fechamento e 4 ficam explicados aqui. As correções vão até o commit `f27d5e6`. O detalhe de cada achado está na seção "Revisão" do [tasks.md](tasks.md).

**Importantes:**

1. **Um `.bmd` com muitos números ruins nas chaves parava o `check` e o `import` inteiros** (revisor dos leitores). Corrigido: no máximo 100 avisos desses números por modelo, e os outros são contados num aviso só (`d5fd4b9`). Os números da T27 não mudam.
2. **Depois de uma importação interrompida, um resultado errado do mesmo tamanho podia ficar no cache como certo** (revisor dos comandos). Corrigido: o `import` confere a fonte e a versão da conversão no cabeçalho do resultado antes de reaproveitá-lo (`9afbec8`).
3. **O commit `8e8903d` alterou textos sem registro da decisão** (revisor da documentação). Você confirmou que a mudança foi decisão sua, e o [ADR 0046](../../docs/adr/0046-revisao-dos-textos-pelo-dono.md) registra que os textos foram alterados por decisão sua.

**Menores corrigidos:** o `ReadPathStatus` prometia seguir os links e no Windows não segue; comentários e textos de testes partidos pela formatação; um `.OZT` que o original recusa saía como falha quando também tinha outro defeito; quatro testes com a etiqueta do critério errado; o teste das versões desconhecidas sem o motivo exato; um comentário sobre os avisos de um corpo recusado; a leitura do índice seguindo um link; o teste do limite do `ReadResult` sem o motivo inteiro; a mensagem do índice inválido sem dizer como sair do problema; e a página `muimport` e o `ModelExport` com textos desatualizados (commits `22dc316`, `4a62123` e `9afbec8`).

**Corrigido em parte:** os comentários públicos mal quebrados foram corrigidos; os ajudantes repetidos nos testes (`Make`, `FirstBytes` e o montador de `.OZT`) ficam, porque só existem nos testes.

**Virou proposta:** a checagem `terms` contornada com números em binário (`0b1100'0010` no lugar de `0xC2`), que é a [P-0031](../../docs/PROPOSALS.md), porque a correção muda uma trava.

**Feito neste fechamento:** a seção "Agora" do STATUS, que era um parágrafo de milhares de caracteres, virou um resumo curto, com links.

**Ficam explicados aqui:**

- as quatro peças fora do plano, em "Desvios do plano";
- a contagem das normais aproximadas não tem limite de custo. Só um arquivo forjado na instalação do próprio dev a deixaria lenta; nos arquivos reais, cada comando levou de 2 a 6 minutos;
- renomear um arquivo trocando só a maiúscula de uma letra fora do ASCII, num disco que não diferencia maiúsculas, deixa no índice um resultado que não existe. A importação seguinte corrige;
- um erro do sistema ao abrir o cache termina com 2, como uma linha de comando errada. Separar os dois casos mudaria os códigos de saída do CA-12.

## Travas alteradas e testes removidos

**Travas alteradas.** Pela comparação do `git diff --name-only main...HEAD` com a lista de travas do `AGENTS.md`, mudaram 20 arquivos de trava:

| Trava | O que mudou | Aprovação do dono |
|---|---|---|
| `scripts/checks/forbidden_terms.txt`, `scripts/checks/nexum_checks/repository.py`, `terms_check.py` e `cpp_rules_check.py`, e os testes `test_terms_check.py`, `test_cpp_rules_check.py` e `test_repository.py` | a pasta exata `Games/<Jogo>/Tools/` nas checagens: a `terms` aceita ali os nomes dos formatos originais, e a `cpp-rules` aceita exceções e relógios do sistema nas ferramentas (T01, `48aac2e`, TD-0041) | decisão 6 da spec, aprovada em 2026-12-01, com a confirmação na hora de cada edição |
| `scripts/checks/nexum_checks/architecture_check.py` e `structure_check.py`, e os testes `test_architecture_check.py` e `test_structure_check.py` | os jogos e as ferramentas achados pelas pastas e pelo CMake, cada dependência proibida, os donos da GLM, da `libjpeg-turbo` e da `cgltf`, o formato das ferramentas dos jogos e o bloco `if(NEXUM_AUTHORING)` (T02, `e203441`, TD-0041) | decisão 6 da spec, aprovada em 2026-12-01, com a confirmação na hora de cada edição |
| `scripts/checks/nexum_checks/docs_check.py` e o teste `test_docs_check.py` | a `docs` acha as etiquetas dos critérios também nos testes em Python e em CMake (T03, `2963529`, P-0024) | decisão 6 da spec, aprovada em 2026-12-01, com a confirmação na hora de cada edição |
| `tests/hooks/test_git_hooks.py` e `scripts/checks/tests/test_dev.py` | os testes de recusa dos ganchos do Git e do `dev.py` passaram a conferir o texto exato da recusa (T05, `aa2b607`, P-0023). Os ganchos não mudaram | "Corrigir agora (Recomendado)", em 2026-12-03, com a confirmação na hora de cada edição |
| `vcpkg.json` | a `libjpeg-turbo`, a `glm` e a `cgltf` (T07, `f3ed20f`) | decisões 2 e 6 da spec, aprovadas em 2026-12-01, com a confirmação na hora da edição |
| `docs/referencia/especificacao-engine-propria-caminho-b.md` e `docs/referencia/README.md` | a cópia da spec de referência trocada pela versão da central de 2026-12-03, com o hash novo (`9cd1b2d`, P-0027) | a seu pedido, em 2026-12-03 |
| `AGENTS.md`, `.claude/agents/revisor.md` e `docs/referencia/README.md` | alterados por decisão sua, no commit `8e8903d` ([ADR 0046](../../docs/adr/0046-revisao-dos-textos-pelo-dono.md)) | a sua revisão dos textos de 2026-12-03, confirmada na revisão ("Sim, foi minha") |

O resumo de segurança do PR lista também os documentos do dono `docs/ROADMAP.md`, `docs/VISION.md` e `docs/VISUAL.md`, que não são travas. O ROADMAP mudou no `/planejar`, para pôr a fatia 3 em "Agora", com a aprovação da spec (2026-12-01). Os três também foram alterados por decisão sua, no commit `8e8903d` (ADR 0046). O resumo não lista nenhum `NOLINT` novo.

**Testes removidos:** nenhum teste foi apagado nem enfraquecido. O resumo de segurança conta 395 testes adicionados e 1 removido: o `test_the_tools_may_use_anything`, de `test_architecture_check.py`, que dizia que uma ferramenta de `Tools/MuImport` podia usar qualquer coisa. Na T02, com o `MuImport` movido para `Games/MuOnline/Tools/` ([ADR 0043](../../docs/adr/0043-ferramentas-de-cada-jogo.md)), ele foi trocado pelo `test_the_tools_folder_may_use_the_layers_the_games_and_any_library`, que confere os mesmos `#include` e as mesmas dependências e mais outros (um segundo jogo, o kit e a `libjpeg-turbo`). As regras novas que limitam as ferramentas têm testes próprios, com a etiqueta `[0003-CA-01]`.

## Itens provisórios

**Criados** em [TECH_DEBT.md](../../docs/TECH_DEBT.md), cada um com o destino:

| Item | O que é | Destino |
|---|---|---|
| TD-0042 | as texturas do cache em RGBA de 8 bits, sem a compressão BCn e sem mipmaps (decisão 4, ADR 0044) | M3 |
| TD-0043 | a pose de uma chave fica no `MuImport`, e não no `Engine/Animation`, que ainda não existe | M1 |
| TD-0044 | os 6 alvos de fuzzing da fatia rodam 60 s cada na CI; o M1 pede 1 hora por alvo antes de fechar | M1 |
| TD-0045 | o `muimport` converte um arquivo por vez, num núcleo só, medido no build sem otimização: de 2 min 6 s a 5 min 57 s por comando nos arquivos reais | M3 |
| TD-0046 | o `export` só procura as texturas nas pastas pedidas com `--textures` | M1 |

**Resolvidos:**

| Item | Como foi resolvido |
|---|---|
| TD-0041 | as checagens conhecem as ferramentas de cada jogo, em `Games/<Jogo>/Tools/`: a `terms` e a `cpp-rules` (T01) e a `architecture` e a `structure` (T02), com os testes do CA-01 |

**Mudaram só o texto,** com o mesmo destino: o TD-0013 cita também o `muimport`, cujos argumentos chegam na página de código do sistema no Windows (T29); o TD-0019 passou para a primeira fatia do M1 que desenhar modelos, junto com a P-0004 (decisão 9); e o TD-0025 ficou para o próximo `/consolidar` completo (decisão 10). O texto do TECH_DEBT também foi alterado por decisão sua no commit `8e8903d` (ADR 0046).

## Erros e lições

Ocorrências da escada do `docs/WORKFLOW.md`, para a `/retrospectiva` decidir o degrau:

1. **Código que passa no Windows e quebra no Linux, de novo** (T13, corrigido no `abed26c`; T18, corrigido no `9a01628`). Um inicializador com nomes que deixava campos de fora, uma função sem uso e uma soma com sinal que só o GCC recusou. É a quarta fatia seguida com esse tipo de erro. A defesa da P-0019 funcionou: a CI do PR em rascunho pegou cada um no push seguinte, antes da revisão. O `tasks.md` ganhou o comando do `clang-tidy` com as opções do Linux, para conferir antes de enviar.
2. **Avisos que passaram despercebidos** (T27). Os 10 avisos dos nomes de ossos fora do ASCII já estavam no primeiro `check` dos arquivos reais, e só a segunda rodada os viu. Primeira ocorrência. A nota do `tasks.md` pede conferir cada tipo de aviso do relatório antes de dizer que uma rodada está limpa.
3. **Números errados nos documentos** (T22 e T27). O commit da T22 dizia 29 sementes do `muimport_ozj`, e são 26 (corrigido na T29). O tamanho do cache estava como 1,13 GiB, e são 1,10 GiB (corrigido neste fechamento). Primeira ocorrência: os dois números foram escritos à mão, e não copiados da medição.
4. **Pastas de saída dos testes deixadas na raiz do repositório** (T10 e T23). Rodar um programa de testes fora da pasta de build criou `png_test_output/` e `muimport_test_output/` na raiz. As duas foram apagadas antes do commit, e o `tasks.md` e a página `muimport` dizem de onde rodar.
5. **Sabotagens que não derrubaram o teste na primeira tentativa** (T09, T17, T19 e T21): um filtro de nomes que pegava outros testes, uma sabotagem que só falhou em outro teste e três sabotagens rodadas com a anterior ainda compilada. Todas foram refeitas e registradas no corpo dos commits.
6. **Dois defeitos de código que só a revisão viu:** o modelo com muitos avisos que parava os comandos e o resultado errado depois de uma importação interrompida. Os dois foram corrigidos com teste e sabotagem.

Lições técnicas, sem erro da IA, que ficam para as próximas fatias:

- o fuzzing e as conferências acharam defeitos reais: o fuzzing da CI, um PNG que fazia o leitor da fatia 0 pedir 2 GiB; a sabotagem da T23, uma mensagem do Windows em português que parava o comando inteiro; e o glTF Validator, a pose além do maior `float`;
- o `ktx validate` 4.4.2 não confere os dados próprios do Nexum, os bytes depois do fim nem os pixels: a conferência desses pontos fica com a leitura do Nexum e com o fuzzing;
- as funções de tamanho e de data do `std::filesystem` disparam um alarme falso da análise estática no MSVC, que não pode ser desligado sem mexer numa trava (T24);
- rodado à mão, um programa do Nexum abre a janela de falha do Windows; com `NEXUM_FAILURES_AS_TEXT=1`, ele escreve o texto (T28);
- a CI do macOS às vezes não consegue máquina no GitHub e cancela os jobs sem rodar nada: conferir os checks do macOS antes de fechar;
- os arquivos reais levam de 2 a 6 minutos por comando no build sem otimização ([TD-0045](../../docs/TECH_DEBT.md)).

## Propostas geradas

- **P-0027:** trocar a cópia da spec de referência pela versão da central de 2026-12-03. Vinda do seu pedido; processada na fatia (`9cd1b2d`).
- **P-0028:** a queda intermitente do teste do replay sem memória no Windows da CI. Vinda da CI do PR #17; aberta, com o plano de investigação, para quando a queda voltar.
- **P-0029:** os nomes dos modelos em UTF-8, convertidos de CP949. Vinda da T27; aberta.
- **P-0030:** o pacote de assets que o dev entrega com o jogo, montado pelo VFS. Vinda do seu pedido depois da T29; aberta.
- **P-0031:** a checagem `terms` confunde os bytes do UTF-8 com os códigos de pacote do MU. Vinda da revisão (achado M1 do revisor da Engine); aceita na retrospectiva, para a fatia 4.

A [P-0021](../../docs/PROPOSALS.md) (a semente que falha sem janela), a P-0023 (o motivo exato nos testes de recusa antigos) e a P-0024 (as etiquetas nos testes em Python e em CMake), aceitas na retrospectiva da fatia 2, foram aplicadas nesta fatia: a T04, a T05 e a T03. Os destinos das decisões 9 e 10 da spec estão na P-0004, na P-0014, na P-0030 e no TECH_DEBT.

Na retrospectiva (2026-12-05), a escada de erros trouxe três regras, aplicadas, e uma correção. O código que passa no Windows e quebra no Linux voltou, mas a defesa por máquina da P-0019 funcionou de novo: a CI do PR em rascunho pegou cada caso antes da revisão, e nenhuma regra nova foi preciso. Os números escritos à mão viraram a **P-0032** (um número medido é copiado da saída do comando, na CONVENTIONS). As pastas de saída na raiz viraram a **P-0033**, uma tarefa da fatia 4. As sabotagens refeitas viraram a **P-0034** (recompilar, rodar o caso pelo nome exato e conferir que foi ele que falhou, na CONVENTIONS). O resultado errado depois de uma importação interrompida é o segundo defeito de operação interrompida que só a revisão viu (o primeiro foi o replay interrompido da fatia 2), e virou a **P-0035** (o plano diz o que acontece quando um comando para no meio, no modelo do plano). Os avisos despercebidos, primeira ocorrência, ficam anotados. A P-0031 foi aceita para a fatia 4, pelo caminho 1. A P-0028 continua aberta, porque a queda não voltou, e a P-0030 entra no plano da fatia que criar o VFS. A próxima fatia é a fatia 4, o visualizador do M1.

O detalhe de cada uma está em [PROPOSALS.md](../../docs/PROPOSALS.md).

**Para levar à sessão da central** (não são propostas do Nexum): o bloco 3, com as pontas soltas da IV.12 e do Apêndice G da spec de referência, e, antes da fatia que animar os monstros, a escolha dos 20 monstros do M1 e as exceções de velocidade e de modo de fim de cada um.
