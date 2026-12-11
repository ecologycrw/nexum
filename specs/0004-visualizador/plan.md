# Plano da fatia 4: O visualizador de modelos

## Resumo para o dono

Primeiro saem as quatro correções já aceitas e o caminho dos shaders, que é o maior risco técnico. Depois vêm as peças da engine, uma por vez e cada uma com os seus testes: os workers, o VFS, as animações e o desenho de modelos. Só então o módulo MU junta tudo no visualizador, e a fatia termina com a cena de prova e os modelos reais abertos no seu computador.

**Revisado em 2026-12-06,** com as respostas da central de 2026-12-05 (a revisão da spec explica): a luz e os estados das malhas seguem a central, a mistura das rotações ganha a regra do pulo, e entra a correção da marca "tem buracos" no `muimport`. **Em 2026-12-09,** a segunda resposta da central (os modos de mistura fora dos três estados) entrou como fonte e como item provisório, sem mudar nenhuma regra.

## Abordagem

1. **As correções aceitas,** antes do código novo: a `terms` com os números em binário (P-0031), a pasta de saída dos testes (P-0033), a `structure` com as opções do `vcpkg.json` (P-0005) e o contador que vê a memória do SDL (P-0004 e TD-0019).
2. **Os shaders** (decisão 2 da spec): a opção `shader-tools` no `vcpkg.json`, ligada só nos presets de desenvolvimento do Windows e do Linux; o ADR 0047; o HLSL do desenho de modelos; o alvo `nexum_render_shaders`, que o dev roda para compilar e gravar os três formatos no repositório; o build que só os embute; e o teste que compila de novo e compara. Esta tarefa vem cedo porque, se o `sdl3-shadercross` falhar, a fatia para e as opções voltam para você.
3. **`Engine/Jobs`:** os workers, a fila de tarefas e a fila de conclusões.
4. **O VFS:** a montagem de uma pasta, com a lista dos arquivos lida uma vez, a resolução dos nomes e a leitura de um arquivo inteiro. O `Engine/Platform` ganha a lista de uma pasta, porque só ele fala com o sistema de arquivos do sistema operacional.
5. **`Engine/Animation`:** o esqueleto e os clipes montados a partir do modelo do cache; a pose de uma chave, que sai do `muimport` (TD-0043); o avanço por tick; a pose mostrada; e a pose entre dois ticks.
6. **O desenho de modelos no `Engine/Render`,** em três passos: as malhas na placa e a profundidade; o skinning e a luz com os shaders, comparados com a CPU; e os três estados das malhas, a ordem de desenho e as estatísticas do quadro.
7. **O `Engine/Platform`:** as teclas e o mouse como eventos neutros, e a janela aberta escondida.
8. **A carga em duas fases** (`Engine/Assets`): um worker lê o modelo e as texturas pelo VFS, e a principal os envia à placa com o orçamento por quadro.
9. **O visualizador no módulo MU:** os nomes do cache em `Mu/Assets`; a marca "tem buracos" com o nome certo e o glTF que recorta toda textura com alfa (decisão 8 da spec); o estado de cada malha e os números da luz em `Mu/Assets`; a tela do visualizador em `Mu/Viewer`; e as opções do `MuClient`.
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
| `nexum_assets` | o VFS; a leitura do modelo e das texturas pelo VFS, pronta para um worker; o bit 1 da chave `NexumTexture` passa a se chamar "tem buracos", sem mudar nenhum byte |
| `nexum_animation` (novo) | o esqueleto, os clipes, a pose de uma chave, o avanço, a pose mostrada e a paleta de ossos |
| `nexum_render` | as malhas na placa, a profundidade, os shaders embutidos, o pipeline com skinning, a luz com os números que o jogo passa, a câmera, os três estados das malhas, a lista do quadro em 3D e as estatísticas |
| `MuOnline` | `Mu/Assets`: os nomes do cache, o estado de cada malha e os números da luz; `Mu/Viewer` (só no build de desenvolvimento): a tela do visualizador e a cena de prova |
| `MuClient` | `--authoring`, `--cache`, `--model` e `--textures`; a janela sem a tela preta; o "carregando"; a captura da cena nova; a marca do modo de autoria |
| `muimport_*` | a pose de uma chave vem do `Engine/Animation`, e os nomes do cache, do `Mu/Assets`; a marca "tem buracos" com o nome certo, e o glTF que recorta toda textura com canal alfa (decisão 8 da spec) |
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
| A luz do corpo do modelo é fixa em 0,7 (um monstro de nível 0 num chão de luz 0,5), com `BlendMeshLight` 1 e o alfa do objeto 1 | o visualizador não tem mapa: a luz do chão, as luzes das magias, o nível de cada monstro e o fade-in chegam com o mundo (decisão 3 da spec) | M3 (o chão) e M4 (os monstros) |
| O visualizador só reconhece a malha de brilho pela letra `R` do nome da textura. A malha de brilho e a força que vêm dos dados de cada item (a ficha de efeitos e os estilos de desenho), de cada monstro (a malha de brilho da ficha) e do código de cada tipo de objeto e de NPC ficam de fora: a Wings of Elf e a Wings of Spirits aparecem com o fundo preto | o visualizador abre um modelo sozinho, sem saber a que item, monstro ou objeto ele pertence. Esses dados são próprios do Nexum (D-16) e chegam com quem os usa (seção 8 da spec de luz e materiais da central) | M1 (os 20 monstros), M3 (Lorencia) e M4 (os itens) |
| A troca de animação recomeça a nova do começo, sem a mistura entre as duas, sem o `PoseFade`, sem a pose parada da anterior quando a nova tem 1 chave (seção 7.1 da spec das animações da central) e sem o giro da cabeça; o `BodyHeight` vale 0, e as escalas valem 1 | o visualizador toca um clipe por vez. A mistura entre ações e o resto chegam com os personagens | M4 |
| A velocidade da animação é escolhida no visualizador, com padrão de 0,25 chave por tick | os dados próprios de cada ação (D-16) chegam com a fatia que animar as classes e os monstros | M1 |
| O visualizador é comandado só pelo teclado e pelo mouse, com as informações no título da janela | o ImGui fica para a fatia 5 (decisão 1 da spec) | M1 |
| As teclas ficam fixas no código, sem a camada de ações configurável | a camada de ações (IV.1) chega com a interface do jogo | M6 |
| Os workers não têm prioridade entre as tarefas, e as poses são calculadas só na thread principal | hoje há uma carga só e um modelo só. A prioridade chega com a carga dos mapas, e as poses em paralelo, com muitos personagens | M3 (prioridade) e M4 (poses) |
| Os shaders não são recompilados com o programa aberto (o hot-reload da IV.18) | os shaders são compilados pelo dev e gravados (decisão 2 da spec) | M3 |

