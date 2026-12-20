# Plano da fatia 6: As classes e os 20 monstros

## Resumo para o dono

Primeiro, as duas checagens pequenas da `docs` (P-0042 e P-0046). Depois, a biblioteca JSON entra no `Engine/Core`, atrás de um leitor nosso, e nasce o arquivo de dados `characters.json`, com o leitor do MU que confere cada campo. Em seguida vêm as regras dos personagens e dos monstros no módulo MU, a montagem do corpo sobre o esqueleto do jogador e, por último, o visualizador, que abre as figuras pelos painéis novos e toca cada estado no ritmo do jogo.

## Abordagem

A ordem vai do que tem mais dependentes para o que é só do visualizador. Cada passo termina com teste e commit; os passos maiores viram duas ou três tarefas no `tasks.md`.

1. **As checagens da `docs`** (P-0042 e P-0046), na trava `scripts/checks/`, com os testes e a sabotagem.
2. **A biblioteca JSON.** O `vcpkg.json` ganha o `yyjson`; a licença é conferida no pacote instalado e registrada no THIRD_PARTY; a `architecture` passa a aceitá-lo só no `Engine/Core`; a linha da cópia da spec entra em "Ajustes feitos na adoção". O ADR 0050 entra aqui, com a parte da biblioteca.
3. **O leitor neutro de JSON no `Engine/Core`** (`Nexum/Core/Json.hpp`), com a conferência do texto antes da biblioteca, os testes de recusa com o motivo e a posição, e o alvo de fuzzing `nexum_core_json`.
4. **O arquivo de dados e o leitor do MU** (`Mu/Characters`): o formato, as recusas com o caminho do campo, o alvo `muonline_characters_data`, e o `characters.json` com as 16 ações, as 7 classes, os 17 modelos de monstro e os 20 monstros, cada número com a fonte. O build copia a pasta `Games/MuOnline/Data/` para a pasta `data` ao lado do `MuClient`. O ADR 0050 ganha a parte do arquivo.
5. **As velocidades e as escolhas, contra a central:** o teste das voltas (CA-05) e o das ações de cada classe (CA-06), que usam o arquivo do repositório.
6. **A peça sobre o esqueleto, no `Engine/Animation`:** a conferência de que uma peça cabe num esqueleto (CA-07), e o ADR 0051 (P-0039, opção A).
7. **As contagens do Render** com a cena e a lista 2D separadas (P-0047).
8. **O desenho com os dados, no `Mu/Assets`:** a malha escondida e a malha de brilho pelos dados, a luz do nível visual, a luz do próprio jogador e o pulso do cabelo (CA-10).
9. **A abertura de figuras no visualizador** (P-0048): a classe nova com a fila de cargas; o personagem montado sobre o `player/player`; o monstro; o Skeleton; as pastas das texturas pelos dados; e a cena de prova das peças (CA-07).
10. **Os painéis:** Personagens e Monstros, o Animações com os estados, o Controles com a velocidade do jogo (TD-0055) e o inspetor da figura.
11. **O quadro sem memória com as figuras** (CA-12) e **a cena de prova da casca** com os painéis novos (CA-13), que você aprova.
12. **O cache real no seu computador** (CA-14 e CA-15) e **a documentação viva.**

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `scripts/checks/` | a `docs` com os destinos vencidos (P-0042) e os alvos de fuzzing dos planos (P-0046); a `architecture` com o dono do `yyjson` |
| `vcpkg.json` | o `yyjson` 0.13.0, entre as bibliotecas principais |
| `nexum_core` | o leitor neutro de JSON (`Nexum/Core/Json.hpp`), com o `yyjson` só em `Private/`, e o alvo `nexum_core_json` |
| `nexum_platform` | a pasta do programa (`ProgramFolder`), onde fica a pasta `data` |
| `nexum_animation` | a conferência da peça sobre o esqueleto |
| `nexum_render` | as contagens do quadro com a cena e a lista 2D separadas |
| `MuOnline` (`Mu/Characters`) | o leitor do `characters.json`, as classes, as formas, os estados dos monstros e as regras de escolha; o alvo `muonline_characters_data` |
| `MuOnline` (`Mu/Assets`) | o estado de cada malha com a malha escondida e a de brilho dos dados; a luz do nível visual, a do próprio jogador e o pulso do cabelo |
| `MuOnline` (`Mu/Viewer`, só no build de desenvolvimento) | a abertura de figuras numa classe própria; os painéis Personagens e Monstros; o Animações, o Controles e o inspetor da figura |
| `MuClient` (`App`) | a pasta `data` copiada pelo build e montada no VFS; a cena de prova das peças |
| `muonline_tests`, `muonline_frame_allocation_tests`, `muonline_real_cache_tests` (novo) | os testes das regras, dos painéis, do quadro sem memória e do cache real |
| `tests/visual` | a cena `visual_proof_0006_authoring_shell` (no lugar da 0005) e a `visual_proof_0006_puppet_parts` |

