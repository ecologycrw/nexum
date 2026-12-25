# Tarefas da fatia 9

Este arquivo é a memória entre sessões: quem chegar depois lê aqui o que foi feito e continua daqui. Por isso ele é curto. O detalhe de cada tarefa vai para a mensagem do commit, e as provas, para o report.

Legenda: `[ ]` pendente · `[~]` em andamento · `[x]` concluída · `[!]` bloqueada

Cada tarefa tem a primeira linha no formato abaixo, que o hook do início da sessão lê, e no máximo 2 linhas depois dela: o resultado em uma frase e o commit.

- [x] T01: O comando `py scripts/dev.py one <alvo>`, com `--case`, `--sanitize`, `--repeat` e `--label`, e a guarda do terminal que recusa o `cmake --build`, o `ctest` e um programa de teste de `build/` chamados direto e diz o comando certo, com o guia do dev em dia (P-0072; travas `scripts/dev.py`, `scripts/checks/`, `.claude/hooks/` e `tests/hooks/`) (CA-01). Verificação: testes `[0009-CA-01]` em `scripts/checks/tests/test_dev.py` (o comando, cada opção e a repetição que para na primeira falha) e os casos de `tests/hooks/guard-bash.tests.ps1` (cada recusa, e cada uso do guia, mensagem de commit, busca e texto entre aspas que passa).
  - O `one` compila e testa um alvo, um teste do CTest ou uma etiqueta, no ambiente certo, e falha se nenhum caso rodou ou se tudo foi pulado; a guarda recusa os três jeitos diretos e diz o comando certo; 20 testes `[0009-CA-01]`, 196 casos novos da guarda, 52 de 53 sabotagens vistas, e o `verify` passou. Commit: este.
- [x] T02: O `-Wshadow-all` só na análise estática, com o nome trocado no `TextInputTest.cpp` (P-0062), e a `terms` perguntando pela exceção antes de recusar a repetição (P-0065) (travas `scripts/dev.py` e `scripts/checks/`) (CA-02). Verificação: testes `[0009-CA-02]` em `scripts/checks/tests/test_dev.py` (o exemplo mínimo recusado pela análise) e em `test_terms_check.py` (a exceção na segunda linha), com a sabotagem, e o `verify` passando no código de hoje.
  - A análise estática daqui recusa um parâmetro de construtor com o nome de um campo, num fonte e num teste, e o código de hoje passa; a `terms` recusa só a primeira linha e não chama de velha a exceção da segunda; 4 testes `[0009-CA-02]`, 15 de 15 sabotagens vistas, e o `verify` passou. Commit: este.
