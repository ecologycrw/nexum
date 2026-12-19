# Bibliotecas de terceiros

Toda biblioteca do `vcpkg.json` fica registrada aqui com a licença dela ([ADR 0021](adr/0021-repositorio-publico-mit.md)). A checagem `structure` recusa uma biblioteca sem registro e um registro sem biblioteca. Uma biblioteca nova precisa da aprovação do dono.

## Em uso

| Biblioteca | Licença | Para quê | Entra no jogo distribuído |
|---|---|---|---|
| `sdl3` | zlib; um cabeçalho do OpenGL ES usa Apache-2.0 | janela, entrada, placa de vídeo (o SDL GPU, com Vulkan, Direct3D 12 e Metal), leitura e gravação de PNG e pastas do usuário | sim |
| `asio` | BSL-1.0 | as conexões TCP, atrás do `Engine/Net` (o Asio standalone 1.38.2, sem a Boost, usado só com códigos de erro) | sim |
| `tl-expected` | CC0-1.0 | devolver erros por valor (`Result<T>`) | sim |
| `doctest` | MIT | testes automáticos | não |
| `glm` | MIT (o projeto também oferece a Happy Bunny License; o Nexum usa a MIT) | a matemática da engine (vetores, matrizes e rotações), na versão 1.0.3, só pelos cabeçalhos e atrás do cabeçalho de matemática do Core ([ADR 0033](adr/0033-dono-de-cada-biblioteca-externa.md)) | sim |
| `libjpeg-turbo` | IJG e BSD-3-Clause; a parte SIMD usa a Zlib, que as duas cobrem | abrir o JPEG das texturas, na versão 3.2.1, só no `muimport` ([ADR 0044](adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md)) | não |
| `cgltf` | MIT | conferir, só nos testes do `muimport`, o glTF que ele escreve, na versão 1.15 ([ADR 0044](adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md)) | não |
| `imgui` | MIT; as duas fontes de letras que vêm dentro dele (ProggyClean e ProggyForever) também usam a MIT, e os três arquivos do stb que ele traz (`imstb_*.h`) deixam escolher entre a MIT e o domínio público | as janelas das ferramentas de autoria: o Dear ImGui 1.93.0, no ramo das janelas acopláveis (a opção `docking-experimental`), sem os ligadores do pacote. Só o build de desenvolvimento o usa, só pelo `Engine/Authoring`, a casca das ferramentas de autoria ([ADR 0049](adr/0049-imgui-no-engine-authoring.md)) | não |
| `yyjson` | MIT | ler JSON, como o arquivo de dados dos personagens e dos monstros (fatia 6), na versão 0.13.0. Só a leitura e a conversão de números própria dele, que não depende do idioma do sistema (as opções `reader` e `fast-fp-conv`), sem a gravação e sem o JSON fora do padrão (comentários, vírgula sobrando, `NaN` e infinito). Só o `Engine/Core` o usa, atrás de um leitor neutro ([ADR 0050](adr/0050-dados-dos-personagens-e-dos-monstros.md)) | sim |

As licenças das bibliotecas acima foram lidas nos pacotes instalados pelo vcpkg (`share/<biblioteca>/copyright`); no `imgui`, esse arquivo junta a licença do ImGui e as das duas fontes, e a dos arquivos do stb está no fim de cada um. A `glm`, a `libjpeg-turbo` e a `cgltf` foram aprovadas pelo dono com a spec da fatia 3 (decisão 2); o `imgui`, com a spec da fatia 5 (decisão 3); e o `yyjson`, com a spec da fatia 6 (decisão 1).

**Trazidas por outra biblioteca.** O vcpkg instala estas duas junto com a `libjpeg-turbo`. A parte TurboJPEG dela, que também lê e grava PNG, liga as duas. Elas não estão no `vcpkg.json` e só podem entrar no `muimport`, nunca no jogo distribuído:

- **zlib 1.4** (Zlib);
- **libspng 0.7.4** (BSD-2-Clause e libpng-2.0).

**Se o `muimport` for distribuído um dia,** a documentação dele precisa da frase pedida pela licença do IJG ("This software is based in part on the work of the Independent JPEG Group") e dos textos da BSD-3-Clause da `libjpeg-turbo` e da BSD-2-Clause da `libspng`, porque elas ficam dentro do programa. Hoje ele só existe no build de desenvolvimento e não é distribuído.

No Windows, para compilar a `libjpeg-turbo`, o vcpkg baixa também o montador NASM. Ele é só uma ferramenta do build e não entra em nenhum programa.