## Decisões e dependências

- **ADR 0047, os shaders compilados pelo dev e gravados no repositório.** Completa o [ADR 0029](../../docs/adr/0029-sdl3-e-sdl-gpu.md), que dizia "compilados no build". O motivo é o DXC, que o vcpkg não tem para o macOS, e o build de jogador sem o tradutor.
- **Bibliotecas novas,** só como ferramenta do dev, na opção `shader-tools`, com o filtro `windows | (linux & x64)`: `sdl3-shadercross` 3.0.0-preview2, `directx-dxc` 2026-09-29 e `spirv-cross`, nas versões da linha de base fixada. As licenças são conferidas nos pacotes instalados e registradas no THIRD_PARTY. Nenhuma entra no jogo, e nenhum código as inclui: o build só roda o programa `shadercross`.
- **Os dois módulos novos,** `Engine/Jobs` e `Engine/Animation`, já estão previstos no ARCHITECTURE para o M1 e seguem a spec de referência (IV.3 e IV.10). Não pedem ADR.
- **Os formatos da engine e o contrato de rede** não mudam. O modelo da fatia 3 já tem o que o desenho precisa: os vértices de 36 bytes com os dois ossos, as marcas dos materiais e a trava da raiz em cada clipe. Os vértices vão para a placa como estão no arquivo. O bit 1 da chave `NexumTexture` só muda de nome, de "recorte ligado" para "tem buracos", com os mesmos bytes (decisão 8 da spec).
- **A luz na engine é neutra:** o shader recebe a direção da luz, os três números do fator (0,8, 0,4 e 0,2) e a luz do corpo como dados do quadro, e não sabe que são do MU. Os números ficam em `Mu/Assets`, com a fonte da central (INV-03).
- **As regras das animações na engine são neutras** (desde a revisão da fatia, pela escolha do dono no achado I-1): a parada em N − 0,01, o salto do quadro 0 para N − 1 e os dois limites do pulo da mistura das rotações (0,001 e 0,000001) chegam ao `Engine/Animation` pelo `ClipRules`, com valores neutros por padrão, e os números do MU ficam em `Mu/Assets` (`kModelClipRules`), com a fonte da central. Até a revisão, eles ficavam no `Engine/Animation`. O atraso de uma chave, a amostra em quadro − 1 depois de um salto e o período N − 1 com a trava continuam regras da engine, como a IV.10 pede. Por isso o `MuOnline` passou a ligar o `Nexum::Animation` também no build de jogador.
- **A regra dos nomes do cache** sai do `muimport` (`App/CacheNames.hpp`) e vai para `Mu/Assets`, porque o jogo não pode depender de uma ferramenta (INV-02). O `muimport` passa a usar a do módulo MU.
- **As travas** estão na decisão 4 da spec.