- [ ] T03: O `main` comum dos testes escreve o nome e o arquivo de cada caso, e esvazia a saída, antes de ele começar (P-0068) (CA-03). Verificação: testes `[0009-CA-03]` em `nexum_test_main_tests`, com um programa parado no meio de um caso e outro que cai.
- [ ] T04: O passo do report no `/fechar` manda rodar antes cada passo do teste do dono, copiar o que foi visto e dizer o que não deu para rodar (P-0070; travas `.claude/skills/fechar/` e `tests/hooks/`) (CA-07). Verificação: `tests/hooks/test_claude_environment.py` confere que o texto está na skill.
- [ ] T05: O `TickReports` soma a sessão inteira, com o último pedaço que não chegou a 5 segundos, e escreve o resumo uma vez só, no fim, nas três janelas, sem pedir memória no quadro (P-0071) (CA-05). Verificação: testes `[0009-CA-05]` em `muonline_tests` (o resumo com tempos escolhidos) e os testes do `MuClient`.
- [ ] T06: O fim da sessão pergunta de novo o estado depois de aplicar o que esperava um tick, e uma sessão que falhou dá sempre o código de erro (P-0063) (CA-04). Verificação: testes `[0009-CA-04]` em `muonline_tests`, com a semente `tick-difference.bin`, na tela da fundação e na ferramenta do mapa.
- [ ] T07: A impressão do estado lê cada struct pela decomposição com todos os campos, e o roteiro `Games/MuOnline/Tests/state_digest_values.py` calcula os dois valores fixos (P-0022; trava `scripts/checks/`, pelo teste em Python) (CA-06). Verificação: os `[0009-CA-06]` em `muonline_tests` (os valores de hoje, sem mudar) e em `scripts/checks/tests/test_state_digest_values.py`; a sabotagem acrescenta um campo e mostra que não compila.
- [ ] T08: No Kit, a camada de ocupação (`Grid/OccupancyGrid.hpp`) e a busca de caminho (`Movement/PathFinder.hpp`), com a área `Movement` no `areas.txt` dele e o "outro jogo" usando a busca com outros custos (trava `tests/architecture/OtherGame/`) (CA-08). Verificação: testes `[0009-CA-08]` em `nexum_gridrpg_tests` (os exemplos do plano que não pedem as duas tentativas), no programa novo `nexum_gridrpg_allocation_tests` e em `other_game_tests`, com a sabotagem.
- [ ] T09: No Kit, os passos (`Movement/GridWalk.hpp`): a conta do ritmo em inteiros, com a sobra passando para o passo seguinte, a célula, a posição entre as duas e a direção (CA-09). Verificação: testes `[0009-CA-09]` em `nexum_gridrpg_tests`, tick a tick, e a memória em `nexum_gridrpg_allocation_tests`, com a sabotagem.
- [ ] T10: No Kit, a previsão (`Movement/PredictedWalk.hpp`): os trechos pedidos, confirmados, encurtados, corrigidos e sem resposta (CA-10). Verificação: testes `[0009-CA-10]` em `nexum_gridrpg_tests`, um por linha da tabela da previsão, com a sabotagem.
- [ ] T11: A área `Mu/Rules`: os números do original com as fontes (`WalkNumbers`), as duas buscas de um clique (`ClickPath`) e a ordem de andar em trechos de até 13 passos (`HeroWalk`); as linhas novas do `areas.txt`, com a `Session` da `MapTool` e o cabeçalho incluído direto (P-0067); e o item provisório do ritmo básico (M4) (CA-07, CA-08, CA-09, CA-11). Verificação: testes `[0009-CA-08]`, `[0009-CA-09]` e `[0009-CA-11]` em `muonline_tests` (as duas tentativas, os ticks com os números do MU e as propriedades de cada pedido, com a sabotagem), a caminhada de 39 células em `muonline_real_cache_tests` com o cache do dono, e a checagem `architecture`.
- [ ] T12: O comando de andar no contrato do servidor (`Walk`), com o valor neutro e a direção de cada passo em `Mu/World`, o aviso do fim do tick com a contagem dos comandos, o pacote em `Mu/Translate`, o envio no servidor ao vivo e o ADR 0055, com a linha no índice (CA-11, CA-12, CA-22). Verificação: testes `[0009-CA-11]` (os vetores do plano, byte a byte, até o transporte) e `[0009-CA-12]` (ao vivo e com um servidor de teste) em `muonline_tests`, com a sabotagem.
- [ ] T13: O andar no tick do cliente online, na ordem do plano, com a grade do mapa do personagem entregue pela ferramenta, a ocupação, o clique novo e o limite de 4 pedidos sem resposta; o ADR 0056, com a linha no índice; e os itens provisórios de quem conta como obstáculo (M4) e da morte (M5) (CA-10, CA-11, CA-12, CA-22). Verificação: testes `[0009-CA-10]`, `[0009-CA-11]` e `[0009-CA-12]` em `muonline_tests`, com as mensagens do servidor em memória, os bytes que chegam ao transporte e a sessão derrubada no meio de um trecho.
- [ ] T14: O `.mucap` versão 2: a escrita, a leitura e cada recusa do plano, inclusive a da versão 1, com as sementes do `muonline_recording` refeitas, as novas e a da versão 1 como recusa; a gravação de referência de hoje passa para a versão 2, sem comandos (CA-13). Verificação: testes `[0009-CA-13]` em `muonline_tests` (os bytes fixos, o motivo exato de cada recusa e a gravação cortada em cada registro novo), com a sabotagem, as sementes no `ctest` e o `muclient_replays_the_reference_recording`.
- [ ] T15: Os comandos na gravação e no replay: o gravador os guarda no tick em que saíram, e o replay os entrega no mesmo tick, com o personagem encenando igual, sem calcular o caminho (CA-12, CA-13). Verificação: testes `[0009-CA-12]` e `[0009-CA-13]` em `muonline_tests` (uma sessão gravada e reproduzida, os ticks conferidos com os comandos e uma ordem durante o replay que não faz nada), com a sabotagem.
- [ ] T16: Os outros jogadores e os monstros andando passo a passo (`Mu/Rules`, `WalksInView`), da origem ao destino que o servidor disse, com a mesma busca (TD-0074) (CA-15). Verificação: testes `[0009-CA-15]` em `muonline_tests`, com o exemplo do plano tick a tick, uma célula fora da grade e a sessão sem a grade, que leva direto ao destino.
- [ ] T17: As marcas em movimento na ferramenta do mapa, entre as duas células e com o traço na direção do passo, e a célula de agora no Inspetor e no Em volta (CA-15). Verificação: testes `[0009-CA-15]` em `muonline_tests` (o lugar das marcas e o texto dos painéis, com eventos escritos no teste), com a sabotagem.
- [ ] T18: O clique com o botão direito, o caminho que falta e o destino no mapa, os avisos do painel Mapa (por que não anda, as correções e os pedidos sem resposta) e o item provisório do botão segurado, da curva suave, da parada e da virada (M4) (CA-14, CA-15, CA-12). Verificação: testes `[0009-CA-14]`, `[0009-CA-15]` e `[0009-CA-12]` em `muonline_tests`, com cliques de mentira (o destino trocado, a parede, cada motivo e o replay) e o esquerdo, o arrasto e o zoom como na fatia 8.
- [ ] T19: O `--walk X,Y`, repetido, com a volta nos pontos, cada recusa do critério e o resumo do andar no log, no fim da sessão (CA-16). Verificação: testes `[0009-CA-16]` em `muonline_tests` (as opções, cada recusa com o motivo, a volta e o ponto a que ele não chega) e o build de jogador recusando a opção.
- [ ] T20: Os 1.000 quadros sem pedir memória, com o personagem e os outros andando (CA-17). Verificação: teste `[0009-CA-17]` em `muonline_frame_allocation_tests`, nas duas rodadas do Windows, com a sabotagem.
- [ ] T21: A cena de prova `visual_proof_0009_map_tool`, no lugar da `visual_proof_0008_map_tool`; a tarefa para e espera o "sim" do dono na imagem, que só ele copia para `tests/visual/approved/0009-map-tool.png` (trava) (CA-18). Verificação: a imagem aberta e conferida com a "Prova visual" da spec, e o `visual_proof_0009_map_tool` passando com a imagem aprovada.
- [ ] T22: O teste de integração `openmu_muclient_walks` e o roteiro que lê o log do servidor, que antes mostra que vê o aviso de um pedido errado de propósito (trava `scripts/checks/`, pelos testes do roteiro) (CA-19). Verificação: o teste com o servidor no ar, também fechando no meio de um caminho e entrando de novo, e a saída do roteiro com e sem o aviso, no corpo do commit.
- [ ] T23: A gravação de referência nova, com uma caminhada, nas duas cópias, com o texto do guia do dev em dia (CA-13). Verificação: o `muclient_replays_the_reference_recording`, com todos os ticks e pontos de controle, no `verify` e nos 3 sistemas da CI.
- [ ] T24: Os 30 minutos andando no OpenMU local com o `--walk`, por dentro e por fora da zona segura, depois de um ensaio de 5 minutos na mesma volta e sem nenhum build ao mesmo tempo (CA-20). Verificação: o resumo do cliente, os tempos de quadro e a saída do roteiro do log do servidor, copiados no corpo do commit.
- [ ] T25: A hora de fuzzing dos 8 alvos do TD-0026, pelo pedido em `tests/fuzz/one-hour.txt`, depois de todo o código dos leitores (CA-21). Verificação: os jobs verdes do `fuzz-hour`, com o link e o tempo de cada alvo; um job cancelado não conta.
- [ ] T26: A documentação viva que ainda faltar: a ARCHITECTURE, a CONVENTIONS, as páginas dos módulos (com as novas do Kit e do módulo MU), o guia do dev, o glossário, o TECH_DEBT (saem o TD-0026, o TD-0038 e o TD-0074; o TD-0072 vai para o M7, e o TD-0009, para o M3), as propostas, o STATUS e o ROADMAP, com o M2 fechado (CA-22). Verificação: cada documento da lista conferido contra o código, a checagem `docs` e o `verify`.

