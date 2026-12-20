---
id: 0006
titulo: As classes e os 20 monstros
status: concluida
aprovada-em: 2026-12-17
marco: M1
---

# Fatia 6: As classes e os 20 monstros

## Resumo para o dono

No fim desta fatia, o visualizador do `MuClient --authoring` abre um personagem de cada uma das 7 classes, em cada evolução (18 formas), e os 20 monstros do M1, escolhidos em dois painéis novos, **Personagens** e **Monstros**. Cada um anima no ritmo do jogo: parado, andando, correndo, atacando, levando dano e morrendo, com a velocidade e o modo de fim de cada ação vindos de um arquivo de dados próprio, com a fonte de cada número. O personagem é montado como no original, com as 5 peças do corpo (cabeça, armadura, calça, luvas e botas) sobre o esqueleto do jogador. Os monstros aparecem com os detalhes de desenho deles: a malha escondida do Bull Fighter, o brilho do Beetle Monster, do Ice Monster e da Ice Queen, e os Elite mais escuros.

Por baixo, entram o primeiro arquivo de dados do jogo e a biblioteca que lê JSON, e as pendências desta fatia: a velocidade do jogo no painel Controles ([TD-0055](../../docs/TECH_DEBT.md)), as pastas das texturas dos corpos e dos monstros ([TD-0046](../../docs/TECH_DEBT.md)), o brilho dos monstros ([TD-0051](../../docs/TECH_DEBT.md)), as propostas [P-0039](../../docs/PROPOSALS.md), [P-0042](../../docs/PROPOSALS.md), [P-0046](../../docs/PROPOSALS.md), [P-0047](../../docs/PROPOSALS.md) e [P-0048](../../docs/PROPOSALS.md).

## Decisões desta fatia

Estes pontos pedem o seu "sim" junto com a spec. Cada um traz a opção recomendada.

1. **A biblioteca nova que lê JSON.** O arquivo de dados é em JSON ([ADR 0037](../../docs/adr/0037-dados-do-jogo-e-animacoes.md)), e o Nexum ainda não tem quem o leia. O [ADR 0033](../../docs/adr/0033-dono-de-cada-biblioteca-externa.md) já reservou o lugar: o `Engine/Core`, por trás de um leitor nosso, neutro, que a configuração (M7) e o socket de automação também vão usar. As três candidatas estão na linha de base do vcpkg do projeto:
   - **A (recomendada): yyjson 0.13.0, licença MIT.** Pequena (escrita em C), devolve os erros por valor, sem exceções (o INV-14 proíbe exceções no jogo), diz a posição do erro (o que ajuda quem edita o arquivo à mão) e também grava JSON, o que a configuração do M7 vai precisar. Não está entre as duas que a spec de referência cita, então entra uma linha em "Ajustes feitos na adoção" da cópia da spec (uma trava).
   - **B: simdjson 5.1.1,** citada pela spec de referência. Também devolve os erros por valor, mas é bem maior, só lê (a gravação da configuração precisaria de outro código), não diz a posição do erro e traz partes com outras licenças (BSL-1.0 e BSD-3-Clause, além da Apache-2.0 ou MIT).
   - **C: nlohmann/json 3.12.0,** também citada. É a mais conhecida, mas avisa os erros por exceções, e o jogo teria de cercá-las em cada leitura. Não recomendo.

   Em qualquer opção, o texto do arquivo é conferido pelo Nexum antes de ir para a biblioteca (o tamanho e o UTF-8, [P-0046](../../docs/PROPOSALS.md)), e o leitor ganha um alvo de fuzzing.
