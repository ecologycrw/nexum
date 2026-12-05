# Plano da fatia 4: O visualizador de modelos

## Resumo para o dono

Primeiro saem as quatro correções já aceitas e o caminho dos shaders, que é o maior risco técnico. Depois vêm as peças da engine, uma por vez e cada uma com os seus testes: os workers, o VFS, as animações e o desenho de modelos. Só então o módulo MU junta tudo no visualizador, e a fatia termina com a cena de prova e os modelos reais abertos no seu computador.

## Abordagem

1. **As correções aceitas,** antes do código novo: a `terms` com os números em binário (P-0031), a pasta de saída dos testes (P-0033), a `structure` com as opções do `vcpkg.json` (P-0005) e o contador que vê a memória do SDL (P-0004 e TD-0019).
2. **Os shaders** (decisão 2 da spec): a opção `shader-tools` no `vcpkg.json`, ligada só nos presets de desenvolvimento do Windows e do Linux; o ADR 0047; o HLSL do desenho de modelos; o alvo `nexum_render_shaders`, que o dev roda para compilar e gravar os três formatos no repositório; o build que só os embute; e o teste que compila de novo e compara. Esta tarefa vem cedo porque, se o `sdl3-shadercross` falhar, a fatia para e as opções voltam para você.
3. **`Engine/Jobs`:** os workers, a fila de tarefas e a fila de conclusões.
4. **O VFS:** a montagem de uma pasta, com a lista dos arquivos lida uma vez, a resolução dos nomes e a leitura de um arquivo inteiro. O `Engine/Platform` ganha a lista de uma pasta, porque só ele fala com o sistema de arquivos do sistema operacional.
5. **`Engine/Animation`:** o esqueleto e os clipes montados a partir do modelo do cache; a pose de uma chave, que sai do `muimport` (TD-0043); o avanço por tick; a pose mostrada; e a pose entre dois ticks.
6. **O desenho de modelos no `Engine/Render`,** em três passos: as malhas na placa e a profundidade; o skinning com os shaders, comparado com a CPU; e os materiais, a ordem de desenho e as estatísticas do quadro.
7. **O `Engine/Platform`:** as teclas e o mouse como eventos neutros, e a janela aberta escondida.
8. **A carga em duas fases** (`Engine/Assets`): um worker lê o modelo e as texturas pelo VFS, e a principal os envia à placa com o orçamento por quadro.
9. **O visualizador no módulo MU:** os nomes do cache e a aparência dos materiais em `Mu/Assets`, a tela do visualizador em `Mu/Viewer` e as opções do `MuClient`.
10. **A janela sem a tela preta** em todo `MuClient` (P-0010).
11. **O quadro sem memória** com um modelo animando (CA-17).
12. **A cena de prova** e a captura de um modelo do cache.
13. **A conferência do build de jogador** (TD-0007).
14. **Os modelos reais** (CA-20), no seu computador.
15. **A documentação** e o fechamento das pendências.

Como na fatia 3, o PR abre em rascunho logo depois do commit da lista de tarefas, para a CI conferir cada push nos 3 sistemas (P-0019).

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `scripts/checks` (trava) | a `terms` recusa a grafia em binário, com a lista de exceções (P-0031); a `structure` confere as opções do `vcpkg.json` (P-0005) |
| `tests/support` | o ajudante que dá a pasta de saída dentro da pasta de build (P-0033) |
| `tests/architecture/frame_allocations` (trava) | o contador troca as funções de memória do SDL pela função do `Engine/Platform` (P-0004) |
| `nexum_platform` | as teclas e o mouse; a janela aberta escondida e o `Show`; a troca das funções de memória do SDL, só para os testes; a lista dos arquivos de uma pasta |
| `nexum_jobs` (novo) | os workers, a fila de tarefas e a fila de conclusões |
| `nexum_assets` | o VFS; a leitura do modelo e das texturas pelo VFS, pronta para um worker |
| `nexum_animation` (novo) | o esqueleto, os clipes, a pose de uma chave, o avanço, a pose mostrada e a paleta de ossos |
| `nexum_render` | as malhas na placa, a profundidade, os shaders embutidos, o pipeline com skinning, a câmera, os materiais, a lista do quadro em 3D e as estatísticas |
| `MuOnline` | `Mu/Assets`: os nomes do cache e a aparência dos materiais; `Mu/Viewer` (só no build de desenvolvimento): a tela do visualizador e a cena de prova |
| `MuClient` | `--authoring`, `--cache`, `--model` e `--textures`; a janela sem a tela preta; o "carregando"; a captura da cena nova; a marca do modo de autoria |
| `muimport_*` | a pose de uma chave vem do `Engine/Animation`, e os nomes do cache, do `Mu/Assets` |
| `tests/visual` | a cena `visual_proof_0004_model_viewer`, com a imagem aprovada (trava) |
| `vcpkg.json` e `CMakePresets.json` (travas) | a opção `shader-tools` |

