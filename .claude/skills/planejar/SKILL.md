---
name: planejar
description: Escolhe a próxima fatia do Nexum, confere na central o que o marco manda investigar antes, e escreve a spec e o plano para o dono aprovar. Use quando não houver fatia em andamento e o dono quiser começar a próxima etapa.
---

# /planejar

Transforma o próximo item do roadmap numa spec e num plano aprovados. **Não implementa nada.**

## Pré-condições

- Nenhuma fatia em andamento: o `spec-atual` do `docs/STATUS.md` está vazio. Se não estiver, pare e explique ao dono.
- A árvore de trabalho está limpa (`git status --short` vazio). A única exceção são propostas novas em `docs/PROPOSALS.md` registradas entre fatias: elas entram no primeiro commit desta fatia.

## Passos

1. **Contexto.** Leia `docs/ROADMAP.md`, `docs/STATUS.md`, as propostas abertas em `docs/PROPOSALS.md` (só a seção "Abertas", até o título "Processadas"), `docs/TECH_DEBT.md`, o report da última fatia e as seções de `docs/ARCHITECTURE.md` que a fatia toca.
   - **O merge que falta no STATUS.** Compare o `git log --oneline -10` da `main` com o "Histórico" do STATUS. Para cada PR que já está na `main` e não tem a linha do merge, acrescente "O dono fez o squash merge do PR #N: ...", com a data do commit na `main`, e corrija no "Agora", na "Próxima ação" e no "Agora" do ROADMAP o que ainda espera esse merge. Essas correções entram no commit do plano.
   - **As propostas aceitas que ainda faltam fazer** ficam em "Processadas". Ache-as com a busca (`^(### P-[0-9]{4}|- Status:|- Destino:)` no `docs/PROPOSALS.md`), sem ler as evidências.
     - Em cada proposta aceita, leia o status e o destino inteiros, inclusive a lista abaixo do destino e as linhas que a busca cortar. Sem a linha "Destino", ele pode estar no status.
     - "Aceita" não quer dizer feita: uma parte pode ter ficado para depois. Se o texto não disser claramente que algo foi feito, confira nos documentos, no código ou no histórico do Git.
     - Anote o que falta em cada uma e quando deve ser feito: nesta fatia, numa fatia ou marco futuro, num `/consolidar`, com o prazo vencido ou sem prazo claro.
   - **Na cópia da spec em `docs/referencia/`,** leia estas seções: a do marco na Parte VI; os subsistemas da Parte IV que ele toca; os riscos da Parte VII; as lacunas da Parte VIII; e os apêndices que a fatia usar (o B, com os pacotes essenciais, numa fatia de rede; o C, com os números de referência, quando a fatia usar algum deles).
   - **Leia por seção, nunca o arquivo inteiro:** a spec tem mais de 3.000 linhas. Ache os títulos com a busca (`^#{1,3} ` no arquivo) e leia só o trecho de cada seção, do título dela até o título seguinte. Se o trecho citar outra seção ("ver IV.14", "D-10"), leia também essa.
2. **Escolha da fatia.** É a próxima de "Próximas" no ROADMAP, a menos que a última retrospectiva tenha decidido outra. Um marco grande pode virar várias fatias: proponha um pedaço que termine em algo que roda e se mede. Se ela depender de algo que ainda não existe, proponha antes uma fatia de fundação e pergunte ao dono.
   - **As propostas aceitas para esta fatia entram na spec.** Se uma não couber, ou se o prazo dela tiver vencido ou não estiver claro, leve ao dono a escolha e uma recomendação. Não adie, descarte nem mude o destino de uma proposta sem o "sim" dele.