### O que o `muimport` já ensina

A fatia 3 resolveu partes do mesmo problema, e o visualizador as reaproveita em vez de refazer:

- **A pose de uma chave** (`Output/KeyPose`), com os testes dos vetores da central, passa para o `Engine/Animation` (TD-0043). O glTF do `export` passa a usá-la de lá, e por isso o CA-09 compara a mesma conta nos dois caminhos.
- **Os nomes do cache** (`App/CacheNames.hpp`) passam para o `Mu/Assets`, e o `muimport` e o jogo usam a mesma regra.
- **A busca das texturas do `export`:** pelo nome do material, só nas pastas pedidas, na ordem pedida. O visualizador repete a regra com o `--textures`, e o TD-0046 continua valendo para os dois.
- **As regras do glTF para os materiais:** as malhas `hid` ficam de fora, e as texturas com alfa mostram os dois lados. Hoje o glTF só recorta quando a marca "tem buracos" está ligada; com a decisão 8 da spec, ele recorta em 0,25 toda textura com alfa. O visualizador vai um passo além, como o original: recorta e mistura pelo alfa, o que o glTF não sabe fazer ao mesmo tempo.
- **A pose de referência do glTF** é a primeira chave da primeira ação que tem chaves. A câmera do visualizador começa enquadrando o modelo nessa mesma pose.
- **As informações de cada textura** que o `muimport` grava na chave `NexumTexture` (se a fonte tem alfa e se tem buracos) ficam no cache, sem abrir de novo o arquivo original. Só o canal alfa decide o estado da malha; a marca "tem buracos" vai servir às camadas dos itens, num marco futuro.

### Os shaders

- **Os arquivos:** o HLSL fica em `Engine/Render/Private/Shaders/`. O alvo `nexum_render_shaders` roda o `shadercross` para cada estágio e formato e grava, ao lado, um arquivo de texto `.inc` com os bytes de cada resultado. O build embute os `.inc` no `nexum_render`. O texto evita arquivos binários no repositório, e uma mudança aparece no diff.
- **A gravação:** cada `.inc` é escrito num arquivo temporário e trocado no fim. Uma rodada interrompida deixa os antigos inteiros ou um novo inteiro, e o teste do CA-05 acusa a diferença até a próxima rodada.
- **O teste do CA-05** compila de novo, na pasta de build, e compara o texto com os `.inc` gravados. O DXIL é comparado só no Windows, porque só lá o DXC assina o resultado, e o Direct3D 12 só existe lá.
- **A paleta de ossos** vai para a placa num buffer de leitura do shader de vértices (até 1.024 ossos por modelo, de 48 bytes cada), porque não cabe no espaço das constantes.
- **A luz** é calculada no shader de vértices, com os números do quadro (a direção, os três números do fator e a luz do corpo) nas constantes, e o recorte, no shader de pixels.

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
  | `L` | liga e desliga o fator de direção da luz; desligado, a cor fica chapada (a textura vezes a luz do corpo), como o original com a luz desligada |
  | `Home` | a câmera de volta ao começo |
  | `Esc` | fecha o visualizador |