## Visão de destino

- **Os workers** vão ter prioridades (o mapa atual antes da pré-carga, e esta antes das miniaturas) e o `parallel_for` para avaliar as poses quando houver muitos personagens (IV.3). A interface de agora já recebe a tarefa e devolve o resultado pela fila de conclusões, então a prioridade entra como um parâmetro, sem mudar quem chama.
- **O VFS** vai montar o conteúdo dos mods, o cache convertido (ou o pacote do jogo) e o conteúdo próprio, nessa ordem de prioridade (IV.4 e D-08). Cada montagem é uma fonte com a mesma interface: hoje só existe a fonte de uma pasta, e o pacote de assets da P-0030 vira outra fonte, sem mudar quem lê. Os leitores dos formatos continuam conferindo tudo ao carregar, porque no computador do jogador o pacote é dado de fora (INV-12).
- **A carga** vai ter os grupos de vida (global, por mapa e por cena) e a contagem de referências por handle (III.6). Hoje, o visualizador carrega um modelo só e o solta ao fechar.
- **As animações** vão ter a velocidade base de cada ação, vinda dos dados próprios (D-16), os bônus, os ajustes por quadro, a mistura entre ações, o `PoseFade` e o giro da cabeça. O avanço por tick e a pose mostrada desta fatia já são os do destino; o que falta entra por cima, sem mudar a conta.
- **O desenho** segue a lista fixa de passes (IV.9.1). Esta fatia usa o passe 3 (os opacos) e o passe 6 (os transparentes e aditivos, na ordem de envio). Cada material já é uma lista de passes (IV.9.3), com um passe só por enquanto. O pipeline de cada combinação fica guardado num cache, como a IV.9.3 pede. As cores ficam em espaço gama, como no Classic (IV.9.2).
- **O visualizador** vira uma ferramenta do ImGui no modo de autoria (fatia 5, se aprovada), com a lista dos modelos e das animações.

## Simplificações provisórias

| Item provisório | Por que é provisório | Destino |
|---|---|---|
| A aparência do visualizador é própria: a luz simples, o recorte das texturas `.OZT` em 25% e o brilho com força 1 | a central não descreve a luz dos modelos, a mistura das texturas transparentes nem a força do brilho (decisão 3 da spec). Isso só importa para comparar com o original | M3 |
| A troca de animação recomeça a nova do começo, sem a mistura entre as duas, sem o `PoseFade` e sem o giro da cabeça; o `BodyHeight` vale 0, e as escalas valem 1 | o visualizador toca um clipe por vez. A mistura entre ações e o resto chegam com os personagens | M4 |
| A mistura das rotações sempre acontece, sem o pulo do original quando cada componente difere até 0,001 | a central não diz qual rotação o original usa quando pula. A diferença fica abaixo de 0,001 por componente | M4 |
| A velocidade da animação é escolhida no visualizador, com padrão de 0,25 chave por tick | os dados próprios de cada ação (D-16) chegam com a fatia que animar as classes e os monstros | M1 |
| O visualizador é comandado só pelo teclado e pelo mouse, com as informações no título da janela | o ImGui fica para a fatia 5 (decisão 1 da spec) | M1 |
| As teclas ficam fixas no código, sem a camada de ações configurável | a camada de ações (IV.1) chega com a interface do jogo | M6 |
| Os workers não têm prioridade entre as tarefas, e as poses são calculadas só na thread principal | hoje há uma carga só e um modelo só. A prioridade chega com a carga dos mapas, e as poses em paralelo, com muitos personagens | M3 (prioridade) e M4 (poses) |
| Os shaders não são recompilados com o programa aberto (o hot-reload da IV.18) | os shaders são compilados pelo dev e gravados (decisão 2 da spec) | M3 |

## Decisões e dependências

- **ADR 0047, os shaders compilados pelo dev e gravados no repositório.** Completa o [ADR 0029](../../docs/adr/0029-sdl3-e-sdl-gpu.md), que dizia "compilados no build". O motivo é o DXC, que o vcpkg não tem para o macOS, e o build de jogador sem o tradutor.
- **Bibliotecas novas,** só como ferramenta do dev, na opção `shader-tools`, com o filtro `windows | (linux & x64)`: `sdl3-shadercross` 3.0.0-preview2, `directx-dxc` 2026-09-29 e `spirv-cross`, nas versões da linha de base fixada. As licenças são conferidas nos pacotes instalados e registradas no THIRD_PARTY. Nenhuma entra no jogo, e nenhum código as inclui: o build só roda o programa `shadercross`.
- **Os dois módulos novos,** `Engine/Jobs` e `Engine/Animation`, já estão previstos no ARCHITECTURE para o M1 e seguem a spec de referência (IV.3 e IV.10). Não pedem ADR.
- **Os formatos da engine e o contrato de rede** não mudam. O modelo da fatia 3 já tem o que o desenho precisa: os vértices de 36 bytes com os dois ossos, as marcas dos materiais e a trava da raiz em cada clipe. Os vértices vão para a placa como estão no arquivo.
- **A regra dos nomes do cache** sai do `muimport` (`App/CacheNames.hpp`) e vai para `Mu/Assets`, porque o jogo não pode depender de uma ferramenta (INV-02). O `muimport` passa a usar a do módulo MU.
- **As travas** estão na decisão 4 da spec.

