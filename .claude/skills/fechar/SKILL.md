---
name: fechar
description: Fecha a fatia do Nexum - escreve o report com a prova de cada critério e a checklist de sala limpa, atualiza a documentação viva e deixa o Pull Request em rascunho para o dono testar (só a /retrospectiva o tira do rascunho). Use depois do /revisar.
---

# /fechar

## Pré-condições

- Todas as tarefas `[x]`, `/verificar` verde e `/revisar` feito (seção "Revisão" preenchida e etapa Revisão marcada no `tasks.md`).

## Passos

1. **Report.** Escreva `specs/NNNN-nome/report.md` a partir de `templates/report.md`:
   - a tabela de critérios com a prova de cada um;
   - a paridade: o nível tocado, o teste e o resultado;
   - a prova visual, se a fatia muda o que aparece na tela: as imagens para o dono aprovar, a comparação e o tempo de quadro;
   - **a "Sala limpa":** a checklist conferida tarefa a tarefa (a checagem `docs` exige a seção);
   - **"O que você deve testar":** passo a passo numerado para o dono, com comandos prontos e o que deve aparecer. Rode cada passo antes de escrevê-lo, com o mesmo comando; copie do que foi visto o que deve aparecer, e não da spec; e diga quais passos não deram para rodar, e por quê (P-0070);
   - **"O ensaio do seu teste":** a tabela do modelo, com uma linha para cada passo numerado, só com o número dele na coluna "Passo", e uma para cada caso opcional. A checagem `docs` recusa um passo numerado sem a linha dele preenchida; os casos opcionais ela não vê, e a conferência deles é sua (P-0083);
   - desvios do plano, revisão, itens provisórios e propostas geradas. A lista da revisão é movida da seção "Revisão" do `tasks.md` para o report, e o `tasks.md` fica só com o link (P-0014);
   - **"Travas alteradas e testes removidos":** as travas que mudaram (`git diff --name-only main...HEAD`, comparando com a lista de travas do `AGENTS.md`) e os testes removidos ou enfraquecidos, com o motivo (a checagem `docs` exige a seção, com as duas listas).
2. **Documentação viva.**
   - `docs/ARCHITECTURE.md`, se algo do que ele descreve mudou (inclusive a linha "Como é agora").
   - Documentação de módulo para cada sistema novo, a partir de `templates/module.md`.
   - "Código de referência" em `docs/CONVENTIONS.md`, se surgiu um bom exemplo.
   - `docs/TECH_DEBT.md`: tire os itens resolvidos e inclua os novos. Os dois vão para a seção "Itens provisórios" do report, em "Criados" e "Resolvidos".
   - "Notas para a próxima sessão" do `tasks.md`: tire o que a documentação viva passou a cobrir, ou troque pelo link (P-0014).
   - ADR para cada decisão nova do Nexum e para cada desvio da spec de referência, a partir de `templates/adr.md`, com a linha no índice `docs/adr/README.md`. Uma decisão que só segue a spec é citada pelo número (D-xx), sem ADR próprio; a regra completa fica no `docs/adr/README.md`.
3. **Status.** Mude a spec para `concluida`. Atualize o `docs/STATUS.md`: a fatia aguarda o teste do dono, com uma linha no "Histórico". Marque a etapa Fechamento na lista "Etapas" do `tasks.md`, com a data: `` - [x] Fechamento (`/fechar`): AAAA-MM-DD ``.
4. **Verifique.** Rode `/verificar`. A checagem de docs confere que todo critério tem prova e que o report tem a sala limpa.
5. **Commit e o PR em rascunho para o teste do dono.**
   - Commit `docs(NNNN): close slice N`.
   - `git push`. Escreva a descrição do PR num arquivo temporário, em português. A primeira linha diz: "**Em rascunho até a retrospectiva:** teste e conte o que achou; o merge vem só depois da `/retrospectiva`, que tira o PR do rascunho." Depois vêm o resumo, o que testar, os critérios e as provas, a sala limpa e as travas alteradas. Termine com a linha de atribuição do Claude Code.
   - Confira se a branch já tem um PR: `gh pr view fatia/NNNN-nome --json number,state,isDraft`. Em geral, o `/implementar` já o abriu em rascunho.
     - **Sem PR:** `gh pr create --draft --base main --head fatia/NNNN-nome --title "Fatia N: <título>" --body-file <arquivo>`.
     - **Com PR aberto:** `gh pr edit <número> --title "Fatia N: <título>" --body-file <arquivo>` e, se ele não estiver em rascunho, `gh pr ready <número> --undo`. Nunca abra um segundo PR para a mesma branch.
   - O PR fica em rascunho até a retrospectiva. O GitHub não deixa fazer o merge de um PR em rascunho, e assim o merge não vem antes dela (P-0049). A CI roda no rascunho como em qualquer PR.
6. **Avise o dono:**
   - o link do PR e o passo a passo do que testar;
   - que o check verde no PR é a prova de que tudo passou nos 3 sistemas;
   - que o PR fica em rascunho: depois do teste, o dono conta o que achou, a `/retrospectiva` roda na mesma branch e tira o PR do rascunho, e só então vêm a aprovação e o merge.

## Nunca

- Fazer merge. O merge é do dono, pelo navegador.
- Tirar o PR do rascunho. Isso é da `/retrospectiva`, no fim dela.
