# Tarefas da fatia 4

Este arquivo é a memória entre sessões: quem chegar depois lê aqui o que foi feito e continua daqui. Por isso ele é curto. O detalhe de cada tarefa vai para a mensagem do commit, e as provas, para o report.

Legenda: `[ ]` pendente · `[~]` em andamento · `[x]` concluída · `[!]` bloqueada

Cada tarefa tem a primeira linha no formato abaixo, que o hook do início da sessão lê, e no máximo 2 linhas depois dela: o resultado em uma frase e o commit.

- [x] T01: A `terms` recusa a grafia em binário de `0xC1` a `0xC4` na Engine e no Kit, com a lista de exceções dos 5 usos de hoje, cada um com o arquivo, a linha e o motivo (P-0031, trava `scripts/checks/`) (CA-01). Verificação: testes `[0004-CA-01]` da checagem, com a sabotagem, e todas as checagens no repositório.
  - Todo termo hexadecimal da lista passa a ser recusado também em binário, e o `terms_exceptions.txt` libera os 5 usos, um por linha, com o motivo; uma exceção sem uso, repetida ou sem motivo é recusada; 11 testes novos, 6 sabotagens. Commit: este.
- [x] T02: O ajudante de `tests/support` que dá a pasta de saída dentro da pasta de build, usado pelos sete testes da P-0033; o texto sobre de onde rodar sai da página `muimport` e do guia de desenvolvimento (CA-02). Verificação: o teste `[0004-CA-02]`, que roda um programa de teste a partir de uma pasta temporária e confere que nada foi criado nela.
  - A `FreshFolder` de `OutputFolder.hpp` grava na pasta de build de cada programa, que o build escreve nele; os sete testes a usam, a CONVENTIONS ganhou a regra, e o `nexum_test_output_stays_in_the_build_folder` roda os testes de PNG de outra pasta, com a sabotagem. Commit: este.
- [x] T03: A `structure` confere as bibliotecas das opções do `vcpkg.json` com o THIRD_PARTY, nos dois sentidos, e o Tracy, hoje numa lista à parte, passa a ser conferido (P-0005, trava `scripts/checks/`) (CA-03). Verificação: testes `[0004-CA-03]` da checagem, com a sabotagem.
  - A recusa diz a opção que trouxe a biblioteca, um `vcpkg.json` em outra forma é recusado, e o Tracy passou para uma tabela "Opcionais" do THIRD_PARTY; 6 testes novos, 7 sabotagens. Commit: este.
- [x] T04: O `Engine/Platform` oferece a troca das funções de memória do SDL, só para os testes, e o contador de alocações passa a ver os pedidos do SDL (P-0004 e TD-0019, trava `tests/architecture/frame_allocations/`) (CA-04). Verificação: o teste `[0004-CA-04]`, que falha com a troca desligada de propósito, e a CI nos 3 sistemas.
  - O contador entrega ao SDL, antes do `main`, as funções de memória pelo `Nexum/Platform/SdlMemory.hpp`; os testes de 1.000 quadros continuam sem memória no Windows com o SDL contado, e o TD-0019 saiu; 3 casos novos, 3 sabotagens. Commit: este.
