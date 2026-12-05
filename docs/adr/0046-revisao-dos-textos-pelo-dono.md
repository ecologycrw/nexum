---
id: 0046
titulo: A revisão dos textos sobre a empresa do jogo original e a consulta jurídica, feita pelo dono
status: aceita
data: 2026-12-05
substitui:
substituida-por:
---

# ADR 0046: A revisão dos textos sobre a empresa do jogo original e a consulta jurídica, feita pelo dono

## Contexto

Em 2026-12-03, antes da lista de tarefas da fatia 3, o dono revisou os textos do Nexum, na mesma época em que trocou a cópia da spec de referência pela versão da central de 2026-12-03 ([P-0027](../PROPOSALS.md)). O commit `8e8903d` ("docs(0003): update documents") aplicou essa revisão, mas sem corpo e sem registro da decisão. A revisão da fatia 3, em 2026-12-05, apontou o problema (achado I1 do revisor da Engine), porque o commit:

- mudou o texto de **travas** (`AGENTS.md`, `.claude/agents/revisor.md` e `docs/referencia/README.md`), de **ADRs aceitos** (0001, 0010, 0016, 0020, 0021, 0028, 0037 e 0040 a 0043) e de **documentos históricos** (os reports das fatias 0 a 2, a spec da fatia 2, linhas antigas do STATUS e a evidência da P-0026). O [índice dos ADRs](README.md) diz que um ADR aceito não é editado, e o [WORKFLOW](../WORKFLOW.md) não deixa reescrever um histórico;
- tirou de todos os documentos o nome da empresa dona do jogo original, o motivo jurídico da escolha do Caminho B (no VISION e no [ADR 0001](0001-caminho-b-sala-limpa.md)), o aviso de marca do README, a regra "Assets externos só com licença compatível" da CONVENTIONS e a pergunta 4 do ponto de decisão do ROADMAP ("seguir com o conteúdo do MU, ou usar a engine e o kit para outro jogo do gênero?");
- apagou o antigo **TD-0041**, a consulta a um advogado antes de distribuir o Nexum, com prazo no M7, e deu o número dele ao item das checagens das ferramentas de cada jogo, que era o TD-0042. Esse item foi resolvido nas T01 e T02 da fatia 3, e o número TD-0042 passou ao das texturas sem compressão (T06).

Em 2026-12-05, perguntado se a mudança foi decisão dele, o dono respondeu: "Sim, foi minha". Depois escolheu registrar a decisão num ADR novo, deixando os textos como estão, e manter a INV-17 como está.

## Decisão

1. **A revisão dos textos é decisão do dono e fica como está.** Os ADRs aceitos e os documentos históricos editados pelo commit `8e8903d` não voltam ao texto antigo, porque isso traria de volta o que o dono quis tirar. Essa edição é uma exceção do dono, registrada aqui. A regra continua valendo para tudo o mais: um ADR aceito não é editado, e um histórico não é reescrito.
2. **A consulta jurídica sai dos itens provisórios.** O antigo TD-0041 foi apagado por decisão do dono, e nenhum documento pede mais essa consulta antes de distribuir.
3. **Os números dos itens provisórios trocados em 2026-12-03:** nos commits e no [PR #14](https://github.com/ecologycrw/nexum/pull/14) feitos antes dessa data, o TD-0041 é a consulta jurídica e o TD-0042 é o das checagens. Depois dela, o TD-0041 é o das checagens (já resolvido) e o TD-0042 é o das texturas sem compressão. Um número de item provisório não é dado de novo a outro item.
4. **A INV-17 fica como está.** O "Proibido" do `AGENTS.md` fala dos arquivos do jogo no formato original. O cache convertido pelo `muimport` continua fora do repositório público pelo [ADR 0041](0041-assets-por-conta-do-dev.md) e pelo `.gitignore`, mas não entra no "Proibido".
5. **O que vale onde um texto editado ficou incoerente** (os ADRs aceitos não são editados de novo):
   - no [ADR 0001](0001-caminho-b-sala-limpa.md), o contexto diz "dois caminhos", mas as alternativas do próprio ADR mostram três: evoluir o MuMain (A), uma engine própria (B) e uma engine pronta com um módulo MU (C). Vale o que as alternativas dizem;
   - no [ADR 0028](0028-prova-visual-e-paridade.md), as imagens aprovadas de conteúdo próprio ficam no repositório público, em `tests/visual/approved/`, que é trava, e não num "repositório local". Elas não têm nada do jogo original ([VISUAL](../VISUAL.md));
   - no [ADR 0037](0037-dados-do-jogo-e-animacoes.md), "da MuMain" quer dizer "do MuMain".

## Consequências

- **Melhor:** a decisão do dono fica registrada, com as palavras dele, e quem ler os ADRs aceitos sabe por que eles mudaram depois de aceitos.
- **Pior:** os ADRs aceitos e os históricos não mostram mais o texto que tinham quando foram escritos. O texto antigo continua no histórico do Git, antes do `8e8903d`.
- **Pior:** quem seguir um TD-0041 ou um TD-0042 citado antes de 2026-12-03 cai num item diferente. A decisão 3 diz o que cada número era.
- **Exigido:** o report da fatia 3 lista todas as travas mudadas na fatia, inclusive as do `8e8903d`, com o "sim" de cada uma. Os documentos vivos que ainda falavam da regra antiga foram corrigidos junto com este ADR: a linha da P-0026 no STATUS e a P-0001, que citava a pergunta 4 do ROADMAP.

## Alternativas consideradas

- **Devolver o texto antigo dos ADRs aceitos e dos históricos, e um ADR novo no lugar do 0041:** segue a regra à risca, mas traria de volta o que o dono quis tirar.
- **Registrar só as palavras do dono no `tasks.md`, sem ADR:** quem lesse os ADRs aceitos não saberia por que eles mudaram.
- **Pôr os assets convertidos no "Proibido" do `AGENTS.md`:** o dono preferiu manter a regra só para o formato original.