2. **O arquivo de dados próprio: `Games/MuOnline/Data/characters.json`**, na pasta que o [ADR 0040](../../docs/adr/0040-pasta-de-dados-do-modulo-mu.md) criou para isso, com estrutura e nomes próprios e a fonte de cada número (a spec da central e a seção). A exceção são três campos do formato do jogo que a central descreve, `hiddenMesh`, `glowMesh` e `lookLevel`, que ficam com o nome do original, como o dono decidiu no fechamento, em 2026-12-20 ([ADR 0050](../../docs/adr/0050-dados-dos-personagens-e-dos-monstros.md), item 6). Ele guarda só o que esta fatia usa:
   - **as 16 ações do jogador usadas** pelas classes e pelo Skeleton (1, 2, 3, 4, 15, 16, 17, 25, 26, 38, 39, 40, 229, 230, 231 e 283), cada uma com a velocidade base, o modo de fim e o tipo de bônus;
   - **as 7 classes:** a ação de cada estado (parado, andar, correr, soco, dano e morte), as velocidades de andar e correr de cada uma e as 5 peças do corpo de cada forma;
   - **os 17 modelos de monstro** com as 7 ações de cada um, e **os 20 monstros**, pelo número do servidor: o modelo, a pasta das texturas, a malha escondida, a malha de brilho e a força dela, e o nível visual. O Skeleton usa o corpo do jogador, com o esqueleto dele por cima e as ações do jogador.

   O programa acha o arquivo numa pasta `data` ao lado dele, que o build copia, e o lê pelo VFS, como o ADR 0040 pede. Um ADR novo, o 0050, registra o arquivo, a pasta, os dados de desenho dos monstros e as peças de cada forma (o ADR 0037 só falava dos dados de animação) e a biblioteca escolhida.
3. **As 18 formas, e não só as 7 primeiras (recomendado).** O "pronto" do M1 pede um personagem de cada classe. As evoluções (Soul Master, Blade Knight e as outras) usam a mesma regra, e a central mediu as 90 peças. Custa só as linhas do arquivo de dados. A outra opção é ficar com as 7 primeiras formas e deixar as evoluções para o M4.
4. **As três regras do original no `Engine/Animation` ([P-0039](../../docs/PROPOSALS.md)).** É a hora de decidir, porque esta fatia põe os personagens e os monstros para usar a pose mostrada. As três são o jeito de o original escolher as chaves: o atraso de uma chave, a amostra depois de um salto e o período mais curto com a trava. As opções:
   - **A (recomendada): um ADR (o 0051) que as registra como regras da engine.** A seção IV.10 da spec de referência as põe no `Engine/Animation`, e elas não são números do MU, e sim o modelo de pose do Classic. Quando o modo Enhanced (M14) quiser outra pose, ele pede uma escolha nova. Nenhum código muda agora.
   - **B: escolhas no `ClipRules`,** com um modo neutro na engine e o MU ligando as três regras, como foi feito com os quatro números no achado I-1 da fatia 4. É a separação mais limpa, mas mexe no cursor, na pose mostrada e nos testes delas, numa fatia que já é grande: umas duas tarefas a mais.
   - **C: esperar o Enhanced pedir,** sem registrar nada além da proposta.
5. **A troca de modelos do visualizador numa classe própria ([P-0048](../../docs/PROPOSALS.md)) (recomendado).** Um personagem é um esqueleto e 5 peças, e o carregador abre um modelo por vez, então a abertura de uma figura passa a ser uma fila de cargas. Essa fila sai do `ModelViewer` para uma classe própria, como o revisor da fatia 5 sugeriu, antes de a classe crescer mais.
6. **As contagens do quadro com a cena separada da lista 2D ([P-0047](../../docs/PROPOSALS.md)) (recomendado).** O `Engine/Render` passa a contar à parte a cena e a lista 2D. Assim o log do primeiro quadro de uma figura diz os triângulos só dela, que esta fatia confere contra os números da central (por exemplo, 654 no Bull Fighter, que esconde o capacete, e 680 no Elite), sem o visualizador refazer a conta do Render.
7. **As duas checagens pequenas da `docs` (trava `scripts/checks/`):**
   - **a [P-0042](../../docs/PROPOSALS.md):** a checagem recusa, no `docs/TECH_DEBT.md`, um destino "fatia N" cuja spec já está concluída, e o destino "M0". A recomendação é olhar só o TECH_DEBT: os destinos das propostas são texto livre, muitas vezes de algo já feito;
   - **a [P-0046](../../docs/PROPOSALS.md):** a checagem confere, no plano de cada fatia com a spec concluída, que cada alvo de fuzzing citado na tabela "Dados de fora (INV-12)" existe no build. Ela olha só as fatias concluídas porque, antes do código, os alvos ainda não existem. O `/fechar` marca a spec como concluída, então a conferência acontece no PR, antes do merge.
