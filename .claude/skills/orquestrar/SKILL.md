---
name: orquestrar
description: Coordena a fatia do Nexum - abre uma sessão nova para cada tarefa do tasks.md, uma de cada vez, confere as provas de cada uma e traz as decisões ao dono. Use quando o dono pedir para orquestrar a fatia, no lugar de abrir à mão uma sessão do /implementar por tarefa.
---

# /orquestrar

Esta sessão é a **coordenadora**. Ela conversa com o dono e abre, uma de cada vez, uma sessão nova para cada tarefa do `tasks.md`, que faz só aquela tarefa pelo `/implementar`. Cada tarefa começa com a memória limpa, e a memória entre as tarefas continua sendo o repositório: o `tasks.md`, as notas e os commits. O resumo que uma sessão manda só avisa; a prova está no Git ([P-0044](../../../docs/PROPOSALS.md), testada da T02 à T27 da fatia 5).

## Pré-condições

- A spec da fatia está `aprovada` ou `em-andamento`, e a branch atual é a da fatia.
- Se o `tasks.md` ainda não existe, a primeira sessão de tarefa faz só o passo 1 do `/implementar` (a lista de tarefas e o PR em rascunho) e para.

## Passos

1. **O ponto de partida.** Rode o hook do início da sessão (`powershell -NoProfile -ExecutionPolicy Bypass -File .claude/hooks/session-start.ps1`; no Linux e no macOS, `pwsh`), leia no `tasks.md` a próxima tarefa pendente, "Bloqueios" e "Notas para a próxima sessão", e rode `git status --short`. Ofereça ao dono ligar o aviso automático da CI (Auto-fix) do PR nesta sessão: ele fica com a coordenadora.
2. **A sessão da tarefa.** Abra-a com `start_session`, com contexto novo (`fresh`), na mesma pasta e na branch da fatia, sem uma pasta de trabalho separada (worktree), porque o build é um só. O pedido diz:
   - rode o `/implementar` só da tarefa Txx (diga qual), e não comece a seguinte;
   - faça o commit e o `git push` da tarefa;
   - antes de parar, deixe no commit e em "Notas para a próxima sessão" tudo o que a próxima sessão precisa;
   - numa decisão do dono, pare com a pergunta completa, com as opções e a recomendação, em "Bloqueios" do `tasks.md`, sem perguntar ao dono;
   - não mostre o cartão de seguir ali ou em outra sessão.

   Depois da primeira, abra a sessão da tarefa seguinte sozinha, assim que as provas da anterior estiverem conferidas (passo 4), sem pedir ao dono. O aplicativo pode recusar isso num turno aberto pelo aviso de uma sessão ou da CI: só então proponha a tarefa num cartão (`own_initiative`, com o pedido completo). O dono clica nele, ou escreve "pode seguir", e você abre a sessão pelo cartão. Uma pergunta em "Bloqueios" ou uma prova que falta para a corrente: nada abre até ela ser resolvida.
3. **Enquanto a tarefa roda,** a coordenadora não grava nenhum arquivo, não faz commit e não roda o build nem o `verify`, que usam a mesma pasta.
4. **As provas, não o resumo.** Quando a sessão da tarefa termina, confira:
   - o commit (`git log -1`), com a linha `Co-Authored-By`, e o que ele mudou (`git show --stat`): só os caminhos da tarefa;
   - a linha da tarefa no `tasks.md`, marcada `[x]`, com o resultado e o commit;
   - a saída do `verify` que a sessão mostrou;
   - a CI do push, quando terminar.

   Um problema volta para a mesma sessão da tarefa (`SendMessage`), que tem o contexto. A coordenadora não o corrige.
5. **As decisões do dono.** Quando a sessão da tarefa parar com uma pergunta em "Bloqueios", mostre ao dono um cartão com as palavras dela, as opções e a recomendação, e leve a resposta de volta à mesma sessão, que a grava em "Decisões do dono" com as palavras do dono. A confirmação de cada edição numa trava aparece na sessão da tarefa: diga ao dono qual sessão espera por ela.
6. **Conte ao dono** o resultado de cada tarefa em uma ou duas linhas, e volte ao passo 2 com a próxima.
7. **Ao terminar todas as tarefas,** diga ao dono que a próxima etapa é o `/revisar`.

## A CI

- A cada rodada nova, a CI cancela a rodada da branch que está em andamento, inclusive quando um job é pedido de novo. Nunca peça de novo o job de um commit antigo depois que uma tarefa enviou outro: na fatia 5, isso cancelou a rodada da T02.
- O macOS às vezes fica sem máquina no GitHub, e o job é cancelado sem rodar nada. Peça de novo só esse job, e só se ele for do último commit.

## Limites

- Depois de várias continuações automáticas seguidas sem uma mensagem do dono, o aplicativo pausa a corrente. Diga isso ao dono e espere qualquer mensagem dele.
- O custo é parecido com o de uma sessão aberta à mão por tarefa, e as tarefas continuam uma de cada vez.

## Nunca

- Abrir duas sessões de tarefa ao mesmo tempo, ou uma pasta de trabalho separada.
- Gravar arquivos ou fazer commits enquanto uma tarefa roda.
- Responder uma decisão no lugar do dono, ou dar uma tarefa por feita só pelo resumo da sessão.