## Visão de destino

- **O leitor de JSON é o de todo o Nexum:** a configuração e o relatório de falhas do M7, o catálogo de sons e o socket de automação usam o mesmo leitor neutro. O `yyjson` também grava, o que a configuração vai pedir; a escrita entra quando ela chegar.
- **O `characters.json` cresce por marco,** sempre só com o que é usado e com a fonte de cada número: os monstros de cada mapa no M4 e depois, os NPCs e as ações de combate. Se ficar grande, ele se divide por família, sem mudar o leitor neutro.
- **A figura do visualizador é o começo do personagem do jogo.** No M4, um personagem vira uma entidade com a pose por tick e as peças escolhidas pela aparência que o servidor manda: um elmo toma o lugar da cabeça, uma armadura o da armadura do corpo nu. As 5 peças desta fatia são esse mesmo sistema, com as peças do corpo nu. Os anexos (as armas pelo osso), as asas e os tecidos entram nele.
- **As regras de escolha** (a ação de cada classe em cada estado, os estados dos monstros) são o começo da máquina de estados do M4, que o servidor comanda pelos eventos neutros. A tabela é de dados; a máquina, de código.
- **A conferência da peça sobre o esqueleto** vale para qualquer jogo que monte corpos por peças: ela não tem número do MU.
- **O Enhanced** (M14) pede uma escolha nova para a pose, pelo ADR 0051, sem mudar o Classic.

## Simplificações provisórias

| Item provisório | Por que é provisório | Destino |
|---|---|---|
| O visualizador toca um estado por vez, escolhido por você: não há o ciclo de ações que o servidor comanda (o contador do ataque dos monstros, a morte 14 ticks depois do pacote, o desvanecer e o afundar, os estilos de morte, a aparição com fade-in, a primeira volta do jogador que entra na visão, a regra de correr) | o ciclo é do jogo online, com os eventos neutros e as entidades do M4 | M4 |
| O soco e os ataques do Skeleton tocam a velocidade base, sem o bônus de `AttackSpeed`, e não há o bônus de magia nem a escolha de quem são os atributos dos outros jogadores | o visualizador não tem atributos; as faixas do bônus são regras em C++ que chegam com os personagens online, e o teste no laboratório decide os atributos dos outros jogadores antes do fim do M4 (ADR 0037) | M4 |
| Cada figura é enquadrada sozinha, sem a escala da classe ou do monstro, sem a altura do Budge Dragon ao andar e sem o giro da cabeça | importam com a figura no mundo, ao lado de outras e sobre o terreno | M4 |
| Não há as armas dos monstros, os anexos, as asas, os tecidos (a capa do Magic Gladiator na 1ª forma, as tiras de cabelo e a saia do Dark Lord) nem a sombra do corpo | chegam com os personagens no mundo, que pedem os anexos pelo osso, a física dos tecidos e a sombra plana | M4 |
| O brilho do Ice Monster não rola a textura | a engine ainda não desloca a textura de uma malha; os objetos de Lorencia que rolam chegam no M3 ([TD-0058](../../docs/TECH_DEBT.md)), e a mesma peça serve aos dois | M3 |
| A força do brilho não cai para 0,05 depois de um fade-in (Beetle Monster e Ice Queen) | o fade-in é do ciclo do M4 | M4 |
| Os efeitos dos monstros (fumaça, fogo, luz nos olhos e flechas) não aparecem | são efeitos visuais | M5 |

## Decisões e dependências

- **ADR 0050 (novo): os dados dos personagens e dos monstros.** O `characters.json` na pasta do ADR 0040, copiado pelo build para a pasta `data` ao lado do programa e lido pelo VFS; os dados de desenho dos monstros (a malha escondida, a de brilho e a força, o nível visual) e as peças de cada forma, além dos dados de animação do ADR 0037, com a mesma regra: só o usado, com a fonte e com nomes próprios, menos os campos do formato do jogo que a central descreve (`hiddenMesh`, `glowMesh` e `lookLevel`), que ficam com o nome do original, como o CONVENTIONS pede (decisão do dono no fechamento, 2026-12-20); e a biblioteca `yyjson` no `Engine/Core`, atrás do leitor neutro, com o motivo de não ser uma das duas da spec de referência (a linha nova em "Ajustes feitos na adoção").
- **ADR 0051 (novo): as três regras de escolha das chaves no `Engine/Animation`** (P-0039, opção A): o atraso de uma chave, a amostra depois de um salto e o período N − 1 com a trava são o modelo de pose do Classic, como a IV.10 da spec de referência pede; o Enhanced pede uma escolha nova.
- **Biblioteca nova:** `yyjson` 0.13.0, MIT (decisão 1 da spec).
- **Formatos da engine e contrato de rede:** nenhuma mudança. O `characters.json` é um formato do módulo MU (abaixo).

