---
id: 0049
titulo: O ImGui no módulo Engine/Authoring, só no build de desenvolvimento
status: aceita
data: 2026-12-12
substitui:
substituida-por:
---

# ADR 0049: O ImGui no módulo Engine/Authoring, só no build de desenvolvimento

## Contexto

O [ADR 0013](0013-ferramentas-de-autoria-em-imgui.md) escolheu o Dear ImGui para as ferramentas de autoria e disse que ele só aparece no `Engine/Debug`. O [ADR 0033](0033-dono-de-cada-biblioteca-externa.md) repetiu esse dono na tabela das bibliotecas, como faz a [III.2 da spec](../referencia/especificacao-engine-propria-caminho-b.md#iii2-repositório-e-módulos), que põe o ImGui na pasta `Debug/`, junto com o inspetor, o console e o profiler. O ADR 0033 também diz que a fatia que trouxer a biblioteca confirma o dono, e que um dono diferente exige um ADR novo.

A fatia 5, que traz o ImGui ([spec](../../specs/0005-imgui/spec.md), decisão 1), mostrou que esse dono não funciona:

- **o ImGui precisa receber o teclado e o mouse, que vêm do `Engine/Platform`, e precisa desenhar, o que é do `Engine/Render`.** O `Engine/Debug` fica abaixo desses dois, porque eles usam o log dele;
- **o `Engine/Debug` entra no build de jogador,** onde o ImGui e as ferramentas de autoria não podem entrar (INV-19).

O dono do produto escolheu, na aprovação da spec da fatia 5 (2026-12-12), um módulo novo da engine só para a autoria.

## Decisão

1. **Um módulo novo da engine, o `Engine/Authoring`, é o dono do Dear ImGui.** Ele só existe no build de desenvolvimento: o `CMakeLists.txt` principal o junta só dentro do bloco `if(NEXUM_AUTHORING)`, e um jogo só o liga dentro do mesmo bloco. Ele fica acima do `Engine/Platform` e do `Engine/Render` e depende deles, do `Engine/Core` e do `Engine/Debug`. O ImGui só aparece em três lugares: na pasta `Private/` do módulo, no `CMakeLists.txt` dele e no cabeçalho do item 3. O `imgui_internal.h` só aparece na pasta `Private/`.
2. **O `Engine/Authoring` usa só o que o Platform e o Render oferecem a qualquer módulo,** mais duas peças neutras novas, sem nada do ImGui:
   - **o texto digitado:** o Platform passa a entregar o texto em UTF-8 como um evento, além das teclas, e a ligar e desligar a digitação de texto numa janela;
   - **a lista 2D:** o Render passa a desenhar, por cima da cena, triângulos com textura, cor e um retângulo de corte. É a peça de que a interface do jogo vai precisar no M6, com o RmlUi, por isso ela entra também no build de jogador.

   O ImGui entra sem os ligadores prontos que vêm com ele (o do SDL e o do SDL GPU). Duas pontes próprias, pequenas, no `Engine/Authoring`, ligam o ImGui a essas peças: a da entrada (os eventos do Platform viram os do ImGui) e a do desenho (o que o ImGui desenha vira a lista 2D, com as texturas dele no depósito de texturas da tela). O SDL continua com os dois donos de hoje, o Platform e o Render.
3. **Um cabeçalho único para os painéis dos jogos.** O `Nexum/Authoring/Gui.hpp` inclui o `imgui.h` e mais nada, e é o único cabeçalho público que mostra o ImGui. Os painéis de cada jogo usam as funções do ImGui por ele, como o resto do código usa a GLM pelo `Math.hpp` do Core. A casca das ferramentas (o cadastro dos painéis, a escolha e o Inspetor) tem uma API própria, sem tipos do ImGui. Como o cabeçalho só existe no build de desenvolvimento, um código do jogo que o usasse fora do modo de autoria nem compilaria no build de jogador.
4. **A regra dos comandos que se desfazem.** Cada edição feita por uma ferramenta de autoria sabe fazer e desfazer, é aplicada entre os ticks e nunca durante o desenho (INV-04), e grava só pelos formatos da engine. O que está escolhido, os comandos e a gravação não dependem do ImGui ([P-0043](../PROPOSALS.md)). O código dos comandos chega com a primeira edição de verdade: o visualizador de modelos não edita nada.
5. **O `Engine/Debug` continua com o log e o profiler (o Tracy).** As ferramentas em ImGui da lista do ADR 0013, inclusive o inspetor e o console que a III.2 põe na pasta `Debug/`, entram como painéis da casca do `Engine/Authoring`, cada uma na fatia que precisar dela.

O resto dos ADRs 0013 e 0033 continua valendo. Este ADR muda só o dono do ImGui e acrescenta o cabeçalho do item 3 às exceções do INV-10.

## Consequências

- **Melhor:** o ImGui e a casca nunca chegam ao jogador, porque o build de jogador nem compila o `Engine/Authoring` (INV-19).
- **Melhor:** o Platform e o Render continuam escondendo as peças internas do SDL (a janela, cada evento, o dispositivo da placa e o desenho em andamento), e o SDL continua com dois donos.
- **Melhor:** o texto digitado e a lista 2D não são peças só da ferramenta: a interface do jogo (M6) vai usar as duas.
- **Melhor:** as pontes próprias são escritas para não pedir memória a cada quadro (INV-13), o que o ligador pronto do SDL não garante.
- **Pior:** mais código nosso, umas duas tarefas a mais do que com os ligadores prontos: as duas pontes, as duas peças neutras e os shaders da lista 2D, compilados no Windows como diz o [ADR 0048](0048-shaders-compilados-no-windows.md).
- **Pior:** a área de transferência, os formatos do cursor do mouse, a posição da composição de texto e a escala da interface em telas de alta resolução, que os ligadores prontos trazem, ficam para o M6, como item provisório ([plano da fatia 5](../../specs/0005-imgui/plan.md#simplificações-provisórias)).
- **Pior:** os painéis dos jogos usam o ImGui diretamente, pelo cabeçalho único. Trocar de biblioteca refaria os painéis, mas não a casca, a escolha nem os comandos.
- **Exigido:** o INV-10 da [ARCHITECTURE](../ARCHITECTURE.md#invariantes) passa a citar este ADR. A checagem `architecture` aceita o ImGui só nos três lugares do item 1 e o recusa no resto, inclusive no `Engine/Debug`; a checagem `structure` recusa o `Engine/Authoring` fora do bloco `if(NEXUM_AUTHORING)` do `CMakeLists.txt` principal. A tabela "Ajustes feitos na adoção" da [cópia da spec](../referencia/README.md#ajustes-feitos-na-adoção) registra o desvio da III.2, e a linha do `imgui` no [THIRD_PARTY](../THIRD_PARTY.md) cita o módulo e este ADR.

## Alternativas consideradas

- **O mesmo módulo novo, com os ligadores prontos do ImGui** (um para o SDL e outro para o SDL GPU): menos código agora, umas duas tarefas a menos. O preço: o SDL ganharia um terceiro dono, e o Platform e o Render teriam de entregar as peças internas do SDL a outro módulo. E o ligador pronto pode pedir memória ao SDL a cada quadro, o que o teste de memória do quadro recusaria.
- **O ImGui no `Engine/Debug`, como dizem a III.2 e o ADR 0033:** exigiria inverter as dependências da engine e espalhar o ImGui por três módulos, dentro de condições do build, porque o `Engine/Debug` também entra no build de jogador.
