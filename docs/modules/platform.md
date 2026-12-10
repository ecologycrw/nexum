# Módulo: Platform

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

Tudo o que fala com o sistema operacional pelo SDL, menos a placa de vídeo: a entrada do programa, os eventos, o teclado e o mouse, o vídeo, a janela, a espera precisa, a linha do terminal lida sem eco, a leitura e a gravação de PNG, em arquivo e na memória, a leitura e a escrita de um arquivo inteiro, o estado de um caminho, o log do SDL e o modo das falhas no Windows. O SDL só aparece aqui e no [Render](render.md). O texto digitado, com o IME, e a camada de ações ainda não existem.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_platform` (`Nexum::Platform`) | Engine | biblioteca; liga o `Nexum::Core` e o `Nexum::Debug`, e o SDL3 por dentro |

Cabeçalhos públicos em `Engine/Platform/Public/Nexum/Platform/`.

## Conceitos

- **`Application` e `RunApplication`** (`Application.hpp`): o programa é uma `Application`, com uma chamada por quadro (`Iterate`) e uma por evento (`OnEvent`). As duas respondem continuar, sucesso ou falha. O `RunApplication` entrega o programa ao SDL pelos *main callbacks* e devolve o código de saída: 0 no sucesso e 1 na falha. Só um programa roda por vez.
- **Eventos** (`Event`): `QuitRequested`, `WindowResized` (com o tamanho em pixels), `WindowMinimized`, `WindowRestored` e `WindowCloseRequested`, cada evento de janela com o id da janela. A entrada chega como `KeyPressed` (com o `repeated` quando a tecla segurada se repete) e `KeyReleased`, `MouseButtonPressed` e `MouseButtonReleased`, `PointerMoved` (com o `motion`, o quanto andou) e `WheelTurned` (com o `wheel`, como o sistema dá: y para longe de quem usa, e ao contrário com a rolagem natural). O `window` é a janela com o teclado ou sob o ponteiro, e o `pointer` fica em pixels da área de desenho, a partir do canto de cima à esquerda, com y para baixo.
- **As teclas e os botões** (`Input.hpp`): o `Key` é a tecla pela posição no teclado, qualquer que seja a letra que o layout do sistema imprime nela, como pede a IV.1 da spec de referência (as teclas separadas do texto). Cada tecla tem o nome da tecla do layout americano naquele lugar e o número do padrão USB (a página 0x07 das HID Usage Tables), que é o mesmo em todo sistema: são 106, com as letras, os números, as setas, as de edição, o teclado numérico, as dos teclados ISO, ABNT2 e JIS, e os modificadores. As outras não chegam ao programa. O SDL numera as teclas do mesmo jeito, e a compilação confere cada número da lista com o cabeçalho do SDL. O `MouseButton` tem o esquerdo, o do meio, o direito e os dois laterais.
- **`SendSyntheticInput`** (`Application.hpp`): manda uma tecla, um botão, um movimento ou um giro da roda ao programa que está rodando, como se viesse do sistema, pelo mesmo caminho e entre dois quadros. É assim que os testes conferem a entrada sem ninguém no teclado. Os outros eventos, uma tecla ou um botão fora das listas e um número que não é finito são recusados.
- **`VideoSystem`** (`VideoSystem.hpp`): liga o vídeo do SDL enquanto existe, e diz o driver de vídeo (`windows`, `x11`...).
- **`Window`** (`Window.hpp`): abre a janela, dá o tamanho em pixels e o id, muda o tamanho e pede o fechamento, com o mesmo efeito do botão de fechar. Lados zero ou maiores que 16.384 são recusados. O `IsVisible` diz se a janela aparece na tela: não aparece minimizada, escondida ou coberta por outras (nem todo sistema avisa quando ela está coberta). A alça nativa da janela só é aberta pelo [Render](render.md).
- **`WaitFor`** (`Wait.hpp`): para a thread por pelo menos o tempo pedido, com o temporizador mais preciso do sistema (o `SDL_DelayNS`). Quando a janela não aparece na tela, o laço do `MuClient` não envia o quadro para a placa e usa essa espera até o próximo tick.
- **`ReadHiddenLine`** (`Terminal.hpp`): mostra o pedido e lê uma linha do terminal sem eco, como a senha do `MuClient`, sem o fim de linha. Quando a entrada não é um terminal (um arquivo ou um pipe), lê a linha como ela vem, porque nada a mostra; é assim que os testes dão a senha. Uma entrada que acaba antes de uma linha é um erro.
- **PNG** (`Png.hpp`): o `LoadPng` e o `SavePng` convertem para `Image` RGBA e de volta. As imagens vazias e as maiores que 16.384 pixels de lado (`kMaxPngSide`) são recusadas. O `LoadPng` confere o tamanho no cabeçalho do PNG antes de ler os pixels, então um arquivo pequeno que declara uma imagem enorme é recusado sem pedir a memória dela. Depois, ele percorre os blocos do arquivo, lendo só o tamanho e o tipo de cada um, e recusa um bloco que declara mais bytes do que o arquivo ainda tem, ou um arquivo que termina antes do bloco IEND. O SDL reserva a memória pelo tamanho que o bloco declara, antes de ver se os dados existem: um arquivo de 84 bytes chegou a pedir 2 GiB no fuzzing. Hoje ele só lê arquivos de confiança: as imagens aprovadas e as capturas do próprio Nexum. O `DecodePng` lê um PNG que já está na memória, com as mesmas conferências, e o `ReadPngSize` dá o tamanho que o cabeçalho declara, pelos primeiros 24 bytes. O `EncodePng` grava a imagem como os bytes de um PNG, na memória, com os mesmos limites do `SavePng`, para um PNG que vai dentro de outro arquivo, como as texturas do glTF do [muimport](muimport.md).
- **O estado de um caminho** (`PathStatus.hpp`): o `ReadPathStatus` diz o tipo (arquivo, pasta ou outro), o tamanho e a data da última mudança do conteúdo, em nanossegundos desde 1970 (no Windows, com a precisão de 100 ns), sem abrir o arquivo. Um link simbólico não é igual em todos os sistemas: no Linux e no macOS, o SDL o segue; no Windows, dá o estado do próprio link. Quem precisa saber se o caminho é um link pergunta antes ao `std::filesystem::symlink_status`, como o `muimport` faz. Um caminho que não existe, ou que o sistema não consegue ler, é recusado com o motivo do sistema, e o motivo nunca cita o caminho: quem chama o cita, para uma ferramenta poder deixar a pasta do dev fora da saída. O `muimport` usa o estado de cada arquivo para provar que a instalação não mudou durante um comando. Ele vem do SDL (`SDL_GetPathInfo`) porque as funções de tamanho e de data do `std::filesystem` disparam um alarme falso da análise estática no MSVC.
- **Arquivo inteiro** (`FileBytes.hpp`): o `ReadFileBytes(caminho, limite)` lê o conteúdo inteiro de um arquivo. Ele confere o tamanho primeiro: um arquivo maior que o limite é recusado ("the file CAMINHO has N bytes, more than the limit of L") antes de qualquer byte ser lido e antes de pedir memória para o conteúdo, então um arquivo de fora nunca pede mais memória do que quem chama permite. O `ReadFileStart(caminho, quantos)` lê só os primeiros bytes de um arquivo, ou o arquivo inteiro quando ele é menor, e só pede memória para eles: o `muimport` o usa para ler o cabeçalho de um resultado do cache sem ler o resto. O `WriteFileBytes(caminho, bytes)` escreve os bytes como o conteúdo inteiro, trocando o arquivo se ele existir, e só responde depois de fechar o arquivo, então um disco cheio também é um erro. Os três esperam pelo disco, por isso nunca rodam dentro do quadro (INV-06). Os caminhos em UTF-8 funcionam também no Windows, pelo SDL.
- **`SdlLogRoute`** (`SdlLogRoute.hpp`): enquanto existe, as mensagens do SDL vão para o log da engine, na categoria `sdl` ou numa por área (`sdl.gpu`, `sdl.video`...). As rotas podem se aninhar e terminar fora de ordem.
- **Falhas como texto** (`FailureReports.hpp`): com a variável `NEXUM_FAILURES_AS_TEXT` ligada, que os presets de teste ligam, o Windows escreve as falhas do `abort` e dos asserts da biblioteca do C como texto, em vez de abrir uma janela e ficar parado. Nos outros sistemas, não faz nada.
- **`PlatformInfo`** (`PlatformInfo.hpp`): o sistema operacional atual e a versão do SDL.

## Como usar

O `MuClient` (`Games/MuOnline/App/Private/Main.cpp`) chama o `WriteFailuresAsTextWhenAsked` na primeira linha e depois o `RunApplication` com a `FoundationApp`. O começo do vídeo e da placa, que a janela e a captura usam, fica em `Games/MuOnline/App/Private/ClientStart.cpp`. A gravação do `MuClient` usa o `ReadFileBytes` e o `WriteFileBytes` antes da janela e depois do último quadro ([MU: Recording](mu-recording.md)). O `muimport` também chama o `WriteFailuresAsTextWhenAsked` na primeira linha e usa o `EncodePng` e o `ReadPathStatus` ([muimport](muimport.md)).

## Fontes da central

Não se aplica: o módulo não reproduz nada do original.

## Invariantes relevantes

- **INV-10:** o SDL fica atrás deste módulo e do Render.
- **INV-08:** o leitor de PNG nunca abre um arquivo original do jogo.
- **INV-06:** a leitura e a escrita de arquivos e o estado de um caminho esperam pelo disco e ficam fora do quadro.
- **INV-12:** os tamanhos de janela, de imagem e de arquivo e os argumentos são validados.
- **INV-14:** os erros voltam por valor (`Result`).
- **INV-15:** a janela é testada no Windows, no Linux (X11, dentro do Xvfb) e no macOS.

## Testes

Em `Engine/Platform/Tests/` (`nexum_platform_tests`): `ApplicationTest.cpp` (os quadros, os códigos de saída e os eventos com uma janela de verdade), `InputTest.cpp` (as teclas, os botões, o ponteiro e a roda mandados pelo `SendSyntheticInput` e recebidos iguais, todas as 106 teclas e só elas, e as recusas), `WindowTest.cpp`, `WaitTest.cpp`, `VideoSystemTest.cpp`, `PngTest.cpp` (inclusive um PNG feito fora do Nexum, que confere a ordem dos canais, e o PNG gravado na memória, com os mesmos bytes do arquivo e os mesmos limites), `PathStatusTest.cpp` (o tipo e o tamanho de um arquivo e de uma pasta, a data que acompanha a mudança do conteúdo e o caminho que não existe, recusado sem ser citado), `FileBytesTest.cpp` (a leitura inteira, a ida e a volta, o limite e o arquivo do tamanho exato dele, o arquivo vazio, o arquivo que falta, a troca do conteúdo, a pasta que não existe e um nome com letras fora do ASCII), `SdlLogRouteTest.cpp`, `FailureReportsTest.cpp`, `PlatformInfoTest.cpp`. A recusa do arquivo grande demais sem pedir memória para o conteúdo tem um programa próprio, com o contador de memória (`FileBytesAllocationTest.cpp`, teste `nexum_platform_file_bytes_allocation_tests`). A leitura sem eco também tem um programa próprio (`HiddenLineTest.cpp`), que o teste `nexum_platform_hidden_line_tests` roda com várias entradas pelo `CheckHiddenLine.cmake`: os fins de linha LF e CRLF, uma entrada sem fim de linha, só a primeira linha lida, a entrada vazia e a linha longa demais. Esconder o que se digita num terminal de verdade só se confere à mão, no teste do dono. O `LoadPng` tem um alvo de fuzzing (`LoadPngFuzzTest.cpp`, com as sementes em `FuzzSeeds/LoadPng`, inclusive o cabeçalho que declara uma imagem enorme e o bloco que declara 1 GiB num arquivo de 84 bytes). Minimizar e restaurar não têm teste automático, porque o Xvfb da CI não tem gerenciador de janelas; isso se confere à mão, no teste do dono. A conversão do ponteiro de pontos para pixels também não: as janelas de hoje não pedem a densidade alta, então um ponto é um pixel em todo sistema, e os testes rodam sem janela.

## Itens provisórios

- [TD-0010](../TECH_DEBT.md): no Linux, nenhum teste abre janela no Wayland.
- [TD-0013](../TECH_DEBT.md): no Windows, os argumentos chegam na página de código do sistema.
- [TD-0032](../TECH_DEBT.md): a senha do `MuClient` é lida do terminal até a tela de login do M6; um Ctrl+C na pergunta da senha não religa o eco.
