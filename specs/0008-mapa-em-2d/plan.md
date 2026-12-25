# Plano da fatia 8: O mapa em 2D

## Resumo para o dono

Primeiro, a arrumação da casa: o código repetido do `muimport` e as três checagens novas. Depois, o caminho do arquivo até a tela, nesta ordem: o formato da grade no cache, a leitura do `.att`, a grade do Kit com as regras de andar, e a ferramenta do mapa, primeiro sem servidor e depois com a sessão. No fim, a cena de prova para você aprovar, a sua pasta, o OpenMU local e a hora de fuzzing.

## Abordagem

As tarefas seguem esta ordem. Cada uma termina com o teste, o `verify` e um commit.

1. **A P-0055, nas leituras:** um cabeçalho privado de `Formats` com os ajudantes repetidos, e os dos testes no `TableFiles.hpp`.
2. **A P-0055, no relatório:** um arquivo por parte e uma função por etapa. O `Counted`, que tem três cópias no `muimport`, vira um só, num cabeçalho público que todas as áreas alcançam (`Text/MessageText.hpp`), junto com os textos dos bytes e do hexadecimal da tarefa 1.
3. **A checagem da P-0057** (trava `scripts/checks/`), depois das duas primeiras, que tiram as cópias de hoje.
4. **A checagem da P-0056** (trava `scripts/checks/`), antes de o Kit ganhar código.
5. **A vigia das áreas** (P-0037, trava `scripts/checks/`), com os dois arquivos de áreas e o ADR 0053.
6. **A grade de células (`.nxcells`)** no `Engine/Assets`, com o alvo `nexum_assets_cell_field`.
7. **O resultado novo do índice,** com sementes novas no `nexum_assets_cache_index`, e o ADR 0054.
8. **A leitura do `.att`** em `Formats/Attributes` do `muimport`, com os vetores da central e o alvo `muimport_att`.
9. **Os atributos na importação:** a conversão, o nome no cache, o `check` e o `import`.
10. **Os atributos no relatório.**
11. **A área `Grid` do Kit:** a grade de atributos e a regra de andar, com o "outro jogo" usando a mesma grade.
12. **As regras do MU:** o significado de cada atributo, as duas regras de andar e a pasta de cada mapa, em `Mu/World`.
13. **A textura com as bordas nítidas** na lista 2D do `Engine/Render`.
14. **A arrumação de cada ferramenta** (P-0054) no `Engine/Authoring`: as proporções, o centro, a parte de baixo da direita e o nome do arquivo.
15. **A janela das ferramentas numa peça só:** o que o `ViewerApp` faz e a ferramenta do mapa também faria (a placa, a janela, o primeiro quadro, a arrumação e o texto digitado) sai para uma classe que as duas usam, e o ajudante "um / vários" dos textos sai do visualizador (a parte da P-0053).
16. **A lista dos mapas e a abertura de um mapa** num worker, sem travar o quadro.
17. **O painel Mapa:** a imagem da grade, o zoom, o arrasto e a linha de baixo.
18. **Os painéis Mapas e Camadas,** com as cores, as contagens e "só o cliente anda".
19. **A escolha e o Inspetor** de uma célula e de um objeto.
20. **O personagem e os objetos em volta,** com o painel Em volta, sobre a visão do mundo que já existe.
21. **O `--map` no `MuClient`,** sem servidor.
22. **O `--map` com a sessão ao vivo, a gravação e o replay.**
23. **A memória do quadro,** com o replay em andamento.
24. **A cena de prova,** que para e espera o seu "sim" na imagem.
25. **O teste dos arquivos reais e a importação da sua pasta** (CA-19 e a primeira parte do CA-20).
26. **A sessão no OpenMU local,** com o teste de integração e os 10 minutos no mundo (a segunda parte do CA-20).
27. **A hora de fuzzing** (CA-18), depois de todo o código dos leitores. Se a revisão mudar um leitor, o alvo dele roda de novo.
28. **A documentação viva** (CA-21).

Depois, o `/revisar`, o `/fechar`, o seu teste e a `/retrospectiva`.

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `scripts/checks` (trava) | as checagens da P-0056 (`terms`), da P-0057 (`cpp-rules`) e da P-0037 (`architecture`), com os testes de cada uma |
| `Games/MuOnline/areas.txt` e `Kit/GridRpg/areas.txt` (novos) | as áreas de cada módulo e quem usa quem |
| `nexum_assets` | `CellField.hpp` (a grade de células) e o resultado novo de `CacheIndex.hpp` |
| `nexum_assets_tests`, `nexum_assets_allocation_tests` | os testes da grade e do índice |
| `nexum_assets_cell_field` (novo) | o alvo de fuzzing da grade |
| `nexum_render`, `nexum_render_tests` | o jeito de amostrar de cada textura na lista 2D |
| `nexum_render_allocation_tests` | a lista cheia usa uma textura suave e uma nítida, para medir a memória com os dois jeitos (T13) |
| `nexum_authoring`, `nexum_authoring_tests` | a arrumação de cada ferramenta |
| `nexum_gridrpg`, `nexum_gridrpg_tests` | a área `Grid`, a primeira do Kit |
| `other_game`, `other_game_tests` | uma regra de andar diferente sobre a mesma grade |
| `MuOnline` | `Mu/Assets` (o nome da grade no cache, nos dois sentidos desde a T16), `Mu/World` (os atributos, as regras e, na T18, onde só o cliente anda em `MapAttributes.hpp` e a pasta de cada mapa em `MapFolders.hpp`, com o `MapFolders.cpp`, e, na T20, a tabela das direções em `Directions.hpp`) e, só no build de desenvolvimento, a área nova `Mu/MapTool` e, na raiz do módulo, sem usar nenhuma área, o ajudante dos textos "um / vários" (`Mu/CountText.hpp`, T15) e o que diz aos testes onde clicar (`Mu/ItemMiddle.hpp`, que saiu do `Mu/Viewer` na T17), e os arquivos em memória das cenas de prova (`Mu/ProofFiles.hpp`, que saíram do boneco do visualizador na T24); nos dois builds, o relatório dos ticks e dos tempos de quadro vira uma peça só (`Mu/Foundation/TickReports.hpp`, T26), que a tela da fundação e o visualizador já tinham, cada um com a sua cópia |
| `MuClient` | a opção `--map`, o `MapApp`, a janela das ferramentas numa peça só (`App/Private/ToolWindow.hpp`, T15), os arquivos que elas leem, o cache e o `characters.json`, também numa peça só (`App/Private/ToolFiles.hpp`, T21), a sessão que a tela da fundação e o mapa dividem (`App/Private/ClientSession.hpp`, T22), e a captura da cena de prova |
| `muonline_tests`, `muonline_frame_allocation_tests` | os testes de cada peça nova; os dois compilam também as fontes da janela das ferramentas, que são do `MuClient`, para testá-la sozinha (T15), e o primeiro, também as do `MapApp` e dos arquivos das ferramentas (T21) e as da sessão e da gravação (T22); o da memória mede também os quadros do painel Mapa sozinho (T17), com os painéis Mapas e Camadas (T18), com o Inspetor de uma célula e de um objeto (T19) e com as marcas e o painel Em volta (T20), antes da ferramenta inteira, com o `MapApp`, a sessão e os arquivos das ferramentas (T23) |
| `muonline_map_test_cache` (novo, T21) | grava o cache de teste com mapas, para os testes do programa com o `--map`; divide a gravação com o `muonline_viewer_test_cache` |
| `muimport_formats` | os ajudantes comuns (o `Private/Formats/ByteAt.hpp` e, na T02, o `Public/MuImport/Text/MessageText.hpp`, que os três alvos usam) e a área nova `Formats/Attributes` |
| `muimport_output` | o aviso das normais aproximadas passa a usar o `Counted` comum (T02) |
| `muimport_tool` | `Convert/AttributeConversion`, o tipo novo de arquivo, com o N e o M tirados do caminho em `App/CacheNames.hpp` (T09), o relatório em partes, com a dos atributos em `Report/AttributesPart` (T10), e, na T07, a origem de uma grade de células conferida pelo cabeçalho antes de reaproveitá-la; na T12, as contagens de andar em `Convert/AttributeConversion`, com as regras de `Mu/World` sobre a grade do Kit, que ele já alcança pelo `MuOnline` |
| `muimport_tests`, `muimport_real_data_tests` | os testes de cada peça e os números da central |
| `muimport_att` (novo) | o alvo de fuzzing do leitor novo |
| `tests/visual` | a cena `visual_proof_0008_map_tool` |
| `tests/integration/openmu` | uma sessão curta com `--map`, só com o servidor de teste no ar, sobre o cache que o `muonline_map_test_cache` grava (T26) |

