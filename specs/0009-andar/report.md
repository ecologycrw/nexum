# Relatório da fatia 9: O andar, com o clique no mapa, o caminho e a previsão

## Resumo para o dono

Com o mapa em 2D aberto e o OpenMU ligado, você clica num lugar com o **botão direito**, e o seu personagem anda até lá, desviando das paredes. Ele começa a andar na hora, sem esperar a resposta, e obedece quando o servidor corrige a posição. Os outros jogadores e os monstros também andam célula a célula, em vez de pular para o destino. A gravação guarda as suas ordens, e o replay repete a mesma caminhada sem o servidor.

Com esta fatia, o que o M2 pede está pronto e medido. O personagem andou 30 minutos seguidos no OpenMU de verdade, com 504 pedidos, todos confirmados, nenhuma correção e nenhum aviso no log do servidor. Cada um dos 8 alvos de fuzzing que faltavam rodou 1 hora sem falha. Entraram também os nove consertos e regras que você já tinha aceitado.

**As suas decisões durante a fatia:** as 11 da spec, em 2026-12-25; o limite de tempo dos testes (T16); a imagem de prova e duas frases do guia visual (T21); o personagem que nasce preso, para o M4 (T24); um comentário do arquivo da CI (T26); e, no seu teste, os pulos da marca dos outros jogadores, também para o M4. As palavras de cada uma estão nas [decisões do dono](tasks.md#decisões-do-dono). Nenhum ponto espera a sua decisão antes do teste.

**Um caso conhecido, que não é um defeito do andar:** com o servidor recém-ligado, cerca de 1 em cada 7 personagens nasce preso numa parede. Como reconhecer e o que fazer está no passo 3 de [O que você deve testar](#o-que-você-deve-testar).

## Critérios de aceitação

As provas automáticas rodam em todo `py scripts/dev.py verify` e na CI, menos as que precisam do servidor ou do cache de verdade: o quadro diz quais. Cada etiqueta `[0009-CA-xx]` marca um teste ligado ao critério; um teste com duas etiquetas conta nos dois. As sabotagens são as mudanças de propósito que fizeram os testes falhar antes do commit (P-0034), descritas no commit de cada tarefa.

| CA | Prova | Resultado |
|---|---|---|
| CA-01 | 20 testes com a etiqueta `[0009-CA-01]` em `scripts/checks/tests/test_dev.py` e 196 casos novos em `tests/hooks/guard-bash.tests.ps1`. 52 de 53 sabotagens vistas (T01, `0bccf22`) | passou |
| CA-02 | 4 testes com a etiqueta `[0009-CA-02]`: 3 em `test_dev.py` e 1 em `test_terms_check.py`. 15 sabotagens (T02, `0bbcaf7`) | passou |
| CA-03 | 2 testes com a etiqueta `[0009-CA-03]`: o `nexum_test_main_names_the_case_that_stopped` e o `nexum_test_main_names_the_case_that_crashed`. 8 sabotagens (T03, `0fccbd5`) | passou nos 3 sistemas |
| CA-04 | 5 testes com a etiqueta `[0009-CA-04]` em `muonline_tests`, nas duas janelas. 12 sabotagens (T06, `2d74210`) | passou |
| CA-05 | 20 testes com a etiqueta `[0009-CA-05]`: 12 em `muonline_tests`, 1 em `muonline_frame_allocation_tests` e 7 do programa inteiro. 18 sabotagens (T05, `07b9a31`) | passou |
| CA-06 | 5 testes com a etiqueta `[0009-CA-06]` em `muonline_tests` e 2 em `test_state_digest_values.py`. 35 sabotagens, entre elas um campo a mais em cada uma das 10 structs, recusado 10 de 10 vezes pelo MSVC e pelo Clang (T07, `9a0d9f6`) | passou, com uma ressalva: a recusa **no GCC não foi rodada**, porque este computador não o tem. Ela vem de uma regra da própria linguagem, e a CI prova que o código de hoje compila nele |
| CA-07 | verificação manual minha neste fechamento, em "As regras aplicadas (CA-07)", abaixo; 1 teste com a etiqueta `[0009-CA-07]` em `tests/hooks/test_claude_environment.py`; e a checagem `architecture`. 7 sabotagens (T04, `cb2dcc4`) | confirmado |
| CA-08 | 42 testes com a etiqueta `[0009-CA-08]`: 24 em `nexum_gridrpg_tests`, 4 em `nexum_gridrpg_allocation_tests`, 1 em `other_game_tests`, 12 em `muonline_tests` e 1 em `muonline_real_cache_tests`, a caminhada de Lorencia, que rodei neste fechamento com o seu cache. Sabotagens: 39 na T08 (`6f86e34`), 59 na T11 (`cd18cc9`), que cobrem também o CA-09 e o CA-11, e 18 na revisão (`c244996`) | passou; o do cache real passou no seu computador e é pulado no `verify` e na CI |
| CA-09 | 27 testes com a etiqueta `[0009-CA-09]`: 22 em `nexum_gridrpg_tests`, 2 em `nexum_gridrpg_allocation_tests` e 3 em `muonline_tests`. 48 sabotagens (T09, `b96ec38`) | passou |
| CA-10 | 58 testes com a etiqueta `[0009-CA-10]`: 30 em `nexum_gridrpg_tests`, 2 em `nexum_gridrpg_allocation_tests` e 26 em `muonline_tests`. Sabotagens: 64 na T10 (`4bdeb93`), 50 na T13 (`87928ac`), que cobrem também o CA-11 e o CA-12, 11 na T24 (`19539e1`) e 5 na revisão (`0d9ee10`) | passou |
| CA-11 | 18 testes com a etiqueta `[0009-CA-11]` em `muonline_tests`, com os vetores da central, byte a byte. 51 sabotagens (T12, `34cd990`), que cobrem também o CA-12 | passou |
| CA-12 | 29 testes com a etiqueta `[0009-CA-12]`: 22 em `muonline_tests`, 6 em `nexum_gridrpg_tests` e 1 em `nexum_gridrpg_allocation_tests`. 46 sabotagens (T15, `2cfde79`), que cobrem também o CA-13 | passou |
| CA-13 | 27 testes com a etiqueta `[0009-CA-13]`: 24 em `muonline_tests` e 3 do `MuClient`, com o `muclient_replays_the_reference_recording`, mais as 36 sementes do `muonline_recording`. Sabotagens: 51 na T14 (`a572141`) e 12 na T23 (`32c1bc2`) | passou nos 3 sistemas |
| CA-14 | 17 testes com a etiqueta `[0009-CA-14]` em `muonline_tests`, com cliques de mentira. 43 sabotagens (T18, `204b80d`). No ensaio deste fechamento, também quatro cliques na janela de verdade | passou |
| CA-15 | 36 testes com a etiqueta `[0009-CA-15]` em `muonline_tests`. Sabotagens: 39 na T16 (`39540c7`) e 32 na T17 (`1d80615`) | passou, com uma ressalva do seu teste: com outra pessoa andando pelo cliente do MuMain, a marca dela dá pulos ([TD-0085](../../docs/TECH_DEBT.md), para o M4, pela sua escolha). Com duas janelas do Nexum, você não viu pulos |
| CA-16 | 29 testes com a etiqueta `[0009-CA-16]`: 24 em `muonline_tests`, 1 em `nexum_gridrpg_tests` e 4 do `MuClient`, um deles no build de jogador. 35 sabotagens (T19, `7a8d9c4`) | passou |
| CA-17 | 5 testes com a etiqueta `[0009-CA-17]` em `muonline_frame_allocation_tests`: 1.000 quadros com o personagem e 205 pessoas andando, nas duas rodadas do Windows (Vulkan e Direct3D 12). 51 sabotagens (T20, `bc2fda7`) | passou |
| CA-18 | a cena `visual_proof_0009_map_tool` e 2 testes com a etiqueta `[0009-CA-18]` em `muonline_tests`. 23 de 24 sabotagens vistas; a outra não muda a imagem (T21, `fe29e2a`). Veja a [Prova visual](#prova-visual) | passou nos 3 sistemas |
| CA-19 | verificação manual minha, com o servidor no ar, em "A caminhada no servidor (CA-19)", abaixo: o `openmu_muclient_walks` e o aviso provocado; e 12 testes com a etiqueta `[0009-CA-19]` em `test_openmu_server_log.py`. 40 sabotagens (T22, `8bb688c`) | confirmado; o teste com o servidor é pulado no `verify` e na CI, e pulado não conta como passado |
| CA-20 | verificação manual minha na revisão, em "Os 30 minutos andando (CA-20)", abaixo | confirmado |
| CA-21 | verificação manual: as duas rodadas do `fuzz-hour`, em "A hora de fuzzing (CA-21)", abaixo | confirmado |
| CA-22 | verificação manual minha neste fechamento, em "Os documentos (CA-22)", abaixo | confirmado |

### As regras aplicadas (CA-07)

- **O `/fechar`:** o item "O que você deve testar" manda rodar antes cada passo, com o mesmo comando, copiar o que foi visto e dizer o que não deu para rodar. Este report é o primeiro feito com ele.
- **As áreas:** no `Games/MuOnline/areas.txt`, a linha da `MapTool` tem a `Session`, com o comentário de que ela só usa a época, e o `MapCapture.cpp` inclui direto o `Mu/Session/SessionEpoch.hpp`.

### A caminhada no servidor (CA-19)

Os cinco testes com a etiqueta `openmu` passaram na revisão, em 299 segundos, sem nenhum pulado, num OpenMU 0.10.1 recém-ligado, com o cache real e depois da última correção do programa.

**O aviso provocado,** na saída da T22 (`8bb688c`). Um programa só dos testes pediu um andar que começava a 6 células de onde o personagem estava, e o roteiro recusou o log, como devia:

```text
wrong-walk: asked for a walk from (151, 118), with the character at (145, 118)
server_log.py ended with 1, as expected:
the log of the server has 1 refused of 1 entries:
  2026-12-26 19:07:50.296 +00:00 [Warning] [MUnique.OpenMU.GameLogic.Player] Client reported a walk
  position "151, 118" which is 6.0 tiles away from the server position "145, 118", exceeding the
  allowed offset of 5.0. Keeping the server position.
```

**A caminhada certa,** na mesma saída, também depois de fechar no meio de um caminho e entrar de novo:

```text
the walk of the hero: cells walked: 67, requests sent: 8, confirmed: 8, shortened: 0, corrected: 0, unanswered: 0, still waiting: 0, corrections of the position: 0
the walk of the hero: cells walked: 37, requests sent: 5, confirmed: 5, shortened: 0, corrected: 0, unanswered: 0, still waiting: 0, corrections of the position: 0
the last session closed on the way to (177, 128): the server stopped at (180, 132)
server_log.py ended with 0, as expected:
the log of the server has nothing against the walk, in 0 entries
```

### Os 30 minutos andando (CA-20)

A medição que vale é a da revisão, com o programa do `0d9ee10`, o último commit que mudou o código dele. O servidor tinha acabado de ligar, e nenhum build rodava ao mesmo tempo. A volta passa por dentro e por fora da zona segura:

```powershell
.\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0 --world-seconds 1800 --walk 152,132 --walk 152,128 --walk 176,128 --walk 176,140 --walk 186,150 --walk 186,128 --record build\review-walk\thirty-minutes.mucap --server-version "OpenMU 0.10.1"
```

```text
client: the walk of the hero: cells walked: 4978, requests sent: 504, confirmed: 504, shortened: 0, corrected: 0, unanswered: 0, still waiting: 0, corrections of the position: 0
time: the whole run: 108054 frames, mean frame 16.7 ms, worst 1% of the reports from 17.2 to 33.7 ms, longest frame 61.7 ms, 0.00 ticks dropped
the log of the server has nothing against the walk, in 0 entries          (código 0)
```

- **O andar:** 4.978 células e 504 pedidos, todos confirmados. Nenhuma queda, nenhuma correção e nenhum pedido sem resposta.
- **O log do servidor:** nenhum aviso e nenhum erro.
- **Os tempos de quadro:** 16,7 ms de média, o esperado num monitor de 60 Hz, e nenhum tick perdido. O maior quadro levou 61,7 ms.
- **A conferência à parte:** um roteiro que lê a gravação só pelo formato do plano deu a mesma conta. São 504 ordens, com no máximo 13 passos, e 504 respostas, cada uma com a célula pedida, a mais lenta em 132 ms.

A primeira volta de 30 minutos, da T24, também passou, mas não é a que vale: o momento em que um clique sai mudou depois dela.

### A hora de fuzzing (CA-21)

Cada alvo roda 1 hora com o libFuzzer. A [rodada 52026395850](https://github.com/ecologycrw/nexum/actions/runs/52026395850), de 2026-12-26, testou o commit `3e89959`, no Linux com Clang e os sanitizers. O registro de cada job diz os segundos, as entradas testadas e a memória. Nenhum tem falha, e nenhum job foi cancelado nem repetido.

| Alvo | O que ele lê | Tempo | Entradas testadas | Memória (MB) |
|---|---|---|---|---|
| [`muonline_frame_reader`](https://github.com/ecologycrw/nexum/actions/runs/52026395850/job/160862994934) | o começo e o fim de cada mensagem do servidor | 3.601 s | 7.030.426 | 127 |
| [`muonline_cipher`](https://github.com/ecologycrw/nexum/actions/runs/52026395850/job/160862994972) | as mensagens cifradas | 3.601 s | 140.317.634 | 523 |
| [`muonline_extended_item`](https://github.com/ecologycrw/nexum/actions/runs/52026395850/job/160862994925) | os itens | 3.601 s | 155.494.034 | 458 |
| [`muonline_extended_appearance`](https://github.com/ecologycrw/nexum/actions/runs/52026395850/job/160862994979) | a aparência dos personagens | 3.601 s | 669.614.635 | 542 |
| [`muonline_dialect_packets`](https://github.com/ecologycrw/nexum/actions/runs/52026395850/job/160862994955) | cada mensagem do servidor, até a visão do mundo | 3.601 s | 10.365.457 | 186 |
| [`muonline_recording`](https://github.com/ecologycrw/nexum/actions/runs/52026395850/job/160862994975) | a gravação `.mucap`, com o replay inteiro | 3.601 s | 8.054.263 | 326 |
| [`nexum_core_parse_version`](https://github.com/ecologycrw/nexum/actions/runs/52026395850/job/160862994980) | o texto de uma versão | 3.601 s | 175.868.883 | 503 |
| [`nexum_platform_load_png`](https://github.com/ecologycrw/nexum/actions/runs/52026395850/job/160862994911) | as imagens PNG | 3.601 s | 83.413.920 | 482 |

- **O código é o que vale:** do `19539e1` (T24) ao `3e89959`, só mudaram dois documentos e o próprio pedido.
- **As entradas vão até 4.096 bytes,** o padrão do libFuzzer. A maior semente, a gravação de referência, tem 2.271.
- **Os outros 15 alvos ficaram fora,** com o motivo no [pedido](../../tests/fuzz/one-hour.txt): já tiveram a hora deles nas fatias 7 e 8, e o que leem não mudou desde então.
- **Na revisão, só o `muonline_recording` rodou de novo,** na [rodada 52054545638](https://github.com/ecologycrw/nexum/actions/runs/52054545638), sobre o `b1cf189`: ele reproduz as gravações com o andar, e a hora em que um clique sai mudou. Foram 3.601 segundos, com 7.180.577 entradas testadas e 325 MB, sem falha. É esta rodada que vale para ele. O que os outros sete rodam não mudou desde o `3e89959`.

### Os documentos (CA-22)

Conferidos na T26 contra o código e, neste fechamento, com um roteiro que procurou no código cada nome que a fatia escreveu nas páginas. Nenhum estava velho.

- **o [ADR 0055](../../docs/adr/0055-comandos-no-contrato-e-mucap-2.md) e o [ADR 0056](../../docs/adr/0056-andar-do-personagem.md),** com as linhas deles no [índice](../../docs/adr/README.md);
- **a [ARCHITECTURE](../../docs/ARCHITECTURE.md),** com a linha "Como é agora" na fatia 9, e a **[CONVENTIONS](../../docs/CONVENTIONS.md),** com a previsão como código de referência;
- **as páginas novas [Kit: Movement](../../docs/modules/kit-movement.md) e [MU: Rules](../../docs/modules/mu-rules.md),** e as que mudaram, entre elas [MU: Online](../../docs/modules/mu-online.md), [MU: Recording](../../docs/modules/mu-recording.md) e [MU: MapTool](../../docs/modules/mu-maptool.md);
- **o [guia de desenvolvimento](../../docs/setup/DEV.md),** o **[glossário](../../docs/GLOSSARY.md),** o **[TECH_DEBT](../../docs/TECH_DEBT.md),** sem nenhum item com o destino no M2, e as **[propostas](../../docs/PROPOSALS.md);**
- **o [ROADMAP](../../docs/ROADMAP.md),** que diz que o M2 está fechado. A fatia continua em "Agora": a `/retrospectiva` a passa para "Concluídas".

Alguns textos menores que a revisão achou ficaram na [P-0080](../../docs/PROPOSALS.md), para a retrospectiva.

### O `verify`

O `verify` inteiro passou na revisão, com o código do `c244996`. De lá para cá, só documentos mudaram. O deste fechamento roda depois da última linha deste report, e por isso a saída dele está na descrição do [PR #25](https://github.com/ecologycrw/nexum/pull/25), e não aqui.

| Passo | Resultado na revisão |
|---|---|
| Build e testes (MSVC) | 167 testes, nenhuma falha, 9 deles pulados |
| Build e testes com sanitizers | 168 testes, nenhuma falha, 9 deles pulados |
| Build de jogador e testes | 78 testes, nenhuma falha, 4 deles pulados |
| Análise estática | 504 arquivos, nenhum problema |
| Testes das checagens e dos hooks | OK: 397 e 34 em Python, e 324, 65 e 30 casos das três travas em PowerShell |

**Um teste pulado não conta como passado.** Os pulados são os que pedem o servidor, o cache de verdade, os arquivos do jogo ou a permissão de criar links, que a conta deste Windows não tem. Os cinco do servidor e o do cache passaram à parte, como diz o quadro dos critérios. O dos arquivos do jogo (`muimport_real_data_tests`) não foi rodado neste fechamento: a fatia não mudou o importador.

**A CI:** a [execução 52063766353](https://github.com/ecologycrw/nexum/actions/runs/52063766353), do commit `a8b3191`, tem todo o código da fatia e ficou verde nos 10 checks, nos 3 sistemas. O envio do fechamento pede todos de novo, e o resultado final é o que aparece no PR.

## Paridade

- **P0, protocolo:** o pedido de andar sai com os bytes exatos dos vetores da central (CA-11), e o OpenMU sem modificações aceitou os 504 pedidos dos 30 minutos sem corrigir nenhum (CA-20). **Resultado: passou.**
- **P1, comportamento:** o caminho é o do original nos três pedidos das capturas e na caminhada de 39 células de Lorencia, medida ao vivo pela central (CA-08), e cada passo termina no tick calculado (CA-09). **Resultado: passou,** com três diferenças de propósito, que estão no [ADR 0056](../../docs/adr/0056-andar-do-personagem.md): o personagem continua sozinho até onde você clicou, o caminho usa a regra do servidor, e ele só anda o que foi pedido.

## Prova visual

A ferramenta do mapa é uma tela de depuração, sem imagem do original para comparar. A cena é a `visual_proof_0009_map_tool`, em 1280 × 768: o mapa próprio da fatia 8, agora com o personagem e um monstro andando.

- **A aprovação:** você aprovou a imagem na T21 ("A: como está (Recomendado)") e a copiou. É a [`0009-map-tool.png`](https://github.com/ecologycrw/nexum/blob/fe29e2aeab551ff5739154a566f49c28ace76bf3/tests/visual/approved/0009-map-tool.png), de SHA-256 `2afb3dba…531355b7`.
- **Os números:** gerada de novo neste fechamento, a imagem saiu igual à aprovada, byte a byte. A tolerância é de 1 nível por canal, sem nenhum pixel acima, e a CI a aceitou no Linux, no Windows e no macOS.
- **O que eu vi agora, na imagem aberta:** o personagem na metade do passo, com o caminho pela zona segura, em volta da água, até a cruz; o monstro que anda entre duas células, com o traço para onde vai; as sete cores do mapa, o "F" de pé, os cinco painéis e os textos inteiros.
- **A fluidez,** no seu computador: 16,7 ms de média nos 30 minutos.

**O que ficou ruim:**

- o personagem cobre metade da moldura da célula escolhida, e o traço dele se confunde com o começo do caminho, da mesma cor;
- na cena, o caminho só passa por duas cores, porque o servidor não deixa andar nas outras. Em imagens de rascunho, ele se lê sobre as sete;
- as linhas da grade continuam fracas sobre o roxo.

As cenas aprovadas das outras fatias não mudaram.

## Sala limpa

A fatia implementa comportamento do MU nos números, na busca e na ordem de andar (T11), no pacote e nas direções (T12), na resposta do servidor (T13, T22, T24 e a correção `0d9ee10` da revisão) e no andar dos outros (T16). A checklist foi conferida para essas tarefas, contra o plano, os commits e a comparação com a `main`. Os revisores compararam cada número com a central. As peças do Kit (T08, T09 e T10) recebem tudo do jogo, e o formato da gravação (T14 e T15) é do Nexum.

- [x] Escrito a partir de specs e achados da central, listados no [plano](plan.md#fontes-da-central-usadas), e não do código do MuMain. A busca, as direções e o pacote vêm da `protocolo-106-3-m2.md` (§8, §8.1 e §8.2) e dos achados dela; o ritmo, da spec de referência (I.13.8).
- [x] Nenhum código do MuMain aberto durante a escrita. O hook `guard-central` bloqueia a pasta `Client/` da central.
- [x] Nenhum nome de variável, comentário ou estrutura copiado do MuMain. Os revisores não acharam nada que pareça vir dele.
- [x] Constantes numéricas com a fonte citada numa spec: os custos 5 e 7, os limites de 500 e 50 células, os 13 passos, a ordem das vizinhas e o ritmo 12 estão nos quadros do plano e no `WalkNumbers.hpp`, com a fonte. São do Nexum, e estão escritos como tal, os 10 segundos de espera, o limite de 4 pedidos sem resposta, os 32 passos do andar dos outros e a espera da metade do passo.
- [x] Código ou XML do OpenMU com o aviso da licença MIT: o pacote de andar é gerado dos XML dele, que estão em `third_party/openmu` com a licença desde a fatia 1. Do código dele, só foram lidas as regras do servidor, citadas no plano; nenhum trecho foi copiado.
- [x] Nenhum asset do MuMain no commit. Os arquivos novos que não são texto são a imagem da cena de prova, de conteúdo próprio, as sementes e a gravação de referência, feita com o OpenMU local. O caminho da sua pasta não está em nenhum arquivo do projeto.
- [x] Lacunas levadas à central antes de implementar: não houve nenhuma. O plano foi aprovado sem pergunta aberta, e o que o servidor de verdade mostrou depois (T22, T24 e a revisão) está nas fontes já listadas.

**A linha vermelha (INV-03):** a busca, os passos e a previsão ficam no Kit e não sabem o que é MU. O "outro jogo" dos testes usa a mesma busca com outros custos, outra ordem e outra regra.

## O que você deve testar

No Windows, com um terminal do PowerShell aberto na pasta do Nexum, na branch `fatia/0009-andar`. Leva cerca de 15 minutos. Este passo a passo vale no lugar do da spec. Eu rodei os passos 1 a 4 neste fechamento, com os mesmos comandos; o que ficou de fora está em "O ensaio do seu teste", no fim desta seção. As mensagens do terminal são em inglês.

1. **Compile o programa.** Leva cerca de meio minuto, porque ele já está compilado. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

   - **Se aparecer `FAILED`:** feche qualquer janela do `MuClient` aberta e rode de novo. Se repetir, me mande as últimas linhas.

2. **Ligue o servidor de teste.** Abra antes o Docker Desktop e espere ele dizer que está pronto. A imagem já está no seu computador, então nada é baixado:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml up -d
   ```

   No fim, aparece `Container nexum-openmu-test Started`. Espere uns 20 segundos antes do passo 3.

   - **Se disser `failed to connect to the docker API`:** o Docker Desktop ainda não abriu. Espere e rode de novo.
   - **Se disser que uma porta já está em uso:** o servidor do laboratório da central deve estar ligado. Desligue-o e rode de novo.

3. **Entre no mundo com o mapa aberto, gravando a sessão.** Quando o terminal pedir `Password of the account test0:`, digite `test0` (nada aparece enquanto você digita) e tecle Enter:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0 --record build\andar.mucap
   ```

   O mapa de Lorencia abre sozinho, com o seu personagem no meio (a marca amarela). O verde é a zona segura, e o vermelho é parede. "Em volta", à direita, diz "Sessão: no mundo".

   - **Ande:** clique com o **botão direito** numa célula verde. O personagem começa a andar na hora, passo a passo, com uma linha amarela no caminho que falta e uma cruz no destino. "Em volta" diz "Seu personagem, indo à (141, 131):", com a célula em que você clicou.
   - **Dê a volta numa parede:** no meio da praça há um quadrado vermelho de 4 por 4 células, a estátua. Clique do outro lado dela: o caminho contorna o quadrado.
   - **Clique em cima da parede:** ele vai até a beirada e para ali.
   - **Mude de ideia:** clique longe e, no meio do caminho, clique em outro lugar. A cruz muda na hora, e ele vira no fim do passo em que está.
   - **O que o botão esquerdo fazia continua igual:** um clique escolhe a célula, arrastar move o mapa, e a roda aproxima.
   - **Nenhuma correção deve aparecer.** Se o servidor corrigir o personagem, o painel "Mapa" diz, em cima, "O servidor corrigiu a posição do personagem 1 vez.". Isso ainda pode acontecer com um clique no meio do caminho, se houver uma pausa de mais de um passo (cerca de meio segundo) entre o seu computador e o servidor: é um limite conhecido, que fica para o M4 ([TD-0084](../../docs/TECH_DEBT.md)). Se for uma vez só, siga em frente e me conte. Se for mais de uma, me conte também o que você estava fazendo.
   - **Ver outra pessoa andando (opcional):** deixe a janela aberta e abra um segundo terminal na mesma pasta, com a senha `test1`:

     ```powershell
     .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test1
     ```

     Clique perto do outro personagem, com o botão direito, e olhe a primeira janela: a marca azul-clara do `test1Dk` anda célula a célula, com o traço para onde vai. Feche a segunda janela com `Esc`: a marca some da primeira. **Com o cliente do MuMain na conta `test1`,** a marca dá pulos quando ele começa a andar ou vira. É conhecido e fica para o M4, pela sua escolha ([TD-0085](../../docs/TECH_DEBT.md)): a célula final fica certa.
   - **Feche com `Esc`.** Quase no fim, o terminal diz `the walk of the hero:`, com o mesmo número em `requests sent` e em `confirmed`, e 0 em `corrected`. A última linha é `wrote the recording to build\andar.mucap`.

   **Se o personagem nascer preso** (cerca de 1 em cada 7 vezes, só na primeira entrada depois de o servidor ligar):

   - **o que você vê:** ele anda até onde você clicou e, uns 10 segundos depois do clique, volta de uma vez para onde nasceu. O painel "Mapa" diz "O servidor não respondeu a 1 pedido de andar.";
   - **no terminal:** logo depois da entrada, sai uma linha com `ignored a packet the client does not know, C3 1C`; e, na volta, `the server did not answer a walk in time`;
   - **o que fazer:** feche com `Esc`, desligue o servidor com o comando do passo 4, ligue de novo com o do passo 2 e entre outra vez. Não é um defeito do andar e não estraga nada. O conserto é do M4, pela sua escolha ([P-0079](../../docs/PROPOSALS.md)).

   **Se "Em volta" disser "Sessão: falhou":** a senha saiu errada ou o servidor ainda não estava pronto. Feche, espere uns segundos e rode de novo.

4. **Desligue o servidor e veja a mesma caminhada de novo, sem ele.** Primeiro:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml down
   ```

   No fim, a rede `nexum-openmu-test_default` aparece como `Removed`. Depois:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --replay build\andar.mucap
   ```

   - O personagem repete as suas caminhadas, no mesmo tempo que a sessão durou, com o caminho e sem a cruz: a gravação guarda os pedidos, e não o clique.
   - Clique com o botão direito: nada anda, e o painel "Mapa" diz "O personagem não anda com o clique num replay: ele repete a gravação.".
   - **Espere "Em volta" dizer "Sessão: terminou"** e só então feche com `Esc`. O terminal mostra `every tick and checkpoint matched`: a gravação foi reproduzida igual.
   - **Se você fechar antes do fim,** o terminal diz `the replay stopped before the end of the recording`. Não é um defeito: rode de novo e espere.
   - **As gravações de antes desta fatia,** como a `build\mapa.mucap` do seu último teste, não abrem mais. O terminal diz que ela é da versão 1 e manda gravar de novo (`so record the session again`), como você escolheu na decisão 5.

5. **No [PR #25](https://github.com/ecologycrw/nexum/pull/25),** confira que os 10 checks estão verdes. Abra o check `pr-summary` e, nele, a página "Summary" da execução, com o "Resumo de segurança do PR". Eu gerei o mesmo resumo aqui, e ele diz:

   - **"Travas alteradas (19)".** A spec prometia só as da decisão 9 e o ROADMAP. São essas e mais três, cada uma com o seu "sim" à parte: o `CMakePresets.json` (o limite de tempo de um teste), o `docs/VISUAL.md` (duas frases sobre a imagem nova) e o `.github/workflows/ci.yml` (uma frase de um comentário). O quadro completo está em "Travas alteradas e testes removidos", abaixo;
   - **"Testes removidos: 2" e um aviso de atenção.** Nenhum teste saiu. Dois testes ganharam a etiqueta desta fatia no nome, e o resumo conta um nome trocado como um teste que saiu e outro que entrou;
   - **"Linhas removidas dos testes em PowerShell: 1" e outro aviso.** É a linha que soma o total de casos da guarda do terminal, trocada para contar também os casos novos. Nenhum caso saiu;
   - **nenhum `NOLINT` novo,** e 463 testes adicionados;
   - **depois da retrospectiva,** o número das travas pode subir: a checagem que passa a recusar o M2 como destino, que você já autorizou na decisão 9, só entra nela;
   - **se um check estiver vermelho ou cancelado,** me avise: às vezes o GitHub não tem máquina do macOS, e basta pedir de novo.

6. **A hora de fuzzing não aparece nos checks do PR,** porque rodou em outros commits. A spec dizia o contrário. Abra as duas rodadas: a [primeira](https://github.com/ecologycrw/nexum/actions/runs/52026395850), com os 8 alvos, e a [segunda](https://github.com/ecologycrw/nexum/actions/runs/52054545638), com o que rodou de novo depois da revisão. As duas estão verdes.

**Os 30 minutos andando, se quiser repetir (opcional):** com o servidor recém-ligado, rode o comando de "Os 30 minutos andando (CA-20)", trocando o fim por `--record build\trinta-minutos.mucap`. O programa anda e fecha sozinho. Neste fechamento eu não os repeti: o código é o mesmo da medição.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela dos mapas reais. Basta contar o que viu, principalmente se algo saiu diferente. O PR fica em rascunho até a `/retrospectiva`, e o merge só vem depois dela.

**O resultado (2026-12-27):** você fez o passo a passo sobre o `3015222` e escreveu: "Pronto, já fiz todos os testes que você pediu no report. Todos funcionaram corretamente." O que os seus terminais mostram:

- **a `test0Dk`, com 31 minutos no mundo:** 259 células e 60 pedidos, todos confirmados, nenhuma correção;
- **a `test1Dk`, numa segunda janela do Nexum:** 124 células e 34 pedidos, todos confirmados, nenhuma correção;
- **o replay da sessão inteira:** `every tick and checkpoint matched`, com 648 mensagens, 60 comandos, 503 ticks e 91 pontos de controle;
- **os pulos da marca do outro jogador, com o cliente do MuMain:** foi o que você achou de diferente, e ficou para o M4, pela sua escolha. Medidos na sua gravação, eles têm em geral 1 célula, e no máximo 1,6 ([TD-0085](../../docs/TECH_DEBT.md));
- **a CI do `3015222`:** 8 checks verdes. Os 2 do macOS foram cancelados na fila, sem rodar nenhum passo, porque o GitHub não tinha máquina.

### O ensaio do seu teste

Rodei em 2026-12-27, com o servidor recém-ligado e a arrumação das janelas numa pasta separada (`--user-folder`), para não mexer na sua. A senha entrou por um `|`, e não digitada.

- **O que foi visto:** quatro cliques com o botão direito na janela de verdade (o outro lado da estátua, em cima dela, longe, e um no meio desse caminho), com fotos da janela em cada um. O personagem fez o que o passo 3 diz. A sessão durou 116 segundos:

  ```text
  client: the walk of the hero: cells walked: 22, requests sent: 4, confirmed: 4, shortened: 0, corrected: 0, unanswered: 0, still waiting: 0, corrections of the position: 0
  time: the whole run: 7086 frames, mean frame 16.7 ms, worst 1% of the reports from 17.5 to 23.3 ms, longest frame 82.5 ms, 0.00 ticks dropped
  client: wrote the recording to build\andar.mucap: 38 messages, 4 commands, 22 ticks and 9 checkpoints
  the log of the server has nothing against the walk, in 0 entries          (código 0)
  ```

- **A outra pessoa:** a segunda janela andou 14 segundos com o `--walk`, e não com cliques, e a primeira mostrou a marca dela no meio dos passos.
- **O replay:** foi até o fim com o código 0 e a mesma linha do andar. Antes, fechei outro 1 segundo cedo demais, e ele disse que parou antes do fim, como o passo 4 avisa.
- **Como os cliques foram feitos:** um roteiro os mandou direto para a janela, sem usar o seu mouse. O primeiro que tentei não chegou a ela e não contou.

**O que não deu para rodar:**

- **o clique com a sua mão e o que o seu olho acha do movimento:** é a parte que só você pode dizer;
- **o personagem que nasce preso:** no ensaio, ele nasceu solto. A descrição vem do que foi visto na T23 e na T24, e a frase do painel "Mapa", do código;
- **a correção com uma pausa na rede:** não aconteceu. A frase do painel também vem do código;
- **o cliente do MuMain:** a primeira versão deste passo a passo dizia que a marca dele andaria igual, sem eu ter testado. Você testou e viu os pulos, que não aparecem com duas janelas do Nexum;
- **o passo 5,** na página do GitHub: o envio do fechamento ainda não existia. O resumo foi gerado aqui, com o mesmo programa que a CI usa.

## Desvios do plano

O `plan.md` foi corrigido no commit de cada tarefa (P-0058), então ele já diz o que vale. Os desvios que mudam algo que você vê ou que esperava:

- **Os cliques esperam mais do que o plano previa.** O servidor de verdade mostrou três casos em que ele corrigia o personagem, ou desfazia um pedido, e cada um ganhou uma espera curta:
  - a primeira ordem depois da entrada espera o servidor mostrar o personagem no mapa (T22);
  - depois de uma resposta atrasada, ou que ainda não chegou, quem está parado espera o servidor (T24 e revisão);
  - um clique no meio do caminho sai na segunda metade do passo (revisão). Você não nota, porque o personagem só vira no fim do passo de qualquer jeito.
- **Um limite que ficou:** um clique no meio do caminho com o servidor atrasado ainda pode ser corrigido ([TD-0084](../../docs/TECH_DEBT.md), T24).
- **Os outros passam por cima das pessoas** quando não há outro caminho e vão direto ao destino num caminho de mais de 32 passos (T16).
- **O painel "Mapa" só diz por que o personagem não anda depois de um clique,** a marca dele não é um destino, e num replay não há a cruz (T18).
- **Na volta do `--walk`,** um clique seu é só um desvio, e cada ponto a que ele não chega é avisado uma vez (T19).
- **A cena de prova usa o cliente online de verdade,** e não só uma visão montada à mão (T21).
- **Duas travas a mais que as da decisão 9:** o `CMakePresets.json` (T16) e o `ci.yml` (T26), além do `docs/VISUAL.md` (T21), cada uma com o seu "sim".
- **O passo a passo da spec mudou em quatro pontos:** o personagem que nasce preso, a lista das travas, a hora de fuzzing fora dos checks do PR e a segunda janela do próprio Nexum para ver outra pessoa andando.

Os outros são detalhes da implementação, como um cabeçalho comum das células (T08), a memória e os programas dos testes (T03, T05, T06, T07 e T20) e o que acontece quando o espaço da gravação enche (T14). Todos estão no [plano](plan.md) e no commit da tarefa.

## Revisão

A revisão independente rodou em 2026-12-26 e 27, sobre o `a6d7fc8`: **nenhum achado crítico, 5 importantes e 24 menores, todos procedentes.** Os cinco importantes estão corrigidos: `0d9ee10` (I-3 e I-5), `8cf3ba6` (I-4) e `c244996` (I-1 e I-2). Os menores que nenhuma correção tocou são a [P-0080](../../docs/PROPOSALS.md), para a retrospectiva.

**Como a leitura foi dividida.** Eram 249 arquivos e 20.873 linhas novas, então cinco revisores (`revisor`), com contexto limpo e a lista obrigatória inteira, leram ao mesmo tempo partes que não se misturam: 1, o Kit e o "outro jogo" (28 arquivos); 2, as regras do MU, o mundo, o pacote e o cliente online (46); 3, a gravação, o replay, a impressão do estado e o fim da sessão (64); 4, a ferramenta do mapa, as opções e a cena de prova (60); e 5, os roteiros, as checagens, as travas, os testes de integração, os tempos de quadro e os documentos gerais (51). Antes, o `verify` inteiro passou na sessão da revisão. Depois, o `git status` e o `git log` mostraram que nada mudou.

| Achado | Gravidade | O que era | O que foi feito |
|---|---|---|---|
| I-1 (1) | importante | o teste do "outro jogo" diz que os custos dele escolhem o caminho, mas o caminho era o mesmo com os custos do MU | corrigido: no jogo dele, a diagonal custa mais que dois passos retos, e, num mapa novo, os custos do MU dão outro caminho (trava `tests/architecture/OtherGame/`, da decisão 9) |
| I-2 (1) | importante | os testes da busca no Kit usavam os números do MU, o que a regra dos números proíbe também nos testes; um custo do MU fixo dentro do Kit passaria em tudo | corrigido: os testes têm números próprios, e cada regra e cada número da busca tem um mapa em que o caminho muda sem ele. Os exemplos do plano já estavam nos testes do módulo MU. 18 de 18 sabotagens vistas |
| I-3 (2) | importante | um clique com o personagem parado, antes de a resposta atrasada chegar, saía na hora, e o servidor o corrigia, como no ensaio da T24 | corrigido: quem está parado espera também a resposta que não chegou. O clique não se perde. Um subcaso da T24 dizia o contrário e mudou |
| I-4 (5) | importante | as etiquetas do CA-03 estavam onde a checagem `docs` não liga ao teste, e ela recusaria a fatia no `/fechar` | corrigido: os dois testes estão num arquivo próprio, com o nome por extenso e a etiqueta de cada um. A checagem, perguntada como se a fatia estivesse fechada, não acha mais nada |
| I-5 (5) | importante | o clique no meio do caminho nunca tinha sido provado contra as regras do servidor, e o plano dizia "nenhum aviso" | era um defeito de verdade, mostrado no OpenMU 0.10.1: dois cliques no mesmo passo, um no começo e outro no fim, davam 22 correções em 404 pedidos. Corrigido: o pedido sai na segunda metade do passo, sem o jogador notar. Com a correção, nenhuma em 411, e nenhuma em 783 cliques sorteados |
| M-1 (1) | menor | "a conta é o pior caso" não é exato: o servidor pode levar até um passo a mais, dentro da tolerância | o servidor de teste agora tem essa espera (`0d9ee10`); a frase, na P-0080 |
| M-2 (1) | menor | a conta do passo entre duas células tem três cópias | P-0080 |
| M-3 (1) | menor | uma linha do `PredictedWalkTest.cpp` não confere nada | P-0080 |
| M-4 (1) | menor | falta o CA-12 num comentário do `CMakeLists.txt` dos testes do Kit | P-0080 |
| M-5 (3) | menor | a mensagem do ponto de controle depois de um tick sem eventos não cita os comandos | P-0080 |
| M-6 (3) | menor | o comentário das sementes diz só os testes das janelas | P-0080 |
| M-7 (3) | menor | o README da gravação de referência não cita um dos testes que a usam | P-0080 |
| M-8 (3) | menor | o TD-0039 usa uma medida de antes do andar | P-0080 |
| M-9 (2) | menor | o ADR 0056 dizia que nenhum trecho depende da tolerância do servidor, e não diz que a correção não desliza | a frase está corrigida (`0d9ee10`); o deslizar, na P-0080 |
| M-10 (2) | menor | um comentário do `OnlineWalkTest.cpp` fala em duas partes do tick, e são três | P-0080 |
| M-11 (2) | menor | o TD-0027 não cita os 10 segundos de espera do andar | P-0080 |
| M-12 (2) | menor | o `OnlineClient` acumula responsabilidades | P-0080, antes do ataque |
| M-13 (2 e 4) | menor | o texto "(x, y)" de uma célula tem cinco cópias | P-0080, junto da P-0066 |
| M-14 (2) | menor | a página das regras dizia que o primeiro pedido "só" espera com 4 sem resposta, e um comentário tem 174 colunas | a página está corrigida (`0d9ee10`); o comentário, na P-0080 |
| M-15 (4) | menor | o painel Mapa pode dar o motivo errado depois de uma releitura do mapa que falha | P-0080 |
| M-16 (4) | menor | três testes de ausência não mostram antes a presença (P-0069) | P-0080 |
| M-17 (4) | menor | a etiqueta do CA-12 está num caso que prova a célula de fora do mapa | P-0080 |
| M-18 (4) | menor | a checagem `docs` não lê a etiqueta da cena de prova, num `CMakeLists.txt` | P-0080 (trava) |
| M-19 (5) | menor | a guarda não vê um comando dentro de outro, e recusa o `ctest` do profiler | P-0080 (trava) |
| M-20 (5) | menor | duas partes do `dev.py one` não têm teste | P-0080 (trava) |
| M-21 (5) | menor | o `Builder.one` do `dev.py` é uma função longa | P-0080 (trava) |
| M-22 (5) | menor | o guia não avisa que a caminhada com o servidor pode falhar num servidor recém-ligado (P-0079) | P-0080 |
| M-23 (5) | menor | a coluna 169, o fim da zona segura, não tem a fonte no roteiro | P-0080 |
| M-24 (5) | menor | a ARCHITECTURE atribui a entrega da grade à volta do `--walk`, e o STATUS conta três paradas da fatia, e foram quatro | P-0080 |

**O que os revisores conferiram sem achar nada:**

- **as invariantes:** nenhuma violada no código do produto, nas cinco partes;
- **a sala limpa:** os números da busca, os 13 passos, o ritmo, as direções e os bytes do pedido batem com a central, um a um; cada exemplo do plano virou teste; nada parece vir do MuMain;
- **os dados de fora:** as 36 sementes e a gravação de referência, lidas por um leitor feito só do plano, têm o conteúdo e o defeito que o nome diz; cada recusa tem o motivo exato;
- **a memória, o tempo e o desenho:** nenhuma referência solta, contas inteiras e por tick, nenhuma alocação no quadro, e o desenho só lê;
- **as portas:** nada fecha a visão de destino, e o ritmo entra a cada tick;
- **a prova visual:** a imagem mostra o que a spec pede, e nada cai no que reprova uma imagem. Os lugares de quem anda foram refeitos à mão.

**O que a sessão da revisão conferiu à parte:**

- **os testes antigos da T24 (`19539e1`):** os dez casos mudaram pelo motivo do commit. Cada um dava a resposta no fim do caminho e esperava o pedido seguinte no mesmo tick, e os números novos saem da conta do servidor (12 passos retos são 100 ticks). Nenhum perdeu uma conferência, e dois ganharam mais atrasos;
- **a checagem que a T23 alargou (`32c1bc2`):** o replay parado depois de 2 quadros aceita 0 ou 1 comando, porque o primeiro sai aos 0,15 s. O que o teste prova (o código de erro, o aviso e nenhum ponto de controle) continua igual;
- **a fatia inteira:** dos 1.562 casos da `main`, nenhum saiu. Dois do `StateDigestTest.cpp` ganharam uma etiqueta no nome, e por isso o resumo de segurança do PR vai dizer "2 testes removidos";
- **as travas:** o resumo de segurança lista 19 arquivos. São os da decisão 9, o ROADMAP (passo 5 do teste do dono) e os três com o "sim" à parte, em "Decisões do dono": o `CMakePresets.json`, o `docs/VISUAL.md` e o `ci.yml`;
- **a caminhada de Lorencia (CA-08):** passou de novo com o cache real do dono, que o `verify` pula;
- **a cena de prova:** a captura daquele dia é igual à imagem aprovada, byte a byte;
- **treze casos antigos mudaram com a I-3 e a I-5:** esperavam o pedido de um clique no tick seguinte, e agora o esperam no tick da metade do passo, calculado pelo tamanho dele. Nenhum saiu;
- **os 30 minutos no OpenMU de verdade,** de novo desde o começo, com o programa do `0d9ee10`: estão em "Os 30 minutos andando (CA-20)", acima;
- **os cinco testes com o servidor de verdade** (etiqueta `openmu`), de novo depois da última correção, num servidor recém-ligado e com o cache real: passaram em 299 s, sem nenhum pulado;
- **o Linux e o macOS:** a CI do `b1cf189` recusou o teste novo da I-3, por uma regra dos compiladores de lá que o do Windows não cobra. Só o teste mudou, no `f3d72d7`;
- **o `verify` depois da última correção,** na mesma sessão: passou inteiro, com o código do `c244996`. São 167 testes no build comum, 168 com os sanitizers e 78 no de jogador, sem nenhuma falha; deles, 9, 9 e 4 foram pulados, e pulado não conta como passado. A análise leu 504 arquivos (236 de código e 268 de testes). Passaram também os 397 e os 34 testes em Python das checagens e dos hooks, e os 324, 65 e 30 das três travas em PowerShell. As etapas levaram 16,4 s, 258,3 s, 623,0 s, 94,6 s, 519,2 s, 25,4 s e 87,4 s.

## Travas alteradas e testes removidos

**Travas alteradas.** Pela comparação do `git diff --name-only main...HEAD` com a lista de travas do `AGENTS.md`, mudaram 17 arquivos até o fechamento. O resumo de segurança do PR lista também os 2 documentos que pedem a sua aprovação, o que dá 19. A retrospectiva acrescentou 2, na última linha do quadro, e o resumo passa a dizer 21:

| Trava | O que mudou | Aprovação do dono |
|---|---|---|
| `scripts/dev.py` e o teste `scripts/checks/tests/test_dev.py` | o comando `one` (T01, `0bccf22`, P-0072) e o aviso do parâmetro com o nome de um campo na análise (T02, `0bbcaf7`, P-0062) | decisão 9 da spec |
| `scripts/checks/nexum_checks/terms_check.py` e o teste `test_terms_check.py` | a `terms` pergunta pela exceção antes de recusar a repetição (T02, `0bbcaf7`, P-0065) | decisão 9 |
| `scripts/checks/tests/test_state_digest_values.py` e `test_openmu_server_log.py` (novos) | só testes: os dos valores fixos da impressão do estado (T07, `9a0d9f6`) e os do roteiro que lê o log do servidor (T22, `8bb688c`) | decisão 9 |
| `.claude/hooks/guard-bash.ps1` e o teste `tests/hooks/guard-bash.tests.ps1` | a guarda recusa o `cmake --build`, o `ctest` e um programa de teste chamados direto, e diz o comando certo (T01, `0bccf22`, P-0072) | decisão 9 |
| `.claude/skills/fechar/SKILL.md` e o teste `tests/hooks/test_claude_environment.py` | o passo a passo do dono rodado antes (T04, `cb2dcc4`, P-0070) | decisão 9 |
| `tests/architecture/OtherGame/` (`OtherGame.hpp`, `OtherGame.cpp` e `OtherGameTest.cpp`) | a busca de caminho com os números do "outro jogo" (T08, `6f86e34`) e custos que mostram a diferença (revisão, `c244996`) | decisão 9; na revisão, confirmada também na edição |
| `tests/visual/approved/` (a `0009-map-tool.png` entra, e a `0008-map-tool.png` sai) | a imagem da cena de prova (T21, `fe29e2a`). Só você copiou uma e apagou a outra | decisão 9; "A: como está (Recomendado)" e "Já copiei" |
| `CMakePresets.json` | o limite de cada teste, de 300 para 600 s, só no build do Windows com os sanitizers (T16, `39540c7`) | "A. Subir para 600 s (Recomendado)" |
| `.github/workflows/ci.yml` | uma frase de um comentário; nada do que a CI roda mudou (T26, `a6d7fc8`) | "Pode corrigir" |
| a checagem `docs`, o `docs_check.py` e o `test_docs_check.py`, na mesma pasta da `terms` (na retrospectiva) | com o M2 fechado, um item provisório não pode mais ter o M2 como destino (P-0042) | decisão 9; confirmada na retrospectiva, "Sim, os dois (Recomendado)" |

**Os documentos do dono** que o resumo também lista:

- o `docs/VISUAL.md`: duas frases sobre a imagem nova (T21, `fe29e2a`), com o seu "Sim, pode mudar (Recomendado)";
- o `docs/ROADMAP.md`: a fatia 9 em "Agora", junto com a spec aprovada, e o M2 fechado (T26, `f7f0934`), que o CA-22 pede; e, na retrospectiva, a fatia 9 em "Concluídas", a fatia 10 como a próxima e o que o M3 precisa investigar antes, com o seu "Sim, os dois (Recomendado)".

O `AGENTS.md`, o `CLAUDE.md`, os hooks do Git, o `cmake/`, o `vcpkg.json` e a `docs/referencia/` não mudaram. Não há nenhum `NOLINT` novo.

**Testes removidos:** nenhum. Dos 1.562 casos da `main`, nenhum saiu, e nenhum arquivo de teste foi apagado. O resumo de segurança conta 463 adicionados e **2 removidos**, porque dois casos do `StateDigestTest.cpp` ganharam a etiqueta `[0009-CA-06]` no nome, ao lado da antiga. A linha removida dos testes em PowerShell é a que soma o total de casos, trocada para contar os novos.

**Testes que mudaram,** com o motivo:

- **Na `main`, porque a regra que eles conferem mudou com a spec:**
  - os da gravação (`RecordingTest.cpp`, `RecorderTest.cpp`, `ReplayServerTest.cpp` e o alvo de fuzzing) passaram para a versão 2, com a contagem dos comandos. As 23 sementes antigas foram refeitas na versão nova, e entraram 13, uma delas da versão 1, que precisa ser recusada (T14, `a572141`);
  - os números da gravação de referência, que é nova (`ReplayServerTest.cpp`, `AroundPanelTest.cpp` e os testes do `MuClient`, T23, `32c1bc2`).
- **Uma conferência ficou mais larga:** o replay parado depois de 2 quadros aceita 0 ou 1 comando, porque a gravação nova tem o primeiro aos 0,15 segundo (T23, `32c1bc2`). O que o teste prova, o código de erro, o aviso e nenhum ponto de controle, continua igual.
- **Dentro da fatia, por uma correção no andar.** Nenhum saiu:
  - na T22 (`8bb688c`), os testes que davam uma ordem agora mostram antes o personagem no mapa, como o servidor faz;
  - na T24 (`19539e1`), dez casos davam a resposta no fim do caminho e esperavam o pedido seguinte no mesmo tick, o que o servidor de verdade corrige. A revisão os conferiu um a um: nenhum perdeu uma conferência;
  - na revisão (`0d9ee10`), treze casos esperavam o pedido de um clique no tick seguinte e agora o esperam na metade do passo, e um subcaso da T24 dizia o contrário do achado I-3.
- **Dentro da fatia, por um achado da revisão:** os da busca no Kit usam números próprios, e não os do MU (`c244996`). Os casos são os mesmos, e o dos mapas desenhados ganhou um mapa para cada regra e cada número.
- **Mais rígido:** o `[0008-CA-17]` da captura aceitava de 4 a 14 células com outra cor e agora diz quais são (T21, `fe29e2a`).
- **Sem mudar o que conferem,** porque a peça mudou de lugar ou de nome: o parâmetro do `TextInputTest.cpp` (T02) e ajudantes que os testes da ferramenta do mapa passaram a dividir.

## Itens provisórios

**Criados** em [TECH_DEBT.md](../../docs/TECH_DEBT.md), cada um com o destino:

| Item | O que é | Destino |
|---|---|---|
| TD-0080 | todos andam no ritmo básico; quem tem botas +5, asas, montaria ou uma classe que corre anda mais rápido no servidor do que na tela (T11) | M4 |
| TD-0081 | todo objeto na visão conta como obstáculo, também os mortos e as armadilhas (T13) | M4 |
| TD-0082 | a morte e o renascer não são traduzidos: quem morre só anda entrando de novo (T13) | M5 |
| TD-0083 | segurar o botão, a curva suave, parar no meio e virar sem andar não existem (T18) | M4 |
| TD-0084 | um clique no meio do caminho não espera um servidor atrasado, que pode corrigi-lo (T24 e revisão) | M4 |
| TD-0085 | os outros vão na hora para a célula que o servidor diz, sem deslizar, e a marca deles pode dar pulos (seu teste) | M4 |

**Resolvidos:**

- **o TD-0026,** a hora de fuzzing dos 8 alvos, pela T25 e pela revisão;
- **o TD-0038,** os comandos do jogador na gravação, pelo `.mucap` versão 2 (T14 e T15);
- **o TD-0074,** os outros andando passo a passo, pela T16 e pela T17.

**Mudaram de destino,** com o seu "sim" na spec: o TD-0072 (a rodada de fuzzing de toda noite), do M2 para o M7 (decisão 7), e o TD-0009 (a conta de máquina), do M2 para o M3 (decisão 8).

**Mudaram só o texto,** com o mesmo destino: o TD-0029, o TD-0030, o TD-0034, o TD-0075 e o TD-0078.

## Erros e lições

Ocorrências para a `/retrospectiva` decidir o degrau da escada do `docs/WORKFLOW.md`:

1. **O servidor de verdade mostrou três defeitos que os testes em memória não viam:** a primeira ordem depois da entrada (T22), o pedido atrasado (T24) e os dois cliques no meio do caminho (achado I-5). O servidor de mentira dos testes respondia sempre na hora. O plano dizia "nenhum aviso" para o clique no meio do caminho, sem ninguém ter medido.
2. **Testes que não provavam o que o nome diz** (achados I-1, M-3, M-16 e M-17). O do "outro jogo" passaria com os custos do MU. É o assunto das fatias 0, 1, 3, 5 e 8. No M-16, três afirmam uma ausência sem mostrar antes a presença, com a [P-0069](../../docs/PROPOSALS.md) já valendo.
3. **Números do MU nos testes do Kit** (achado I-2), que a [P-0056](../../docs/PROPOSALS.md) proíbe e a checagem não viu.
4. **As etiquetas do CA-03 num lugar que a checagem `docs` não lê** (achado I-4): só o fechamento mostraria o erro. A checagem só confere uma fatia já fechada.
5. **O que só a CI viu:** a soma sem sinal que o GCC recusa (T19, `ef188df`) e a constante que uma lambda precisa capturar (revisão, `f3d72d7`). É a mesma família da P-0062, com outros avisos.
6. **O computador perto do limite:** o `muonline_tests` com sanitizers passou dos 300 segundos (T16, [P-0077](../../docs/PROPOSALS.md)), a análise e a compilação ficaram sem memória (T06 e T08), e um build num console em UTF-8 deixou objetos velhos (T13, [P-0076](../../docs/PROPOSALS.md)).
7. **O report da fatia 8 apontava para uma imagem que saiu da pasta** (T21, `f5e6dbf`). Este aponta para a imagem no commit dela.
8. **O passo a passo da spec prometia o que não acontece:** a hora de fuzzing nos checks do PR. O report da fatia 8 já dizia que ela não aparece lá, e a spec repetiu o engano. A regra nova do `/fechar` (P-0070) pegou isso antes de você.
9. **Uma promessa sem teste no passo a passo do report:** ele dizia que a marca andaria igual com o cliente do MuMain, e você viu os pulos. O andar dos outros só tinha sido provado com o próprio Nexum do outro lado, que só pede um andar novo quando o servidor já está na célula de onde ele parte, ou quase.

**Decidido na retrospectiva (2026-12-27):** quatro erros pedem uma proteção, e você aceitou as quatro ("Aceitar as quatro (Recomendado)"):

- o item 1 aconteceu três vezes nesta fatia: virou a [P-0081](../../docs/PROPOSALS.md), aplicada no modelo do plano. A tarefa que envia algo novo ao servidor o prova no OpenMU local antes das que dependem dela;
- o item 4 repete a fatia 2, em que a checagem também só recusou no fechamento: virou a [P-0082](../../docs/PROPOSALS.md), a conferência das etiquetas durante a fatia, para a fatia 10;
- o item 9 repete as fatias 1, 7 e 8, com a P-0070 valendo: virou a [P-0083](../../docs/PROPOSALS.md). O modelo do report já tem a tabela do que foi rodado antes, e a checagem que a exige é da fatia 10;
- o item 3 é a quarta vez que só a revisão vê o MU perto demais da Engine ou do Kit, depois das fatias 3, 4 e 7: virou a [P-0084](../../docs/PROPOSALS.md), uma checagem que exige o "outro jogo" em cada área do Kit, para a fatia 10. Ela cobre também o achado I-1, do item 2. Procurar os números pequenos foi medido e não serve: eles aparecem em qualquer teste.

Dos outros:

- **o resto do item 2** não ganha regra nova. São quatro regras, e nenhuma máquina sabe o que um teste deveria provar: pelos nomes, 148 casos desta fatia têm uma palavra de ausência, como "no", "never" ou "only", e a revisão achou três sem mostrar antes a presença. O revisor continua sendo a defesa, e o teste de mutação continua para o M7 (P-0020);
- **o item 5** também não. O aviso do GCC (T19) é o limite conhecido da P-0040, e a CI do PR em rascunho o pegou no envio seguinte. O da revisão, a análise do `verify` teria visto, mas o envio saiu antes dele;
- **o item 6** já tinha a P-0075, a P-0076 e a P-0077, aceitas para a fatia 10;
- **o item 7** fica como primeira ocorrência, e a checagem `docs` já vê um link quebrado;
- **o item 8** foi pego pela regra nova antes de chegar a você, como ela devia.

**O que funcionou:** o aviso provocado de propósito antes da caminhada certa, que provou que o roteiro sabe vê-lo; a divisão da revisão em cinco partes, que cobriu os 249 arquivos numa rodada; e o `--walk`, que mediu 30 minutos sem ninguém clicando.

## Propostas geradas

- **Novas, abertas:** a [P-0073](../../docs/PROPOSALS.md) (a cópia da spec de referência), a P-0074 (a guarda da central e o caminho numa variável), a P-0075 (o build no fim do turno), a P-0076 (o build num console em UTF-8), a P-0077 (o tempo do `muonline_tests` com sanitizers), a P-0078 (o desenho de quem anda sem um cliente, que ficou sem uso) e a P-0080 (os achados menores da revisão).
- **Decididas na retrospectiva (2026-12-27):** as sete acima, com o seu "Aceito (Recomendado)". O destino de cada uma está nela.
- **Decidida durante a fatia:** a P-0079 (o personagem que nasce preso), para o M4: "Deixar para o M4. Até lá, religa-se o servidor quando acontecer; nada muda no código agora".
- **Aplicadas nesta fatia:** a P-0072 (T01), a P-0062 e a P-0065 (T02), a P-0068 (T03), a P-0070 (T04), a P-0071 (T05), a P-0063 (T06), a P-0022 (T07) e a P-0067 (T11).

**Para levar à central,** antes do M4: o que o original faz com a posição de **outro** jogador (`C1 15`), se ele desliza ou vai na hora. A spec do protocolo (§8) diz que essa mensagem só vai para o próprio jogador, e no seu teste ela chegou muitas vezes sobre o outro. Na versão 0.10.1, o servidor também a manda a quem está em volta, quando aceita a posição de onde alguém começa a andar e quando alguém para no meio do caminho (`PlayerMovement.cs`, no `766da9a12`). No commit da central, o primeiro caso não avisa mais ninguém, e o comentário de lá diz que, com o aviso, o boneco parecia deslizar.
