# Plano da fatia 7: O fim do M1, com as alturas, as tabelas, os áudios e 1 hora de fuzzing

## Resumo para o dono

Primeiro, as duas tarefas pequenas da retrospectiva da fatia 6: a checagem da etiqueta dos critérios e a segunda rodada dos testes de memória com a placa. Depois, a engine ganha o formato da grade de alturas e os dois valores novos do índice, e o `muimport` ganha, nesta ordem, as alturas, as tabelas e os áudios, cada um com o seu alvo de fuzzing e a sua parte no relatório. No fim, o teste dos arquivos reais e a importação da sua pasta conferem tudo contra as medições da central, e cada alvo de fuzzing do M1 roda 1 hora sem falha, o que fecha o marco.

## Abordagem

As tarefas seguem esta ordem. Cada uma termina com o teste, o `verify` e um commit.

1. **A checagem da P-0050** (trava `scripts/checks/`), primeiro, porque ela vai conferir o plano desta própria fatia no `/fechar`.
2. **A segunda rodada da P-0051:** os três programas de teste de memória com a placa rodam de novo no Windows, com o Vulkan escondido, e conferem que abriram no Direct3D 12. A regra entra na seção "Testes" da CONVENTIONS, para um programa novo desse tipo nascer com as duas rodadas.
3. **A grade de alturas (`.nxheight`)** no `Engine/Assets`, com a escrita, a leitura, a leitura só do cabeçalho e o alvo `nexum_assets_height_field`.
4. **Os dois valores novos do índice:** a situação "conferido" e o resultado "altura", com sementes novas no `nexum_assets_cache_index`.
5. **O ADR 0052,** com o formato, os valores do índice e a versão da conversão.
6. **A leitura do `TerrainHeight.OZB`** em `Formats/Height` do `muimport`, com os vetores da central e o alvo `muimport_ozb`.
7. **As alturas na importação:** a conversão, o nome no cache (em `Mu/Assets`), a versão da conversão 2, o `check`, o `import` e a parte das alturas no relatório.
8. **A BUX e o checksum** em `Formats/Table`, com os 5 vetores da central.
9. **Os perfis das tabelas** e a conferência de cada uma (o tamanho, as quantidades e o checksum), com o alvo `muimport_tables`.
10. **As tabelas na importação:** a entrada "conferido" no índice e a parte das tabelas no relatório, com os perfis que faltam e os `.bmd` sem perfil.
11. **A identificação dos áudios** em `Formats/Audio` (WAV, MP3 e Ogg), com o alvo `muimport_audio`.
12. **Os áudios na importação:** a entrada "conferido" no índice e a parte dos áudios no relatório, com o resumo e o hash de cada pasta.
13. **O teste dos arquivos reais** (`muimport_real_data_tests`), rodado à parte com a sua pasta (CA-11).
14. **A importação da sua pasta,** por mim, com a saída copiada para o report (CA-12).
15. **O fluxo da hora de fuzzing** (trava `.github/`, com a opção A da decisão 4) e o arquivo do pedido, `tests/fuzz/one-hour.txt`.
16. **A hora de cada um dos 13 alvos** (CA-13). Ela vem depois de todo o código dos leitores. Se a revisão mudar um leitor, o alvo dele roda a hora de novo.
17. **A documentação viva** (CA-14).

Depois, o `/revisar`, o `/fechar` (o PR continua em rascunho, P-0049), o seu teste e a `/retrospectiva`.

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `scripts/checks` (trava) | a checagem da P-0050 na `docs`, com os testes em `scripts/checks/tests/test_docs_check.py` |
| `.github/workflows` (trava) | o fluxo novo `fuzz-hour.yml` (decisão 4, opção A) |
| `tests/support` | o backend esperado, lido do ambiente, para a segunda rodada da P-0051 |
| `nexum_render_allocation_tests`, `nexum_authoring_allocation_tests`, `muonline_frame_allocation_tests` | a segunda rodada no Windows e o caso que confere o backend |
| `nexum_authoring` | a `CheckDocking`, a conferência do encaixe das janelas antes do ImGui, que a hora de fuzzing pediu (T26) |
| `nexum_assets` | `HeightField.hpp` (a grade de alturas) e os dois valores novos de `CacheIndex.hpp` |
| `nexum_assets_tests`, `nexum_assets_allocation_tests` | os testes da grade e do índice |
| `nexum_assets_height_field` (novo) | o alvo de fuzzing da grade |
| `MuOnline` (`Mu/Assets`) | o nome da grade de alturas no cache (`heights/…/….nxheight`), ao lado das regras dos modelos e das texturas |
| `muimport_formats` | as áreas novas `Formats/Height`, `Formats/Table` e `Formats/Audio` |
| `muimport_tool` | `Convert/HeightConversion`, os tipos novos de arquivo (`App/SourceFiles`), o hash das pastas de áudio, os comandos e o relatório |
| `muimport_tests` | os testes de cada peça nova |
| `muimport_ozb`, `muimport_tables`, `muimport_audio` (novos) | os alvos de fuzzing dos três leitores novos |
| `muimport_real_data_tests` (novo) | o teste dos arquivos reais, com a etiqueta `real-data`, pulado sem a variável `NEXUM_REAL_DATA` |

O visualizador não muda: a lista dos modelos só lê as entradas "convertido" com o resultado "modelo" (`Games/MuOnline/Private/Viewer/ModelList.cpp`).

## A grade de alturas (`.nxheight`), versão 1

`ParseHeightField`, `WriteHeightField` e `ParseHeightFieldOrigin`, em `Engine/Assets/Public/Nexum/Assets/HeightField.hpp`. As regras comuns dos formatos do cache valem (little-endian, `float` de 32 bits sempre finito, reservado em 0, um só jeito de gravar, nada sobrando no fim).