### O que o `muimport` já ensina

A fatia 3 resolveu partes do mesmo problema, e o visualizador as reaproveita em vez de refazer:

- **A pose de uma chave** (`Output/KeyPose`), com os testes dos vetores da central, passa para o `Engine/Animation` (TD-0043). O glTF do `export` passa a usá-la de lá, e por isso o CA-09 compara a mesma conta nos dois caminhos.
- **Os nomes do cache** (`App/CacheNames.hpp`) passam para o `Mu/Assets`, e o `muimport` e o jogo usam a mesma regra.
- **A busca das texturas do `export`:** pelo nome do material, só nas pastas pedidas, na ordem pedida. O visualizador repete a regra com o `--textures`, e o TD-0046 continua valendo para os dois.
- **As regras do glTF para os materiais:** as malhas `hid` ficam de fora, e as texturas com alfa mostram os dois lados e cortam abaixo de 0,25. O visualizador usa as mesmas, para um modelo aparecer igual no Blender e no visualizador.
- **A pose de referência do glTF** é a primeira chave da primeira ação que tem chaves. A câmera do visualizador começa enquadrando o modelo nessa mesma pose.
- **As informações de cada textura** que o `muimport` grava na chave `NexumTexture` (se a fonte tem alfa e se o recorte está ligado) decidem o material, sem abrir de novo o arquivo original.

### Os shaders

- **Os arquivos:** o HLSL fica em `Engine/Render/Private/Shaders/`. O alvo `nexum_render_shaders` roda o `shadercross` para cada estágio e formato e grava, ao lado, um arquivo de texto `.inc` com os bytes de cada resultado. O build embute os `.inc` no `nexum_render`. O texto evita arquivos binários no repositório, e uma mudança aparece no diff.
- **A gravação:** cada `.inc` é escrito num arquivo temporário e trocado no fim. Uma rodada interrompida deixa os antigos inteiros ou um novo inteiro, e o teste do CA-05 acusa a diferença até a próxima rodada.
- **O teste do CA-05** compila de novo, na pasta de build, e compara o texto com os `.inc` gravados. O DXIL é comparado só no Windows, porque só lá o DXC assina o resultado, e o Direct3D 12 só existe lá.
- **A paleta de ossos** vai para a placa num buffer de leitura do shader de vértices (até 1.024 ossos por modelo, de 48 bytes cada), porque não cabe no espaço das constantes.

### O VFS

- **Os nomes:** relativos, com `/`, conferidos pela mesma regra dos caminhos do índice do cache (`CheckCachePath`). A procura troca as letras ASCII por minúsculas, e os outros bytes ficam como estão.
- **A montagem de uma pasta** lê a lista de todos os arquivos uma vez, pelo `Engine/Platform`, sem seguir links. Um arquivo criado depois não aparece até a próxima montagem. Dois arquivos que só diferem nas maiúsculas, na mesma pasta montada, são recusados na montagem, com os dois nomes.
- **A prioridade:** cada montagem tem um número, e a de número maior vence. O visualizador monta só o cache, pela opção `--cache`.

### A carga

- **No worker:** o VFS lê o `.nxmodel`, o `ParseModel` o confere, e cada textura pedida pelos materiais é lida e conferida pelo `ParseTexture`. O resultado vai para a fila de conclusões, com os dados prontos para a placa.
- **Na principal,** no passo 4 do quadro ("cargas concluídas", hoje vazio): os buffers e as texturas são enviados à placa até gastar 2 ms do quadro, medidos pelo relógio monotônico. O que sobra fica para o quadro seguinte.
- **Uma textura que não existe no cache** não impede o modelo: a malha usa uma textura própria de "falta", em xadrez magenta, e o log diz o nome procurado. Um modelo ou uma textura inválida no cache dá um erro com o nome e o motivo, e o visualizador termina com 1.

### O visualizador

`MuClient --authoring --cache PASTA --model NOME [--textures PASTA]...`, só no build de desenvolvimento.

