# Relatório da fatia 5: O ImGui e a casca das ferramentas de autoria

## Resumo para o dono

O visualizador do `MuClient --authoring` ganhou uma interface de janelas, feita com o Dear ImGui 1.93.0. No alto fica o menu "Ferramentas". Os painéis Modelos, Animações, Controles e Inspetor se arrastam, se encaixam nas bordas, se empilham em abas ou ficam soltos, e a arrumação fica salva no seu computador. Você escolhe o modelo numa lista com busca, sem a linha de comando, e a animação com o mouse. A pausa, a velocidade, o fim, a luz e a câmera viraram botões, e o Inspetor mostra os ossos, as malhas, as texturas e as chaves. O modelo aparece no espaço livre entre os painéis, e as teclas da fatia 4 continuam valendo como atalhos.

No seu computador, a lista mostrou os 5.179 modelos do cache, e 70 modelos de 10 pastas abriram e animaram. Entre eles estava o de nome coreano, que a linha de comando não abria. A arrumação voltou igual depois de fechar e abrir, e o quadro médio ficou em 16,7 ms com os painéis abertos. A cena de prova com as ferramentas é igual à imagem que você aprovou nos 3 sistemas da CI.

Por baixo, a fatia criou o módulo `Engine/Authoring`, só do build de desenvolvimento ([ADR 0049](../../docs/adr/0049-imgui-no-engine-authoring.md)). Ele é a casca que todas as ferramentas de autoria vão usar ([P-0043](../../docs/PROPOSALS.md)): cada ferramenta entra como um painel, com uma escolha única e o painel Inspetor. O `Engine/Platform` ganhou o texto digitado e a pasta de usuário, e o `Engine/Render`, a lista 2D desenhada por cima da cena. O `verify` do Windows passou a pegar os avisos do compilador que só a CI do Linux pegava ([P-0040](../../docs/PROPOSALS.md)): foi a primeira fatia sem nenhum commit de correção desses avisos.

**Dois pontos esperam a sua decisão** (detalhes em "Revisão"):

1. **O aviso de que a velocidade do painel Controles não é a do jogo** (achado M-2). A recomendação é deixar como está até a fatia que trouxer a velocidade de cada ação ([TD-0055](../../docs/TECH_DEBT.md)). Pôr o aviso agora mudaria a imagem que você aprovou.
2. **O título da janela em inglês**, "Nexum: model viewer", e não o "Nexum: visualizador de modelos" do plano (achado M-9). A recomendação é aceitar: os outros textos do programa e o título da fatia 4 também são em inglês.

**Decididos depois do teste (2026-12-16):** você aceitou as duas recomendações ("Aceito as duas recomendações do report e o CI passou"). O painel Controles fica sem o aviso até a fatia que trouxer a velocidade de cada ação, e o título continua em inglês.

## Critérios de aceitação

As provas automáticas rodam em todo `py scripts/dev.py verify` e na CI. A última execução da CI antes do fechamento, com todo o código da fatia e as correções da revisão, ficou verde nos 10 checks. Ela e o `verify` desta sessão estão em "O `verify` do fechamento", no fim desta seção.

