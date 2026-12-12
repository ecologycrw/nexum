---
id: 0005
titulo: O ImGui e a casca das ferramentas de autoria
status: em-andamento
aprovada-em: 2026-12-12
marco: M1
---

# Fatia 5: O ImGui e a casca das ferramentas de autoria

## Resumo para o dono

No fim desta fatia, o visualizador do `MuClient --authoring` ganha uma interface de janelas, feita com o ImGui. No alto fica um menu "Ferramentas", e cada ferramenta abre num painel que você arrasta, encaixa numa borda, empilha em abas ou solta. Você escolhe o modelo numa lista com busca e a animação com o mouse. A velocidade, a pausa, a luz e a câmera viram botões. Um painel Inspetor mostra os detalhes do que você escolheu: os ossos, as malhas, as texturas e as chaves. A arrumação das janelas fica salva no seu computador, e as teclas da fatia 4 continuam valendo como atalhos.

Por baixo, a fatia cria a "casca" que todas as ferramentas de autoria vão usar, como você pediu na [P-0043](../../docs/PROPOSALS.md): o lugar onde cada ferramenta entra como um painel, e um jeito único de escolher algo e ver os detalhes. Também entra a [P-0040](../../docs/PROPOSALS.md), já aceita: o `verify` do Windows passa a pegar os avisos que hoje só a CI do Linux pega.

## Decisões desta fatia

Estes pontos pedem o seu "sim" junto com a spec. Cada um traz a opção recomendada.

1. **Onde mora o ImGui (um ADR novo, o 0049).** Hoje, a regra do dono de cada biblioteca (INV-10 e [ADR 0033](../../docs/adr/0033-dono-de-cada-biblioteca-externa.md)) põe o ImGui no `Engine/Debug`, como a spec de referência. Mas isso não funciona: o ImGui precisa receber o teclado e o mouse, que vêm do `Engine/Platform`, e precisa desenhar, o que é do `Engine/Render`. O `Engine/Debug` fica **abaixo** desses dois, porque eles usam o log dele. E o `Engine/Debug` entra no build de jogador, onde o ImGui não pode entrar (INV-19). As opções:
   - **A (recomendada): um módulo novo da engine, o `Engine/Authoring`, que só existe no build de desenvolvimento e é o dono do ImGui.** Ele fica acima do Platform e do Render e usa só o que eles já oferecem a qualquer módulo. Para isso, os dois ganham duas peças neutras, sem nada do ImGui:
     - o **Platform** passa a entregar o texto digitado (para a busca da lista), além das teclas;
     - o **Render** ganha uma **lista 2D**: triângulos com textura, cor e um retângulo de corte, desenhados por cima da cena. É exatamente o que a interface do jogo vai precisar no M6, com o RmlUi, então a peça não é só da ferramenta.

     O ImGui é ligado a essas duas peças por um código nosso, pequeno, e o SDL continua com os dois donos de hoje. Os painéis de cada jogo (os do MU, aqui) usam o ImGui por um cabeçalho único do `Engine/Authoring`, como o `Math.hpp` faz com a GLM. Esse cabeçalho só existe no build de desenvolvimento: código do jogo que o usasse fora do modo de autoria nem compilaria no build de jogador.
   - **B: o mesmo módulo novo, mas com os ligadores prontos que vêm com o ImGui** (um para o SDL e outro para o SDL GPU). É menos código agora, umas duas tarefas a menos. O preço: o SDL ganha um terceiro dono, e o Platform e o Render teriam de entregar as peças internas do SDL (a janela, cada evento, o dispositivo da placa e o desenho em andamento) a outro módulo, o que hoje eles escondem de todos. E o ligador pronto pode pedir memória ao SDL a cada quadro, o que o teste de memória do quadro recusaria.
   - **C: o que a spec de referência diz, ao pé da letra, com o ImGui no `Engine/Debug`.** Exigiria inverter as dependências da engine e espalhar o ImGui por três módulos, dentro de condições do build. Não recomendo.

   Com a opção A, o ADR 0049 registra: o dono do ImGui passa a ser o `Engine/Authoring`; o cabeçalho único para os painéis; a lista 2D no Render; e a regra dos comandos que se desfazem (decisão 2). O texto do INV-10, a checagem `architecture` e a tabela "Ajustes feitos na adoção" da cópia da spec (uma trava) mudam junto. O `Engine/Debug` continua com o log e o profiler.