- **`NOME`** é o caminho do modelo no cache, sem `models/` e sem a extensão, como no `export` do `muimport` (`monster/monster01`).
- **Antes de abrir a janela,** o visualizador monta o cache (a lista dos arquivos, lida uma vez) e confere que o modelo existe. Um nome que não existe termina com 1, sem abrir a janela. A leitura e a conferência do modelo e das texturas ficam para o worker.
- **`--authoring` não combina com `--connect`, `--replay` nem `--record`:** a linha de comando é recusada com o código 2. A rede no modo de autoria chega com a parte 2 do M2.
- **As pastas das texturas:** as pedidas com `--textures`, na ordem pedida. Sem a opção, a pasta do próprio modelo. A central diz que a pasta do modelo serve a 729 dos 746 itens e aos monstros sem regra própria, mas não a todos: os corpos das classes usam `Player`, e a escolha certa de cada família é o [TD-0046](../../docs/TECH_DEBT.md).
- **A câmera** gira em volta do centro do modelo na pose de referência (a primeira chave da primeira ação que tem chaves, como no glTF), começa olhando a frente dele (do lado −Y, porque a frente do MU é −Y) um pouco de cima, com o eixo Z para cima, e se afasta o bastante para o modelo caber.
- **As teclas e o mouse:**

  | Entrada | O que faz |
  |---|---|
  | botão esquerdo e arrastar | gira a câmera em volta do modelo |
  | roda do mouse | aproxima e afasta |
  | `→` e `←` | próxima e anterior animação; a nova começa na chave 0, sem mistura |
  | Espaço | pausa e continua |
  | `.` | com a pausa, avança um tick |
  | `+` e `-` | velocidade 0,05 chave por tick maior ou menor, de 0 a 5 |
  | `E` | troca o modo de fim entre `Repetir` e `ParaNoFim` |
  | `L` | liga e desliga a luz provisória |
  | `Home` | a câmera de volta ao começo |
  | `Esc` | fecha o visualizador |

- **O título:** `MuClient - monster/monster01 - animação 3 de 7 (12 chaves) - chave 4,25 - 0,25 chave por tick (não é a do jogo) - Repetir`.
- **O "carregando":** enquanto o worker lê, a janela mostra só a cor de fundo, e o título diz "carregando".
- **A captura** (`--capture ARQUIVO.png` junto com `--authoring`): sem `--model`, grava a cena de prova (CA-18); com `--model`, grava aquele modelo do cache, com a câmera do começo, no tick 10 e com α 0,5. A captura de um modelo real fica fora do repositório (INV-17) e serve para a IA e o revisor olharem.

### A aparência dos materiais

As regras ficam em `Mu/Assets`, porque dependem das marcas do MU. A engine recebe só um material neutro: a mistura, a textura, os dois lados ou não, o limite do recorte e a gravação da profundidade.

| Malha | Desenho | De onde vem |
|---|---|---|
| prefixo `hid` | fora do desenho | central (Texture Script e "Achar o arquivo") |
| letra `H` | fora do desenho do corpo | central (Texture Script) |
| letra `R`, ou o nome `mu_rgb_lights.jpg` | aditiva (`ONE, ONE`), os dois lados, sem gravar a profundidade, força 1 | a mistura e os dois lados são da central; a força 1 e a profundidade são próprias |
| textura `.OZT` | os dois lados, recorte abaixo de 25% do alfa | os dois lados são da central; o recorte é próprio, igual ao do glTF da fatia 3 |
| textura `.OZJ` | opaca, as costas somem | central ("Frente do triângulo") |
| letras `N`, `S`, `DC` e `DT` | sem efeito no visualizador; `DC` e `DT` escrevem um aviso | central: `N` só bloqueia reflexos, `S` precisa de um deslocamento que ninguém passa, e `DC` e `DT` não aparecem nos arquivos reais |

**A luz provisória:** cor = textura × (0,35 + 0,65 × max(0, n · l)), com `n` a normal depois do skinning, normalizada, e `l` a direção da câmera para o modelo. Desligada, a cor é a da textura. A conta é feita em espaço gama, sem conversão. São números próprios, só para dar volume ao modelo.

## Fontes da central usadas

Todas com a base do cliente `c405ae907` e do servidor `b53c704c6`, na pasta da central.

