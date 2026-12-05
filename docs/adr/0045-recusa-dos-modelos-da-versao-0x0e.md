---
id: 0045
titulo: A recusa dos modelos da versão 0x0E
status: aceita
data: 2026-12-01
substitui:
substituida-por:
---

# ADR 0045: A recusa dos modelos da versão 0x0E

## Contexto

A [IV.5 da spec](../referencia/especificacao-engine-propria-caminho-b.md#iv5-importador-muimport-tools) pede que o `muimport` leia os modelos (`.bmd`) nas versões `0x0A`, `0x0C` e `0x0E`. A [I.6](../referencia/especificacao-engine-propria-caminho-b.md#i6-modelos-e-animação) diz que a `0x0A` não tem cifra, a `0x0C` usa a cifra de mapa e a `0x0E` usa duas cifras de bloco.

A central descreveu as duas primeiras por inteiro, com exemplos. Da `0x0E`, faltam os detalhes de 6 das 8 cifras que ela pode usar. E nenhum dos 5.179 modelos medidos pela central usa essa versão: são 1.096 na `0x0A` e 4.083 na `0x0C` (fontes no [plano da fatia 3](../../specs/0003-importador/plan.md#fontes-da-central-usadas)).

Na sala limpa, um comportamento do original só entra a partir de uma descrição da central, nunca de um palpite ([ADR 0027](0027-central-de-conhecimento-e-sala-limpa.md)). Ler a `0x0E` pediria uma pergunta à central por uma versão que nenhum arquivo medido usa.

O dono aprovou esta decisão junto com a spec da [fatia 3](../../specs/0003-importador/spec.md) (decisão 1), em 2026-12-01.

## Decisão

1. **O `muimport` lê os modelos das versões `0x0A` e `0x0C` e recusa os da `0x0E`,** com uma mensagem própria, diferente da de uma versão desconhecida. A mensagem diz que a versão existe no original, que o Nexum ainda não a lê e cita este ADR.
2. **A recusa conta como falha** no relatório, e o comando termina com 1. Ela não conta como "recusado como no original", porque o original lê esses arquivos.
3. **É um desvio da IV.5.** Se um arquivo `0x0E` aparecer, o assunto volta para o dono: a pergunta das cifras que faltam vai para a central, a leitura entra numa fatia, e um ADR novo substitui este.

## Consequências

- **Melhor:** o leitor fica com as duas versões que a central descreveu por inteiro e que cobrem todos os modelos medidos. Nada é adivinhado.
- **Melhor:** um arquivo `0x0E` nunca é lido errado em silêncio. Ele aparece no relatório, com o arquivo e o motivo.
- **Pior:** uma instalação de outra versão do jogo, com modelos `0x0E`, não seria importada por inteiro até a fatia que ler essa versão.
- **Exigido:** um teste confere a recusa da `0x0E` com o motivo exato, separado do teste da versão desconhecida (CA-05 da fatia 3). A importação dos arquivos reais confere que nenhum modelo da instalação do dono usa a `0x0E` (CA-15).

## Alternativas consideradas

- **Ler a `0x0E` com as duas cifras já descritas:** um arquivo com uma das outras seis daria dados errados ou uma falha sem motivo claro.
- **Perguntar as seis cifras à central antes da fatia:** atrasaria a fatia por uma versão que nenhum arquivo medido usa.
- **Tratar a `0x0E` como "outro conteúdo" ou como uma versão desconhecida:** esconderia que o arquivo é um modelo que o original lê.
