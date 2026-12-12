# Plano da fatia 5: O ImGui e a casca das ferramentas de autoria

## Resumo para o dono

Primeiro, o `verify` do Windows passa a pegar os avisos do Linux (P-0040). Depois, o ImGui entra num módulo novo da engine, o `Engine/Authoring`, que só existe no build de desenvolvimento e conversa com o Platform e o Render pelo que eles já oferecem, mais duas peças neutras novas: o texto digitado e a lista 2D. Em cima disso nasce a casca (os painéis, o menu, a arrumação salva, a escolha e o Inspetor), e por último o visualizador troca as teclas e o título pelos painéis.

## Abordagem

A ordem vai do que tem mais risco e mais dependentes para o que é só do visualizador. Cada passo termina com teste e commit; os passos maiores viram duas ou três tarefas no `tasks.md`.

1. **A P-0040.** O passo `tidy` do `scripts/dev.py` pede ao `clang-tidy` os avisos do compilador, com as opções de aviso do Linux, nos fontes (junto com as regras de hoje) e nos testes (só os avisos). Os avisos que o código de hoje já tem são corrigidos na mesma tarefa. A checagem nova dos roteiros do CMake entra em `scripts/checks/`. Travas: `scripts/dev.py` e `scripts/checks/`.
2. **O ImGui no projeto.** O `vcpkg.json` ganha o `imgui[docking-experimental]`; a licença é conferida no pacote instalado e registrada no THIRD_PARTY. O ADR 0049 e o texto do INV-10 entram, com a linha da cópia da spec. A `architecture` passa a aceitar o ImGui só no `Engine/Authoring`, e a `structure` exige o módulo dentro do bloco do modo de autoria. O módulo nasce com o mínimo: o contexto do ImGui, a memória dele pelo caminho que o contador vê e a marca da casca.
3. **O texto digitado e a pasta de usuário, no `Engine/Platform`.**
4. **A lista 2D, no `Engine/Render`,** com os shaders compilados pelo comando do dev e gravados (ADR 0048), o desenho na janela e no alvo sem janela, e os testes de pixels e de memória.
5. **As duas pontes do `Engine/Authoring`:** a entrada (eventos para o ImGui) e o desenho (o que o ImGui desenha vira a lista 2D, com as texturas dele).
6. **A casca:** o fundo com encaixe, o menu "Ferramentas", o cadastro dos painéis, a arrumação lida e gravada, a escolha única e o Inspetor, com painéis de teste neutros.
7. **O visualizador com comandos num lugar só,** usados pelas teclas e pelos painéis; o título fixo (TD-0052); o `--model` opcional e a troca de modelo com o programa aberto.
8. **Os painéis do MU:** Modelos (o índice lido num worker, com a busca), Animações, Controles e os inspetores do modelo e da animação.
9. **O `MuClient` com a casca:** a entrada indo primeiro para a casca, a digitação ligada só com um campo ativo, a arrumação lida ao abrir e gravada ao fechar, e a marca procurada nos bytes dos dois builds.
10. **O teste de memória do quadro com a casca** (CA-14) e **a cena de prova nova** (`--tools`, CA-15), que você aprova.
11. **Os modelos reais no seu computador** (CA-16) e **a documentação viva.**

## Alvos e módulos afetados