2. **A casca de todas as ferramentas, como a [P-0043](../../docs/PROPOSALS.md) propõe (recomendado).** Em vez de um ImGui só para o visualizador, a fatia entrega:
   - **as janelas acopláveis:** cada ferramenta abre numa janela que se arrasta, encaixa, empilha em abas ou solta. A arrumação e os painéis abertos ficam salvos num arquivo da sua pasta de usuário, fora do repositório, gravado quando o visualizador fecha;
   - **cada ferramenta como um painel, do mesmo jeito:** um nome, um lugar no menu "Ferramentas", o estado aberto ou fechado, e o desenho dele. A casca é da engine e não sabe o que é MU (INV-03). Os painéis do MU ficam no módulo do jogo, na área `Mu/Viewer`, que já existe, e se cadastram na casca. No visualizador, viram os painéis **Modelos**, **Animações** e **Controles**;
   - **um jeito único de escolher e inspecionar:** um lugar só diz o que está escolhido agora, e o painel **Inspetor**, da casca, mostra os detalhes pelo inspetor que o jogo cadastrou para aquele tipo de coisa. Aqui, um modelo (os ossos, as malhas com o estado e a textura, e as texturas com o tamanho) ou uma animação (as chaves, o modo de fim e a trava da raiz);
   - **os comandos que se desfazem, só como regra,** escrita no ADR 0049: cada edição do editor sabe fazer e desfazer, é aplicada entre os ticks e nunca durante o desenho (INV-04), e grava só pelos formatos da engine. O código chega com a primeira edição de verdade, porque o visualizador não edita nada.

   A outra opção é um ImGui só para o visualizador, sem o cadastro dos painéis, a escolha única e o Inspetor: uma ou duas tarefas a menos, e a casca ficaria para a primeira ferramenta seguinte.
3. **A biblioteca nova: o Dear ImGui 1.93.0, no ramo de janelas acopláveis** (a opção `docking-experimental` do pacote do vcpkg), na licença MIT, a versão da linha de base que o projeto já fixou. Entra sem os ligadores do pacote (decisão 1) e com a fonte de letras que vem com o ImGui, que tem só as letras do ASCII (veja a decisão 6). Fica entre as bibliotecas principais do `vcpkg.json`, como a `libjpeg-turbo` e a `cgltf`, que também só servem ao build de desenvolvimento: o build de jogador não compila o `Engine/Authoring`, então não liga o ImGui. A licença é conferida no pacote instalado antes de entrar no [THIRD_PARTY](../../docs/THIRD_PARTY.md). O [ADR 0013](../../docs/adr/0013-ferramentas-de-autoria-em-imgui.md) já escolheu o ImGui; falta o seu "sim" para a biblioteca entrar.
4. **A [P-0040](../../docs/PROPOSALS.md) como a primeira tarefa.** O passo `tidy` do `verify` passa a pedir ao `clang-tidy` também os avisos do compilador, com as opções que o Linux usa (`-Wextra`, `-Wpedantic`, `-Wconversion`, `-Wsign-conversion` e `-Wshadow`), como erro, em todos os arquivos C++, inclusive os testes, que recebem só esses avisos. Uma checagem nova confere que cada roteiro do CMake rodado com `-P` declara `cmake_minimum_required(VERSION 3.28)`. O que eu medi agora, no seu computador, com os 141 fontes e os 154 arquivos de teste de hoje:
   - **o tempo:** o passo levou 170 s com as regras de hoje. Com a proposta, os fontes levaram 141 s (a diferença para menos é variação da máquina, porque o trabalho é o mesmo) e os testes, 72 s a mais. O `verify` fica cerca de 1 minuto mais lento;
   - **os avisos:** nenhum, nem nos fontes nem nos testes, porque a CI do Linux já recusa esses avisos e o código de hoje passou por ela;
   - **a prova de que pega:** um arquivo sabotado, fora do repositório, com uma conversão de sinal e um campo faltando num inicializador (o mesmo tipo de erro da T09 da fatia 4) foi recusado com os dois avisos.

   Se aparecer um aviso que não deva ser corrigido, ele entra numa exceção com o motivo, que eu trago para você antes.
