---
id: 0055
titulo: O comando de andar no contrato do servidor e a versão 2 da gravação
status: aceita
data: 2026-12-25
substitui:
substituida-por:
---

# ADR 0055: O comando de andar no contrato do servidor e a versão 2 da gravação

## Contexto

O [ADR 0035](0035-adaptador-de-servidor-gravacao-e-replay.md) pôs o jogo atrás de um contrato, o adaptador de servidor, com duas implementações: o OpenMU ao vivo e o replay de uma gravação `.mucap`. O item 5 dele deixou os comandos do jogador para quando o andar chegasse, como valores de tamanho fixo. Até lá, a [V.2.2](../referencia/especificacao-engine-propria-caminho-b.md#v22-gravação-e-replay) da spec de referência, que pede os comandos na gravação, ficou cumprida pela metade ([TD-0038](../TECH_DEBT.md)).

A fatia 9 ([spec](../../specs/0009-andar/spec.md)) traz o andar. O personagem anda na tela antes da resposta do servidor, então as mensagens do servidor já não bastam para repetir uma sessão: o replay precisa saber também o que o jogador mandou, e em que tick.

O dono aprovou esta decisão junto com a spec da fatia 9 (decisão 5), em 2026-12-25: "Só a versão 2 (Recomendado)" e "Aprovo a spec (Recomendado)".

## Decisão

1. **O contrato ganha o primeiro comando do jogador, o andar:** `Walk(comando, now)`, dado dentro do tick, depois dos eventos. A resposta diz se ele saiu.
2. **O comando é um valor neutro, de tamanho fixo:** a célula de origem e de 1 a 15 direções. Ele não sabe o que é um pacote. Um caminho que um pedido não consegue levar (sem passos, com passos demais, com um passo entre células que não são vizinhas ou com uma célula fora de 0 a 255) é recusado, com o motivo, antes de virar um comando.
3. **O servidor ao vivo** escreve o pacote do OpenMU, envia-o pela fila única da sessão (INV-09) e avisa o gravador do comando. O gravador recebe o valor neutro, e nunca os bytes que a sessão envia: a conta e a senha continuam sem chegar ao arquivo (INV-18).
4. **O replay** entrega os comandos da gravação no tick em que eles saíram, e o personagem os encena sem calcular o caminho. Uma ordem do jogador durante um replay não faz nada.
5. **O aviso do fim do tick** (`TickEnded`) diz quantos eventos e quantos comandos o tick teve, e como ficou a visão do mundo. Ele vem depois dos comandos e toma o lugar do `EventsApplied` do ADR 0035, que só contava os eventos e vinha antes deles. Um tick sem nada continua sem aviso.
6. **O `.mucap` passa para a versão 2:** o registro do tick ganha a contagem dos comandos, e um registro novo guarda cada comando, com o tempo, o tipo (só o `1`, andar), a origem e as direções. O byte a byte, a ordem dos registros e as recusas estão no [plano da fatia 9](../../specs/0009-andar/plan.md#o-mucap-versão-2). A impressão do estado continua na versão 1, porque a visão do mundo não muda.
7. **O Nexum lê só a versão 2.** Uma gravação da versão 1 é recusada, com o motivo, e a gravação de referência do repositório é refeita.

O ADR 0035 continua valendo. Este completa o item 5 dele e troca só o aviso do fim do tick, no item 1.

O pacote enviado ao servidor é o do OpenMU, sem mudança. O que o andar do personagem faz de diferente do original fica no ADR 0056.

## Consequências

- **Melhor:** o jogo manda andar sem saber se do outro lado há um servidor ou uma gravação, e um teste com um servidor em memória confere os comandos sem nenhum byte.
- **Melhor:** uma sessão com andar pode ser repetida sem servidor, também num computador que não tem a grade do mapa, porque o replay não calcula o caminho.
- **Melhor:** o ataque, no M5, é outro comando de tamanho fixo ao lado do andar, e outro valor no tipo do registro.
- **Pior:** as gravações da versão 1 deixam de abrir. Elas se refazem em cerca de 1 minuto, e as do repositório são poucas.
- **Pior:** a célula em que o replay mostra o personagem não é conferida. Ela depende da grade do mapa, que o computador da CI não tem; o replay confere, em cada tick, os eventos e os comandos.
- **Exigido:** os bytes de cada pedido são conferidos até o transporte, contra os vetores da central. Um teste confere que o comando passa igual por um servidor qualquer.
- **Exigido:** o fim da sessão continua a dar o aviso do último tick, sem mandar andar, ou os últimos eventos não são gravados nem conferidos.
- **Exigido:** o formato novo tem os bytes fixados num teste, cada recusa com o motivo exato e sementes no alvo de fuzzing `muonline_recording`.

## Alternativas consideradas

- **Ler as duas versões do `.mucap`:** manteria código e testes para gravações que se refazem em 1 minuto.
- **Gravar os bytes que o cliente envia:** o gravador passaria a ver o login, com a conta e a senha, e o replay teria de ler um pacote para saber o que o jogador mandou.
- **Gravar só as mensagens do servidor, como na versão 1:** o replay teria de adivinhar quando o personagem começou a andar, e um pedido que o servidor não respondeu sumiria da gravação.
- **Guardar o clique no lugar do comando:** o replay precisaria da grade do mapa e da busca, e uma mudança na busca mudaria o que uma gravação antiga mostra.