O visualizador de modelos (`Mu/Viewer`) só troca os textos "um / vários" pelo ajudante, deixa a digitação da janela com a classe comum (T15) e divide com o mapa os arquivos em memória da cena de prova (T24) e o relatório dos tempos de quadro (T26). O contrato do adaptador de servidor, os eventos neutros e a visão do mundo não mudam.

## A grade de células (`.nxcells`), versão 1

`ParseCellField`, `WriteCellField` e `ParseCellFieldOrigin`, em `Engine/Assets/Public/Nexum/Assets/CellField.hpp`. Valem as regras comuns dos formatos do cache ([ADR 0044](../../docs/adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md)): little-endian, reservado em 0, um só jeito de gravar e nada sobrando no fim.

| Campo | Bytes | Valor |
|---|---|---|
| marca | 8 | `4E 58 43 45 4C 4C 53 1A` (`NXCELLS` e o byte `1A`) |
| versão do formato | 2 | `1` |
| reservado | 2 | `0` |
| versão da conversão | 4 | a do programa que converteu |
| SHA-256 da fonte | 32 | do arquivo original inteiro |
| colunas | 2 | de 1 a 4.096 |
| linhas | 2 | de 1 a 4.096 |
| células | colunas × linhas | um byte por célula, linha por linha: a célula (x, y) fica no índice `y × colunas + x` |

- **O tamanho:** o cabeçalho tem 52 bytes, como o da grade de alturas. Uma grade de 256 × 256 ocupa 65.588 bytes, e as 59 da sua pasta somam cerca de 3,7 MiB.
- **As recusas, cada uma com o motivo exato:** menos bytes que o cabeçalho; a marca; a versão do formato; o reservado; as colunas ou as linhas fora de 1 a 4.096; faltam bytes para as células; sobram bytes. A conta do tamanho é feita antes de pedir memória. A escrita recusa as mesmas coisas.
- **O exemplo dos testes:** uma grade de 3 colunas e 2 linhas, com as células 0, 1, 4, 5, 32 e 127, num arquivo de 58 bytes, fixado byte a byte e conferido por uma conta à parte em Python.
- **Sem nada do MU:** a grade não sabe o que cada valor significa.

**O índice do cache** ganha o resultado `4`, "células" (`CacheResultKind::CellField`). A disposição dos bytes não muda, então a versão do formato continua 1.

**A versão da conversão continua 2.** Ela só sobe quando a mesma fonte passa a dar outro resultado ([ADR 0052](../../docs/adr/0052-grade-de-alturas-e-valores-novos-do-indice.md), item 4). Os `.att` nunca entraram no índice, porque não eram abertos, então não há entrada velha para refazer.

## Os atributos no `muimport`

- **O que é aberto:** só o `World{N}/EncTerrain{M}.att` logo abaixo da pasta de dados, sem diferenciar maiúsculas, com N e M em decimal, sem zero na frente. O M costuma ser o N; as variantes de estado de alguns mapas usam N × 10 + 1 e N × 10 + 2. Qualquer outro `.att` não é aberto e entra na contagem por extensão. Um N ou um M que não cabe em 32 bits não é o número de um mapa: o arquivo também não é aberto e só é contado (regra nossa, T09). Na sua pasta, seis arquivos têm outro M, e a central conferiu que o jogo nunca os abre: eles são convertidos do mesmo jeito, com o aviso à vista (decisão do dono na T25).
- **A leitura** (`Formats/Attributes/AttributeFile.hpp`):
  1. o tamanho: 65.540 ou 131.076 bytes, conferido antes de qualquer conta;
  2. a cifra de mapa, que já existe (`Formats/Crypto`), no arquivo inteiro;
  3. o Xor3, que é a BUX contínua que já existia em `Formats/Table`, desde o byte 0. Na T08, a BUX passou para `Formats/Crypto/Bux.hpp`, porque agora serve a dois formatos;
  4. o cabeçalho: a versão 0, a largura 255 e a altura 255;
  5. cada célula: o byte baixo, menor que 128; o alto é descartado e contado;
  6. o número do mapa e a célula de controle, só com aviso. A célula de controle é comparada com o valor inteiro, de 16 bits, no `EncTerrain` das pastas 1 a 5.
