# Guia visual

> Documento vivo. Mudanças exigem a aprovação do dono ([ADR 0028](adr/0028-prova-visual-e-paridade.md)). A fonte são as seções 0.3, D-09, IV.9.7 e V.2.3 da [especificação de referência](referencia/especificacao-engine-propria-caminho-b.md#v23-imagens-de-referência).

## A ideia central

O Nexum tem **dois modos de aparência**, e cada um tem um objetivo diferente:

| Modo | Objetivo | Paridade |
|---|---|---|
| **Classic** | parecer o original: espaço gama, luz por vértice a partir de uma grade, materiais clássicos como pilhas de passes, sombra planar | **P2**: medida contra o original |
| **Enhanced** | melhorar sem trair o estilo, tendo como referência o pacote que o MuMain criou: filtragem de textura, iluminação aprimorada, luzes dinâmicas, luz do sol (com nuvens e o tom do céu), light mood, pós-processamento (bloom, LUT de cor e AO) e antialiasing | **P3**: revisão visual, sem compromisso de paridade |

Cada recurso do Enhanced tem a sua própria chave e pode ser desligado sozinho, inclusive o AO separado do bloom. Os valores ficam em dados, por mapa e por ambiente, com a preferência do jogador por cima ([ADR 0057](adr/0057-render-forward-e-luz-das-encostas.md)). O som não faz parte do Enhanced: o áudio 3D é a opção "Áudio 3D", à parte ([ADR 0039](adr/0039-audio-com-catalogo-proprio.md)).

O modo Classic é o padrão de referência de cada fatia de render. Nele, o light mood fica desligado e o antialiasing (MSAA) vem desligado por padrão, como no MuMain. A luz das encostas é uma escolha do jogador: a do MuMain, sem sombra nas encostas (o padrão), ou a do código de 2021, com ela (ADR 0057).

## De onde vêm as referências

- **O original é uma caixa preta.** A imagem de referência de uma cena é capturada **rodando** o MuMain, que tem captura sem janela e socket de automação. O código dele nunca é aberto (sala limpa).
- **As imagens com a arte do jogo ficam fora do repositório público** ([ADR 0041](adr/0041-assets-por-conta-do-dev.md)). No repositório ficam só os parâmetros das cenas (mapa, posição, câmera, hora) e as tolerâncias.
- **As provas das fatias podem usar o conteúdo do jogo já convertido** pelo `muimport` para os formatos da engine. Ele fica no cache, em `cache/mu/`, no computador do dev e fora do Git ([ADR 0042](adr/0042-conversao-offline-pelo-dev.md)), e nem ele nem as imagens feitas com ele entram no repositório público.
- **Os testes da CI usam conteúdo próprio** (malhas simples, texturas geradas, um mapa pequeno), que é versionado. Hoje ele fica junto dos testes e, a partir do M3, também na pasta `Content/`.

## Cenas de paridade

Cenas fixas, sempre no modo Classic e sem MSAA (no Nexum e no MuMain), com a luz das encostas do MuMain (no Nexum, a opção `"mumain"`), sem efeitos aleatórios ou com eles congelados:

- Lorencia, numa posição e câmera conhecidas, ao meio-dia;
- um personagem de cada classe parado, com equipamento +0, +9, +13 e +15;
- Atlans, com a água;
- Hellas, com a superfície ondulante.

A comparação usa uma métrica perceptual (SSIM, por exemplo) e a diferença por pixel com tolerância. A tolerância de cada cena é definida e versionada junto com ela. Até a primeira cena de paridade, só existe a diferença por pixel ([TD-0016](TECH_DEBT.md)).

## O que reprova uma imagem

- Tela vazia, preta, de uma cor só ou sem o objeto que a spec pede.
- No Classic: diferença da referência acima da tolerância da cena, ou um erro que espelha o mundo (lateralidade trocada).
- No Classic: cores lavadas por iluminação em espaço linear. O original ilumina em espaço gama.
- Brilho aditivo desenhado na ordem errada: os transparentes seguem a ordem em que foram enviados.
- Texturas de cabeça para baixo ou com a origem errada.
- Qualquer arte que não veio do cache convertido do dev ou do conteúdo próprio.

## Prova visual

Vale para toda fatia que muda o que aparece na tela.

1. **Cena de prova.** A spec define uma cena fixa: mesma câmera, mesmos objetos, mesmo tick e mesma semente dos sorteios (INV-07). A mesma cena gera sempre a mesma imagem.
2. **A IA olha.** A cada tarefa visual, a IA gera a imagem, abre o arquivo e compara com este guia. Ela anota no `tasks.md` o que viu, inclusive o que ficou ruim. Rodar o comando sem abrir a imagem não conta.
3. **Os números conferem.** Nas cenas de paridade, a comparação com a referência fica dentro da tolerância. Nas cenas de conteúdo próprio, a imagem é comparada com a última imagem aprovada.
4. **O revisor olha sozinho.** Ele abre as imagens sem confiar na descrição de quem fez o trabalho.
5. **O dono aprova.** Só o dono copia uma imagem para a pasta das referências aprovadas de conteúdo próprio, que é uma trava. Depois disso, uma mudança que altere o resultado sem aprovação é recusada.

**Dois tipos de cena,** cada um com a sua regra (decisão 10 da [spec da fatia 10](../specs/0010-chao-em-3d/spec.md#decisões-desta-fatia)):

- **A cena de conteúdo próprio:** tudo nela é feito no código ou versionado. A imagem aprovada sai do computador do dono, e a CI a compara nos 3 sistemas, que desenham com placas por software. A tolerância é de 1 nível por canal. A **folga** da cena, que é quantos pixels ainda podem passar dessa tolerância, é medida nos 3 sistemas antes de a imagem ir para o dono, e ele aprova as duas juntas.
- **A cena comparada com o original:** tem a arte do jogo, então nunca vai para o GitHub. Ela roda só no computador do dono, com a comparação perceptual ([TD-0016](TECH_DEBT.md)), e chega no fim do M3.

A CI continua sem uma placa de vídeo de verdade ([P-0009](PROPOSALS.md)), para rever no M7.

**Como funciona hoje:**

- **Captura.** O `MuClient` do build de desenvolvimento grava a cena de prova sem janela, com `--capture ARQUIVO.png`. Com `--authoring`, grava a cena de prova do visualizador de modelos (um boneco próprio, feito no código, no tick 10 com α 0,5) ou, com `--cache` e `--model`, um modelo do cache, cuja captura fica fora do repositório (INV-17). Com `--tools`, a cena de prova do visualizador sai em 1280 × 768 (na fatia 5, 1024 × 768), com as ferramentas da casca por cima, na arrumação padrão: o menu, os painéis (Modelos, Personagens e Monstros em abas à esquerda, as Animações embaixo deles, o Inspetor à direita e os Controles embaixo) e o boneco no espaço livre do centro. Com `--parts`, o mesmo boneco sai em peças, um esqueleto sem malhas e uma peça para cada malha do boneco, aberto como o corpo de um monstro e com a luz de um modelo solto: a imagem tem de ser a mesma da cena do visualizador. Com `--map`, sai a cena de prova da ferramenta do mapa, também em 1280 × 768 e na arrumação padrão: a aba Chão na frente da aba Mapa, com o chão em 3D de um mapa próprio, feito no código, pela câmera do jogo, e, em volta do personagem, outro jogador, um monstro parado e um andando. O personagem e o monstro que anda aparecem no meio de um passo, entre duas células, cada um com o traço para onde vai, e o personagem, com o caminho que falta e uma cruz no destino. Uma célula da margem da água tem a marca do ponteiro, e a do personagem, a moldura da escolhida. Com `--map --ground`, sai só o chão, sem os painéis: outro mapa próprio, com um rio, um caminho, um morro, a letra "F", uma sombra da luz do mapa, um buraco e as bordas. As duas cenas não usam o relógio de verdade: elas recebem tempos fixos, também para a água, e por isso saem sempre iguais. O build de jogador recusa as opções.
- **Comparação.** A ferramenta `visualproof` (`Tools/VisualProof`, só no build de desenvolvimento) compara a captura com a imagem aprovada: `visualproof CAPTURA.png APROVADA.png --tolerance NÍVEIS [--pixels-beyond QUANTOS]`. Os níveis são obrigatórios, porque cada cena declara os seus. O `--pixels-beyond` é a folga, 0 quando falta. O cartão de teste não tem nenhuma. As duas cenas do chão aceitam até 40 pixels, a só do chão (`visual_proof_0010_ground`), e até 20, a da ferramenta do mapa (`visual_proof_0010_map_tool`), como o dono decidiu em 2027-01-01: o pior sistema, o Linux, mediu 28 e 14. As duas cenas do boneco, a do visualizador e a com as ferramentas, aceitam até 5 cada uma, por causa da placa por software do Linux da CI. Se uma delas voltar a falhar por esse motivo, as duas voltam para 30, como o dono decidiu em 2026-12-15 ([TD-0056](TECH_DEBT.md)). A cena do boneco em peças (`visual_proof_0006_puppet_parts`) é comparada com a imagem aprovada da cena do visualizador, com a mesma tolerância dela. A ferramenta termina com 0 quando aprova, 1 quando recusa e 2 quando a linha de comando está errada. A recusa diz o motivo: tamanhos diferentes, mais pixels acima dos níveis do que a tolerância aceita (com o primeiro deles), arquivo ilegível ou imagem vazia ou de uma cor só.
- **Imagens aprovadas.** Ficam em `tests/visual/approved/`, com o número da fatia no nome (`0000-test-card.png`, `0004-model-viewer.png`, `0006-authoring-shell.png`, `0010-ground.png` e `0010-map-tool.png`). Um teste do CTest para cada cena faz a captura e a comparação em sequência, nos 3 sistemas da CI. Uma cena pode usar a imagem aprovada de outra: a das peças usa a `0004-model-viewer.png`, e a captura dela tem o nome próprio, `0006-puppet-parts.png`, para não tomar o lugar da captura da cena da fatia 4.

## Fluidez

Metas da spec (V.5), medidas a partir do M3:

| Item | Meta |
|---|---|
| Tempo do tick (cena cheia, cerca de 100 entidades) | até 4 ms |
| Quadro na GPU, Classic, 1080p, GPU integrada recente | até 6 ms |
| Quadro na GPU, Enhanced, 1440p, GPU dedicada média | até 6 ms |
| Quadro mais longo durante a carga de um mapa | até 33 ms |
| Carga de um mapa (SSD, cache convertido) | até 2 s |
| Memória do processo (mapa grande, 100 entidades) | até 1,5 GB |
| Atraso entre o clique e o envio do comando | até 1 tick + 1 quadro |

O tempo da GPU e o do processador não se somam, porque os dois trabalham ao mesmo tempo. E o tick não roda em todo quadro: a 144 Hz, roda em cerca de 1 quadro a cada 6. Ainda falta uma meta para o tempo do processador por quadro, que decide se a folga para 144 Hz vale também nos quadros com tick ([TD-0024](TECH_DEBT.md)).

Mede-se o tempo médio e o do pior 1% dos quadros, porque a média sozinha esconde os engasgos. O computador de desenvolvimento mostra a tendência, mas não comprova o piso de hardware ([TD-0018](TECH_DEBT.md)).

## Quando cada parte chega

| Marco | O que passa a valer |
|---|---|
| M0 | a janela mostra o cartão de teste; a ferramenta de prova visual nasce com a primeira cena de conteúdo próprio (o cartão no tick 50, com α 0,5), comparada pixel a pixel com tolerância de 1 nível por canal |
| M1 | o visualizador de modelos no modo de autoria; a pose do glTF exportado confere com a do visualizador |
| M3 | a primeira cena de paridade (Lorencia), com a comparação contra a referência |
| M4 e M5 | personagens, skinning, sombra planar, cores de estado, contorno de seleção |
| M8 | as pilhas de reflexo por nível de item |
| M14 | o modo Enhanced completo: os 7 recursos, os ambientes por mapa e os ajustes do jogador; à parte, a opção "Áudio 3D" |
