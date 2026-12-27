---
fase: entre-fatias
spec-atual:
branch: consolidacao/2026-12-27
atualizado-em: 2026-12-27
---

# Status

## Agora

**Nenhuma fatia em andamento.** O M0, o M1 e o M2 estão fechados, com as fatias 0 a 9 na `main`. O que cada uma entregou está em [Concluídas](ROADMAP.md#concluídas), no ROADMAP, e no report dela.

**A última foi a fatia 9, o andar** ([report](../specs/0009-andar/report.md)), na `main` desde 2026-12-27 ([PR #25](https://github.com/ecologycrw/nexum/pull/25), mesclado como `eb847da`), com o teste do dono e a retrospectiva feitos antes do merge. Ela fechou o M2. Dois casos conhecidos ficaram para o M4, por escolha do dono: num servidor recém-ligado, cerca de 1 em cada 7 personagens nasce preso, e basta ligar o servidor de novo ([P-0079](PROPOSALS.md)); e a marca de quem anda pelo cliente do MuMain dá pulos na ferramenta do mapa ([TD-0085](TECH_DEBT.md)).

**A consolidação de 2026-12-27** está na branch `consolidacao/2026-12-27`. Ela pôs os documentos em dia com as fatias 5 a 9, trocou a cópia da spec de referência pela versão nova da central ([P-0073](PROPOSALS.md)) e trouxe o [ADR 0057](adr/0057-render-forward-e-luz-das-encostas.md), a luz das encostas no modo Classic.

**A próxima é a fatia 10, o chão de Lorencia em 3D,** a primeira do M3: o chão com as texturas, a luz do mapa e a câmera do jogo, com o mouse acertando a célula.

**Os arquivos reais:** o dono liberou uma pasta no computador dele, e o caminho fica fora do repositório. Só o `muimport` e os testes dele a leem, e só estes arquivos: os `.bmd`, os `.OZJ` e os `.OZT`; os `TerrainHeight.OZB`, os `.cws` e os `.wav`, `.mp3` e `.ogg`, dos quais só o cabeçalho e o SHA-256 interessam (decisão 2 da [spec da fatia 7](../specs/0007-fim-do-m1/spec.md#decisões-desta-fatia)); e, entre os `.att`, só os `World{N}/EncTerrain{número}.att` (decisão 2 da [spec da fatia 8](../specs/0008-mapa-em-2d/spec.md#decisões-desta-fatia)). Os arquivos de texto da pasta (como `.json`, `.rml`, `.rcss`, `.md`, `.txt` e `.ini`) podem ser do MuMain e **não devem ser abertos**. O visualizador lê só o cache convertido (INV-08). Nada dessa pasta, nem as capturas dos modelos reais, entra no repositório (INV-17).

**Dois cuidados:** até a [P-0076](PROPOSALS.md) ser feita, rode o `scripts/dev.py` pelo Bash, e não pelo PowerShell ([por quê](setup/DEV.md#quando-o-verify-cai-sem-erro-no-código)). E a conta de máquina é, por enquanto, a `lemuria-ci-dev` ([TD-0009](TECH_DEBT.md)).

## Próxima ação

1. O dono lê o resumo de segurança do PR da branch `consolidacao/2026-12-27`, aprova e faz o squash merge, com os 10 checks verdes.
2. O `/planejar` da fatia 10. Nada mais o segura: a central respondeu às 10 perguntas sobre o chão em 2026-12-27, no commit `3edf651cb`, em `docs/specs/formatos/chao-do-mapa-map.md`, e já descreveu os objetos do mapa, da fatia seguinte, em `objetos-do-mapa-obj.md`. A spec leva ao dono:
   - **a grama e a água:** elas não estavam na descrição que o dono leu ao escolher a fatia. A spec pergunta se entram ou ficam para depois. A grama sorteia o desenho de cada fileira, então, com ela, vence o [TD-0022](TECH_DEBT.md), o gerador de sorteios;
   - **a luz das encostas** ([ADR 0057](adr/0057-render-forward-e-luz-das-encostas.md)): as configurações do jogador só chegam no M7, então a opção precisa de um jeito provisório de ser trocada, com um item no TECH_DEBT;
   - **os arquivos novos a liberar:** os `EncTerrain{N}.map` da pasta de arquivos reais ainda não estão na lista acima;
   - **as tarefas já aceitas,** de preferência antes do chão: a [P-0076](PROPOSALS.md) primeiro, a [P-0074](PROPOSALS.md), a [P-0075](PROPOSALS.md), a [P-0077](PROPOSALS.md), a [P-0078](PROPOSALS.md), a [P-0082](PROPOSALS.md), a checagem da [P-0083](PROPOSALS.md), a [P-0084](PROPOSALS.md), a [P-0085](PROPOSALS.md) e a parte da fatia 10 na [P-0080](PROPOSALS.md);
   - **as propostas abertas que esperam por ela:** a [P-0064](PROPOSALS.md) e a [P-0066](PROPOSALS.md), antes do formato novo do cache, com um pedido só da hora de fuzzing; a [P-0038](PROPOSALS.md), com um ADR; e a [P-0008](PROPOSALS.md) com a [P-0009](PROPOSALS.md), sobre a imagem aprovada e as placas de vídeo da CI;
   - **as travas que essas tarefas mudam,** para um "sim" só: o `scripts/dev.py`, o `scripts/checks/`, o `.claude/hooks/` com o `tests/hooks/`, a `.claude/skills/fechar/` e o `tests/architecture/OtherGame/`;
   - **os itens provisórios com o destino no M3,** no [TECH_DEBT](TECH_DEBT.md), divididos entre as fatias dele. Os do chão são, entre outros, as texturas sem compressão nem mipmaps (TD-0042), a carga com prioridade e com os grupos de vida (TD-0048 e TD-0049), a luz fixa do visualizador (TD-0050), a ferramenta do mapa e o visualizador numa tela só (TD-0077) e a meta do processador por quadro (TD-0024). O original desenha as texturas do chão sem suavizar: os mipmaps não podem mudar a imagem do Classic.
3. Em paralelo e sem pressa, o dono leva à central a pergunta sobre a posição de outro jogador, para antes do M4, pronta em ["Para levar à central"](../specs/0009-andar/tasks.md#para-levar-à-central).
4. Em paralelo, o dono pede ao suporte do GitHub a revisão da conta `nexum-ci-dev`. Quando ela for liberada, a conta provisória sai e o PR #1, escondido junto com a conta, é fechado sem merge.

## Bloqueios

Nenhum.

## Histórico

Uma linha curta por acontecimento ([a regra](WORKFLOW.md#o-histórico-do-status)). Os detalhes estão no report de cada fatia, nas [propostas](PROPOSALS.md) e nos commits. O texto longo das linhas até a fatia 9 está no Git: `git show eb847da:docs/STATUS.md`.

| Data | O que aconteceu |
|---|---|
| 2026-11-20 | Preparação: o dono aprovou o plano, com a licença MIT, a leitura do OpenMU liberada e o MuMain bloqueado. A spec do Caminho B foi copiada da central, as decisões D-01 a D-20 viraram ADRs, e entraram o esqueleto, as checagens, os hooks, a CI e o ambiente de IA |
| 2026-11-20 | O repositório foi publicado (`ecologycrw/nexum`). O GitHub restringiu a conta `nexum-ci-dev`, e o dono adotou a `lemuria-ci-dev` como conta provisória. O PR #2 substituiu o #1, com os 10 checks verdes |
| 2026-11-20 | O dono fez o squash merge dos PRs #2 (a preparação), #3 (a P-0002) e #4 (a cópia da spec, com o Enhanced reescrito, e os ADRs 0029 a 0031) |
| 2026-11-20 | Spec da fatia 0 (Fundação, M0) aprovada pelo dono |
| 2026-11-21 | Fatia 0 fechada, com os 13 critérios provados ([report](../specs/0000-fundacao/report.md)). Teste do dono: tudo certo |
| 2026-11-25 | Retrospectiva da fatia 0: o M2 foi dividido, com a parte 1 antes do M1 ([ADR 0032](adr/0032-rede-antes-do-importador.md)). O dono fez o squash merge do PR #5 |
| 2026-11-25 | Três faxinas, mescladas no mesmo dia: a documentação (PR #7), o ambiente da IA (P-0012, PR #9) e os achados de uma auditoria externa (P-0013, PR #10) |
| 2026-11-25 | Spec da fatia 1 (A rede até o mundo, M2 parte 1) aprovada pelo dono |
| 2026-11-26 | Fatia 1 fechada, com os 15 critérios provados ([report](../specs/0001-rede-ate-o-mundo/report.md)). Teste do dono: tudo passou. O dono fez o squash merge do PR #11 |
| 2026-11-26 | Spec da fatia 2 (A gravação e o replay, M2 parte 1) aprovada pelo dono |
| 2026-11-27 | Fatia 2 fechada, com os 13 critérios provados ([report](../specs/0002-gravacao-e-replay/report.md)). Teste do dono: tudo passou |
| 2026-12-01 | O dono fez o squash merge do PR #12 (a fatia 2) |
| 2026-12-01 | Entre fatias, com o squash merge do dono em cada um: a cópia da spec na versão `f200d26` e os ADRs 0036 a 0040 (PR #13), os assets por conta do dev e os ADRs 0041 a 0043 (PR #14) e duas conferências dos documentos (PRs #15 e #16) |
| 2026-12-01 | O `/planejar` da fatia 3 parou por falta de respostas da central, que chegaram no mesmo dia. Spec da fatia 3 (O importador de modelos e texturas, M1) aprovada pelo dono |
| 2026-12-03 | A cópia da spec de referência foi trocada pela versão da central do mesmo dia (P-0027), e o dono revisou os textos ([ADR 0046](adr/0046-revisao-dos-textos-pelo-dono.md)) |
| 2026-12-05 | Fatia 3 fechada, com os 17 critérios provados ([report](../specs/0003-importador/report.md)). Teste do dono: tudo passou. O dono fez o squash merge do PR #17 |
| 2026-12-05 | Spec da fatia 4 (O visualizador de modelos, M1) aprovada pelo dono |
| 2026-12-06 | O dono aprovou a revisão da spec da fatia 4 ("Sim, aprovo"), com a luz e os materiais do original, depois das respostas da central |
| 2026-12-09 | A cópia da spec de referência foi trocada pela versão `a8f8460` da central (P-0036) |
| 2026-12-11 | Fatia 4 fechada, com os 22 critérios provados ([report](../specs/0004-visualizador/report.md)). Teste do dono: tudo passou. O dono fez o squash merge do PR #18 |
| 2026-12-11 | Consolidação da documentação, com a limpeza aprovada pelo dono e o squash merge do PR #19 |
| 2026-12-12 | Spec da fatia 5 (O ImGui e a casca das ferramentas de autoria, M1) aprovada pelo dono ("Sim, aprovo") |
| 2026-12-16 | Fatia 5 fechada, com os 16 critérios provados ([report](../specs/0005-imgui/report.md)). Teste do dono: "Testei, tudo certo". O `/orquestrar` nasceu na retrospectiva (P-0044). O dono fez o squash merge do PR #20 |
| 2026-12-17 | Spec da fatia 6 (As classes e os 20 monstros, M1) aprovada pelo dono ("Aprovo"), depois de a central responder a três perguntas |
| 2026-12-20 | Fatia 6 fechada, com os 15 critérios provados ([report](../specs/0006-classes-e-monstros/report.md)). O dono fez o squash merge do PR #21 (`e7fc9ca`) antes do teste e da retrospectiva, por engano na ordem, e o teste ficou sendo o da T29 ("Não testei; vale a T29 (Recomendado)"). Desde então, o PR fica em rascunho até a retrospectiva (P-0049) |
| 2026-12-20 | O dono fez o squash merge do PR #22, a retrospectiva da fatia 6 (`18e8b3d`) |
| 2026-12-20 | Spec da fatia 7 (O fim do M1) aprovada pelo dono ("Aprovo a spec da fatia 7, com a opção A do fuzzing") |
| 2026-12-23 | Fatia 7 fechada, com os 14 critérios provados ([report](../specs/0007-fim-do-m1/report.md)). Teste do dono: "Passou tudo". O dono fez o squash merge do PR #23 (`c0937fc`), e o M1 está fechado |
| 2026-12-23 | Spec da fatia 8 (O mapa em 2D, M2 parte 2) aprovada pelo dono ("Aprovo a spec (Recomendado)") |
| 2026-12-24 | Fatia 8 fechada, com os 21 critérios provados ([report](../specs/0008-mapa-em-2d/report.md)). Teste do dono: "Fiz todos os testes, e deu certo. Porém o CI o macos não passou". O job do macOS, cancelado por falta de máquina no GitHub, passou na segunda tentativa |
| 2026-12-25 | O dono fez o squash merge do PR #24: a fatia 8 está na `main` (`af00aca`) |
| 2026-12-25 | Spec da fatia 9 (O andar, M2 parte 2) aprovada pelo dono ("Aprovo a spec (Recomendado)") |
| 2026-12-27 | Fatia 9 fechada, com os 22 critérios provados ([report](../specs/0009-andar/report.md)). Ela parou quatro vezes para o dono decidir: o limite de tempo dos testes (T16), a imagem da cena de prova (T21), o personagem que nasce preso (T24) e uma frase do arquivo da CI (T26). Teste do dono: "Pronto, já fiz todos os testes que você pediu no report. Todos funcionaram corretamente." |
| 2026-12-27 | Retrospectiva da fatia 9: a próxima é a fatia 10, o chão de Lorencia em 3D, depois do `/consolidar`. A escada de erros trouxe da P-0081 à P-0084 |
| 2026-12-27 | O dono fez o squash merge do PR #25: a fatia 9 está na `main` (`eb847da`), e o M2 está fechado |
| 2026-12-27 | A central respondeu sobre o chão e os objetos de Lorencia (`3edf651cb`), e o dono decidiu lá ter as duas luzes das encostas no modo Classic |
| 2026-12-27 | Consolidação da documentação, depois das fatias 5 a 9: o `auditor` trouxe 35 achados, todos conferidos, e o dono aprovou a limpeza e o [ADR 0057](adr/0057-render-forward-e-luz-das-encostas.md). A cópia da spec de referência está igual à da central. O aviso do início da sessão, que saía cortado, mostra primeiro a etapa e os alertas |