| Comportamento | Fonte na central | Base |
|---|---|---|
| A pose de uma chave: a matriz local (gira e depois soma a posição, `Rz × Ry × Rx`), o pai à esquerda, o vértice no espaço do osso dele, sem matriz inversa, e o osso dummy na identidade | `docs/specs/formatos/modelos-bmd.md` ("Eixos e rotações", "Pose dos ossos" e o vetor "Pose de três ossos"); `knowledge/render/2026-12-01-pose-normal-uv-e-frente.md` (`valido`) | `c405ae907` |
| O osso da normal: a normal girada pelo osso dela, sem translação e sem normalizar | `docs/specs/formatos/modelos-bmd.md` ("Osso da normal" e o vetor "Vértice e normal em ossos diferentes") | `c405ae907` |
| O avanço por tick, os modos de fim e a trava da raiz no período | `docs/specs/render/animacoes.md` ("2. O avanço e o modo de fim" e "Vetores: Avanço a 25 FPS"); `docs/specs/formatos/modelos-bmd.md` (`LockPositions`, "Na contagem do tempo") | `c405ae907` |
| A pose mostrada: os casos normal e salto, o atraso de uma chave, o LERP e o NLERP pelo caminho mais curto | `docs/specs/render/animacoes.md` ("7. A mistura das poses"); `knowledge/render/2026-12-01-texture-script-animacao-e-skinning.md` (`valido`: "A escolha da pose" e "A mistura em cada osso") | `c405ae907` |
| A trava de X e Y do osso 0 | `docs/specs/formatos/modelos-bmd.md` (`LockPositions`, "Durante a animação"); o mesmo achado ("`LockPositions`: a regra completa", itens 1 a 3 e 8) | `c405ae907` |
| As costas dos triângulos e a frente | `docs/specs/formatos/modelos-bmd.md` ("Frente do triângulo") | `c405ae907` |
| O filtro e a repetição das texturas, e o sentido do U e do V | `docs/specs/formatos/texturas-ozj-ozt.md` ("Sentido do U e do V" e o último parágrafo de "Pastas por família de modelo") | `c405ae907` |
| As letras do nome no desenho (`hid`, `H`, `R`; `N`, `S`, `DC` e `DT`) | `docs/specs/formatos/texturas-ozj-ozt.md` ("Achar o arquivo" e "Texture Script"); o achado do Texture Script ("efeito de cada código") | `c405ae907` |
| O brilho aditivo (`ONE, ONE`) e a ordem de desenho: os opacos agrupados, os transparentes na ordem de envio | `docs/specs/arquitetura/especificacao-engine-propria-caminho-b.md` (I.7.1 e I.7.4), igual à cópia em `docs/referencia/` | `c405ae907` |
| Os eixos: Z para cima e a frente em −Y | `docs/specs/formatos/modelos-bmd.md` ("Eixos e rotações") | `c405ae907` |
| A pasta das texturas: a do modelo na maioria dos itens, e `Player` nos corpos | `docs/specs/formatos/texturas-ozj-ozt.md` ("Pastas por família de modelo"); `knowledge/formatos/2026-12-01-pastas-das-texturas-por-familia.md` (`valido`) | `c405ae907` |

**O que não vem da central,** e por isso não promete o visual do original: a luz provisória, o recorte em 25%, a força 1 do brilho e a profundidade dele, a velocidade padrão, a câmera, a pose entre dois ticks com o α (que é do desenho do Nexum, IV.10 da spec de referência), a mistura sem o pulo de 0,001, a troca de animação sem mistura, a textura de "falta" e as teclas.

## Suficiência das descrições

### Comportamento: a pose de uma chave e o osso da normal

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entra a chave de cada osso (posição e ângulos em radianos) e os pais; sai uma matriz 3 × 4 por osso, no espaço do modelo; o vértice e a normal saem no espaço do modelo | `modelos-bmd.md`, "Pose dos ossos" |
| Ordem dos passos | os ossos na ordem do arquivo; a matriz local é `T(posição) × Rz × Ry × Rx`; o pai entra à esquerda; o dummy recebe a identidade | idem |
| Tempos | não se aplica: é a conta de uma chave | — |
| Limites e casos de erro | o pai pode vir depois do filho no arquivo (o modelo do cache já foi conferido na fatia 3); a normal não é normalizada | `modelos-bmd.md`, "Osso da normal" |
| Números | os vetores, com tolerância de 0,0001 | "Pose de três ossos" e "Vértice e normal em ossos diferentes" |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| os três ossos do vetor; o vértice `(1, 2, 3)` no neto | `(13,548101; 24,365706; 32,589994)` | central |
| a normal `(0, 0, 1)` no filho | `(−0,642600; −0,038324; 0,765242)` | central |
| o vértice `(0, 2, 0)` no filho | `(12,003963; 20,922404; 31,894827)` | central |

