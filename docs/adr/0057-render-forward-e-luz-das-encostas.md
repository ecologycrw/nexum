---
id: 0057
titulo: Render forward com passes fixos, o Classic com a luz das encostas à escolha e o Enhanced do MuMain como referência
status: aceita
data: 2026-12-27
substitui: 0030
substituida-por:
---

# ADR 0057: Render forward com passes fixos, o Classic com a luz das encostas à escolha e o Enhanced do MuMain como referência

Fonte: [D-09 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-09--render-forward-passes-fixos-classic-em-espaço-gama), [IV.7.6](../referencia/especificacao-engine-propria-caminho-b.md#iv76-luz-em-grade-kitlight), [IV.9.7](../referencia/especificacao-engine-propria-caminho-b.md#iv97-enhanced-look) e [IV.17](../referencia/especificacao-engine-propria-caminho-b.md#iv17-configuração-e-persistência), na versão do commit `3edf651cb` da central, e a §6 da spec do chão de lá (`docs/specs/formatos/chao-do-mapa-map.md`). Substitui o [ADR 0030](0030-render-forward-classic-e-enhanced.md): só entra a escolha da luz das encostas no Classic, e o resto da decisão continua igual.

## Contexto

O conteúdo do original é cheio de aditivos e transparências, e a iluminação é por vértice, a partir de uma grade, em espaço gama. A paridade visual exige respeitar isso.

O modo Enhanced não existe no cliente original: ele foi criado pelo MuMain. A spec o descreve a partir da doc oficial do MuMain como um pacote de 7 recursos, com valores em dados, ambientes por mapa e uma volta automática quando um passe não pode ser desenhado. No MuMain, o Classic desenha sem antialiasing.

**O que mudou em 2026-12-27.** A luz do chão é a imagem de luz do mapa, vezes um fator que depende da inclinação do terreno e do sol. A central descobriu, ao medir Lorencia, que há duas versões desse fator:

- **no código de 2021,** as encostas viradas para longe do sol ficam mais escuras: em Lorencia, 15.310 dos 65.536 cantos têm o fator menor que 1;
- **no MuMain de hoje,** a direção do terreno se soma a cada mapa carregado e nunca volta a zero. Quem entra em Lorencia já passou por dois mapas, e o fator chega a 1 em quase tudo: só 12 cantos escurecem, na borda. Uma foto do MuMain confirmou: na prática, ele mostra Lorencia sem sombra nas encostas.

O dono decidiu, na central, ter as duas, com o MuMain como padrão. O que o cliente original, sem o MuMain, mostra nas encostas ainda não foi comparado.

## Decisão

- **Forward rendering**, com uma **lista fixa de passes** por quadro. Sem render graph até que exista um motivo medido, por exemplo mais de 10 passes com dependências dinâmicas.
- **Dois modos de aparência:**
  - **Classic:** espaço gama, iluminação por vértice e grade de luz, materiais clássicos. É o modo da paridade P2.
  - **Enhanced:** tem como referência os 7 recursos do MuMain, sem compromisso de paridade (P3). São eles: filtragem de textura; iluminação aprimorada (luz por pixel nos modelos, contorno de luz e brilho nas armaduras de metal); luzes dinâmicas por pixel; luz do sol (mapa de sombra, nuvens e tom do céu, que precisa das luzes dinâmicas); light mood (a luz própria de cada mapa, mais escura, só no Enhanced); pós-processamento (bloom só nos efeitos aditivos, LUT de cor por mapa e AO); e antialiasing.
- **A luz das encostas no Classic é uma escolha do jogador,** na chave `video.classic_slope_light`:
  - `"mumain"`, o **padrão**: o fator é sempre 1, e as encostas ficam sem sombra;
  - `"source_2021"`: o fator é a conta do sol do código de 2021, e as encostas viradas para longe do sol ficam mais escuras;
  - sem a chave, vale o padrão. Um valor desconhecido também usa o padrão, com um aviso no log.
- **As regras das duas opções:**
  - a luz depende só do mapa de agora, e nunca dos que o jogador já visitou: a soma que o MuMain faz entre os mapas não é copiada;
  - a escolha vale para a grade de luz inteira, e não só para o desenho do chão, porque os personagens e os objetos leem a mesma grade;
  - trocar a opção refaz a luz fixa do mapa, sem carregar o mapa de novo e sem mexer nas luzes dinâmicas;
  - as cenas de paridade usam sempre `"mumain"`;
  - ela vale só no Classic, em todos os mapas. O Enhanced não foi investigado.
- **O Enhanced é feito em sala limpa:** a partir da descrição da spec, sem copiar nomes, chaves ou formatos do MuMain. As fórmulas e os valores entram numa spec de render da central antes do M14.
- **Os valores do Enhanced ficam em dados**, por mapa e por ambiente (externo, fechado, subaquático...), com a preferência do jogador por cima.
- **Cada recurso tem a sua própria chave**, inclusive o AO separado do bloom.
- **Volta automática por passe:** quando um passe opcional não pode ser desenhado, o jogo cai para uma versão mais simples sem perder geometria.
- **Materiais são pilhas de passes.** A engine oferece o mecanismo; o módulo MU decide qual pilha cada item ou nível usa.
- **Ordem de desenho:** opacos agrupados por pipeline e textura; transparentes na ordem em que foram enviados.
- **Skinning na GPU**, com uma paleta de ossos por personagem compartilhada por todas as partes.
- **Instancing** para objetos estáticos repetidos.
- **MSAA** de 2, 4 ou 8 amostras no Enhanced. No Classic, ele vem desligado por padrão, como no MuMain, e o jogador pode ligar.
- **A regra do desenho:** o desenho só lê o estado do mundo e escreve apenas em estruturas próprias do quadro. Uma checagem no build de desenvolvimento acusa qualquer escrita (INV-04).

## Consequências

- O guia visual define as cenas e as tolerâncias da paridade ([VISUAL.md](../VISUAL.md)). As cenas de paridade usam o Classic sem MSAA, nos dois programas, e, no Nexum, com a luz das encostas em `"mumain"`.
- Com `"mumain"`, sobra uma diferença conhecida em Lorencia: os 12 cantos da borda que o MuMain ainda escurece um pouco. A comparação de imagens os ignora.
- A imagem de luz do mapa vai para o cache sem o fator, que é calculado quando o mapa carrega.
- A conta do fator, com os números do sol, e os nomes das opções são do MU: ficam no módulo MU, e a Engine e o Kit não os conhecem (INV-03).
- A configuração do jogador só chega no M7. A fatia 10, que traz a luz do chão, precisa de um jeito provisório de trocar a opção, registrado no [TECH_DEBT](../TECH_DEBT.md).
- A checagem de escrita durante o desenho entra no M3.
- O Enhanced completo é o marco M14. No Windows, ele roda sobre o Vulkan enquanto o defeito do D3D12 não for corrigido ([ADR 0029](0029-sdl3-e-sdl-gpu.md)).
- O som não faz parte do Enhanced: o áudio 3D é uma opção à parte ([ADR 0039](0039-audio-com-catalogo-proprio.md)).

## Alternativas consideradas

- **Só a luz do MuMain:** é a que as cenas de paridade usam, e a mais simples. Mas a sombra das encostas do código de 2021 se perderia, e ela pode ser a do cliente original.
- **Só a conta de 2021:** as encostas ficariam mais escuras do que no MuMain, a referência da paridade.
- **Copiar a soma do MuMain entre os mapas:** a luz de um mapa dependeria do caminho do jogador, e a mesma cena não daria sempre a mesma imagem.
- **Deferred (GBuffer):** ruim para aditivos e transparências, e pesado para o visual clássico.
- **Forward+ ou clustered:** desnecessário com a grade de luz.
- **Enhanced só com sombra do sol, AO, bloom e LUT** (uma versão antiga da spec): deixava de fora 4 dos 7 recursos que o MuMain já prova.