- **As animações de 0 ou 1 chave** (central, spec das animações, seção 7.1, recomendações 2, 3, 5 e 6): uma animação de 1 chave mostra a própria chave 0. Nenhum arquivo real tem uma animação sem chaves, e o original fecharia ao desenhá-la: o visualizador a lista, o título avisa "0 chaves: o original fecharia ao desenhá-la", e o modelo fica na pose de referência (a primeira chave da primeira animação que tem chaves), nunca com os ossos na identidade. Se nenhuma animação do modelo tiver chaves, o modelo não é desenhado, e o título avisa.
- **O título:** `MuClient - monster/monster01 - animação 3 de 7 (12 chaves) - chave 4,25 - 0,25 chave por tick (não é a do jogo) - Repetir`.
- **O "carregando":** enquanto o worker lê, a janela mostra só a cor de fundo, e o título diz "carregando".
- **A captura** (`--capture ARQUIVO.png` junto com `--authoring`): sem `--model`, grava a cena de prova (CA-18); com `--model`, grava aquele modelo do cache, com a câmera do começo, no tick 10 e com α 0,5. A captura de um modelo real fica fora do repositório (INV-17) e serve para a IA e o revisor olharem.

### A luz e os materiais

As regras ficam em `Mu/Assets`, porque dependem das marcas e dos números do MU. A engine recebe só um material neutro (a mistura, a textura, os dois lados ou não, o limite do recorte, a gravação da profundidade e se o fator de direção vale) e os números da luz.

| Malha | Estado | Desenho | De onde vem |
|---|---|---|---|
| prefixo `hid` | — | fora do desenho | central (Texture Script e "Achar o arquivo") |
| letra `H` | — | fora do desenho do corpo | central (Texture Script) |
| letra `R`, ou o nome `mu_rgb_lights.jpg` | brilho | somada (`ONE, ONE`), os dois lados, testa e não grava a profundidade, sem o fator de direção; cor = textura × limitar(luz do corpo × `BlendMeshLight`, 0, 1), com `BlendMeshLight` 1; alfa do vértice 1 | central (luz e materiais, seções 4 a 6) |
| textura com canal alfa (`.OZT`) | recorte e mistura | mistura `SRC_ALPHA, 1 − SRC_ALPHA`; o pixel some se alfa da textura × alfa do vértice ≤ 0,25; os dois lados; grava e testa a profundidade | central (luz e materiais, seção 5) |
| textura sem canal alfa (`.OZJ`) | opaca | sem mistura e sem recorte, só a frente, grava e testa a profundidade | central (luz e materiais, seção 5, e "Frente do triângulo") |
| letras `N`, `S`, `DC` e `DT` | — | sem efeito no visualizador; `DC` e `DT` escrevem um aviso | central: `N` só bloqueia reflexos, `S` precisa de um deslocamento que ninguém passa, e `DC` e `DT` não aparecem nos arquivos reais |

O teste da profundidade é "menor ou igual" nos três estados. O estado vem do canal alfa da textura, e não da marca "tem buracos". Uma malha sem textura no cache usa a textura de "falta", opaca.

**O que o visualizador não usa da regra completa** (seção 8.2 da spec de luz e materiais): a malha de brilho e a força decididas pelos dados de cada item, monstro e objeto, os reflexos, o escurecimento (`Subtract`), a soma sem textura e os passes por situação. O visualizador só conhece o que está no cache: as marcas do nome da textura e o canal alfa. Fica como item provisório (abaixo), e a Wings of Elf aparece com o fundo preto.

**A luz** (central, luz e materiais, seções 1 a 4):

```
fator(N)        = max(0,8 × (N · L) + 0,4; 0,2)        // L = (1,3; 0; 2), fixo no mundo, sem normalizar
luz             = limitar(luz_do_corpo, 0, 1)          // o corte antes, como a placa de vídeo do original
cor_do_vértice  = limitar(luz × fator(N), 0, 1)        // com o fator ligado; desligado, só a luz
pixel           = textura × cor_do_vértice             // também no alfa
```

- `N` é a normal depois do skinning, girada pelo osso dela, sem normalizar, como no original (spec do `.bmd`, "Osso da normal").
- **A luz do corpo** é 0,7 nas três cores: um monstro de nível 0 num chão de luz 0,5 (0,5 + 0,2), como a central recomenda para o visualizador sem mapa. É o único número próprio da luz.
- **A conta é feita em espaço gama,** sem conversão, como no Classic (IV.9.2).
- **A luz não segue a câmera:** girar a câmera não muda a cor do modelo.

## Fontes da central usadas

Todas com a base do cliente `c405ae907` e do servidor `b53c704c6`, na pasta da central.