### Comportamento: o avanço por tick

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram o quadro, a velocidade, o número de chaves N, o modo de fim e a trava; saem o quadro novo e se terminou | `animacoes.md`, seção 2 |
| Ordem dos passos | N ≤ 1 sai antes; soma a velocidade; quadro ≤ 0 soma N − 1; depois o modo de fim | idem |
| Tempos | uma vez por tick de 40 ms; o fator 25 ÷ FPS vale 1 no tick fixo | idem |
| Limites e casos de erro | `ParaNoFim` para em N − 0,01; `Repetir` volta no período (N, ou N − 1 com a trava, no mínimo 1); a margem vale 0 fora das duas cenas citadas | idem e `modelos-bmd.md`, "Na contagem do tempo" |
| Números | a tabela "Avanço a 25 FPS" | `animacoes.md`, "Vetores" |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| quadro 9,75, velocidade 0,5, N = 10, `Repetir`, sem trava | 0,25, terminou | central |
| quadro 8,75, velocidade 0,5, N = 10, `Repetir`, com trava | 0,25, terminou | central |
| quadro 9,75, velocidade 0,5, N = 10, `ParaNoFim` | 9,99, terminou | central |
| quadro 0, velocidade 0, N = 10, `Repetir` | 9,00, continua | central |

### Comportamento: a pose mostrada

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram o quadro atual, a chave anterior guardada quando a parte inteira mudou e o clipe; sai a pose de cada osso | `animacoes.md`, seção 7; o achado do Texture Script, "A escolha da pose" |
| Ordem dos passos | no caso normal, mistura a chave anterior e a atual pela fração do quadro; no salto (2 chaves ou mais), uma amostra em quadro − 1; a trava de X e Y do osso 0 vem depois da mistura | idem e `modelos-bmd.md`, `LockPositions` |
| Tempos | a pose do tick mostra o quadro − 1; entre dois ticks, o Nexum interpola o quadro com o α (IV.10) | idem |
| Limites e casos de erro | menos de 2 chaves usa o caso normal; o período com a trava é N − 1, mesmo com `ParaNoFim`; o osso 0 dummy não tem trava | o achado, "`LockPositions`: a regra completa", item 8 |
| Números | LERP nas posições; NLERP nas rotações, trocando o sinal quando o produto escalar é negativo | `modelos-bmd.md`, "Eixos e rotações" |

**A conta que sai da descrição.** Como a chave anterior é guardada cada vez que a parte inteira do quadro muda, a mistura da chave anterior com a atual pela fração é a amostra contínua em `quadro − 1`, módulo o período. O mesmo vale para o salto. No começo de um clipe, antes da primeira volta, a chave anterior é a 0, e a amostra fica em `max(quadro − 1, 0)`. Os exemplos usam um clipe de N = 4 chaves, com dois ossos. O osso 0 tem a posição `(10k, 20k, k)` na chave k, e o osso 1 é filho dele. As rotações são a identidade, menos onde o exemplo diz outra coisa. A velocidade é 0,5 chave por tick, a partir do quadro 0.

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| `Repetir`, sem trava, no 3º tick (quadro 1,5) | osso 0 em `(5, 10, 0,5)`: a amostra em 0,5 | calculado pela descrição |
| `Repetir`, sem trava, no 1º tick (quadro 0,5) | osso 0 em `(0, 0, 0)`: a chave 0, antes da primeira volta | calculado pela descrição |
| `Repetir`, sem trava, depois da volta (quadro 0,5, chave anterior 3) | osso 0 em `(15, 30, 1,5)`: a mistura da chave 3 com a 0 | calculado pela descrição |
| com trava (período 3), quadro 2,5 | osso 0 em `(0, 0, 1,5)`: X e Y da chave 0, Z misturado | calculado pela descrição |
| com trava, depois da volta (quadro 0,5, chave anterior 2) | osso 0 em `(0, 0, 1,0)` | calculado pela descrição |
| rotação do osso 1: chave 0 na identidade e chave 1 com 90° em Z, fração 0,25 | quaternion `(0; 0; 0,187365; 0,982290)`, ou 21,60°; o slerp daria 22,5° | calculado pela descrição (NLERP) |
| o mesmo, com a chave 1 escrita como `(0; 0; −0,707107; −0,707107)` | o mesmo resultado: o sinal é trocado antes da mistura | calculado pela descrição |
| entre dois ticks, sem trava: quadro 3,5 no tick anterior, 0,0 no atual (voltou), α = 0,5 | quadro desenhado 3,75; osso 0 em `(27,5, 55, 2,75)`: a amostra em 2,75 | calculado pela descrição e pela IV.10 |

### Comportamento: as costas dos triângulos

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entra o desenho da malha (a textura, o alfa do objeto e o brilho); sai se as costas somem | `modelos-bmd.md`, "Frente do triângulo" |
| Ordem dos passos | a frente é o lado em que 0, 1, 2 aparecem no sentido anti-horário, depois da pose; a ordem dos cantos não muda | idem |
| Tempos | não se aplica | — |
| Limites e casos de erro | as costas só somem com o culling, o teste e a gravação da profundidade ligados | idem |
| Números | o alfa 0,99 | idem |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| textura `.OZJ`, alfa 1, sem brilho | as costas somem | central |
| textura `.OZT`, mesmo toda opaca | as costas aparecem | central |
| malha com a letra `R` | as costas aparecem | central |
| o triângulo do modelo sintético, na chave 0, visto de +Z | é a frente | central |