### O leitor de JSON

- **A conferência antes da biblioteca** (P-0046): o texto tem no máximo 1 MiB e é UTF-8 válido, sem o byte 0. O que passa vai para o `yyjson` no modo estrito: sem comentários, sem vírgula sobrando e sem `NaN` nem infinito. O erro da biblioteca vira o motivo do Nexum, com a linha e a coluna contadas no texto.
- **O que o leitor oferece:** um documento lido, que é dono da memória, e uma vista de cada valor: o tipo, o membro de um objeto pelo nome, os itens de uma lista em ordem, o número como `double` finito, o inteiro quando o número é inteiro, o texto como `string_view` e o verdadeiro ou falso. Nenhuma função lança exceção (INV-14). Um membro repetido num objeto é recusado na leitura.
- **O `yyjson` fica só em `Engine/Core/Private/`;** o cabeçalho público não o mostra (INV-10).

### O arquivo de dados

O `Games/MuOnline/Data/characters.json` tem a estrutura abaixo (um trecho; os nomes dos campos são próprios, menos os do formato do jogo, como diz a linha do ADR 0050 acima). As ações são pelo número, e os textos de `source` citam a spec da central e a seção, como o ADR 0037 pede.

```json
{
  "format": 1,
  "player": { "model": "player/player", "textures": "player" },
  "playerActions": [
    { "action": 2, "speed": 0.28, "end": "repeat", "bonus": "none", "source": "animações 3" },
    { "action": 38, "speed": 0.60, "end": "repeat", "bonus": "attack", "source": "animações 3 e 3.1" },
    { "action": 231, "speed": 0.45, "end": "stop", "bonus": "none", "source": "animações 3" }
  ],
  "classes": [
    {
      "id": "fairy-elf",
      "states": { "idle": 2, "walk": 16, "run": 25, "punch": 38, "shock": 230, "death": 231 },
      "walkSpeed": 0.33, "runSpeed": 0.34,
      "hairPulse": false,
      "forms": [
        { "name": "Fairy Elf", "parts": { "head": "player/helmclass03", "armor": "player/armorclass03",
          "pants": "player/pantclass03", "gloves": "player/gloveclass03", "boots": "player/bootclass03" } }
      ],
      "source": "animações 3.2, 3.3 e 9"
    }
  ],
  "monsterModels": [
    {
      "id": "spider", "model": "monster/monster10", "textures": "monster",
      "actions": [ { "speed": 0.25, "end": "repeat" }, { "speed": 0.2, "end": "repeat" },
                   { "speed": 1.2, "end": "repeat" }, { "speed": 0.33, "end": "repeat" },
                   { "speed": 0.33, "end": "repeat" }, { "speed": 0.5, "end": "repeat" },
                   { "speed": 0.55, "end": "stop" } ],
      "source": "animações 8.2 e 8.3"
    }
  ],
  "monsters": [
    { "number": 28, "name": "Beetle Monster", "model": "beetle-monster", "glowMesh": 1, "glowStrength": 1,
      "lookLevel": 0, "source": "animações 8.2 e 8.4; luz e materiais 3 e 6.1" },
    { "number": 14, "name": "Skeleton", "lookLevel": 0,
      "body": { "class": "dark-wizard", "parts": ["skill/skeleton01"], "textures": "skill",
                "states": { "idle": 4, "safeIdle": 1, "walk": 17, "run": 26, "attack1": 39, "attack2": 40,
                            "shock": 230, "appear": 229 } },
      "source": "animações 8.2 e 8.5" }
  ]
}
```

