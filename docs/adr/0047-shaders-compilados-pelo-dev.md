---
id: 0047
titulo: Os shaders compilados pelo dev e gravados no repositório
status: substituida
data: 2026-12-09
substitui:
substituida-por: 0048
---

# ADR 0047: Os shaders compilados pelo dev e gravados no repositório

## Contexto

A [D-04 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-04--plataforma-e-gpu-sdl3--sdl-gpu) e o [ADR 0029](0029-sdl3-e-sdl-gpu.md) escolhem os shaders em HLSL, compilados offline, no build, com o `SDL_shadercross`, para os três formatos das placas de vídeo: SPIR-V (Vulkan), DXIL (Direct3D 12) e MSL (Metal). O [ADR 0033](0033-dono-de-cada-biblioteca-externa.md) dá ao `SDL_shadercross` um dono que não é um módulo: o build, que compila os shaders e nunca o põe no jogo.

A fatia 4 é a primeira a escrever shaders, e a versão fixada do vcpkg mostrou dois problemas para compilar no build:

- **O `SDL_shadercross` depende do compilador de HLSL da Microsoft, o DXC,** e o vcpkg só tem o DXC (`directx-dxc`) para o Windows e para o Linux de 64 bits. No macOS, o build não teria como compilar os shaders.
- **Compilar no build levaria o tradutor para todos os builds,** inclusive o de jogador, que só precisa dos resultados. O tradutor ainda é uma versão de pré-lançamento (3.0.0-preview2).

O dono aprovou esta decisão junto com a spec da [fatia 4](../../specs/0004-visualizador/spec.md) (decisão 2), em 2026-12-05.

## Decisão

1. **O HLSL continua sendo a fonte,** em `Engine/Render/Private/Shaders/`.
2. **O dev compila.** No build de desenvolvimento do Windows e do Linux, um alvo do `Engine/Render` roda o programa `shadercross` para cada estágio e cada formato e grava, ao lado do HLSL, um arquivo de texto `.inc` com os bytes de cada resultado. Cada `.inc` é escrito num arquivo temporário e trocado inteiro no fim.
3. **Os resultados ficam gravados no repositório.** O build dos 3 sistemas, inclusive o de jogador, só embute os `.inc` no `nexum_render` e não precisa de nenhuma ferramenta de shader.
4. **Um teste confere os arquivos gravados:** ele compila de novo, na pasta de build, e compara byte a byte com os `.inc`. O SPIR-V e o MSL são comparados no Windows e no Linux, e o DXIL, só no Windows, o único sistema com o Direct3D 12, que usa o DXIL. No macOS, o teste é pulado e aparece como pulado, nunca como aprovado.
5. **As ferramentas ficam numa opção do `vcpkg.json`,** a `shader-tools`, com o `sdl3-shadercross`, o `directx-dxc` e o `spirv-cross`, cada um só no Windows e no Linux de 64 bits. Os presets de desenvolvimento do Windows e do Linux (todos os que têm o modo de autoria) ligam a opção; os do build de jogador e os do macOS, nunca. Nenhum código do Nexum inclui ou liga essas bibliotecas: o build só roda o programa `shadercross`, como o dono do ADR 0033 já dizia.
6. **A compilação com o programa aberto,** que a D-04 prevê para o hot-reload do build de desenvolvimento ([IV.18](../referencia/especificacao-engine-propria-caminho-b.md#iv18-diagnóstico-e-ferramentas-de-desenvolvimento)), fica para depois, como item provisório com destino no M3.

O resto do ADR 0029 continua valendo. Este ADR muda só o "no build" do item dos shaders: eles continuam compilados offline, mas pelo dev, e o build só os usa.

## Consequências

- **Melhor:** o build do macOS e o build de jogador não dependem do DXC nem do tradutor de pré-lançamento.
- **Melhor:** os `.inc` são texto, então uma mudança nos shaders aparece no diff, e o repositório não guarda arquivos binários.
- **Melhor:** a versão das ferramentas vem da linha de base fixada do vcpkg, e o teste acusa um `.inc` desatualizado.
- **Pior:** quem muda um HLSL precisa rodar o alvo e gravar os `.inc` no mesmo commit. O esquecimento só é pego no Windows e no Linux, pelo teste e pela CI.
- **Pior:** trocar a linha de base do vcpkg pode mudar os bytes gerados. Nesse caso, o teste falha até o dev compilar de novo e gravar os `.inc`.
- **Pior:** a primeira configuração de um build de desenvolvimento no Windows ou no Linux demora mais, porque o vcpkg compila o tradutor e o `spirv-cross`. As seguintes usam o cache do vcpkg.
- **Exigido:** as três bibliotecas e as que vêm junto com elas ficam registradas no [THIRD_PARTY](../THIRD_PARTY.md), com as licenças lidas nos pacotes instalados.

## Alternativas consideradas

- **Compilar no build, como diz o ADR 0029:** no macOS não há DXC no vcpkg, e o build de jogador teria de instalar o tradutor só para gerar arquivos que não mudam.
- **Compilar no build do Windows e do Linux, e gravar no repositório só o MSL para o macOS:** seriam dois caminhos para a mesma coisa, e o macOS continuaria dependendo de arquivos gerados em outro sistema.
- **Usar o DXC e o SPIRV-Cross diretamente, sem o `SDL_shadercross`:** o tradutor já segue a organização dos recursos que o SDL GPU espera em cada backend, e refazê-la à mão seria trabalho a mais. Continua como a saída se a versão de pré-lançamento falhar.
- **Gravar os resultados em arquivos binários:** precisariam do mesmo passo para entrar no programa, e uma mudança não apareceria no diff.
- **Compilar quando o jogo abre:** poria o tradutor e o DXC dentro do jogo, e o macOS continuaria sem o DXC.