- [ ] T05: As ferramentas de shader: a opção `shader-tools` no `vcpkg.json`, só no Windows e no Linux x64, ligada só nos presets de desenvolvimento (travas `vcpkg.json` e `CMakePresets.json`), as licenças lidas nos pacotes instalados, o THIRD_PARTY e o ADR 0047 (decisão 2). Verificação: `verify`, com o build de jogador sem as ferramentas e a `structure` vendo a opção nova.
- [ ] T06: O HLSL do desenho de modelos em `Engine/Render/Private/Shaders/` e o alvo `nexum_render_shaders`, que grava os `.inc` do SPIR-V, do DXIL e do MSL, cada um trocado inteiro no fim; o build só embute os `.inc` (CA-05). Verificação: o alvo roda no Windows, e o `nexum_render` compila nos 3 sistemas sem as ferramentas.
- [ ] T07: O teste `nexum_render_shaders_match`, que compila de novo na pasta de build e compara com os `.inc` gravados: o SPIR-V e o MSL no Windows e no Linux, o DXIL só no Windows, e pulado no macOS (CA-05). Verificação: o teste `[0004-CA-05]`, com a sabotagem num `.inc`, e a CI mostrando o pulado no macOS.
- [ ] T08: O módulo `Engine/Jobs`: N = núcleos − 1 workers (de 1 a 8), a fila de tarefas, a fila de conclusões lida pela principal e o fechamento com tarefas na fila (CA-07). Verificação: testes `[0004-CA-07]` em `Engine/Jobs/Tests/`, também com os sanitizers.
- [ ] T09: A lista dos arquivos de uma pasta no `Engine/Platform`, sem seguir links (CA-06). Verificação: testes da lista no `verify` e na CI dos 3 sistemas.
- [ ] T10: O VFS no `Engine/Assets`: a montagem de uma pasta como uma fonte (pronta para um pacote depois, P-0030), a prioridade, a procura sem diferenciar as maiúsculas do ASCII, a recusa dos nomes inválidos e dos nomes repetidos, e a leitura de um arquivo inteiro (CA-06). Verificação: testes `[0004-CA-06]` em `Engine/Assets/Tests/`, com a sabotagem.
- [ ] T11: O módulo `Engine/Animation`: o esqueleto e os clipes a partir do modelo do cache, e a pose de uma chave, que sai do `muimport` (TD-0043); o glTF do `export` passa a usá-la (CA-09). Verificação: testes `[0004-CA-09]` com os vetores da central e a comparação com o glTF lido pela `cgltf`.
- [ ] T12: O avanço por tick, com os modos `Repetir` e `ParaNoFim` e a trava da raiz (CA-10). Verificação: testes `[0004-CA-10]` com a tabela "Avanço a 25 FPS" da central.
- [ ] T13: A pose mostrada: o atraso de uma chave, o LERP e o NLERP pelo caminho mais curto, o pulo da mistura das rotações (fica a da chave de baixo), a trava de X e Y do osso 0, a pose entre dois ticks com o α e a paleta de ossos (CA-11). Verificação: testes `[0004-CA-11]` com os exemplos do plano.
- [ ] T14: As malhas na placa no `Engine/Render`: os buffers de vértices e de índices, a profundidade e a câmera (CA-12). Verificação: testes em `Engine/Render/Tests/`, com uma cena sem ossos igual à mesma cena calculada na CPU.
- [ ] T15: O skinning e a luz na placa: a paleta de ossos num buffer de leitura do shader de vértices, a posição e a normal cada uma no seu osso, a luz com os números que o jogo passa, e as texturas no filtro mais próximo e repetidas (CA-12, CA-21). Verificação: testes `[0004-CA-12]` e `[0004-CA-21]`, iguais à cena calculada na CPU, pixel a pixel, em cada backend do sistema.
- [ ] T16: Os três estados das malhas (opaca, recorte e mistura gravando a profundidade, e brilho), o cache de pipelines e a ordem de desenho: os opacos agrupados, e os recortados e os de brilho na ordem de envio (CA-13). Verificação: testes `[0004-CA-13]` dos estados, do limite 0,25, da ordem e das costas em `Engine/Render/Tests/`.
- [ ] T17: As estatísticas do quadro no build de desenvolvimento: os samplers, os desenhos, os triângulos e as trocas de pipeline, com o aviso acima de 2.048 samplers (TD-0017) (CA-14). Verificação: testes `[0004-CA-14]`.
- [ ] T18: As teclas e o mouse chegam ao jogo como eventos neutros do `Engine/Platform` (CA-15). Verificação: testes dos eventos no `verify`.
- [ ] T19: A janela aberta escondida e o `Show` no `Engine/Platform` (P-0010) (CA-16). Verificação: o teste `[0004-CA-16]` de que a janela escondida não aparece até ser mostrada.
- [ ] T20: A carga em duas fases: um worker lê e confere o modelo e as texturas pelo VFS, e a principal os envia à placa até 2 ms por quadro; a textura que falta vira o xadrez magenta, e um arquivo inválido, um erro com o nome e o motivo (CA-08). Verificação: testes `[0004-CA-08]`, com a leitura atrasada em 2 segundos e os arquivos cortados e inválidos.
- [ ] T21: A regra dos nomes do cache sai do `muimport` (`App/CacheNames.hpp`) e vai para `Mu/Assets`, usada pelo `muimport` e pelo jogo (decisão 6). Verificação: `verify`, com os testes do `muimport` dando os mesmos resultados.
- [ ] T22: A marca "tem buracos" no `muimport` e no `Engine/Assets`, com o nome certo e os mesmos bytes, e o glTF que recorta em 0,25 toda textura com canal alfa (decisão 8) (CA-22). Verificação: testes `[0004-CA-22]`, com os bytes do cache iguais aos de antes e a sabotagem.
- [ ] T23: O estado de cada malha e os números da luz em `Mu/Assets`: das marcas do MU (`hid`, `H`, `R`, `N`, `S`, `DC` e `DT`) e do canal alfa da textura para o material neutro da engine, e a luz do corpo 0,7 (CA-13, CA-21). Verificação: testes `[0004-CA-13]` e `[0004-CA-21]` em `Games/MuOnline/Tests/`, com as tabelas do plano.
- [ ] T24: A tela do visualizador em `Mu/Viewer`, só no build de desenvolvimento: a câmera que gira em volta do modelo, as teclas das animações, da velocidade, do modo de fim e da luz, o "carregando" e o título (CA-15). Verificação: testes da tela com um modelo de teste; as teclas, conferidas à mão.
- [ ] T25: As opções do `MuClient`: `--authoring`, `--cache`, `--model` e `--textures`, o modelo que não existe (código 1), a linha errada e a mistura com `--connect`, `--replay` ou `--record` (código 2), e o build de jogador recusando as quatro (CA-15). Verificação: testes `[0004-CA-15]` no CTest, com um modelo de teste aberto e desenhado com `--frames`.
- [ ] T26: A janela sem a tela preta em todo `MuClient`: a placa de vídeo liga antes da janela, e a janela só aparece com o primeiro quadro, no cartão de teste e no visualizador (P-0010) (CA-16). Verificação: o teste `[0004-CA-16]` do `MuClient`, que confere a ordem pelo log.
- [ ] T27: O quadro sem memória com um modelo carregado e animando: depois de 3 quadros de aquecimento, 1.000 quadros sem pedir memória, contando o SDL (CA-17). Verificação: o teste `[0004-CA-17]` em `Games/MuOnline/Tests/`, nos 3 sistemas.
- [ ] T28: A cena de prova `visual_proof_0004_model_viewer` (o boneco próprio, com o "F", os furos e o brilho) e a `--capture` com `--authoring`, com e sem `--model` (CA-18). Verificação: a IA abre a imagem e a compara com o `docs/VISUAL.md`; o dono aprova e a copia para `tests/visual/approved/`.
- [ ] T29: A conferência do build de jogador: a marca que só o código do modo de autoria tem não aparece no `MuClient` do build de jogador e aparece no de desenvolvimento (TD-0007) (CA-19). Verificação: o teste `[0004-CA-19]` nos dois builds, com a sabotagem.
- [ ] T30: Os modelos reais: pelo menos 8 modelos de famílias diferentes do cache abertos no visualizador, com o tempo de carga e o de quadro copiados da saída, e as capturas olhadas pela IA, fora do repositório (CA-20). Verificação: manual, com os números no corpo do commit, sem o caminho da pasta.
- [ ] T31: A documentação: as páginas novas (Jobs, Animation e o visualizador), as que mudam (Assets, Render, Platform, MU Assets e MuImport), o ARCHITECTURE, a CONVENTIONS (o visualizador como código de referência do quadro em 3D), o guia de desenvolvimento, o glossário, o TECH_DEBT e as propostas (P-0031, P-0033, P-0005, P-0004 e P-0010). Verificação: as checagens `docs` e `structure` no `verify`.