## Opcionais

Ficam numa opção (*feature*) do `vcpkg.json` e só entram no build quando ela é ligada. A checagem `structure` confere esta tabela como a de cima: uma biblioteca de uma opção precisa de registro com a licença, e a recusa diz qual opção a trouxe ([P-0005](PROPOSALS.md)).

| Biblioteca | Licença | Opção do `vcpkg.json` | Para quê | Entra no jogo distribuído |
|---|---|---|---|---|
| `tracy` | BSD-3-Clause, BSD-2-Clause e MIT | `profiler` | o profiler, na versão 0.15.0, atrás do `Engine/Debug`. Entra só no build de desenvolvimento e só com `NEXUM_PROFILER=ON`, no modo "sob demanda", sem as ferramentas gráficas e sem o tratador de falhas. Aprovado pelo dono na fatia 0 | não |
| `sdl3-shadercross` | Zlib | `shader-tools` | traduzir o HLSL dos shaders para SPIR-V, DXIL e MSL, na versão 3.0.0-preview2, de pré-lançamento. Só o programa `shadercross` é usado, pelo build de desenvolvimento do Windows, e nenhum código do Nexum inclui a biblioteca ([ADR 0048](adr/0048-shaders-compilados-no-windows.md)) | não |
| `directx-dxc` | NCSA (a licença do LLVM), e MIT num cabeçalho; o pacote traz também os termos de licença da Microsoft (veja abaixo) | `shader-tools` | o compilador de HLSL da Microsoft, que o `shadercross` usa, na versão v1.9.2609 (2026-09-29). O vcpkg instala o pacote pronto da Microsoft | não |
| `spirv-cross` | Apache-2.0 | `shader-tools` | traduzir o SPIR-V para o MSL do macOS, dentro do `shadercross`, na versão 1.4.363.0 | não |

**As ferramentas de shader** ficam só nos presets de desenvolvimento do Windows, nunca no build de jogador, no Linux nem no macOS, e nenhum arquivo delas entra no repositório ou no jogo: entram só os shaders compilados ([ADR 0048](adr/0048-shaders-compilados-no-windows.md)). As três foram aprovadas pelo dono com a spec da fatia 4 (decisão 2). As licenças foram lidas nos pacotes instalados pelo vcpkg e, no `directx-dxc`, também nos pacotes da Microsoft para o Windows e para o Linux, porque o vcpkg registra só a licença do LLVM:

- **O `directx-dxc`:** a tabela de licenças das notas da versão, dentro do pacote, diz que a MIT vale para o `d3d12shader.h` e a licença do LLVM (NCSA), para todos os outros arquivos. O pacote traz também o arquivo `LICENSE-MS.txt`, com os termos de licença da Microsoft, que a tabela não atribui a nenhum arquivo. Esses termos se aceitam pelo uso, permitem o uso "solely for use on Windows" e proíbem a engenharia reversa e a redistribuição do pacote. O dono aceitou os termos, para o uso só como ferramenta do dev, na T05 da fatia 4 (2026-12-09). O pacote do Linux da mesma versão, lido na retrospectiva da fatia 4 (2026-12-11), traz o mesmo `LICENSE-MS.txt`, com a mesma frase, e a `libdxil.so`, uma biblioteca fechada da Microsoft. Por isso, desde então, as ferramentas de shader ficam só no Windows. Desde a v1.9.2609, o compilador assina o DXIL com o validador interno e não usa mais o `dxil.dll`, que continua no pacote. A licença do LLVM lista ainda as dependências do build e dos testes do próprio DXC (o googletest, com a BSD-3-Clause, e um script do Autoconf, com a GPL-2.0 e a exceção do Autoconf), que não estão nos programas do pacote.
- **Trazida pelo `spirv-cross`:** a `spirv-headers` 1.4.363.0, com a licença da Khronos, no estilo da MIT; a documentação dela usa a CC-BY-4.0. Ela não está no `vcpkg.json` e só entra com a opção `shader-tools`.
- **O SDL3,** que o `sdl3-shadercross` também pede, já está na tabela de cima.

## Conteúdo de terceiros fora do vcpkg

Arquivos de outros projetos guardados no próprio repositório, cada um com a licença ao lado. A checagem `structure` não confere esta lista, porque ela não vem do `vcpkg.json`.