- **As recusas do leitor do MU,** cada uma com o caminho do campo (por exemplo, `monsters[3].glowMesh`) e o motivo: um campo que falta ou de outro tipo; um campo que o formato não conhece; o `format` diferente de 1; uma velocidade que não é finita ou fica fora de 0 a 10; um modo de fim ou um bônus que não existem; uma ação repetida em `playerActions`; um estado com uma ação que não está em `playerActions`; uma classe sem forma ou com mais de 3; uma forma sem uma das 5 peças; um nome de modelo ou de pasta que não forma um caminho do cache (as funções de `CacheNames.hpp`); um modelo de monstro sem exatamente 7 ações; um número de monstro repetido; um monstro com um modelo que não está em `monsterModels`, ou sem modelo e sem corpo, ou com os dois; um nível visual sem luz conhecida (hoje, só 0, 1 e 3); uma malha de brilho igual à escondida; e uma fonte vazia. Os estados do corpo e das classes também são conferidos: o `idle`, o `walk`, o `run` e os outros, todos presentes.
- **A carga:** o visualizador lê o arquivo uma vez, ao abrir, antes do primeiro quadro, pelo VFS, onde a pasta `data` ao lado do programa fica montada junto com o cache. Nenhum quadro espera o disco (INV-06). Um arquivo que falta ou é recusado deixa os painéis Personagens e Monstros com o motivo, e os modelos soltos continuam abrindo.
- **As pastas das texturas** de cada figura vêm do arquivo: `player` nos corpos, `monster` nos monstros e `skill` no corpo do Skeleton (TD-0046). Para esses modelos, é a mesma pasta do modelo, como a central mediu.
- **O mapa e o nível de cada monstro** (decisão do dono de 2026-12-18, na T11; entram na T23): cada monstro ganha o `map`, o nome do mapa (por exemplo, "Lorencia"), e o `level`, com a fonte (animações 8.1 e 8.2, valores do servidor OpenMU). O leitor os recusa como os outros campos, com o caminho e o motivo, e o THIRD_PARTY ganha a linha desses valores, com a licença MIT (ADR 0037).

### As regras dos personagens e dos monstros

- **Os estados:** um personagem tem parado, andar, correr, soco, dano e morte; um monstro tem as ações 0 a 6 do ciclo (parado, parado 2, andar, ataque 1, ataque 2, dano e morte); o Skeleton tem os estados do corpo dele. Os nomes dos estados, em português, aparecem no painel Animações, com o número da ação.
- **A velocidade de um estado:** a da ação em `playerActions` ou no modelo do monstro; o andar e o correr de um personagem usam o `walkSpeed` e o `runSpeed` da classe (seção 3.2 da central), e os do Skeleton, os da classe do corpo dele. O bônus não entra (simplificação).
- **O modo de fim:** o da ação. A trava da raiz continua vindo do modelo.

### A peça sobre o esqueleto

- **A função neutra do `Engine/Animation`:** para uma peça e um esqueleto, cada osso que um vértice ou uma normal da peça usa existe no esqueleto, com o mesmo nome, e a cadeia de pais dele tem os mesmos nomes até a raiz. A recusa diz a peça, o osso e o motivo. Não há número do MU: a regra dos "ossos 0 a 50" da central fica no teste do cache real.
- **O desenho:** a pose é calculada uma vez por quadro com o esqueleto e a ação do `player/player`, e vira a paleta da cena; cada malha de cada peça é desenhada com o `firstBone` dessa paleta, como a `SceneList` já permite. As ações, as chaves e os ossos das peças não são usados.

### O desenho com os dados

- **O estado de cada malha** ganha, além das marcas do material, a malha escondida e a malha de brilho dos dados, na ordem da central (seção 5 da spec de luz e materiais): primeiro fora do desenho, depois o brilho.
- **A luz do corpo:** o monstro soma à luz de chão do visualizador, 0,5, a luz do nível visual (0: 0,2; 1: −0,4; 3: 1,5, nas três cores); o personagem usa (1; 1; 1). A força do brilho dos monstros é a dos dados.
- **O pulso do cabelo:** numa classe com `hairPulse`, a força do brilho é 0,7 + 0,1·sen(0,001·t), com t = ticks × 40 ms mais a fração α do quadro, então o desenho continua só lendo (INV-04) e a mesma cena dá a mesma imagem.

### A abertura de figuras (P-0048)

- **Uma classe nova em `Mu/Viewer`** guarda o que está aberto (um modelo solto, um personagem ou um monstro), a fila de cargas e os modelos carregados, e os devolve ao carregador ao trocar. O carregador continua abrindo um modelo por vez: um personagem é o `player/player` e as 5 peças, em fila. Uma carga que falha devolve o que já foi carregado e deixa a figura sem abrir, com o motivo (CA-08).
- **O `ModelViewer`** fica com os comandos, a câmera, os ticks e o desenho, e pede à classe nova a figura pronta.

### As contagens do quadro (P-0047)