8. **As travas.** A fatia muda estas, cada uma explicada na tarefa, antes da edição:
   - **`vcpkg.json`:** a biblioteca JSON (decisão 1);
   - **`scripts/checks/`:** a P-0042 e a P-0046 (decisão 7), e a `architecture`, com o dono da biblioteca JSON no `Engine/Core`;
   - **`docs/referencia/README.md`:** a linha da biblioteca em "Ajustes feitos na adoção", só com a opção A da decisão 1. A cópia da spec em si não muda;
   - **`tests/visual/approved/`:** a imagem nova da cena de prova da casca, que muda com os dois painéis novos (veja "Prova visual"). Só você a copia para lá.
9. **Nenhuma mudança nos formatos da engine nem no contrato de rede.** O cache continua como está. O arquivo de dados é um formato do módulo MU, novo, que você aprova junto com esta spec (o plano mostra a estrutura).
10. **As pendências com destino nesta fatia ou perto dela:**
    - **entram:** o [TD-0055](../../docs/TECH_DEBT.md), que sai (a velocidade do jogo no painel Controles); a parte do [TD-0046](../../docs/TECH_DEBT.md) dos corpos e dos monstros (as pastas `Player`, `Monster` e `Skill` vêm dos dados); a parte do [TD-0051](../../docs/TECH_DEBT.md) dos monstros (a malha de brilho e a força pelos dados); a P-0039 (decisão 4), a P-0042 e a P-0046 (decisão 7), a P-0047 (decisão 6) e a P-0048 (decisão 5);
    - **não são acionadas:** a [P-0037](../../docs/PROPOSALS.md) (os dados e as regras dos personagens ficam na área `Mu/Characters`, que já existe, e nenhuma área nova nasce no módulo MU) e o [TD-0021](../../docs/TECH_DEBT.md) (continua havendo um depósito de texturas só);
    - **continuam no M1, para a fatia seguinte:** o [TD-0044](../../docs/TECH_DEBT.md) (a rodada de 1 hora de fuzzing, que passa a incluir os dois alvos novos desta fatia), as alturas e o relatório das tabelas e dos áudios do importador, e o [TD-0009](../../docs/TECH_DEBT.md) (a conta de máquina);
    - **mudam de texto ou de destino:** o resto do TD-0046 (as pastas dos itens, dos objetos dos mapas e das skills, e o `export` do `muimport`) vai para o M3, junto com os objetos dos mapas; o [TD-0050](../../docs/TECH_DEBT.md) (a luz do corpo sem mapa) passa a dizer que o personagem usa a luz do próprio jogador e o monstro soma a luz do nível visual;
    - **continuam abertas:** a P-0029, a P-0028 e as outras propostas abertas, cada uma com o seu momento.

## Escopo