3. **Investigar antes (sala limpa).** Para cada comportamento do original que a fatia vai reproduzir, e para cada item da coluna "Investigar antes" do marco, use `/consultar-central`.
   - **Confira se a descrição basta**, sem confiar na impressão de que ela parece completa. Para cada comportamento, preencha a checklist da seção "Suficiência das descrições" de `templates/plan.md`:
     - entradas e saídas;
     - ordem dos passos;
     - tempos (por tick, por quadro ou relógio de parede);
     - limites e casos de erro;
     - números com fonte.
   - **Escreva 2 ou 3 exemplos de entrada e resultado esperado** usando só a descrição. Se não conseguir chegar ao valor, a descrição não basta. Nos casos delicados (fórmulas, bytes de pacote, visual), peça os exemplos à central.
   - Se tudo estiver descrito, siga.
   - Se faltar algo, **pare**: entregue ao dono as perguntas prontas para a central, registre-as em "Bloqueios" no `docs/STATUS.md` e não escreva a spec ainda. O código nunca nasce sem a descrição. A checagem `docs` recusa um plano aprovado que ainda tenha "Perguntas abertas para a central".
4. **Branch.** Rode `git switch main` e `git pull --ff-only`. Depois, `git switch -c fatia/NNNN-nome`. A fatia N usa o número N com quatro dígitos; o nome é curto, em kebab-case.
5. **Spec.** Crie `specs/NNNN-nome/spec.md` a partir de `templates/spec.md`, com `status: rascunho` e o `marco`. Os critérios de aceitação são verificáveis: cada um é provado por um teste automático ou por uma verificação manual descrita. Preencha "Paridade" (o nível P0 a P3 que a fatia toca, ou "não se aplica"). Escreva "Como o dono testa" com passos que ele consiga seguir sozinho. Se a fatia mudar o que aparece na tela, leia `docs/VISUAL.md` e preencha a seção "Prova visual"; se não mudar, escreva "não se aplica".
6. **Plano.** Crie `plan.md` a partir de `templates/plan.md`. Preencha com cuidado a "Visão de destino" e as "Simplificações provisórias" (ver "interface pensa no destino, implementação no agora" em `docs/CONVENTIONS.md`). Liste bibliotecas novas, ADRs necessários e mudanças nos formatos da engine ou no contrato de rede. **Preencha "Fontes da central usadas"** com cada spec, achado e documento do OpenMU, e a base de commits, e **"Suficiência das descrições"** com a checklist e os exemplos do passo 3; a checagem `docs` exige as duas seções.
7. **Checagem.** Rode `py scripts/checks/run.py docs terms`.
8. **Apresente ao dono**, em português simples:
   - o que a fatia entrega e como testar;
   - os critérios de aceitação em linguagem simples;
   - o que fica de fora;
   - as propostas aceitas que ainda faltam fazer: as que entram nesta fatia, as que ficam para depois (com o prazo) e as que precisam da decisão do dono;
   - as fontes da central que sustentam a fatia, e se cada descrição passou na checklist de suficiência;
   - o que precisa da decisão do dono (bibliotecas novas, ADRs, formatos da engine, contrato de rede);
   - que, ao aprovar, a fatia passa para "Agora" no ROADMAP.

   Pergunte se o dono aprova.
9. **Só depois de um "sim" explícito:**
   - mude o status da spec para `aprovada` e preencha `aprovada-em`;
   - no `docs/ROADMAP.md`, ponha a fatia em "Agora", com o link da spec, e a anterior em "Concluídas", se ainda não estiver lá. A aprovação da spec vale para essa mudança; qualquer outra mudança no ROADMAP continua precisando de aprovação própria;
   - atualize o STATUS (fase `em-andamento`, `spec-atual: NNNN`, `branch`, "Agora", "Próxima ação" e uma linha no "Histórico": spec aprovada);
   - commit `docs(NNNN): plan slice N` e `git push -u origin fatia/NNNN-nome`.

Se o dono pedir mudanças, ajuste a spec e o plano e volte ao passo 8.

## Nunca

- Começar a implementar.
- Escrever a spec de um comportamento do original sem a descrição dele na central.
- Mudar o ROADMAP ou a VISION sem a aprovação do dono (pôr a fatia aprovada em "Agora" já está coberto pela aprovação da spec).
