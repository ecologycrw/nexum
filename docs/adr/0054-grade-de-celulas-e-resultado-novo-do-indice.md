---
id: 0054
titulo: A grade de células do cache e o resultado "células" no índice, sem mudar a versão da conversão
status: aceita
data: 2026-12-23
substitui:
substituida-por:
---

# ADR 0054: A grade de células do cache e o resultado "células" no índice, sem mudar a versão da conversão

## Contexto

A fatia 8 ([spec](../../specs/0008-mapa-em-2d/spec.md)) mostra o mapa visto de cima. Para isso, o `muimport` passa a ler os atributos de cada célula dos mapas e a guardá-los no cache, porque o jogo nunca abre um arquivo original (INV-08).

Os formatos do cache são o modelo, a textura e o índice ([ADR 0044](0044-formatos-do-cache-e-bibliotecas-do-importador.md)) e a grade de alturas ([ADR 0052](0052-grade-de-alturas-e-valores-novos-do-indice.md)). Nenhum deles guarda um número pequeno por célula, e o índice só conhece três resultados: modelo, textura e altura.

O dono aprovou esta decisão junto com a spec da fatia 8 (decisão 3), em 2026-12-23: "Aprovo a spec (Recomendado)".

## Decisão

1. **Um formato novo da engine, a grade de células (`.nxcells`), versão 1,** escrito e lido pelo `Engine/Assets` (`CellField.hpp`: `WriteCellField`, `ParseCellField` e `ParseCellFieldOrigin`), com as regras comuns do ADR 0044:
   - **o cabeçalho, 52 bytes,** do mesmo tipo do da grade de alturas: a marca `NXCELLS` e o byte `1A`, a versão do formato, um campo reservado, a versão da conversão, o SHA-256 da fonte, as colunas e as linhas, cada uma de 1 a 4.096;
   - **as células:** um número de 0 a 255 por célula, linha por linha. A célula (x, y) fica no índice y × colunas + x.

   O byte a byte e as recusas estão na página do módulo [assets](../modules/assets.md#a-grade-de-células-nxcells-versão-1).
2. **A grade não tem nada do MU (INV-03).** Ela não sabe o que cada número significa: quem dá o significado é o jogo.
3. **Um valor novo no índice (`cache.nxindex`), o resultado `4`, "células" (`CacheResultKind::CellField`),** de uma entrada convertida numa grade de células. As regras de antes valem para ele: só uma entrada convertida tem resultado, e sempre tem. Um valor acima dele continua recusado, com o motivo.
4. **A versão do formato do índice continua `1`,** porque a disposição dos bytes não muda. Um índice feito antes da fatia 8 continua sendo lido igual, byte a byte.
5. **A versão da conversão do `muimport` continua `2`.** Pela regra das duas versões do ADR 0044, ela só sobe quando a mesma fonte passa a dar outro resultado. Os arquivos de atributos nunca entraram no índice, porque não eram abertos, então não há entrada velha para refazer.

Os ADRs 0044 e 0052 continuam valendo. Este acrescenta o formato e o valor do índice, e aplica as regras deles.

## Consequências

- **Melhor:** a próxima importação acrescenta os mapas novos e reaproveita o resto do cache, sem refazer tudo como na fatia 7.
- **Melhor:** a grade é pequena. Uma de 256 × 256, o tamanho de um mapa do MU, ocupa 65.588 bytes, e as 59 da pasta de arquivos reais somam cerca de 3,7 MiB.
- **Melhor:** a engine continua sem saber o que é um atributo, e outro jogo pode usar a mesma grade com outros significados.
- **Pior:** um Nexum de antes da fatia 8 recusa um índice que tenha o valor novo, pelo resultado desconhecido, e não pela versão do formato, que é a mesma. O dev usa o Nexum novo.
- **Exigido:** o formato tem um teste com os bytes fixos de um exemplo pequeno (3 × 2 células, 58 bytes), conferidos por uma conta à parte em Python, e o alvo de fuzzing `nexum_assets_cell_field`. O valor novo do índice tem sementes no alvo `nexum_assets_cache_index`.
- **Exigido:** quem lê o índice cobre o resultado novo. A lista dos modelos do visualizador continua só com os modelos, e a importação confere a origem de uma grade pelo cabeçalho dela (`ParseCellFieldOrigin`) antes de reaproveitá-la.

## Alternativas consideradas

- **A grade de alturas com os atributos no lugar das alturas:** cada célula ocuparia 4 bytes no lugar de 1, e o índice chamaria de altura o que não é.
- **A versão 2 do formato do índice:** a disposição dos bytes não muda. Subir a versão faria o Nexum recusar todo cache feito antes, ou ler duas versões iguais.
- **A versão 3 da conversão:** refaria todos os modelos, as texturas e as alturas, que ficariam iguais, só com outro número no cabeçalho.
