---
id: 0038
titulo: Convenções do mundo e do código, com a mão direita e a ordem de Euler
status: aceita
data: 2026-12-01
substitui: 0019
substituida-por:
---

# ADR 0038: Convenções do mundo e do código, com a mão direita e a ordem de Euler

Fonte: [D-19 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-19--convenções). Substitui o [ADR 0019](0019-convencoes.md): só mudam a lateralidade, que era uma lacuna, e os ângulos de Euler.

## Contexto

Eixos, unidades e ângulos errados espelham ou distorcem o mundo, e esses erros são caros de achar depois. Nomes de namespace precisam deixar a linha vermelha visível.

O ADR 0019 deixava a lateralidade para o M1. A central a descobriu, junto com a ordem dos ângulos de Euler. Ela também descobriu que os ângulos originais são usados no giro da cabeça, então guardar só os quaternions perderia um dado necessário.

## Decisão

| Tema | Convenção |
|---|---|
| Eixos do mundo | X e Y no chão, **Z para cima** |
| Lateralidade | **mão direita**. Sem rotação, a frente dos modelos normalmente é −Y e a direita é −X. A exceção conhecida são os boids, que voam para +X local. Conferir no M1 com uma cena importada |
| Unidades | as do MU: **100 unidades = 1 célula** |
| Ângulos | graus nos dados e nas ferramentas; radianos no código. Nos arquivos dos modelos originais, os ângulos de Euler estão em radianos |
| Ordem de Euler | **`Rz × Ry × Rx`**. O importador cria os quaternions **e** guarda os ângulos de Euler, usados no giro da cabeça |
| Espaço de recorte e texturas | as convenções do SDL GPU; textura com origem no canto superior esquerdo |
| Tempo | simulação em ticks inteiros; relógio de parede em segundos (`double`) |
| Namespaces | `nexum::` na engine; `nexum::gridrpg` no kit; `mu::` no módulo MU |
| Identificadores | tipos fortes (`EntityId`, `ServerObjectId`, `MapEpoch`), nunca `int` cru |
| Texto | UTF-8 em tudo; conversão só na borda com o sistema operacional |
| Caminhos | sempre pelo VFS, com barra normal |

## Consequências

- A checagem `terms` procura o namespace `mu` dentro de `Engine/` e `Kit/` (INV-03).
- Os detalhes de estilo do código ficam em [CONVENTIONS.md](../CONVENTIONS.md).
- A lateralidade vem de um fato que a central leu no código, e não de uma medição no Nexum. Se a cena do M1 mostrar outra coisa, a IA para, avisa o dono e leva a diferença à central.
- O formato de modelo da engine guarda os ângulos de Euler além dos quaternions.

## Alternativas consideradas

- **Metros como unidade e Y para cima:** exigiria converter tudo o que vem do original, e cada conversão é uma chance de erro de escala.
- **Guardar só os quaternions, como no ADR 0019:** perderia os ângulos usados no giro da cabeça.