- **Falha ou aviso:** o tamanho, o cabeçalho e um byte baixo de 128 para cima são falhas, porque dizem que o arquivo não é o que o nome promete, e a grade seria lixo. O número do mapa e a célula de controle são avisos, porque só dizem que o mapa foi editado. A central recomenda avisos para todos, como opinião; a diferença é uma regra nossa, mais rígida. Pelas medições dela, nenhum arquivo real cai nas falhas.
- **O nome no cache:** `attributes/world{N}/terrain{M}.nxcells`, dado por uma função de `Mu/Assets/CacheNames.hpp` que recebe os dois números, para o jogo pedir o mesmo nome. O nome do arquivo original não aparece fora de `Tools` (checagem `terms`).
- **A entrada no índice:** "convertido", com o resultado "células" e as contagens `bytes per cell` (1 ou 2), `client walks` e `server walks`. O relatório calcula "só o cliente" pela terceira contagem, `only the client walks`. O `bytes per cell` entra na T09; as contagens de andar, na T12, com a regra do módulo MU. Um mapa reaproveitado de um cache feito entre a T09 e a T12 fica sem as duas, e a linha dele sai sem as três contagens. Se um índice de fora disser que o servidor anda em mais células que o cliente, o que as regras não permitem, a linha mostra só as duas dele, sem a diferença (regra nossa, T12).
- **A regra de andar vem do módulo MU** (`Mu/World/MapAttributes.hpp`), a mesma da ferramenta do mapa: o `muimport_tool` já liga o `MuOnline`.
- **O relatório** ganha a parte dos atributos depois da das alturas (T10): os totais por tamanho de célula, uma linha por mapa, na ordem dos números da pasta e do arquivo, com as três contagens (T12), e os avisos. O tamanho do arquivo diz os bytes por célula, então um arquivo que falhou também entra por eles; um de outro tamanho, ou que não foi lido, sai como `not known`. O resumo do terminal mostra só os totais, como pede o CA-09.

## O Kit e as regras do MU

**`Nexum/GridRpg/Grid/AttributeGrid.hpp`** (Kit):

- a grade de colunas × linhas com um byte por célula, criada a partir dos bytes (`FromValues`), que recusa um tamanho que não bate;
- a célula (`GridCell`), com números com sinal: o vizinho de uma célula da borda também tem nome, para o A\* da fatia 9 (T11);
- `At(célula)`, que devolve nada para uma célula fora da grade, e `IsWalkable(célula, regra)`, que diz não para ela;
- `WalkRule`, com os bits que a regra ignora e o primeiro valor que bloqueia: uma célula é andável quando o valor, sem os bits ignorados, é menor que esse;
- a contagem das células andáveis por uma regra.

O Kit não sabe o que é um bit nem quais são as regras. Só a camada estática entra agora; as outras duas da IV.7.2 da spec de referência estão em "Visão de destino".

**`Mu/World/MapAttributes.hpp`** (módulo MU): os bits com o nome de cada um e as duas regras.

| Regra | Bits ignorados | Primeiro valor que bloqueia | Fonte |
|---|---|---|---|
| cliente | `0x02`, `0x20`, `0x40` e `0x80` | 2 | spec dos atributos, "Estrutura" e seção 5; spec do protocolo, §8.2 |
| servidor | nenhum | 2 | as mesmas |

- **O `0x02` ignorado na regra do cliente:** esse bit marca um personagem, e o cliente o apaga no mapa inteiro a cada quadro antes de marcar os personagens vivos. O que está gravado no arquivo não tem efeito. Os personagens de verdade são a camada de ocupação, da fatia 9.
- **`Mu/World/MapFolders.hpp`:** o número N da pasta de cada mapa do servidor: em geral, o mapa + 1, com as exceções da central.

## A vigia das áreas (P-0037)

- **O arquivo `areas.txt`** fica na raiz do módulo, com uma linha por área: `World: Characters, Items, Session`. Uma área sem usos leva a linha sem nada depois dos dois-pontos. O `#` começa um comentário.
- **Quem entra:** todo módulo com mais de uma área num alvo só, achado pela presença do arquivo. Hoje, `Kit/GridRpg` e `Games/MuOnline`. Um módulo desses sem o arquivo é recusado. A checagem acha os módulos pelas pastas de `Kit/` e de `Games/` (T05).
- **O que é conferido:** cada `#include` de `Public/` e `Private/` do módulo. A área vem da pasta. Os cabeçalhos gerados dos pacotes contam como `Protocol`. O `MuClient` (`Games/MuOnline/App`) pode usar todas, e os testes também.
- **As recusas:** as quatro do CA-04. A lista com volta é recusada para que ninguém abra um atalho só acrescentando uma palavra ao arquivo. Para que as quatro não tenham um desvio, a checagem recusa também uma linha que não dá para ler, uma área repetida e um arquivo solto na raiz do módulo, como o `ModuleIdentity.hpp`, que use uma área: todas podem usá-lo, e ele viraria uma ponte (T05). Hoje, nenhum caso.
- **As ligações de hoje,** medidas em 2026-12-23 com um roteiro à parte que lê os `#include` do módulo MU, e de novo na T05, com o mesmo resultado:

| Área | Usa |
|---|---|
| `Assets`, `Items` | nenhuma |
| `Characters` | `Assets` |
| `Protocol` | `Characters`, `Items` |
| `Session` | `Protocol` |
| `World` | `Characters`, `Items`, `Session` (só a época) |
| `Translate` | `Protocol`, `Session`, `World` |
| `Recording` | `Characters`, `Items`, `Protocol`, `Session`, `World` |
| `Online` | `Protocol`, `Recording`, `Session`, `Translate`, `World` |
| `Foundation` | `Online` |
| `Viewer` | `Assets`, `Characters`, `Foundation` |
| `App` | `Assets`, `Protocol`, `Recording`, `Session` |

- **O arquivo de áreas não é uma trava.** Uma ligação nova aparece no PR, o plano a cita (P-0058) e o revisor a confere. A checagem que o lê é uma trava.
- **A área nova `MapTool`** usa `Assets`, `Characters`, `Online` e `World`, e nunca `Protocol`.

## As outras duas checagens

- **P-0057, na `cpp-rules`:** para cada módulo (cada pasta com `CMakeLists.txt` que declara uma biblioteca ou um programa), as funções fora dos testes são comparadas pelo nome e pelo corpo, sem os comentários e com os espaços normalizados. Três arquivos ou mais com a mesma função são recusados. Não conta a função que só mostra um dado da própria classe (o corpo inteiro é `return` de um membro, `m_...`), porque o dado é outro em cada classe; qualquer outra coisa nela volta a contar (decisão do dono na T03). Quem acha as funções de um arquivo é o `cpp_functions.py`, novo em `scripts/checks/nexum_checks/` (T03). O roteiro da retrospectiva achou só duas, no `muimport`: o `BytesText` e o `Counted`, que as tarefas 1 e 2 tiram. As cópias escritas com palavras diferentes, como parte das do `ByteAt`, continuam com o revisor.
- **P-0056, na `terms`:** os números inteiros de 1.000 para cima escritos na Engine e no Kit, em decimal ou hexadecimal e sem os separadores, são comparados com os de `Games/`. Ficam de fora as potências de dois, os vizinhos delas (mais e menos 1) e os números redondos (os múltiplos de 1.000). A lista de exceções da `terms` passa a aceitar também um número, com o caminho, a linha e o motivo. Hoje, são dois números, em três linhas: o 262.196 do `HeightFieldTest.cpp`, o tamanho de uma grade de 256 × 256 no formato da própria engine, e o `0x0123456789ABCDEF` do `ByteReaderTest.cpp` e do `ByteWriterTest.cpp`, um valor comum para ver a ordem dos bytes, que a medição da P-0056 não listava (decisão do dono na T04). O limite continua o da proposta: os números pequenos e as frações ficam com o plano (P-0041) e com o revisor. Ficam com o revisor também os números escritos em comentários e em textos entre aspas: a checagem só lê os do código, a única leitura que bate com a medição da P-0056. Com os comentários, ela recusaria os números de duas normas públicas (RFC 3629 e RFC 8259) em 11 lugares da engine.

