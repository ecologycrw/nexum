# Módulo: Kit, Light

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A grade de luz de um mapa: uma cor para cada canto das células, que o chão, os personagens e os objetos dividem. O jogo dá a luz de cada canto e, se quiser, uma regra para as encostas, que diz quanto dessa luz cada canto guarda conforme o lado para onde o chão se inclina.

Ela **não** sabe onde fica o sol, de que imagem a luz veio nem que opções o jogador tem: tudo isso chega do jogo, como dados. Também não desenha nem lê arquivos.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_gridrpg` (`Nexum::GridRpg`) | Kit | biblioteca do kit; esta área fica em `Nexum/GridRpg/Light` |

Cabeçalho público: `Kit/GridRpg/Public/Nexum/GridRpg/Light/LightGrid.hpp`. Das áreas do kit, usa só a [Grid](kit-grid.md) (o `Kit/GridRpg/areas.txt`), pelas alturas de que sai a inclinação. O kit usa só o [Core](core.md).

## Conceitos

**A ordem da luz até a tela,** sempre a mesma:

1. **a base:** a luz que o jogo deu, vezes a parte que a encosta guarda. Ela nunca passa da luz que o jogo deu;
2. **a soma das luzes do quadro,** como a de uma tocha, numa cópia da base. O que passa da luz inteira fica guardado, porque uma luz escura ainda pode tirar uma parte;
3. **o corte** ao que a tela mostra, e só depois a perda da fração.

- **A unidade** é o nível de uma imagem de 8 bits: 0 é escuro, e 255 (`kWholeLight`) é a luz inteira, o 1 das specs.
- **`SlopeRule`:** a regra das encostas, com os números do jogo, conferidos por ele na compilação com o `IsComplete`. São dois: a direção do chão ao sol, cujo tamanho também conta, e o que todo canto tem, seja qual for a inclinação.
- **`SlopeFactorAt`:** a parte da luz que um canto guarda, de 0 a 1. É a direção para cima da encosta, com tamanho 1, vezes a direção do sol, mais a soma, com o corte. **A encosta do canto (x, y) é o triângulo plano dos outros três cantos da célula dele:** (x + 1, y), (x + 1, y + 1) e (x, y + 1). A altura do próprio canto não conta. As alturas são as que vieram com a grade, também ao lado de uma célula especial, e os cantos que faltam na última coluna e na última linha seguem a regra das alturas do jogo ([Kit: Grid](kit-grid.md#as-alturas-do-chão)).
- **`LightGrid`:** a base de cada canto. O `FromColors` recusa, com o motivo, outra quantidade de luzes. O `UseSlopes` troca a regra das encostas, ou a tira, e refaz a base a partir da luz que o jogo deu: nada é lido de novo, e uma regra nunca se soma à anterior. O `Base` dá a base de todos os cantos, que um quadro copia antes de somar as luzes dele, e o `BaseAt`, a de um canto.
- **`CornerColor`:** a cor de um canto na tela, a partir da luz dele com tudo já somado. São 4 bytes, com o alfa sempre 255. Uma luz que não é um número é escura.

**Por que a unidade é o nível, e a conta é em `double` guardada em `float`:** a fração se perde no fim, então uma conta que dá 152,99999 no lugar de 153 mudaria a cor em 1 nível. Em níveis, a luz de uma imagem sem encosta é um número inteiro e fica exata. Com encosta, o resultado é arredondado uma vez, de `double` para `float`, e a diferença entre os sistemas, que está na última casa do `double`, some ali. Um teste confere cada um dos 256 níveis, e a sabotagem que muda o fator em 0,000000000001, para cima e para baixo, não muda nenhuma cor dos testes.

## Como usar

```cpp
constexpr SlopeRule kSun{.toSun = {-0.4, 0.2, 0.7}, .added = 0.1};
static_assert(kSun.IsComplete());

auto light = LightGrid::FromColors(heights, std::move(colors), kSun);
if (!light) {
    return tl::unexpected(light.error());
}
light->UseSlopes(heights, std::nullopt); // as encostas deixam de mudar a luz

// Para a placa de vídeo, 4 bytes por canto:
std::ranges::transform(light->Base(), bytes.begin(), CornerColor);
```

O exemplo completo é o "outro jogo" dos testes de arquitetura (`tests/architecture/OtherGame`), com o sol no oeste. Os números do MU e as duas opções dele estão na [MU: Ground](mu-ground.md).

## Fontes da central

A conta segue a spec do chão (`docs/specs/formatos/chao-do-mapa-map.md`, §6.2 a §6.4, base `c405ae907`), a spec de luz (`docs/specs/render/luz-e-materiais-dos-modelos.md`, §3) e a [spec de referência, I.5 e IV.7.6](../referencia/especificacao-engine-propria-caminho-b.md): o triângulo da encosta, o corte do fator, os valores acima de 1 guardados até o fim e o truncamento em 8 bits. Os números não estão aqui: eles são do módulo MU.

## Invariantes relevantes

- **INV-03:** o sol, a soma e a luz de cada canto vêm do jogo, e nenhum tem um valor padrão que sirva.
- **INV-04:** a base só muda quando o jogo pede outra regra. Um quadro soma as luzes dele numa cópia.
- **INV-12:** a quantidade de luzes é conferida antes de a grade existir. Um canto de fora da grade não tem luz, e uma luz com qualquer número tem uma cor.
- **INV-13:** só criar a grade pede memória. Trocar a regra e dar a cor de um canto não pedem.

## Testes

Todos com números só dos testes. No `nexum_gridrpg_tests`:

- **`LightGridTest.cpp`:** a parte de cada inclinação, com triângulos de lados 3, 4 e 5, de contas à mão; os dois cortes; o triângulo certo; os cantos que faltam; a célula especial; cada um dos 256 níveis, sem encosta e com ela; um caso em que cortar antes da soma daria outra cor; a troca da regra, de ida e volta; e a recusa, com o motivo;
- **`HeightGridTest.cpp`:** a altura própria de um canto (`OwnCornerHeight`), que a encosta usa.

O `LightGridAllocationTest.cpp` (`nexum_gridrpg_allocation_tests`) mede a memória. Em `tests/architecture/OtherGame/OtherGameTest.cpp` (`other_game_tests`), a luz de outro jogo, com um valor esperado que cada número do MU mudaria. Os exemplos da central ficam nos testes da [MU: Ground](mu-ground.md#testes).

## Itens provisórios

Nenhum. As luzes do quadro (as tochas e as magias) e a leitura da grade pelos modelos ainda não existem: chegam numa fatia seguinte do M3 ([ROADMAP](../ROADMAP.md)), e o lugar delas é a cópia da base.