## Etapas

Depois das tarefas, cada etapa do ciclo marca a sua linha quando termina, com a data e, na revisão, o commit. O hook do início da sessão lê esta lista para dizer a etapa e o próximo passo (`docs/WORKFLOW.md`).

- [ ] Revisão (`/revisar`)
- [ ] Fechamento (`/fechar`)
- [ ] Teste do dono
- [ ] Retrospectiva (`/retrospectiva`)

## Decisões do dono

Cada escolha que o dono fez durante a fatia, com as palavras dele e a tarefa: o que mudou e por quê. Nenhuma decisão do dono fica só no meio do texto de uma tarefa. Ligar ou não o aviso automático da CI (Auto-fix) não entra aqui: ele vale só para a sessão que o ligou.

- **2026-12-25, a aprovação da spec, antes das tarefas:** "Aprovo a spec (Recomendado)", com as 11 decisões recomendadas. As respostas às seis que ele deu em separado, com as palavras dele, e o texto de cada decisão estão na [spec](spec.md#decisões-desta-fatia).

## Bloqueios

*(nenhum)*

## Prova visual

Uma linha por imagem da cena de prova: o que a IA viu, inclusive o que ficou ruim. A descrição completa vai para o report. A cena nova é a da T21, que toma o lugar da `0008-map-tool.png`; as cenas aprovadas das outras fatias não mudam.

*(nenhuma imagem ainda)*

## Revisão

Achados do revisor e o que foi feito com cada um, uma linha por achado. Preenchido pelo `/revisar`. O `/fechar` move a lista para o report e deixa aqui só o link.

## Notas para a próxima sessão

Contexto que a próxima sessão precisa saber e que não está em outro lugar. Quando o assunto já está numa página de módulo, no guia do dev, num ADR ou no plano, a nota é só o link. O `/fechar` tira as notas que a documentação viva passou a cobrir.

Os desvios do plano e as travas alteradas não ficam aqui. Um desvio entra no quadro do plano e no corpo do commit da própria tarefa (P-0058), e os dois vão para o report no `/fechar`.

- **Onde parou (2026-12-25):** a T01 e a T02 estão prontas. A próxima é a T03, que não muda trava nenhuma. As travas da fatia estão na [decisão 9](spec.md#decisões-desta-fatia): cada edição ainda pede a confirmação do dono, com a explicação antes. Outra trava é uma pergunta em "Bloqueios".
- **Um alvo ou um teste só (T01):** o `one` está no [guia do dev](../../docs/setup/DEV.md#um-alvo-ou-um-teste-só), com as opções e o limite da guarda. Ele toma o lugar do roteiro temporário que importava o `dev.py`. Se a guarda recusar um uso certo, isso vira um caso novo em `tests/hooks/guard-bash.tests.ps1`, com a confirmação do dono.
- **Mudar uma trava com uma confirmação só (T01 e T02, para a T04, a T07, a T08 e a T22):** o rascunho fica na pasta temporária da sessão, com os testes e as sabotagens rodados nele, e só então cada trava é gravada de uma vez. A T02 usou um `git clone` do repositório ali, mudado com as ferramentas de edição, porque a guarda recusa um comando do terminal que cita uma trava, mesmo a da cópia. As edições seguidas numa mensagem só pedem as confirmações juntas; uma delas esperou quase 2 horas. O `guard-bash.ps1` vale assim que é salvo, em todas as sessões abertas nesta pasta.
- **A cena aprovada da fatia 8, da T12 à T20:** a `visual_proof_0008_map_tool` roda em cada `verify` até a T21 tomar o lugar dela, e a imagem não pode mudar antes. O monstro que anda na cena (`ProofMap.cpp`) continua igual se a cena não entregar a grade ao andar, porque sem ela ninguém anda passo a passo. Um texto novo num painel também muda a imagem. Se uma tarefa não puder evitar isso, é uma pergunta em "Bloqueios".
- **A gravação de referência, da T14 à T23:** ela é da versão 1, que a T14 passa a recusar, e o `verify` a lê no `ReplayServerTest.cpp`, no `AroundPanelTest.cpp`, nos testes do `MuClient` e numa semente com os mesmos bytes ([README](../../Games/MuOnline/Tests/Recordings/README.md)). Por isso a T14 a reescreve na versão 2, só com o número da versão e a contagem de comandos em zero, e a T23 a troca pela nova.
- **O `docs/VISUAL.md` (T21):** ele cita a cena e a imagem da fatia 8, muda só com a aprovação do dono, e a decisão 9 não o lista. A pergunta vai junto com a da imagem.
- **As notas das fatias anteriores:** as da [fatia 8](../0008-mapa-em-2d/tasks.md#notas-para-a-próxima-sessão) continuam valendo para os testes da ferramenta do mapa e da sessão, a cena de prova, os números na Engine e no Kit, os duplos de hoje, as etiquetas, muitas sabotagens num build só e o `verify` antes do commit. As da [fatia 7](../0007-fim-do-m1/tasks.md#notas-para-a-próxima-sessão) valem para as sementes de fuzzing e os programas que somem ou caem sem motivo.