### Comportamento: o filtro, a repetição e o sentido das texturas

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram U e V; sai o texel | `texturas-ozj-ozt.md`, "Sentido do U e do V" |
| Ordem dos passos | V = 0 é a linha de cima da imagem pronta; nada inverte o V | idem |
| Tempos | não se aplica | — |
| Limites e casos de erro | U e V fora de 0 a 1 dependem da repetição; o padrão é a repetição | idem e "Pastas por família de modelo" |
| Números | o filtro mais próximo (NEAREST) e a repetição (REPEAT) | "Pastas por família de modelo", último parágrafo |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| textura 4 × 4, U = 0,30 e V = 0,80 | o texel da coluna 1 e da linha 3 (de cima para baixo) | calculado pela descrição |
| a mesma textura, U = 1,30 e V = −0,20 | o mesmo texel: a repetição | calculado pela descrição |

### Comportamento: as letras do nome no desenho

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram as marcas que o `muimport` gravou; sai o que o desenho do corpo faz com a malha | `texturas-ozj-ozt.md`, "Texture Script" |
| Ordem dos passos | `hid` nem carrega a textura; `H` pula a malha no desenho do corpo; `R` dá brilho quando a textura é a da própria malha, o que vale em todos os modelos medidos | idem e o achado |
| Tempos | não se aplica | — |
| Limites e casos de erro | `N` só bloqueia reflexos; `S` só move com um deslocamento; `DC` e `DT` não aparecem nos arquivos reais | idem |
| Números | a força do brilho vem do `blendMeshLight`, que a central não descreve: o visualizador usa 1 (regra própria) | o achado, "efeito de cada código" |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| a marca `hid` | a malha fica fora do desenho | central |
| a marca `H` | a malha fica fora do desenho do corpo | central |
| a marca `R` | a malha é somada à imagem, com os dois lados | central (a força é própria) |

### Comportamento: a ordem de desenho

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram os desenhos do quadro; sai a ordem em que vão à placa | I.7.4 da spec de referência |
| Ordem dos passos | os opacos agrupados por pipeline e textura; os transparentes e aditivos na ordem em que foram enviados | idem |
| Tempos | a cada quadro | — |
| Limites e casos de erro | um transparente nunca muda de lugar com outro | idem |
| Números | o brilho é `ONE, ONE` | I.7.1 |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| enviados: aditivo A, opaco B, aditivo C, opaco D (B e D com a mesma textura) | B e D juntos primeiro; depois A e C, nessa ordem | calculado pela descrição |

Perguntas abertas para a central: nenhuma

**Perguntas para depois, sem bloquear esta fatia.** Elas entram no STATUS, para você levar à central antes do M3 (agente `render`):

1. Como o original ilumina um modelo no Classic: a fórmula da cor de cada vértice, de onde vêm a luz do corpo e a direção da luz, e o que muda entre personagens, monstros, itens e objetos do mapa.
2. Como uma malha com textura `.OZT` é misturada: o recorte (alpha-test) com que limite, ou a mistura pelo alfa, e se ela grava a profundidade.
3. O valor do `blendMeshLight` num desenho comum de monstro, de item e de objeto, e se o brilho grava a profundidade.
4. Quando o NLERP pula a mistura (diferença até 0,001), qual das duas rotações fica.

## Riscos

- **O `sdl3-shadercross` é uma versão de pré-lançamento.** É a tarefa 2, logo depois das correções. Se ele não compilar no vcpkg ou não traduzir os shaders, eu paro, registro em "Bloqueios" e trago opções (por exemplo, o DXC e o SPIRV-Cross direto, sem o tradutor).
- **O DXIL só é assinado no Windows.** O teste do CA-05 compara o DXIL só lá, e o SPIR-V e o MSL nos dois sistemas. Se o SPIR-V do Linux sair diferente do Windows, o teste passa a comparar cada formato só no sistema que o gravou, e o report explica.
- **A CI fica mais lenta** com as ferramentas de shader no vcpkg. O report traz o tempo antes e depois.
- **O buffer de leitura no shader de vértices** precisa funcionar nas placas por software da CI (lavapipe, WARP e a placa virtual do macOS). O teste do CA-12 roda em todas. Se uma não aceitar, eu paro e trago opções.
- **As placas por software podem desenhar alguns pixels diferentes nas bordas** da cena de prova. Se isso acontecer, eu paro e trago as opções, que se ligam à P-0008.
- **O SDL pode pedir memória a cada quadro** no caminho novo do desenho, e agora o contador vê isso (CA-04). Se aparecer, o plano é reservar antes; se for dentro do SDL, sem saída, eu trago o caso.
- **O tamanho dos modelos reais:** o maior modelo do cache define o tamanho dos buffers e o tempo de carga. O CA-20 mede.
- **Um teste que passa no Windows e quebra no Linux,** como nas fatias anteriores: o PR em rascunho desde a primeira tarefa (P-0019).
- **A interrupção:**
  - **o comando que grava os shaders** troca cada `.inc` inteiro no fim; uma rodada interrompida deixa os antigos ou os novos, nunca um pela metade, e o teste do CA-05 acusa qualquer diferença com o HLSL até a próxima rodada;
  - **o VFS e a carga** só leem; um arquivo cortado no cache é recusado pelo leitor do formato com o motivo, e o teste do CA-08 prova com um modelo cortado;
  - **o visualizador** não grava nada; a captura grava a imagem num arquivo temporário e o troca no fim, e uma captura interrompida não deixa uma imagem pela metade com o nome final;
  - **o fechamento com tarefas na fila** é o caso do CA-07: as threads terminam, e nenhuma tarefa começada é perdida ou repetida.