| Campo | Bytes | Valor |
|---|---|---|
| marca | 8 | `4E 58 48 45 49 47 48 1A` (`NXHEIGH` e o byte `1A`) |
| versão do formato | 2 | `1` |
| reservado | 2 | `0` |
| versão da conversão | 4 | a do programa que converteu |
| SHA-256 da fonte | 32 | do arquivo original inteiro |
| colunas | 2 | de 1 a 4.096 |
| linhas | 2 | de 1 a 4.096 |
| alturas | colunas × linhas × 4 | um `float` por célula, linha por linha: a célula (x, y) fica no índice `y × colunas + x` |

- **O cabeçalho** tem 52 bytes (`kHeightFieldHeaderSize`). O `ParseHeightFieldOrigin` lê só ele e dá a origem, com os mesmos motivos do `ParseHeightField`. Uma grade do MU, de 256 × 256, ocupa 262.196 bytes.
- **As recusas, cada uma com o motivo exato e o lugar:** menos bytes que o cabeçalho; a marca; a versão do formato; o reservado; as colunas ou as linhas fora de 1 a 4.096; faltam bytes para as alturas; sobram bytes; uma altura que não é um número finito. A conta do tamanho é feita antes de pedir memória. A escrita recusa as mesmas coisas.
- **O exemplo dos testes:** uma grade de 3 colunas e 2 linhas, com as alturas −500; 0; 1,5; 378; 1.547; 0,5, num arquivo de 76 bytes, fixado byte a byte e conferido por uma conta à parte em Python.
- **Sem nada do MU:** a grade não sabe de onde vieram as alturas, do fator nem da altura especial. A célula tem o tamanho que o jogo disser.

## Os valores novos do índice do cache

- **A situação `5`, "conferido" (`CacheOutcome::Checked`):** o arquivo foi lido e conferido, e só a entrada fica no cache. Ela não tem resultado, como as outras situações que não são "convertido". Serve às tabelas e aos áudios.
- **O resultado `3`, "altura" (`CacheResultKind::HeightField`).**
- **A versão do formato continua 1,** porque a disposição dos bytes não muda. Um valor acima desses continua recusado. O índice de 5 entradas fixado hoje no `CacheIndexTest.cpp` (396 bytes) continua sendo lido igual.
- **A versão da conversão do `muimport` passa a 2** (`Convert/ConversionVersion.hpp`). Uma tabela que a versão 1 deixou como "outro conteúdo" tem a mesma fonte, mas agora dá outro resultado; sem a mudança, a importação reaproveitaria a entrada antiga. Os modelos e as texturas são refeitos uma vez, iguais, com a versão nova no cabeçalho.

## As alturas no `muimport`

- **O que é aberto:** só o `World{N}/TerrainHeight.OZB` logo abaixo da pasta de dados, sem diferenciar maiúsculas, com N decimal. Outro `.OZB` não é aberto e entra na contagem dos não abertos, por extensão.
- **O modo, pela pasta** (a spec da central, "Visão geral", e o achado, "Pasta de cada mapa"): os mapas de 24 bits são 42, 63 e 66, e a pasta deles é `World43`, `World64` e `World67`, porque nenhuma exceção da tabela das pastas os toca. O fator × 3,0 vale para o mapa 55, cuja pasta é `World56`, que só esse mapa usa. As outras pastas são de 8 bits, com × 1,5. Todas as pastas da tabela de exceções (`World10`, `World12`, `World19`, `World25` e `World47`) servem só a mapas de 8 bits com × 1,5, então a pasta decide sem ambiguidade.
- **A leitura** segue o pseudo-código da spec: no modo de 8 bits, a célula k é o byte 1084 + k vezes o fator; no de 24 bits, os 3 bytes a partir de 58 + 3 × k, do mais alto para o mais baixo, menos 500. Os tamanhos mínimos são 66.620 e 196.666 bytes. A conta é feita em `double` e gravada em `float`, sem perda: os valores de 8 bits têm no máximo meio ponto, e os de 24 bits cabem nos 24 bits de mantissa.
- **Os avisos** (regras próprias, a partir das "Avisos úteis" da spec): os bytes que sobram depois do tamanho do modo; o cabeçalho que não é o de um BMP do modo escolhido (a assinatura `BM` no byte 4 e o número de bits por pixel, um `u16` no byte 32, que deve ser 8 ou 24, pelo formato público do BMP); e a grade com um valor só.
- **O nome no cache:** `heights/<caminho>.nxheight`, com o `<caminho>` da fonte sem a extensão e as letras ASCII minúsculas, como os modelos: `heights/world1/terrainheight.nxheight`. A regra do lado do cache (a pasta, a terminação e as minúsculas) fica em `Mu/Assets/CacheNames.hpp`, ao lado das outras, para o jogo do M3 pedir o mesmo nome. O nome do formato original não aparece fora de `Tools` (checagem `terms`).
- **A entrada no índice:** "convertido", com o resultado "altura" e a contagem `bits` (8 ou 24).

## As tabelas no `muimport`

A fonte é a spec das tabelas da central ("Visão geral", "Formatos antigos", "Leitura passo a passo" e "Criptografia e ofuscação") e o achado dela (2.1, 2.3, A.4 e 4.3, para os caminhos dos formatos antigos). `<L>` é `Eng`, `Por` ou `Spn`, e o nome do arquivo usa o mesmo idioma da pasta. Os caminhos são relativos à pasta de dados e não diferenciam maiúsculas.