| Comportamento | Fonte na central | Base |
|---|---|---|
| A pose de uma chave: a matriz local (gira e depois soma a posição, `Rz × Ry × Rx`), o pai à esquerda, o vértice no espaço do osso dele, sem matriz inversa, e o osso dummy na identidade | `docs/specs/formatos/modelos-bmd.md` ("Eixos e rotações", "Pose dos ossos" e o vetor "Pose de três ossos"); `knowledge/render/2026-12-01-pose-normal-uv-e-frente.md` (`valido`) | `c405ae907` |
| O osso da normal: a normal girada pelo osso dela, sem translação e sem normalizar | `docs/specs/formatos/modelos-bmd.md` ("Osso da normal" e o vetor "Vértice e normal em ossos diferentes") | `c405ae907` |
| O avanço por tick, os modos de fim e a trava da raiz no período | `docs/specs/render/animacoes.md` ("2. O avanço e o modo de fim" e "Vetores: Avanço a 25 FPS"); `docs/specs/formatos/modelos-bmd.md` (`LockPositions`, "Na contagem do tempo") | `c405ae907` |
| A pose mostrada: os casos normal e salto, o atraso de uma chave, o LERP e o NLERP pelo caminho mais curto | `docs/specs/render/animacoes.md` ("7. A mistura das poses"); `knowledge/render/2026-12-01-texture-script-animacao-e-skinning.md` (`valido`: "A escolha da pose" e "A mistura em cada osso") | `c405ae907` |
| O pulo da mistura das rotações: fica a rotação da chave de baixo quando cada componente difere até 0,001, ou quando a soma do NLERP tem comprimento ao quadrado até 10⁻⁶ | `docs/specs/render/animacoes.md` ("7. A mistura das poses" e os vetores do NLERP), atualizada pela central em 2026-12-05 (commit `37a1ceb`); o mesmo achado do Texture Script (`valido`) | `c405ae907` |
| A luz dos modelos: L fixo no mundo, o fator de direção, o corte da luz do corpo antes de multiplicar, e quando o fator fica desligado | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seções 1 a 4 e os vetores), nova na central em 2026-12-05 (commits `37a1ceb` e `873da3a`); `knowledge/render/2026-12-05-luz-e-materiais-dos-modelos-no-classic.md` (`consolidado` desde 2026-12-09) | `c405ae907` |
| Os três estados das malhas (opaca, recorte e mistura, brilho), o limite 0,25 com "maior que", a profundidade de cada um e a força do brilho | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seções 5 a 7 e "Valores comuns de `BlendMesh` e `BlendMeshLight`"); o mesmo achado de luz (`consolidado`) | `c405ae907` |
| O que fica fora desta fatia: o brilho decidido pelos dados de cada item, monstro e objeto, os outros modos de mistura e os passes por situação, com a Wings of Elf como exemplo | `docs/specs/render/luz-e-materiais-dos-modelos.md` (seção 8, de 8.1 a 8.7), consolidada pela central em 2026-12-09 (commits `abe39cc` e `458fe1d`); `knowledge/render/2026-12-06-modos-de-mistura-fora-dos-tres-estados.md` (`consolidado`) | `c405ae907` |
| A marca "tem buracos" (alfa até 63) não liga o recorte | `docs/specs/formatos/texturas-ozj-ozt.md` (a correção de 2026-12-05 em "Marca 'tem buracos'") | `c405ae907` |
| A trava de X e Y do osso 0 | `docs/specs/formatos/modelos-bmd.md` (`LockPositions`, "Durante a animação"); o mesmo achado ("`LockPositions`: a regra completa", itens 1 a 3 e 8) | `c405ae907` |
| As animações de 0 ou 1 chave: com N ≤ 1, o quadro não anda e a chave anterior não muda; nenhum arquivo real tem N = 0, e o original fecharia ao desenhar uma; a pose recomendada para uma animação sem chaves (a de referência, nunca a identidade) e a de 1 chave no visualizador (a própria chave 0) | `docs/specs/render/animacoes.md` (seção 2, o aviso sobre N ≤ 1, e "7.1 Ações com 0 ou 1 chave", com as recomendações 1 a 6), atualizada pela central em 2026-12-10, a pedido da fatia; `docs/specs/formatos/modelos-bmd.md` ("Cada ação"); `knowledge/render/2026-12-10-acoes-com-zero-ou-uma-chave.md` (`consolidado`) | `c405ae907` |
| As costas dos triângulos e a frente | `docs/specs/formatos/modelos-bmd.md` ("Frente do triângulo") | `c405ae907` |
| O filtro e a repetição das texturas, e o sentido do U e do V | `docs/specs/formatos/texturas-ozj-ozt.md` ("Sentido do U e do V" e o último parágrafo de "Pastas por família de modelo") | `c405ae907` |
| As letras do nome no desenho (`hid`, `H`, `R`; `N`, `S`, `DC` e `DT`) | `docs/specs/formatos/texturas-ozj-ozt.md` ("Achar o arquivo" e "Texture Script"); o achado do Texture Script ("efeito de cada código") | `c405ae907` |
| O brilho aditivo (`ONE, ONE`) e a ordem de desenho: os opacos agrupados, os transparentes na ordem de envio | `docs/specs/arquitetura/especificacao-engine-propria-caminho-b.md` (I.7.1 e I.7.4), igual à cópia em `docs/referencia/` | `c405ae907` |
| Os eixos: Z para cima e a frente em −Y | `docs/specs/formatos/modelos-bmd.md` ("Eixos e rotações") | `c405ae907` |
| A pasta das texturas: a do modelo na maioria dos itens, e `Player` nos corpos | `docs/specs/formatos/texturas-ozj-ozt.md` ("Pastas por família de modelo"); `knowledge/formatos/2026-12-01-pastas-das-texturas-por-familia.md` (`valido`) | `c405ae907` |