- **O `FrameStats`** passa a ter a parte da cena e a da lista 2D. O log do primeiro quadro e a captura leem só a da cena, e o `WithoutTools` do visualizador sai.

### As checagens da `docs`

- **P-0042:** no `docs/TECH_DEBT.md`, um destino "fatia N" (com N em algarismos) cuja spec tem `status: concluida`, e o destino "M0", são recusados, com o item. Os destinos das propostas ficam de fora (decisão 7 da spec).
- **P-0046:** nos planos das fatias com a spec `concluida`, cada nome da coluna "Alvo de fuzzing" da tabela "Dados de fora (INV-12)" precisa aparecer num `nexum_add_fuzz_target(` de algum `CMakeLists.txt`. As fatias de 0 a 5 não têm a tabela e não mudam.

## Fontes da central usadas

A base do cliente é o MuMain `c405ae907`, e a do servidor, o OpenMU `b53c704c6`, as mesmas das specs. As specs foram lidas em 2026-12-17, depois das respostas às três perguntas desta fatia; a seção 9.1 da spec das animações foi lida de novo em 2026-12-19, depois da correção da lista do osso 49 (T28).

| Comportamento | Fonte na central | Base |
|---|---|---|
| A velocidade, o modo de fim e o tipo de bônus das 16 ações do jogador usadas | spec das animações (`docs/specs/render/animacoes.md`), seções 2, 3 e 3.1; achado `knowledge/render/2026-12-01-playspeed-e-loop-das-animacoes.md` (`consolidado`) | `c405ae907` |
| As velocidades de andar e correr de cada classe | spec das animações, seção 3.2 | `c405ae907` |
| A ação de cada classe em cada estado | spec das animações, seção 3.3; achado `knowledge/render/2026-12-16-acoes-do-jogador-por-classe.md` (`consolidado`) | `c405ae907`; o laboratório de 2026-12-16 |
| O corpo de cada forma: as 5 peças, a pose pelo índice do osso, a pele, o cabelo e o pulso | spec das animações, seções 9 e 9.1; spec de luz e materiais (`docs/specs/render/luz-e-materiais-dos-modelos.md`), seção 8.5; achado `knowledge/render/2026-12-16-corpo-do-jogador-sem-equipamento.md` (`consolidado`) | `c405ae907` |
| As peças que usam o osso 49 (o teste do cache real, CA-14): as 8 calças 01, 03, 201, 202, 203, 206, 303 e 306, e nenhuma outra peça acima do 48 | spec das animações, seção 9.1, corrigida em 2026-12-19 (commits `6837988` e `39c1b9f` da central), depois que a T28 achou o osso 49 na calça do Blade Knight; achado `knowledge/render/2026-12-19-osso-49-na-calca-do-blade-knight.md` (`consolidado`): o mesmo arquivo na base e na instalação do dono | `c405ae907` |
| Os 20 monstros: a escolha, o mapa e o nível no servidor (seções 8.1 e 8.2, valores do OpenMU), os modelos, as pastas, as malhas, as velocidades, os modos de fim e as exceções | spec das animações, seções 8, 8.1 a 8.5; achado `knowledge/render/2026-12-05-animacoes-dos-20-monstros-do-m1.md` (`consolidado`, atualizado em 2026-12-16); spec dos JSONs (`docs/specs/formatos/modelos-glb-e-json.md`), "Monstros e NPCs" | `c405ae907`; servidor `b53c704c6` |
| A força do brilho dos 3 monstros com brilho | spec de luz e materiais, seções 6 e 6.1; achado `knowledge/render/2026-12-16-respostas-da-fatia-6-laboratorio-e-original.md` (`consolidado`) | `c405ae907`; o laboratório de 2026-12-16 |
| A luz do corpo, a do nível visual e a do próprio jogador | spec de luz e materiais, seção 3 | `c405ae907` |
| O estado de cada malha com a malha escondida e a de brilho | spec de luz e materiais, seções 5 e 6; spec dos JSONs, campos `hiddenMesh` e `glowMesh` | `c405ae907` |
| As pastas das texturas dos corpos, dos monstros e do Skeleton | spec das texturas (`docs/specs/formatos/texturas-ozj-ozt.md`), "Pastas por família de modelo" (atualizada em 2026-12-17); achado `knowledge/formatos/2026-12-01-pastas-das-texturas-por-familia.md` (`valido`) | `c405ae907`; o laboratório de 2026-12-17 |
| O avanço, a pose mostrada e as três regras da P-0039 (já implementados) | as fontes do [plano da fatia 4](../0004-visualizador/plan.md#fontes-da-central-usadas) | `c405ae907` |

Nenhum achado usado está com o status `revisar` ou `obsoleto`. Nenhum documento do OpenMU é copiado: os números do servidor (os níveis e os mapas dos 20) ficam no `characters.json`, com a fonte, e aparecem no painel Monstros; o THIRD_PARTY registra a origem deles, com a licença MIT (decisão do dono de 2026-12-18, na T11).

## Suficiência das descrições

Cada comportamento abaixo foi conferido na checklist. Os exemplos viram testes no `/implementar`.

### Comportamento: a velocidade e o modo de fim de cada ação usada

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | a ação (número), o N e a trava do modelo; sai a velocidade em chaves por tick e o modo de fim | animações 2, 3 e 8.3 |
| Ordem dos passos | o padrão do modelo, depois a troca do JSON do original, depois o modo de fim; no jogador, a carga e depois as trocas de andar e correr (3.2) | animações 3, 3.2 e 8.3 |
| Tempos | por tick de 40 ms, fator 1; a soma em `float` de 32 bits | animações 2 e 8.3 |
| Limites e casos de erro | uma velocidade 0 não anda; N ≤ 1 não anda; o fim para em N − 0,01; a ação inexistente não faz nada | animações 2 e 8.3 |
| Números | as tabelas das seções 3, 3.2 e 8.3, com N e os ticks | animações 3, 3.2 e 8.3 |
| Camada (INV-03) | os números ficam no `characters.json`; a escolha de qual velocidade vale para um estado, no `Mu/Characters`; o avanço continua neutro no `Engine/Animation`, que só recebe a velocidade e o modo | — |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| Bull Fighter, ação 3 (N = 9, 0,33, repete) | volta ao começo no 28º tick | animações 8.3 |
| Spider, ação 2 (N = 5, trava, 1,2) | 4 ticks por passada | animações 8.3 |
| Hound, ação 1 (N = 15, 0,2, repete), soma em `float` | 76 ticks, e não 75 | animações 8.3 |
| Assassin, ação 1 (N = 10, 0,35, para no fim) | no 29º tick, o quadro vira 9,99 e fica | animações 8.5 |
| Ice Queen, ação 6 (N = 31, 0,55, para no fim) | 57 ticks | animações 8.3 |

### Comportamento: a ação de cada classe em cada estado

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | a classe base e o estado; sai o número da ação | animações 3.3 |
| Ordem dos passos | a classe base decide; a evolução não muda nada | animações 3.3 |
| Tempos | não se aplica: a escolha é na troca de estado | — |
| Limites e casos de erro | o Chaos Castle e os mapas de água mudam a escolha, fora do visualizador (simplificação do M4) | animações 3.3 |
| Números | parado 1, 2, 3 ou 283; andar 15 ou 16; correr 25; soco 38; dano 230; morte 231; o N e a trava de cada uma | animações 3.3 |
| Camada (INV-03) | a tabela no `characters.json`; a leitura dela no `Mu/Characters` | — |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| Elf parada (2: N = 6, trava, 0,28) | uma volta a cada 18 ticks | animações 3.3 |
| Summoner: parado e andar | 3 e 16 | animações 3.3 |
| Rage Fighter andando (15: N = 7, trava, 0,32) | 19 ticks por passada | animações 3.3 |
| Elf morre (231: N = 30, 0,45, para no fim) | no 67º tick da ação, o quadro fica em 29,99 | animações 3.3 |

### Comportamento: o corpo de cada forma e a pose pelo índice do osso

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | a forma (classe e evolução); saem as 5 peças, e cada vértice com a matriz do osso de mesmo índice da pose do `player/player` | animações 9 |
| Ordem dos passos | a pose uma vez, com o `player/player`, sem translação na raiz; a paleta; as peças desenhadas com ela; a ordem botas, luvas, calça, armadura e cabeça | animações 9 |
| Tempos | a pose por tick, com a interpolação do quadro | animações 9; IV.10 da referência |
| Limites e casos de erro | um osso além dos do esqueleto lê a identidade no original; o Nexum recusa a peça; as ações das peças são ignoradas | animações 9 |
| Números | 60 ossos no `player/player`; 56 ou 51 nas peças; o maior osso usado, 49; os vértices e triângulos de cada peça (9.1) | animações 9 e 9.1 |
| Camada (INV-03) | a conferência e a paleta compartilhada são neutras (engine); as formas e as peças, no `characters.json`; a montagem, no `Mu/Viewer` | — |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| Dark Knight nas três formas | as peças `...class02`, `...class202` e `...class302` | animações 9 |
| Corpo nu do Dark Lord (forma `05`) | 913 triângulos nas 5 peças | animações 9.1 |
| Vértice de uma peça no osso 20 | segue a matriz 20 da pose do `player/player` | animações 9 |

### Comportamento: o desenho dos 20 monstros

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | o número do monstro; saem o modelo, a pasta, a malha escondida, a de brilho com a força e o nível visual | animações 8.2 e 8.4; luz e materiais 3, 5, 6 e 6.1 |
| Ordem dos passos | o estado da malha: fora do desenho, depois brilho, depois recorte ou opaco | luz e materiais 5 |
| Tempos | a luz do nível é regravada a cada atualização no original; no visualizador, fixa | luz e materiais 3 |
| Limites e casos de erro | sem `glowLight`, a força é 1; o fade-in a leva a 0,05 (fora do visualizador) | luz e materiais 6.1 |
| Números | as malhas escondidas (0 no Bull Fighter e no Hound), as de brilho (1, 0 e 2), os níveis (Elite 1, Ice Queen 3) e as luzes de cada nível | animações 8.2 e 8.4; luz e materiais 3 e 6.1 |
| Camada (INV-03) | os números no `characters.json`; a luz de cada nível e o estado da malha no `Mu/Assets`; a engine só recebe o material e a cor | — |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| Bull Fighter e Elite Bull Fighter | 654 e 680 triângulos desenhados | animações 8.2 |
| Ice Queen | a malha 2 somada (264 dos 730 triângulos), com a luz do corpo 0,5 + 1,5 = 2,0, cortada em 1 | animações 8.2; luz e materiais 3 e 6 |
| Elite Goblin (nível 1) | luz do corpo 0,5 − 0,4 = 0,1 | luz e materiais 3 |

### Comportamento: a luz do personagem e o pulso do cabelo

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | a classe e o tempo; saem a luz do corpo e a força do brilho do cabelo | luz e materiais 3 e 8.5; animações 9 |
| Ordem dos passos | a força do personagem multiplica a luz na malha de brilho (`hair_R`, a letra R) | luz e materiais 6 e 8.5 |
| Tempos | t em milissegundos, período de 6,3 s | animações 9 |
| Limites e casos de erro | só o Dark Lord e o Lord Emperor têm a malha de cabelo | animações 9 |
| Números | a luz (1; 1; 1) do próprio jogador; 0,7 + 0,1·sen(0,001·t) | luz e materiais 3 e 8.5 |
| Camada (INV-03) | a classe com o pulso no `characters.json`; a conta no `Mu/Assets` | — |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| t = 0 ms | força 0,7 | animações 9 |
| t = 1.571 ms | força 0,8 | animações 9 |
| t = 4.712 ms | força 0,6 | animações 9 |

Perguntas abertas para a central: nenhuma

## Riscos

- **A biblioteca nos três compiladores.** O `yyjson` é C e entra pelo vcpkg; os avisos do Nexum valem só para o nosso código. Se um compilador reclamar do cabeçalho dele dentro do `Private/`, a inclusão fica como a das outras bibliotecas, sem desligar aviso do nosso código.
- **Um número digitado errado no arquivo de dados.** O teste das voltas (CA-05) recalcula, com as velocidades do arquivo, os ticks que a central contou, então uma velocidade errada aparece. Os nomes das peças e dos modelos são conferidos no cache real (CA-14), e a revisão compara o arquivo com as tabelas da central, entrada por entrada (ADR 0037).
- **A soma em `float`.** As voltas com 1 tick a mais dependem de o avanço somar em `float` de 32 bits, como o original. O avanço do Nexum já soma assim; se uma célula não bater, a causa é investigada antes de seguir.
- **A carga em fila.** Um personagem pede 6 cargas, uma depois da outra. Se a abertura demorar a ponto de incomodar, o log mostra o tempo de cada uma, e a melhora (carregar vários modelos por vez) vai para o TD-0049, do M3.
- **A imagem aprovada da casca muda.** Os dois painéis novos mudam a cena da fatia 5; você aprova a nova. A cena das peças compara com a da fatia 4; se uma placa por software desenhar diferente, eu trago o caso, como sempre.
- **A interrupção.** Nenhuma operação grava arquivos. Duas leem:
  - **o `characters.json`:** lido inteiro de uma vez. Um arquivo cortado, vazio ou estragado é recusado pelo leitor, com o motivo, e os painéis mostram o motivo; nada fica pela metade (CA-04, com um arquivo cortado de propósito);
  - **os modelos de uma figura:** se uma carga falhar no meio da fila, o que já foi carregado volta ao carregador, e a figura não abre (CA-08, com uma peça que falta no cache de teste).

## Dados de fora (INV-12)

| Dado | Conferência do Nexum | Alvo de fuzzing |
|---|---|---|
| O texto do `characters.json` (pasta `data` do programa) | o tamanho e o UTF-8, antes do `yyjson` (`Engine/Core`) | `nexum_core_json` |
| Os campos do `characters.json` | cada campo, faixa, repetição e referência, com o caminho e o motivo (`Mu/Characters`) | `muonline_characters_data` |
| Os modelos do cache (o `player/player`, as peças e os monstros) | a leitura do formato, como desde a fatia 3, e a peça sobre o esqueleto (`Engine/Animation`) | `nexum_assets_model` |
| As texturas e o índice do cache | como desde a fatia 4 | `nexum_assets_texture`, `nexum_assets_cache_index` |

## Testes

| Critério | Como é provado | Onde o efeito é observado |
|---|---|---|
| CA-01, CA-02 | `scripts/checks/tests/test_docs_check.py`, com a sabotagem | a saída da checagem `docs` |
| CA-03 | `nexum_core_tests` (as leituras, as recusas com o motivo e a posição) e as sementes do `nexum_core_json`; `scripts/checks/tests/test_architecture_check.py`, com a sabotagem | o valor lido e o motivo devolvido; a saída da `architecture` |
| CA-04 | `muonline_tests` (o arquivo do repositório lido inteiro, e cada recusa do plano com o caminho e o motivo) e as sementes do `muonline_characters_data` | o resultado do leitor do MU |
| CA-05, CA-06 | `muonline_tests`, com o arquivo do repositório e o avanço do `Engine/Animation`, tick a tick | o quadro de cada tick, contado até a volta |
| CA-07 | `nexum_animation_tests` (a conferência e as recusas, com a sabotagem) e `visual_proof_0006_puppet_parts` contra a `0004-model-viewer.png` | o motivo da recusa; os pixels da captura |
| CA-08, CA-09 | `muonline_tests`, com o cache de teste do visualizador, que ganha um esqueleto sem malhas, peças próprias e um monstro próprio, e cliques de mentira nos painéis | a figura aberta, o estado tocando e o texto dos painéis |
| CA-10 | `muonline_tests`: a lista da cena de um quadro, com as malhas e a luz de cada uma | a `SceneList` do quadro |
| CA-11 | `nexum_render_tests` (as duas partes do `FrameStats`) e `muonline_tests` (a linha do log do primeiro quadro) | as contagens e o log |
| CA-12 | `muonline_frame_allocation_tests` (`ViewerFrameAllocationTest.cpp`), com um personagem e um monstro | o contador de memória |
| CA-13 | `visual_proof_0006_authoring_shell`, e o `visual_proof_0004_model_viewer` continua passando | os pixels da captura |
| CA-14 | `muonline_real_cache_tests`, com `NEXUM_REAL_CACHE`, no seu computador; na CI, pulado | os modelos do cache real, lidos pelo VFS |
| CA-15 | verificação manual no seu computador, com os números copiados da saída do programa para o report | a janela e o log |

## Diagramas

Um personagem: um esqueleto sem malhas dá a pose, e as 5 peças são desenhadas com ela.

```mermaid
flowchart LR
    D["characters.json<br/>classe · forma · estado"] --> F["Mu/Viewer<br/>abertura da figura<br/>(fila de cargas)"]
    F --> P["player/player<br/>60 ossos · 284 ações · 0 malhas"]
    F --> PE["5 peças<br/>cabeça · armadura · calça · luvas · botas"]
    P --> POSE["Engine/Animation<br/>a pose da ação, por tick"]
    POSE --> PAL["paleta da cena"]
    PE --> CK["Engine/Animation<br/>a peça cabe no esqueleto?"]
    CK --> DRAW["SceneList<br/>cada malha com o firstBone da paleta"]
    PAL --> DRAW
```

As dependências novas. As setas apontam para quem é usado; o tracejado só existe no build de desenvolvimento.

```mermaid
flowchart TB
    V["MuOnline: Mu/Viewer<br/>figuras · painéis"] -.-> C["MuOnline: Mu/Characters<br/>characters.json · estados · regras"]
    V -.-> A["MuOnline: Mu/Assets<br/>malhas · luz · pulso"]
    C --> J["Engine/Core<br/>leitor de JSON (yyjson em Private)"]
    V -.-> AN["Engine/Animation<br/>pose · peça sobre o esqueleto"]
    A --> R["Engine/Render<br/>cena · contagens separadas"]
```