| Perfil | Caminho | Tamanho em bytes | Cifra (BUX) | Checksum: chave e bytes | Também conferido |
|---|---|---|---|---|---|
| Gate | `Gate.bmd` | 7.168 (512 × 14) | por registro | não tem | |
| Filter | `Local/Filter.bmd` | 20.004 | por registro | `0x3E7D`, só aviso; os 20.000 primeiros | |
| FilterName | `Local/FilterName.bmd` | 10.004 | por registro | `0x2BC1`; os 10.000 primeiros | |
| ItemAddOption | `Local/ItemAddOption.bmd` | 131.072 | contínua | não tem | |
| ItemSetType | `Local/ItemSetType.bmd` | 32.772 | por registro | `0xE5F1`; os 32.768 primeiros | |
| ItemSetOption | `Local/<L>/ItemSetOption_<L>.bmd` | 7.044 | por registro | `0xA2F1`; os 7.040 primeiros | |
| Mix | `Local/Mix.bmd` | 56 + soma × 656 | cabeçalho contínuo; registros por registro | não tem | as 14 quantidades `i32` do cabeçalho decifrado: cada uma até 1.000; as negativas não somam |
| pet | `Local/pet.bmd` | 12 + N × (16 + 8 × A) + 4 | cabeçalho em claro; registros por registro | `0x7F1D`; do byte 12 até os 4 finais | A e N do cabeçalho, não negativos |
| NPCDialogue | `Local/NPCDialogue.bmd` | 5.104 (58 × 88) | por registro | não tem | |
| QuestProgress | `Local/QuestProgress.bmd` | 37.515 (915 × 41) | por registro | não tem | |
| QuestWords | `Local/<L>/QuestWords_<L>.bmd` | variável | cada cabeçalho de 6 bytes e cada texto desde a posição 0 | não tem | cada tamanho de 0 a 1.024 e dentro do arquivo; um cabeçalho cortado no fim é aviso, e um arquivo sem nenhum texto também; a quantidade de textos |
| Quest | `Local/<L>/Quest_<L>.bmd` | 148.800 (200 × 744) | por registro | não tem | |
| Skill | `Local/<L>/Skill_<L>.bmd` | 57.204 (650 × 88 + 4) ou 70.204 (650 × 108 + 4) | por registro | `0x5A18`; tudo menos os 4 finais | o tamanho do registro, pelo tamanho do arquivo |
| SocketItem | `Local/<L>/SocketItem_<L>.bmd` | 15.600 | por registro | não tem | |
| movereq | `Local/<L>/movereq_<L>.bmd` | 4.204 (4 + 50 × 84), com qualquer n | contagem em claro; registros por registro | não tem | n, de 0 a 50: quantos dos 50 lugares valem; o 0 é aviso |
| JewelOfHarmonyOption | `Local/<L>/JewelOfHarmonyOption_<L>.bmd` | 5.400 | contínua (igual à por registro) | não tem | |
| Slide | `Local/<L>/Slide_<L>.bmd` | 41.008 | contínua | não tem | |
| MasterSkillTreeData | `Local/MasterSkillTreeData.bmd` | 12.292 | por registro | `0x2BC1`; os 12.288 primeiros | |
| MasterSkillTooltip | `Local/Eng/MasterSkillTooltip_eng.bmd` (só `Eng`) | 315.396 | por registro | `0x2BC1`; os 315.392 primeiros | |
| Minimap | `Local/<L>/Minimap/Minimap_World<N>_<L>.bmd` | 11.649 | por registro | `0x2BC1`; os 11.645 primeiros | |
| credit | `Local/credit.bmd` | 13.200 | contínua (igual à por registro) | não tem | |
| CWScript | `World74/CWScript74.cws` | 8 + n × 28 | em claro | não tem | a assinatura `43 57 53 00` e n |
| Item (antigo) | `Local/<L>/Item_<L>.bmd` | 688.132 (84) ou 851.972 (104) | por registro | `0xE2F1`; tudo menos os 4 finais | |
| BuffEffect (antigo) | `Local/<L>/BuffEffect_<L>.bmd` | 4 + N × 158 + 4 | N em claro; registros por registro | `0xE2F1`; do byte 4 até os 4 finais | N |
| Dialog (antigo) | `Local/<L>/Dialog_<L>.bmd` | 204.800 | por registro | não tem | |
| Text (antigo) | `Local/<L>/Text_<L>.bmd` | `47 54`, N e N textos, até o fim | só nos textos | não tem | a marca, N e cada tamanho dentro do arquivo, sem sobra |
| ServerList (antigo) | `Local/ServerList.bmd` | grupos de 53 bytes e uma descrição, até o fim | cada parte desde a posição 0 | não tem | o tamanho de cada descrição (o `i16` no byte 51 do grupo decifrado) dentro do arquivo, sem sobra; um arquivo sem nenhum grupo é aviso |
| MonsterSkill (antigo) | `Local/MonsterSkill.bmd` | 4 + N × 48 | N em claro; registros por registro | não tem | N, não negativo |
| ItemTooltip (antigo) | `Local/<L>/ItemTooltip_<L>.bmd` | 1.015.812 | não lida | `0xE2F1`; tudo menos os 4 finais | |
| ItemTooltipText (antigo) | `Local/<L>/ItemTooltipText_<L>.bmd` | 133.124 | não lida | `0xE2F1`; tudo menos os 4 finais | |
| ItemLevelTooltip (antigo) | `Local/<L>/ItemLevelTooltip_<L>.bmd` | 13.060 | não lida | `0xE2F1`; tudo menos os 4 finais | |

- **A conferência:** primeiro o tamanho, com as contas em 64 bits e cada quantidade comparada com os bytes que restam antes de qualquer memória; depois as quantidades; depois o checksum, calculado sobre os bytes **ainda cifrados** e comparado com o `u32` dos 4 bytes finais. Os textos não são lidos. A BUX só é usada onde uma quantidade ou um tamanho está cifrado (o cabeçalho do `Mix`, os cabeçalhos do `QuestWords` e o grupo do `ServerList`).
- **Mais rígido que o original,** como a spec recomenda: o `Gate` com menos registros, o `Skill` de outro tamanho e um arquivo cortado não batem com o perfil.
- **O `Slide` só pelo tamanho:** a spec diz que a cifra é contínua, mas não diz onde a contagem começa, e as quantidades dos blocos não são necessárias para reconhecer o arquivo.
- **Uma diferença do perfil** (o tamanho, uma quantidade ou o checksum) é um aviso com o motivo, e a entrada fica "conferido" (decisão 3). No `Filter`, a chave não vem do código do jogo, e o aviso diz isso.
- **A entrada no índice:** "conferido", com as contagens `records` (a quantidade de registros ou de textos, onde o perfil a tem) e `checksum` (o gravado, onde o perfil o tem).
- **Um `.bmd` sem perfil** segue o caminho de hoje: com a marca `BMD`, é um modelo; sem ela, "outro conteúdo". O `World78/CWScript78.cws`, que o jogo não lê, também fica "outro conteúdo".
- **Os formatos antigos** usam os caminhos do histórico do MuMain, do achado. Numa instalação original, o caminho pode ser outro, e o arquivo aparece como sem perfil, para o dev levar à central. A `MapCharacters.bmd` fica sem perfil, porque a central não sabe o caminho nem o formato.
- **Não são abertos:** o `NpcName_<L>.txt` e a loja (`InGameShopScript/` e `InGameShopBanner/`), porque são texto (decisão 2), e o `Gameguard.csr`, o `Enc1.dat` e o `Dec2.dat`, que a spec deixa fora. Todos entram na contagem dos não abertos.

