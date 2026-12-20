# Módulo: Animation

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

As animações da engine ([IV.10 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md#iv10-animação-e-personagens-engineanimation)): o esqueleto de um modelo do cache, a pose de uma chave, o avanço de um clipe a cada tick, a pose que um modelo mostra enquanto toca, a paleta de ossos que a placa de vídeo lê e, desde a fatia 6, a conferência de que uma peça cabe no esqueleto de outro modelo. O módulo lê os ossos e os clipes do modelo do [Assets](assets.md) como estão, sem cópia, e não sabe de nenhum jogo (INV-03). Ele ainda não tem a mistura entre dois clipes, o `PoseFade`, a altura do corpo nem o giro da cabeça, que chegam com os personagens ([TD-0054](../TECH_DEBT.md)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_animation` (`Nexum::Animation`) | Engine | biblioteca; liga o `Nexum::Assets` e o `Nexum::Core` |
| `nexum_animation_tests` | Engine | os testes, com os vetores da central |

Cabeçalhos públicos em `Engine/Animation/Public/Nexum/Animation/`: `Skeleton.hpp`, `KeyPose.hpp`, `ClipRules.hpp`, `FrameAdvance.hpp`, `DisplayedPose.hpp`, `BonePalette.hpp` e `PartFit.hpp`.

## Conceitos

- **Chave e clipe:** um clipe é uma animação do modelo, com N chaves. A chave k de cada osso guarda a posição e a rotação dele. As chaves não têm tempo: a velocidade de cada clipe e o modo de fim são dados do jogo ([ADR 0037](../adr/0037-dados-do-jogo-e-animacoes.md)).
- **`Skeleton`** (`Skeleton.hpp`): para cada osso, o pai e a trilha das suas chaves. A chave k da trilha t de um clipe fica em t × N + k; um osso vazio não tem trilha e fica na identidade. O `PlacingOrder` dá a ordem em que a pose põe os ossos, cada pai antes dos filhos: um pai que vem depois do filho no arquivo passa para logo antes dele, com os antepassados que ele espera.
- **A pose de uma chave** (`KeyPose.hpp`): a posição de cada osso no espaço do modelo numa chave exata, em `double`, para as ferramentas e as conferências. A matriz local é T × R (o osso gira e depois anda, então a própria rotação não gira a sua posição, e a do pai gira), e a do modelo é pai × local. Um vértice vai com a matriz inteira do seu osso; uma normal, só com a rotação do osso dela, que pode ser outro, e nada é normalizado. O `ReferenceKey` dá a chave que um modelo mostra parado (a primeira chave do primeiro clipe que tem chaves), e o `ReferencePose`, a pose dela, ou a identidade quando nenhum clipe tem chaves. O `PlacedPosition` e o `PlacedNormal` levam um vértice e a sua normal pela pose. Veio do `muimport` na fatia 4 ([TD-0043](../TECH_DEBT.md), resolvido), e o glTF do `export` a usa daqui.
- **As regras do jogo** (`ClipRules.hpp`): os números e as escolhas do avanço e da pose mostrada que a engine não decide, informados pelo jogo (INV-03). Os valores padrão são neutros e não mudam nada até o jogo informá-los: o `stopBeforeEnd` (quanto antes de N fica o clipe que para no fim; em 0, logo abaixo de N), o `frameAtZeroJumpsToEnd` (o quadro que termina o tick em 0 ganha N − 1; desligado), o `sameRotation` e o `shortestBlend` (quando a rotação da primeira chave fica sem mistura; em 0, só com rotações iguais ou com a soma de comprimento 0). Os números do MU ficam no módulo MU, no `kModelClipRules` ([MU: Assets](mu-assets.md)). Até a revisão da fatia 4, eles ficavam na engine.
- **O avanço** (`FrameAdvance.hpp`): o quadro de um clipe é uma chave com fração (2,5 fica no meio entre a chave 2 e a 3), e cada tick soma a velocidade, em chaves por tick, sem fator por quadro (INV-05). Um clipe de 0 ou 1 chave não anda. O `ClipEnd` diz como o clipe termina: `Repeat` volta pelo período e guarda a fração, e `StopAtEnd` fica logo antes de N, como as regras dizem. O período (`RepeatPeriod`) é N, ou N − 1 quando a raiz guarda o X e o Y, e no mínimo 1. Com a regra do jogo, um quadro que termina o tick em 0 ou abaixo ganha N − 1. O `AdvanceFrame` dá o quadro novo, se o clipe terminou (`finished`) e se o quadro saiu da chave em que estava (`keyChanged`). O `ClipTiming` junta o N, a trava da raiz, o fim, a margem do aviso de fim (`endNotice`, 0 no visualizador) e as regras do jogo.
- **O cursor** (`ClipCursor`): o quadro e a chave que ele deixou da última vez que mudou de chave, que a pose mostrada mistura. Todo clipe começa em `{0, 0}` e anda com o `AdvanceCursor` a cada tick; trocar de clipe é começar um cursor novo. O `CursorBetweenTicks` dá o cursor desenhado entre dois ticks: o do tick anterior, andado α da velocidade do tick seguinte, com as mesmas regras (a [interpolação de render](../GLOSSARY.md)). Com α 0, é o cursor do tick anterior, mesmo no quadro 0, que a regra do salto levaria a N − 1.
- **A pose mostrada** (`DisplayedPose.hpp`): o que o modelo mostra num cursor, em `float`. Quando o quadro andou 0 ou 1 chave desde a chave anterior, a pose mistura a chave anterior e a do quadro pela fração, e por isso mostra o quadro menos uma chave; quando ele pulou 2 chaves ou mais, uma amostra no quadro menos um. As posições se misturam em linha reta, e as rotações por NLERP, pelo caminho mais curto; a rotação da primeira chave fica como está quando as duas são iguais, ou a soma curta demais, pelas regras do jogo, que o `DisplayedPose` recebe. Com a trava da raiz, o osso 0 fica com o X e o Y da chave 0. O clipe precisa ter pelo menos uma chave: quem desenha usa a pose de referência num clipe sem chaves.
- **A paleta de ossos** (`BonePalette.hpp`): o `WritePalette` grava, para cada osso, a colocação no mundo × a pose, como as três linhas de uma matriz 3 × 4 (48 bytes por osso), na ordem que o shader de vértices dos modelos lê. O [Render](render.md) tem um `PaletteBone` com a mesma forma, sem depender deste módulo, e o jogo copia as linhas de um para o outro.
- **A peça sobre um esqueleto** (`PartFit.hpp`, CA-07 da fatia 6): uma peça é um modelo cujas malhas são desenhadas com a pose do esqueleto de outro modelo, cada vértice com a matriz do osso de mesmo índice; a peça empresta só as malhas, e os ossos dela só dizem o que cada vértice espera do osso que nomeia. Um jogo que monta um corpo por peças, como os personagens do MU, confere cada uma antes de desenhá-la: o `CheckPartFits(nome, peça, ossos do esqueleto)` aceita a peça quando cada osso que a posição ou a normal de um vértice usa existe no esqueleto, no mesmo índice e com o mesmo nome, e os pais dele têm, até uma raiz, os mesmos nomes na peça e no esqueleto, mesmo em outros índices. Os ossos que nenhum vértice usa não são comparados, nem se o osso é vazio. Ele recusa o primeiro vértice, na ordem das malhas e dos vértices, cujo osso da posição, ou depois o da normal, não cabe, com a peça, o vértice, o osso e o motivo, em inglês, pronto para um painel e para o log. Roda na carga, nunca no quadro, e não tem nenhum número de jogo: a regra dos ossos 0 a 50 das peças do MU fica no teste do cache real do módulo MU ([MU: Characters](mu-characters.md)).
- **Sem memória:** a pose de uma chave, a pose mostrada e a paleta escrevem no `span` de quem chama. Só o `Skeleton` pede memória, ao nascer.

## Como usar

O visualizador ([MU: Viewer](mu-viewer.md), `Games/MuOnline/Private/Viewer/ModelViewer.cpp`) monta o `Skeleton` quando o modelo chega, anda o cursor do clipe a cada tick com o `AdvanceCursor` e, no desenho, chama o `CursorBetweenTicks`, o `DisplayedPose` e o `WritePalette`, sempre com o `kModelClipRules` do MU, e copia a paleta para a `SceneList` do [Render](render.md). Num personagem ou no corpo de um monstro, ele confere cada peça com o `CheckPartFits` contra os ossos do modelo do jogador quando a figura chega à placa, e a peça que não cabe faz a figura não abrir, com o motivo. O `muimport` usa a pose de uma chave no glTF e nas normais aproximadas ([MuImport](muimport.md)).

## Fontes da central

Todas com a base do cliente `c405ae907`, como no [plano da fatia 4](../../specs/0004-visualizador/plan.md#fontes-da-central-usadas):

| Comportamento | Fonte na central |
|---|---|
| A pose de uma chave e o osso dummy na identidade | `docs/specs/formatos/modelos-bmd.md` ("Eixos e rotações", "Pose dos ossos" e o vetor "Pose de três ossos") e `knowledge/render/2026-12-01-pose-normal-uv-e-frente.md` |
| O osso da normal | `docs/specs/formatos/modelos-bmd.md` ("Osso da normal" e o vetor "Vértice e normal em ossos diferentes") |
| O avanço por tick, os modos de fim e a trava da raiz no período | `docs/specs/render/animacoes.md` ("2. O avanço e o modo de fim" e "Vetores: Avanço a 25 FPS") e `docs/specs/formatos/modelos-bmd.md` (`LockPositions`, "Na contagem do tempo") |
| A pose mostrada, o atraso de uma chave, o LERP e o NLERP | `docs/specs/render/animacoes.md` ("7. A mistura das poses" e os vetores do NLERP) e `knowledge/render/2026-12-01-texture-script-animacao-e-skinning.md` |
| A trava de X e Y do osso 0 | `docs/specs/formatos/modelos-bmd.md` (`LockPositions`, "Durante a animação") |
| Os clipes de 0 ou 1 chave | `docs/specs/render/animacoes.md` (seção 2 e "7.1 Ações com 0 ou 1 chave") e `knowledge/render/2026-12-10-acoes-com-zero-ou-uma-chave.md` |

O cursor entre dois ticks com o α é do próprio Nexum (IV.10 da spec de referência), e não do original. Os números do MU (a parada em N − 0,01, o salto do quadro 0 e os dois limites do pulo da mistura) vêm das mesmas fontes, mas ficam no módulo MU ([MU: Assets](mu-assets.md)). As três regras de escolha das chaves (o atraso de uma chave, a amostra depois de um salto e o período N − 1 com a trava) também vêm do original, mas ficam aqui, sem número nem nome do MU: são o modelo de pose do Classic, e outra pose pede uma escolha nova ([ADR 0051](../adr/0051-regras-de-escolha-das-chaves-no-engine-animation.md)). A peça sobre o esqueleto segue a seção 9 da spec das animações da central (`docs/specs/render/animacoes.md`, "9. O corpo do jogador: peças, pose e escala": cada vértice da peça com o osso de mesmo índice da pose do esqueleto); a conferência dos nomes e dos pais é do próprio Nexum, que recusa a peça em vez de desenhá-la com os ossos errados.

## Invariantes relevantes

- **INV-03:** o módulo só conhece o modelo do cache, sem nada do MU: os números e as escolhas do jogo chegam pelo `ClipRules`.
- **INV-05:** a velocidade é em chaves por tick, no tick fixo.
- **INV-13:** a pose e a paleta não pedem memória no quadro.
- **INV-16:** cada regra vem da central, com os vetores dela nos testes.

## Testes

Em `Engine/Animation/Tests/` (`nexum_animation_tests`), com o modelo de teste em `TestModels.hpp`:

- `SkeletonTest.cpp`: as trilhas na ordem dos ossos, o pai que vem depois do filho e o modelo sem ossos;
- `KeyPoseTest.cpp` (CA-09 da fatia 4 e CA-07 da fatia 3): os vetores da central da pose de três ossos e da normal no osso dela, cada erro que a central lista caindo em outro lugar, o osso vazio na identidade e a pose de referência (CA-13 da fatia 3);
- `FrameAdvanceTest.cpp` (CA-10): a volta pelo período, a parada no fim e o salto do quadro 0 com regras de teste próprias e com as neutras, a trava da raiz que encurta o período só do clipe que repete, o clipe de 0 ou 1 chave, o período, o `keyChanged` e o aviso de fim;
- `DisplayedPoseTest.cpp` (CA-11): o atraso de uma chave, a trava do osso 0, o NLERP pelo caminho mais curto e os vetores da central que não dependem das regras do jogo, as duas regras do pulo da mistura com números próprios, o salto de duas chaves ou mais, o período com a trava num clipe que para no fim, o osso 0 vazio e o cursor entre dois ticks, também com α 0 no quadro 0;
- `BonePaletteTest.cpp` (CA-11): as três linhas da colocação × pose e os 48 bytes de cada osso;
- `PartFitTest.cpp` (`[0006-CA-07]`): a peça cujos vértices e normais usam ossos do mesmo nome e dos mesmos pais cabe, mesmo com os pais em outros índices, e a peça recusada, com a peça, o vértice, o osso e o motivo, quando um vértice usa um osso que o esqueleto não tem, de outro nome ou de outros pais.

A tabela da central do avanço a 25 FPS e os vetores do pulo do NLERP, que dependem dos números do MU, são testados no módulo MU (`Games/MuOnline/Tests/ModelAnimationTest.cpp`, [MU: Assets](mu-assets.md)).

## Itens provisórios

- [TD-0048](../TECH_DEBT.md): as poses são calculadas só na thread principal, sem o `parallel_for` dos workers.
- [TD-0054](../TECH_DEBT.md): sem a mistura entre dois clipes, o `PoseFade`, a altura do corpo e o giro da cabeça.