- **As duas checagens da `docs`** (P-0042 e P-0046), antes do código novo (decisão 7).
- **A biblioteca JSON e o leitor neutro do `Engine/Core`:** a conferência do texto antes da biblioteca, a leitura dos objetos, das listas, dos números, dos textos e do verdadeiro ou falso, e a recusa com o motivo e a linha e a coluna; o dono na checagem `architecture`; o alvo de fuzzing `nexum_core_json` (decisão 1).
- **O arquivo de dados:** a pasta `Games/MuOnline/Data/` com o `characters.json`, copiada pelo build para a pasta `data` ao lado do `MuClient`; o leitor do MU, que confere cada campo e recusa com o caminho do campo e o motivo; o alvo de fuzzing `muonline_characters_data`; e o ADR 0050 (decisão 2).
- **No `Engine/Animation`:** a conferência de que uma peça cabe num esqueleto (cada osso que os vértices dela usam existe no esqueleto, com o mesmo nome e a mesma cadeia de pais), sem nenhum número do MU; e o ADR 0051 (decisão 4, opção A).
- **No `Engine/Render`:** as contagens do quadro com a cena e a lista 2D separadas (P-0047).
- **No módulo MU (`Mu/Characters` e `Mu/Assets`):** a escolha da ação de cada classe em cada estado, as velocidades de andar e correr, as formas e as peças; os estados dos monstros; a malha escondida e a malha de brilho pelos dados; a luz do nível visual; a luz do próprio jogador nos personagens; e o pulso do cabelo do Dark Lord e do Lord Emperor.
- **No visualizador (`Mu/Viewer`):**
  - a abertura de uma figura (um modelo solto, um personagem ou um monstro) numa classe própria, com a fila de cargas (P-0048);
  - o personagem montado: o esqueleto e as animações do `player/player`, e as malhas das 5 peças desenhadas com a pose dele, pelo índice do osso; o Skeleton, com o esqueleto dele sobre a mesma pose;
  - os painéis **Personagens** (as 7 classes com as formas) e **Monstros** (os 20, com o número, o mapa e o nível); o painel Animações com os estados da figura e o número da ação; o painel Controles com a velocidade e o modo de fim do jogo e a fonte deles, com a troca à mão e a volta à do jogo (TD-0055); e o inspetor da figura (as peças, os dados de cada ação e a fonte);
  - as texturas de cada figura procuradas na pasta que os dados dão (`player`, `monster` ou `skill`).
- **A cena de prova das peças:** o boneco próprio da fatia 4 separado em peças sobre um esqueleto sem malhas, que tem de desenhar os mesmos pixels da cena da fatia 4.
- **A documentação viva:** as páginas dos módulos (Core, Animation, Render, MU e visualizador), o ARCHITECTURE, o VISUAL, o THIRD_PARTY, o TECH_DEBT, o ROADMAP (a fatia em "Concluídas" só no fechamento) e o STATUS.

## Fora do escopo

Cada item entra no TECH_DEBT com o destino, quando ainda não está lá.

- **O ciclo de ações que o servidor comanda:** um monstro que anda, ataca pela regra do contador (3, 4, 4, 3...) e morre 14 ticks depois do pacote, desvanecendo e afundando; os estilos de morte (o Stone Golem e o Skeleton somem com pedras e ossos, o Ice Monster estilhaça); a aparição com fade-in; a primeira volta na ação 1 do jogador que entra na visão; e a regra de correr (botas +5). O visualizador toca um estado por vez, escolhido por você. Destino: M4.
- **A mistura entre duas ações** (a troca): continua como na fatia 4 ([TD-0054](../../docs/TECH_DEBT.md), M4).
- **O bônus de velocidade de ataque e de magia** (as faixas de `AttackSpeed` e `MagicSpeed`) e de quem são os atributos usados nos outros jogadores. O visualizador não tem atributos: o soco e os ataques do Skeleton tocam a velocidade base, e o painel diz que o bônus não entra. Destino: M4.
- **A escala de cada classe e de cada monstro, a altura do Budge Dragon ao andar e o giro da cabeça:** importam com a figura no mundo. O visualizador enquadra cada figura sozinho. Destino: M4.
- **As armas dos monstros, os anexos, as asas, os tecidos** (a capa do Magic Gladiator na 1ª forma e as tiras de cabelo e a saia do Dark Lord) **e a sombra do corpo:** M4, com os personagens no mundo.
- **A rolagem da textura do brilho do Ice Monster:** a engine ainda não desloca a textura de uma malha, e os objetos de Lorencia que rolam a textura chegam no M3 ([TD-0058](../../docs/TECH_DEBT.md)). O brilho dele aparece, parado. Destino: M3.
- **A força do brilho depois do fade-in** (0,05 no Beetle Monster e na Ice Queen): chega com o fade-in, no M4.
- **Os efeitos** (fumaça, fogo, luz nos olhos e flechas dos monstros): M5.
- **Os corpos de `Player/Updated`:** o jogo só os usa com uma opção que vem desligada, e o padrão é o que esta fatia mostra.