## Os áudios no `muimport`

A identificação é uma regra própria, a partir das normas públicas de cada formato, e não um comportamento do original: o original só toca os arquivos. A central dá as medições da cópia que analisou, que o teste dos arquivos reais compara.

- **O que é aberto:** cada `.wav`, `.mp3` e `.ogg`, sem diferenciar maiúsculas, em qualquer pasta. O tipo vem do conteúdo, e um conteúdo de outro tipo que a extensão gera um aviso.
- **WAV** (o RIFF/WAVE da Microsoft e da IBM): `RIFF`, o tamanho e `WAVE`, e depois os pedaços (o nome, o tamanho e os bytes, completados até um número par), até achar o `fmt ` e o `data`, com no máximo 1.000 pedaços. O `fmt ` tem pelo menos 16 bytes: o formato (`u16`), os canais, a taxa, os bytes por segundo, o alinhamento e os bits por amostra. O formato 1 é PCM; o `0xFFFE` com o subformato PCM também é PCM; o 2 (Microsoft) e o `0x11` (IMA) são ADPCM; outro formato é "outro WAV", com aviso.
- **MP3** (o áudio MPEG-1 e MPEG-2, ISO/IEC 11172-3 e 13818-3, e a etiqueta ID3v2): a etiqueta `ID3` no começo é pulada (10 bytes e o tamanho em 4 bytes de 7 bits, e mais 10 com o rodapé). O primeiro quadro é procurado nos primeiros 64 KiB depois dela: os 11 bits de sincronia, a versão, a camada, a taxa de bits e a taxa de amostragem válidas, e um segundo cabeçalho válido onde o primeiro quadro termina. Dá a versão, a camada, os canais (1 no modo mono, 2 nos outros) e a taxa.
- **Ogg Vorbis** (o Ogg da RFC 3533 e o Vorbis I da Xiph.org): a primeira página começa com `OggS`, versão 0 e o início do fluxo, e o primeiro pacote é a identificação do Vorbis (`01` e `vorbis`, versão 0, canais e taxa maiores que 0). Outro primeiro pacote é "outro Ogg", com aviso.
- **Os avisos:** o tipo desconhecido, um cabeçalho cortado e o conteúdo que não é o da extensão. Nenhum áudio é decodificado, convertido nem copiado, e nenhuma biblioteca o lê.
- **A entrada no índice:** "conferido", com o tipo e os números (os canais, a taxa e, no WAV, o formato e os bits por amostra; no MP3, a versão e a camada) nas contagens.
- **O hash de cada pasta com áudios** (a regra da spec dos sons da central, "Vetores dos áudios"): para cada pasta logo abaixo da pasta de dados que tem áudios (`Sound` e `Music`), o SHA-256 de um texto UTF-8 com uma linha por áudio dela: `data/`, o caminho em minúsculas, um TAB, o SHA-256 do arquivo em hexadecimal minúsculo e o fim de linha LF, com as linhas na ordem dos bytes do caminho em minúsculas. A pasta `data/` na frente reproduz os caminhos da cópia da central. Ele identifica a cópia e não é exigido de outras instalações.

## O relatório

O resumo do terminal e o `import-report.txt` ganham três partes, depois das de hoje, com a mesma regra: a mesma importação dá o mesmo relatório, byte a byte, sem hora nem a impressão da instalação.

- **As alturas:** quantas foram convertidas, reaproveitadas ou falharam, por modo, e os avisos de cada arquivo.
- **As tabelas:** cada perfil e idioma, com o arquivo achado, o tamanho, o checksum gravado e o calculado, as quantidades e "igual ao perfil" ou cada diferença; depois, os perfis que faltam (o minimapa não entra, porque cada mapa tem o seu ou não tem), e os `.bmd` e `.cws` sem perfil, pelo caminho.
- **Os áudios:** quantos de cada tipo, por canais e por taxa, os avisos de cada arquivo e o hash de cada pasta.

O código de saída continua o de hoje: uma diferença de tabela e um aviso de áudio não são falhas. Um arquivo de altura que falha é uma falha (código 1).

## A segunda rodada dos testes de memória com a placa (P-0051)

- **Os programas:** `nexum_render_allocation_tests` (a lista 2D sobre a cena), `nexum_authoring_allocation_tests` (a ponte do desenho do ImGui, só no build de desenvolvimento) e `muonline_frame_allocation_tests` (a tela da fundação e os quadros do visualizador). Os outros programas de memória (`nexum_assets_allocation_tests`, `nexum_platform_file_bytes_allocation_tests`, `nexum_platform_sdl_memory_tests` e `muimport_allocation_tests`) não abrem a placa.
- **O Vulkan escondido,** como no teste `muclient_falls_back_to_direct3d12_without_vulkan` (`Games/MuOnline/App/CMakeLists.txt`) e na T26 da fatia 6: `VK_DRIVER_FILES` e `VK_ICD_FILENAMES` apontam para um arquivo de drivers que não existe. A segunda rodada é um teste do CTest com o nome do programa e `_direct3d12`, só no Windows, nos três builds em que o programa existe.
- **A conferência do backend:** a rodada recebe também `NEXUM_EXPECTED_GPU_BACKEND=direct3d12`, lida pelo `EnvironmentPath` do Platform num ajudante de `tests/support`. Onde cada programa cria o dispositivo, um caso novo confere que o `GpuDevice` abriu no backend pedido e falha, com o motivo, se não abriu. Sem a variável, como na primeira rodada, ele não exige nada.
- **O custo medido** nos três builds do último `verify` deste computador: o `muonline_frame_allocation_tests` leva 12,8 s, 27,0 s e 3,2 s; o `nexum_render_allocation_tests`, 2,0 s, 3,4 s e 0,8 s; o `nexum_authoring_allocation_tests`, 0,6 s e 1,5 s. A segunda rodada soma cerca de 50 segundos ao `verify`.

