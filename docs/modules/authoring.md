# Módulo: Authoring

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A casca das ferramentas de autoria: a casa de toda ferramenta do build de desenvolvimento, cada uma um painel desenhado com o Dear ImGui, e o dono do ImGui ([ADR 0049](../adr/0049-imgui-no-engine-authoring.md)). A casca guarda o contexto do ImGui, dá a ele os eventos do [Platform](platform.md) (a ponte da entrada) e leva o que ele desenha para a lista 2D do [Render](render.md) (a ponte do desenho). Ela cadastra os painéis, com o menu "Ferramentas" e o fundo com encaixe, guarda a escolha única, que o painel Inspetor mostra, e lê e grava a arrumação das janelas. O módulo não sabe de nenhum jogo: os painéis e os inspetores são do jogo e se cadastram na casca (INV-03). Ele só existe no build de desenvolvimento (INV-19).

Ainda não existem os comandos que se desfazem: a regra está no item 4 do ADR 0049, e o código chega com a primeira edição de verdade. Também não existem as outras ferramentas do [ADR 0013](../adr/0013-ferramentas-de-autoria-em-imgui.md), como o console e o inspetor automático de qualquer tipo da engine (M4), cada uma na fatia que precisar dela. A área de transferência do sistema, os formatos do cursor, a composição de texto e a escala da interface ficam para o M6 ([TD-0060](../TECH_DEBT.md)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_authoring` (`Nexum::Authoring`) | Engine | biblioteca; liga o `Nexum::Debug`, o `Nexum::Platform`, o `Nexum::Render`, o `Nexum::Time` e o ImGui como dependências públicas, e o `Nexum::Core` por dentro. Só entra no build de desenvolvimento: o `CMakeLists.txt` principal o junta só dentro do bloco `if(NEXUM_AUTHORING)`, e a checagem `structure` recusa o módulo fora dele |
| `nexum_authoring_tests` | Engine | os testes da casca, das pontes, dos painéis, da arrumação e do Inspetor |
| `nexum_authoring_allocation_tests` | Engine | os testes de memória, com o contador de alocações |
| `nexum_authoring_layout` | Engine | o alvo de fuzzing da leitura da arrumação |

Cabeçalhos públicos em `Engine/Authoring/Public/Nexum/Authoring/`: `ToolShell.hpp`, `Panel.hpp`, `Selection.hpp`, `Inspector.hpp`, `GuiTexture.hpp` e `Gui.hpp`. O código fica em `Engine/Authoring/Private/`.

## Conceitos

- **O ImGui num lugar só** (INV-10): ele aparece só na pasta `Private/` do módulo, no `CMakeLists.txt` dele e no cabeçalho único `Gui.hpp`, que inclui o `imgui.h` e mais nada; o `imgui_internal.h` só aparece na `Private/`. Os painéis de cada jogo usam as funções do ImGui pelo `Gui.hpp`, como o resto do código usa a GLM pelo `Math.hpp` do [Core](core.md). A API da casca não tem nenhum tipo do ImGui. Os testes do módulo também só usam o `Gui.hpp`, e a checagem `architecture` recusa o ImGui no resto, inclusive no `Engine/Debug` e nos `Tests/` do módulo. O ImGui é o 1.93.0, no ramo das janelas acopláveis, sem os ligadores do pacote, e com a fonte de letras que vem com ele, sem o alfabeto coreano: os nomes do cache com bytes fora do ASCII aparecem com `%XX` (decisão 6 da [spec da fatia 5](../../specs/0005-imgui/spec.md), [P-0029](../PROPOSALS.md)). A licença está no [THIRD_PARTY](../THIRD_PARTY.md).
- **`ToolShell`** (`ToolShell.hpp`), a casca:
  - ao nascer, cria o contexto do ImGui, o torna o atual e escreve a marca da casca no log (`nexum_authoring_shell_mark`, no `CMakeLists.txt` principal), para a marca estar nos bytes de todo programa que leva a casca (CA-03 da fatia 5). Ao sumir, destrói os painéis e depois o contexto, com toda a memória que ele pediu;
  - o ImGui guarda o contexto atual e as funções de memória em variáveis globais dele, então uma casca é usada na thread principal, uma de cada vez, e cada função dela torna o seu contexto o atual antes de chamar o ImGui;
  - **a memória do ImGui** é pedida pelo `new` global do C++, pelo `std::allocator` (`Engine/Authoring/Private/GuiMemory.cpp`), como o resto da engine pede, então o contador de alocações dos testes a vê (INV-13);
  - **nenhum arquivo do próprio ImGui:** o `imgui.ini` e o log do ImGui ficam desligados. A casca lê e grava o que precisa ser guardado, a arrumação, nos momentos que o programa escolhe, fora dos quadros (INV-06).
- **O quadro da casca:** o programa chama, a cada quadro, o `BeginFrame` (com o tamanho do alvo e o tempo desde o quadro anterior), o `DrawTools` e o `EndFrame`, sempre antes do desenho e entre os ticks, então um painel pode chamar os comandos do programa sem mudar nada durante o desenho (INV-04). O `EndFrame` sem argumentos termina o quadro sem desenhar.
- **A ponte da entrada** (`OnEvent`, `Engine/Authoring/Private/InputBridge.cpp`, CA-10 da fatia 5): o programa dá à casca cada evento da janela, em ordem, antes de usá-lo. A casca o passa ao ImGui (o ponteiro, os botões, a roda, as teclas pelo lugar no teclado, com o Ctrl, o Shift, o Alt e a tecla do sistema como modificadores, e o texto digitado) e responde quem fica com ele (`EventUse`):
  - o ponteiro, o botão que desce e a roda são da casca com o ponteiro sobre uma das janelas dela, ou num arrasto que começou numa delas; um arrasto que começou na cena continua do programa, mesmo sobre um painel;
  - a tecla que desce é da casca com um campo de texto, ou outro controle dela, ativo, e com o menu "Ferramentas" aberto, que o `Esc` fecha sem chegar ao programa (achado da revisão da fatia 5: sem isso, o `Esc` fechava o visualizador); o texto digitado, com um campo de texto ativo (`WantsText`), e é então que o programa liga a digitação da janela;
  - o botão e a tecla que sobem chegam sempre aos dois, então um arrasto ou uma tecla segurada nunca fica presa do outro lado.

  O ImGui toma os eventos no começo do quadro seguinte, e a resposta segue o que ele sabia no começo do último quadro. Quando o mouse muda de mais de um jeito entre dois quadros, o ImGui deixa as mudanças seguintes para os próximos quadros. Os outros eventos não são entrada: a casca não olha para eles.
- **A ponte do desenho** (o `EndFrame` com o depósito e a lista, `Engine/Authoring/Private/DrawBridge.cpp`, CA-14 e CA-15 da fatia 5): termina o quadro e enche a `OverlayList` do Render com o que o ImGui desenha, para o alvo desenhá-la por cima da cena, com as texturas do mesmo depósito da tela:
  - **as texturas do ImGui,** como o atlas das letras, seguem o protocolo de texturas da 1.93.0, conferido nos cabeçalhos: cada `ImTextureData` pede para ser criada, atualizada (letras novas que cabem no atlas) ou destruída. A casca manda a textura inteira num handle novo do depósito só quando o ImGui acrescenta letras a ela ou faz uma maior, e solta a antiga; um quadro igual ao anterior não manda nada. Quando o atlas não tem mais lugar, o ImGui faz uma textura nova, maior, e só pede para destruir a antiga no quadro seguinte: num mesmo quadro ele pode fazer várias, e cada uma ocupa um lugar do depósito até lá, então o depósito do programa precisa dessa folga;
  - **os comandos** mantêm a ordem, cada um com a textura e o retângulo de corte cortado aos limites do alvo, pelo centro dos pixels, e um comando sem nada dentro do alvo fica de fora;
  - **as recusas:** um depósito que recusa uma textura do ImGui (pedida de novo no quadro seguinte), um comando com uma textura que não está no depósito, uma chamada de volta no desenho do ImGui (`AddCallback`), que a lista não guarda, e a lista cheia deixam a lista vazia, com o motivo, e o quadro mostra só a cena;
  - o `ReleaseTextures` solta do depósito as texturas que a casca mandou, antes de o depósito sumir.
- **`GuiTexture`** (`GuiTexture.hpp`): dá a um painel o identificador de uma textura do depósito para as funções de imagem do ImGui, como `ImGui::Image`; a ponte do desenho o transforma de volta no handle. Um handle do depósito nunca é 0, o identificador que o ImGui guarda para nenhuma textura.
- **Os painéis** (`Panel.hpp` e `AddPanel`, `Engine/Authoring/Private/ToolPanels.cpp`, CA-07 da fatia 5): cada ferramenta é um `Panel`, que sabe se desenhar com o ImGui, cadastrado com uma `PanelEntry`: o nome fixo, que identifica o painel na arrumação (só letras e números do ASCII e espaços, sem espaço nas pontas, a mesma regra do `UserFolder` do Platform), o texto do menu e da janela, em UTF-8, e o lado da arrumação padrão (`PanelSide`: esquerda, direita, embaixo ou, desde a fatia 6, embaixo à esquerda, sob os painéis da esquerda). A casca é dona dos painéis e guarda até 32 (`kMaxPanels`), o Inspetor incluído. Ela recusa, com o motivo, o nome vazio, fora da regra ou repetido, o texto vazio ou com `##` (que o ImGui não mostra), o 33º painel e o painel cadastrado depois do primeiro quadro. Os painéis começam abertos, e o `IsPanelOpen` diz o estado de cada um.
- **O `DrawTools`** desenha, a cada quadro:
  - o menu "Ferramentas", no alto do alvo, com uma linha por painel, na ordem do cadastro, marcada enquanto o painel está aberto: a linha abre e fecha o painel, como o botão da janela;
  - o fundo com encaixe, do tamanho do alvo sob o menu, onde as janelas dos painéis se encaixam nas bordas, se empilham em abas ou ficam soltas. O centro dele fica vazio e transparente: a cena aparece ali, e o ponteiro sobre ele chega ao programa;
  - a janela de cada painel aberto. Um painel numa aba que não está na frente não é desenhado.

  O primeiro quadro sem uma arrumação monta a arrumação padrão, com cada painel no lado que ele declarou; os painéis do mesmo lado ficam em abas. A esquerda ocupa 0,32 da largura, onde os títulos de três abas cabem a partir de 960 pixels (CA-13 da fatia 6); a direita, um quinto da largura quando a esquerda tem painéis (sem eles, cerca de 0,29, porque a conta é sobre o que a esquerda deixaria); e o lado de baixo, um terço da altura do centro. O lado de baixo à esquerda (`LowerLeft`) ocupa os dois quintos de baixo da esquerda, com a mesma largura, ou a esquerda inteira, quando só ele tem painéis ali. O ImGui mede o menu num quadro e o usa no seguinte, então o fundo só fica sob o menu a partir do segundo quadro.
- **O espaço livre da cena** (`SceneArea`, CA-15 da fatia 5, decisão do dono na T24): o centro do fundo que nenhum painel cobre, em pixels do alvo, no último quadro que desenhou as ferramentas. É ali que o programa enquadra o que mostra. Ele cresce quando um painel fecha ou se afasta, e pode ficar vazio quando os painéis tomam todos os pixels. Entre ele e cada painel fica a linha de 2 pixels que redimensiona os painéis.
- **A escolha única** (`Selection.hpp`, CA-09 da fatia 5): o que está escolhido agora, de qualquer tipo, num lugar só (`Choice`). A escolha é um estado simples, sem nada do ImGui: o tipo (`SelectionKind`) e um valor de 64 bits que o jogo dá e lê, como o número de uma animação. Um painel escolhe sem saber quem mostra a escolha, e o programa e os testes a mudam e a leem também fora dos quadros. Escolher não pede memória.
- **Os tipos e o Inspetor** (`AddSelectionKind` e `Inspector.hpp`, `Engine/Authoring/Private/InspectorPanel.cpp`): o jogo cadastra cada tipo de coisa que os painéis escolhem, antes do primeiro quadro, com o título que o Inspetor mostra e o inspetor do tipo (um `Inspector`, que desenha os detalhes do valor escolhido), ou nenhum, enquanto o inspetor não existe. A casca guarda até 32 tipos (`kMaxSelectionKinds`). O primeiro tipo traz o painel Inspetor da casca (nome fixo `Inspector`, texto "Inspetor"), à direita na arrumação padrão, depois dos painéis cadastrados até ali: uma casca sem tipos não tem o que escolher, nem o Inspetor. O Inspetor diz "Nada foi escolhido.", diz que o tipo escolhido não tem inspetor, ou chama o inspetor do tipo. A casca recusa, com o motivo, o título vazio, o 33º tipo, o tipo cadastrado depois do primeiro quadro e o primeiro tipo quando o Inspetor não cabe como painel.
- **A arrumação salva** (CA-08 da fatia 5, `Engine/Authoring/Private/LayoutText.cpp`): a arrumação das janelas e os painéis abertos viram um texto em UTF-8 (`LayoutText`): a primeira linha, com o nome e a versão ("; Nexum authoring layout, version 2"), o texto do ImGui, com a seção `[Nexum Panel]` dos painéis abertos e fechados, e uma última linha com a soma desse texto (o SHA-256 do [Core](core.md), em 64 dígitos hexadecimais, sem ver o retorno de carro antes de cada fim de linha), que mostra quando o texto foi cortado ou mudado depois de gravado. O ImGui só lê o texto que ele mesmo escreveu: o leitor dele confia no texto, e um encaixe que ele não escreveu pode derrubar o programa (achado da revisão da fatia 5: um nó do encaixe que é pai de si mesmo faz o ImGui parar o programa). O ImGui guarda cada janela pelo nome fixo do painel, e a casca desligou a data de uso, então a mesma arrumação dá sempre o mesmo texto.
  - o `ReadLayout` lê o arquivo `authoring-layout.ini` (`kLayoutFileName`) de uma pasta que o programa dá, antes do primeiro quadro, e o `TakeLayout` toma a arrumação de um texto. Um arquivo que falta deixa a arrumação padrão, sem aviso; um arquivo maior que 1 MiB (`kMaxLayoutBytes`), que não é UTF-8, sem a primeira linha desta versão, sem a última linha, com o texto do ImGui mudado depois de gravado (a soma não bate com a da última linha) ou que não se lê deixa a padrão, com um aviso no log e o motivo (INV-12), e a leitura pedida depois do primeiro quadro também. Um painel que o arquivo não cita fica aberto, mas fora da arrumação padrão, que só é montada sem o fundo no arquivo: ele aparece solto;
  - o `WriteLayout` grava o texto no mesmo arquivo, depois do último quadro, por um arquivo novo ao lado, que toma o lugar dele (o `ReplaceFileBytes` do [Platform](platform.md)), então um programa que para no meio nunca deixa uma parte da arrumação; uma queda do sistema, que pode deixar o arquivo cortado, cai na conferência da leitura. Uma gravação que falha deixa o arquivo como estava e só escreve um aviso. A casca escreve uma linha de informação no log quando lê ou grava, sem o caminho da pasta, e os avisos também citam o arquivo só pelo nome, mesmo quando o motivo do sistema traz o caminho inteiro: a pasta do programa tem o nome da conta do usuário, e um log pode ser copiado num report. A arrumação só é gravada quando o programa fecha normalmente ([TD-0061](../TECH_DEBT.md)).
- **O que pede memória:** criar a casca e cadastrar os painéis e os tipos; os primeiros quadros, em que o ImGui faz as janelas e o atlas das letras; e o quadro que acrescenta ao atlas as letras de um texto novo ou faz uma janela pela primeira vez, como a da imagem pequena de uma textura. Depois disso, as duas pontes e um quadro da casca não pedem memória (INV-13). A leitura e a gravação da arrumação pedem, e ficam fora dos quadros.

## Como usar

O `MuClient` usa a casca no modo de autoria, nas ferramentas do visualizador ([MU: Viewer](mu-viewer.md), `ViewerTools`): cadastra os tipos "Modelo" e "Animação", com os inspetores deles, e os painéis Modelos, Animações e Controles; lê a arrumação antes do primeiro quadro e a grava depois do último, na pasta de usuário do programa (`UserFolder("Nexum", "MuClient")` do [Platform](platform.md)); dá cada evento da janela primeiro à casca; e, a cada quadro, roda a casca antes das cargas e dos ticks do visualizador e desenha a cena com a lista 2D por cima (`Games/MuOnline/App/Private/ViewerApp.cpp`).

Um painel de um jogo, em resumo:

```cpp
class ExamplePanel final : public nexum::authoring::Panel {
public:
    void Draw() override { ImGui::TextUnformatted("Exemplo"); } // pelo Nexum/Authoring/Gui.hpp
};

nexum::authoring::ToolShell shell(log);
const nexum::authoring::PanelEntry entry{.name = "Example", .title = "Exemplo",
                                         .side = nexum::authoring::PanelSide::Left};
if (const auto added = shell.AddPanel(entry, std::make_unique<ExamplePanel>()); !added) {
    // o motivo está em added.error()
}
// a cada quadro, fora do desenho:
shell.BeginFrame(targetSize, sincePrevious);
shell.DrawTools();
const auto filled = shell.EndFrame(textures, overlay); // vazia, com o motivo, quando recusa
```

Os painéis do visualizador são o código de referência de um painel: `Games/MuOnline/Public/Mu/Viewer/ModelsPanel.hpp`, com os comandos sem nada do ImGui e só o `Draw` usando o ImGui.

## Fontes da central

Não se aplica: o módulo não reproduz nada do original. A casca, o menu, os painéis, a arrumação e o Inspetor são do próprio Nexum.

## Invariantes relevantes

- **INV-19:** o módulo, o ImGui e o `Gui.hpp` só existem no build de desenvolvimento; a checagem `structure` recusa o módulo fora do bloco `if(NEXUM_AUTHORING)`, e o teste das marcas procura a marca da casca nos bytes do `MuClient` dos dois builds ([MU: Viewer](mu-viewer.md)).
- **INV-10:** o ImGui só aparece neste módulo, nos três lugares do ADR 0049; a checagem `architecture` confere.
- **INV-03:** a casca não sabe de nenhum jogo: os painéis, os tipos e os inspetores chegam do jogo, com nomes e textos neutros.
- **INV-04:** os painéis e os inspetores desenham e chamam os comandos do programa entre os ticks, nunca durante o desenho do quadro; a ponte do desenho só enche a lista, que o alvo só lê.
- **INV-06:** a arrumação é lida antes do primeiro quadro e gravada depois do último.
- **INV-12:** o arquivo da arrumação é conferido inteiro (o tamanho, o UTF-8, a primeira e a última linha e a soma do texto) antes de o ImGui ver o texto, e a leitura passa por fuzzing.
- **INV-13:** depois dos primeiros quadros, as pontes e o quadro da casca não pedem memória, contando o que o ImGui pede.
- **INV-14:** os erros voltam por valor (`Result`), com o motivo.

## Testes

Em `Engine/Authoring/Tests/` (`nexum_authoring_tests`, com a casca e os painéis de teste neutros em `ShellFixture.hpp`):

- `ToolShellTest.cpp`: a marca da casca no log (`[0005-CA-03]`), nenhum arquivo do próprio ImGui (`[0005-CA-08]`), o contexto do ImGui que fica o atual e é destruído no fim, e a casca movida;
- `InputBridgeTest.cpp` (`[0005-CA-10]`): o ponteiro, os botões, a roda e o arrasto sobre um painel, que ficam com a casca; as teclas e o mouse longe dos painéis, que chegam ao programa; os dois arrastos, o que começa num lado e termina no outro; o campo de texto ativo, que fica com as teclas e o texto; e o lugar do ponteiro, os botões, a roda, cada tecla pelo lugar e os modificadores dados ao ImGui;
- `DrawBridgeTest.cpp` (`[0005-CA-15]`, com a placa de verdade, ou a por software na CI): uma janela do ImGui desenhada por cima da cena num alvo sem janela, o atlas mandado de novo só quando o ImGui acrescenta letras (`[0005-CA-14]`), a imagem de uma textura do depósito num painel e a que não está no depósito, recusada, o corte pelo centro dos pixels do alvo, a chamada de volta recusada, a textura recusada por um depósito cheio e pedida de novo, e as texturas soltas pelo `ReleaseTextures`;
- `ToolPanelsTest.cpp` (`[0005-CA-07]`): os painéis neutros, abertos e desenhados cada um na sua janela, o menu "Ferramentas" que fecha e abre cada painel com cliques de mentira, a arrumação padrão pelo lado de cada painel (com os painéis de baixo à esquerda da fatia 6, que a cena da casca usa, sob os da esquerda, com a mesma largura, e sozinhos na esquerda inteira), os 32 painéis e o 33º recusado, o painel depois do primeiro quadro e as recusas do nome vazio, fora da regra ou repetido e do texto vazio ou com `##`; com a `[0005-CA-10]`, o `Esc` com o menu aberto, que fica com a casca e fecha o menu; e, com a `[0005-CA-15]`, o espaço livre da cena, que cresce com um painel fechado, e o alvo inteiro sob o menu sem painéis;
- `InspectorTest.cpp` (`[0005-CA-09]`): o Inspetor sem escolha, o tipo sem inspetor, a troca da escolha, do mesmo tipo ou de outro, e as recusas dos tipos. Os testes leem o texto que o ImGui mostra pelo log dele para a área de transferência (`ShownText`);
- `LayoutTest.cpp` (`[0005-CA-08]`): o texto da arrumação, com a primeira linha, o encaixe, os painéis abertos e a última linha com a soma, conferida no teste; outra casca que toma a arrumação guardada na memória, com os painéis fechados; a gravação por um arquivo novo, numa pasta do build, e a leitura pela casca seguinte; o arquivo que falta, sem nada no log; o cortado no meio, na primeira linha e na soma, o que não é UTF-8, o sem a primeira linha, o de outra versão e o da versão 1, sem a soma; o mudado depois de gravado (um nó do encaixe pai de si mesmo, uma janela muito fora do alvo e um painel fechado à mão); o maior que 1 MiB, recusado antes da leitura, e o de exatamente 1 MiB; as linhas de um editor de texto do Windows, com os painéis que o texto não cita mantendo o estado; e a arrumação dada depois do primeiro quadro.
- O fuzzing: `LayoutFuzzTest.cpp` dá qualquer texto a uma casca com três painéis neutros antes do primeiro quadro, roda três quadros e confere que a arrumação que ela devolve é tomada por outra casca. As sementes ficam em `FuzzSeeds/Layout` (11): uma arrumação guardada e textos mudados a partir dela.

Em `nexum_authoring_allocation_tests`, com o contador de alocações de `tests/architecture/frame_allocations`, num programa próprio porque o contador troca o `new` do programa inteiro (`[0005-CA-14]`): o `GuiMemoryAllocationTest.cpp` prova que o contador vê cada bloco que o ImGui pede, também os do contexto; o `InputBridgeAllocationTest.cpp`, que a ponte da entrada não pede memória depois de uma rodada de quadros com cada tipo de entrada; e o `DrawBridgeAllocationTest.cpp`, que a ponte do desenho não pede memória em 100 quadros depois dos primeiros, com a placa. No Windows, ele roda também uma segunda vez, `nexum_authoring_allocation_tests_direct3d12`, com o Vulkan escondido, e o caso `[0007-CA-02]` do `DrawBridgeAllocationTest.cpp` confere que o dispositivo abriu no Direct3D 12 ([CONVENTIONS](../CONVENTIONS.md#testes), P-0051). O quadro inteiro do `MuClient`, com a casca, os quatro painéis abertos e um modelo animando, e, desde a fatia 6, com os seis painéis e um personagem ou um monstro animando (`[0006-CA-12]`), é medido no `Games/MuOnline/Tests/ViewerFrameAllocationTest.cpp` ([MU: Viewer](mu-viewer.md)).

## Itens provisórios

- [TD-0060](../TECH_DEBT.md): a ponte da entrada sem a área de transferência do sistema, os formatos do cursor, a posição da composição de texto, a escala da interface e o aviso do ponteiro que sai da janela.
- [TD-0061](../TECH_DEBT.md): a arrumação gravada só quando o programa fecha normalmente.