## A ferramenta do mapa

A área nova `Mu/MapTool`, só no build de desenvolvimento, com o mesmo desenho do visualizador: os comandos e o estado sem nada do ImGui, e só os painéis com ele.

| Peça | O que faz |
|---|---|
| `MapList` | lê o índice do cache num worker e lista as grades de células, na ordem dos números |
| `MapOpening` (T16) | lê a grade do mapa pedido num worker e a entrega como a grade do Kit; só o último mapa pedido chega à tela, e uma leitura que ninguém mais espera se perde. Desde a T18, o mesmo worker conta as células de cada camada |
| `MapView` | o estado sem o ImGui: o mapa aberto, o zoom, o centro, as camadas ligadas, e as contas entre célula e tela |
| `MapChoice` (T19) | a escolha de uma célula ou de um objeto, que é a da casca, sem o ImGui; ela some quando o mapa muda ou o objeto sai da visão |
| `ObjectNames` (T19) | o nome de um jogador, conferido, e o de um monstro, ou o número do tipo, para todos os painéis |
| `MapLayers` (T17) | as cores e a ordem delas, os nomes dos atributos em português, a cor de uma célula e, desde a T18, a quantidade de células de cada camada, num lugar só |
| `MapImage` | a imagem da grade, um pixel por célula, nas cores das camadas ligadas, enviada à placa só quando o mapa ou as camadas mudam |
| `MapPanel` (centro) | a imagem, as marcas e as linhas, o zoom, o arrasto e a linha de baixo |
| `MapsPanel` (esquerda) e `LayersPanel` (embaixo dela) | a lista; as cores, as contagens e as chaves |
| `AroundPanel` (embaixo da direita) | o estado da sessão, o personagem e os objetos |
| `SessionMap` (T20) | o mapa do personagem, que abre sozinho, o "seguir o personagem" e o objeto posto no meio, sem o ImGui |
| `ObjectMarks` (T20) | quem tem marca, de que tipo e em que célula, conferida contra o mapa aberto, e qual está num lugar da tela, sem o ImGui |
| `MapArrangement` (T20) | o nome do arquivo e as proporções da arrumação da ferramenta |
| `CellInspector`, `ObjectInspector` (direita) | os dados do que está escolhido |
| `MapTools` (T21) | a casca com esses painéis, para a janela, a captura e os testes; sem uma sessão, abre sozinho o primeiro mapa da lista |
| `MapCapture` (T24) | a cena de prova, com o mapa num cache em memória, e a captura dela com as `MapTools` |

