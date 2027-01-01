# Glossário

Termos usados no projeto, em português simples.

| Termo | Significado |
|---|---|
| **A\*** | O algoritmo clássico para calcular um caminho entre dois pontos desviando dos obstáculos. No MU, quem calcula o caminho é o cliente; o servidor só confere passo a passo |
| **Adaptador de servidor** | O encaixe único entre o jogo e o servidor. Do outro lado pode estar o OpenMU ao vivo ou o replay de uma gravação, e o jogo não sabe qual dos dois é. As ordens do jogador, como a de andar, saem por ele |
| **ADR** | *Architecture Decision Record*: um registro curto de uma decisão importante, com o motivo e as alternativas. Fica em `docs/adr/` |
| **Alocação de memória** | Quando o programa pede ao computador um pedaço novo de memória. Pedir no meio do jogo pode causar pequenos travamentos, por isso o caminho quente usa arenas |
| **Antialiasing (MSAA)** | Suavizar os "serrilhados" nas bordas dos objetos. O MSAA faz isso calculando cada ponto da tela mais de uma vez (2, 4 ou 8 amostras). No Classic vem desligado, como no MuMain |
| **AO** | Oclusão de ambiente: escurece cantos, bases de parede e o chão embaixo dos objetos, onde a luz chega menos |
| **Área de um módulo** | Uma parte do Kit ou do módulo MU com um assunto só, numa pasta própria, como `World` (o que o cliente sabe do mundo) e `MapTool` (a ferramenta do mapa). O arquivo `areas.txt` de cada módulo diz quais áreas existem e quem pode usar quem, e uma checagem automática recusa o resto |
| **Arena** | Um bloco de memória reservado uma vez e zerado a cada quadro ou a cada tick, para os dados temporários |
| **Asset** | Tudo o que não é código: modelos 3D, animações, texturas, ícones, sons |
| **Atributos de uma célula** | O que o arquivo do mapa diz de cada célula do chão: zona segura, sem passagem, sem chão, água, altura especial ou ação. Uma célula pode ter mais de um, ou nenhum, e então é o chão comum. A ferramenta do mapa dá uma cor a cada um |
| **Áudio 3D** | Uma opção do Nexum, separada do Enhanced: o som vem da posição de quem o fez, e há volumes extras (ambiente, interface). O original toca os efeitos sempre em 2D |
| **Aviso de pronto** | A mensagem em que o cliente diz ao servidor "terminei de carregar o mapa" (`C1 F3 12`). O servidor só a espera na troca de mapa |
| **Bloom** | O brilho que "vaza" em volta das partes mais claras da tela. No Enhanced, só os efeitos de luz (magias, fogo) brilham assim |
| **Branch** | Uma linha de trabalho paralela no Git. Cada fatia é feita na sua branch, sem mexer na versão oficial |
| **Build de desenvolvimento (Dev)** | A versão compilada para desenvolver: com conferências extras e com o modo de autoria |
| **Build de jogador** | A versão otimizada que vai para quem joga, sem modo de autoria, socket de automação nem inspetor de pacotes |
| **C1, C2, C3, C4** | Os quatro tipos de pacote do protocolo do MU. C1 e C3 têm tamanho de 1 byte; C2 e C4, de 2 bytes. C3 e C4 são cifrados |
| **CA** | Critério de aceitação: uma frase verificável que diz quando uma fatia está pronta (por exemplo, `CA-01`) |
| **Cache convertido** | A pasta, na máquina do dev, com os arquivos originais já convertidos pelo `muimport` para os formatos da engine. Os áudios são a exceção: ficam como cópias idênticas, sem conversão |
| **Câmera aérea** | A câmera do jogo, que olha o mapa de cima e de um lado, sempre com os mesmos ângulos, e segue o personagem. O zoom só muda a distância dela, e uma janela mais larga mostra mais dos lados, sem esticar nada |
| **Casca das ferramentas** | A base comum de todas as ferramentas de autoria, no módulo `Engine/Authoring`: o menu "Ferramentas", as janelas dos painéis, que se arrastam, se encaixam nas bordas, se empilham em abas ou ficam soltas, a escolha única com o Inspetor e a arrumação das janelas salva no computador do dev. Só existe no build de desenvolvimento |
| **Célula** | Um quadrado do chão de um mapa, dito por dois números, X e Y. É assim que o servidor diz onde cada um está. Um mapa do MU tem 256 × 256 células |
| **Central de conhecimento** | Um projeto separado, só no computador do dono, que estuda o MuMain e o OpenMU e escreve specs, achados e lições |
| **Chave e clipe** | Um clipe é uma animação de um modelo, como "andar" ou "atacar", e cada chave é uma pose dela, com a posição e o giro de cada osso. O jogo anda de chave em chave a cada tick, numa velocidade que é dado do jogo, e a tela mostra a mistura entre duas chaves |
| **Chão especial** | O chão de um mapa que pede algo que o de Lorencia não tem, como a água animada de Atlans ou a lava que anda. São 17 mapas, que por enquanto só abrem em 2D, e o painel diz o motivo |
| **Checksum** | Uma conta sobre os bytes de um arquivo, guardada dentro dele. Refazer a conta e comparar os dois números mostra se o arquivo mudou ou chegou cortado. O `muimport` confere o das tabelas de dados do jogo |
| **CI** | Integração contínua: os testes que rodam nas máquinas do GitHub a cada envio de código, nos 3 sistemas |
| **Classic** | O modo de aparência da paridade: espaço gama, luz por vértice e materiais clássicos, para ficar próximo do original |
| **clang-tidy** | Uma ferramenta que lê o código C++ e aponta erros e práticas perigosas |
| **CMake** | A ferramenta que descreve como o código C++ é compilado |
| **Codec** | O código que transforma pacotes em dados e dados em pacotes. No Nexum ele é gerado a partir dos XML do OpenMU |
| **Commit** | Um ponto de salvamento no histórico do Git |
| **Conta de máquina** | A conta do GitHub usada só pela IA. Ela envia código e abre PRs, mas não aprova nem faz merge |
| **Coordenada dupla** | Cada personagem tem uma posição em células (a que o servidor conhece) e uma posição contínua no mundo (a que aparece na tela) |
| **Correção** | A mensagem em que o servidor põe o personagem em outra célula, quase sempre porque não aceitou um pedido de andar. O personagem vai para lá na hora, e o caminho acaba. A ferramenta do mapa conta quantas houve |
| **Dialeto de pacotes** | A família de formatos que o OpenMU usa com um cliente, escolhida pela versão que o cliente manda no login. O Nexum usa o dialeto 106.3, o "Extended" |
| **Enhanced** | O modo de aparência aprimorado, criado pelo MuMain: filtragem de textura, iluminação aprimorada, luzes dinâmicas, luz do sol, light mood, pós-processamento e antialiasing, sem compromisso de paridade. Não inclui o som |
| **Enquadramento** | Cortar o fluxo contínuo de bytes do TCP em mensagens separadas, lendo o tamanho no cabeçalho |
| **Época** | Um número local que muda a cada conexão e a cada troca de mapa. Mensagens e eventos de uma época velha são descartados |
| **Escada de erros** | A regra da retrospectiva para um erro que se repete: na segunda vez, vira uma regra escrita; se uma máquina puder conferi-la, vira uma trava |
| **Estado da malha** | Como uma malha de um modelo é desenhada no Classic: opaca, com recorte e mistura (as partes transparentes, como penas e folhas) ou com brilho (somada à imagem). Fica de fora do desenho quando o nome da textura pede. O módulo MU decide o estado pelas marcas do material e pela transparência da textura |
| **Evento neutro** | A tradução de um pacote para algo que o jogo entende sem saber de bytes, como "o objeto X entrou na visão em P" |
| **Fatia** | Uma etapa pequena e completa do desenvolvimento, que entrega algo que dá para ver funcionando ou medir |
| **Ferramenta do mapa** | A tela do modo de autoria que mostra um mapa do cache em duas abas: o chão em 3D, pela câmera do jogo, e o mapa visto de cima, como uma planta, com uma cor para cada atributo das células. Numa sessão ao vivo ou gravada, as duas mostram também o personagem e os objetos em volta dele, e, ao vivo, um clique com o botão direito manda o personagem andar até a célula (`MuClient --authoring --map`) |
| **Folga de uma cena** | Quantos pontos de uma imagem de prova ainda podem ficar um pouco diferentes da aprovada. As máquinas do GitHub não têm placa de vídeo e desenham alguns pontos de outro jeito. O dono aprova a folga junto com a imagem |
| **FPS** | Quadros por segundo: quantas vezes por segundo a janela é redesenhada |
| **Fuzzing** | Alimentar um leitor ou decodificador com milhões de dados aleatórios ou estragados para achar o que o derruba. Cada leitor é um **alvo**: a CI roda cada alvo por 60 segundos, e, antes de um marco fechar, cada um roda 1 hora inteira, a hora de fuzzing |
| **glTF** | Um formato aberto de modelos 3D e animações. O `muimport` exporta para ele, para conferir um modelo no Blender |
| **GPU** | A placa de vídeo. A **integrada** vem junto do processador e é mais fraca que uma placa separada |
| **Grade de alturas** | O arquivo do cache com a altura do chão de um mapa, um número por célula (`.nxheight`). O `muimport` faz uma para cada um dos 48 mapas que têm o arquivo, e o chão em 3D as usa |
| **Grade de células** | O arquivo do cache com um número de 0 a 255 para cada célula de um mapa (`.nxcells`). O `muimport` guarda nela os atributos das células, e a ferramenta do mapa os mostra |
| **Grade do chão** | O arquivo do cache com o que cobre o chão de um mapa (`.nxtiles`): para cada célula, o desenho de baixo, o de cima e a mistura entre os dois. O `muimport` a grava, e o chão em 3D a usa |
| **Grade de luz** | A luz do chão de um mapa, uma cor para cada canto das células, com as luzes das tochas e das magias somadas. O chão, os personagens e os objetos leem a mesma grade. Hoje, só o chão a usa, com a luz fixa do mapa |
| **GridRpg** | O kit do gênero do Nexum: os sistemas de um RPG de ação em grade, sem nada específico do MU |
| **Handle geracional** | Uma referência a algo que pode deixar de existir, feita de um índice e de uma "geração". Um handle velho nunca aponta para um objeto novo que ocupou o mesmo lugar |
| **Hook** | Um script que roda automaticamente antes ou depois de uma ação (um commit, um comando da IA) e pode bloqueá-la |
| **ImGui (Dear ImGui)** | A biblioteca das janelas das ferramentas de autoria. Desenha as janelas de novo a cada quadro, dentro do próprio programa, e some do build de jogador. No Nexum, só o `Engine/Authoring` a usa |
| **Índice do cache** | O arquivo `cache.nxindex`, dentro do cache convertido, que diz o que cada arquivo da instalação virou: convertido, só conferido, outro conteúdo, recusado ou com falha. Com ele, a importação seguinte refaz só o que mudou |
| **Inspetor** | O painel da casca que mostra os detalhes do que está escolhido agora: de um modelo, os ossos, as malhas e as texturas; de uma animação, as chaves e o fim; de uma célula do mapa, os atributos e o que cada regra de andar diz; de um objeto do mundo, o que o servidor disse dele |
| **Interpolação de render** | Com o tick fixo, a tela desenha "entre" dois ticks, misturando o estado anterior e o atual. Assim o movimento fica liso a 144 Hz, com a lógica a 25 Hz |
| **Invariante** | Uma regra que nenhuma mudança pode violar (`INV-01`…, em [ARCHITECTURE.md](ARCHITECTURE.md#invariantes)) |
| **KTX2** | Um formato aberto de texturas, da mesma organização que criou o glTF (a Khronos). O cache guarda as texturas num pedaço dele |
| **Light mood** | A luz própria de cada mapa no Enhanced: deixa a luz fixa do chão mais escura, para tochas, fogueiras e magias se destacarem. No Classic fica desligado |
| **Linha vermelha** | A regra de que a Engine e o Kit não sabem o que é MU: nenhum nome, número ou código de pacote do jogo dentro deles. Uma checagem automática confere |
| **Lista 2D** | O que um quadro desenha por cima da cena em 3D: triângulos com textura e cor, cada grupo só dentro de um retângulo. Hoje leva as janelas das ferramentas; no M6, também a interface do jogo |
| **LUT de cor** | Uma tabela que troca cada cor da tela por outra, para dar um tom próprio a cada mapa. No Enhanced é opcional e nunca clareia a imagem |
| **Luz das encostas** | Se as encostas viradas para longe do sol ficam mais escuras no modo Classic. O jogador escolhe: a do MuMain, sem essa sombra (o padrão), ou a do código de 2021, com ela ([ADR 0057](adr/0057-render-forward-e-luz-das-encostas.md)). Por enquanto, a troca fica no painel Camadas da ferramenta do mapa |
| **`main`** | A branch principal: a versão oficial, aprovada pelo dono |
| **Malha** | A superfície de um modelo 3D, feita de triângulos. Um modelo pode ter várias, cada uma com a sua textura |
| **Marcas do material** | O que o nome da textura de uma malha pede ao desenho, como "pode brilhar" ou "fica escondida". O `muimport` as lê do nome e as grava no modelo; a engine só as guarda, e o módulo MU sabe o que cada uma quer dizer |
| **Marco** | Um objetivo grande do roteiro (M0 a M15), como "rede sem gráficos". Pode virar várias fatias |
| **Merge (squash)** | Juntar uma branch na `main`. O *squash* transforma todos os commits da branch num commit só |
| **Mipmaps** | Cópias menores de uma textura, que a placa de vídeo usa de longe para a imagem não cintilar |
| **Modo de autoria (Authoring)** | O modo do build de desenvolvimento com as ferramentas em ImGui: inspetores, visualizadores, editores e console. Hoje ele tem o visualizador de modelos (`MuClient --authoring`) e a ferramenta do mapa (`MuClient --authoring --map`), com as ferramentas da casca |
| **Módulo** | Uma peça da engine com função própria, guardada numa pasta com o código e os testes dela. `Core` e `Platform` são módulos |
| **Módulo MU** | A camada de cima, em `Games/MuOnline`: tudo o que é específico do MU e do OpenMU |
| **muimport** | A ferramenta do dev do cliente de MU: lê os arquivos originais da instalação dele e grava o cache convertido. O jogador não a usa |
| **MuMain** | O cliente open source em C++ estudado pela central. Não tem licença, e o Nexum nunca lê o código dele |
| **Normal aproximada** | A normal diz para que lado cada ponto de uma malha está virado, e a luz depende dela. No MU, ela pode seguir um osso diferente do osso do ponto; no glTF, cada ponto tem um osso só. Por isso, quando os dois ossos giram de jeitos diferentes, a normal só fica exata na pose de referência, e o `muimport` avisa quantos cantos isso afeta |
| **Ocupação** | As células de um mapa onde há alguém agora, refeitas a cada tick. O caminho desvia delas, como das paredes |
| **OpenMU** | O servidor open source em C#, com licença MIT. É o servidor do Nexum, sem modificações |
| **Ordem de andar** | O pedido do jogador para o personagem ir até uma célula. No jogo, é um valor simples, sem nada de bytes, que só vira um pacote na hora de sair para o servidor. A gravação guarda cada trecho pedido, e o replay o repete |
| **Osso** | Uma peça do esqueleto invisível de um modelo. A animação move os ossos, e cada ponto da malha segue o seu |
| **"Outro jogo" dos testes** | Um jogo de mentira, em `tests/architecture/OtherGame`, com regras próprias, que usa só a Engine e o Kit. Ele prova que os dois servem a um jogo que não é o MU, e uma checagem automática exige que ele use cada área do Kit |
| **Painel** | Uma ferramenta da casca, numa janela própria, com uma linha no menu "Ferramentas" que a abre e fecha, como os painéis Modelos, Animações e Controles do visualizador e os painéis Chão, Mapa e Camadas da ferramenta do mapa |
| **Paleta de ossos** | A lista com o lugar de cada osso de um modelo no quadro, que a placa de vídeo usa para pôr cada ponto da malha no lugar (o skinning) |
| **Paridade (P0 a P3)** | Os níveis de fidelidade ao original: P0 protocolo, P1 comportamento, P2 visual clássico, P3 visual aprimorado. Cada nível tem um teste |
| **Pasta de usuário** | A pasta onde um programa guarda os próprios arquivos no computador de quem o usa, fora da instalação e do repositório (no Windows, dentro de `%APPDATA%`). O `MuClient` guarda nela a arrumação das ferramentas |
| **Parte do chão** | Um pedaço de 16 × 16 células do chão de um mapa. A cada quadro, só as partes que a câmera vê vão para o desenho |
| **Passo** | A ida de uma célula até uma das oito vizinhas. No ritmo básico do original, o de todos por enquanto, um passo reto leva 333 milésimos de segundo, e um na diagonal, 471. A marca desliza entre as duas células nesse tempo |
| **Perfil de uma tabela** | O que a central descreveu de uma tabela de dados do jogo: onde ela fica, o tamanho, as quantidades e o checksum. O `muimport` compara cada tabela da instalação com o perfil dela, e uma diferença é um aviso no relatório, não uma falha |
| **Picking** | Descobrir o que está sob o cursor do mouse: uma célula do chão ou um objeto |
| **Pior 1%** | O tempo que 99 de cada 100 quadros não passam. Mostra os engasgos, que a média esconde |
| **Pose de referência** | A posição dos ossos em que o glTF exportado mostra o modelo parado: a primeira chave da primeira animação que tem chaves. O visualizador enquadra o modelo nela, e é ela que ele mostra numa animação sem chaves |
| **Ponto de controle** | O retrato resumido do mundo (a impressão do estado, os objetos na visão e os itens) que a gravação guarda a cada 5 segundos e no fim. O replay confere se chegou ao mesmo retrato |
| **Pilha de passes** | O jeito de descrever um material clássico: o modelo é desenhado mais de uma vez, com modos diferentes, e o nível do item escolhe quantos passes extras ele recebe |
| **Pilha de texturas** | As texturas do chão de um mapa guardadas juntas na placa de vídeo, uma por camada e todas do mesmo tamanho, para o chão inteiro ser desenhado sem trocar de textura |
| **PR** | *Pull Request*: o pedido para juntar uma branch na `main`. É onde o dono revisa e aprova |
| **Previsão (ou predição)** | O cliente mostra uma ação antes da resposta do servidor (começar a andar, a animação de ataque), para parecer rápido. A resposta confirma, encurta ou corrige, e o cliente sempre obedece |
| **`Private`** | A pasta de um módulo com os detalhes internos, que os outros módulos não podem usar |
| **Prova visual** | A conferência da imagem gerada por uma fatia. As regras ficam em [VISUAL.md](VISUAL.md#prova-visual) |
| **`Public`** | A pasta de um módulo com o que os outros módulos podem usar |
| **Push** | Enviar os commits para o GitHub |
| **Quadro** | Uma imagem da janela. O quadro roda no ritmo do monitor; a lógica roda em ticks |
| **RAII** | Uma regra de C++: todo recurso tem um dono, e ele é liberado automaticamente quando o dono deixa de existir |
| **Recusado como no original** | Um arquivo da instalação que o `muimport` não converte porque, segundo a central, o jogo original também não o abre, como uma imagem maior que o limite. O relatório o conta à parte das falhas |
| **Regra de andar** | O que decide, pelos atributos de uma célula, se dá para andar nela. No MU, o cliente e o servidor têm cada um a sua, e a do servidor é mais rígida. A camada "só o cliente anda" da ferramenta do mapa marca as células onde o servidor recusaria o passo. O caminho do personagem usa sempre a do servidor |
| **Render graph** | Uma descrição automática dos passes de desenho. Adiado: o Nexum usa uma lista fixa de passes |
| **Replay** | Reproduzir uma sessão gravada (`.mucap`) sem servidor, conferindo cada tick e cada ponto de controle, para saber que o jogo chega ao mesmo estado com as mesmas mensagens. O personagem repete as ordens de andar gravadas, e um clique não faz nada |
| **Retrato** | A cópia interpolada do mundo que o desenho recebe. O desenho só lê o retrato |
| **RHI** | A camada que esconde as diferenças entre Direct3D 12, Vulkan e Metal. No Nexum, é o SDL GPU |
| **RmlUi** | A biblioteca de interface, que usa RML e RCSS, parecidos com HTML e CSS |
| **Rubberband** | O "elástico": quando o servidor corrige a posição, o personagem é puxado para onde realmente está |
| **Sala limpa** | Escrever um programa novo a partir de **descrições** de comportamento, sem copiar o código do original. Regra central do Nexum |
| **Sanitizer** | Uma ferramenta que roda junto com os testes e detecta erros de memória |
| **SDL3 e SDL GPU** | A biblioteca que cuida da janela, da entrada e da placa de vídeo, em Windows, Linux e macOS |
| **Semente (fuzzing)** | Um arquivo pequeno de exemplo, feito pelo próprio Nexum, de onde o fuzzing parte para criar os dados estragados. As sementes também rodam como um teste comum em todo build |
| **Servidor autoritativo** | O servidor é o único que decide o resultado (dano, posição, drop). O cliente só pede e mostra |
| **SHA-256** | Uma "impressão digital" de 32 bytes de um arquivo: qualquer mudança no arquivo muda a impressão. O `muimport` a usa para saber se um arquivo mudou desde a última importação |
| **Shader** | Um programa pequeno que roda na placa de vídeo e decide onde e com que cor cada ponto aparece. Os do Nexum são escritos em HLSL e compilados pelo dev, que grava o resultado no repositório; o jogo não traz o compilador |
| **Skinning** | Deformar a malha de um personagem de acordo com os ossos do esqueleto |
| **Spec** | Uma especificação: na central, a descrição completa de um formato ou sistema; no Nexum, o que uma fatia entrega e como saber que está pronta |
| **Textura** | A imagem que cobre uma malha ou o chão |
| **Thread** | Uma linha de trabalho do programa. Várias rodam ao mesmo tempo, para uma não esperar pela outra |
| **Tick fixo** | A lógica do jogo avança em passos de 40 ms (25 por segundo), não importa o FPS |
| **Trava** | Qualquer proteção automática: hook, permissão, teste de arquitetura, CI, regra do GitHub |
| **Trecho** | A parte de um caminho que vai num pedido só ao servidor, de até 13 passos. Um caminho longo vira vários trechos, e o seguinte só sai com o anterior terminado e respondido. Um trecho pode ser confirmado, encurtado, corrigido ou ficar sem resposta |
| **vcpkg** | O programa que baixa e compila as bibliotecas externas de C++ nas versões combinadas |
| **VFS** | Sistema de arquivos virtual: o jeito único de o jogo abrir arquivos, juntando o cache convertido, o conteúdo próprio e os mods, sem diferenciar maiúsculas |
| **Visualizador de modelos** | A tela do modo de autoria que abre um modelo do cache convertido, com as texturas e as animações, para o dev conferir. Gira a câmera com o mouse e troca de animação, pausa e muda a velocidade pelo teclado ou pelos painéis da casca, e escolhe o modelo na lista do cache (`MuClient --authoring`) |
| **Volta do `--walk`** | O personagem anda sozinho de um ponto ao outro da ferramenta do mapa e recomeça, até o programa fechar. Serve para testar o andar por muito tempo, sem ninguém clicando |
| **Worker** | Uma thread que faz o trabalho pesado, como ler e conferir arquivos, longe da thread principal. O resultado volta por uma fila que a principal lê a cada quadro, sem esperar, para a tela nunca travar |
| **Zona segura** | Um dos atributos de uma célula, o das partes protegidas de um mapa, como a praça de Lorencia. Pelas duas regras, dá para andar nela; o que ela protege, quem decide é o servidor |