## A checagem da P-0050

- **Quando vale:** só no plano de uma fatia de número 7 ou mais com a spec `concluida`, como a checagem dos alvos de fuzzing da P-0046. As fatias 0 a 6 foram escritas antes da regra.
- **As etiquetas:** as `[NNNN-CA-xx]` da própria fatia, achadas como hoje (`_test_tags` da `docs`): nos testes em C++, em Python (no começo da docstring) e em CMake (sozinhas num comentário).
- **O programa de cada etiqueta:**
  - num teste em C++, o programa de um `nexum_add_tests(`, de um `nexum_add_fuzz_target(` (que vale pelo nome do alvo e pelo programa `_seeds`) ou de um `target_sources(` do `CMakeLists.txt` da mesma pasta que cita o arquivo pelo nome, lidos pelo `cmake_language.py` das checagens;
  - num teste em Python, o caminho do arquivo;
  - num comentário de CMake, o primeiro argumento do primeiro comando depois dele (o nome do teste, como no `muclient_add_run_test(`).
- **A conferência:** a linha do quadro "Testes" do plano que cita o critério na primeira coluna (uma lista como "CA-07, CA-08" vale para cada um) tem de citar esse programa, ou o caminho do arquivo em Python, entre crases na coluna "Como é provado".
- **A recusa** diz o plano, o critério, o arquivo do teste e o programa. Um arquivo com a etiqueta cujo programa a checagem não acha (por exemplo, um nome montado com variáveis, como no laço dos alvos do MU) também é recusado, com o motivo; a correção é declarar o programa com o nome escrito.
- **Os testes:** em `scripts/checks/tests/test_docs_check.py`, com um repositório de exemplo para cada caso, e a sabotagem (a conferência desligada faz o caso da recusa passar).

## A hora de fuzzing (opção A da decisão 4)

- **O pedido:** o arquivo `tests/fuzz/one-hour.txt`, com um alvo por linha e comentários com `#`. Um envio para uma branch `fatia/**` que muda esse arquivo dispara o fluxo `fuzz-hour.yml`. O fluxo também roda à mão (`workflow_dispatch`), depois que estiver na `main`.
- **A compilação, uma vez:** um job no Linux (ubuntu-24.04) usa o `setup-build` da CI, o preset `linux-fuzz` e o alvo `nexum_fuzz_targets`, confere que cada alvo pedido existe no `targets.txt` (um nome desconhecido falha o job) e guarda os programas como artefato.
- **A rodada:** um job por alvo, ao mesmo tempo, cada um com `-max_total_time=3600` e `-print_final_stats=1`, a partir das sementes do repositório, com o limite de 90 minutos. Uma falha do libFuzzer ou de um sanitizer falha o job, e a entrada que falhou é guardada como artefato, para ser reproduzida aqui e virar semente.
- **A prova:** os 13 jobs verdes, com o link da rodada e o tempo de cada alvo no report. Um job cancelado não conta.
- **A opção B ficou de fora:** o dono escolheu a opção A ao aprovar a spec ("Aprovo a spec da fatia 7, com a opção A do fuzzing"). A rodada no Docker deste computador volta a ser considerada só se o fluxo do GitHub não conseguir rodar a hora, e com a decisão do dono.

## Visão de destino

- **A grade de alturas:** no M3, o mapa do cache aponta para ela pelo nome. O `Kit/Grid` faz a consulta bilinear da IV.7.1, e a altura especial vem da camada de atributos (o `.att`, que chega na parte 2 do M2). Os números do MU, como o tamanho de 100 por célula e o valor 1.200, chegam pelo jogo (INV-03). O formato guarda as colunas e as linhas, então outro jogo, com outra grade, usa o mesmo.
- **O índice:** cada tabela passa de "conferido" a "convertido", com um resultado JSON da engine, quando um recurso precisar dela (as etapas da D-08). No M7, cada áudio passa a "convertido", com o resultado "áudio" (a cópia sem recodificar) e o tipo, a versão e o hash no índice ([ADR 0042](../../docs/adr/0042-conversao-offline-pelo-dev.md)). A conferência desta fatia vira o primeiro passo dessas conversões.
- **Os áudios:** no M7, o `muimport` testa cada arquivo até o fim pelo `Engine/Audio`. A leitura dos cabeçalhos pode ficar no `muimport`, para o relatório, ou passar para o `Engine/Audio`, porque ela não tem nada do MU.
- **O fuzzing:** o mesmo fluxo roda a hora dos alvos da rede no M2 ([TD-0026](../../docs/TECH_DEBT.md)) e ganha a rodada de toda noite. O arquivo do pedido diz o que rodar.
- **As regras de teste:** a checagem da P-0050 vale para todas as fatias seguintes, e a segunda rodada da P-0051 vira regra para cada programa novo de memória com a placa.

Nada aqui fecha uma porta: o formato da grade é pequeno e neutro, os valores novos do índice não mudam a disposição dos bytes, e as tabelas e os áudios não ganham nenhum formato antes da hora.

## Simplificações provisórias