## Testes

| Critério | Como é provado |
|---|---|
| CA-01 | testes da checagem em `scripts/checks/tests/` (a grafia em binário recusada, a lista de exceções aceita e um uso novo recusado), com a sabotagem |
| CA-02 | um teste em `tests/support` que roda um programa de teste a partir de uma pasta temporária e confere que nada foi criado nela |
| CA-03 | testes da checagem em `scripts/checks/tests/`, com a sabotagem |
| CA-04 | um teste no programa do contador de alocações, com a troca desligada de propósito na sabotagem |
| CA-05 | o teste `nexum_render_shaders_match`, no Windows e no Linux; pulado no macOS |
| CA-06 | testes do VFS em `Engine/Assets/Tests/` |
| CA-07 | testes em `Engine/Jobs/Tests/` |
| CA-08 | testes da carga em `Engine/Assets/Tests/` (a leitura atrasada e os arquivos cortados e inválidos) |
| CA-09 | testes em `Engine/Animation/Tests/` com os vetores; a comparação com o glTF em `muimport_gltf_tests` |
| CA-10 | testes em `Engine/Animation/Tests/` com a tabela da central |
| CA-11 | testes em `Engine/Animation/Tests/` com os exemplos deste plano |
| CA-12 | testes em `Engine/Render/Tests/`: cenas de quadrados alinhados aos pixels, numa câmera ortográfica, movidos por ossos, comparadas com a mesma cena preenchida na CPU, em cada backend |
| CA-13 | testes em `Engine/Render/Tests/` (a ordem e as costas) e em `Games/MuOnline/Tests/` (as marcas para o material) |
| CA-14 | testes em `Engine/Render/Tests/` |
| CA-15 | testes do `MuClient` no CTest (as opções, os códigos de saída e um modelo de teste aberto e desenhado com `--frames`), e a verificação manual das teclas no report |
| CA-16 | um teste do `Engine/Platform` (a janela escondida) e um teste do `MuClient` (a ordem pelo log) |
| CA-17 | o teste de alocação do quadro, em `Games/MuOnline/Tests/` |
| CA-18 | a cena `visual_proof_0004_model_viewer` em `tests/visual`, com a imagem aprovada |
| CA-19 | um teste do `MuClient` no build de jogador e no de desenvolvimento, com a sabotagem |
| CA-20 | verificação manual no report: os comandos, as capturas que a IA abriu (fora do repositório) e os tempos copiados da saída |

## Diagramas

A carga de um modelo, sem o quadro esperar pelo disco:

```mermaid
sequenceDiagram
    participant P as Thread principal
    participant W as Worker
    participant V as VFS
    participant G as Placa de vídeo
    P->>W: carregar monster/monster01
    Note over P: os quadros continuam:<br/>cor de fundo e "carregando"
    W->>V: models/monster/monster01.nxmodel
    V-->>W: bytes
    W->>W: ParseModel e as texturas (ParseTexture)
    W-->>P: fila de conclusões: dados prontos
    loop a cada quadro, até 2 ms
        P->>G: buffers e texturas
    end
    Note over P: o modelo aparece e anima
```

Um quadro do visualizador:

```mermaid
flowchart TB
    A["1. Entrada<br/>teclas e mouse"] --> B["4. Cargas concluídas<br/>envios à placa, até 2 ms"]
    B --> C{"5. Ticks de 40 ms"}
    C -->|cada tick| D["avanço da animação<br/>(guarda o quadro anterior)"]
    D --> C
    C -->|fim| E["6. Desenho (só lê)<br/>quadro com α → pose → paleta de ossos"]
    E --> F["opacos agrupados → transparentes e aditivos na ordem de envio"]
```