- **A orientação:** X para a direita e Y para cima. É a mesma do jogo, sem o giro de 45° da câmera: na tela do jogo, +X aponta para baixo-direita e +Y para cima-direita (spec do protocolo, §8.1).
- **Uma célula com mais de um atributo** usa a cor do primeiro ligado nesta ordem: sem chão, sem passagem, água, altura especial, ação e zona segura. Uma célula sem nenhum ligado fica com a cor do chão. O chão também tem a chave dele (T18): desligado, essas células ficam sem cor, e o fundo do painel aparece. A camada "só o cliente anda" pinta por cima de todas e começa desligada, porque esconderia as outras (T18). O Inspetor mostra sempre todos os atributos. As cores são escolhidas na cena de prova, com a sua aprovação.
- **O zoom** vai do mapa inteiro no painel até 32 pixels por célula. A partir de 8 pixels por célula, aparecem as linhas da grade.
- **As marcas** seguem a visão do mundo (`WorldView`), lida depois dos ticks e nunca mudada (INV-04). O objeto fica na célula de destino, e, se ele está andando, uma linha vem da origem. Um traço curto mostra para onde está virado quem está parado (quem anda não o tem, porque a direção que vem é a de antes da caminhada, §8: decisão do dono na revisão), pela tabela de direções da §8.1, que fica em `Mu/World`, porque o andar da fatia 9 usa a mesma (T20). São no máximo 512, porque o desenho de um quadro tem um limite, e o painel diz quantos objetos ficaram sem marca (T20).
- **O nome de um monstro** vem do `characters.json`, quando o número do tipo está lá. Os outros mostram o número. Um nome de jogador que não é UTF-8 válido aparece com `?` no lugar dos bytes ruins e, desde a T19, também dos caracteres de controle, que quebrariam a linha, e nenhum nome entra num identificador do ImGui.
- **A escolha (T19):** um clique, que é um aperto que não passou do limite de arrasto do ImGui, escolhe a célula onde o botão subiu. Duas molduras em volta dela, uma clara e uma escura, aparecem em qualquer zoom e sobre qualquer cor. A célula vale só para a abertura do mapa em que foi escolhida, e um objeto, só enquanto está na visão: o próximo com o mesmo identificador não nasce escolhido.
- **O mapa da sessão:** quando o personagem entra no mundo, a ferramenta abre a grade `attributes/world{N}/terrain{N}.nxcells` do mapa dele e centra nele. A opção "seguir o personagem" começa ligada numa sessão, e arrastar o mapa a desliga. Se o cache não tem essa grade, o painel diz qual falta, e as marcas aparecem sobre o fundo vazio. Abrir na lista um mapa de outra pasta também a desliga, e nele não há marcas (T20).
- **A distância no painel Em volta (T20):** os passos do menor caminho até o personagem sem nada no meio, com a diagonal valendo um. É uma escolha própria.
- **Quando o servidor muda células** (o contador que a visão já tem), o painel Mapa avisa quantas mudanças chegaram e que elas não estão pintadas.
- **O quadro:** a ordem da [ARCHITECTURE](../../docs/ARCHITECTURE.md#o-quadro). As ferramentas no passo 1, a rede no 2, os relógios no 3, a grade lida pelo worker no 4, os ticks com os eventos no 5 e o desenho no 6. A leitura de um mapa nunca acontece no quadro (INV-06).
- **O desenho:** a lista 2D sobre uma cena 3D vazia, pelo mesmo caminho do visualizador.
- **As teclas:** `Esc` fecha, como no visualizador.

**A textura nítida:** hoje a lista 2D mistura os 4 pixels vizinhos de toda textura, o que borraria a borda das células. O `TextureStore::Upload` passa a receber o jeito de amostrar, "suave" (o de hoje, quando falta) ou "nítido", e a lista 2D usa o de cada textura. Um valor desconhecido é recusado, como a mistura desconhecida de uma malha (T13). A cena em 3D não muda.

**A arrumação de cada ferramenta (P-0054):** o `ToolShell` passa a receber de cada ferramenta o nome do arquivo e as proporções dos lados. Os valores de hoje ficam como o padrão, e o visualizador continua com o `authoring-layout.ini`; o mapa usa o `map-layout.ini`. O `PanelSide` ganha o centro e a parte de baixo da direita. O texto do arquivo e a conferência dele não mudam. O que a T14 decidiu:

- **A ferramenta escolhe ao criar a casca,** com o `ToolShell::Create` e o `ToolArrangement` (`ToolArrangement.hpp`). Ele recusa, com o motivo, uma proporção que não é maior que 0 e menor que 1, dois lados que não deixam largura para o centro e um nome de arquivo fora da regra: letras minúsculas, números e hifens, com a terminação `-layout.ini`, para nunca ser um caminho nem o mesmo arquivo de outra ferramenta.
- **Com um painel no centro,** ele cobre a cena e fica com o ponteiro, e o `SceneArea` fica vazio. Fechado ou arrastado para fora, a cena e o ponteiro voltam ao programa. Só uma ferramenta que tem um painel do centro deixa encaixar janelas ali: sem isso, um painel arrastado para fora não voltaria, e o visualizador continua como era.
- **A conferência já aceitava o centro ocupado,** então ela não mudou, e o alvo `nexum_authoring_layout` só ganhou duas sementes.

## O `--map` na linha de comando

- `--map`, sem valor, vem com `--authoring` e abre a ferramenta do mapa no lugar do visualizador. Pede `--cache`, menos na captura.
- Com ele, `--authoring` passa a aceitar `--connect`, `--account`, `--server`, `--character`, `--world-seconds`, `--record`, `--server-version` e `--replay`, com as mesmas regras de hoje entre elas. Sem `--map`, `--authoring` continua recusando a sessão.
- `--map` é recusado com `--model`, `--textures`, `--tools` e `--parts`. Com `--capture`, sai a cena de prova do mapa, sem `--cache` e sem sessão.
- **Por partes (T21):** o `--map` nasce sem a sessão e sem a captura, e recusa as opções das duas, cada uma pelo nome. A T22 passa a aceitar a sessão, e a T24, a captura.
- **O fim da sessão (T22):** a sessão que cai, é recusada ou chega ao fim da gravação deixa a janela aberta, com o estado e o motivo no Em volta. A gravação e o resumo terminam nessa hora, e o código de saída, quando a pessoa fecha, segue as regras de hoje. Com `--frames` ou `--world-seconds`, que pedem para o programa terminar sozinho, ele termina junto com a sessão, como a tela da fundação.
- **A ordem do começo (T22):** o cache, a gravação, a senha e a janela. Um cache que não abre não chega a mexer no arquivo do `--record`.
- O log diz o mapa aberto, a grade usada, os ticks e os tempos de quadro a cada 5 segundos, como nas outras duas janelas (T26), e, no fim, o resumo da sessão que o cliente já escreve. Os testes do programa leem essas linhas.

## Visão de destino

- **A grade de células:** no M3, o mapa do cache aponta para ela pelo nome, como para a de alturas. O editor do M15 grava o mesmo formato e exporta para o servidor. Outro jogo, com outra grade, usa o mesmo.
- **O `Kit/Grid`:** a grade ganha as outras duas camadas da IV.7.2 da spec de referência, sem mudar a estática: a dinâmica, com as mudanças que o servidor manda, e a de ocupação, calculada a cada tick e nunca gravada. O A\* da fatia 9 recebe a grade e a `WalkRule`; a segunda busca do original é a mesma regra, com outro primeiro valor que bloqueia. A consulta da altura do M3 também mora ali.
- **As duas regras de andar** já ficam no módulo MU: a fatia 9 calcula o caminho com a do cliente e o confere com a do servidor antes de enviar.
- **A ferramenta do mapa:** o `MapPanel` é um painel como os outros. Quando o mundo em 3D ocupar o centro, no M3, ele muda de lugar sem ser refeito, e a janela de autoria passa a ser uma só. O clique para andar da fatia 9 entra no mesmo painel, como mais um comando.
- **As áreas:** `Rules`, `Effects` e `Ui`, no módulo MU, e as outras sete do Kit entram com uma linha no `areas.txt`. Se a vigia começar a pedir ligações demais, a P-0037 deixou descrito o passo seguinte, os alvos separados.
- **A textura nítida** serve também ao minimapa e à interface do jogo.

Nada aqui fecha uma porta: o formato é pequeno e neutro, o contrato da rede e a visão do mundo não mudam, e a grade do Kit nasce com a regra vinda de fora.

## Simplificações provisórias

| Item provisório | Por que é provisório | Destino |
|---|---|---|
| Os objetos no mapa em 2D aparecem direto na célula de destino, com uma linha desde a origem, sem andar passo a passo ([TD-0074](../../docs/TECH_DEBT.md), T20) | o servidor só diz a origem e o destino; o caminho pede o A\*, que chega com o andar | fatia 9 |
| As células que o servidor muda durante a sessão não são repintadas nem mudam o que dá para andar; o painel só avisa quantas mudanças chegaram ([TD-0075](../../docs/TECH_DEBT.md), T20) | é a camada dinâmica da IV.7.2 da spec de referência. Lorencia não muda células, e guardar as mudanças acrescenta um campo à visão do mundo, que espera a P-0022 | M4 |
| A sessão abre sempre a grade base da pasta do mapa. As variantes de estado de alguns mapas (as de número N × 10 + 1 e + 2) só abrem pela lista ([TD-0076](../../docs/TECH_DEBT.md), T20) | qual variante vale depende do estado do evento, que chega com eles | M11 |
| Os mapas aparecem pela pasta e pelo número, sem o nome ([TD-0073](../../docs/TECH_DEBT.md), T16) | os nomes são dados do jogo, que entram num arquivo próprio com a fonte, quando a troca de mapa precisar deles | M4 |
| A ferramenta do mapa e o visualizador de modelos são duas telas, escolhidas na linha de comando ([TD-0077](../../docs/TECH_DEBT.md), T21) | o centro de cada uma é diferente. No M3, o mundo em 3D ocupa o centro, e os painéis passam para uma tela só | M3 |

**Muda de destino:** o [TD-0035](../../docs/TECH_DEBT.md) (os vetores gerados com a biblioteca do OpenMU) vai do M2 para o M4 (decisão 6).

## Decisões e dependências

- **ADRs novos:** o 0053, com as áreas declaradas e vigiadas (decisão 4), que complementa o [ADR 0022](../../docs/adr/0022-organizacao-do-repositorio.md) sem substituí-lo: o Kit e o módulo MU continuam com um alvo cada; e o 0054, com a grade de células, o resultado novo do índice e a versão da conversão mantida (decisão 3), que complementa o 0044 e o 0052.
- **Bibliotecas externas novas:** nenhuma.
- **Formatos da engine:** a grade de células (novo) e o índice (um valor novo, mesma versão), com a sua aprovação (decisão 3).
- **Contrato de rede:** não muda. O `.mucap` também não.
- **Travas:** `scripts/checks/` e `tests/visual/approved/`, cada mudança explicada na tarefa antes da edição (decisão 8). Na T11, também a pasta `tests/architecture/OtherGame/`, que ganhou a regra de andar do "outro jogo" e um teste (decisão do dono na T11).
- **Os arquivos reais:** o `muimport` e os testes dele passam a abrir também os `World{N}/EncTerrain{M}.att` da sua pasta (decisão 2). Os arquivos de texto continuam fechados.

## Fontes da central usadas

Base de todas: o cliente `c405ae907` e o servidor `b53c704c6`, as mesmas das outras fatias. Os três achados estão `consolidado` no índice da central.

| Comportamento | Fonte na central | Base |
|---|---|---|
| A leitura do `.att`: a cifra, o Xor3, o cabeçalho, os dois tamanhos, a ordem das células, as sentinelas e os vetores | `docs/specs/formatos/atributos-de-terreno-att.md` ("Visão geral", "Estrutura", "Leitura passo a passo" e "Criptografia e ofuscação") | `c405ae907` |
| O que cada atributo significa e como cada lado decide se dá para andar | a mesma spec ("Estrutura" e seção 5) e `docs/specs/protocolo/protocolo-106-3-m2.md` (§8.2, "O que o servidor confere" e a linha "Bloqueio" do A\*) | `c405ae907` e `b53c704c6` |
| O bit de personagem do arquivo, apagado a cada quadro | a mesma spec ("Estrutura") e `knowledge/formatos/2026-11-22-arquivo-encterrain-att.md` ("O que os dados reais mostram") | `c405ae907` |
| A pasta de cada mapa do servidor | `docs/specs/formatos/heightmap-ozb.md` ("Visão geral", "A pasta de cada mapa") e a linha "N" da spec dos atributos | `c405ae907` |
| As medições dos `.att` reais, feitas de novo pela central em 2026-12-24 (T25): os 59 arquivos, os tamanhos, as células de controle, o byte alto e o número do mapa de cada um, a marca de personagem e o maior valor | a spec dos atributos ("Medições nos arquivos reais" e "Visão geral") e o achado do `.att` ("O que os dados reais mostram") | `c405ae907` |
| Quais `.att` o jogo abre: o M igual a N, N × 10 + 1 ou N × 10 + 2 (T25) | o achado do `.att` ("Quais arquivos o cliente abre") | `c405ae907` |
| Os eixos na tela e a tabela das direções | a spec do protocolo (§8.1) | `c405ae907` e `b53c704c6` |

Os pacotes que põem os objetos na visão são os da fatia 1, sem mudança. Os números e os nomes dos monstros vêm do `characters.json`, com as fontes dele ([ADR 0050](../../docs/adr/0050-dados-dos-personagens-e-dos-monstros.md)). Nenhum documento novo do OpenMU é usado. As cores, os painéis, o zoom e as marcas são escolhas próprias: a ferramenta não existe no original.

## Suficiência das descrições

### Comportamento: a leitura do `.att`

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o arquivo e o N da pasta; 65.536 células, com o índice `y × 256 + x` | spec dos atributos, "Visão geral", "Leitura passo a passo" |
| Ordem dos passos | a cifra no arquivo inteiro, o tamanho, o Xor3 desde o byte 0, o cabeçalho, a sentinela no valor de 16 bits, o byte baixo menor que 128 | "Leitura passo a passo", §4.1, §4.2 |
| Tempos | não se aplica: a conversão é feita uma vez, no computador do dev | — |
| Limites e casos de erro | 65.540 ou 131.076 bytes; o que o original faz em cada erro; a recomendação de avisar (a nossa escolha está em "Os atributos no `muimport`") | "Leitura passo a passo" |
| Números | a chave fixa de 16 bytes, o começo `5E` e o passo `3D` da móvel; o Xor3 `FC CF AB`; as 5 sentinelas | §4.1, §4.2, "Sentinelas" |
| Camada (INV-03) | a leitura inteira no `muimport` (`Games/MuOnline/Tools`); a grade, neutra, no `Engine/Assets`; o nome no cache em `Mu/Assets` | este plano |

Exemplos esperados, calculados só com a descrição, num roteiro próprio fora do repositório, em 2026-12-23:

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| decifrar `00 01 02 … 0F` | `73 35 12 B6 96 5E 8B DD F2 61 0D F3 F3 75 9F 62` | calculado; bate com a central |
| cifrar 16 × `00` | `8F BF AE 1D 88 5F 57 B3 CE A4 B8 C4 36 C0 1A F5` | calculado; bate com a central |
| o Xor3 de `00 01 FF FF 00 00 05` | `FC CE 54 03 CF AB F9` | calculado; bate com a central |
| o arquivo sintético do mapa 1, com 1 byte por célula | 65.540 bytes, SHA-256 `c403fe4f…acd4a7a`; 64.395 células 0, 120 células 1, 1.020 células 4 e a (135, 123) com 5 | calculado; o tamanho e o SHA-256 batem com a central |
| o mesmo, com 2 bytes por célula | 131.076 bytes, SHA-256 `105a0cf9…c91b9cbe`, e a mesma grade | calculado; bate com a central |

### Comportamento: as duas regras de andar

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o valor de uma célula do arquivo; se cada lado deixa andar | spec dos atributos, seção 5 |
| Ordem dos passos | o cliente apaga os bits e compara o que sobra; o servidor compara o valor inteiro | seção 5; spec do protocolo, §8.2 |
| Tempos | a marca de personagem é refeita a cada quadro no original; aqui, ela é a camada de ocupação, da fatia 9 | "Estrutura"; o achado do `.att` |
| Limites e casos de erro | de 0 a 127 no arquivo; uma célula fora da grade não é andável (regra nossa) | "Estrutura" |
| Números | os bits de `0x01` a `0x80`; o limiar 2 | "Estrutura", seção 5 |
| Camada (INV-03) | os bits, os nomes e as duas regras em `Mu/World`; a grade e a comparação, sem nenhum número, em `Kit/GridRpg` | este plano |

| Valor | O cliente anda | O servidor deixa | De onde veio |
|---|---|---|---|
| 0 e 1 | sim | sim | calculado; bate com a seção 5 |
| 2 e 3 | sim, porque a marca gravada é apagada | não | calculado pela descrição |
| 4, 5, 8 e 16 | não | não | calculado; bate com a seção 5 |
| 32, 33, 64, 65 e 96 | sim | não | calculado; bate com a seção 5 |
| 68 (altura especial e sem passagem) | não | não | calculado pela descrição |

A central conta 659 células de risco na pasta 19, comparando o arquivo do cliente com o do servidor. A ferramenta aplica as duas regras ao mesmo arquivo, então o número dela pode ser outro, e nenhum critério o fixa.

### Comportamento: a pasta de cada mapa

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o número do mapa no servidor; o N da pasta | spec das alturas, "A pasta de cada mapa" |
| Ordem dos passos | as exceções primeiro; senão, o mapa + 1 | a mesma |
| Tempos | não se aplica | — |
| Limites e casos de erro | um mapa sem grade no cache é avisado no painel (regra nossa) | este plano |
| Números | 11 a 17 e 52 → 12; 18 a 23 e 53 → 19; 24 a 29 e 36 → 25; 45 a 50 → 47; 32 → 10 | a mesma |
| Camada (INV-03) | `Mu/World` | este plano |

| Mapa | Pasta esperada | De onde veio |
|---|---|---|
| 0, 1, 2, 3 e 4 | 1, 2, 3, 4 e 5 | calculado; bate com as sentinelas da central |
| 10, 30, 33 e 51 | 11, 31, 34 e 52 | calculado pela descrição |
| 11, 17 e 52; 18, 23 e 53; 24, 29 e 36; 45 e 50; 32 | 12; 19; 25; 47; 10 | calculado pela descrição |

### Comportamento: o personagem e os objetos em volta

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | os eventos neutros da fatia 1: quem entrou, saiu, andou e foi corrigido, com as células | spec do protocolo, §8; a visão do mundo de hoje |
| Ordem dos passos | a ordem em que o servidor mandou (INV-09) | a mesma |
| Tempos | o andar, passo a passo, fica para a fatia 9 | "Simplificações provisórias" |
| Limites e casos de erro | um objeto morto não gera saída da visão | §8, `C1 14` |
| Números | a tabela das direções; +X para baixo-direita e +Y para cima-direita na tela do jogo | §8.1 |
| Camada (INV-03) | `Mu/MapTool`, com a tabela das direções em `Mu/World` (T20); nada novo na Engine nem no Kit | este plano |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| um objeto em (130, 128), com o mapa a 8 pixels por célula centrado em (128, 128) | a marca fica 16 pixels à direita do centro, na mesma altura | calculado pela orientação escolhida |
| um objeto em (128, 130), na mesma vista | a marca fica 16 pixels acima do centro | calculado pela orientação escolhida |
| um objeto virado para o valor 3 (dx +1, dy 0) | o traço aponta para a direita | calculado pela tabela da §8.1 |

Perguntas abertas para a central: nenhuma

## Riscos

- **A fatia tem 28 tarefas,** perto das fatias 5 a 7 (de 27 a 30). Se ela crescer, o que pode sair sem quebrar o resto é a vigia das áreas (tarefa 5) ou o painel Em volta com a lista clicável, e a escolha é sua.
- **As cores se confundirem,** com sete tipos de célula e três marcas por cima. A cena de prova tem todas juntas, e você decide na imagem.
- **Uma placa por software da CI desenhar um pixel diferente** na cena nova, como nas fatias 4 e 5. A cena não tem a borda de brilho que causou aquelas diferenças. Se acontecer, a diferença vai para você, sem eu mudar a tolerância.
- **A textura nítida amostrar diferente em cada placa** quando a borda de uma célula cai no meio de um pixel. Os testes do Render comparam só pontos longe das bordas, e a cena de prova usa um zoom inteiro.
- **Os alvos de fuzzing das leituras antigas** podem achar algo na hora nova. A entrada vira semente, o leitor é corrigido com um teste, e o alvo roda de novo.
- **A sua pasta não ser a mesma cópia da central** nos `.att`. Nas outras partes, todos os números bateram. Uma diferença é investigada; se depender do original, a pergunta vai para a central.
- **O GitHub sem máquina do macOS:** um job cancelado não conta e é pedido de novo.
- **A interrupção:**
  - **o `import`** segue a ordem de hoje: os resultados, cada um num arquivo novo que toma o lugar do anterior, depois o índice e por último o relatório. Uma importação interrompida deixa o índice anterior inteiro, e a próxima refaz o que falta. O teste da interrupção ganha uma grade de atributos;
  - **a arrumação da ferramenta do mapa** é gravada só no fim, pelo mesmo caminho da do visualizador: uma queda deixa o arquivo de antes, e o teste de hoje passa a cobrir os dois nomes;
  - **a sessão gravada com `--map`** usa as mesmas peças do `--record` de hoje, com o mesmo limite do [TD-0039](../../docs/TECH_DEBT.md): se o programa travar, a gravação se perde;
  - **a captura da cena** só troca o arquivo quando a imagem está inteira;
  - **a leitura de um mapa** que para no meio, porque o programa fechou, não grava nada. O teste fecha a ferramenta com uma leitura pendente.

## Dados de fora (INV-12)

| Dado | Conferência do Nexum | Alvo de fuzzing |
|---|---|---|
| O `EncTerrain{M}.att` da instalação | o N e o M do caminho, que têm de caber em 32 bits (T09); o tamanho exato antes de qualquer conta (o arquivo inteiro já tem no máximo 128 MiB); o cabeçalho; cada byte baixo menor que 128 | `muimport_att` |
| A grade de células do cache (`.nxcells`) | `ParseCellField`: a marca, as versões, as colunas e as linhas de 1 a 4.096 e o tamanho exato | `nexum_assets_cell_field` |
| O índice do cache, com o resultado novo | `ParseCacheIndex`, com sementes novas para o resultado "células" | `nexum_assets_cache_index` |
| As leituras antigas do `muimport` que a P-0055 e a BUX em `Formats/Crypto` mudam | as mesmas de hoje, com os mesmos motivos | `muimport_ozb`, `muimport_ozt`, `muimport_ozj`, `muimport_tables`, `muimport_audio` e `muimport_model` |
| Os pacotes do mundo, na sessão ao vivo | a tradução de hoje, sem mudança; a célula de um objeto e o número do mapa são conferidos contra a grade aberta antes de desenhar, e a direção, contra a tabela das oito (T20) | `muonline_dialect_packets` |
| A gravação do `--replay` | a leitura de hoje, sem mudança | `muonline_recording` |
| O nome dos jogadores, mostrado pelo ImGui | o UTF-8 conferido antes, com `?` no lugar dos bytes ruins e dos caracteres de controle (T19); mostrado como texto puro, nunca como formato nem identificador. Sem leitor novo: a conferência é a do Core, provada com nomes inválidos em `muonline_tests` | não se aplica |
| A arrumação das janelas da ferramenta do mapa (`map-layout.ini`) | a mesma da do visualizador: o tamanho, o UTF-8, a soma e o encaixe, nó por nó, antes de o ImGui ler qualquer coisa, com ou sem um painel no centro (T14) | `nexum_authoring_layout` |
| O `characters.json`, para o nome dos monstros | o leitor de hoje, sem mudança | `muonline_characters_data` |
| A linha de comando, com o `--map` | `ParseClientOptions`: cada combinação errada é recusada com o motivo | não se aplica |
| As variáveis `NEXUM_REAL_DATA` e `NEXUM_OPENMU_ADDRESS`, só nos testes | as de hoje, que recusam o valor vazio | não se aplica |

A hora de fuzzing do CA-18 roda os alvos das quatro primeiras linhas. Se uma leitura antiga não mudar na tarefa 1, o alvo dela sai do pedido, com o motivo no `one-hour.txt`. Os da rede e da gravação têm a hora deles na fatia 9 ([TD-0026](../../docs/TECH_DEBT.md)).

## Testes

| Critério | Como é provado | Onde o efeito é observado |
|---|---|---|
| CA-01 | `muimport_tests` (os textos do relatório e dos motivos, sem mudar nenhum esperado) | o relatório gravado e o motivo devolvido |
| CA-02 | `scripts/checks/tests/test_cpp_rules_check.py`, com a sabotagem | a saída da checagem `cpp-rules` |
| CA-03 | `scripts/checks/tests/test_terms_check.py`, com a sabotagem | a saída da checagem `terms` |
| CA-04 | `scripts/checks/tests/test_architecture_check.py`, com a sabotagem | a saída da checagem `architecture` |
| CA-05 | `nexum_assets_tests` (os bytes fixos, a ida e a volta, a origem e cada recusa), `nexum_assets_allocation_tests` e as sementes do `nexum_assets_cell_field` | os bytes gravados e o motivo devolvido |
| CA-06 | `nexum_assets_tests` (o valor novo, as recusas e o índice de hoje) e `muonline_tests` (a lista dos modelos com uma entrada nova) | o índice lido e a lista do visualizador |
| CA-07 | `muimport_tests` (os vetores e os dois arquivos da central, cada recusa e cada aviso) e as sementes do `muimport_att` | a grade lida e o motivo devolvido |
| CA-08 | `muimport_tests` (o `check`, o `import`, o cache da fatia 7, a segunda importação e a interrupção) | o cache e o índice gravados |
| CA-09 | `muimport_tests` (o relatório e o resumo) | o relatório gravado |
| CA-10 | `nexum_gridrpg_tests`, `muonline_tests` (os 14 valores e as pastas) e `other_game_tests` | a resposta da grade |
| CA-11 | `nexum_authoring_tests` (as proporções, o centro e um arquivo salvo antes) e `muonline_tests` (as duas ferramentas na mesma pasta) | o lugar das janelas e os arquivos gravados |
| CA-12 | `nexum_render_tests` (a textura nítida em cada backend) e `muonline_tests` (a imagem, o zoom, o arrasto e a linha de baixo, com cliques de mentira) | os pixels lidos da placa e o que o painel desenhou |
| CA-13 | `muonline_tests` (a lista, as camadas, o Inspetor e cada cache com problema) | o que os painéis desenharam |
| CA-14 | `muonline_tests` (a gravação de referência e eventos escritos no teste) | o lugar das marcas e o texto dos painéis |
| CA-15 | `muonline_tests` (as opções e cada recusa), `muclient_map_tool_opens_a_map` e `muclient_map_tool_replays_the_reference_recording`, com o programa inteiro | o log e o código de saída |
| CA-16 | `muonline_frame_allocation_tests`, nas duas rodadas do Windows, com a sabotagem; o que ficou fora da conta está logo abaixo (T23) | a memória contada |
| CA-17 | `visual_proof_0008_map_tool` e `muonline_tests` (a cena, a captura, as opções e cada recusa, T24) | a imagem capturada, comparada com a aprovada, e os pixels dela |
| CA-18 | as sementes do `muimport_att` e do `nexum_assets_cell_field`, nos 3 sistemas, os 60 segundos na CI e a rodada do fluxo `fuzz-hour`, com o link no report | o resultado dos testes e os jobs da rodada |
| CA-19 | `muimport_real_data_tests`, com a sua pasta, numa rodada à parte | as contagens conferidas |
| CA-20 | verificação manual minha, com a saída dos comandos copiada no report, e o `openmu_muclient_map_tool`, com o servidor de teste no ar | o resumo do terminal, o log do cliente e o do servidor |
| CA-21 | verificação manual no fechamento | os documentos |

A etiqueta `[0008-CA-xx]` vai só nos programas e nos arquivos da coluna "Como é provado" (P-0050).

**O quadro medido no CA-16 (T23)** é o do `MapApp` de verdade, na ordem do `Iterate`: os eventos da pessoa, as ferramentas, a rede e os relógios do replay, as leituras, os ticks e o desenho. O teste troca duas coisas, pelo `MapApp::Frame`:

- **o tempo,** que é o do teste e não o do relógio, para nada depender da velocidade do computador;
- **o desenho,** que vai para um alvo sem janela da mesma placa. Com a janela, o SDL deixa dois quadros na fila e às vezes precisa de uma terceira lista de comandos, que no Metal pede memória depois do aquecimento: o teste falharia só às vezes ([Render](../../docs/modules/render.md#conceitos)).

Ficou de fora só o que essa troca tira: a leitura do relógio e o envio do quadro à janela (`ToolWindow::Draw`). Medido uma vez neste computador, com a janela de verdade, no Vulkan e no Direct3D 12, ele também não pediu memória em 1.000 quadros. Abrir um mapa, trocar de mapa e ter mais objetos na visão do que antes não são quadros comuns, e a [página do módulo](../../docs/modules/mu-maptool.md#conceitos) diz tudo o que pode pedir memória.

## Diagramas

```mermaid
flowchart LR
    A["os .att da instalação"] --> I["muimport:<br/>lê, confere e converte"]
    I --> C["cache:<br/>grades .nxcells e índice"]
    C --> W["worker:<br/>lê e confere a grade"]
    W --> G["Kit Grid:<br/>atributos e regra de andar"]
    G --> M["ferramenta do mapa:<br/>painéis na casca"]
    S["OpenMU ao vivo<br/>ou gravação .mucap"] --> O["cliente online:<br/>eventos neutros"]
    O --> V["visão do mundo:<br/>personagem e objetos"]
    V --> M
    R["módulo MU:<br/>atributos, regras e pastas"] --> G
```