| Item provisório | Por que é provisório | Destino |
|---|---|---|
| Os áudios só identificados pelo cabeçalho, no `muimport` (`Formats/Audio`), sem testar cada arquivo até o fim | o M1 só identifica ([ADR 0042](../../docs/adr/0042-conversao-offline-pelo-dev.md)); a leitura até o fim, pelo `Engine/Audio`, chega com a cópia | M7 |
| As tabelas conferidas só pelo tamanho, pelas quantidades e pelo checksum: os textos fora do UTF-8 não são contados, e os campos que um nome longo estraga não são marcados. A lacuna da codificação, na Parte VIII da spec de referência, continua aberta | a pasta do dono tem as mesmas contagens da cópia que a central já mediu, e a contagem pertence à conversão de cada tabela (decisão 3) | M5 (a primeira tabela convertida, provavelmente a dos itens; ou antes, na fatia que converter outra) |
| A hora de fuzzing roda quando o arquivo do pedido muda, e não toda noite, como a V.3 da spec de referência pede depois do marco | uma rodada noturna de 13 horas de máquina não se paga antes de a rede também ter a hora dela | M2 |

**Muda de destino:** o [TD-0021](../../docs/TECH_DEBT.md) (o handle de textura sem o depósito) vai do M1 para o M6 (decisão 6). **Sai:** o [TD-0044](../../docs/TECH_DEBT.md), com a hora de fuzzing (CA-13).

## Decisões e dependências

- **ADR novo:** o 0052, com a grade de alturas, os dois valores novos do índice e a versão da conversão 2 (decisão 1). O [ADR 0044](../../docs/adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md) continua valendo para os três formatos dele, e o 0052 o cita.
- **Bibliotecas externas novas:** nenhuma.
- **Formatos da engine:** a grade de alturas (novo) e o índice (dois valores novos, mesma versão), com a sua aprovação (decisão 1).
- **Contrato de rede:** não muda.
- **Travas:** `scripts/checks/` (a P-0050) e `.github/` (a hora de fuzzing, pela opção A, escolhida pelo dono), cada uma explicada na tarefa antes da edição (decisão 5).
- **Os arquivos reais:** o `muimport` e os testes dele passam a abrir também `.OZB`, `.cws`, `.wav`, `.mp3` e `.ogg` da sua pasta (decisão 2). Os arquivos de texto continuam fechados.

## Fontes da central usadas

Base de todas: o cliente `c405ae907` e o servidor `b53c704c6`, as mesmas das fatias 3 a 6. Os três achados estão `consolidado` no índice da central.

| Comportamento | Fonte na central | Base |
|---|---|---|
| A leitura do `TerrainHeight.OZB`: os dois modos, os offsets, os fatores, os tamanhos, a orientação e os vetores | `docs/specs/formatos/heightmap-ozb.md` ("Visão geral", "Estrutura", "Leitura passo a passo" e "Vetores") | `c405ae907` |
| O modo escolhido pelo mapa, e a pasta de cada mapa | a mesma spec ("Visão geral") e `knowledge/formatos/2026-12-01-heightmap-ozb.md` ("Quem escolhe o modo" e "Pasta de cada mapa") | `c405ae907` |
| As medições das alturas nos 48 arquivos reais | a mesma spec ("Medições nos arquivos reais") e o achado ("Medições nos 48 arquivos" e, desde 2026-12-22, "Grades com um valor só") | `c405ae907` |
| Os perfis das tabelas: os caminhos, os tamanhos, as cifras, os checksums e as quantidades | `docs/specs/formatos/tabelas-de-dados.md` ("Visão geral", "Estrutura", "Formatos antigos" e "Leitura passo a passo") e `knowledge/formatos/2026-12-01-tabelas-de-dados.md` (2.1, 2.3 e A.4). O `movereq` segue a correção da central de 2026-12-22, feita a partir da pergunta da T23: "Estrutura", na parte do `movereq`, e A.2 do achado | `c405ae907` e `b53c704c6` |
| A BUX, o checksum e os 5 vetores | a mesma spec ("Criptografia e ofuscação": "BUX", "Checksum" e "Vetores") | `c405ae907` |
| Os valores das tabelas da cópia analisada (os tamanhos, os SHA-256, os checksums e as quantidades) | o achado das tabelas (4.1 e 4.2) | `c405ae907` |
| As medições dos áudios da cópia analisada e o hash de cada pasta | `docs/specs/audio/sons-e-musicas.md` ("Os áudios analisados", "Vetores dos áudios" e "Pontos fracos e armadilhas", item 6) e `knowledge/audio/2026-12-01-sons-e-musicas.md` | `c405ae907` |

**Regras próprias, de normas públicas** (não são comportamento do original): os cabeçalhos do RIFF/WAVE, do áudio MPEG (ISO/IEC 11172-3 e 13818-3), da etiqueta ID3v2, do Ogg (RFC 3533) e do Vorbis I, e a assinatura e os bits por pixel do BMP, só para os avisos das alturas. Nenhum documento do OpenMU é usado.

## Suficiência das descrições

### Comportamento: a leitura das alturas

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o arquivo `World{N}/TerrainHeight.OZB` e o número do mapa; 65.536 alturas, com o índice `y × 256 + x` | spec das alturas, "Visão geral", "Ordem das células" |
| Ordem dos passos | escolher o modo pelo mapa, conferir o tamanho, ler cada célula; o cabeçalho BMP é ignorado | "Leitura passo a passo" |
| Tempos | não se aplica: a conversão é feita uma vez, no computador do dev | — |
| Limites e casos de erro | 66.620 e 196.666 bytes; a conferência do tamanho no modo de 24 bits é uma regra nossa; os avisos de sobra, de cabeçalho e de valor único | "Visão geral", "Leitura passo a passo" |
| Números | 1.084 e 58; × 1,5 e × 3,0 (mapa 55); − 500; os mapas 42, 63 e 66; a tabela das pastas | "Visão geral", "Estrutura"; achado, "Pasta de cada mapa" |
| Camada (INV-03) | o modo, o fator, a pasta e os offsets ficam no `muimport` (`Games/MuOnline/Tools`); a grade, neutra, fica no `Engine/Assets`; o nome no cache fica em `Mu/Assets` | este plano |