## Etapas

Depois das tarefas, cada etapa do ciclo marca a sua linha quando termina, com a data e, na revisão, o commit. O hook do início da sessão lê esta lista para dizer a etapa e o próximo passo (`docs/WORKFLOW.md`).

- [ ] Revisão (`/revisar`)
- [ ] Fechamento (`/fechar`)
- [ ] Teste do dono
- [ ] Retrospectiva (`/retrospectiva`)

## Decisões do dono

Cada escolha que o dono fez durante a fatia, com as palavras dele e a tarefa: o que mudou e por quê. Nenhuma decisão do dono fica só no meio do texto de uma tarefa.

- **2026-12-05, antes da lista de tarefas:** "Sim, rode agora". O `/implementar` começou na mesma sessão do `/situacao`.
- **2026-12-05, antes da T01:** "Nesta sessão, porém eu preciso das perguntas certinho para levar pra central. Me envie em um único prompt todas as perguntas que você precisa que eu faça na central com o investigar." A T01 foi feita nesta sessão, e o dono recebeu um prompt único com 9 perguntas em 3 blocos: os 20 monstros do M1, o desenho dos modelos no Classic (antes do M3) e as pontas soltas da spec de referência (o bloco 3). O aviso automático da CI (Auto-fix) do PR #18 não foi ligado.
- **2026-12-06, depois da T01:** a central respondeu as 9 perguntas em 2026-12-05. A IA mostrou que as respostas mudam as regras provisórias da luz e dos materiais e recomendou usá-las já; o dono respondeu "Sim, revise". A spec e o plano foram revisados (a decisão 3, a decisão 8 nova, o CA-11, o CA-13, o CA-21 e o CA-22 novos), e entrou a T22, da marca "tem buracos"; as tarefas seguintes avançaram um número. A troca da cópia da spec de referência ficou registrada como a P-0036.
- **2026-12-06, a revisão:** "Sim, aprovo". A revisão da spec vale a partir da T02.
- **2026-12-06, antes da T02:** "Em outra sessão (eu abro)". A T02 começa numa sessão nova, aberta pelo dono; lá, o aviso automático da CI (Auto-fix) do PR #18 pode ser ligado.
- **2026-12-09, a asa com fundo preto:** o dono mostrou duas asas exportadas para o glTF e perguntou se a marca "tem buracos" explicava a segunda. Não explicava: a `elfin_wing.jpg` não tem transparência. O dono levou à central uma pergunta geral sobre os modos de mistura fora dos três estados, e a central respondeu (a seção 8 da spec de luz e materiais): o brilho da Wings of Elf vem dos dados do item. Diante da recomendação de só registrar, sem mudar regras, o dono respondeu "Sim, registre". Entraram um item em "Fora do escopo" da spec, um item provisório no plano e as asas do CA-20 (uma `.OZT` e a Wings of Soul).
- **2026-12-09, a cópia da spec de referência:** o dono perguntou à central se o Caminho B tinha mudança pendente ("Pergunto à central") e trouxe a resposta: versão nova no commit `a8f8460`, sem outra mudança planejada. A cópia em `docs/referencia/` (trava) foi trocada trecho a trecho, com a confirmação do dono em cada troca, e o hook confirmou que ficou igual à da central. A P-0036 foi aplicada; nenhuma decisão mudou.
- **2026-12-09, antes da T02:** depois do `/situacao`, "Sim, comece aqui". A T02 foi feita nesta sessão, aberta pelo dono.
- **2026-12-09, depois da T02:** "Em outra sessão (eu abro)" para a T03, e "Sim, ligue aqui" para o aviso automático da CI (Auto-fix) do PR #18, ligado na sessão da T02.
- **2026-12-09, antes da T03:** depois do `/situacao`, "Sim, comece aqui". A T03 foi feita nesta sessão, aberta pelo dono. Para a trava `scripts/checks/`, o dono respondeu "Sim, pode mudar".
- **2026-12-09, depois da T03:** "Nesta sessão" para a T04. Para a trava `tests/architecture/frame_allocations/`, o dono respondeu "Sim, pode mudar".
- **2026-12-09, depois da T04:** "Em outra sessão (eu abro)" para a T05. O aviso automático da CI (Auto-fix) do PR #18 não foi ligado na sessão da T03 e da T04.
- **2026-12-09, o ROADMAP:** o `/situacao` mostrou que a seção "Agora" do ROADMAP ainda dizia que a luz e os materiais eram provisórios, o que mudou com a revisão de 2026-12-06. O dono respondeu "pode arrumar aqui mesmo nessa sessão": a frase passou a dizer que eles seguem a central, só com a luz do corpo fixa até o M3.

