@AGENTS.md

# Claude Code no Nexum

O `AGENTS.md`, importado acima, contém as regras. Aqui fica só o que é específico do Claude Code.

## Skills

Os comandos do ciclo ficam em `.claude/skills/`: `/situacao`, `/planejar`, `/implementar`, `/verificar`, `/revisar`, `/fechar`, `/retrospectiva`, `/consolidar`, `/propor`, `/consultar-central` e `/orquestrar`. Quando o dono pedir algo que corresponde a uma etapa, use a skill dessa etapa.

## Subagentes

- `revisor`: usado pelo `/revisar`. Trabalha com contexto limpo e só lê.
- `auditor`: usado pelo `/consolidar`.
- Para buscas amplas ou leitura de muitos arquivos, use subagentes de exploração com um modelo mais barato. Guarde o modelo principal para as decisões e o código difícil.

## Hooks e permissões

- **No início da sessão:** um hook mostra primeiro a etapa, o próximo passo e quem age, as tarefas da fatia, se a spec de referência mudou na central e as propostas abertas; depois, a branch, os últimos commits e o STATUS.
- **Antes de cada comando de terminal:** o `guard-bash.ps1` bloqueia comandos proibidos e explica o motivo.
- **Antes de cada acesso a arquivos:** o `guard-central.ps1` aplica as regras de acesso à central de conhecimento. O código do MuMain fica bloqueado.
- **Ao terminar um turno com alterações não commitadas da própria sessão:** o `stop-check.ps1` roda as checagens de docs e de termos e, só se ela mudou o código, o build. As mudanças de outra sessão não contam; na dúvida, contam. Se falhar, corrija antes de encerrar.
- **Editar uma trava** pede a confirmação do dono. Explique antes por que a mudança é necessária.
- **`git merge`** também pede a confirmação do dono, e só com `--ff-only`.

## Sessões

Abra o Nexum sozinho numa sessão. A central de conhecimento e o Lemuria têm skills e regras próprias, e misturá-los aqui causa conflito ([ADR 0027](docs/adr/0027-central-de-conhecimento-e-sala-limpa.md)).

## Commits e PRs

- Os commits usam a identidade da conta de máquina, já configurada neste PC ([docs/setup/GITHUB.md](docs/setup/GITHUB.md); por enquanto, a conta provisória do [TD-0009](docs/TECH_DEBT.md)). Nunca mude o `git config`.
- Termine cada mensagem de commit com a linha `Co-Authored-By` indicada pelo Claude Code.
- A descrição do PR é em português e termina com a linha de atribuição do Claude Code.