**O que não vem da central,** e por isso não promete o visual do original: a luz do corpo fixa em 0,7 (o valor é a recomendação da central para o visualizador, mas no jogo ela vem do mapa), a velocidade padrão, a câmera, a pose entre dois ticks com o α (que é do desenho do Nexum, IV.10 da spec de referência), a troca de animação sem mistura, a pose de uma animação sem chaves (a recomendação da central, que não tem paridade, porque o original fecha), a textura de "falta", as teclas e o recorte do glTF sem a mistura. A central avisa que nada da luz e dos materiais foi testado no jogo: a comparação de imagem fica para o M3.

**A parte da central ainda sem commit** (a grade de luz do chão que passa de 1) não muda nada aqui: o visualizador não tem a grade.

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
| Números | LERP nas posições; NLERP nas rotações, trocando o sinal quando o produto escalar é negativo; o pulo: com cada um dos 4 componentes diferindo até 0,001 (sem considerar o sinal trocado), ou com a soma ponderada de comprimento ao quadrado até 10⁻⁶, fica a rotação da chave de baixo | `modelos-bmd.md`, "Eixos e rotações"; `animacoes.md`, seção 7 (2026-12-05) |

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
| rotações `(0; 0; 0; 1)` e `(0; 0; 0,0009; 0,9999996)`, fração 0,5 | `(0; 0; 0; 1)`: cada componente difere até 0,001, e fica a primeira | central (vetores do NLERP) |
| rotações `(0; 0; 0; 1)` e `(0; 0; 0,0011; 0,9999994)`, fração 0,5 | `(0; 0; 0,00055; 1,0)`: o z difere 0,0011, e o NLERP acontece | central (vetores do NLERP) |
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
| Números | a força do brilho é `limitar(luz do corpo × BlendMeshLight, 0, 1)`, com `BlendMeshLight` 1 no desenho comum | `luz-e-materiais-dos-modelos.md`, seção 6 e "Valores comuns" |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| a marca `hid` | a malha fica fora do desenho | central |
| a marca `H` | a malha fica fora do desenho do corpo | central |
| a marca `R` | a malha é somada à imagem, com os dois lados, com a força da luz do corpo (0,7 no visualizador) | central (o 0,7 é próprio) |