## Bloqueios

*(nenhum)*

## Prova visual

Uma linha por imagem da cena de prova: o que a IA viu, inclusive o que ficou ruim. A descrição completa vai para o report.

*(nenhuma imagem ainda)*

## Revisão

Achados do revisor e o que foi feito com cada um, uma linha por achado. Preenchido pelo `/revisar`.

## Notas para a próxima sessão

Contexto que a próxima sessão precisa saber e que não está em outro lugar.

Os desvios do plano e as travas alteradas não ficam aqui: vão direto para o report.

- **As travas (decisão 4 da spec):** a T01 e a T03 mudam `scripts/checks/`; a T04, `tests/architecture/frame_allocations/`; a T05, o `vcpkg.json` e o `CMakePresets.json`; a T06 só muda `cmake/` se embutir os shaders pedir uma função nova, explicada antes. Cada mudança numa trava ainda pede a confirmação do dono na hora. A imagem aprovada da T28 só o dono copia para `tests/visual/approved/`.
- **Onde parar e trazer opções ao dono** (os riscos do plano): o `sdl3-shadercross` não compila ou não traduz (T05 a T07); uma placa por software da CI não aceita o buffer de leitura no shader de vértices (T15); as placas por software dão pixels diferentes na cena de prova (T28, ligada à P-0008); o SDL pede memória a cada quadro sem saída (T27). Nesses casos, a tarefa vira `[!]`, com o motivo em "Bloqueios".
- **Os itens provisórios do plano** entram no TECH_DEBT na tarefa que os cria: os workers sem prioridade e as poses só na principal (T08), os shaders sem a recompilação com o programa aberto (T06), a luz do corpo fixa em 0,7, sem mapa, e o brilho só pela letra `R`, sem os dados de cada item, monstro e objeto (T23), e a troca de animação sem mistura, a velocidade escolhida, o comando pelo teclado com o título e as teclas fixas (T24). Saem o TD-0019 (T04), o TD-0043 (T11), o TD-0017 (T17) e o TD-0007 (T29).
- **Os arquivos reais:** o visualizador lê só o cache convertido (INV-08). O cache, as capturas dos modelos reais e o caminho da pasta do dono nunca entram num arquivo do projeto, num commit ou no report (INV-17). Só o `muimport` lê a pasta, e só `.bmd`, `.OZJ` e `.OZT`.
- **Rodar um programa do Nexum à mão:** com `NEXUM_FAILURES_AS_TEXT=1`, uma falha vira texto em vez de abrir a janela do Windows.
- **A lista de exceções da `terms` (desde a T01):** `scripts/checks/terms_exceptions.txt`, uma linha por uso (`caminho:linha ; termo ; motivo`). Ela libera só a grafia em binário naquela linha, e uma exceção que não acha mais o seu uso é recusada. Quem mudar o número da linha de um dos 5 usos (`Text.cpp`, `CacheIndexTest.cpp` e `ModelTest.cpp`, no `Engine/Assets`) precisa corrigir a linha na lista, que é uma trava.
- **As respostas da central (2026-12-05):** a luz e os materiais vêm de `docs/specs/render/luz-e-materiais-dos-modelos.md`, o pulo do NLERP, da seção 7 de `docs/specs/render/animacoes.md`, e a marca "tem buracos", de `docs/specs/formatos/texturas-ozj-ozt.md`, todos na central e citados no plano. Os 20 monstros do M1 estão na seção 8 de `animacoes.md`, para a fatia que animar os monstros. A central ainda tem uma parte sem commit (a grade de luz do chão), que não toca esta fatia.
- **A marca "tem buracos" (T22):** o bit 1 da chave `NexumTexture` muda só de nome; nenhum byte do cache muda, e o teste confere isso com os arquivos de teste de antes. Uma textura com a marca e sem o canal alfa continua recusada.
- **A pasta de saída dos testes (desde a T02):** um teste que grava arquivos usa a `FreshFolder` de `tests/support/Public/Nexum/TestSupport/OutputFolder.hpp` e liga o seu programa ao `nexum_test_paths`, que escreve no programa a pasta de build dele. Sem essa ligação, o cabeçalho para a compilação com o motivo.
- **Onde parou (2026-12-09):** a T01 a T04 estão feitas e o [PR #18](https://github.com/ecologycrw/nexum/pull/18) está em rascunho. A próxima é a T05, que começa com o `/implementar`, lendo este arquivo e o plano. A T05 muda as travas `vcpkg.json` e `CMakePresets.json`, pede a confirmação do dono na hora e baixa as ferramentas de shader (pergunte antes de baixar). O aviso automático da CI (Auto-fix) do PR #18 está ligado só na sessão da T02; numa sessão nova, ofereça ligá-lo de novo.
- **A `structure` e as opções do `vcpkg.json` (desde a T03):** uma biblioteca que entra numa opção, como as ferramentas de shader da T05, precisa de uma linha na tabela "Opcionais" do THIRD_PARTY, com a licença e o nome da opção. Sem ela, a checagem recusa e diz qual opção trouxe a biblioteca.
- **O contador e o SDL (desde a T04):** todo programa que liga o `nexum_test_allocation_counter` tem a memória do SDL contada na linha do contador, e o caso de controle está no fim de `FrameAllocationTest.cpp`. Um pedido do SDL a cada quadro, no caminho novo do desenho, agora faz os testes de quadro falharem: é o risco da T27. A página do Platform ganha o `SdlMemory.hpp` na T31. Mais de uma sessão pode acordar com a mesma falha: faça `git pull` antes de corrigir a CI.
