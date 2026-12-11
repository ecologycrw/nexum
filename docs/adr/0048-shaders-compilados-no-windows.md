---
id: 0048
titulo: Os shaders compilados pelo dev no Windows e gravados no repositório
status: aceita
data: 2026-12-11
substitui: 0047
substituida-por:
---

# ADR 0048: Os shaders compilados pelo dev no Windows e gravados no repositório

## Contexto

A [D-04 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-04--plataforma-e-gpu-sdl3--sdl-gpu) e o [ADR 0029](0029-sdl3-e-sdl-gpu.md) escolhem os shaders em HLSL, compilados offline, no build, com o `SDL_shadercross`, para os três formatos das placas de vídeo: SPIR-V (Vulkan), DXIL (Direct3D 12) e MSL (Metal). O [ADR 0033](0033-dono-de-cada-biblioteca-externa.md) dá ao `SDL_shadercross` um dono que não é um módulo: o build, que compila os shaders e nunca o põe no jogo.

O [ADR 0047](0047-shaders-compilados-pelo-dev.md), da fatia 4, passou essa compilação para o dev, no build de desenvolvimento do Windows e do Linux, e gravou os resultados no repositório. Dois problemas da versão fixada do vcpkg levaram a isso:

- **O `SDL_shadercross` depende do compilador de HLSL da Microsoft, o DXC,** e o vcpkg só tem o DXC (`directx-dxc`) para o Windows e para o Linux de 64 bits.
- **Compilar no build levaria o tradutor para todos os builds,** inclusive o de jogador, que só precisa dos resultados. O tradutor ainda é uma versão de pré-lançamento (3.0.0-preview2).

O vcpkg instala o pacote pronto da Microsoft. O pacote do Windows traz o arquivo `LICENSE-MS.txt`, com os termos de licença da Microsoft, que se aceitam pelo uso e permitem usar o programa "solely for use on Windows". O dono aceitou esses termos na T05 da fatia 4 (2026-12-09), para o uso só como ferramenta do dev. A revisão da fatia 4 (achado I-2) notou que a CI do Linux também instala e usa o pacote do Linux, que ninguém tinha lido. Na retrospectiva da fatia 4 (2026-12-11), o pacote do Linux da mesma versão (`linux_dxc_2026_09_28.x86_x64.tar.gz`, da v1.9.2609) foi lido. Ele traz o mesmo `LICENSE-MS.txt`, com a mesma frase, e a `libdxil.so`, uma biblioteca fechada da Microsoft. A tabela de licenças das notas da versão, igual à do pacote do Windows, não liga esses termos a nenhum arquivo. O dono escolheu tirar as ferramentas de shader do Linux antes do merge da fatia 4.

## Decisão

1. **O HLSL continua sendo a fonte,** em `Engine/Render/Private/Shaders/`.
2. **O dev compila, só no Windows.** No build de desenvolvimento do Windows, um alvo do `Engine/Render` roda o programa `shadercross` para cada estágio e cada formato e grava, ao lado do HLSL, um arquivo de texto `.inc` com os bytes de cada resultado. Cada `.inc` é escrito num arquivo temporário e trocado inteiro no fim. No build de desenvolvimento do Linux e do macOS, o alvo só diz onde ele roda.
3. **Os resultados ficam gravados no repositório.** O build dos 3 sistemas, inclusive o de jogador, só embute os `.inc` no `nexum_render` e não precisa de nenhuma ferramenta de shader. O desenho é o mesmo nos 3 sistemas.
4. **Um teste confere os arquivos gravados:** no build de desenvolvimento do Windows, ele compila de novo, na pasta de build, e compara os três formatos byte a byte com os `.inc`. No Linux e no macOS, o teste é pulado e aparece como pulado, nunca como aprovado.
5. **As ferramentas ficam numa opção do `vcpkg.json`,** a `shader-tools`, com o `sdl3-shadercross`, o `directx-dxc` e o `spirv-cross`, cada um só no Windows. Os presets de desenvolvimento do Windows ligam a opção; os do build de jogador, os do Linux e os do macOS, nunca. Nenhum código do Nexum inclui ou liga essas bibliotecas: o build só roda o programa `shadercross`, como o dono do ADR 0033 já dizia.
6. **A compilação com o programa aberto,** que a D-04 prevê para o hot-reload do build de desenvolvimento ([IV.18](../referencia/especificacao-engine-propria-caminho-b.md#iv18-diagnóstico-e-ferramentas-de-desenvolvimento)), fica para depois, como item provisório com destino no M3.

O resto do ADR 0029 continua valendo. Este ADR substitui o 0047: a decisão é a mesma, só que as ferramentas e o teste ficam apenas no Windows.

## Consequências

- **Melhor:** o pacote do DXC só é usado no Windows, como os termos da Microsoft permitem.
- **Melhor:** o build de jogador, o do Linux e o do macOS não dependem do DXC nem do tradutor de pré-lançamento, e a primeira configuração do Linux fica mais rápida.
- **Melhor:** os `.inc` são texto, então uma mudança nos shaders aparece no diff, e o repositório não guarda arquivos binários.
- **Melhor:** a versão das ferramentas vem da linha de base fixada do vcpkg, e o teste do Windows acusa um `.inc` desatualizado.
- **Pior:** quem muda um HLSL precisa de um computador com Windows para rodar o alvo e gravar os `.inc` no mesmo commit. O esquecimento só é pego no Windows, pelo teste e pela CI.
- **Pior:** trocar a linha de base do vcpkg pode mudar os bytes gerados. Nesse caso, o teste falha até o dev compilar de novo e gravar os `.inc`.
- **Pior:** a primeira configuração de um build de desenvolvimento no Windows demora mais, porque o vcpkg compila o tradutor e o `spirv-cross`. As seguintes usam o cache do vcpkg.
- **Exigido:** as três bibliotecas e as que vêm junto com elas ficam registradas no [THIRD_PARTY](../THIRD_PARTY.md), com as licenças lidas nos pacotes.

## Alternativas consideradas

- **Manter o Linux, como no ADR 0047:** a CI do Linux continuaria usando, em toda rodada, um pacote cujos termos permitem o uso só no Windows.
- **Compilar o DXC a partir do código aberto, no Linux:** o código aberto do DXC tem a licença do LLVM, mas o vcpkg só instala o pacote pronto, e compilá-lo é do tamanho de compilar o LLVM. Fica como saída se um dev precisar mudar os shaders no Linux.
- **Outro compilador de HLSL no Linux:** seriam dois caminhos para a mesma coisa, e os bytes gerados não bateriam com os do Windows.
- **Compilar no build, como diz o ADR 0029:** no macOS não há DXC no vcpkg, e o build de jogador teria de instalar o tradutor só para gerar arquivos que não mudam.
- **Usar o DXC e o SPIRV-Cross diretamente, sem o `SDL_shadercross`:** o tradutor já segue a organização dos recursos que o SDL GPU espera em cada backend, e refazê-la à mão seria trabalho a mais. Continua como a saída se a versão de pré-lançamento falhar.
- **Gravar os resultados em arquivos binários:** precisariam do mesmo passo para entrar no programa, e uma mudança não apareceria no diff.
- **Compilar quando o jogo abre:** poria o tradutor e o DXC dentro do jogo, que é distribuído também para o Linux e o macOS.