### Comportamento: a luz do modelo

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram a normal depois da pose, a luz do corpo e se o fator vale; sai a cor do vértice, que multiplica a textura | `luz-e-materiais-dos-modelos.md`, seções 2 a 4 |
| Ordem dos passos | a luz do corpo é cortada em [0, 1]; depois, vezes o fator; depois, outro corte em [0, 1] | idem, seção 4 ("Duas ordens de corte": vale a da placa de vídeo) |
| Tempos | a cada quadro; a luz não depende da câmera | idem, seção 1 e "Pontos fracos", item 1 |
| Limites e casos de erro | sem limite de cima no fator; o fator fica desligado na malha de brilho e com a luz do objeto desligada; L não é normalizado | idem, seções 1, 2 e 4 |
| Números | L = (1,3; 0; 2); o fator `max(0,8 × (N · L) + 0,4; 0,2)`; a luz de um monstro de nível 0 é a do chão mais 0,2 | idem, seções 1 a 3 |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| fator, N = (0; 0; 1) | 2,0 | central |
| fator, N = (1; 0; 0) | 1,44 | central |
| fator, N = (0; 1; 0) | 0,4 | central |
| fator, N = (0; 0; −1) | 0,2 (o mínimo) | central |
| fator, N = (0,6; 0; 0,8) | 2,304 | central |
| luz do corpo 0,7 (monstro de nível 0, chão 0,5), N = (1; 0; 0) | 1,008, cortado em 1,0 | central |
| luz do corpo 0,7, N = (0; 1; 0) | 0,28 | central |
| luz do corpo 0,7, N = (0; 0; −1) | 0,14 | central |
| luz do corpo 1,1 (item no chão, chão 0,9 mais 0,2), N = (0; 1; 0) | 0,40: o corte vem antes do fator (a conta antiga da CPU daria 0,44) | central |
| luz do corpo 0,7, com o fator desligado | 0,7 em qualquer N | calculado pela descrição |
| luz do corpo 0,7, a câmera girada em 90° em volta do modelo | as mesmas cores | calculado pela descrição |

### Comportamento: o estado de cada malha

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram a textura, o alfa do desenho e se a malha é de brilho; sai o estado: opaca, recorte e mistura, ou brilho | `luz-e-materiais-dos-modelos.md`, seção 5 |
| Ordem dos passos | o brilho primeiro; depois, a textura de 4 canais ou o alfa do desenho abaixo de 0,99 dão recorte e mistura; senão, opaca | idem |
| Tempos | a cada desenho | — |
| Limites e casos de erro | o pixel fica só com alfa > 0,25; a `.OZT` grava a profundidade mesmo nas bordas semitransparentes; a marca "tem buracos" não muda o estado | idem, seção 5; `texturas-ozj-ozt.md`, correção de 2026-12-05 |
| Números | o limite 0,25; a mistura `SRC_ALPHA, 1 − SRC_ALPHA`; o brilho `ONE, ONE`; o teste da profundidade "menor ou igual" | idem, seção 5 e a tabela dos estados |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| `.OZT`, alfa 63, alfa do vértice 1 | 0,247: o pixel some | central |
| `.OZT`, alfa 64, alfa do vértice 1 | 0,251: o pixel fica, misturado a 25,1% | central |
| `.OZT`, alfa 127, alfa do vértice 0,5 | 0,249: o pixel some | central |
| `.OZT` toda opaca, sem buracos | recorte e mistura, com os dois lados, e não opaca | central |
| `.OZJ`, alfa do desenho 1 | opaca, só a frente | central |
| malha `R` | brilho: soma, sem gravar a profundidade | central |

### Comportamento: a ordem de desenho

| O que a descrição precisa dizer | O que ela diz | Fonte |
|---|---|---|
| Entradas e saídas | entram os desenhos do quadro; sai a ordem em que vão à placa | I.7.4 da spec de referência |
| Ordem dos passos | os opacos agrupados por pipeline e textura; os recortados e misturados e os de brilho na ordem em que foram enviados | idem |
| Tempos | a cada quadro | — |
| Limites e casos de erro | um transparente nunca muda de lugar com outro | idem |
| Números | o brilho é `ONE, ONE` | I.7.1 |

| Entrada | Resultado esperado | De onde veio |
|---|---|---|
| enviados: brilho A, opaco B, recortado C, opaco D (B e D com a mesma textura) | B e D juntos primeiro; depois A e C, nessa ordem | calculado pela descrição |

Perguntas abertas para a central: nenhuma

**As quatro perguntas para depois,** que a primeira versão deste plano deixava para antes do M3 (a luz, a `.OZT`, o `BlendMeshLight` e o pulo do NLERP), foram respondidas pela central em 2026-12-05 e estão nas tabelas acima. A central deixou três lacunas que não tocam esta fatia: o brilho de um monstro depois de um fade-in, a cintilação acima de 25 FPS e a diferença de corte entre a placa de vídeo e a CPU na tela.

