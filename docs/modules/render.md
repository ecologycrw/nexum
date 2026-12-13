# Módulo: Render

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A placa de vídeo pelo SDL GPU: escolher e ligar o backend, guardar texturas e malhas por handle, desenhar numa janela ou num alvo sem janela, e ler de volta a imagem desenhada. Há dois jeitos de desenhar um quadro: a lista de cópias da fatia 0 (limpar e copiar texturas inteiras, sem shader próprio) e, desde a fatia 4, a cena em 3D, com shaders próprios, a câmera, a profundidade, os ossos, a luz e três jeitos de misturar as malhas. O módulo não sabe de nenhum jogo: a luz e os materiais chegam como números e escolhas neutras, e quem os decide é o jogo ([MU: Assets](mu-assets.md)). As sombras, os outros passes da [IV.9.1](../referencia/especificacao-engine-propria-caminho-b.md#iv91-lista-fixa-de-passes), o Enhanced e a recompilação dos shaders com o programa aberto ainda não existem.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_render` (`Nexum::Render`) | Engine | biblioteca; liga o `Nexum::Core`, o `Nexum::Debug` (o aviso dos samplers) e o `Nexum::Platform`, e o SDL3 por dentro |
| `nexum_render_shaders` | Engine | alvo que o dev roda para compilar os shaders e gravar o resultado no repositório; existe só no build de desenvolvimento e só compila no Windows. No Linux e no macOS, ele avisa e falha ([ADR 0048](../adr/0048-shaders-compilados-no-windows.md)) |
| `nexum_render_tests` | Engine | os testes, com a placa de verdade ou a por software |

Cabeçalhos públicos em `Engine/Render/Public/Nexum/Render/`.

## Conceitos

- **Backends** (`GpuBackend.hpp`): Vulkan, Direct3D 12 e Metal. A ordem de tentativa segue o [ADR 0029](../adr/0029-sdl3-e-sdl-gpu.md): no Windows, Vulkan e depois Direct3D 12; no Linux, Vulkan; no macOS, Metal. Um nome desconhecido dá um erro claro.
- **`GpuDevice`** (`GpuDevice.hpp`): liga a placa na ordem do sistema, ou o backend forçado, e descreve o que começou: o backend, a placa e o driver. O `WaitForIdle` espera a placa terminar tudo o que recebeu; nenhum quadro o chama, e os testes de memória o chamam antes do último quadro do aquecimento (o comentário dele diz por quê).
- **`TextureStore`** (`TextureStore.hpp`): guarda um número fixo de texturas RGBA, num `HandlePool` do [Core](core.md). O `Upload` envia uma `Image` à placa; o `Release` libera, e o handle antigo passa a ser recusado. O lado máximo é 16.384 (`kMaxTextureSide`), o limite que o Direct3D 12 garante.
- **`MeshStore`** (`MeshStore.hpp`): guarda um número fixo de malhas, cada uma num buffer de vértices e num de índices (três por triângulo). O `MeshVertex` tem 36 bytes, sem folga, na mesma forma do vértice do modelo do cache ([Assets](assets.md)), sem o Render depender do Assets: a posição e a normal (3 `float` cada), o U e o V, e o osso da posição e o da normal. O `Upload` recusa uma malha sem vértices ou sem triângulos, índices que não são múltiplos de 3 ou que passam dos vértices, mais de 4 GiB e o depósito cheio. O `BoneCountOf` diz quantos ossos da paleta a malha alcança. O `Release` libera, e um quadro já enviado ainda desenha a malha.
- **`DrawList`** (`DrawList.hpp`): um quadro de cópias. É uma cor de limpeza e até 64 cópias de texturas inteiras (`kMaxBlits`), cada uma com o canto de cima à esquerda numa posição em pixels. O tamanho é fixo, a lista nunca pede memória, e o desenho só a lê.
- **`SceneList`** (`SceneList.hpp`): um quadro em 3D. A lista guarda a cor de limpeza, a câmera, a luz da cena, até 256 malhas (`kMaxDraws`) e até 4.096 ossos (`kMaxBones`); nasce com a memória reservada, e preenchê-la de novo a cada quadro nunca pede memória. O `Reset` esvazia as malhas e os ossos e mantém a câmera e a luz.
  - **A câmera** é uma matriz só, a vista e depois a projeção, montada com o `LookAt`, o `Orthographic` ou o `Perspective` do [Core](core.md).
  - **Os ossos:** o `AddBones` acrescenta os ossos de um modelo e diz onde o grupo começa. Cada `PaletteBone` tem as três linhas de uma matriz 3 × 4 (48 bytes), a mesma forma da paleta do [Animation](animation.md), sem o Render depender dele. O osso b de um vértice é o osso `firstBone` + b da lista.
  - **Cada malha** (`MeshDraw`) leva a malha, a textura, o `firstBone`, a luz da malha e o material.
  - **A luz da cena** (`SceneLight`), fixa no mundo, dá o fator de direção de cada vértice: max(escala × (N · direção) + deslocamento, mínimo), com a normal já girada pelo osso dela e sem normalizar nada. Girar a câmera não muda a cor. Com os padrões, o fator é 1.
  - **A luz da malha** (`MeshLight`): a cor da luz é cortada em [0, 1] em cada canal, multiplicada pelo fator quando o `usesDirection` vale, e cortada de novo; o alfa do vértice é o `alpha`. O pixel é o texel vezes essa cor, também no alfa. Com os padrões, o pixel é o texel.
  - **O material** (`MeshMaterial`): a mistura (`None`, que troca a cor; `Alpha`, pelo alfa do pixel; `Add`, somada, até 1 em cada canal), os dois lados ou só a frente (os cantos 0, 1 e 2 girando no sentido anti-horário na tela), se grava a profundidade e o limite do recorte (o pixel com alfa até o `cut` some, sem mudar a cor nem a profundidade; abaixo de 0, nenhum some). Toda malha testa a profundidade, "menor ou igual". Uma malha que mistura nunca muda o alfa do alvo, para a captura sair opaca. Com os padrões, a malha é opaca.
  - **A ordem de desenho** (`DrawingOrder`): primeiro as malhas que não misturam, agrupadas pelo jeito de desenhar (os lados e a profundidade) e pela textura, cada grupo na ordem em que entrou; depois as que misturam, na ordem em que entraram, nunca trocadas (os passes 3 e 6 da IV.9.1). Ela escreve num `DrawOrder` de quem chama, sem pedir memória.
- **Os shaders** (`Private/Shaders/`): o `Model.vert.hlsl` põe cada vértice pelo seu osso, gira a normal pelo osso dela e calcula a luz; o `Model.frag.hlsl` lê a textura no texel mais próximo, repetida fora de 0 a 1, com o V = 0 na linha de cima, e faz o recorte. A paleta de ossos vai num buffer de leitura do shader de vértices. Os shaders são escritos em HLSL e compilados pelo dev, com o `shadercross`, para os três formatos (SPIR-V, DXIL e MSL), e o resultado fica gravado no repositório, em arquivos de texto `.inc` que o build só embute ([ADR 0048](../adr/0048-shaders-compilados-no-windows.md)). O build de jogador não tem o tradutor.
- **`OffscreenTarget`** (`OffscreenTarget.hpp`): um alvo sem janela, usado na captura e nos testes. O `Draw` desenha uma lista de cópias, e o `DrawScene`, uma cena em 3D. O `ReadImage` espera a placa terminar e devolve a `Image`. Ele deixa no máximo 1 quadro na fila (`kFramesInFlight`): antes de gravar um quadro novo, espera a placa terminar o anterior. Com 2 quadros, como na janela, o SDL às vezes precisa de uma terceira lista de comandos, conforme a velocidade da placa, e no Metal o primeiro uso dela pede memória mesmo depois do aquecimento; com 1, ele alterna sempre as mesmas duas.
- **`WindowTarget`** (`WindowTarget.hpp`): desenha na janela, com o `Present` (cópias) ou o `PresentScene` (3D). Na cena, a profundidade acompanha o tamanho que a janela tem agora (`SceneSize`). Quando a janela não pode mostrar nada, por exemplo minimizada, o quadro é pulado (`FrameOutcome::Skipped`). A espera pela tela é a do SDL, que também deixa no máximo 2 quadros na fila.
- **O que pede memória numa cena:** a primeira cena de um alvo prepara o que a placa precisa para desenhar cenas (a profundidade em D32 ou D24, o sampler e a paleta); a primeira malha de cada jeito de desenhar (a mistura, os lados e a profundidade) cria o pipeline dele, guardado num cache de 12 lugares (`Private/PipelineCache.cpp`); e, na janela, a primeira cena depois de uma mudança de tamanho cria a profundidade nova. As outras cenas nunca pedem memória.
- **`FrameStats`** (`FrameStats.hpp`): o que um quadro pediu à placa, contado só no build de desenvolvimento (`kFrameStatsEnabled`, que vem do `NEXUM_AUTHORING`); no build de jogador, tudo fica em 0. São os samplers (cada textura ligada a um desenho com o seu sampler), os desenhos, os triângulos e as trocas de pipeline, a primeira de cada cena incluída. Só as cenas 3D contam: a limpeza e as cópias são desenhadas pelo próprio SDL. O `LastFrameStats` dos dois alvos dá as do último quadro enviado, e uma cena recusada não as muda. Os passes de um quadro se somam com o `+=`, e o `WarnAboutSamplers` escreve um aviso no log, na categoria `render`, quando o quadro passa de 2.048 samplers (`kMostSamplersPerFrame`, o limite do Direct3D 12 do [TD-0005](../TECH_DEBT.md)). Quem desenha o quadro o chama uma vez, depois do último passe.
- **Recusas antes do trabalho:** uma lista com uma malha ou uma textura que não está no depósito, ou de outro dispositivo, uma mistura que a engine não conhece e uma malha que alcança além dos ossos da lista são recusadas antes de qualquer trabalho na placa, e nada é desenhado. As partes de uma cópia que ficam fora do alvo são cortadas.
- **`MakeTestCard`** (`TestCard.hpp`): o cartão de teste de 640×480 da fatia 0, feito na CPU. Tem as 8 faixas, a escala de cinza, o "L" sobre o quadrado preto e a faixa livre embaixo.

## Como usar

A tela da fundação envia o cartão uma vez ao `TextureStore` e, a cada quadro, monta uma `DrawList` com o cartão e o quadrado. A janela usa o `WindowTarget::Present`; a captura e o teste de alocação usam o `OffscreenTarget::Draw` (`Games/MuOnline/Private/Foundation/`).

O visualizador ([MU: Viewer](mu-viewer.md)) monta uma `SceneList` a cada quadro, com a câmera dele, a luz do MU, a paleta da pose e uma `MeshDraw` por malha, com o material e a luz que [MU: Assets](mu-assets.md) dá. A janela usa o `WindowTarget::PresentScene`, e a captura, o `OffscreenTarget::DrawScene`.

Depois de mudar um HLSL, o dev roda o alvo `nexum_render_shaders` no build de desenvolvimento do Windows, compila de novo e grava os `.inc` novos junto com o HLSL no mesmo commit ([guia de desenvolvimento](../setup/DEV.md#os-shaders)).

## Fontes da central

O módulo é neutro: ele segue a fórmula e as escolhas que o jogo dá, sem saber de onde vêm. As regras do MU que ele desenha (a luz, os três estados das malhas e a ordem de desenho) estão em [MU: Assets](mu-assets.md), com as fontes. A frente dos triângulos, o filtro, a repetição e o sentido do V das texturas vêm de `docs/specs/formatos/modelos-bmd.md` ("Frente do triângulo") e de `docs/specs/formatos/texturas-ozj-ozt.md` ("Sentido do U e do V"), na base `c405ae907` da central. Os requisitos do SDL GPU 3.4.20 vêm da documentação do SDL e estão na [VISÃO](../VISION.md#piso-de-hardware).

## Invariantes relevantes

- **INV-03:** a luz e os materiais chegam como números e escolhas neutras; o módulo não sabe que são do MU.
- **INV-04:** o desenho só lê a lista e o retrato do quadro.
- **INV-10:** o SDL GPU fica atrás deste módulo.
- **INV-11:** as texturas e as malhas são acessadas por handle.
- **INV-13:** as listas e a fila de quadros não pedem memória no quadro; só a primeira cena de cada jeito de desenhar pede.
- **INV-15:** os testes que usam a placa rodam nos 3 sistemas. Na CI, a placa é feita por software.
- **INV-19:** as estatísticas do quadro só contam no build de desenvolvimento, e o build de jogador não tem o tradutor dos shaders.

## Testes

Em `Engine/Render/Tests/` (`nexum_render_tests`, com as peças comuns em `GpuFixture.hpp`):

- `GpuDriverOrderTest.cpp`, `DrawListTest.cpp`, `SceneListTest.cpp` (a ordem de desenho, os limites, os ossos e o `Reset`), `FrameStatsTest.cpp` e `TestCardTest.cpp` não usam a placa;
- `GpuDeviceTest.cpp`, `TextureStoreTest.cpp`, `MeshStoreTest.cpp`, `TextureCopyTest.cpp`, `OffscreenTargetTest.cpp`, `SceneDrawTest.cpp` e `WindowTargetTest.cpp` usam a placa de verdade, ou a placa por software na CI.

As cópias e as cenas são comparadas com a mesma imagem calculada na CPU, em cada backend que o sistema oferece: as cópias pixel a pixel, e as cenas com a luz com até 1 nível por canal (`CheckSimilarImage`). O `SceneDrawTest.cpp` cobre a profundidade, a câmera, a frente dos triângulos, os ossos de cada malha e de cada quadro, o texel mais próximo, a repetição e o V (CA-12 da fatia 4), a luz e a câmera girada (CA-21), os três estados, o recorte em 63 e 64, os dois lados e a ordem das malhas que misturam (CA-13), as recusas e as estatísticas do quadro (CA-14).

O teste `nexum_render_shaders_match` (`Tests/CheckShaders.cmake`, CA-05) compila os shaders de novo na pasta de build e confere que cada `.inc` gravado é igual, byte a byte. Ele roda no build de desenvolvimento do Windows, que compara os três formatos. No Linux e no macOS, que não têm as ferramentas, o teste aparece como pulado, nunca como aprovado.

## Itens provisórios

- [TD-0005](../TECH_DEBT.md): o defeito do Direct3D 12 com mais de 2.048 samplers; por isso o Vulkan vem primeiro no Windows.
- [TD-0021](../TECH_DEBT.md): um handle de textura não diz de qual depósito veio.
- [TD-0018](../TECH_DEBT.md): a CI só tem placas por software.
- [TD-0047](../TECH_DEBT.md): os shaders não são compilados de novo com o programa aberto.