## Critérios de aceitação

Cada critério é provado por um teste automático com a etiqueta `[0006-CA-xx]` ou por uma verificação manual descrita no report.

- **CA-01:** a checagem `docs` recusa, no `docs/TECH_DEBT.md`, um item com o destino "fatia N" cuja spec está `concluida`, e um item com o destino "M0", cada um com o motivo e o item. Testes da checagem, com a sabotagem (P-0042).
- **CA-02:** a checagem `docs` recusa, no plano de uma fatia com a spec `concluida`, um alvo citado na tabela "Dados de fora (INV-12)" que não está em nenhum `nexum_add_fuzz_target` do build, com o nome do alvo e o plano. Testes da checagem, com a sabotagem (P-0046).
- **CA-03:** o leitor de JSON do `Engine/Core` lê objetos, listas, números, textos e verdadeiro ou falso. Antes da biblioteca, ele recusa um texto maior que o limite e um que não é UTF-8; depois, recusa um texto que não é JSON, um comentário, uma vírgula sobrando e um número que não cabe num `double` finito, cada um com o motivo e a linha e a coluna. A checagem `architecture` aceita a biblioteca só no `Engine/Core` e a recusa em qualquer outro lugar, com a sabotagem. O alvo `nexum_core_json` roda as sementes como teste em todos os sistemas.
- **CA-04:** o `characters.json` tem as 16 ações do jogador, as 7 classes com as 18 formas e as 5 peças de cada uma, os 17 modelos de monstro com as 7 ações de cada um e os 20 monstros, cada número com a fonte. O leitor do MU recusa, com o caminho do campo e o motivo, cada caso do plano (um campo que falta, um número fora da faixa, uma ação repetida ou que não está na lista, um monstro com um modelo que não existe, uma fonte vazia, entre outros). O alvo `muonline_characters_data` roda as sementes como teste em todos os sistemas.
- **CA-05:** com as velocidades do `characters.json` e o número de chaves de cada ação que a central mediu, a volta de cada uma das 7 ações dos 17 modelos de monstro dura, pelo avanço do Nexum, os ticks da tabela da central (seção 8.3 da spec das animações), inclusive as voltas que levam 1 tick a mais pela soma em `float` (o Hound, na ação 1, leva 76, e não 75). Os exemplos das classes da seção 3.3 também batem: a Elf parada, uma volta a cada 18 ticks; a morte da Elf, o quadro em 29,99 no 67º tick; o Rage Fighter e o Dark Knight andando, 19 ticks por passada.
- **CA-06:** a ação de cada uma das 7 classes em cada estado é a da tabela da central (seção 3.3): parado 1, 2, 3 ou 283; andar 15 ou 16; correr 25; soco 38; dano 230; morte 231. A evolução não muda nenhuma escolha. Os estados do Skeleton são os da seção 8.5 (parado 4 e, na zona segura, 1; andar 17; correr 26; ataques 39 e 40; dano 230; aparecer 229, que para no fim).
- **CA-07:** um personagem é desenhado com o esqueleto e as animações de um modelo e as malhas de outros, cada vértice com a matriz do osso de mesmo índice. Uma peça cujo vértice usa um osso que o esqueleto não tem, ou um osso de outro nome ou de outra cadeia de pais, é recusada com o motivo, e a figura não abre. A prova com conteúdo próprio: o boneco da fatia 4, separado em peças sobre um esqueleto sem malhas, desenha os mesmos pixels da imagem aprovada da fatia 4, com a mesma tolerância, nos 3 sistemas da CI.
- **CA-08:** os painéis Personagens e Monstros listam as 7 classes, com as formas, e os 20 monstros; escolher um abre a figura no lugar da anterior: as 5 peças da forma, o modelo do monstro ou o corpo do Skeleton, com as texturas da pasta que os dados dão. O painel Animações lista os estados da figura, com o número da ação, e escolher um faz a figura tocá-lo com a velocidade e o modo de fim do jogo. Uma peça que falta no cache, uma peça recusada (CA-07) ou um arquivo de dados inválido aparecem no painel e no log com o motivo, sem derrubar o programa, e os modelos soltos continuam abrindo. O teste usa o cache de teste do visualizador, com modelos próprios.
- **CA-09:** com uma figura aberta, o painel Controles mostra a velocidade e o modo de fim do jogo e a fonte deles. Você ainda pode mudar a velocidade e o modo de fim à mão, e "Voltar à do jogo" os restaura. Com um modelo solto, o painel funciona como na fatia 5 (TD-0055 sai).
- **CA-10:** no que o quadro desenha: a malha escondida do Bull Fighter e do Hound (a malha 0) não entra; a malha de brilho dos dados (a 1 do Beetle Monster, a 0 do Ice Monster e a 2 da Ice Queen) é somada, com a força 1; a luz do corpo de um monstro é 0,5 mais a luz do nível visual (nível 0: 0,2; nível 1: −0,4; nível 3: 1,5); a de um personagem é (1; 1; 1), a do próprio jogador; e a força do cabelo do Dark Lord e do Lord Emperor pulsa em 0,7 + 0,1·sen(0,001·t), com t em milissegundos contados pelos ticks.
- **CA-11:** o Render conta à parte a cena e a lista 2D. O log do primeiro quadro de uma figura diz as malhas e os triângulos só da cena, e o visualizador não refaz mais a conta da lista (P-0047).
- **CA-12:** com a casca e os painéis abertos, depois dos quadros de aquecimento, 1.000 quadros com um personagem de 5 peças animando, e 1.000 com um monstro com brilho animando, não pedem memória (INV-13).
- **CA-13:** a cena de prova da casca, com os dois painéis novos, é igual à imagem aprovada por você, com a tolerância escrita na "Prova visual", nos 3 sistemas da CI. A cena de prova da fatia 4 continua igual à aprovada.
- **CA-14 (no seu computador, automático):** com o cache real (a variável `NEXUM_REAL_CACHE`), um teste confere que as 90 peças das 18 formas existem e têm os vértices e os triângulos da tabela da central (seção 9.1), que os ossos que elas usam batem com o `player/player`, e que as ações dos 17 modelos de monstro e do `skill/skeleton01` têm o número de chaves e a trava da central (seções 8.3 e 9). Sem a variável, como na CI, o teste aparece como pulado, e pulado não conta como passado.
- **CA-15 (verificação manual):** no seu computador, com o cache real, você abre cada uma das 7 classes, algumas evoluções e os 20 monstros, e vê cada estado animando, com as texturas certas e no ritmo do jogo. O report traz, copiados da saída do programa, os triângulos do primeiro quadro de alguns deles (por exemplo, o corpo do Dark Lord, o Bull Fighter e o Elite Bull Fighter) e o tempo de quadro com uma figura aberta.