| CA | Prova | Resultado |
|---|---|---|
| CA-01 | 25 testes com a etiqueta `[0005-CA-01]`. São 6 em `scripts/checks/tests/test_dev.py`: os fontes ficam com as regras e ganham os avisos, os testes só com os avisos, todas as pastas com C++ analisadas e os cabeçalhos de `tests/` também. Os outros 19 estão em `test_cmake_scripts_check.py`, a checagem nova `cmake-scripts`, que segue cada `-P` e recusa o roteiro sem `cmake_minimum_required(VERSION 3.28)` na primeira linha. Também houve a prova manual da T01: um fonte e um teste sabotados, aceitos pelo MSVC com `/W4 /WX`, fizeram o passo falhar com `clang-diagnostic-sign-conversion` e `clang-diagnostic-missing-designated-field-initializers`. O tempo do passo, copiado da saída: antes, "OK  tidy (149.2s)", com 141 arquivos; depois, "OK  tidy (285.5s)" sozinho e "OK  Static analysis (243.4s)" dentro do `verify`, com 141 fontes e 154 testes. Foram 5 sabotagens na T01 (`f9240b2`) e 5 na T02 (`3280529`) | passou; nenhum aviso no código de antes |
| CA-02 | 6 testes com a etiqueta `[0005-CA-02]`. Os 3 de `test_architecture_check.py` conferem que o ImGui só é aceito no `Private/`, no `CMakeLists.txt` e no `Gui.hpp` do `Engine/Authoring`, e que o `imgui_internal.h` e os arquivos do stb só no `Private/`. O ImGui é recusado no resto, inclusive no `Engine/Debug`. Os 3 de `test_structure_check.py` conferem que o `Engine/Authoring` é recusado fora do bloco `if(NEXUM_AUTHORING)`. 5 sabotagens (commit `fbb3b5a`) | passou |
| CA-03 | o teste `muclient_has_the_authoring_mark_only_in_the_development_build` (etiqueta `[0005-CA-03]` em `Games/MuOnline/Tests/CheckAuthoringMark.cmake`) procura as duas marcas nos bytes do `MuClient`, a do visualizador (fatia 4) e a da casca. Ele acha as duas no build de desenvolvimento e nenhuma no de jogador, com o "Usage: MuClient" como controle. O caso `[0005-CA-03]` de `Engine/Authoring/Tests/ToolShellTest.cpp` confere que a casca escreve a marca ao nascer. 3 sabotagens na T06 (`821939e`), e o teste ganhou a segunda marca na T22 (`1e8c1c7`) | passou nos dois builds |
| CA-04 | 6 testes com a etiqueta `[0005-CA-04]`. Os 4 de `Engine/Platform/Tests/TextInputTest.cpp` conferem o `TextTyped`: ele chega só com a digitação ligada, em pedaços de até 32 bytes cortados entre letras, e o `SendSyntheticText` recusa o vazio, o byte nulo, o que não é UTF-8 e a janela sem digitação, com o motivo. Os 2 de `UserFolderTest.cpp` pedem a pasta, gravam e apagam um arquivo nela e recusam os nomes fora da regra antes de perguntar ao sistema. 6 sabotagens (commits `83d9f05` e `f6cee97`) | passou |
| CA-05 | 13 testes com a etiqueta `[0005-CA-05]`. Os 7 de `Engine/Render/Tests/OverlayListTest.cpp` conferem a ordem, a capacidade de 131.072 vértices, 262.144 índices e 2.048 comandos, e as recusas com o motivo exato: o que não cabe, o retângulo negativo, o comando além dos índices e o índice além dos vértices. Os 3 de `OverlayDrawTest.cpp` conferem os três casos da tabela do plano, em cada backend que o sistema oferece, além da ordem dos comandos e da textura recusada, que não deixa desenhar nada. O de `WindowTargetTest.cpp` faz o mesmo na janela. Os 2 de `OverlayListAllocationTest.cpp` conferem que a lista cheia de novo e o desenho dela depois do aquecimento não pedem memória. No Windows, no Vulkan e no Direct3D 12; na CI, também no Vulkan do Linux e no Metal do macOS. 7 sabotagens (commits `81f8424` e `6fe41ee`) | passou |
| CA-06 | o teste `nexum_render_shaders_match` (etiqueta `[0005-CA-06]` em `Engine/Render/Tests/CheckShaders.cmake`) compila de novo e compara byte a byte os 12 `.inc` no Windows: os dois shaders da fatia 4 e os dois da lista 2D, cada um em SPIR-V, DXIL e MSL. No Linux e no macOS, ele é pulado e aparece como pulado ([ADR 0048](../../docs/adr/0048-shaders-compilados-no-windows.md)). 2 sabotagens, num `.inc` e no HLSL (commit `231867c`) | passou no Windows; pulado no Linux e no macOS, como manda o critério |
| CA-07 | 6 testes com a etiqueta `[0005-CA-07]` em `Engine/Authoring/Tests/ToolPanelsTest.cpp`, com painéis de teste sem nada do MU e cliques de mentira no menu "Ferramentas". O menu abre e fecha cada painel e marca os abertos, e a arrumação padrão segue o lado de cada painel. São recusados, com o motivo, o nome vazio, fora da regra ou repetido, o texto vazio ou com `##`, o 33º painel e o painel depois do primeiro quadro. 6 sabotagens (commit `8dbc00e`) | passou |
| CA-08 | 17 testes com a etiqueta `[0005-CA-08]`. Os 10 de `Engine/Authoring/Tests/LayoutTest.cpp` gravam e leem a arrumação pela memória e pelo arquivo, e conferem os recusados: o arquivo que falta dá a arrumação padrão sem aviso, e o cortado, o que não é UTF-8, o sem a primeira linha, o maior que 1 MiB e, desde a revisão, o mudado depois de gravado dão a padrão com o aviso e o motivo. Também estão nele o 1 de `ToolShellTest.cpp`, os 4 de `Engine/Platform/Tests/FileBytesTest.cpp` (o `ReplaceFileBytes`), o 1 de `ClientOptionsTest.cpp` (o `--user-folder`) e o padrão `[0005-CA-08]` de `Games/MuOnline/App/CMakeLists.txt`. Esse padrão roda o `MuClient` três vezes: sem o arquivo, que ele grava depois do último quadro; com o arquivo, que ele lê antes do primeiro; e com um arquivo que não é uma arrumação. O alvo de fuzzing `nexum_authoring_layout`, com 11 sementes, entrou na revisão. 8 sabotagens na T15 (`267cc9b`) e as da revisão (`8ad113a`) | passou |
| CA-09 | 5 testes com a etiqueta `[0005-CA-09]` em `Engine/Authoring/Tests/InspectorTest.cpp`: o Inspetor sem escolha, a escolha de um tipo sem inspetor, a troca da escolha (do mesmo tipo ou de outro) e as recusas, com o motivo: o título vazio, o 33º tipo, o tipo depois do primeiro quadro e o primeiro tipo sem lugar para o Inspetor entre os 32 painéis. 5 sabotagens (commit `915dd6b`) | passou |
| CA-10 | 12 testes com a etiqueta `[0005-CA-10]`. Os 8 de `Engine/Authoring/Tests/InputBridgeTest.cpp` dizem quem fica com cada evento: o ponteiro, os botões e a roda sobre um painel ou num arrasto que começou nele, as teclas com um controle ativo e o texto com um campo ativo. O botão e a tecla que sobem chegam aos dois, com os dois arrastos, de um lado para o outro. O de `ToolPanelsTest.cpp` é o `Esc` com o menu aberto, desde a revisão. Os 3 de `Games/MuOnline/Tests/ViewerToolsTest.cpp` conferem o visualizador com as ferramentas: o arrasto e a roda sobre um painel não mexem na câmera, e sobre a cena mexem; um arrasto que começa na cena continua sobre um painel; e, com a busca ativa, as teclas escrevem nela e não acionam os atalhos. 6 sabotagens na T12 (`572aeaf`), 7 na T22 (`1e8c1c7`) e 1 na revisão (`2f51c93`) | passou |
| CA-11 | 13 testes com a etiqueta `[0005-CA-11]`. Os 7 de `Games/MuOnline/Tests/ModelListTest.cpp` conferem a lista lida do `cache.nxindex` num worker, em ordem e com o nome do `--model`, e a busca sem diferenciar maiúsculas. Também conferem que só as linhas à vista são desenhadas (23 de 1.000 no teste), o índice que falta e o cortado, com o motivo no painel, e o modelo que não abre. Também estão nele o 1 de `CacheNamesTest.cpp` (o `ModelNameOfPath`, o nome no sentido contrário), os 3 de `ModelViewerTest.cpp` (o modelo inválido e o que os workers recusam deixam o visualizador aberto e sem modelo, pela sua decisão, e o modelo que esperava por um inválido carrega depois dele), o 1 de `ViewerCaptureTest.cpp` (a captura de um modelo que não abre termina com o motivo) e o padrão `[0005-CA-11]` do `MuClient`. 6 sabotagens (commit `aad4c3b`) | passou |
| CA-12 | 12 testes com a etiqueta `[0005-CA-12]`. Os 5 de `Games/MuOnline/Tests/ViewerPanelsTest.cpp` conferem que o painel Animações toca o clipe como as setas e que cada controle do painel Controles, clicado onde o painel o desenhou, faz o mesmo que a tecla. Os 6 de `ViewerInspectorsTest.cpp` conferem os inspetores do modelo (os ossos com `%XX`, as malhas com a textura, o estado e os triângulos, e as texturas com o tamanho e a imagem pequena) e da animação (as chaves, o fim e a trava da raiz). O de `ModelViewerTest.cpp` confere que os comandos chamados direto fazem o que as teclas fazem. 13 sabotagens (commits `8eb1b6a`, `75c446d` e `78ac092`) | passou |
| CA-13 | 9 testes com a etiqueta `[0005-CA-13]`: 6 em `Games/MuOnline/Tests/ModelViewerTest.cpp` (o título igual em 100 ticks com a chave andando; o visualizador sem modelo; a troca de modelo, que devolve as malhas e as texturas; as pastas de texturas para todo modelo aberto; e o pedido durante uma carga, que espera, e o pedido durante uma espera, que toma o lugar), 1 em `ClientOptionsTest.cpp` (o `--model` opcional) e os 2 padrões do `MuClient` em `Games/MuOnline/App/CMakeLists.txt`. Um é a janela sem `--model`. O outro, desde a revisão (achado I-1), é o fim do `muclient_opens_the_model_viewer`: depois de "after 61 ticks", a janela tem o título 'Nexum: model viewer', lido da própria janela. A sabotagem da revisão, o título trocado pelo nome do modelo a cada quadro, fez o teste falhar (commits `8eb1b6a`, `c1c61c8` e `cf162ef`) | passou |
| CA-14 | 6 testes com a etiqueta `[0005-CA-14]`. O de `Games/MuOnline/Tests/ViewerFrameAllocationTest.cpp` vem primeiro: depois de uma volta de uso (as teclas e o mouse sobre a cena, a imagem pequena do Inspetor, cliques nos Controles, as abas e o Inspetor com um clipe e com o modelo), da espera pela placa e de 3 quadros, 1.000 quadros do `MuClient` com as ferramentas, os quatro painéis desenhados e um modelo animando não pedem memória, contando o ImGui e o SDL. Os outros 5 estão no `Engine/Authoring`: o contador vê a memória do ImGui (2 casos), e a ponte da entrada e a do desenho não pedem memória depois dos primeiros quadros (2 casos). O último confere que o atlas das letras só é enviado de novo quando ganha letras. 5 sabotagens na T23 (`3179fb5`). Roda nos 3 sistemas, na CI | passou |
| CA-15 | a cena `visual_proof_0005_authoring_shell` (`tests/visual/CMakeLists.txt`) compara a captura com a imagem que você aprovou (`tests/visual/approved/0005-authoring-shell.png`), com tolerância de 1 nível por canal e até 5 pixels acima dela, pela sua decisão. A cena `visual_proof_0004_model_viewer` continua passando, agora também com até 5. Outros 11 testes têm a etiqueta `[0005-CA-15]`. Os 5 do espaço livre da cena, da T27, estão em `ToolPanelsTest.cpp` (2), `ViewerCameraTest.cpp`, `ViewerToolsTest.cpp` e `ModelViewerTest.cpp`. Os 2 da ponte do desenho, um painel desenhado por cima da cena e uma textura do depósito num painel, estão em `DrawBridgeTest.cpp`. Os 4 da captura com `--tools` estão em `ClientOptionsTest.cpp` (2), `ViewerCaptureTest.cpp` e `ModelListTest.cpp` (a lista sem cache), além do padrão do `MuClient`. Commits `ceafae2`, `df809a5` e `dc42f1a` | passou nos 3 sistemas da CI: dentro de 1 nível no Windows e no macOS; nos dois Linux (llvmpipe), 1 pixel acima, dentro dos 5 que você aceitou |
| CA-16 | verificação manual na T25, em "Os modelos reais (CA-16)", abaixo | confirmado |