| Alvo do build | O que muda |
|---|---|
| `scripts/dev.py`, `scripts/checks/` | o `tidy` com os avisos do compilador; a checagem dos roteiros do CMake; a `architecture` com o dono novo do ImGui; a `structure` com o `Engine/Authoring` no bloco do modo de autoria |
| `nexum_platform` | o evento do texto digitado, ligar e desligar a digitação numa janela, o texto nos eventos de mentira e a pasta de usuário |
| `nexum_render`, `nexum_render_shaders` | a lista 2D (`OverlayList`), os dois shaders dela e o desenho por cima da cena, na janela e no alvo sem janela |
| `nexum_authoring` (novo, `Nexum::Authoring`), `nexum_authoring_tests` | o ImGui, as pontes, a casca, a arrumação, a escolha, o Inspetor e o cabeçalho único `Nexum/Authoring/Gui.hpp`; só no build de desenvolvimento |
| `MuOnline` (`Mu/Viewer`, só no build de desenvolvimento) | os comandos do visualizador, os painéis Modelos, Animações e Controles, os inspetores do modelo e da animação, a lista lida do índice e o título fixo |
| `MuClient` (`App`) | o `--model` opcional, o `--tools` da captura, a casca ligada no modo de autoria e a marca nos bytes |
| `muonline_tests`, `muonline_frame_allocation_tests` | os testes dos painéis com o cache de teste do visualizador e o quadro sem memória com a casca |
| `tests/visual` | a cena de prova `visual_proof_0005_authoring_shell` |

## Visão de destino

- **O `Engine/Authoring` é a casa de todas as ferramentas de autoria.** Os painéis da lista do [ADR 0013](../../docs/adr/0013-ferramentas-de-autoria-em-imgui.md) (o visualizador de mapa, o inspetor de pacotes, o console, as medições e, depois, os editores) entram como painéis novos, cadastrados do mesmo jeito, sem mudar a casca. Um segundo jogo cadastra os painéis dele na mesma casca.
- **A lógica do editor fica separada das janelas** (P-0043): o que está escolhido, os comandos que se desfazem e a gravação pelos formatos da engine não dependem do ImGui. Se um dia a ferramenta passar do que o ImGui aguenta, trocar de biblioteca refaz só os painéis.
- **A lista 2D é a mesma peça que a interface do jogo vai usar no M6:** o RmlUi do `Engine/Ui` também desenha triângulos com textura e retângulo de corte. Ela entra no build de jogador desde já, porque é neutra e vai servir ao jogo; o que fica fora dele é só o ImGui e a casca.
- **O texto digitado é o primeiro pedaço do texto e da composição de idiomas da IV.1,** que a tela de login (M6) e o chat vão usar. A posição da composição e a área de transferência chegam com eles.
- **O Inspetor com um inspetor por tipo** é o começo do inspetor de entidades e componentes (o item 1 do ADR 0013), que no M4 passa a ler os componentes de qualquer entidade.
- **Os comandos que se desfazem** chegam com a primeira edição de verdade e seguem a regra do ADR 0049: aplicados entre os ticks, nunca durante o desenho, e gravados só pelos formatos da engine.

## Simplificações provisórias

| Item provisório | Por que é provisório | Destino |
|---|---|---|
| A ponte da entrada do ImGui não tem a área de transferência (copiar e colar nos campos de texto), os formatos do cursor do mouse (ao redimensionar uma janela, por exemplo), a posição da composição de texto dos idiomas como o coreano e a escala da interface em telas de alta resolução (o ImGui usa os pixels da janela, com escala 1) | os campos de texto da casca são só buscas, e o visualizador não precisa disso para funcionar. A interface do jogo (M6) precisa das mesmas quatro coisas, e elas entram no `Engine/Platform` uma vez, para as duas | M6 |
| A arrumação das janelas é gravada só quando o visualizador fecha normalmente: uma queda perde as mudanças da sessão, e o arquivo de antes continua valendo | gravar durante a sessão pediria uma gravação fora do quadro, por um worker (INV-06). A configuração e o relatório de falhas do M7 trazem a gravação da configuração do programa, e a arrumação vai junto | M7 |

## Decisões e dependências