## Riscos

- **O `sdl3-shadercross` é uma versão de pré-lançamento.** É a tarefa 2, logo depois das correções. Se ele não compilar no vcpkg ou não traduzir os shaders, eu paro, registro em "Bloqueios" e trago opções (por exemplo, o DXC e o SPIRV-Cross direto, sem o tradutor).
- **O DXIL só é assinado no Windows.** O teste do CA-05 compara o DXIL só lá, e o SPIR-V e o MSL nos dois sistemas. Se o SPIR-V do Linux sair diferente do Windows, o teste passa a comparar cada formato só no sistema que o gravou, e o report explica.
- **A CI fica mais lenta** com as ferramentas de shader no vcpkg. O report traz o tempo antes e depois.
- **O buffer de leitura no shader de vértices** precisa funcionar nas placas por software da CI (lavapipe, WARP e a placa virtual do macOS). O teste do CA-12 roda em todas. Se uma não aceitar, eu paro e trago opções.
- **As placas por software podem desenhar alguns pixels diferentes nas bordas** da cena de prova. Se isso acontecer, eu paro e trago as opções, que se ligam à P-0008.
- **O SDL pode pedir memória a cada quadro** no caminho novo do desenho, e agora o contador vê isso (CA-04). Se aparecer, o plano é reservar antes; se for dentro do SDL, sem saída, eu trago o caso.
- **O tamanho dos modelos reais:** o maior modelo do cache define o tamanho dos buffers e o tempo de carga. O CA-20 mede.
- **A `.OZT` grava a profundidade mesmo nas bordas semitransparentes:** o que for desenhado depois, atrás dela, some. É assim no original (a armadilha 3 da spec de luz da central), e o visualizador não corrige. Se uma asa real parecer "cortar" o corpo atrás dela, o report mostra o caso, e a correção fica como opção do Enhanced.
- **A luz e os materiais não foram testados no jogo pela central:** eles vêm da leitura do código, com confiança alta na fórmula, nos estados e no limite 0,25. A comparação de imagem com o original continua no M3.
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
| CA-10 | testes em `Engine/Animation/Tests/` com as regras neutras e com regras de teste próprias; a tabela da central, com os números do MU, em `Games/MuOnline/Tests/ModelAnimationTest.cpp` (desde a revisão) |
| CA-11 | testes em `Engine/Animation/Tests/` com os exemplos deste plano; os vetores do pulo do NLERP, com os números do MU, em `Games/MuOnline/Tests/ModelAnimationTest.cpp` (desde a revisão) |
| CA-12 | testes em `Engine/Render/Tests/`: cenas de quadrados alinhados aos pixels, numa câmera ortográfica, movidos por ossos, comparadas com a mesma cena preenchida na CPU, em cada backend |
| CA-13 | testes em `Engine/Render/Tests/` (os três estados, o limite 0,25, a profundidade, a ordem e as costas, comparados com a CPU) e em `Games/MuOnline/Tests/` (as marcas e o canal alfa para o estado), com a sabotagem que usa a marca "tem buracos" no lugar do canal alfa |
| CA-14 | testes em `Engine/Render/Tests/` |
| CA-15 | testes do `MuClient` no CTest (as opções, os códigos de saída e um modelo de teste aberto e desenhado com `--frames`), e a verificação manual das teclas no report |
| CA-16 | um teste do `Engine/Platform` (a janela escondida) e um teste do `MuClient` (a ordem pelo log) |
| CA-17 | o teste de alocação do quadro, em `Games/MuOnline/Tests/` |
| CA-18 | a cena `visual_proof_0004_model_viewer` em `tests/visual`, com a imagem aprovada |
| CA-19 | um teste do `MuClient` no build de jogador e no de desenvolvimento, com a sabotagem |
| CA-20 | verificação manual no report: os comandos, as capturas que a IA abriu (fora do repositório) e os tempos copiados da saída |
| CA-21 | testes em `Games/MuOnline/Tests/` (os números da luz e os vetores da central, na conta da CPU) e em `Engine/Render/Tests/` (a imagem da placa igual à conta da CPU, com a câmera em dois ângulos) |
| CA-22 | testes do `muimport` (os bytes do cache iguais aos de antes e o glTF que recorta toda textura com alfa, lido pela `cgltf`), com a sabotagem que volta a recortar só com a marca |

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