### Os modelos reais (CA-16)

Verificação manual na T25 (commit `d4139f2`), em 2026-12-15, no seu computador: Vulkan na GTX 1060 6GB (driver 582.78), com a tela a 60 Hz. O visualizador leu só o cache convertido (`cache\mu`), e nunca a pasta dos arquivos reais. O caminho dela não aparece aqui, e nenhuma captura de modelo real foi gravada.

**O comando,** rodado duas vezes do mesmo jeito, com o `NEXUM_FAILURES_AS_TEXT=1`:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
```

**A lista:** o painel mostrou "5179 de 5179 modelos", e o log, nas duas rodadas, "the list of models has 5179 models, read from cache.nxindex".

**Os modelos:** você escolheu na lista 70 modelos de 10 pastas (`effect`, `item`, `monster`, `npc`, `object34`, `object35`, `object80`, `player`, `skill` e `world7`). Foram 75 cargas, de 17 a 139 ms cada, sem nenhuma recusa. Todos apareceram desenhados e animando, e você trocou de animação no painel. Alguns deles:

| Modelo | Malhas | O que se viu | Carga |
|---|---|---|---|
| `monster/monster108` | 5 de 5, 5 texturas | 7 animações; a 7ª, de 9 chaves, escolhida no painel Animações | 139 ms |
| `npc/allied` | 2 de 2 | 58 ossos, 1 animação | 101 ms |
| `item/shield17` | 4 de 4, 4 texturas | | 69 ms |
| `object35/object37` | 1 de 1 | | 68 ms |
| `player/pantelf01` | 3 de 4, 4 texturas | | 72 ms |
| `skill/youngza` | 4 de 4, 4 texturas | | 104 ms |
| o modelo de nome coreano | 1 malha de brilho, 12 triângulos | aparece como `object34/object01_??` na lista e no Inspetor, porque a fonte de letras não tem o coreano; abriu pela lista, com 1 animação de 20 chaves tocando ([TD-0013](../../docs/TECH_DEBT.md)) | 33 a 34 ms |

Onze modelos mostram o xadrez no lugar das texturas que não estão na pasta do próprio modelo, como o log avisa ([TD-0046](../../docs/TECH_DEBT.md)). São 7 partes de `player/updated` (armorclass01, 02, 04, 202, 301 e 304 e bootclass03), `world7/object123`, `skill/wallstone1` e os dois `monster/boss_karane_sword` (left02 e right02).

**A arrumação:** você pôs o Inspetor embaixo dos Modelos, à esquerda, e fechou as Animações pelo menu "Ferramentas". Ao fechar, o log disse "the arrangement of the tools was kept in authoring-layout.ini" (1.214 bytes). Ao abrir de novo, disse "the tools open in the arrangement of authoring-layout.ini", e você viu os mesmos painéis nos mesmos lugares. As duas rodadas terminaram com o código 0.

**O tempo de quadro com os painéis abertos,** dos relatórios de 5 s do log (quadro médio / pior 1% / quadro mais longo, em ms), sempre de 24,8 a 25,1 ticks por segundo e sem nenhum tick perdido:

| Situação | Números |
|---|---|
| primeira rodada, sem modelo, janela de 960 × 720 | 16,4 / 17,5 / 27,4; 16,7 / 17,4 / 17,6; 16,7 / 17,5 / 17,6 |
| `npc/allied` animando, com a janela na frente, sem mexer, por uns 30 s | médio 16,7; pior 1% de 17,2 a 19,2; mais longo de 17,3 a 24,1 |
| com a janela atrás de outra (enquanto você respondia à sessão) | médio de 16,6 a 16,7; pior 1% de 31,6 a 35,7 |
| segunda rodada, com a arrumação salva, sem modelo (42 relatórios) | médio de 16,5 a 16,7; pior 1% de 17,3 a 31,8 |

**As linhas compridas:** o Inspetor corta o fim das linhas das malhas e das texturas na borda do painel (o " × 256" da textura do modelo coreano), e a lista de Modelos corta os nomes compridos. Você respondeu que não incomoda, por causa do tamanho da tela, e que propõe uma mudança se um dia incomodar.

### O `verify` do fechamento

Rodado em 2026-12-16, no Windows, sobre o código final e os documentos do fechamento, com `py scripts/dev.py verify`: tudo passou, com o código 0.

| Passo | Resultado |
|---|---|
| Formatação | OK |
| Build e testes (MSVC) | 106 passaram e 5 foram pulados, de 111 |
| Build e testes com sanitizers | 107 passaram e 5 foram pulados, de 112 |
| Build de jogador e testes | 61 passaram e 3 foram pulados, de 64 |
| Análise estática | 159 fontes e 173 testes, nenhum problema, em 249,4 s |
| Checagens do repositório | OK: `docs`, `structure`, `architecture`, `cpp-rules`, `cmake-scripts` e `terms` |
| Testes das checagens e dos hooks | 274 e 33 testes em Python; `guard-bash` 128 de 128, `guard-central` 65 de 65, `session-start` 30 de 30 |

Os testes pulados não contam como aprovados. São o `nexum_platform_link_tests` e o `muimport_link_tests`, porque a conta deste Windows não cria links simbólicos (a CI do Linux e do macOS os roda), e os testes `openmu_*`, que precisam do OpenMU de teste ligado e não são desta fatia. O Linux (Clang e GCC) e o macOS só são conferidos pela CI do PR.

**A CI:** a execução [49689361560](https://github.com/ecologycrw/nexum/actions/runs/49689361560), do commit `20c9ffd`, é a primeira com todo o código da fatia e as correções da revisão. As execuções do `8ad113a`, do `cf162ef` e do `2f51c93` foram canceladas pelos envios seguintes. Ela ficou verde nos 10 checks, com o fuzzing, nos 3 sistemas. Depois dela, só os documentos do fechamento mudaram.

## Paridade

Não se aplica. A casca e os painéis são ferramentas do desenvolvimento e não reproduzem nada do original. O visualizador continua desenhando e animando como na fatia 4, com as mesmas fontes da central. A cena de prova dela, `visual_proof_0004_model_viewer`, continua igual à aprovada (CA-15), o que prova que nada mudou.

## Prova visual

- **A cena de prova** (`visual_proof_0005_authoring_shell`): o boneco próprio da fatia 4, na mesma chave e no mesmo α, com as ferramentas do visualizador por cima, em 1024 × 768, na arrumação padrão. A captura é feita sem janela, sem relógio e sem o ponteiro, com `MuClient --capture ARQUIVO --authoring --tools`. Você aprovou a imagem e a copiou para `tests/visual/approved/0005-authoring-shell.png` em 2026-12-15, na T24.
- **O que a IA viu** (Vulkan e Direct3D 12 na sua GTX 1060, iguais pixel a pixel e de uma rodada para outra):
  - o menu "Ferramentas" no alto;
  - à esquerda, a aba Modelos na frente, com "Nenhum cache aberto: a lista dos modelos vem do cache.", e a aba Animações atrás;
  - à direita, o Inspetor com "Modelo proof/puppet", os 3 ossos, as 3 malhas e as 3 texturas;
  - embaixo, os Controles: "Animação 1 de 1, chave 2.50 de 4", a pausa, a velocidade 0.25, o fim em "Repetir", a luz ligada e "Câmera ao começo";
  - no centro livre, o boneco inteiro, na mesma pose, com as mesmas cores e o mesmo "F" da fatia 4, sem espelho nem cabeça para baixo, e com o brilho da mão somado por cima. As letras estão nítidas.
- **O que ficou ruim:** as linhas das malhas e das texturas do Inspetor são cortadas na borda do painel (você decidiu, na T25, que não incomoda). A primeira captura, não aprovada, tinha o boneco em parte atrás dos Controles e do Inspetor. Você escolheu corrigir na fatia, e a T27 passou a enquadrar o modelo no espaço livre entre os painéis.
- **As abas:** a spec pedia a mensagem do painel Modelos e a lista das animações na mesma imagem. Os dois painéis dividem o mesmo lugar em abas, e só a da frente aparece. Você escolheu a aba Modelos na frente, e a lista das animações continua provada pelos testes da T20.
- **A comparação:** dentro da tolerância de 1 nível por canal no Windows e no macOS. No Linux da CI, o llvmpipe desenhou 1 pixel com outra cor, na borda do brilho da mão ("1 of 786432 pixels is beyond the tolerance of 1 level"). Você escolheu aceitar até 5 pixels acima da tolerância nas duas cenas do boneco, o que baixou a da fatia 4 de 30 para 5. Se uma delas voltar a falhar por isso, as duas voltam para 30 ([TD-0056](../../docs/TECH_DEBT.md)). O cartão de teste da fatia 0 continua sem nenhum pixel acima.
- **As outras cenas:** o cartão de teste (`visual_proof_0000_test_card`) e a cena do visualizador sem as ferramentas (`visual_proof_0004_model_viewer`) continuam iguais às aprovadas nos 3 sistemas.
- **Os modelos reais:** nenhuma captura foi gravada (INV-17); o que se viu está em "Os modelos reais (CA-16)".
- **O tempo de quadro:** as metas valem a partir do M3. Com os painéis abertos, o quadro médio ficou entre 16,4 e 16,7 ms, no ritmo dos 60 Hz da tela. O pior 1% ficou entre 17,2 e 19,2 ms com a janela na frente e um modelo animando, e chegou a 35,7 ms com a janela atrás de outra.

## Sala limpa

Não se aplica: a fatia não implementa comportamento do MU. A casca, os painéis, a lista 2D, o texto digitado e a pasta de usuário são ferramentas e peças próprias do Nexum, e o [plano](plan.md#fontes-da-central-usadas) não usa nenhuma fonte da central. O visualizador continua desenhando e animando com as regras da fatia 4, sem nenhuma regra nova do original.

Mesmo assim, o que a checklist protege foi conferido:

- nenhum código do MuMain foi aberto: o hook `guard-central` bloqueia a pasta `Client/` da central, e a fatia não precisou perguntar nada à central;
- nenhum asset do MuMain está no Git: nem `.bmd`, `.OZJ` ou `.OZT`, nem o cache, nem uma captura de modelo real. O boneco da cena de prova e os modelos dos testes são próprios, feitos no código;
- o caminho da pasta dos arquivos reais não está em nenhum arquivo do projeto, e os arquivos de texto dela nunca foram abertos. Os nomes de modelos citados neste report são nomes do cache convertido, como no report da fatia 4;
- nenhum código ou XML do OpenMU foi usado.

## O que você deve testar

No Windows, com um terminal do PowerShell aberto na pasta do Nexum, na branch `fatia/0005-imgui`. Você precisa do `cache\mu` da T25. Se ele não existir mais, refaça com o comando `import` da página [MuImport](../../docs/modules/muimport.md#como-usar), que leva uns 6 minutos.

1. Compile o build de desenvolvimento. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Abra o visualizador sem modelo:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

   - A janela abre com o título "Nexum: model viewer", o menu "Ferramentas" no alto e nenhum modelo no centro.
   - **Na primeira vez, o terminal avisa que a arrumação salva foi deixada de lado,** com "the tools open in the default arrangement: authoring-layout.ini was left out, because ...". É o esperado, uma vez só: a revisão mudou o arquivo da arrumação (achado I-2), e o arquivo que você salvou na T25 é da versão antiga. As janelas abrem na arrumação padrão: Modelos e Animações em abas à esquerda, o Inspetor à direita e os Controles embaixo.
   - O painel Modelos diz "5179 de 5179 modelos". Clique em "Buscar", digite `monster` e escolha `monster/monster01` com o mouse. Ele aparece no centro, animando, no espaço entre os painéis, e o Inspetor mostra os detalhes dele.

3. Os painéis:
   - **Animações:** escolha outra animação. Ela começa do início, como com as setas.
   - **Controles:** teste "Pausa", "Um tick" (só com a pausa), o "-" e o "+" da velocidade, "Repetir" e "Parar no fim", "Luz pela direção" e "Câmera ao começo".
   - **Inspetor:** veja a lista dos ossos, das malhas e das texturas, e pare o ponteiro sobre a linha de uma textura: a imagem pequena dela aparece. Clique numa animação do painel Animações, e o Inspetor passa a mostrar as chaves, o fim e a trava da raiz.

4. Arrume as janelas:
   - arraste um painel pelo título até outra borda, até ele encaixar;
   - empilhe dois em abas e solte um no meio da tela;
   - feche um pelo menu "Ferramentas".

   Feche o programa (o `Esc`, com o ponteiro fora dos painéis, ou o X da janela) e abra de novo com o mesmo comando do passo 2. A arrumação deve ser a mesma, e o terminal diz "the tools open in the arrangement of authoring-layout.ini".

5. Os atalhos e o mouse:
   - com o ponteiro fora dos painéis, arraste para girar a câmera e use a roda. As teclas da fatia 4 continuam valendo: as setas, o Espaço, o `.`, o `+` e o `-`, o `E`, o `L` e o `Home`;
   - com o ponteiro sobre um painel, arrastar e girar a roda não mexem na câmera;
   - clique em "Buscar" e digite `el`: as letras vão para a busca, e o `E` e o `L` não trocam o fim nem a luz. Com o cursor na busca, o `Esc` também não fecha o programa;
   - abra o menu "Ferramentas" e aperte `Esc`: o menu fecha, e o programa continua aberto (achado M-1 da revisão).

6. O modelo de nome coreano: na busca, digite `object34/object01_`. A lista mostra `object34/object01_??`. Escolha-o: ele abre, com uma malha de brilho, animando.

7. Confira que o build de jogador recusa o visualizador. O primeiro comando compila e testa o build de jogador, e leva alguns minutos:

   ```powershell
   py scripts/dev.py release
   ```

   ```powershell
   .\build\windows-release\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

   A resposta deve ser `--authoring exists only in the development build`, seguida do uso do programa. Depois, este comando deve mostrar 2:

   ```powershell
   $LASTEXITCODE
   ```