Exemplos esperados, calculados só com a descrição, num roteiro próprio fora do repositório:

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| o arquivo de 8 bits montado pela regra da central (byte `1084 + k` = `(x + 3 × y) mod 256`) | SHA-256 `3a018726…aa6883`, igual ao da central | calculado; bate com a central |
| o mesmo arquivo, células 1, 256, 511, 65.535 e 257 | 1,5; 4,5; 3,0; 378,0 e 6,0 (× 3,0 no mapa 55: 3,0; 9,0; 6,0; 756,0 e 12,0) | calculado; os quatro primeiros batem com a central |
| o arquivo de 24 bits montado pela regra (célula k = `k mod 2048`) | SHA-256 `0af2dbce…cb741c0`, igual ao da central | calculado; bate com a central |
| o mesmo arquivo, células 0, 500, 1.000, 65.535 e 2.048 | −500; 0; 500; 1.547 e −500 | calculado; os quatro primeiros batem com a central |

### Comportamento: a conferência das tabelas

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | cada arquivo, achado pelo caminho; o perfil dele e as diferenças | spec das tabelas, "Visão geral", "Formatos antigos"; achado, 2.1, 2.3 e A.4 |
| Ordem dos passos | o tamanho, o cabeçalho e as quantidades em 64 bits antes da memória, o checksum sobre os bytes cifrados | "Leitura passo a passo" |
| Tempos | não se aplica | — |
| Limites e casos de erro | o tamanho de cada perfil; as quantidades do `Mix` até 1.000; a contagem do `movereq` de 0 a 50, com aviso no 0; os tamanhos do `QuestWords` de 0 a 1.024; o checksum como falha (aqui, aviso, decisão 3); o `Filter` só com aviso; mais rígido que o original | "Visão geral", "Estrutura", "Leitura passo a passo", "Para uma engine moderna" |
| Números | o quadro dos perfis acima; a chave `FC CF AB` da BUX; o algoritmo do checksum em `uint32` | "Visão geral", "Criptografia e ofuscação" |
| Camada (INV-03) | tudo no `muimport` (`Games/MuOnline/Tools`): os perfis, a BUX e o checksum são do MU; o índice, neutro, só guarda a entrada | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| checksum dos bytes `00` a `1F`, chave `0x2BC1`; com a chave `0x5A18`; com `FF` a mais e a chave `0x2BC1` | `0x5FBB77C1`, `0x21ABEBAA` e `0x5FBB77C1` | calculado; bate com a central |
| checksum de nenhum byte, chave `0x7F1D` | `0x00FE3A00` (a chave × 512, a regra nossa da spec) | calculado pela descrição |
| BUX de `00 01 02 03 04`, contínua; e de `00 01 02 03` e `04`, em dois registros | `FC CE A9 FF CB`; `FC CE A9 FF` e `F8` | calculado; bate com a central |
| os tamanhos do `Mix` (quantidades `80,1,1,1,2,2,1,1,4,1,1,1,2,1`), do `pet` (A = 50, N = 6), do `movereq` (50 lugares), do `.cws` (10 pontos), do minimapa e do `Skill` | 65.000; 2.512; 4.204; 288; 11.649; 57.204 e 70.204 | calculado; bate com os tamanhos da spec e do achado |

### Comportamento: a comparação dos áudios com a cópia da central

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | os arquivos das pastas `Sound` e `Music`; os tipos, os canais, as taxas e o hash de cada pasta | spec dos sons, "Os áudios analisados", "Vetores dos áudios" |
| Ordem dos passos | o hash da pasta: uma linha por arquivo, em ordem, e o SHA-256 do texto | "Vetores dos áudios" |
| Tempos | não se aplica | — |
| Limites e casos de erro | o tipo vem do conteúdo, não da extensão; os arquivos com e sem a etiqueta ID3v2; o ADPCM com o bloco incompleto e o WAV com 1 byte a mais abriram no original | "Os áudios analisados", "Pontos fracos e armadilhas" |
| Números | 911 efeitos (910 PCM, 802 de 16 bits e 108 de 8 bits, e 1 ADPCM; 459 mono e 452 estéreo; 491 em 44.100 Hz, 387 em 22.050 Hz e 33 noutras taxas, de 6.116 a 55.400 Hz); 47 músicas (44 MP3 MPEG-1 camada 3 e 3 Ogg Vorbis, todas estéreo e em 44.100 Hz); os dois hashes de pasta | "Os áudios analisados", "Vetores dos áudios" |
| Camada (INV-03) | a identificação, neutra, fica no `muimport` até o M7 (item provisório); o hash da pasta, com o `data/` da cópia da central, também | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| a pasta `Sound` da cópia analisada | `8df41e3ed20a0a5caaed30caeb2818d44db20b4bd3d769e4dab74e54969b3b1c` | fornecido pela central |
| a pasta `Music` da cópia analisada | `0aae34a141644482edbcf511947b00ffd868810b72a5b632db29985f5d2dc975` | fornecido pela central |
| uma pasta própria do teste, com `data/sound/a.wav` (o byte `a`) e `data/sound/b.wav` (o byte `b`) | `b7430f6b5efd3dc49be40deeb7fcc7001a0a96475667d61d3f60ffd5afca53be` | calculado pela regra da central |

Perguntas abertas para a central: nenhuma

## Riscos

- **A sua pasta não ser a mesma cópia da central em algum ponto.** As contagens por extensão e os tamanhos das pastas `Sound` (217.295.345 bytes) e `Music` (125.012.404 bytes) são iguais aos da central, então o risco é pequeno. Uma diferença é investigada e explicada no report; se depender do original, a pergunta vai para a central.
- **A identificação de um MP3 falhar** (uma etiqueta ID3v2 com rodapé, um quadro de taxa livre). O teste dos arquivos reais mostra cada um; a correção segue a norma pública, sem precisar da central.
- **A hora de fuzzing achar um defeito num leitor antigo.** A entrada vira semente, o leitor é corrigido com um teste, e o alvo roda a hora de novo. Pode pedir uma tarefa a mais.
- **O GitHub sem máquina:** um job cancelado não conta, e a rodada é pedida de novo.
- **A checagem da P-0050 não achar o programa de um teste** declarado com um nome montado com variáveis: ela diz isso, e a correção é declarar o nome escrito.
- **A versão da conversão 2 refaz o cache inteiro uma vez,** de 2 a 6 minutos nos arquivos reais, como na fatia 3.
- **A interrupção:**
  - **o `import`:** a ordem continua a de hoje: os resultados, cada um num arquivo novo que toma o lugar do anterior, depois o índice, num arquivo próprio, e por último o relatório. Uma importação interrompida deixa o índice anterior inteiro, e a próxima refaz o que falta. O teste da interrupção de hoje ganha uma altura;
  - **o `check` e o teste dos arquivos reais** só leem, e nada fica gravado;
  - **a hora de fuzzing:** um job interrompido não grava nada no repositório, e o pedido é refeito com outro commit no arquivo do pedido.