5. **As travas.** A fatia muda estas, cada uma explicada na tarefa, antes da edição:
   - **`scripts/dev.py`:** o passo `tidy` da decisão 4;
   - **`scripts/checks/`:** a checagem dos roteiros do CMake (decisão 4); a `architecture`, com o dono novo do ImGui e o cabeçalho único (decisão 1); e a `structure`, que passa a exigir o `Engine/Authoring` só dentro do bloco do modo de autoria do `CMakeLists.txt` principal, como já exige das ferramentas (INV-19);
   - **`vcpkg.json`:** o ImGui (decisão 3);
   - **`docs/referencia/README.md`:** a linha do ImGui em "Ajustes feitos na adoção" (decisão 1). A cópia da spec em si não muda;
   - **`tests/visual/approved/`:** a imagem aprovada da cena nova (veja "Prova visual"). Só você a copia para lá;
   - **`.clang-tidy` e `cmake/`:** só se a P-0040 ou o módulo novo pedirem. Se pedirem, eu explico antes.
6. **Os nomes com `%XX` continuam ([P-0029](../../docs/PROPOSALS.md)) (recomendado).** A P-0029 diz que o `/planejar` da fatia que mostrar os nomes dos ossos decide se eles passam a ser convertidos do coreano para UTF-8. Esta fatia mostra os nomes no Inspetor. Hoje, cada byte fora do ASCII aparece como `%XX`; nos arquivos reais, só 10 nomes de ossos e um nome de modelo têm esses bytes, e o original só procura ossos por nomes em ASCII. Converter pediria uma tabela do coreano (uma biblioteca nova ou uma tabela própria), refazer o cache inteiro e uma fonte de letras com o alfabeto coreano no ImGui. A recomendação é manter o `%XX` e deixar a P-0029 aberta, para rever no M7, junto com o [TD-0013](../../docs/TECH_DEBT.md) e a [P-0017](../../docs/PROPOSALS.md), que também tratam de textos fora do ASCII. A outra opção é fechar a P-0029 como recusada.
7. **Nenhuma mudança nos formatos da engine nem no contrato de rede.** O visualizador lê o modelo, as texturas e o índice do cache como estão. O arquivo da arrumação das janelas é o texto do próprio ImGui, só no computador do dev, e não é um formato da engine.
8. **As pendências com destino nesta fatia ou perto dela:**
   - **entram:** a P-0040 (decisão 4), a P-0043 (decisão 2), o [TD-0052](../../docs/TECH_DEBT.md), que sai (o título da janela passa a ser fixo, e o que ele mostrava vai para os painéis), e o caso do [TD-0013](../../docs/TECH_DEBT.md) no visualizador: escolhido na lista, o modelo de nome coreano não passa mais pela linha de comando. O TD-0013 continua no M7 para o resto (o `muimport` e os outros argumentos);
   - **não são acionadas:** a [P-0037](../../docs/PROPOSALS.md) (os painéis ficam na área `Mu/Viewer`, que já existe, e nenhuma área nova nasce no módulo MU) e o [TD-0021](../../docs/TECH_DEBT.md) (a textura das letras do ImGui fica no mesmo depósito de texturas da tela, então continua havendo um depósito só);
   - **continuam no M1, para depois desta fatia:** o [TD-0046](../../docs/TECH_DEBT.md), o TD-0051 e o TD-0055 (a fatia que animar as classes e os monstros), o TD-0044 (a rodada de 1 hora de fuzzing) e o TD-0009 (a conta de máquina);
   - **continua no M6:** o [TD-0053](../../docs/TECH_DEBT.md) (as teclas fixas no código). As teclas continuam como atalhos, e a camada de ações configurável chega com a interface do jogo;
   - **continuam abertas:** a P-0029 (decisão 6), a P-0028 (a queda do Windows da CI, que não voltou) e as outras propostas abertas, cada uma com o seu momento.

## Escopo