- **OpenMU, as definições de pacotes** (MIT, Copyright 2017 MUnique): os XML de pacotes, o `CommonEnums.xml`, o `PacketHeaders.xml` e o esquema `PacketDefinitions.xsd`, da base `b53c704c6`, em [`third_party/openmu`](../third_party/openmu/README.md), com o aviso da licença. O `packetgen` lê esses arquivos no build e gera o código dos pacotes. O código gerado entra no jogo distribuído. Aprovado pelo dono com a spec da fatia 1.
- **OpenMU, o mapa e o nível dos 20 monstros do M1** (MIT, Copyright 2017 MUnique): os valores da inicialização da versão 0.75 do servidor, da base `b53c704c6`, que a central de conhecimento leu bloco a bloco (seções 8.1 e 8.2 da spec das animações), nos campos `map` e `level` de cada monstro de [`Games/MuOnline/Data/characters.json`](../Games/MuOnline/Data/characters.json), com a fonte no `source` de cada um. Nenhum arquivo do OpenMU é copiado, e a licença está em [`third_party/openmu/LICENSE`](../third_party/openmu/LICENSE). O build copia o arquivo para a pasta `data` ao lado do `MuClient`, então os valores entram no jogo distribuído. Decisão do dono na T11 da fatia 6, em 2026-12-18 ([ADR 0050](adr/0050-dados-dos-personagens-e-dos-monstros.md)).
- **OpenMU, a gravação de referência** (MIT, Copyright 2017 MUnique): o que o OpenMU 0.10.1 local enviou em cerca de 20 segundos no mundo, gravado pelo `MuClient`, em [`Games/MuOnline/Tests/Recordings`](../Games/MuOnline/Tests/Recordings/README.md), com o aviso da licença, e a cópia igual da semente `Games/MuOnline/Tests/FuzzSeeds/Recording/openmu-two-players.bin`. Só os testes a usam, e ela não entra no jogo distribuído. Aprovado pelo dono com a spec da fatia 2 (decisão 5).

## Planejadas

Previstas pela spec (Apêndice D), cada uma na fatia que precisar dela. A licença é conferida na versão adotada antes de entrar. O dono de cada uma está no [ADR 0033](adr/0033-dono-de-cada-biblioteca-externa.md). O [ADR 0043](adr/0043-ferramentas-de-cada-jogo.md) só muda a pasta do `MuImport` nessa tabela, para `Games/MuOnline/Tools/MuImport`.

- SDL_ttf (zlib): texto. Estava prevista para o M1, mas o texto das ferramentas do M1 vai pelo ImGui: entra na fatia que precisar dela.
- KTX-Software (Apache 2.0) e stb_image: previstas para o importador, ficam de fora por enquanto. O Nexum escreve e lê só a parte do KTX2 de que precisa, e o JPEG é aberto pela `libjpeg-turbo` ([ADR 0044](adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md)).
- meshoptimizer (MIT): o importador. Estava prevista para o M1, mas o importador da fatia 3 não precisou dela: entra na fatia que precisar.
- EnTT (MIT): o armazenamento das entidades, atrás da fachada `World`. Entra na primeira fatia que precisar de entidades, no máximo no M4 ([TD-0029](TECH_DEBT.md)).
- RmlUi (MIT) e FreeType (FTL, que pede crédito): a interface. Entram no M6.
- HarfBuzz ("Old MIT"), se o texto precisar de montagem: M6.
- miniaudio (domínio público ou MIT-0): o áudio. Entra no M7.

## Candidatas

Ainda **não aprovadas**: nenhuma está no `vcpkg.json` nem entra no build. As condições estão no [ADR 0039](adr/0039-audio-com-catalogo-proprio.md).

- libvorbis e libogg (licença provavelmente BSD, **não confirmada**): ler as músicas em Ogg Vorbis no M7. Dependem da conferência das versões, das licenças e das falhas conhecidas, dos testes de leitura, streaming e recomeço, do fuzzing e de uma aprovação separada do dono.
- stb_vorbis (MIT ou domínio público, conferida só na cópia 1.22 do laboratório): a alternativa, se elas não passarem. Pede as correções de segurança conferidas, os mesmos testes e uma nova aprovação do dono.

Bibliotecas com licença GPL não entram no jogo distribuído.

As ferramentas usadas só no desenvolvimento, como compiladores e analisadores, não entram no jogo e só ficam nesta lista quando vêm pelo `vcpkg.json`, como as ferramentas de shader. O servidor de teste também fica fora: a imagem `munique/openmu:0.10.1` do Docker (OpenMU, MIT) é só citada, pela impressão digital, em `tests/integration/openmu/compose.yaml`. O Docker a baixa no computador de quem testa, e ela nunca entra no repositório nem no jogo.