- **ADR 0049 (novo):** o dono do ImGui passa a ser o `Engine/Authoring`, só no build de desenvolvimento; o cabeçalho único `Nexum/Authoring/Gui.hpp` é a exceção de vocabulário para os painéis dos jogos; a lista 2D fica no `Engine/Render`; e a regra dos comandos que se desfazem. Ele cita o ADR 0013 e o ADR 0033, que continuam valendo no resto, e a III.2 da spec de referência, de que se afasta (a linha nova em "Ajustes feitos na adoção").
- **Biblioteca nova:** Dear ImGui 1.93.0, `imgui[docking-experimental]`, MIT, entre as bibliotecas principais do `vcpkg.json` (decisão 3 da spec).
- **Formatos da engine e contrato de rede:** nenhuma mudança.

### O `Engine/Authoring` e o cabeçalho único

- O módulo depende do `Core`, do `Debug`, do `Platform` e do `Render`, e entra no `CMakeLists.txt` principal só dentro do bloco `if(NEXUM_AUTHORING)`. O `MuOnline` só o liga nesse mesmo bloco, junto com o código do visualizador.
- O `Nexum/Authoring/Gui.hpp` inclui o `imgui.h` e mais nada. É o único cabeçalho público que mostra o ImGui; os painéis dos jogos usam as funções do ImGui por ele, e a casca, a escolha e o Inspetor têm a API própria, sem tipos do ImGui. O `imgui_internal.h` (o encaixe montado pelo código) só aparece em `Engine/Authoring/Private/`.
- A marca da casca é um texto que ela escreve no log ao começar, como a marca do visualizador da fatia 4. O teste `CheckAuthoringMark.cmake` passa a procurar as duas.

### A lista 2D do `Engine/Render`

- **O vértice:** a posição em pixels do alvo (x para a direita, y para baixo, a partir do canto de cima à esquerda), a coordenada da textura e a cor em RGBA de 8 bits: 20 bytes, o mesmo arranjo do vértice do ImGui, para a ponte copiar sem converter.
- **O comando:** o handle da textura, o retângulo de corte em pixels, o primeiro índice, o número de índices e o deslocamento dos vértices. Os índices têm 16 bits, e o deslocamento deixa uma lista passar de 65.536 vértices.
- **A capacidade é fixa,** como a da `SceneList`: 131.072 vértices, 262.144 índices e 2.048 comandos, reservados ao criar a lista. Encher a lista de novo a cada quadro não pede memória. Uma lista que não cabe é recusada com o motivo, e o quadro desenha só a cena.
- **O desenho:** depois da cena, no mesmo quadro, sem a profundidade: a cor do texel (filtro linear, sem repetir) vezes a cor do vértice, misturada pelo alfa com o que já está no alvo (`cor × α + alvo × (1 − α)`), só dentro do retângulo de cada comando, sem mudar o alfa do alvo (como a cena da fatia 4). A `WindowTarget::PresentScene` e a `OffscreenTarget::DrawScene` recebem a lista, que pode ser vazia. Os buffers da placa são criados no primeiro quadro com lista; os outros não pedem memória.
- **Os shaders:** um de vértices (a posição em pixels vira o espaço da placa pelo tamanho do alvo) e um de pixels, em HLSL em `Engine/Render/Private/Shaders/`, compilados pelo `nexum_render_shaders` e gravados nos três formatos (ADR 0048).
- **A recusa:** um handle de textura recusado pelo depósito, um índice além dos vértices do comando, um retângulo com largura ou altura negativa e um comando além dos índices da lista são recusados com o motivo exato, e nada é desenhado.

Os exemplos do CA-05, num alvo sem janela de 64 × 64, todos calculados pela regra acima:

| Caso | Entrada | Pixels esperados |
|---|---|---|
| 1. Textura vezes cor | fundo (0, 0, 0, 255); textura 2 × 2 com os texels vermelho, verde, azul e branco; um quadrado de 2 × 2 pixels em (4, 4), com a textura de canto a canto e a cor (255, 255, 128, 255) nos vértices | (4, 4) = (255, 0, 0); (5, 4) = (0, 255, 0); (4, 5) = (0, 0, 128); (5, 5) = (255, 255, 128); o resto, o fundo. Tolerância de 1 nível |
| 2. Mistura pelo alfa | fundo (0, 0, 255, 200); textura branca de 1 × 1; um quadrado de (10, 10) a (20, 20) com a cor (255, 255, 255, 128) | dentro: (128, 128, 255, 200), com α = 128/255: 255 × 0,502 + 0 × 0,498 = 128 no vermelho e no verde, e 255 no azul; o alfa do alvo continua 200. Fora: o fundo. Tolerância de 1 nível |
| 3. Recorte | fundo (0, 0, 0, 255); textura branca; um quadrado de (0, 0) a (64, 64) verde (0, 255, 0, 255), com o retângulo de corte (8, 8, 16, 16) | verde só de (8, 8) a (23, 23); o resto, o fundo. Sem tolerância |

### A ponte da entrada

- Os eventos do Platform viram os eventos do ImGui: a posição do ponteiro, os botões, a roda (o y do Platform já é "para longe do usuário", o mesmo sentido do ImGui), as teclas (a tabela das teclas do Platform para as do ImGui, com Ctrl, Shift, Alt e a tecla do sistema também como modificadores) e o texto digitado.
- **Quem fica com o evento:** a casca responde, para cada evento, se ficou com ele. Fica com o mouse quando o ImGui diz que o ponteiro está sobre uma janela dele (`WantCaptureMouse`) e com o teclado quando um campo de texto está ativo (`WantCaptureKeyboard`). O resto segue para o visualizador, como hoje. Um botão solto sempre chega aos dois, para um arrasto que começou na cena terminar mesmo sobre um painel.
- **A digitação de texto:** a casca diz quando o ImGui quer texto (`WantTextInput`), e o programa liga ou desliga a digitação na janela. No Platform, o evento novo `TextTyped` traz até 32 bytes de UTF-8; um texto maior chega em vários eventos, cortado sempre entre duas letras.

### A ponte do desenho e as texturas do ImGui

- A cada quadro, o que o ImGui desenha (`ImDrawData`) vira a lista 2D: os vértices e os índices copiados como estão, e cada comando com o handle da textura e o retângulo de corte, já cortado aos limites do alvo.
- **As texturas do ImGui** (o atlas das letras) usam o protocolo de texturas do próprio ImGui: a ponte cria cada textura no depósito de texturas da tela, guarda o handle nela e, quando o ImGui acrescenta letras ao atlas, envia a textura inteira de novo, num handle novo, soltando o antigo. Isso só acontece quando uma letra nova aparece, nunca num quadro igual ao anterior. A primeira tarefa da ponte confere nos cabeçalhos da versão 1.93.0 os nomes exatos desse protocolo antes de escrever o código.
- O identificador de textura do ImGui guarda o handle do depósito. Assim um painel pode mostrar uma textura do modelo no Inspetor com a mesma função de imagem do ImGui.

### A memória do ImGui

- A casca entrega ao ImGui as funções de memória dela (`SetAllocatorFunctions`), que pedem pelo `new` global. Assim o contador dos testes vê cada pedido do ImGui, e o CA-14 conta tudo.
- O ImGui não grava nada sozinho: o arquivo dele fica desligado (`IniFilename` vazio), e a casca lê e grava a arrumação pela memória, nos momentos certos (abaixo).
- Os painéis do MU escrevem os números com as funções de texto formatado do próprio ImGui, que usam um espaço dele, e não montam `std::string` a cada quadro.

### A casca: o fundo com encaixe, o menu e os painéis

- **O fundo:** um espaço de encaixe do tamanho da janela, com o centro vazio e transparente, onde a cena aparece. O menu "Ferramentas" fica no alto, com uma linha para cada painel cadastrado, marcada quando ele está aberto.
- **Um painel** é uma interface com o nome fixo (ASCII, que identifica o painel no arquivo da arrumação), o texto do menu e a função que desenha o conteúdo. A casca guarda se ele está aberto. Os painéis são cadastrados antes do primeiro quadro, e o cadastro tem um limite fixo, de 32 painéis.
- **A arrumação padrão** é montada pelo código quando não há arquivo: Modelos e Animações em abas à esquerda, o Inspetor à direita, os Controles embaixo. A casca não sabe quais painéis são: o jogo diz, ao cadastrar cada um, em que lado da arrumação padrão ele fica (esquerda, direita ou embaixo).

