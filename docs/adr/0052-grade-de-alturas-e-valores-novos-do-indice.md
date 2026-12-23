---
id: 0052
titulo: A grade de alturas do cache, dois valores novos no índice e a versão 2 da conversão
status: aceita
data: 2026-12-20
substitui:
substituida-por:
---

# ADR 0052: A grade de alturas do cache, dois valores novos no índice e a versão 2 da conversão

## Contexto

A fatia 7 ([spec](../../specs/0007-fim-do-m1/spec.md)) fecha o M1. O `muimport` passa a converter as alturas dos 48 mapas, a conferir as tabelas de dados contra os perfis da central e a identificar cada som e cada música pelo conteúdo, sem converter nem copiar nada deles ([ADR 0042](0042-conversao-offline-pelo-dev.md)).

O [ADR 0044](0044-formatos-do-cache-e-bibliotecas-do-importador.md) definiu os três formatos do cache (o modelo, a textura e o índice), as regras comuns a eles e as duas versões, a do formato e a da conversão. Nenhum dos três guarda alturas. O índice só conhece quatro situações (convertido, outro conteúdo, recusado por uma regra e falhou) e dois resultados (modelo e textura). A [D-08 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md#d-08--assets-conversão-offline-para-formatos-próprios) põe as alturas no formato do mapa, junto das camadas do chão, dos atributos, dos objetos e da luz, mas só o M3, o mundo em 3D, vai saber o que mais o mapa guarda.

Três coisas pedem uma escolha agora:

- **onde ficam as alturas convertidas,** que o jogo só vai usar a partir da parte 2 do M2 e do M3;
- **como o índice registra um arquivo que foi lido e conferido, mas não gravado no cache,** como as tabelas e os áudios desta fatia;
- **como a primeira importação depois desta fatia refaz as tabelas,** que a versão 1 da conversão deixou como "outro conteúdo" e que continuam com a mesma fonte.

O dono aprovou esta decisão junto com a spec da fatia 7 (decisão 1), em 2026-12-20: "Aprovo a spec da fatia 7, com a opção A do fuzzing".

## Decisão

1. **Um quarto formato da engine, a grade de alturas (`.nxheight`), versão 1,** escrito e lido pelo `Engine/Assets` (`HeightField.hpp`: `WriteHeightField`, `ParseHeightField` e `ParseHeightFieldOrigin`), com as regras comuns do ADR 0044. O byte a byte está no [plano da fatia 7](../../specs/0007-fim-do-m1/plan.md#a-grade-de-alturas-nxheight-versão-1) e, a partir do fim dela, na página do módulo [assets](../modules/assets.md):
   - **o cabeçalho, 52 bytes (`kHeightFieldHeaderSize`),** do mesmo tipo do cabeçalho do modelo: a marca `NXHEIGH` e o byte `1A`, a versão do formato, um campo reservado, a versão da conversão e o SHA-256 da fonte, seguidos das colunas e das linhas, cada uma de 1 a 4.096 (`kLargestHeightFieldSide`). O cabeçalho sozinho dá a origem da grade, como no modelo e na textura;
   - **as alturas:** um `float` de 32 bits por célula, sempre finito, linha por linha. A célula (x, y) fica no índice y × colunas + x. Uma grade de 256 × 256, o tamanho de um mapa do MU, ocupa 262.196 bytes;
   - **as recusas,** cada uma com o motivo exato e o lugar: menos bytes que o cabeçalho, a marca, a versão do formato, o reservado, um lado fora de 1 a 4.096, as alturas que faltam, os bytes que sobram e uma altura que não é um número finito. A conta do tamanho é feita antes de pedir memória (INV-12), e a escrita recusa as mesmas coisas. O alvo de fuzzing `nexum_assets_height_field` lê quaisquer bytes e grava de novo cada grade aceita, que tem de voltar igual.
2. **A grade não sabe nada do MU (INV-03).** Ela não sabe de onde vieram as alturas, nem o fator de cada mapa, nem a altura especial, nem o tamanho de uma célula: quem dá o significado é o jogo. As regras do MU (qual arquivo é aberto, o modo de 8 ou 24 bits pela pasta e o fator) ficam no `muimport`, com as fontes da central no plano da fatia 7. O nome no cache, `heights/<caminho>.nxheight`, fica em `Mu/Assets`, para o jogo do M3 pedir o mesmo nome que o `muimport` grava. Cada arquivo de altura vira uma grade no cache, e o formato do mapa inteiro, quando o M3 o criar, vai apontar para ela.
3. **Dois valores novos no índice (`cache.nxindex`), na mesma versão 1 do formato** (`CacheIndex.hpp`):
   - **a situação `5`, "conferido" (`CacheOutcome::Checked`):** o arquivo foi lido e conferido, e só a entrada dele fica no cache, com as contagens e as mensagens para o relatório. Como toda situação que não é "convertido", ela não tem resultado. Serve às tabelas e aos áudios;
   - **o resultado `3`, "altura" (`CacheResultKind::HeightField`),** de uma entrada convertida numa grade de alturas.

   A disposição dos bytes não muda, então a versão do formato continua `1`, pela regra das duas versões do ADR 0044 (item 4), e um índice feito antes desta fatia continua sendo lido igual. Um valor acima desses continua recusado, com o motivo.
4. **A versão da conversão do `muimport` passa a 2** (`Convert/ConversionVersion.hpp`), junto com as alturas na importação. Pela mesma regra do ADR 0044, ela sobe porque a mesma fonte passa a dar outro resultado: uma tabela que a versão 1 deixou como "outro conteúdo" passa a ser "conferido". Sem a mudança, a importação reaproveitaria a entrada antiga, que tem o mesmo SHA-256. Com ela, a primeira importação depois desta fatia refaz tudo uma vez, e os modelos e as texturas ficam iguais, só com a versão nova no cabeçalho.

O ADR 0044 continua valendo para os três formatos dele e para as regras comuns. Este ADR acrescenta o quarto formato e os dois valores do índice, e aplica a regra das duas versões.

## Consequências

- **Melhor:** a engine ganha a grade sem nenhuma regra do MU, e o jogo lê as alturas já prontas, sem refazer a conta do modo nem a do fator de cada mapa.
- **Melhor:** o formato do mapa continua livre para o M3, que vai saber o que mais ele guarda. A grade entra nele por referência, sem mudar.
- **Melhor:** a grade tem uma só forma de ser gravada, então o fuzzing confere que ler e gravar de novo não muda nada, e duas importações dão a mesma grade, byte a byte.
- **Melhor:** um cache feito antes desta fatia continua sendo lido, e o relatório do `muimport` registra as tabelas e os áudios conferidos sem gravar nada deles no cache (ADR 0042).
- **Pior:** a grade ocupa mais que a fonte, porque cada altura de 8 bits vira 4 bytes. As 48 grades somam cerca de 12 MiB no cache (48 × 262.196 bytes).
- **Pior:** um Nexum de antes desta fatia recusa um índice que tenha os valores novos, pela situação ou pelo resultado desconhecido, e não pela versão do formato, que é a mesma. O motivo diz o valor desconhecido, e o dev importa de novo com o Nexum novo.
- **Pior:** a primeira importação depois desta fatia refaz tudo uma vez e leva alguns minutos, como na fatia 3.
- **Exigido:** a grade tem um teste com os bytes fixos de um exemplo pequeno, iguais nos 3 sistemas e conferidos por uma conta à parte em Python: a grade de 3 × 2 ocupa 76 bytes. Cada recusa tem um teste com o motivo exato, e os valores novos do índice têm sementes no alvo `nexum_assets_cache_index`.
- **Exigido:** antes de reaproveitar uma entrada convertida com o resultado "altura", a importação confere a origem da grade pelo cabeçalho dela (`ParseHeightFieldOrigin`), como já faz com os modelos e as texturas.
- **Exigido:** quem lê o índice cobre as situações e os resultados novos. A lista dos modelos do visualizador continua só com as entradas convertidas em modelo, e a linha das situações do relatório do `muimport` conta os conferidos.

## Alternativas consideradas

- **Um formato do mapa inteiro já agora,** com as alturas dentro: o M3 ainda não sabe o que mais o mapa vai guardar (as camadas do chão, os atributos, os objetos e a luz), e um formato fechado cedo demais pediria outra versão e outra importação.
- **As alturas como estão no original, em 8 ou 24 bits, com o fator no cabeçalho:** a engine teria de saber a regra de cada modo, que é do MU (INV-03). Com um `float` por célula, a conta fica toda no `muimport`.
- **A versão 2 do formato do índice:** a disposição dos bytes não muda. Subir a versão faria o Nexum recusar todo cache feito antes desta fatia, ou ler duas versões iguais.
- **As tabelas e os áudios como "outro conteúdo", ou como "convertido" sem resultado:** "outro conteúdo" diz que o arquivo não tem o que o nome diz, o contrário do que a conferência acha. E toda entrada convertida tem resultado, uma regra do índice que continua valendo.
- **A versão 1 da conversão mantida:** as tabelas que ela deixou como "outro conteúdo" seriam reaproveitadas com a entrada antiga, porque a fonte é a mesma, e nunca seriam conferidas.
