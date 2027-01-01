---
id: 0058
titulo: A grade do chão do cache e a versão 3 da conversão
status: aceita
data: 2026-12-30
substitui:
substituida-por:
---

# ADR 0058: A grade do chão do cache e a versão 3 da conversão

## Contexto

A fatia 10 ([spec](../../specs/0010-chao-em-3d/spec.md)) desenha o chão de Lorencia em 3D. Para isso, cada célula do mapa precisa de duas texturas e da mistura entre elas, e o jogo nunca abre um arquivo original (INV-08).

O cache já guarda as alturas ([ADR 0052](0052-grade-de-alturas-e-valores-novos-do-indice.md)) e os atributos ([ADR 0054](0054-grade-de-celulas-e-resultado-novo-do-indice.md)), cada um na grade dele, mas nada do chão. O índice só conhece quatro resultados: modelo, textura, altura e células.

O dono aprovou esta decisão junto com a [spec da fatia 10](../../specs/0010-chao-em-3d/spec.md#decisões-desta-fatia) (decisão 8), em 2026-12-27: "Aprovo a spec".

## Decisão

1. **Um formato novo da engine, a grade do chão (`.nxtiles`), versão 1,** um arquivo para cada mapa. O `Engine/Assets` a escreve e a lê (`TileField.hpp`: `WriteTileField`, `ParseTileField` e `ParseTileFieldOrigin`), com as regras comuns do [ADR 0044](0044-formatos-do-cache-e-bibliotecas-do-importador.md):
   - **o cabeçalho, 52 bytes,** igual ao das outras duas grades: a marca `NXTILES` e o byte `1A`, a versão do formato, um campo reservado, a versão da conversão, o SHA-256 da fonte, as colunas e as linhas, cada uma de 1 a 4.096;
   - **três partes, uma depois da outra,** cada uma com 1 byte por célula, linha por linha a partir de y = 0:

   | Parte | O que o número diz |
   |---|---|
   | a camada de baixo | qual é o desenho de baixo da célula |
   | a camada de cima | qual é o desenho de cima; 255 = nenhum |
   | a mistura | quanto o de cima cobre no **canto** (x, y) da célula (x, y): 0 = só o de baixo, 255 = só o de cima |

   O byte a byte e as recusas estão na página do módulo [assets](../modules/assets.md#a-grade-do-chão-nxtiles-versão-1).
2. **A grade não tem nada do MU (INV-03).** Ela não sabe que imagem é um número, que tamanho tem uma célula, nem quais células andam como água. Por isso, ela aceita qualquer número de 0 a 255 em cada parte, também o 255 na camada de baixo. Quem confere o que o mapa original pode ter é o `muimport`, e quem dá o significado é o jogo.
3. **Nada é pedido de memória antes de o arquivo inteiro estar conferido.** A leitura confere os lados antes de fazer a conta do tamanho, depois as três partes e os bytes que sobram, e só então copia as três (INV-12).
4. **Um valor novo no índice (`cache.nxindex`), o resultado `5`, "chão" (`CacheResultKind::TileField`),** de uma entrada convertida numa grade do chão. As regras de antes valem para ele. Um valor acima dele continua recusado, com o motivo.
5. **A versão do formato do índice continua `1`,** porque a disposição dos bytes não muda. Os índices das fatias 3, 7 e 8 continuam sendo lidos iguais, byte a byte.
6. **A versão da conversão do `muimport` passa a 3.** O motivo não é a grade nova: os arquivos do chão nunca entraram no índice, então não há entrada velha para refazer. É o aviso corrigido de um arquivo de atributos que o jogo nunca abre ([P-0064](../PROPOSALS.md)). O índice guarda o texto dos avisos, e um arquivo sem mudança ficaria com o texto velho. O cache inteiro é refeito uma vez.

Os ADRs 0044, 0052 e 0054 continuam valendo. Este acrescenta o formato e o valor do índice, e aplica as regras deles.

## Consequências

- **Melhor:** o jogo lê o chão pronto, sem conhecer o arquivo original nem a cifra dele.
- **Melhor:** a regra de qual textura fica embaixo, a lista das texturas e a água ficam no jogo. Mudar uma delas não pede outra importação, e outro jogo pode usar a mesma grade com até 255 desenhos.
- **Melhor:** a grade é pequena. Uma de 256 × 256, o tamanho de um mapa do MU, ocupa 196.660 bytes, e as 49 da pasta de arquivos reais vão somar cerca de 9,2 MiB.
- **Pior:** um Nexum de antes da fatia 10 recusa um índice que tenha o valor novo, pelo resultado desconhecido, e não pela versão do formato, que é a mesma. O motivo diz o valor, e o dev usa o Nexum novo.
- **Pior:** a primeira importação com a versão 3 refaz tudo e leva alguns minutos. Os modelos, as texturas, as alturas e os atributos saem iguais, só com a versão nova no cabeçalho.
- **Exigido:** o formato tem um teste com os bytes fixos de um exemplo pequeno (3 × 2 células, 70 bytes), conferidos por uma conta à parte em Python, uma recusa com o motivo exato para cada caso, o arquivo cortado em cada byte, e o alvo de fuzzing `nexum_assets_tile_field`. O valor novo do índice tem sementes no alvo `nexum_assets_cache_index`.
- **Exigido:** quem lê o índice cobre o resultado novo. A lista dos modelos do visualizador e a dos mapas da ferramenta continuam só com o que é delas, e a importação confere a origem de uma grade pelo cabeçalho dela (`ParseTileFieldOrigin`) antes de reaproveitá-la.

## Alternativas consideradas

- **Três grades de células (`.nxcells`), sem formato novo:** o arquivo do chão é um só, e o índice liga cada arquivo de origem a um resultado só. As três também poderiam ficar de versões diferentes numa importação parada no meio.
- **Um formato do mapa inteiro, com as alturas, os atributos e o chão juntos:** pediria outra versão a cada parte nova, como os objetos e as luzes das próximas fatias. Uma grade para cada parte continua sendo a escolha do ADR 0052.
- **As escolhas já prontas para o desenho** (qual textura fica embaixo, quais células andam): a regra é do MU, e o cache passaria a guardá-la. Uma correção nela pediria outra importação.
- **Recusar um desenho fora da lista do jogo:** a engine teria de conhecer a lista. O `muimport` avisa, como o plano da fatia pede.
- **Dois bytes por desenho, ou a mistura em `float`:** o arquivo ficaria bem maior, sem nenhuma informação a mais do que a do original.
- **A versão 2 do formato do índice:** a disposição dos bytes não muda. Subir a versão faria o Nexum recusar todo cache feito antes, ou ler duas versões iguais.
- **A versão 2 da conversão mantida:** o índice continuaria com o aviso errado nos arquivos que não mudaram.