8. No [PR #20](https://github.com/ecologycrw/nexum/pull/20), confira que os 10 checks estão verdes. Antes de aprovar, leia o "Resumo de segurança do PR" (a página "Summary" da execução da CI). Ele lista as 19 travas e documentos de "Travas alteradas e testes removidos", abaixo. Também lista "Testes removidos: 6" e 1 arquivo de teste apagado, todos explicados na mesma seção, e nenhum `NOLINT` novo.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela. Basta contar o que viu. Conte principalmente se um painel não encaixa ou some, se a arrumação não volta, se a câmera se mexe com o ponteiro sobre um painel, ou se uma tecla aciona um atalho enquanto você digita na busca.

## Desvios do plano

- **A T27 entrou antes da T24, pela sua decisão.** Na primeira captura, os painéis cobriam parte do boneco. Você escolheu corrigir na fatia: a casca passou a dizer o espaço livre do centro (`ToolShell::SceneArea`), e a câmera enquadra o modelo nele (`ceafae2`). O desenho não mudou, e as cenas das fatias 0 e 4 continuam iguais.
- **As duas cenas do boneco aceitam até 5 pixels acima da tolerância** (`dc42f1a`). O plano dizia nenhum pixel acima e prometia trazer a diferença para você. O llvmpipe desenhou 1 pixel diferente, e você escolheu 5 para as duas cenas, a da fatia 4 inclusive, que aceitava 30 ([TD-0056](../../docs/TECH_DEBT.md)).
- **O `tidy` ficou de 1,5 a 2,3 minutos mais lento,** e não cerca de 1 minuto, como medido no planejamento: de 149,2 s para 285,5 s sozinho e 243,4 s dentro do `verify` (T01). Você respondeu "Aceito".
- **Um modelo que não abre deixa o visualizador aberto** (T19, pela sua escolha "Continuar aberto"). Na fatia 4, o visualizador fechava com erro. Agora, o painel Modelos e o log dizem qual modelo não abriu e por quê, e só a captura termina com erro, para a prova falhar de verdade.
- **O título em inglês,** "Nexum: model viewer", e não "Nexum: visualizador de modelos" (T17, achado M-9). É um desvio só do texto, para você aceitar (veja "Revisão").
- **O arquivo da arrumação ganhou uma última linha, com a soma SHA-256 do texto.** O plano previa só a primeira linha, com a versão. Na T15, um arquivo cortado no fim de uma linha passava pela primeira linha e era lido pela metade (`267cc9b`). Na revisão, um arquivo com o meio estragado derrubava o programa dentro do ImGui (I-2, `8ad113a`). Agora a última linha leva a soma do texto (versão 2 do arquivo), e um arquivo mudado depois de gravado é recusado antes de o ImGui ler qualquer coisa.
- **A opção nova `--user-folder PASTA`** (T22, `1e8c1c7`), só no build de desenvolvimento. Sem ela, cada teste da janela do `MuClient` leria e gravaria a arrumação na sua pasta de usuário de verdade, e mudaria a que você arrumou.
- **O controle "Um tick", e não "uma chave"** como o CA-12 diz (T20): o comando do `.` anda um tick na velocidade escolhida, como na fatia 4, e não uma chave.
- **O teste do título lê a própria janela** (revisão, I-1, `cf162ef`). O plano previa contar os pedidos de título. O teste da T17 comparava uma constante com ela mesma. Agora, com o `--frames`, o `MuClient` escreve no fim os ticks e o título lido da janela, e o teste confere esse texto.
- **O aquecimento do teste de memória é uma volta inteira de uso** (T23): 510 quadros antes da espera pela placa e dos 3 quadros. Sem a volta, os quadros medidos pediam memória 216 vezes (1,8 MB): o ImGui acrescenta ao atlas as letras de cada texto na primeira vez que ele aparece. O plano só dizia "depois dos quadros de aquecimento".
- **A textura recusada é conferida no desenho, e não na lista** (T09 e T11). A `OverlayList` não conhece o depósito de texturas. O `DrawScene` e o `PresentScene` conferem o handle antes de desenhar e, se ele for recusado, não desenham nada da lista.
- **O inspetor do modelo mostra o modelo do visualizador,** e não o lugar escolhido na lista (T21). O visualizador mostra um modelo por vez, e o painel abre o modelo que escolhe. Assim o boneco da cena de prova, que não está em nenhuma lista, também aparece no Inspetor.
- **Peças fora da tabela de alvos do plano:**
  - o `Utf8.hpp` do `Engine/Core`, uma conferência de UTF-8 só para os textos do cache, o texto digitado e a arrumação (T15, `cf4cd9b`, regra de três);
  - o `ReplaceFileBytes` do `Engine/Platform`, que grava num arquivo novo ao lado e depois toma o lugar do antigo (T15);
  - o `WaitForIdle` do `GpuDevice` (`b0c8456` e `ccd5159`), para o aquecimento dos testes de memória com a placa (veja "Erros e lições");
  - o `GuiTexture.hpp` e o `ReleaseTextures` do `Engine/Authoring` (T13);
  - o `LastItemMiddle` em `Mu/Viewer/ItemMiddle.hpp` (revisão, M-5).
- **As contagens do quadro somam a lista 2D** (T11, `6fe41ee`), e a lista é desenhada num passe próprio, por cima da cena. A cena da fatia 4 é gravada exatamente como antes. As ferramentas do visualizador descontam a lista ao contar o primeiro quadro do modelo (achado M-4, abaixo).
- **Nenhum ADR além do [0049](../../docs/adr/0049-imgui-no-engine-authoring.md).** As outras decisões são detalhes da implementação, registrados aqui, nas páginas dos módulos e no [tasks.md](tasks.md).

## Revisão

A revisão independente rodou em 2026-12-15, sobre o commit `580beda` (37 commits), com o subagente `revisor`. Ele rodou o `verify` inteiro, que passou, e não mudou nada no Git. Não achou nada crítico, e achou 2 problemas importantes e 10 menores; 11 procedem e 1 não. As correções vão até o commit `2f51c93`, e a CI do `20c9ffd`, com todas elas, ficou verde nos 10 checks.

**Importantes:**

1. **I-1, um teste que não podia falhar.** O teste `[0005-CA-13]` do título comparava o `ModelViewer::Title()`, uma constante, com ele mesmo; o plano pedia um teste do `MuClient`. Corrigido em `cf162ef`: com o `--frames`, o `MuClient` escreve no fim os ticks e o título lido da janela, e o `muclient_opens_the_model_viewer` confere "after 61 ticks, the window has the title 'Nexum: model viewer'". A sabotagem, o título trocado pelo nome do modelo a cada quadro, fez o teste falhar.
2. **I-2, a arrumação estragada derrubava o programa.** Era mais grave do que o revisor viu. A casca conferia só a moldura do `authoring-layout.ini` e entregava o resto ao leitor do ImGui, sem fuzzing. Uma sonda mostrou que um nó do encaixe que é pai de si mesmo **derruba o programa** dentro do ImGui (um assert em `imgui.cpp`) a cada abertura, contra o CA-08. Corrigido em `8ad113a`: a última linha leva o SHA-256 do texto do ImGui (versão 2 do arquivo), e um arquivo mudado depois de gravado é recusado com aviso. A casca abre então com a arrumação padrão, sem o ImGui ler nada. Entrou também o alvo de fuzzing `nexum_authoring_layout`, com 11 sementes. Sem a conferência da soma, o teste novo e a semente do nó estragado derrubaram o programa. O arquivo da versão 1, gravado na T25 no seu computador, dá um aviso uma vez e é gravado de novo ao fechar (passo 2 de "O que você deve testar").

**Menores corrigidos:**

- **M-1:** com o menu "Ferramentas" aberto, o `Esc` chegava ao visualizador e fechava o programa, e o menu não fechava. Corrigido em `2f51c93`: com um menu aberto, a tecla fica com a casca, e o `Esc` fecha o menu. Tem teste `[0005-CA-10]` e sabotagem.
- **M-3:** os avisos da arrumação traziam o caminho inteiro da pasta do usuário, com o nome da conta, duas vezes. Corrigido em `2f51c93`: os avisos citam só `authoring-layout.ini`, o que o `LayoutTest` e o teste do `MuClient` conferem.
- **M-5:** o meio do último item do ImGui estava copiado em três painéis (regra de três). Corrigido em `2f51c93`, com o `LastItemMiddle` em `Mu/Viewer/ItemMiddle.hpp`.
- **M-8:** a lista 2D ainda não é a peça que o RmlUi do M6 vai usar como está (o alfa direto e o vértice do ImGui). Foi registrado no [TD-0062](../../docs/TECH_DEBT.md) (M6), em `2f51c93`.
- **M-10:** o comentário do `ReplaceFileBytes` prometia que uma interrupção nunca deixa parte dos bytes, mas os bytes não são forçados para o disco. O comentário e as páginas do Platform e do Authoring foram corrigidos em `2f51c93`. A leitura da arrumação confere o corte de qualquer jeito.

**Para você decidir** (decididos em 2026-12-16: você aceitou as duas recomendações):

- **M-2, o aviso da velocidade.** O TD-0055 ainda dizia que o título avisa que a velocidade não é a do jogo, e o texto foi corrigido em `2f51c93`. Hoje o painel Controles mostra a velocidade em "chaves por tick", sem esse aviso. As opções:
  - **deixar como está até a fatia que trouxer a velocidade de cada ação** (a recomendação). O [TD-0055](../../docs/TECH_DEBT.md) já registra que a velocidade é escolhida no visualizador, com destino no M1, e o visualizador é uma ferramenta do dev. Quando a velocidade do jogo chegar, o painel passa a mostrá-la, e a imagem aprovada muda uma vez só;
  - **pôr o aviso no painel agora:** a imagem aprovada da cena de prova muda. A IA faz a captura nova, você aprova e copia a imagem de novo, e a CI precisa passar de novo nos 3 sistemas.
- **M-9, o título em inglês.** O título é "Nexum: model viewer", e não o "Nexum: visualizador de modelos" do plano. O desvio estava registrado só no commit `8eb1b6a`. A recomendação é aceitar: os outros textos do programa e o título da fatia 4 são em inglês (achado M-7 da fatia 4). Os painéis, que são para você usar, estão em português.

**Para a retrospectiva decidir se viram propostas** (na retrospectiva de 2026-12-16, os dois viraram propostas, a [P-0047](../../docs/PROPOSALS.md) e a [P-0048](../../docs/PROPOSALS.md), para a próxima fatia que mexer no visualizador):

- **M-4:** o `WithoutTools` do visualizador refaz a conta de desenhos e triângulos da lista 2D do Render. Corrigir pede separar a cena da lista no `FrameStats`, o que estava fora do escopo da revisão.
- **M-6:** o `ModelViewer` acumula a fila de abertura dos modelos, os comandos, a câmera e o desenho. Separar a troca de modelos numa classe própria é uma refatoração fora do escopo da revisão.

**Não procede:**

- **M-7:** o revisor apontou a etiqueta `[0005-CA-15]` nos dois testes da ponte do desenho. No projeto, a etiqueta marca os testes ligados a um critério, como os do espaço livre da cena; a prova do CA-15, no plano e neste report, continua sendo a cena de prova. Sem mudança.

## Travas alteradas e testes removidos

**Travas alteradas.** Pela comparação do `git diff --name-only main...HEAD` com a lista de travas do `AGENTS.md`, mudaram 17 arquivos de trava. O resumo de segurança lista também 2 documentos do dono, o que dá 19. Cada edição numa trava pediu a sua confirmação na hora (o pedido de permissão das travas), além da aprovação da spec:

| Trava | O que mudou | Aprovação do dono |
|---|---|---|
| `scripts/dev.py`, `.clang-tidy` e o teste `scripts/checks/tests/test_dev.py` | o passo `tidy` pede ao `clang-tidy` os avisos do compilador com as opções do Linux, nos fontes e nos testes. O `.clang-tidy` passou a olhar também os cabeçalhos de `tests/`, que o Linux compila com `-Werror` (T01, `f9240b2`, P-0040) | decisões 4 e 5 da spec, aprovadas em 2026-12-12, com a confirmação na hora; o tempo a mais, "Aceito" |
| `scripts/checks/nexum_checks/cmake_scripts_check.py` (novo), `cmake_language.py` (novo), `cli.py`, `docs_check.py` e o teste `test_cmake_scripts_check.py` (novo) | a checagem `cmake-scripts`. O leitor dos comentários do CMake saiu da `docs_check.py` para o `cmake_language.py`, e a `docs` lê as etiquetas como antes (T02, `3280529`, P-0040) | decisões 4 e 5 da spec, com a confirmação de cada edição |
| `vcpkg.json` | o Dear ImGui 1.93.0, com a opção `docking-experimental` e sem os ligadores (T03, `4e11940`) | decisão 3 da spec, com a confirmação na hora |
| `docs/referencia/README.md` | a linha do dono do ImGui em "Ajustes feitos na adoção" (T04, `c84e507`, ADR 0049). A cópia da spec não mudou | decisões 1 e 5 da spec, com a confirmação na hora |
| `scripts/checks/nexum_checks/architecture_check.py`, `structure_check.py` e os testes `test_architecture_check.py` e `test_structure_check.py` | a `architecture` aceita o ImGui só no `Engine/Authoring`, e a `structure` recusa o módulo fora do bloco `if(NEXUM_AUTHORING)` (T05, `fbb3b5a`) | decisões 1 e 5 da spec, com a confirmação de cada edição |
| `scripts/checks/terms_exceptions.txt` e o teste `test_terms_check.py` | as duas exceções do `Text.cpp` do Assets saíram, porque o UTF-8 passou a ser conferido pelo `Utf8.hpp` do Core e elas não acusavam mais nada. A lista fixa do teste foi de cinco para três usos (T15, `cf4cd9b`) | confirmadas por você na T15 |
| `tests/visual/approved/0005-authoring-shell.png` (novo) | a imagem aprovada da cena de prova com as ferramentas (T24) | você aprovou e copiou a imagem em 2026-12-15 |

**Os documentos do dono** que o resumo também lista:

- o `docs/ROADMAP.md` mudou no `/planejar`, para pôr a fatia 5 em "Agora", com a aprovação da spec (`feaba4d`). Mudou de novo na T26, em dois trechos que tinham ficado para trás, com o seu "Sim, corrija" (`580beda`);
- o `docs/VISUAL.md` ganhou o `--tools` na captura, as duas cenas do boneco com até 5 pixels e a terceira imagem aprovada, com o seu "Sim, aplique" (`59958d2`).

O `cmake/` e o `CMakePresets.json` não mudaram. O resumo não lista nenhum `NOLINT` novo.

**Testes removidos:** nenhuma conferência se perdeu. O resumo de segurança conta 164 testes adicionados, 6 removidos e 1 arquivo de teste apagado, porque conta como removido todo caso cujo nome sai de um arquivo. Os 6:

- **os 3 casos de `Games/MuOnline/Tests/ViewerTitleTest.cpp`, o arquivo apagado** (T17, `8eb1b6a`). São "the title shows the model, the clip, the key, the speed and the end", "the title says when the model loads, and when a clip or the whole model has no keys" e "the title cuts a name too long for it". Eles conferiam só o texto do título, que deixou de existir com o TD-0052: o título agora é fixo. O estado que o título mostrava é conferido pelas leituras do `ModelViewer` (`Loading`, `Clip`, `Cursor`, `Speed`, `End`, `Paused` e `LightOn`) nos testes da fatia 4, que já as tinham ao lado do título. O clipe sem chaves passou a ser conferido pelo aviso do log, e os painéis da T20 e da T21 têm testes próprios;
- **"[0004-CA-15] a model whose clips have no keys is not drawn, and the title and the log say so"** (`ModelViewerTest.cpp`, T17) virou "... is not drawn, and the log says so", com as mesmas conferências, menos a do título;
- **"[0004-CA-15] a model that is not valid ends the viewer with its name and the reason"** (`ModelViewerTest.cpp`, T19) virou "[0005-CA-11] a model that is not valid leaves the viewer open without a model, with its name and the reason", pela sua decisão na T19. O mesmo motivo é conferido, agora no `Failure()` e no log;
- **"test_the_real_exceptions_are_todays_five_uses_each_with_a_reason"** (`test_terms_check.py`, T15) virou "..._three_uses_...": as duas exceções do `Text.cpp` saíram da lista, e o teste confere a lista de hoje.

## Itens provisórios

**Criados** em [TECH_DEBT.md](../../docs/TECH_DEBT.md), cada um com o destino:

| Item | O que é | Destino |
|---|---|---|
| TD-0060 | a ponte da entrada do ImGui sem a área de transferência do sistema, os formatos do cursor, a posição da composição de idiomas como o coreano, a escala em telas de alta resolução e o aviso de que o ponteiro saiu da janela. Também os atalhos dos campos pelo lugar da tecla no teclado americano | M6 |
| TD-0061 | a arrumação das janelas gravada só quando o programa fecha normalmente | M7 |
| TD-0062 | a lista 2D com o alfa direto e o vértice do ImGui, sem o que o RmlUi do M6 pede (achado M-8 da revisão) | M6 |

**Resolvidos:**

| Item | Como foi resolvido |
|---|---|
| TD-0052 | o título da janela é fixo e dado uma vez, e o que ele mostrava foi para os painéis (T17, CA-13). O SDL não copia mais um título novo a cada tick |

**Mudaram só o texto,** com o mesmo destino:

- o TD-0013 diz que o visualizador abre o modelo de nome coreano pela lista, sem a linha de comando, e que o `--model` ainda não o abre;
- o TD-0021 diz que as texturas do ImGui ficam no mesmo depósito da tela, então continua havendo um depósito só;
- o TD-0055 diz que o título é fixo e que o painel Controles mostra a velocidade sem o aviso (achado M-2);
- o TD-0056 cobre as duas cenas do boneco, com até 5 pixels cada uma, e volta a 30 se uma delas falhar de novo.

## Erros e lições

Ocorrências da escada do `docs/WORKFLOW.md`, para a `/retrospectiva` decidir o degrau:

1. **Um teste que não podia falhar** (achado I-1). O teste do título comparava uma constante com ela mesma, e a sabotagem da T17 mudou a constante que o próprio teste lia, então pegou a mudança. O que o critério pedia, o título da janela de verdade, nunca era conferido. A regra da P-0034 (a sabotagem recompilada e o caso certo falhando) foi seguida, mas a sabotagem não estava no caminho que o critério descreve. Primeira ocorrência.
2. **Um dado de fora entregue a uma biblioteca sem fuzzing** (achado I-2). O texto da arrumação ia para o leitor do ImGui sem conferência e sem um alvo de fuzzing, contra o INV-12. Bastava um arquivo estragado para derrubar o programa a cada abertura. Primeira ocorrência com um arquivo do computador do dev; os leitores do `muimport` já tinham fuzzing desde a fatia 3.
3. **O caminho da pasta do usuário, com o nome da conta, no log** (achado M-3). Primeira ocorrência.
4. **Uma tecla que escapava da casca** (achado M-1): com o menu aberto, o `Esc` fechava o programa. Os testes da T12 cobriam o campo de texto e o ponteiro, mas não o menu. Primeira ocorrência.
5. **Uma correção da CI que precisou de duas tentativas** (`b0c8456` e `ccd5159`). No macOS, o SDL pediu memória depois do aquecimento, primeiro nas cercas e depois nas listas de comandos. A primeira correção esperou a placa antes do último quadro do aquecimento, e a CI falhou de novo, no teste da fatia 0. A segunda espera antes dos quadros do aquecimento. O Windows não mostra a falha, e cada tentativa só se prova na CI. Primeira ocorrência.

**Decidido na retrospectiva (2026-12-16):** o item 1 é o mesmo erro da fatia 0 (o CA-09), da fatia 1 (o CA-02, que deu a P-0020) e das sabotagens da fatia 3 (a P-0034), e voltou com as duas regras valendo: virou a [P-0045](../../docs/PROPOSALS.md), aceita e aplicada. O item 2 repete o achado M3 da fatia 2 (os textos do cabeçalho do `.mucap` sem a conferência do UTF-8, INV-12): virou a [P-0046](../../docs/PROPOSALS.md), aceita, com a regra aplicada e a checagem para a fatia 6. Os itens 3 a 5 ficam como primeira ocorrência.

**O que funcionou:** a P-0040 cumpriu o que prometia. Esta é a primeira fatia, desde a fatia 0, sem nenhum commit de correção de aviso que só o Linux pegava. As três correções que a CI pediu foram de comportamento em outra placa ou com outro compilador, e não de aviso.

Lições técnicas, sem erro da IA, que ficam para as próximas fatias:

- o Clang otimizado pode apagar um pedido de memória cuja memória nunca é usada. O controle dos testes de memória guarda o endereço (`KeepAddress`), senão ele não conta nada (`6dfeb28`);
- no Metal do macOS, o SDL pede memória na primeira vez que uma reserva de cercas enche e na primeira vez que uma lista de comandos usa um pipeline com uniformes. Os testes de memória com a placa esperam a placa (`GpuDevice::WaitForIdle`) logo antes dos quadros do aquecimento, que assim usam todas as listas que os quadros medidos usam (`ccd5159`). O Windows não mostra nenhuma das duas falhas: a prova é a CI do macOS;
- o ImGui acrescenta ao atlas as letras de cada texto na primeira vez que ele aparece, e cria uma janela na primeira vez que ela é mostrada: o aquecimento do teste de memória precisa de uma volta de uso inteira (T23);
- o ImGui só pede o teclado com um controle ativo (`WantCaptureKeyboard`): um menu aberto não pede, e a casca guarda a tecla ela mesma (M-1);
- o leitor da arrumação do ImGui confia no texto e pode parar o programa num assert: a casca confere a soma antes de entregar qualquer coisa a ele (I-2);
- o llvmpipe desenhou 1 pixel diferente na borda de uma área que soma brilho, como já tinha desenhado 5 na fatia 4 onde dois texels se encontram.

## Propostas geradas

- **P-0044:** um orquestrador que abre uma sessão por tarefa e traz as decisões ao dono. Veio do seu pedido depois da T01. Você testou a ideia da T02 à T27, sem mudar trava. Na retrospectiva, com o seu "Virar o /orquestrar (Recomendado)", ela virou o comando `/orquestrar`.
- **Da retrospectiva (2026-12-16):** a P-0045 (o teste olha o efeito onde o critério diz) e a P-0046 (o dado de fora conferido antes de ir para uma biblioteca, com o alvo de fuzzing no plano), da escada de erros, aceitas; e a P-0047 e a P-0048, os achados M-4 e M-6 da revisão, abertas.

A [P-0040](../../docs/PROPOSALS.md) (o `verify` com os avisos do Linux) e a [P-0043](../../docs/PROPOSALS.md) (a casca de todas as ferramentas), aceitas para esta fatia, foram aplicadas: a P-0040 na T01 e na T02, e a P-0043 da T04 à T16. A [P-0029](../../docs/PROPOSALS.md) (os nomes com `%XX`) foi decidida no `/planejar`: continua aberta até o M7. A [P-0008](../../docs/PROPOSALS.md) ganhou o registro do pixel do llvmpipe na cena nova.

O detalhe de cada uma está em [PROPOSALS.md](../../docs/PROPOSALS.md).

**Para levar à central:** nada. A fatia não reproduz nenhum comportamento do original.
