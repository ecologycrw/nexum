# Módulo: MU, Characters

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

Os personagens e os monstros do MU como dados e regras. Desde a fatia 1, a aparência que o servidor manda de cada personagem. Desde a fatia 6, os dados dos personagens e dos monstros, lidos do arquivo de dados próprio do jogo, o `characters.json`; os estados de cada figura (a ação que cada estado toca, a velocidade e o modo de fim); e o que os dados decidem do desenho de um monstro. A área não lê arquivos, não carrega modelos e não desenha: quem lê o arquivo e abre as figuras é o [visualizador](mu-viewer.md), e o estado e a luz de cada malha são do [MU: Assets](mu-assets.md). Ainda não existem o ciclo de ações que o servidor comanda ([TD-0069](../TECH_DEBT.md)) nem o bônus da velocidade de ataque ([TD-0063](../TECH_DEBT.md)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/Characters` e entra nos dois builds. O leitor usa o leitor de JSON do [Core](core.md) e o `ClipEnd` do [Animation](animation.md) |
| `muonline_data` | Games | copia os arquivos de `Games/MuOnline/Data/` para a pasta `data` ao lado do `MuClient`, nos dois builds; o `MuClient` espera por ele (`Games/MuOnline/App/CMakeLists.txt`) |
| `muonline_real_cache_tests` | Games | o teste do cache real, que só roda no computador do dev, com o `NEXUM_REAL_CACHE` |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/Characters/`: `Appearance.hpp`, `CharactersData.hpp`, `FigureStates.hpp` e `MonsterDrawing.hpp`. O código fica em `Games/MuOnline/Private/Characters/`. O arquivo de dados é o `Games/MuOnline/Data/characters.json`.

## Conceitos

- **A aparência** (`Appearance.hpp`, fatia 1): como um personagem aparece para os outros, igual na lista de personagens e nos jogadores que entram na visão: a classe, a pose, as marcas e um resumo de cada item que ele veste, só com o que o desenho precisa. A aparência estendida de 27 bytes vira esse componente na leitura do protocolo ([MU: Protocol](mu-protocol.md)).
- **O arquivo de dados** (`characters.json`, [ADR 0050](../adr/0050-dados-dos-personagens-e-dos-monstros.md)): o primeiro arquivo de dados próprio do jogo, na pasta do [ADR 0040](../adr/0040-pasta-de-dados-do-modulo-mu.md), com só o que é usado e a fonte de cada número ([ADR 0037](../adr/0037-dados-do-jogo-e-animacoes.md)). No formato 1, ele guarda:
  - **o modelo do jogador** (`player`): o `player/player`, cujo esqueleto e cujas ações as peças e os corpos usam, e a pasta das texturas deles;
  - **as 16 ações do jogador** que algum estado usa (`playerActions`), cada uma com a velocidade em chaves por tick, o modo de fim, o tipo do bônus e a fonte;
  - **as 7 classes** (`classes`), cada uma com a ação de cada estado, as velocidades do andar e do correr, que tomam o lugar das das ações, se o cabelo pulsa e as formas: a primeira e as evoluções, 18 ao todo, cada uma com o nome e o modelo das 5 peças do corpo (cabeça, armadura, calça, luvas e botas), 90 peças;
  - **os 17 modelos de monstro** (`monsterModels`), cada um com a pasta das texturas e as 7 ações do ciclo, com a velocidade, o fim e a fonte;
  - **os 20 monstros do M1** (`monsters`), pelo número do servidor, com o nome, o mapa e o nível no servidor (valores do OpenMU, com a licença no [THIRD_PARTY](../THIRD_PARTY.md)), o nível visual e o que se desenha: um modelo de monstro, com a malha escondida (`hiddenMesh`), a malha de brilho (`glowMesh`) e a força dela (`glowStrength`), ou o corpo de um personagem (`body`), o Skeleton, com os modelos desenhados sobre a pose do jogador, a pasta das texturas, a classe cujas velocidades do andar e do correr o corpo toma e a ação de cada estado.

  Cada classe, ação, modelo e monstro tem a fonte (`source`), no modelo "spec das animações, seção N (o que é)", em palavras próprias, sem nomes do código nem dos formatos originais (a checagem `terms` recusa). Os nomes dos campos são do Nexum, menos a malha escondida (`hiddenMesh`), a de brilho (`glowMesh`) e o nível visual (`lookLevel`), que têm o nome do campo do formato do jogo descrito na central, para comparar o arquivo com ela ([ADR 0050](../adr/0050-dados-dos-personagens-e-dos-monstros.md), item 6). O build copia o arquivo para a pasta `data` ao lado do `MuClient` (o alvo `muonline_data`), que o visualizador monta no VFS ([MU: Viewer](mu-viewer.md)). Um campo novo do formato entra no leitor, com o teste de cada recusa, no escritor do alvo de fuzzing e nas sementes aceitas.
- **O leitor** (`CharactersData.hpp`, CA-04 da fatia 6): o `ReadCharactersData(texto)` lê o texto pelo leitor de JSON do [Core](core.md) e confere cada campo (INV-12): o tipo, a faixa, as repetições e as referências entre as partes. Ele recusa um campo que falta, de outro tipo ou que o formato não conhece; outro formato que não o 1, antes de qualquer campo; uma velocidade fora de 0 a 10 (`kFastestActionSpeed`, um limite do Nexum contra um número digitado errado); um fim ou um bônus que não existe; uma ação, uma classe, um modelo de monstro ou um número de monstro repetido; um estado cuja ação não está em `playerActions`; uma classe ou um corpo sem cada um dos estados; uma classe sem forma ou com mais de 3; uma forma sem uma das 5 peças; um nome que não forma um caminho do cache ([MU: Assets](mu-assets.md)); um modelo de monstro sem exatamente 7 ações; um monstro cujo modelo ou cuja classe não existe, ou sem modelo e sem corpo, ou com os dois; um nível que não é um número inteiro de 0 a 65535; um nível visual sem luz conhecida (a tabela única `kLookLevelLights`, de `Mu/Assets/MeshDrawing.hpp`); uma malha de brilho que é a malha escondida; e uma fonte, um nome ou um mapa vazio. A recusa diz o caminho do campo e o motivo, como "monsters[3].glowMesh: is the same mesh as the hiddenMesh"; um texto que não é JSON fica com o motivo do Core, com a linha e a coluna. Os nomes dos campos e as recusas estão nos comentários do cabeçalho.
- **Os estados de uma figura** (`FigureStates.hpp`, CA-06 da fatia 6): o `ClassStates(dados, classe)` e o `MonsterStates(dados, monstro)` dão cada estado da figura, na ordem do tipo dela: um personagem tem os 6 do `ClassState` (parado, andar, correr, soco, dano e morte), igual em cada forma; um monstro com um modelo de monstro, as 7 ações do ciclo (`MonsterState`, as ações 0 a 6); e um monstro com o corpo de um personagem, o Skeleton, os 8 do `BodyState`, com o parado na zona segura e o aparecer. Cada estado (`FigureState`) tem o nome em português ("Parado", "Andar", "Ataque 1"), que o painel Animações mostra, a ação, a velocidade e o modo de fim, o tipo do bônus e duas fontes, a da ação e do fim e a da velocidade. As regras vêm da central: a ação de um estado é a que a classe dá, e a forma não a muda (seção 3.3 da spec das animações); a velocidade é a da ação, menos no andar e no correr, que tocam a velocidade da classe, ou da classe do corpo (seções 3.2 e 8.5); e o fim é o da ação. O `FigureStates` guarda os estados sem pedir memória, e os textos são vistas dos dados: eles vivem enquanto os dados vivem, e um temporário não os dá. O bônus da velocidade de ataque não entra ([TD-0063](../TECH_DEBT.md)).
- **O desenho de um monstro pelos dados** (`MonsterDrawing.hpp`, CA-10 da fatia 6): o `MeshesOfMonster(monstro)` dá a malha do modelo de monstro que os dados deixam fora do desenho e a que brilha, como o `StateOfMesh` do [MU: Assets](mu-assets.md) as recebe, e nenhuma num monstro com o corpo de um personagem; o `GlowStrengthOfMonster(monstro)` dá a força do brilho dos dados, ou 1 sem malha de brilho (seção 6.1 da spec de luz e materiais). O desenho em si, o estado de cada malha e a luz do nível visual, fica em `Mu/Assets`.

## Como usar

O visualizador ([MU: Viewer](mu-viewer.md)) lê o arquivo uma vez, antes do primeiro quadro (`Mu/Viewer/CharactersFile.hpp`), e dá os dados aos painéis Personagens e Monstros. Ao abrir uma figura, ele monta o pedido dos modelos pelos dados, guarda os estados dela com o `ClassStates` ou o `MonsterStates` e, num monstro, passa ao desenho o `MeshesOfMonster` e o `GlowStrengthOfMonster`. A ferramenta do mapa ([MU: MapTool](mu-maptool.md)) usa dos mesmos dados só o nome de cada monstro, pelo número do tipo.

## Fontes da central

A base do cliente é a `c405ae907`, e a do servidor, o OpenMU `b53c704c6`, como no [plano da fatia 6](../../specs/0006-classes-e-monstros/plan.md#fontes-da-central-usadas):

| Comportamento | Fonte na central |
|---|---|
| A velocidade, o modo de fim e o tipo do bônus das ações do jogador, e as velocidades do andar e do correr de cada classe | `docs/specs/render/animacoes.md` (seções 2, 3, 3.1 e 3.2) e `knowledge/render/2026-12-01-playspeed-e-loop-das-animacoes.md` |
| A ação de cada classe em cada estado | `docs/specs/render/animacoes.md` (seção 3.3) e `knowledge/render/2026-12-16-acoes-do-jogador-por-classe.md` |
| As 18 formas e as 5 peças de cada uma, e o pulso do cabelo | `docs/specs/render/animacoes.md` (seções 9 e 9.1), `docs/specs/render/luz-e-materiais-dos-modelos.md` (seção 8.5) e `knowledge/render/2026-12-16-corpo-do-jogador-sem-equipamento.md` |
| As peças que usam o osso 49 (o teste do cache real) | `docs/specs/render/animacoes.md` (seção 9.1, corrigida em 2026-12-19) e `knowledge/render/2026-12-19-osso-49-na-calca-do-blade-knight.md` |
| Os 20 monstros: o mapa e o nível no servidor, os modelos, as pastas, as malhas, as ações de cada modelo e o corpo do Skeleton | `docs/specs/render/animacoes.md` (seções 8, 8.1 a 8.5), `docs/specs/formatos/modelos-glb-e-json.md` ("Monstros e NPCs") e `knowledge/render/2026-12-05-animacoes-dos-20-monstros-do-m1.md` |
| A força do brilho dos monstros e o nível visual | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seções 3, 6 e 6.1) e `knowledge/render/2026-12-16-respostas-da-fatia-6-laboratorio-e-original.md` |
| A aparência de um personagem (fatia 1) | `docs/specs/protocolo/protocolo-106-3-m2.md` (seção 7.2) |

O limite das velocidades, o formato do arquivo e os nomes dos estados em português são do próprio Nexum.

## Invariantes relevantes

- **INV-12:** o texto do arquivo é conferido pelo leitor de JSON do Core antes da biblioteca, e cada campo, aqui, com o caminho e o motivo; os dois leitores têm alvos de fuzzing.
- **INV-16:** cada número do arquivo vem de uma spec da central, com a fonte ao lado, e os testes o conferem contra tabelas escritas a partir das seções, separadas do arquivo.
- **INV-13:** os estados de uma figura ficam num `FigureStates` de tamanho fixo, que não pede memória.
- **INV-03:** os números e os nomes do MU ficam aqui e no arquivo de dados; a engine recebe só o `ClipEnd`, as velocidades e a peça neutra do `CheckPartFits`.
- **INV-08 e INV-17:** o teste do cache real lê só o cache convertido, e nada do cache nem o caminho dele entra no repositório.

## Testes

Em `Games/MuOnline/Tests/` (`muonline_tests`):

- `CharactersDataTest.cpp` (`[0006-CA-04]`, com textos próprios): a leitura do jogador e de cada ação, de cada classe, com os estados em qualquer ordem, e das formas, de cada modelo de monstro e de cada monstro, com um modelo ou com um corpo, as bordas de cada faixa, e cada recusa do leitor, com o caminho do campo e o motivo, inclusive o texto que não é JSON, com o motivo do Core;
- `CharactersFileTest.cpp` (`[0006-CA-04]`): o arquivo do repositório lido inteiro, com as contagens, a velocidade, o fim e o bônus de cada ação, cada classe com as formas e as peças, cada modelo de monstro, cada um dos 20 monstros, com o mapa, o nível e o que se desenha, o Skeleton com o corpo sobre a pose do jogador, e só as ações e os modelos usados, conferidos contra tabelas escritas a partir das seções da central;
- `FigureStatesTest.cpp` (`[0006-CA-06]`, com o arquivo do repositório): a ação de cada classe em cada estado, as 18 formas com as ações da classe, a velocidade e o fim de cada estado, com o andar e o correr da classe, os estados do corpo do Skeleton e as 7 ações do ciclo de cada monstro;
- `FigureLoopsTest.cpp` (`[0006-CA-05]`): as 7 ações dos 17 modelos de monstro, tocadas pelo avanço do [Animation](animation.md), tick a tick, com as velocidades do arquivo, até a volta que a central contou (o Hound em 76 ticks, e não 75, pela soma em `float`), os exemplos das classes e o aparecer do Skeleton, que para no 38º tick;
- `MeshDrawingTest.cpp`: com a `[0006-CA-10]`, a malha escondida e a de brilho dos dados, que o `MeshesOfMonster` dá ([MU: Assets](mu-assets.md)).

As tabelas da central ficam em cabeçalhos dos testes: `RepositoryCharacters.hpp` lê o arquivo do repositório pelo `NEXUM_CHARACTERS_FILE` (no `CMakeLists.txt` dos testes) e dá o texto, os dados lidos e o lugar de uma classe e de um monstro; `MonsterActionsTable.hpp` tem a tabela da seção 8.3 da spec das animações (as chaves e os ticks de cada ação dos 17 modelos), que as voltas e o teste do cache real usam.

O leitor tem um alvo de fuzzing, o `muonline_characters_data` (`CharactersDataFuzzTest.cpp`, com as sementes em `Games/MuOnline/Tests/FuzzSeeds/CharactersData`): ele confere o motivo do Core no texto que não é JSON, o caminho de um campo nas outras recusas, cada promessa do `CharactersData.hpp` nos dados lidos e a forma única deles, escrita de volta e lida como os mesmos dados. As sementes rodam como um teste comum nos 3 sistemas, e o alvo roda de verdade na CI do Linux com Clang; no fim do M1, ele rodou 1 hora sem falha.

**O teste do cache real** (`RealCacheTest.cpp`, `muonline_real_cache_tests`, `[0006-CA-14]`): com o `NEXUM_REAL_CACHE` apontando para o cache que o `muimport` fez dos arquivos do jogo, lido pelo VFS, ele confere as 90 peças das 18 formas do arquivo de dados (os ossos, as malhas, os vértices e os triângulos de cada malha da seção 9.1, os ossos 0 a 50 iguais aos do `player/player`, cada peça cabendo nele pelo `CheckPartFits`, e o osso 49 só nas 8 calças que a central lista), o próprio `player/player` (60 ossos, 284 ações e as chaves das 16 ações do arquivo), o corpo do Skeleton e as 7 ações dos 17 modelos de monstro. O cache guarda um vértice para cada combinação de vértice, normal e UV da origem, então os vértices da central são contados como os lugares diferentes de cada malha. Sem a variável, como na CI, o programa escreve que foi pulado, e o CTest o conta como pulado, nunca como aprovado; uma pasta sem o `cache.nxindex` falha, com o motivo. Como rodar está no [guia de desenvolvimento](../setup/DEV.md#o-teste-do-cache-real).

## Itens provisórios

- [TD-0063](../TECH_DEBT.md): o soco e os ataques do Skeleton sem o bônus da velocidade de ataque; os estados guardam só o tipo do bônus (M4).
- [TD-0069](../TECH_DEBT.md): um estado de cada vez, escolhido à mão, sem o ciclo de ações que o servidor comanda (M4).