### A arrumação salva

- **O arquivo:** `authoring-layout.ini`, na pasta de usuário do programa (no Windows, dentro de `%APPDATA%\Nexum\MuClient\`), dada pelo novo `UserFolder` do Platform (o SDL, `SDL_GetPrefPath`). O conteúdo é o texto do ImGui, com a arrumação e os painéis abertos (uma seção própria da casca), depois de uma primeira linha que identifica o arquivo e a versão.
- **Ler:** ao abrir, antes do primeiro quadro. Um arquivo que não existe dá a arrumação padrão, sem aviso. Um arquivo maior que 1 MiB, que não é UTF-8 ou sem a primeira linha certa dá a arrumação padrão e um aviso no log, com o motivo.
- **Gravar:** ao fechar o visualizador, depois do último quadro (INV-06), num arquivo temporário ao lado, que depois toma o lugar do antigo. Uma gravação que falha escreve um aviso e não muda o código de saída do programa.

### A escolha e o Inspetor

- **A escolha** é um valor só da casca: o tipo (um número que o jogo recebe ao cadastrar um inspetor) e o valor (64 bits, que o jogo interpreta, como o índice da animação). Escolher troca o anterior; o painel que escolheu não precisa saber quem mostra.
- **O Inspetor** é um painel da casca. Ele chama o inspetor cadastrado para o tipo escolhido, que desenha os detalhes com o ImGui. Sem escolha, ou sem inspetor para o tipo, ele escreve isso.
- No visualizador, os tipos são "modelo" e "animação". O inspetor do modelo mostra os ossos (os nomes como estão no cache, com `%XX`), as malhas (a textura, o estado opaco, recortado e misturado ou brilho, e o número de triângulos) e as texturas (o nome e o tamanho, e a imagem pequena ao passar o mouse); o da animação mostra o número de chaves, o modo de fim e a trava da raiz.

### O visualizador com os painéis

- **Os comandos num lugar só:** abrir um modelo, escolher a animação, pausar, uma chave, a velocidade, o modo de fim, a luz e a câmera de volta ao começo viram funções do `ModelViewer`, chamadas pelas teclas e pelos painéis. O `ModelViewer::Show`, com cerca de 70 linhas, é dividido nessa hora (o achado M-4 da revisão da fatia 4).
- **A lista dos modelos:** um worker lê o `cache.nxindex` pelo VFS e o confere (`ParseCacheIndex`). Os modelos são as entradas convertidas com resultado de modelo, com o nome que o `--model` aceita (a regra do `Mu/Assets` que já transforma o nome no caminho, agora também no sentido contrário), em ordem. A busca filtra por um trecho do nome, sem diferenciar maiúsculas do ASCII, e a lista desenha só as linhas visíveis (o `ImGuiListClipper`).
- **Trocar de modelo:** o modelo aberto devolve as malhas e as texturas ao carregador, e o novo é pedido como na fatia 4, com a cor de "carregando" enquanto o worker lê. Uma troca pedida durante uma carga espera a carga acabar. A pasta das texturas é a do `--textures`, se você a deu, ou a do próprio modelo, como na fatia 4.
- **O título fixo:** "Nexum: visualizador de modelos", dado uma vez. O que o título mostrava vai para os painéis (TD-0052 sai).

### A ordem do quadro

A casca roda no passo 1 do quadro (III.4), o da entrada e da interface: os eventos, depois o quadro do ImGui com os painéis, que podem chamar os comandos do visualizador, e então a lista 2D pronta. Os passos 4 e 5 (as cargas e os ticks) seguem como na fatia 4. No passo 6, o desenho só lê a cena e a lista 2D (INV-04). Os painéis mostram o estado do fim do quadro anterior, o que não se nota.

### A P-0040

Medido no `/planejar`, em 2026-12-12, no computador do dono, com o build de desenvolvimento da `main` e um roteiro fora do repositório que roda o `clang-tidy` como o `tidy` do `scripts/dev.py`:

| Rodada | Arquivos | Tempo | Avisos |
|---|---|---|---|
| hoje: os fontes, com as regras do `.clang-tidy` | 141 | 170 s | — |
| proposta: os fontes, com as regras e os `clang-diagnostic-*` | 141 | 141 s | 0 |
| proposta: os testes, só com os `clang-diagnostic-*` | 154 | 72 s | 0 |

- **As opções:** `-Wextra`, `-Wpedantic`, `-Wconversion`, `-Wsign-conversion` e `-Wshadow`, passadas ao `clang-tidy` com `--extra-arg`. O `-Wall` fica de fora de propósito: com os comandos do MSVC, o `clang-tidy` lê `-Wall` como `/Wall`, que liga todos os avisos que o Clang conhece (a primeira rodada, com ele, deu 10.769 avisos de estilo que o Linux não dá). O `/W4` dos comandos do MSVC já corresponde ao `-Wall -Wextra` do Clang.
- **Os testes** precisam de uma regra qualquer ligada além dos `clang-diagnostic-*`, porque, sem nenhuma, o `clang-tidy` responde "No checks enabled" e não analisa o arquivo. A rodada usou a `misc-unconventional-assign-operator`, que nunca dispara nos testes; a tarefa escolhe a forma final e prova com a sabotagem.
- **A prova:** um arquivo sabotado, com `int converted = value;` (de `unsigned` para `int`) e `Pair pair{.first = converted};` (sem o segundo campo), foi recusado com `clang-diagnostic-sign-conversion` e `clang-diagnostic-missing-designated-field-initializers`. Sem as opções, só o segundo apareceu.
- **O tempo a mais** vem dos testes, cerca de 1 minuto. A diferença entre 170 s e 141 s nos fontes é variação da máquina.

## Fontes da central usadas

Nenhuma: a fatia não implementa comportamento do MU. A casca e os painéis são ferramentas próprias. O visualizador continua desenhando e animando com as fontes do [plano da fatia 4](../0004-visualizador/plan.md#fontes-da-central-usadas), sem nenhuma regra nova do original.

## Suficiência das descrições

Não se aplica: nenhuma descrição da central é reproduzida nesta fatia.

Perguntas abertas para a central: nenhuma

## Riscos

- **O protocolo de texturas do ImGui 1.93.0.** Desde a versão 1.92, o ImGui pede ao desenho que crie e atualize as texturas das letras. Se o protocolo for diferente do que este plano descreve, a ponte do desenho segue o que os cabeçalhos da versão dizem, e só a página do módulo muda. A conferência é o primeiro passo da tarefa da ponte.
- **Os pixels do ImGui em placas diferentes.** As bordas suavizadas das janelas e das letras podem sair um pouco diferentes numa placa por software. A cena de prova é comparada com tolerância de 1 nível e nenhum pixel acima; se a CI mostrar diferença, eu trago o caso para você decidir, como na fatia 4.
- **A memória do ImGui a cada quadro.** O ImGui guarda listas que crescem até o tamanho de que precisam; depois do aquecimento, um quadro igual ao anterior não deveria pedir memória. Se pedir, o contador mostra de onde (no Linux e no macOS), e a correção vem antes de seguir.
- **Os avisos novos da P-0040.** Se o número de avisos do código de hoje for grande, a tarefa se divide por módulo, para cada commit continuar pequeno.
- **A entrada dividida entre a casca e o visualizador.** Um arrasto que começa na cena e termina sobre um painel, ou o contrário, poderia deixar um botão "preso". O botão solto chega sempre aos dois, e um teste cobre os dois casos.
- **A interrupção.** Duas operações gravam ou leem arquivos:
  - **a arrumação:** gravada num arquivo temporário que depois toma o lugar do antigo. Se o programa parar no meio, fica o arquivo antigo inteiro, e o temporário é sobrescrito na próxima gravação. Um arquivo estragado por outro motivo dá a arrumação padrão e um aviso (CA-08, com um arquivo cortado e um com bytes que não são UTF-8);
  - **o índice do cache:** só lido. Um índice cortado ou inválido é recusado pelo `ParseCacheIndex`, e o painel Modelos mostra o motivo (CA-11, com um índice cortado de propósito).

## Testes

| Critério | Como é provado |
|---|---|
| CA-01 | os testes do `scripts/dev.py` e da checagem nova em `scripts/checks/tests/`, com a sabotagem; o `verify` com um arquivo sabotado, à mão, registrado no `tasks.md` |
| CA-02 | `scripts/checks/tests/test_architecture_check.py` e `test_structure_check.py`, com a sabotagem |
| CA-03 | o teste da marca em `Games/MuOnline/App` (`CheckAuthoringMark.cmake`), nos dois builds |
| CA-04 | `nexum_platform_tests` (o texto pelos eventos de mentira, o corte entre letras, a recusa do que não é UTF-8 e a pasta de usuário) |
| CA-05 | `nexum_render_tests` (os três casos da tabela, as recusas e a lista cheia de novo sem pedir memória), em cada backend |
| CA-06 | o teste `nexum_render_shaders_match`, que passa a cobrir os shaders novos |
| CA-07, CA-08, CA-09 | `nexum_authoring_tests`, com painéis de teste neutros e cliques de mentira no menu; a arrumação gravada e lida pela memória e pelo arquivo, inclusive o arquivo cortado, o que não é UTF-8 e o que falta |
| CA-10 | `nexum_authoring_tests` (quem fica com cada evento) e `muonline_tests` (o arrasto sobre um painel não gira a câmera; a busca não aciona os atalhos) |
| CA-11, CA-12 | `muonline_tests`, com o cache de teste do visualizador (`muonline_viewer_test_cache`), inclusive o índice que falta e o cortado |
| CA-13 | `muonline_tests` e os testes do `MuClient` (a linha de comando sem `--model`, e a contagem dos pedidos de título) |
| CA-14 | `muonline_frame_allocation_tests` (`ViewerFrameAllocationTest.cpp`), com a casca e os quatro painéis abertos |
| CA-15 | `visual_proof_0005_authoring_shell`, e o `visual_proof_0004_model_viewer` continua passando |
| CA-16 | verificação manual no seu computador, com os números copiados da saída do programa para o report |

## Diagramas

As dependências do módulo novo. As setas apontam para quem é usado; o tracejado só existe no build de desenvolvimento.

```mermaid
flowchart TB
    MU["MuOnline: Mu/Viewer<br/>painéis e inspetores do MU"] -.-> AU
    AU["Engine/Authoring<br/>ImGui · pontes · casca · escolha · Inspetor"] --> PL["Engine/Platform<br/>eventos + texto digitado · pasta de usuário"]
    AU --> RE["Engine/Render<br/>lista 2D + cena"]
    AU --> DB["Engine/Debug<br/>log · profiler"]
    PL --> DB
    RE --> PL
    RE --> DB
```

Um quadro do visualizador com a casca:

```mermaid
flowchart LR
    E["1. Entrada<br/>eventos: a casca primeiro,<br/>o resto ao visualizador"] --> U["1. Interface<br/>quadro do ImGui, painéis,<br/>comandos, lista 2D pronta"]
    U --> L["4. Cargas<br/>workers e envio à placa"]
    L --> T["5. Ticks<br/>a animação anda"]
    T --> D["6. Desenho (só lê)<br/>a cena, depois a lista 2D"]
```