## Paridade

- **P1 (comportamento): o ritmo das animações.** A velocidade e o modo de fim de cada ação usada vêm da central, e a duração de cada volta é medida pelo avanço do Nexum contra as tabelas dela (CA-05), inclusive as voltas que levam 1 tick a mais pela soma em `float`, como no original. A escolha da ação de cada classe (CA-06) também é medida contra a tabela da central.
- **P2 (visual clássico), em parte:** a montagem do corpo (CA-07, CA-14), a malha escondida, a malha de brilho e a luz do nível visual (CA-10) seguem a central e são conferidas pelo que o quadro desenha e pelos números do cache real. Não há comparação com imagens do original nesta fatia: as cenas de paridade chegam no M3, com o mapa.

## Prova visual

- **Cena de prova da casca:** a mesma da fatia 5 (o boneco próprio no tick 10, com α 0,5, e a casca por cima em 1280 × 768; na fatia 5, 1024 × 768), agora com os painéis Personagens e Monstros em abas, junto do Modelos, à esquerda, e as Animações embaixo deles. A captura é a mesma, com `MuClient --authoring --capture ARQUIVO --tools`. Sem cache, os dois painéis mostram que não há cache aberto, e o arquivo de dados que o teste usa é o do repositório.
- **Cena de prova das peças:** o boneco da fatia 4 separado em peças sobre um esqueleto sem malhas, no mesmo tick e no mesmo α. Ela é comparada com a imagem aprovada da fatia 4, `0004-model-viewer.png`, e não pede imagem nova.
- **O que a imagem precisa mostrar:** na cena da casca, o boneco no centro, igual ao da fatia 5; as abas novas com o título legível; e o resto como na fatia 5. Nada preto, vazio ou de uma cor só (o guia visual).
- **Comparação:** a cena da casca com a imagem que você aprovar (`tests/visual/approved/0006-authoring-shell.png`, que toma o lugar da `0005-authoring-shell.png`), e a cena das peças com a `0004-model-viewer.png`, as duas com a tolerância de hoje: 1 nível por canal e até 5 pixels acima dela ([TD-0056](../../docs/TECH_DEBT.md)). Se uma placa por software da CI desenhar mais diferença, eu trago o caso para você decidir, sem mudar a tolerância por conta própria.
- **Fluidez:** as metas valem a partir do M3. O report traz o tempo médio e o do pior 1% dos quadros com um personagem aberto, no seu computador (CA-15).

