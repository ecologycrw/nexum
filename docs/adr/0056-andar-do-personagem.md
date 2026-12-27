---
id: 0056
titulo: O que o andar do personagem faz de diferente do cliente original
status: aceita
data: 2026-12-25
substitui:
substituida-por:
---

# ADR 0056: O que o andar do personagem faz de diferente do cliente original

## Contexto

A fatia 9 ([spec](../../specs/0009-andar/spec.md)) traz o andar. O cliente procura o caminho, pede-o ao servidor em trechos de até 13 passos e já começa a andar, antes da resposta. O servidor confere cada pedido e manda: ele aceita, encurta ou corrige (INV-01).

A busca, os números e o tamanho do pedido são os do cliente original, descritos pela central ([fontes](../../specs/0009-andar/plan.md#fontes-da-central-usadas)). Em três pontos, o original faz algo que não serve ao Nexum:

- **ele para no fim do primeiro caminho.** Lá, o clique nunca passa da tela, a uns 10 passos. No mapa em 2D, dá para clicar bem mais longe;
- **ele aceita células que o servidor recusa.** Ele ignora alguns atributos que o servidor confere. O personagem anda até lá e é puxado de volta;
- **ele anda um passo a mais do que pede.** Num caminho longo, o pedido leva 13 passos, e o personagem anda 14. O servidor tolera a sobra.

O dono aprovou as escolhas abaixo junto com a spec da fatia 9 (decisões 3, 4 e 5), em 2026-12-25: "Aprovo a spec (Recomendado)".

## Decisão

1. **O personagem continua sozinho até a célula do clique.** No fim de um caminho que não chegou a ela, ele procura outro, da célula em que parou. Ele para quando chega ou quando a busca não o leva mais perto. A spec de referência já diz que continuar é uma escolha válida.
2. **O caminho usa a regra de células do servidor, a mais rígida das duas.** Só entram as células que ele aceita, as de valor 0 e 1. O resto da busca é o do original: os custos, a ordem das vizinhas, os limites e as duas tentativas.
3. **O personagem só anda o que foi pedido.** Um pedido tem até 13 passos, e o próximo só sai com o anterior terminado e respondido. O passo a mais do original não existe.

O pacote enviado ao servidor é o do OpenMU, sem mudança. O comando que o leva é o do [ADR 0055](0055-comandos-no-contrato-e-mucap-2.md).

## Consequências

- **Melhor:** um clique longe no mapa leva o personagem até o fim, sem clicar de novo a cada trecho.
- **Melhor:** o caminho desvia de uma célula que o servidor recusaria, em vez de o personagem ir e voltar. Onde as duas regras concordam, ele é o do original: na grade de Lorencia, a busca deu os mesmos pedidos das capturas da central.
- **Melhor:** a origem de cada pedido é a célula onde o servidor também está, ou a vizinha dela, que cabe na tolerância de 1,5 célula que ele dá a quem anda. A exceção é um clique no meio do caminho com o servidor atrasado ([TD-0084](../TECH_DEBT.md)).
- **Pior:** com um servidor lento, o personagem espera parado no fim de um trecho, até a resposta chegar e, se ela atrasou, até o servidor ter tido tempo de chegar também (T24 da fatia 9). O original seguiria, e o servidor poderia puxá-lo de volta.
- **Pior:** numa célula em que só o cliente original andaria, o caminho do Nexum é outro. É uma diferença de propósito na paridade P1.
- **Exigido:** os testes conferem que nenhum pedido passa de 13 passos nem pisa numa célula que o servidor recusa, e que cada um parte da célula do personagem.
- **Exigido:** a grade do mapa não muda no meio de uma ordem, porque o resto do caminho já foi procurado nela.

## Alternativas consideradas

- **Parar no fim do primeiro caminho, como o original:** obrigaria a clicar várias vezes num caminho longo.
- **Calcular com a regra do cliente e conferir com a do servidor,** como o plano da fatia 8 previa: o personagem pararia na frente de uma célula que só o cliente aceita, em vez de dar a volta.
- **Andar o passo a mais do original:** o personagem ficaria uma célula à frente do que pediu, e contaria com a tolerância do servidor em todo trecho longo.