- **A P-0040,** antes do código novo (decisão 4).
- **O ImGui no projeto:** a biblioteca, o ADR 0049, o texto do INV-10, as checagens `architecture` e `structure` e a linha da cópia da spec (decisões 1, 3 e 5).
- **No `Engine/Platform`:** o texto digitado, em UTF-8, como um evento novo; ligar e desligar a digitação de texto numa janela; o texto também nos eventos de mentira dos testes; e a pasta de usuário do programa, onde a arrumação fica salva.
- **No `Engine/Render`:** a lista 2D (triângulos com textura, cor e retângulo de corte, misturados pelo alfa por cima da cena), com os shaders dela, desenhada na janela e no alvo sem janela, sem pedir memória a cada quadro.
- **O módulo novo `Engine/Authoring`,** só no build de desenvolvimento: o ImGui com a memória pedida pelo caminho que o contador dos testes vê; a ponte da entrada (eventos do Platform para o ImGui) e a do desenho (o que o ImGui desenha vira a lista 2D, com as texturas dele no depósito da tela); o fundo com encaixe e o menu "Ferramentas"; o cadastro dos painéis; a arrumação salva e lida; a escolha única e o painel Inspetor; e o cabeçalho único para os painéis dos jogos.
- **No visualizador (`Mu/Viewer`):**
  - os painéis Modelos (a lista dos modelos convertidos, lida do índice do cache num worker, com busca), Animações e Controles, e os inspetores do modelo e da animação;
  - os comandos do visualizador num lugar só, usados pelas teclas e pelos painéis;
  - o `--model` opcional: sem ele, o visualizador abre com a lista e nenhum modelo, e um modelo escolhido na lista troca o que está aberto;
  - o título fixo da janela (TD-0052 sai).
- **No `MuClient`:** a casca ligada no modo de autoria, com o teclado e o mouse indo primeiro para a casca; a digitação de texto ligada só quando um campo de texto está ativo; a arrumação lida da pasta de usuário ao abrir e gravada ao fechar; a captura da cena de prova nova; e a marca da casca, procurada nos bytes dos dois builds.
- **A documentação viva:** a página nova do módulo `Engine/Authoring`, as do Platform, do Render e do visualizador, o ARCHITECTURE, o VISUAL, o THIRD_PARTY, o TECH_DEBT e o STATUS.

## Fora do escopo

- **O editor de mapa e os editores de dados, os plugins em DLL e o Qt.** Você decide depois, quando os formatos de mapa e de dados estiverem estáveis, se o editor de verdade vem antes do M15 (o que muda o ROADMAP).
- **O código dos comandos que se desfazem:** chega com a primeira edição de verdade (decisão 2).
- **O inspetor automático de qualquer tipo da engine:** o M4, com as entidades. Aqui, cada tipo tem o inspetor que o jogo escreve.
- **As outras ferramentas da lista do [ADR 0013](../../docs/adr/0013-ferramentas-de-autoria-em-imgui.md):** o visualizador de mapa e a visão 2D da grade (a parte 2 do M2), o inspetor de pacotes, o console e o painel de medições. Cada uma entra como um painel novo, na fatia que precisar dela.
- **As janelas do ImGui fora da janela do programa** (as "viewports" do ImGui): os painéis ficam dentro da janela do `MuClient`.
- **A área de transferência (copiar e colar), os formatos do cursor do mouse, a posição da composição de texto de idiomas como o coreano e a escala da interface em telas de alta resolução:** itens provisórios, com destino no M6, quando a interface do jogo precisar das mesmas coisas.
- **A conversão dos nomes para UTF-8** ([P-0029](../../docs/PROPOSALS.md)): decisão 6.
- **A velocidade de cada animação no jogo, a escolha automática da pasta das texturas de cada família e a mistura entre duas animações:** continuam como na fatia 4 (TD-0055, TD-0046 e TD-0054).

## Critérios de aceitação

Cada critério é provado por um teste automático com a etiqueta `[0005-CA-xx]` ou por uma verificação manual descrita no report.