## Como o dono testa

1. **A prova de que passou:** a CI verde no PR. Se quiser rodar no seu computador:

   ```powershell
   py scripts/dev.py verify
   ```

2. **Compile o build de desenvolvimento,** se ainda não estiver compilado:

   ```powershell
   py scripts/dev.py build
   ```

3. **O cache:** use o `cache\mu` das fatias anteriores. Se ele não existir mais, refaça com o comando da página [MuImport](../../docs/modules/muimport.md#como-usar).
4. **Abra o visualizador:**

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

   - **Personagens:** no painel Personagens, escolha cada classe. O personagem deve aparecer inteiro (cabeça, armadura, calça, luvas e botas), parado. No painel Animações, escolha andar, correr, soco, dano e morte, e veja cada um. A Elf e a Summoner andam como mulher, a Summoner e o Rage Fighter ficam parados de um jeito próprio, e a morte para no último quadro. Escolha também algumas evoluções (por exemplo, Blade Master e Lord Emperor). No Dark Lord, o cabelo pulsa devagar.
   - **Monstros:** no painel Monstros, escolha cada um dos 20 e veja os estados no painel Animações. Confira: o Bull Fighter sem capacete e o Elite Bull Fighter com ele e mais escuro; o Elite Goblin mais escuro; a Ice Queen muito clara, com brilho numa parte; o Beetle Monster com uma parte pequena brilhando; o Ice Monster brilhando inteiro (parado, sem rolar); o Assassin com a ação "parado 2" que para no fim; e o Skeleton com o corpo de ossos, andando como um jogador.
   - **Controles:** com uma figura aberta, o painel mostra a velocidade do jogo e a fonte dela. Mude a velocidade à mão e use "Voltar à do jogo".
   - Escreva o que achar estranho, com o nome da figura e o estado. A comparação com o jogo original fica para quando a central tiver imagens de referência.
5. **O build de jogador continua recusando o visualizador:**

   ```powershell
   py scripts/dev.py release
   .\build\windows-release\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

   A resposta deve ser uma mensagem de opção desconhecida, com o código 2.