## Dados de fora (INV-12)

| Dado | Conferência do Nexum | Alvo de fuzzing |
|---|---|---|
| O `TerrainHeight.OZB` da instalação | o tamanho do modo, antes de ler qualquer célula (o arquivo inteiro já tem no máximo 128 MiB) | `muimport_ozb` |
| As tabelas da instalação (os `.bmd` com perfil e o `.cws`) | o tamanho do perfil; cada quantidade e cada tamanho, em 64 bits, contra os bytes que restam, antes de qualquer memória; os textos não são lidos | `muimport_tables` |
| Os áudios da instalação | cada pedaço e cada etiqueta contra os bytes que restam; no máximo 1.000 pedaços e 64 KiB de busca do primeiro quadro; nada vai para uma biblioteca | `muimport_audio` |
| A grade de alturas do cache (`.nxheight`) | `ParseHeightField`: a marca, as versões, as colunas e as linhas de 1 a 4.096, o tamanho exato e os números finitos | `nexum_assets_height_field` |
| O índice do cache, com os valores novos | `ParseCacheIndex`, com sementes novas para a situação "conferido" e o resultado "altura" | `nexum_assets_cache_index` |
| A arrumação das janelas, salva no computador do dev e lida pelo ImGui (T26) | o tamanho, o UTF-8, a primeira linha e a soma da última, como antes, e agora o encaixe, nó por nó (`CheckDocking`), antes de o ImGui ler qualquer coisa | `nexum_authoring_layout` |
| As variáveis `NEXUM_REAL_DATA` e `NEXUM_EXPECTED_GPU_BACKEND`, só nos testes | lidas pelo `EnvironmentPath` do Platform, que recusa o valor vazio | não se aplica |

## Testes

| Critério | Como é provado | Onde o efeito é observado |
|---|---|---|
| CA-01 | `scripts/checks/tests/test_docs_check.py`, com a sabotagem | a saída da checagem `docs` |
| CA-02 | `nexum_render_allocation_tests`, `nexum_authoring_allocation_tests` e `muonline_frame_allocation_tests`, nas duas rodadas do CTest no Windows, com a sabotagem | o backend do dispositivo e a memória contada |
| CA-03 | `nexum_assets_tests` (os bytes fixos, a ida e a volta, a origem e cada recusa), `nexum_assets_allocation_tests` e as sementes do `nexum_assets_height_field` | os bytes gravados e o motivo devolvido |
| CA-04 | `nexum_assets_tests` (os valores novos, as recusas e o índice de 5 entradas de hoje) e `muonline_tests` (a lista dos modelos com as entradas novas) | o índice lido e a lista do visualizador |
| CA-05 | `muimport_tests` (os dois arquivos sintéticos da central, o modo de cada pasta, cada recusa e cada aviso) e as sementes do `muimport_ozb` | as alturas lidas e o motivo devolvido |
| CA-06 | `muimport_tests` (o `check`, o `import`, a segunda importação, a interrupção e a versão da conversão) | o cache e o índice gravados |
| CA-07, CA-08 | `muimport_tests` (os 5 vetores, um arquivo de cada perfil escrito pelo teste, cada diferença e o relatório) e as sementes do `muimport_tables` | a entrada do índice e o relatório gravado |
| CA-09 | `muimport_tests` (WAV, MP3 e Ogg escritos pelo teste, os tipos desconhecidos, os cabeçalhos cortados e o hash da pasta) e as sementes do `muimport_audio` | a entrada do índice e o relatório gravado |
| CA-10 | as sementes do `muimport_ozb`, do `muimport_tables`, do `muimport_audio` e do `nexum_assets_height_field`, nos 3 sistemas, e os 60 segundos de cada um na CI | o resultado dos testes e o passo de fuzzing da CI |
| CA-11 | `muimport_real_data_tests`, com a sua pasta, numa rodada à parte | as contagens, os valores e os hashes conferidos |
| CA-12 | verificação manual minha, com a saída dos comandos copiada no report | o resumo do terminal, o código de saída e o relatório |
| CA-13 | a rodada do fluxo `fuzz-hour`, com o link no report | os 13 jobs da rodada |
| CA-14 | verificação manual no fechamento | os documentos |

As etiquetas seguem a P-0050: a `[0007-CA-xx]` vai só nos programas e nos arquivos da coluna "Como é provado". A checagem do CA-01 confere este quadro quando a spec ficar `concluida`.

## Diagramas

```mermaid
flowchart TB
    L["a lista da instalação"] --> S{"o tipo de cada arquivo"}
    S -->|".bmd com marca BMD"| M["modelo: convertido"]
    S -->|".OZJ e .OZT"| T["textura: convertida"]
    S -->|"World N / TerrainHeight.OZB"| H["altura: convertida<br/>(grade .nxheight)"]
    S -->|".bmd e .cws com perfil"| B["tabela: conferida<br/>(tamanho, quantidades, checksum)"]
    S -->|".wav, .mp3 e .ogg"| A["áudio: conferido<br/>(tipo, canais, taxa)"]
    S -->|"o resto"| N["não aberto: contado por extensão"]
    M --> I["índice do cache"]
    T --> I
    H --> I
    B --> I
    A --> I
    I --> R["relatório: modelos, texturas,<br/>alturas, tabelas e áudios"]
```