- **CA-01:** o passo `tidy` do `verify` pede ao `clang-tidy` também os avisos do compilador (`clang-diagnostic-*`), com as opções de aviso do Linux, como erro, em todos os arquivos C++, e nos testes só esses avisos. Um arquivo sabotado com uma conversão de sinal que o MSVC aceita faz o passo falhar com o nome do aviso. Uma checagem recusa um roteiro do CMake rodado com `-P` sem `cmake_minimum_required(VERSION 3.28)`, com os testes dela e a sabotagem. O report traz o tempo do passo antes e depois, copiado da saída (P-0040).
- **CA-02:** a checagem `architecture` aceita o ImGui só no `Engine/Authoring` (a pasta `Private/`, o `CMakeLists.txt` e o cabeçalho único) e o recusa em qualquer outro lugar, inclusive no `Engine/Debug`. A checagem `structure` recusa o `Engine/Authoring` fora do bloco do modo de autoria do `CMakeLists.txt` principal. Testes das duas checagens, com a sabotagem.
- **CA-03:** o programa do build de jogador não tem a casca: um teste procura nos bytes do `MuClient` a marca que só a casca tem e não a acha; no build de desenvolvimento, o mesmo teste a acha. A marca da fatia 4 (CA-19 dela) continua valendo.
- **CA-04:** o `Engine/Platform` entrega o texto digitado em UTF-8, como um evento, só enquanto a digitação de texto está ligada na janela. Um texto maior que o espaço do evento chega em vários eventos, sem cortar uma letra no meio. Os eventos de mentira dos testes aceitam texto e recusam bytes que não são UTF-8, com o motivo. A pasta de usuário do programa existe depois de pedida e aceita gravar e apagar um arquivo.
- **CA-05:** o `Engine/Render` desenha a lista 2D por cima da cena: a cor de cada pixel é a do texel vezes a cor do vértice, misturada pelo alfa com o que já está lá, só dentro do retângulo de corte de cada comando, sem mudar o alfa do alvo. Três casos com os pixels esperados, escritos no plano, conferidos no alvo sem janela em cada backend que o sistema oferece. Uma lista que não cabe, um índice além dos vértices, um handle de textura recusado ou um retângulo inválido são recusados com o motivo, e nada é desenhado.
- **CA-06:** os shaders da lista 2D, gravados no repositório, são iguais, byte a byte, ao que o `SDL_shadercross` gera do HLSL, no Windows. No Linux e no macOS, o teste é pulado e aparece como pulado, como na fatia 4.
- **CA-07:** a casca cadastra painéis com um nome e um lugar no menu "Ferramentas", e o menu abre e fecha cada um. Um painel de teste, sem nada do MU, prova que a casca é neutra. Um nome repetido ou vazio é recusado com o motivo.
- **CA-08:** fechar grava a arrumação das janelas e os painéis abertos no arquivo da pasta de usuário; abrir de novo os restaura. Sem o arquivo, ou com um arquivo estragado, a casca abre com a arrumação padrão, escreve um aviso no log e não falha. A gravação acontece fora dos quadros (INV-06).
- **CA-09:** a casca tem uma escolha só: escolher algo de um tipo mostra no Inspetor o inspetor cadastrado para esse tipo; sem escolha, o Inspetor diz que nada foi escolhido; uma escolha de um tipo sem inspetor diz isso. Escolher outra coisa troca a anterior.
- **CA-10:** o teclado e o mouse vão primeiro para a casca. Com o ponteiro sobre um painel, arrastar e girar a roda não mexem na câmera. Com um campo de texto ativo, as teclas escrevem no campo e não acionam os atalhos do visualizador. Fora dos painéis e dos campos, as teclas e o mouse fazem o mesmo que na fatia 4.
- **CA-11:** o painel Modelos lista os modelos convertidos do índice do cache, lido num worker, em ordem e com o nome que o `--model` aceita; a busca filtra a lista sem diferenciar maiúsculas; escolher um modelo o carrega no lugar do anterior e o deixa escolhido no Inspetor. O teste usa o cache de teste do visualizador. Um índice que não existe ou é inválido aparece no painel com o motivo, sem derrubar o programa.
- **CA-12:** o painel Animações lista as animações do modelo, e escolher uma faz o mesmo que as setas. O painel Controles faz o mesmo que as teclas: a pausa, uma chave, a velocidade, o modo de fim, a luz e a câmera de volta ao começo. O Inspetor mostra o modelo (os ossos, as malhas com o estado e a textura, e as texturas com o tamanho) e a animação (o número de chaves, o modo de fim e a trava da raiz).
- **CA-13:** `MuClient --authoring --cache PASTA`, sem `--model`, abre a casca com a lista e nenhum modelo; com `--model`, abre o modelo e o deixa escolhido na lista. O título da janela é dado uma vez e não muda enquanto a animação toca: um teste anda 100 ticks com a animação tocando e confere que o título continua o mesmo (TD-0052).
- **CA-14:** com a casca e os quatro painéis abertos e um modelo animando, depois dos quadros de aquecimento, 1.000 quadros não pedem memória, contando o ImGui e o SDL (INV-13).
- **CA-15:** a cena de prova da casca é igual à imagem aprovada por você, com a tolerância escrita na "Prova visual", nos 3 sistemas da CI. A cena de prova da fatia 4 continua igual à aprovada.
- **CA-16 (verificação manual):** na sua pasta de arquivos reais, já importada no cache, a lista mostra os modelos convertidos, e 5 modelos de famílias diferentes, escolhidos na lista, abrem com as texturas e animam, inclusive o de nome coreano, que a linha de comando não abria (TD-0013). Você arruma as janelas, fecha, abre de novo e acha a mesma arrumação. O report traz o número de modelos da lista e o tempo de quadro com os painéis abertos, copiados da saída do programa.

