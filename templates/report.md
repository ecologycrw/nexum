# Relatório da fatia N: Título

## Resumo para o dono

De 2 a 4 frases: o que foi entregue e o que dá para ver funcionando.

## Critérios de aceitação

| CA | Prova | Resultado |
|---|---|---|
| CA-01 | teste `NomeDoTeste` (etiqueta `[NNNN-CA-01]`) | passou |
| CA-02 | verificação manual: o que foi feito e o que se viu | confirmado |

## Paridade

O nível de paridade (P0 a P3) que a fatia tocou, o teste que o mede e o resultado. Se não tocou: "não se aplica".

## Prova visual

As imagens da cena de prova, os números medidos, o tempo de quadro e o que a IA e o revisor viram. Se a fatia não muda o que aparece na tela: "não se aplica".

## Desempenho

A linha `time: the whole run` do `MuClient` neste computador, no mesmo uso da fatia anterior, ao lado da linha dela. Uma piora de mais de 10% diz a causa, ou vai para a decisão do dono ([definição de pronto](../docs/WORKFLOW.md#definição-de-pronto), item 5, e [TD-0087](../docs/TECH_DEBT.md)). Se a fatia não muda o que o `MuClient` faz num quadro: "não se aplica".

## Sala limpa

Seção obrigatória. A checklist de sala limpa, conferida para as tarefas que implementaram comportamento do MU; o texto oficial de cada item fica no [WORKFLOW](../docs/WORKFLOW.md#sala-limpa). Se nenhuma implementou: "não se aplica: a fatia não implementa comportamento do MU".

- [ ] Escrito a partir de specs e achados da central, listados no `plan.md`, e não do código do MuMain.
- [ ] Nenhum código do MuMain aberto durante a escrita.
- [ ] Nenhum nome de variável, comentário ou estrutura copiado do MuMain.
- [ ] Constantes numéricas com a fonte citada numa spec.
- [ ] Código ou XML do OpenMU com o aviso da licença MIT.
- [ ] Nenhum asset do MuMain no commit.
- [ ] Lacunas levadas à central antes de implementar.

## O que você deve testar

Passo a passo numerado (`1.`, `2.`), em português simples, com os comandos prontos para copiar e o que você deve ver em cada passo.

### O ensaio do seu teste

Uma linha para cada passo numerado, só com o número dele na coluna "Passo", e uma para cada caso opcional dentro dele. A checagem `docs` recusa um passo sem a linha dele preenchida, nas fatias concluídas a partir da 10. O passo a passo só promete o que a coluna "O que foi visto" diz, com o mesmo programa do outro lado: o que só foi visto com o Nexum não vale para o cliente do MuMain, por exemplo. O que não foi rodado diz por quê, e o passo diz a você que aquilo ainda não foi testado ([P-0083](../docs/PROPOSALS.md)).

| Passo | Rodado antes? | O que foi visto, ou por que não foi rodado |
|---|---|---|
| 1 | sim | ... |
| 3, o caso opcional ... | não | ... |

## Desvios do plano

O que saiu diferente do `plan.md`, e por quê.

## Revisão

Achados do revisor e o que foi feito com cada um. A lista vem da seção "Revisão" do `tasks.md`, e o `/fechar` a move para cá.

## Travas alteradas e testes removidos

Seção obrigatória, com as duas listas, mesmo quando vazias.

- **Travas alteradas:** os arquivos de trava que mudaram nesta fatia e a aprovação do dono para cada mudança. Se nenhum: "nenhuma".
- **Testes removidos:** os testes apagados ou enfraquecidos e o motivo de cada um. Se nenhum: "nenhum".

## Itens provisórios

- **Criados:** os itens registrados em `docs/TECH_DEBT.md` nesta fatia. Se nenhum: "nenhum".
- **Resolvidos:** os itens que saíram de `docs/TECH_DEBT.md` nesta fatia, cada um com o que o resolveu. Os que só mudaram de destino também entram aqui, com o motivo. Se nenhum: "nenhum".

## Erros e lições

Erros que a IA cometeu nesta fatia (primeira ocorrência da escada em `docs/WORKFLOW.md`).

## Propostas geradas

IDs das propostas registradas em `docs/PROPOSALS.md` durante a fatia.
