---
id: 0051
titulo: As três regras de escolha das chaves no Engine/Animation, como o modelo de pose do Classic
status: aceita
data: 2026-12-17
substitui:
substituida-por:
---

# ADR 0051: As três regras de escolha das chaves no Engine/Animation, como o modelo de pose do Classic

## Contexto

O `Engine/Animation` dá a pose que um modelo mostra enquanto toca um clipe: ele avança o quadro a cada tick e, no desenho, escolhe quais chaves misturar. A fatia 4, o visualizador, escreveu esse avanço e essa pose a partir da central, com a base do cliente `c405ae907` (as fontes estão no [plano da fatia 4](../../specs/0004-visualizador/plan.md#fontes-da-central-usadas)).

Na revisão da fatia 4, o achado I-1 encontrou quatro números do original no `Engine/Animation`: a parada em N − 0,01, o salto do quadro 0 para N − 1 e os dois limites do pulo da mistura das rotações. O dono escolheu "Tirar da engine agora". Desde então, eles chegam à engine pelo `ClipRules`, com valores neutros por padrão, e os números do MU ficam no `kModelClipRules`, em `Mu/Assets` (`951cb6b`).

Três regras do original continuaram na engine, porque não são números soltos. A [IV.10 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md#iv10-animação-e-personagens-engineanimation) põe no `Engine/Animation` a avaliação da pose, o NLERP "que é o que o original usa", os modos de fim e a trava da raiz "seguindo a regra do `LockPositions`". A pedido do dono, as três viraram a [P-0039](../PROPOSALS.md), com três opções: escolhas no `ClipRules`, um ADR que as registra como regras da engine, ou esperar o modo Enhanced pedir outra pose.

A fatia 6 ([spec](../../specs/0006-classes-e-monstros/spec.md)) põe os personagens e os monstros para usar a pose mostrada, e no M4, com eles no jogo, mudar o cursor vai custar mais. O dono aprovou a spec em 2026-12-17 ("Aprovo"), com a decisão 4 na opção A: um ADR que registra as três como regras da engine, sem mudar código.

## Decisão

1. **As três regras de escolha das chaves ficam no `Engine/Animation`, como o modelo de pose do Classic.** Elas valem para qualquer clipe, de qualquer jogo, e não têm nenhum número nem nome do MU (INV-03):
   1. **O atraso de uma chave:** o cursor guarda a chave que o quadro deixou da última vez que mudou de chave (o `previousKey` do `ClipCursor`, no `AdvanceCursor`), e a pose mistura essa chave com a chave do quadro, pela fração do quadro (`BlendOfCursor`, em `DisplayedPose.cpp`). Por isso a pose mostra o quadro menos uma chave, e um clipe que ainda não deixou a chave 0 mostra a chave 0.
   2. **A amostra depois de um salto:** quando o quadro pulou 2 chaves ou mais desde a chave guardada, contando pelo período, a pose é uma amostra no quadro menos um: a chave abaixo dele e a seguinte, pela fração (`SampleBeforeFrame`, em `DisplayedPose.cpp`). Um clipe de uma chave usa sempre a mistura da regra 1.
   3. **O período mais curto com a trava:** um clipe com a raiz travada volta em N − 1, e não em N, e no mínimo em 1 (`RepeatPeriod`, em `FrameAdvance.cpp`). A pose mostrada conta as chaves pelo mesmo período, mesmo num clipe que para no fim, cujo avanço a trava não muda.

   As fontes são as da P-0039 e da página do módulo [Animation](../modules/animation.md#fontes-da-central): a spec das animações da central (`docs/specs/render/animacoes.md`, "2. O avanço e o modo de fim" e "7. A mistura das poses"), a spec dos modelos (`docs/specs/formatos/modelos-bmd.md`, `LockPositions`, "Na contagem do tempo") e o achado `knowledge/render/2026-12-01-texture-script-animacao-e-skinning.md` ("A escolha da pose" e "A mistura em cada osso"), com a base do cliente `c405ae907`.
2. **O jogo não liga nem desliga as três regras.** O `ClipRules` continua só com os números e as escolhas que a engine não decide (a parada antes de N, o salto do quadro 0 e os dois limites do pulo da mistura), e o MU continua a informá-los pelo `kModelClipRules`. Nenhum código muda com este ADR.
3. **Outra pose pede uma escolha nova.** Quando o modo Enhanced (M14) ou outro jogo quiser a pose sem o atraso de uma chave (a chave do quadro misturada com a seguinte) ou o período N com a trava, um ADR novo, que substitui este, cria a escolha, por exemplo no `ClipRules`, como a primeira opção da P-0039. A pose do Classic continua a mesma para o MU.

## Consequências

- **Melhor:** nenhum código muda numa fatia que já é grande. O cursor, a pose mostrada e os testes que provam as três regras com os exemplos do plano da fatia 4 (o `DisplayedPoseTest.cpp` e o `FrameAdvanceTest.cpp`) continuam como estão. As voltas dos 17 modelos de monstro da fatia 6, inclusive as da ação com a trava, bateram com a central sem mudar a engine (T14).
- **Melhor:** quem revisa e quem planeja a próxima fatia sabe por que essas três ficam na engine e os quatro números do achado I-1 ficam no MU, sem refazer a pergunta.
- **Pior:** a engine guarda três regras que vieram do cliente original, ainda que sem número nem nome do MU. Um jogo que quiser outra pose não consegue isso só com os dados do módulo dele: precisa de um ADR novo e de uma mudança na engine.
- **Pior:** quando a escolha nova chegar, mexer no cursor e na pose mostrada vai custar mais do que hoje, porque os personagens e os monstros do M4 também vão usar a pose mostrada.
- **Exigido:** a página do módulo [Animation](../modules/animation.md) cita este ADR junto das fontes das três regras. Os testes delas ficam no `nexum_animation_tests`, com os exemplos do plano da fatia 4, e não no módulo MU.

## Alternativas consideradas

- **Escolhas no `ClipRules`** (a primeira opção da P-0039 e a opção B da spec): a engine ganharia um modo neutro (a chave do quadro misturada com a seguinte, e o período sempre N), e o MU ligaria as três regras no `kModelClipRules`, como foi feito com os quatro números do achado I-1. É a separação mais limpa, mas mexe no cursor, na pose mostrada e nos testes delas, e os exemplos que provam o CA-11 da fatia 4 iriam para o teste do módulo MU. Seriam umas duas tarefas a mais, numa fatia que já é grande, para uma pose que nenhum jogo pede hoje.
- **Esperar o Enhanced pedir** (a terceira opção da P-0039 e a opção C da spec), sem registrar nada além da proposta: a pergunta ficaria aberta, e cada revisão poderia achar de novo as três regras do original na engine, sem uma decisão escrita.