## Paridade

Não se aplica. A casca e os painéis são ferramentas do desenvolvimento e não reproduzem nada do original. O visualizador continua desenhando e animando como na fatia 4, com as mesmas fontes da central, e a cena de prova dela (CA-15) prova que nada mudou.

## Prova visual

- **Cena de prova:** o boneco próprio da fatia 4, na mesma chave e no mesmo α, agora com a casca por cima, em 1024 × 768: o menu "Ferramentas" no alto, os painéis Modelos e Animações empilhados em abas à esquerda, o Inspetor à direita, com o boneco escolhido, e os Controles embaixo, na arrumação padrão. A cena é capturada sem janela, com tempos de quadro fixos e sem o ponteiro do mouse, com `MuClient --authoring --capture ARQUIVO --tools`. Sem `--tools`, a captura continua sendo a cena da fatia 4.
- **O que a imagem precisa mostrar:** o boneco no centro, igual ao da fatia 4; os painéis com o título e o conteúdo legíveis (as letras sem borrão nem espelho); o painel Modelos com a mensagem de que não há cache aberto; as animações do boneco na lista, com a que toca marcada; os ossos, as malhas e as texturas do boneco no Inspetor; e os botões dos Controles. Nada preto, vazio ou de uma cor só (o guia visual).
- **Comparação:** com a imagem que você aprovar (`tests/visual/approved/0005-authoring-shell.png`), com tolerância de 1 nível por canal e nenhum pixel acima dela. Se uma placa por software da CI desenhar algum pixel diferente, como o llvmpipe fez na fatia 4, eu trago a diferença para você decidir, sem mudar a tolerância por conta própria.
- **Fluidez:** as metas valem a partir do M3. O report traz o tempo médio e o do pior 1% dos quadros com os painéis abertos, no seu computador (CA-16).

## Como o dono testa

1. **A prova de que passou:** a CI verde no PR. Se quiser rodar no seu computador:

   ```powershell
   py scripts/dev.py verify
   ```

2. **Compile o build de desenvolvimento,** se ainda não estiver compilado:

   ```powershell
   py scripts/dev.py build
   ```

3. **O cache:** use o `cache\mu` das fatias 3 e 4. Se ele não existir mais, refaça com o comando da página [MuImport](../../docs/modules/muimport.md#como-usar).
4. **Abra o visualizador sem modelo:**

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

   - A janela abre com o menu "Ferramentas" no alto e os painéis na arrumação padrão, sem modelo no centro.
   - No painel Modelos, digite parte de um nome na busca (por exemplo, `monster`) e escolha um modelo com o mouse. Ele deve aparecer no centro, animando, e o Inspetor deve mostrar os detalhes dele.
   - No painel Animações, escolha outra animação. No painel Controles, teste a pausa, uma chave por vez, a velocidade, o modo de fim, a luz e a câmera de volta ao começo.
   - No Inspetor, abra a lista dos ossos, das malhas e das texturas. Escolha uma animação e veja as chaves dela.
5. **Arrume as janelas:** arraste um painel pelo título até outra borda até ele encaixar, empilhe dois em abas, solte um no meio da tela, e feche um pelo menu "Ferramentas". Feche o programa e abra de novo com o mesmo comando: a arrumação deve ser a mesma.
6. **Os atalhos e o mouse:** com o ponteiro fora dos painéis, arraste para girar a câmera e use a roda; as teclas da fatia 4 continuam funcionando. Com o ponteiro sobre um painel, a câmera não deve se mexer. Com o cursor na busca, as letras devem ir para a busca, e não acionar os atalhos.
7. **O modelo de nome coreano:** procure na lista o modelo que a linha de comando não abria na fatia 3 (o report diz qual é) e abra-o.
8. **O build de jogador continua recusando o visualizador:**

   ```powershell
   py scripts/dev.py release
   .\build\windows-release\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

   A resposta deve ser uma mensagem de opção desconhecida, com o código 2.
