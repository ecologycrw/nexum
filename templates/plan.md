# Plano da fatia N: Título

## Resumo para o dono

Em 2 ou 3 frases: como a fatia vai ser feita, sem jargão.

## Abordagem

Como a fatia vai ser construída, em passos lógicos.

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `nexum_core` | ... |

## Visão de destino

Como cada peça desta fatia vai ser na engine final, e por que o que é feito agora não fecha nenhuma porta.

## Simplificações provisórias

Tudo o que é feito de forma simples de propósito. Cada item vai para `docs/TECH_DEBT.md` com a fatia ou o marco de destino.

| Item provisório | Por que é provisório | Destino |
|---|---|---|

## Decisões e dependências

- Decisões que merecem um ADR novo.
- Bibliotecas externas novas (precisam da aprovação do dono).
- Mudanças nos formatos da engine ou no contrato de rede (precisam da aprovação do dono).

## Fontes da central usadas

Seção obrigatória (sala limpa). Para cada comportamento do original que a fatia reproduz: a spec ou o achado da central, a seção, e a base de commits que ela analisou. Inclua também os documentos e os XML do OpenMU usados. Se a fatia não reproduz nenhum comportamento do original, escreva "nenhuma: a fatia não implementa comportamento do MU".

| Comportamento | Fonte na central | Base |
|---|---|---|

## Suficiência das descrições

Seção obrigatória (sala limpa). Para cada comportamento da tabela acima, confira se a descrição diz tudo o que o código e os testes vão precisar. Um item que a descrição não diz vira uma pergunta para a central, e a spec só vai para a aprovação do dono sem perguntas abertas. Se a fatia não reproduz nenhum comportamento do original, escreva "não se aplica".

A linha "Camada" diz onde fica cada regra e cada número da descrição (INV-03). O que é do jogo fica no módulo do jogo. O que vai para a Engine ou para o Kit diz por que não é do jogo, e os números chegam pelo jogo, com um valor neutro na engine, como o `ClipRules` da fatia 4 ([P-0041](../docs/PROPOSALS.md)).

### Comportamento: nome

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | ... | ... |
| Ordem dos passos | ... | ... |
| Tempos (por tick, por quadro ou relógio de parede) | ... | ... |
| Limites e casos de erro | ... | ... |
| Números (tamanhos, offsets, tempos, códigos) | ... | ... |
| Camada (INV-03): onde fica cada regra e cada número | ... | ... |

Exemplos esperados, escritos só a partir da descrição (viram testes no `/implementar`):

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| ... | ... | calculado pela descrição, ou fornecido pela central |

Perguntas abertas para a central: nenhuma

## Riscos

- O que pode dar errado e como o plano reduz esse risco.
- **A interrupção:** para cada comando ou operação que grava ou lê arquivos ou uma sequência de dados, o que acontece se ela parar no meio (o programa fechado, o arquivo cortado, o disco cheio): o que fica gravado, o que a próxima rodada faz com isso, e o teste que prova ([P-0035](../docs/PROPOSALS.md)).
- **O servidor de verdade cedo:** numa fatia que envia ao servidor uma mensagem nova, ou a envia num momento novo, a tarefa que a cria a prova no OpenMU local, com o log dele lido, antes das tarefas que dependem dela. O servidor de teste ganha o que foi visto lá, inclusive a demora das respostas. O plano só promete "nenhum aviso" ou "nenhuma correção" para um caso já medido; para os outros, diz qual tarefa os mede ([P-0081](../docs/PROPOSALS.md)). Se a fatia não envia nada ao servidor: "não se aplica".

## Dados de fora (INV-12)

Cada dado que a fatia lê de fora: pacote, arquivo do cache ou do computador do dev, texto digitado. Um dado que vai para uma biblioteca de terceiros é conferido pelo Nexum antes ([P-0046](../docs/PROPOSALS.md)). Se a fatia não lê nada de fora: "nenhum". O nome de cada alvo vai entre crases: quando a spec fica `concluida`, a checagem `docs` confere que ele está num `nexum_add_fuzz_target(` de um `CMakeLists.txt`, e uma célula sem crases não cita alvo.

| Dado | Conferência do Nexum | Alvo de fuzzing |
|---|---|---|
| ... | o que é recusado, e onde | `nome_do_alvo` |

## Testes

Cada critério é provado onde ele diz que o efeito aparece (a janela, o arquivo gravado, o log, o pacote enviado), e a sabotagem muda o programa nesse caminho, nunca algo que o próprio teste também lê ([P-0045](../docs/PROPOSALS.md)). A etiqueta `[NNNN-CA-xx]` vai só nos testes dos programas (ou dos arquivos) que a coluna "Como é provado" cita para o critério, entre crases; um teste que só ajuda leva um comentário, sem a etiqueta ([P-0050](../docs/PROPOSALS.md)). Um critério provado à mão começa a coluna com "verificação manual": sem isso, a checagem `docs` cobra a etiqueta quando as tarefas dele terminam ([P-0082](../docs/PROPOSALS.md)).

| Critério | Como é provado | Onde o efeito é observado |
|---|---|---|
| CA-01 | teste automático em `...` | ... |

## Diagramas

Diagramas Mermaid, quando ajudarem a entender a fatia (ver `docs/CONVENTIONS.md`).
