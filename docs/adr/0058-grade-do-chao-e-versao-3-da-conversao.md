---
id: 0058
titulo: A grade do chão do cache e a versão 3 da conversão
status: proposta
data: 2026-12-30
substitui:
substituida-por:
---

# ADR 0058: A grade do chão do cache e a versão 3 da conversão

> **Ainda em proposta.** O dono já aprovou a decisão, junto com a [spec da fatia 10](../../specs/0010-chao-em-3d/spec.md#decisões-desta-fatia) (decisão 8), em 2026-12-27. O formato nasce na T13 da fatia, que completa este texto e o passa para "aceita". O arquivo existe desde a T12 porque o [ADR 0059](0059-carga-num-modulo-proprio.md) ficou pronto antes, e a numeração dos ADRs não tem buracos.

## Contexto

O chão de um mapa em 3D pede, para cada célula, as duas texturas e a mistura entre elas. O cache ainda não guarda isso: as alturas têm a grade delas ([ADR 0052](0052-grade-de-alturas-e-valores-novos-do-indice.md)), e os atributos, a deles ([ADR 0054](0054-grade-de-celulas-e-resultado-novo-do-indice.md)).

## Decisão

O que foi aprovado, com o desenho no [plano da fatia](../../specs/0010-chao-em-3d/plan.md#o-chão-no-cache):

1. **Um formato novo da engine, a grade do chão (`.nxtiles`),** um arquivo para cada mapa, como as alturas e os atributos.
2. **Um valor novo no índice do cache,** o resultado "grade do chão", sem mudar o formato dele.
3. **A versão 3 da conversão:** o cache do dono é refeito inteiro uma vez.

## Consequências

A T13 as escreve, com o formato pronto.

## Alternativas consideradas

A T13 as escreve, com o formato pronto.
