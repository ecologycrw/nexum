# Propostas

Fila única de tudo o que surgiu fora da tarefa atual: ideias, problemas, regras que estão faltando e lições aprendidas. A fila é processada na `/retrospectiva` ou, quando o dono pede, no `/consolidar`, e cada entrada vira fatia, decisão, regra ou trava, ou é descartada. Ver [WORKFLOW.md](WORKFLOW.md#propostas-como-as-necessidades-aparecem).

Formato de cada entrada (o modelo completo fica em `templates/proposal.md`):

```markdown
### P-0001: título curto
- Origem: fatia e tarefa, feedback do dono, medição ou checagem
- Tipo: fatia | regra | trava | skill | agente | doc | decisão | bug
- Evidência: o que mostra que isso é necessário
- Prioridade sugerida: alta | média | baixa
- Status: aberta
```

## Abertas

### P-0001: separar os jogos em repositórios próprios no ponto de decisão do M7
- Origem: feedback do dono, depois do merge da preparação
- Tipo: decisão
- Evidência: o dono perguntou "Games deveria ficar onde está por enquanto e no futuro fazer um Documents/Nexum Projects ?" e, depois da explicação, pediu "Sim, registre". Hoje a spec põe as três camadas num repositório só ([ADR 0002](adr/0002-tres-camadas.md)), o que permite mudar a engine e o módulo MU na mesma fatia enquanto a API da engine ainda muda muito. A ideia é revisar isso no [ponto de decisão](ROADMAP.md#-ponto-de-decisão) depois do M7: o Nexum (Engine, Kit e Tools) viraria uma biblioteca com versão, e cada jogo teria o próprio repositório, por exemplo numa pasta `Nexum Projects`. A separação já é barata, porque a Engine e o Kit nunca incluem nada de `Games/` e o CMake só expõe as pastas `Public/`. Exigiria um ADR com as regras de versão, a forma de o jogo instalar a engine e a CI de cada lado
- Prioridade sugerida: baixa (decidir no ponto de decisão do M7)
- Status: aberta
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta até o ponto de decisão, como em todas as anteriores.

### P-0009: as opções para a CI ter uma placa de vídeo de verdade
- Origem: feedback do dono, na mesma conversa da P-0008
- Tipo: decisão
- Evidência: o dono pediu "Deixe registrado em algum lugar que você ache melhor, algo sobre a seção ali 'Se um dia a CI precisar de uma placa de verdade' também." Hoje a CI só confere se o desenho está certo. A fluidez e os orçamentos são medidos no computador do dono, e nenhuma placa mais fraca é testada (TD-0018, M7). Em 2026-11-21, as opções eram três:
  - **O computador do dono como máquina da CI** (o *runner* próprio do GitHub): sem custo, com a GTX 1060 de verdade. O repositório é público, então um PR de outra pessoa poderia rodar código no computador do dono. A máquina precisaria aceitar só os PRs do próprio projeto, e isso pede um ADR e mudanças nas travas (`.github/`).
  - **As máquinas do GitHub com placa de vídeo** (NVIDIA T4, no Windows e no Linux): existem só para organizações nos planos pagos Team ou Enterprise Cloud, e são cobradas por minuto mesmo em repositório público. Em 2024, eram cerca de US$ 0,05 por minuto no Linux e US$ 0,10 no Windows, e o GitHub anunciou mudanças de preço em 2026 ([GPU hosted runners](https://github.blog/changelog/2024-07-08-github-actions-gpu-hosted-runners-are-now-generally-available/), [preços dos runners](https://docs.github.com/en/billing/reference/actions-runner-pricing)).
  - **Continuar como hoje:** a correção na CI, e a fluidez e o desempenho no computador do dono.

  A recomendação dada ao dono foi continuar como hoje até o M3, e decidir junto com a P-0008 e com a medição do piso de hardware (TD-0018, M7).
- Prioridade sugerida: baixa (rever no M3 e no M7)
- Status: aberta
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta, para rever junto com a P-0008, como em todas as anteriores.
- Revista na aprovação da spec da fatia 10 (2026-12-27, decisão 10): a CI continua sem placa de verdade, como hoje. Continua aberta, para rever no M7, com a medição do piso de hardware ([TD-0018](TECH_DEBT.md)).

### P-0028: a queda intermitente do teste do replay sem memória no Windows da CI
- Origem: checagem (a CI do PR #17, na fatia 3, execução 47188494824, commit `237ccf2`), durante o aviso automático da CI
- Tipo: bug
- Evidência: o teste `[0002-CA-10] after 3 frames of warm-up, 1000 frames replaying a recording ask for no memory` (`muonline_frame_allocation_tests`, em `Games/MuOnline/Tests/FrameAllocationTest.cpp`) caiu com um acesso inválido de memória (SIGSEGV) no job `release (windows)`, o build de jogador. Nesse job, a CI desenha com o Direct3D 12 por software (WARP, [TD-0018](TECH_DEBT.md)). Os outros casos do mesmo programa passaram, e o log não mostra onde foi a queda. Nas últimas 60 execuções da CI (duas não puderam ser consultadas), é a única falha de um job do Windows. O commit não mexe nesse teste nem no que ele usa: ele mudou o leitor de PNG, e o commit antes dele, o CMake das bibliotecas novas, que ainda não são usadas. No computador do dono, o programa passou em 25 de 25 execuções forçadas no Direct3D 12 da placa de verdade e em todas as rodadas completas de 2026-12-03 com o driver padrão (Vulkan). A leitura do teste não achou memória usada depois de liberada: a gravação é dona dos próprios bytes, e os objetos são destruídos na ordem certa. Para investigar:
  - rodar o programa muitas vezes no WARP, como na CI;
  - achar a linha da queda, com o tratador de falhas do Windows ou um despejo de memória;
  - ver se a queda vem do Nexum ou do SDL GPU no Direct3D 12 ([TD-0005](TECH_DEBT.md)).

  Se a queda voltar na CI, o commit e o job entram aqui.
- A execução seguinte (commit `204ca6e`) passou nos 10 checks, e a queda não voltou.
- **O plano de investigação (2026-12-03).** O dono trouxe a opinião de outra pessoa: "Minha aposta inicial: alguma fragilidade no caminho de renderização D3D12, possivelmente relacionada à sincronização, ao ciclo de vida dos recursos ou à recuperação de erros do dispositivo. O SDL GPU merece investigação tanto quanto o código do Nexum." E: "antes de qualquer correção, precisamos conseguir responder qual módulo estava executando quando o acesso inválido aconteceu e qual era a pilha de chamadas." A IA concordou com a ordem: primeiro achar onde foi a queda, depois corrigir. A aposta é plausível, porque o teste que caiu é o terceiro do mesmo programa a criar e destruir o dispositivo de vídeo, mas é só uma hipótese. Hoje, as duas perguntas não têm resposta:
  - **o doctest só diz que o caso caiu,** sem a função nem a pilha de chamadas;
  - **o SDL é ligado dentro do programa de teste,** então o módulo sozinho só separa o programa (o Nexum e o SDL juntos) do driver de vídeo do Windows. Separar o Nexum do SDL pede o nome das funções;
  - **o build de jogador da CI** (`Release`, onde a queda aconteceu) **não gera os símbolos,** e a pilha seria só uma lista de endereços.

  Os passos, nesta ordem:
  1. **Fazer a próxima queda falar:** numa queda, os programas de teste escrevem no log o tipo do erro, o módulo, o endereço e a pilha de chamadas, com o nome das funções quando há símbolos, nos 3 sistemas, sem tirar do doctest o relatório que ele já faz. O código fica no `Engine/Platform`, junto do `FailureReports`, porque só ele fala direto com o sistema operacional (INV-10). Isso vale para qualquer queda futura, inclusive as do `muimport`, e adianta parte do relatório de falhas do M7.
  2. **Gerar os símbolos no build da CI,** sem mudar a otimização e sem que eles entrem no jogo distribuído. Isso muda o `CMakePresets.json` ou `cmake/`, que são travas, e pede o "sim" do dono.
  3. **Reproduzir no WARP do computador do dono,** por exemplo na Área Restrita do Windows (Windows Sandbox), que roda sem a placa de vídeo. Ela precisa ser ativada pelo dono e pede reiniciar o computador. É opcional: com os passos 1 e 2, a própria CI dá a resposta na próxima queda.
- **Decisão do dono (2026-12-03):** "Registrar na P-0028". O plano fica aqui, e o destino é decidido na `/retrospectiva` da fatia 3. Se a queda voltar antes, ela é investigada antes do `/fechar`, como diz a prioridade.
- Prioridade sugerida: média (uma queda que volta deixa a CI vermelha sem motivo e pode esconder um defeito real; investigar antes do `/fechar` da fatia 3, se ela voltar)
- Status: aberta
- A queda não voltou nas fatias 3 a 9: o `release (windows)` não falhou em nenhuma rodada da CI que chegou ao fim, contada a última tentativa de cada uma. As duas falhas de outros jobs do Windows tiveram outra causa: o teste de memória do visualizador, na T26 da fatia 6 (`621226e`, corrigido no `a2fe83f`), e um download que deu o erro 503, na fatia 9 (`19539e1`). A P-0068 faz um teste que trava dizer em qual caso parou, e não cobre uma queda como esta.
- Se a queda voltar, ela é investigada antes da tarefa seguinte, a partir do passo 1 do plano. O dono decidiu isso na retrospectiva da fatia 3 ("Sim (Recomendado)"), e vale no lugar do `/fechar` citado na "Prioridade sugerida", que já passou.
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta.

### P-0029: os nomes dos modelos em UTF-8, convertidos de CP949, no `muimport`
- Origem: fatia 3, T27 (2026-12-04), decisão do dono depois da resposta da central
- Tipo: fatia
- Evidência: na T27, 10 nomes de ossos dos arquivos reais tinham bytes fora do ASCII. A central descreveu o caso em `docs/specs/formatos/modelos-bmd.md` ("Leitura passo a passo", com o `ler_nome`, e "Nomes: codificação e uso") e no achado `knowledge/formatos/2026-12-04-bmd-nomes-coreanos-cp949.md` (`valido`): os nomes estão em CP949, o coreano do Windows, e o original só procura ossos por nomes ASCII escritos no código, então nada muda no jogo. A spec da central sugere converter os nomes para UTF-8, com `%XX` só no byte que não converte e `%25` no `%`. Hoje o Nexum escreve cada byte fora do ASCII como `%XX` (CA-07 da fatia 3), o que a central diz ser "também correto, só que ilegível". O dono escolheu "Manter o %XX e fechar a T27". Converter pede uma tabela do coreano (uma biblioteca nova, que pede aprovação, ou uma tabela própria das letras do KS X 1001) e muda a versão da conversão, então o cache inteiro é refeito.
- Prioridade sugerida: baixa (só deixa legíveis os nomes no visualizador e no glTF; analisar antes da fatia do M1 que mostrar nomes de ossos)
- Status: aberta
- Decidida no `/planejar` da fatia 5 (2026-12-12), a primeira que mostra os nomes dos ossos (no Inspetor), com o dono aprovando a spec ("Sim, aprovo", decisão 6): a conversão não entra, e os nomes continuam com `%XX`. Converter pediria uma tabela do coreano, refazer o cache inteiro e uma fonte de letras com o alfabeto coreano no ImGui. Continua aberta, para rever no M7, junto com o [TD-0013](TECH_DEBT.md) e a P-0017, que também tratam de textos fora do ASCII.
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta, para rever no M7.

### P-0030: o pacote de assets que o dev entrega com o jogo, montado pelo VFS
- Origem: feedback do dono, em 2026-12-05, depois da T29 da fatia 3
- Tipo: decisão
- Evidência: o dono perguntou: "Digamos que o DEV decida que os assets do muimportar vão virar conteudo do jogo. Atualmente isso não está definido correto. Mas se fosse definido, como seria isso ? Usaríamos o VFS para permitir, colocaríamos uma funcionalidade no muimporter ?". Depois da resposta da IA, pediu: "deixa isso registrado como proposta. Para a gente não esquecer depois". Hoje o `muimport` grava o cache numa pasta solta, só no computador do dev, e nenhum documento diz como esse conteúdo chegaria ao jogador.
  - **A resposta da IA, as duas peças:**
    1. **Empacotar, no computador do dev.** Um passo depois da importação pega só os resultados prontos do cache (os modelos, as texturas e, nas fatias seguintes, os mapas e os sons), deixa de fora o que só serve ao desenvolvimento (o índice, o relatório e os avisos) e grava um pacote com versão e uma lista com o SHA-256 de cada arquivo, para o jogo saber se algo chegou estragado. A recomendação da IA é uma ferramenta geral em `Tools/`, e não um comando novo do `muimport`: juntar o cache num pacote não tem nada de MU, e qualquer jogo da engine faria igual. O `muimport` continua só convertendo os arquivos do MU.
    2. **Ler, no computador do jogador.** O VFS do `Engine/Assets`, previsto para o M1, monta as fontes em camadas, nesta ordem: o pacote do jogo, o conteúdo próprio e, por cima, os mods, que podem trocar um arquivo do pacote, sem diferenciar maiúsculas ([D-08 da spec de referência](referencia/especificacao-engine-propria-caminho-b.md#d-08--assets-conversão-offline-para-formatos-próprios)). O jogo pede um nome e não sabe de onde ele veio: no computador do dev, o VFS monta a pasta do cache; no do jogador, o pacote. Os leitores são os mesmos de hoje, e conferem tudo de novo ao carregar, porque no computador do jogador o pacote é dado de fora (INV-12). O `muimport` nunca vai para o jogador (INV-02), e o pacote nunca entra no repositório (INV-17).
  - **O que a fatia 3 já deixou pronto:** os formatos do cache têm um só jeito de ser gravados e guardam a versão e o SHA-256 da fonte, e os nomes no cache já ficam com as letras ASCII minúsculas, como o VFS vai procurar ([Assets](modules/assets.md) e [MuImport](modules/muimport.md)).
  - **Em aberto, para a decisão:** o formato do pacote (um arquivo só ou vários, com ou sem compressão), onde fica a ferramenta de empacotar, o que um mod pode trocar, e como o jogador recebe uma versão nova do pacote.
- Prioridade sugerida: baixa para o pacote, que já tem destino na aprovação da spec da fatia 3 (decisão 10: o ponto de decisão depois do M7, antes de qualquer distribuição); média para uma parte só: o plano da fatia do M1 que criar o VFS deixa as montagens prontas para receber um pacote depois, sem mudar quem lê.
- Status: aberta
- Revista na retrospectiva da fatia 3 (2026-12-05): o dono escolheu "Sim (Recomendado)". O plano da fatia que criar o VFS (provavelmente a fatia 4, o visualizador) deixa as montagens prontas para um pacote, sem criá-lo. O pacote continua aberto, com o destino no ponto de decisão depois do M7.
- Na fatia 4 (T10, `2c5afbb`): o VFS do `Engine/Assets` nasceu com as montagens por prioridade, e cada montagem é uma fonte com a mesma interface (`VfsSource`). Hoje só existe a fonte de uma pasta; o pacote vira outra fonte, sem mudar quem lê ([Assets](modules/assets.md#o-vfs)). A parte de média prioridade desta proposta está feita, e o resto continua aberto.
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta só com o pacote, com o destino no ponto de decisão depois do M7.

### P-0053: o visualizador mais leve antes do M4: o estado que toca numa classe própria e um ajudante para os textos
- Origem: revisão da fatia 6 (achados 7 e 8 do revisor), em 2026-12-20, levada à retrospectiva da fatia 6
- Tipo: decisão
- Evidência: o cabeçalho do `ModelViewer` (`Games/MuOnline/Public/Mu/Viewer/ModelViewer.hpp`) tem 461 linhas, e a classe junta, além dos comandos, da câmera e do desenho, o estado que toca e a luz de cada tipo de figura. A [CONVENTIONS](CONVENTIONS.md) a usa como código de referência do quadro em 3D, e a "Régua de qualidade" recusa a classe com mais de uma responsabilidade. A P-0048 já tirou dela a abertura das figuras. O revisor sugeriu tirar o estado que toca para uma classe própria antes do M4, quando chegam os outros jogadores e os monstros do servidor. Nos textos do `Mu/Viewer`, o `CountOf` é igual no `CharacterFigure.cpp` e no `MonsterFigure.cpp`, o "um / vários" está em três lugares e a lista "a, b e c", em dois; a [regra de três](CONVENTIONS.md#regra-de-três) já pede uma função só para o "um / vários". O revisor sugeriu um ajudante de texto quando a área mudar de novo.
- Prioridade sugerida: média (decidir no `/planejar` da próxima fatia que mexer no visualizador, e no máximo antes do M4)
- Status: aberta
- A parte dos textos "um / vários" foi aceita na aprovação da spec da fatia 8 (2026-12-23, decisão 10) e está feita, na T15 dela: o `Counted` e o `NameOfCount`, em `Games/MuOnline/Public/Mu/CountText.hpp`, no lugar das cópias do `Mu/Viewer`. Continuam abertos o estado que toca numa classe própria e a lista "a, b e c", que tem duas cópias, no máximo antes do M4.
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta, com o estado que toca e a lista "a, b e c", para o `/planejar` da próxima fatia que mexer no visualizador, e no máximo antes do M4.
- No `/planejar` da fatia 10 (2026-12-27), que não mexe no visualizador, continuou aberta, para a próxima fatia que mexer nele, e no máximo antes do M4.

### P-0086: um teste de vídeo que às vezes não acha a tela no Linux da CI
- Origem: checagem (a CI da T01 da fatia 10, commit `0a37122`), vista pela sessão que coordena e pela da T02, em 2026-12-27
- Tipo: bug
- Evidência: no job [build-test (linux-clang)](https://github.com/ecologycrw/nexum/actions/runs/52196796906/job/161409044006), um caso do `nexum_render_tests` parou no `GpuFixture.hpp:27`: "could not start the video system: No available video device". Era o `an offscreen target refuses an empty or oversized size`. Os casos logo antes e logo depois dele, no mesmo programa, abriram o vídeo, e o programa passou inteiro no job do GCC da mesma rodada. A T01 não mudou nenhum código C++, e a rodada anterior passou.
  - **A segunda vez, na CI da T13 (`0bbb67a`), em 2026-12-30:** no job [build-test (linux-clang)](https://github.com/ecologycrw/nexum/actions/runs/52794513534/job/163416215462), um caso só do `nexum_render_tests`, o `[0004-CA-12] the camera of the scene places the meshes on the target`, parou no mesmo lugar, com a mesma mensagem, na rodada com os sanitizers. Os outros 95 passaram, o programa tinha passado inteiro na rodada sem eles do mesmo job e no job do GCC, e a T13 não mudou nada do desenho. O job parou ali, então o fuzzing de 60 segundos do Linux não rodou nesse commit.
  - **A suspeita, não provada:** a CI do Linux desenha numa tela de mentira, o Xvfb. Sem a opção `-noreset`, ele recomeça quando o último programa ligado a ele sai. Cada caso abre e fecha o vídeo, e este pode ter tentado se ligar bem nesse momento.
  - **A proposta:** se voltar, ou na próxima mudança da CI, acrescentar o `-noreset` às opções do Xvfb no `.github/workflows/ci.yml`, que é uma trava, e contar as rodadas seguintes.
- Prioridade sugerida: média (deixa a CI vermelha sem motivo, e um job que para aí não roda as checagens que vêm depois)
- Status: aberta
- **Feita entre a T15 e a T16 da fatia 10** (2026-12-30), com o dono escolhendo "Os dois ajustes": o `-noreset` está nos dois jobs da CI que usam o Xvfb e no comando do [guia do dev](setup/DEV.md). A causa continua uma suspeita, por isso a proposta fica aberta até as rodadas seguintes responderem:
  - **se a mensagem "No available video device" voltar** num job do Linux, a suspeita estava errada, e a causa é outra;
  - **se ela não voltar,** a conta é esta: até a T15, ela apareceu em 2 das 13 rodadas da fatia em que o `build-test (linux-clang)` chegou ao fim. Se a chance fosse sempre essa, 18 rodadas seguidas sem ela teriam menos de 5% de chance de ser sorte. A partir daí, a proposta pode ser fechada.
  - **a contagem:** 15 de 18. Na [primeira rodada](https://github.com/ecologycrw/nexum/actions/runs/52840851690) com a opção (`33cc0e5`, 2026-12-30), na [segunda](https://github.com/ecologycrw/nexum/actions/runs/52850155216) (`cc4e893`, a T16), na [terceira](https://github.com/ecologycrw/nexum/actions/runs/52860081444) (`de9d068`, a T17), as três no mesmo dia, e na [quarta](https://github.com/ecologycrw/nexum/actions/runs/52990314094) (`1c3b31c`, a T18), na [quinta](https://github.com/ecologycrw/nexum/actions/runs/53002005960) (`f009045`, a T19), na [sexta](https://github.com/ecologycrw/nexum/actions/runs/53036739226) (`0eec579`, a T21), na [sétima](https://github.com/ecologycrw/nexum/actions/runs/53050063228) (`4390694`, a T22) e na [oitava](https://github.com/ecologycrw/nexum/actions/runs/53076070052) (`d0cfc55`, a T24), as cinco em 2026-12-31, e na [nona](https://github.com/ecologycrw/nexum/actions/runs/53091738377) (`d847356`, a T25), na [décima](https://github.com/ecologycrw/nexum/actions/runs/53100308328) (`05d059b`, a T26), na [décima primeira](https://github.com/ecologycrw/nexum/actions/runs/53108741521) (`e794247`) e na [décima segunda](https://github.com/ecologycrw/nexum/actions/runs/53116179765) (`e8a4b45`), as duas também da T26, na [décima terceira](https://github.com/ecologycrw/nexum/actions/runs/53131625542) (`4bc9415`, a T27), na [décima quarta](https://github.com/ecologycrw/nexum/actions/runs/53138035169) (`71fef1e`) e na [décima quinta](https://github.com/ecologycrw/nexum/actions/runs/53145750994) (`c925efe`), as duas da T28, as sete em 2027-01-01, o `build-test (linux-clang)` chegou ao fim, e a mensagem não apareceu nem nele nem nos outros dois jobs do Linux.

### P-0087: o antivírus do Windows apaga programas de teste recém-compilados
- Origem: fatia 10, T08, em 2026-12-28, num `verify` que falhou sem erro no código
- Tipo: decisão (a proteção do computador é do dono; a IA não a muda)
- Evidência: os 84 testes que abrem o `MuClient` com os sanitizers, ou que dependem de um deles, falharam, quase todos com "unknown error". O histórico do Defender, só lido, diz o motivo: às 10:22, no meio do `verify`, ele pôs o `MuClient.exe` do `build/windows-asan` em quarentena, com o nome `Program:Win32/Wacapew.A!ml`. O final `!ml` é o de um palpite automático, comum num programa novo e sem assinatura, e não o de um vírus conhecido. O programa tinha sido compilado minutos antes, só com o código do repositório.
  - **Não é a primeira vez.** O mesmo histórico tem 3 programas da mesma pasta, em 2026-12-20: o `muonline_packet_tests.exe`, às 19:38, e o `muonline_recording_seeds.exe` e o `MuClient.exe`, às 22:38. São os que "sumiram" ou "não abriram" na T09 e na T11 da [fatia 7](../specs/0007-fim-do-m1/tasks.md#notas-para-a-próxima-sessão), sem a causa achada na época.
  - **O custo:** cada vez, um `verify` inteiro. O caminho do guia, compilar só o programa e rodar de novo, resolveu nas outras vezes.
  - **As saídas:**
    1. deixar como está, com o guia dizendo como reconhecer o caso, o que esta tarefa já fez;
    2. o dono abrir uma exceção no Windows só para a pasta `build` do projeto. O que ela deixa exposto: nada do que for gravado ali seria verificado, nem um programa ruim que chegasse por uma biblioteca de fora ou por outro caminho;
    3. o dono avisar a Microsoft do engano, no site dela. Isso manda o programa para fora, e o aviso pode ter de ser repetido, porque cada compilação gera um programa novo.
  - **A recomendação:** a saída 1, porque foram 2 dias com quarentena em toda a vida do projeto, e a exceção custa uma proteção de verdade. Rever se ele passar a cair toda semana.
- Prioridade sugerida: baixa
- Status: aberta

### P-0088: o fuzzing dos arquivos grandes do `muimport` testa pouco, porque é compilado sem otimização
- Origem: fatia 10, T14, em 2026-12-30, ao medir o ritmo do alvo novo do chão
- Tipo: trava (`CMakePresets.json` ou `cmake/`)
- Evidência: no job [build-test (linux-clang)](https://github.com/ecologycrw/nexum/actions/runs/52340752763) da T11 (`29adc56`), nos 60 segundos de cada alvo, o `muimport_ozb` fez 148 rodadas e o `muimport_att`, 692. O terceiro mais lento, o do layout das ferramentas, fez 14.027, e a maioria passa de 200 mil. Nesse ritmo, a hora de fuzzing do `muimport_ozb` são cerca de 9 mil rodadas.
  - **As duas causas:** esses leitores só aceitam arquivos inteiros, de 65 mil a 197 mil bytes, e cada rodada os lê várias vezes. E o preset `linux-fuzz` herda o tipo Debug, sem nenhuma otimização.
  - **O que a T14 já fez, só no alvo novo:** o `muimport_map` lê cada entrada menos vezes, e uma semente de poucos bytes é espalhada por um arquivo inteiro.
  - **A proposta:** compilar o `linux-fuzz` com otimização, mantendo os asserts e os sanitizers, e medir o antes e o depois na CI. Depois, se ainda faltar, dar ao `muimport_ozb` e ao `muimport_att` as sementes pequenas do `muimport_map`.
  - **Quando:** antes da T28, a hora de fuzzing desta fatia vale mais; depois dela, serve à próxima. A decisão 12 da fatia não cita esses arquivos, então mudá-los pede o "sim" do dono.
- Prioridade sugerida: média (os alvos rodam e nada falhou; eles só procuram pouco)
- Status: aberta
- **A primeira parte foi feita entre a T15 e a T16 da fatia 10** (2026-12-30), com o dono escolhendo "Os dois ajustes": o `cmake/NexumFuzzing.cmake` compila o fuzzing com `-O1 -fno-optimize-sibling-calls`, as opções que o guia do AddressSanitizer dá para ter velocidade com um rastro de erro ainda legível. O tipo continua Debug. Um `RelWithDebInfo` definiria o `NDEBUG`, que desliga os asserts das bibliotecas, e ligaria as versões finais delas; o `NEXUM_ASSERT` não depende disso.
  - **O limite:** com otimização, o compilador pode tirar uma leitura errada cujo valor ninguém usa, e o detector de memória não a vê mais. As sementes e os testes com os sanitizers continuam sem otimização.
  - **A medição, na [primeira rodada](https://github.com/ecologycrw/nexum/actions/runs/52840851690) com a otimização** (`33cc0e5`, 2026-12-30): os 25 alvos passaram, e todos fizeram mais rodadas em 60 segundos do que na melhor das duas CIs de antes, de 1,7 a 18 vezes mais. A etapa inteira levou 27 minutos, como antes. Os mais lentos:

    | Alvo | CI da T14 (`a0d3250`) | CI da T15 (`4b88e58`) | Com a otimização (`33cc0e5`) | Ganho sobre a melhor |
    |---|---|---|---|---|
    | `muimport_ozb` | 161 | 163 | 2.991 | 18 vezes |
    | `muimport_att` | 526 | 303 | 4.445 | 8,5 vezes |
    | `muimport_map` | 819 | 304 | 3.555 | 4,3 vezes |
    | `nexum_authoring_layout` | 14.409 | 10.335 | 23.935 | 1,7 vez |
    | `nexum_core_json` | 50.729 | 19.865 | 385.309 | 7,6 vezes |
    | `muimport_model` | 109.910 | 68.199 | 707.110 | 6,4 vezes |

  - **As sementes pequenas não parecem mais precisas:** o combinado era fazê-las se o `muimport_ozb` e o `muimport_att` continuassem em poucas centenas, e eles estão em milhares. Nesse ritmo, a hora de fuzzing do `muimport_ozb` são cerca de 179 mil rodadas, e não 9 mil. A recomendação é fechar a proposta na `/retrospectiva`, sem a segunda parte.
  - **A hora de verdade, na T28** ([rodada 53138029944](https://github.com/ecologycrw/nexum/actions/runs/53138029944), 2027-01-01): o `muimport_ozb` fez 152.632 rodadas, contra 11.837 na hora dele da fatia 8; o `muimport_att`, 130.504, contra 21.637; e o `muimport_map`, 104.088. A recomendação continua a mesma.

### P-0089: o `verify` do Windows ver a soma que só o GCC recusa
- Origem: checagem (a CI da T15 da fatia 10, commit `4b88e58`), registrada a pedido da sessão que coordena, em 2026-12-30
- Tipo: trava (`scripts/dev.py` ou `scripts/checks/`)
- Evidência: o `build-test (linux-gcc)` da [rodada da T15](https://github.com/ecologycrw/nexum/actions/runs/52815823406) falhou numa linha que soma `? 1 : 0` a um contador sem sinal. É a terceira fatia com o mesmo aviso, o `-Wsign-conversion`: antes, a T18 da fatia 3 (`9a01628`) e a T19 da fatia 9 (`ef188df`). O `verify` daqui passou nas três vezes, porque o MSVC e o Clang aceitam a soma, e a análise com os avisos do Linux ([P-0040](#p-0040-o-verify-no-windows-confere-também-os-avisos-do-linux)) usa o Clang.
  - **Quando o GCC recusa,** medido com o GCC 13.2 num arquivo de exemplo: o contador não tem sinal, os dois valores são inteiros comuns, e a condição chama uma função, também a comparação de duas classes. Com uma variável ou uma comparação de números, ele aceita. Com `1U : 0U` ou com um `if`, também.
  - **O erro esconde outros:** o build para no primeiro. Na T15 havia um segundo, num teste, que só apareceria na rodada seguinte.
  - **As saídas:**
    1. o `verify` compilar com um GCC os arquivos em C++ que a branch mudou, quando houver um no computador. O dono já tem o 13.2, que veio com o Perl do vcpkg, e a CI usa o 13.3. Nos 22 arquivos da T15, levou 29 segundos. Ele vê também os outros avisos que só o GCC dá, como o da [P-0062](#p-0062-o-verify-avisar-do-parâmetro-com-o-nome-de-um-campo-como-o-gcc-da-ci), mas esse GCC pode sumir numa atualização do vcpkg;
    2. a `cpp-rules` recusar pelo texto um `+=` com `? 1 : 0`. É rápido, mas o texto não diz o tipo do contador: ela recusaria também as dezenas de somas em contadores com sinal, que estão certas.
  - **A recomendação:** a saída 1, com o caminho do GCC fora do repositório e um aviso quando ele não existir. O limite dela: o código e as bibliotecas que só existem no Linux continuam só na CI.
  - **Outro limite dela, que a T20 da fatia 10 mostrou em 2026-12-31:** o GCC deste computador é o do Windows, em que o `unsigned long` tem 32 bits. No Linux ele tem 64, e é o tipo dos números do `std::mt19937`. Um teste da T20 usava um deles numa conta em `double` sem escrever a conversão, e os três jobs do Linux da [rodada dela](https://github.com/ecologycrw/nexum/actions/runs/53022810128) pararam ali, os do Clang e o do GCC. Nem o `verify` nem a saída 1 veem esse tipo de erro: só um Linux de verdade, como o da CI. Para os sorteios há um remendo, medido na T21: compilar com o `std::mt19937_64` no lugar do `std::mt19937`. O GCC daqui então recusa o teste de antes, no mesmo ponto da linha.
- Prioridade sugerida: média (cada vez custa uma rodada vermelha da CI e um commit de conserto)
- Status: aberta

### P-0090: o fuzzing da arrumação das janelas com o painel por onde se vê o chão
- Origem: fatia 10, T28, em 2027-01-01, ao conferir contra o código que alvos pedem a hora de fuzzing
- Tipo: fatia (uma tarefa pequena, com a hora de fuzzing do alvo no fim)
- Evidência: o alvo `nexum_authoring_layout` dá textos estragados de arrumação a uma casca com três painéis comuns. Nenhum deles mostra a cena (`showsScene`), e nenhum é pedido na frente (`BringToFront`). A T23 fez as duas coisas para a aba do chão, e o código delas no `ToolPanels.cpp` (`KeepDocked` e `ChooseTab`) usa o encaixe que o arquivo da arrumação diz. Nenhum alvo passa por ele, e os testes só lhe dão arrumações que a própria casca gravou.
  - **Por que importa:** a hora da fatia 7 achou uma queda desse tipo nesse alvo, um encaixe estragado, e só aos 42 minutos. Desde então, a casca confere o encaixe antes do ImGui, e por isso o risco é menor.
  - **Uma prova curta, na T28:** um alvo de fora do repositório, em que um dos três painéis mostra a cena e pode ser pedido na frente, rodou 15 minutos no Windows, com as sementes de hoje. Testou 80.465 textos, sem nenhuma falha. Não substitui a hora com os sanitizers do Linux.
  - **A proposta:** o alvo passa a dar o mesmo texto também a uma casca com o painel da cena e com uma aba pedida na frente, com uma semente gravada por ela, e roda a hora de novo, sozinho.
- Prioridade sugerida: baixa (o arquivo é do computador de quem desenvolve, e a casca não existe no build de jogador)
- Status: aberta

## Processadas

### P-0066: juntar as cópias escritas com outras palavras, que a checagem não vê
- Origem: a revisão da fatia 8 (achados M-2, M-3, M-9 e M-16), em 2026-12-24
- Tipo: fatia (uma tarefa de arrumação)
- Evidência: a `cpp-rules` só recusa a terceira cópia com o mesmo nome e o mesmo corpo ([P-0057](#p-0057-a-terceira-cópia-de-uma-função-recusada-por-uma-checagem)); as escritas com outras palavras ficam com o revisor, que achou quatro grupos:
  - **o começo do cabeçalho dos formatos do cache,** em `Engine/Assets/Private/`: a versão, o reservado e a versão da conversão são lidos com as mesmas etapas e os mesmos textos em quatro arquivos (`ModelReading.cpp`, `CacheIndexReading.cpp`, `HeightField.cpp` e `CellField.cpp`), e a sequência da marca até o SHA-256, em três. O corpo do commit da T06 (`c82af78`) a chama de segunda cópia, e era a quarta;
  - **duas leituras pequenas do `muimport`:** o número de um caminho "como o jogo o escreve" (`HeightFile.cpp`, `TableProfile.cpp` e `App/CacheNames.cpp`) e o inteiro numa posição, com o byte mais baixo primeiro (cinco leituras de `Formats`, fora o `ByteAt.hpp`). As três do número já não são iguais: um `World4294967297` tem as alturas convertidas e os atributos fechados. Nenhuma pasta de verdade tem esse nome;
  - **no `MuClient`,** a espera pelo próximo tick de uma janela que não aparece (`FoundationApp.cpp`, `ViewerApp.cpp` e `MapApp.cpp`) e o texto "1 message / 2 messages" (`RecordingTools.cpp`, `ReplayServer.cpp` e o `Counted` do `Mu/CountText.hpp`);
  - **nos painéis do módulo MU,** a linha que mostra um texto sem formato, em cinco lugares (`MapPanel.cpp`, `WrappedLine.hpp`, `AroundPanel.cpp`, `CharactersPanel.cpp` e `ModelsPanel.cpp`).
  - **O custo:** os dois primeiros mudam leitores de dados de fora, e cada alvo tocado roda a hora de fuzzing de novo: os quatro do Assets e cinco do `muimport`. Por isso a revisão não juntou nada, e a sugestão é fazer tudo numa tarefa só, com um pedido de fuzzing só.
- Prioridade sugerida: média (antes do próximo formato do cache, que seria a quinta cópia do cabeçalho: no `/planejar` da fatia do M3 que o criar)
- Status: aceita na aprovação da spec da fatia 10 (2026-12-27), com o dono respondendo "Aprovo a spec" às 13 decisões recomendadas, entre elas a decisão 9.
- Destino: duas tarefas da fatia 10 ([spec](../specs/0010-chao-em-3d/spec.md), decisão 9, CA-06), antes do formato novo do cache: os leitores, junto com a P-0064, e o resto, com as cópias e a mensagem do replay da [P-0080](#p-0080-os-achados-menores-da-revisão-da-fatia-9). Um pedido só da hora de fuzzing serve às duas.
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta para o `/planejar` da fatia 10, que cria o próximo formato do cache, o do chão, antes de ele copiar o cabeçalho mais uma vez. As duas cópias que a revisão da fatia 9 achou (o texto "(x, y)" de uma célula e a conta do passo entre duas células) vão junto ([P-0080](#p-0080-os-achados-menores-da-revisão-da-fatia-9)).
- **A parte dos leitores foi feita na T10 da fatia 10** (2026-12-28), sem mudar nenhum byte nem nenhum motivo dos quatro formatos: o teste novo passa também com o código de antes. O começo do cabeçalho fica no `Engine/Assets/Private/HeaderStart.hpp`; o número de um caminho, no `TakePathNumber`; e o inteiro numa posição, no `IntegerAt` do `ByteAt.hpp`. Eram sete lugares, e não cinco: também a célula de 2 bytes dos atributos e os bits por pixel das alturas. Um `World4294967297` fica fechado nas alturas, nos atributos e nos minimapas.
- **O resto foi feito na T11 da fatia 10** (2026-12-28), com as duas cópias da P-0080: a espera pelo próximo tick fica no `App/Private/TickWait.hpp` do `MuClient`; o "1 message / 2 messages", no `Mu/CountText.hpp`, com mais duas cópias que a lista não tinha (`OnlineClient.cpp` e `Recorder.cpp`); a linha dos painéis, no `Mu/PlainText.hpp`; o "(x, y)" de uma célula, no `Mu/CellText.hpp`; e a conta do passo, no `GridCell.hpp` do Kit. Nenhum texto do cliente mudou, só a mensagem do replay. Ficam fora, por serem de outras camadas, o "(x, y)" e o "um / vários" das leituras do `muimport` e os da engine. **A proposta está completa.**

### P-0064: o aviso do `muimport` não dizer que o jogo fecha num arquivo que ele nunca abre
- Origem: a T25 da fatia 8, em 2026-12-24, ao conferir os `.att` de verdade contra a central
- Tipo: bug, só no texto (`Games/MuOnline/Tools/MuImport/Private/Formats/Attributes/AttributeFile.cpp`)
- Evidência: o aviso do número do mapa e o da célula de controle terminam com "the original game closes on this file". A central conferiu que o jogo só abre o `EncTerrain{M}` cujo M é o N da pasta, N × 10 + 1 ou N × 10 + 2 (o achado `knowledge/formatos/2026-11-22-arquivo-encterrain-att.md`, "Quais arquivos o cliente abre").
  - **Na pasta do dono:** seis arquivos têm outro M, o `EncTerrain7` da pasta 1 e cinco das pastas 31, 32 e 47. São os únicos com esses avisos, sete ao todo, e em todos a frase está errada: o jogo não fecha neles, porque nunca os abre.
  - **As variantes de estado:** pela central, o jogo só compara o número do cabeçalho ao carregar o mapa, e não quando um evento troca a grade. A frase também precisaria dizer isso, se um dia uma variante tiver outro número.
  - **A proposta:** num arquivo com outro M, o aviso diz que o jogo não o abre, e não que ele fecha. A leitura recebe hoje só o N da pasta, então ou ela passa a receber o M, ou o comando escreve o fim da frase. Mudam só os textos fixados nos testes, também os do teste dos arquivos reais: nenhuma grade nem contagem muda.
  - **O que não é a proposta:** abrir só os três tipos de M, como a central sugere. O dono escolheu, na T25, continuar convertendo todos ([decisões da fatia 8](../specs/0008-mapa-em-2d/tasks.md#decisões-do-dono)).
- Prioridade sugerida: baixa (a grade está certa e o aviso aparece; só a explicação engana). Se mudar a leitura, o alvo `muimport_att` precisa de outra hora de fuzzing
- Status: aceita na aprovação da spec da fatia 10 (2026-12-27), com o dono respondendo "Aprovo a spec" às 13 decisões recomendadas, entre elas a decisão 9.
- Destino: uma tarefa da fatia 10 ([spec](../specs/0010-chao-em-3d/spec.md), decisão 9, CA-06), junto com a parte dos leitores da P-0066. A versão da conversão sobe, para o aviso novo valer também nos arquivos que não mudaram.
- Na revisão da fatia 8 (2026-12-24, achado M-4), o revisor achou mais dois lugares com a mesma frase, que mudam junto: o comentário do `ReadAttributeFile`, em `Games/MuOnline/Tools/MuImport/Public/MuImport/Formats/Attributes/AttributeFile.hpp`, e "Nos dois últimos, o original fecha o jogo", na página [MuImport](modules/muimport.md).
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta para o `/planejar` da fatia 10, junto com a P-0066: as duas podem mudar as mesmas leituras do `muimport`, e um pedido só da hora de fuzzing serve às duas.
- Feita na T10 da fatia 10 (2026-12-28): o aviso termina com "the original game never opens this file", e a versão da conversão é a 3. A spec da central é mais exata que a evidência acima: além do `EncTerrain{N}`, o jogo só abre o 312, o 351, o 352 e o 401, cada um na pasta do seu mapa. A leitura segue essa lista, então um `World1/EncTerrain11` também recebe o aviso novo. Numa variante, o aviso continua o de antes, porque o jogo compara o número ao carregar o mapa.

### P-0038: a carga de modelos num alvo próprio, para os formatos não dependerem da placa de vídeo
- Origem: revisão da fatia 4 (achado M-3 do revisor), em 2026-12-11
- Tipo: decisão
- Evidência: o `ModelLoader` da T20 fica no `Engine/Assets`, que por isso liga o `Nexum::Jobs` e o `Nexum::Render` (`Engine/Assets/CMakeLists.txt`). Todo programa que só lê um formato do cache, como os alvos de fuzzing `nexum_assets_*`, passa a levar o Render, o SDL e as threads. E o `Engine/Render` nunca vai poder usar o VFS sem criar um ciclo, o que a recompilação dos shaders com o programa aberto ([TD-0047](TECH_DEBT.md), no M3) pode pedir. A sugestão do revisor: separar a carga num alvo próprio (por exemplo, `nexum_asset_loading`), acima do Render, e deixar o `nexum_assets` só com os formatos e o VFS. É uma mudança de arquitetura (um ADR, com a aprovação do dono), e o plano aprovado da fatia 4 põe a carga no `Engine/Assets`.
- Prioridade sugerida: média (analisar antes do M3, quando a carga ganhar os grupos de vida e os mapas)
- Status: aceita na aprovação da spec da fatia 10 (2026-12-27), com o dono respondendo "Aprovo a spec" às 13 decisões recomendadas, entre elas a decisão 8.
- Destino: uma tarefa da fatia 10 ([spec](../specs/0010-chao-em-3d/spec.md), decisão 8, CA-09), antes da carga do mapa, com o ADR 0059: a carga vai para um módulo próprio, e o `nexum_assets` fica só com os formatos e o VFS.
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta para o `/planejar` da fatia 10, a primeira do M3, porque a carga do mapa começa nela.
- Feita na T12 da fatia 10 (2026-12-30), com o [ADR 0059](adr/0059-carga-num-modulo-proprio.md) e o módulo [AssetLoading](modules/asset-loading.md), sem mudar o que a carga faz. Junto com a carga foi a fonte de uma pasta (`FolderSource`), que o texto acima deixava com o VFS: ela lê pelo Platform, que leva o SDL. O `nexum_assets` liga agora só o Core, e um teste vigia isso.

### P-0008: a prova visual do M3 com as placas de vídeo por software da CI
- Origem: feedback do dono, depois da revisão da fatia 0 (a pergunta sobre placa de vídeo nas máquinas do GitHub)
- Tipo: decisão
- Evidência: o dono perguntou "o Github tem GPU para o meu plano free ? Tanto windows quanto linux ? E o que essa resposta impacta em nosso projeto ?" e, depois da resposta, pediu "Sim, registrar". As máquinas gratuitas do GitHub não têm placa de vídeo: a CI desenha com placas feitas por software, o lavapipe no Linux, o WARP no Windows e a placa virtual do macOS ([TD-0018](TECH_DEBT.md)). Na fatia 0, a imagem aprovada foi tirada no computador do dono (NVIDIA, Vulkan), e a captura da CI bateu com ela, com no máximo 1 nível de diferença, porque o cartão de teste só copia pixels. A partir do M3, com luz, névoa, texturas suavizadas e shaders, uma placa por software e uma placa de verdade podem desenhar pixels um pouco diferentes, e a mesma imagem aprovada pode não servir para as duas. Nem o [VISUAL](VISUAL.md) nem o TD-0016 (a comparação perceptual, M3) dizem onde a imagem aprovada é gerada, nem qual tolerância vale entre uma placa de verdade e uma por software. A decisão cabe no que o M3 manda investigar antes. Opções a comparar:
  - a imagem aprovada gerada na CI e conferida pelo dono;
  - uma imagem aprovada por tipo de placa;
  - a comparação perceptual com uma tolerância por cena, medida nas duas placas.

  As opções de ter uma placa de verdade na CI estão na P-0009.
- Prioridade sugerida: média (decidir antes do M3)
- Status: aceita na aprovação da spec da fatia 10 (2026-12-27), com o dono respondendo "Aprovo a spec" às 13 decisões recomendadas, entre elas a decisão 10.
- Destino: a fatia 10 ([spec](../specs/0010-chao-em-3d/spec.md), decisão 10), na tarefa das cenas de prova, que muda o [guia visual](VISUAL.md). São dois tipos de cena: a de conteúdo próprio tem a imagem aprovada feita no computador do dono e comparada na CI, com a folga medida lá e aprovada junto com a imagem; e a comparada com o original roda só no computador do dono, com a comparação perceptual ([TD-0016](TECH_DEBT.md)), no fim do M3.
- Na T28 da fatia 4 (2026-12-11), a primeira cena com texturas em 3D, o boneco do visualizador, bateu pixel a pixel no Vulkan e no Direct3D 12 da placa do dono e na placa virtual do macOS, mas o llvmpipe do Linux desenhou 5 dos 307.200 pixels com outro texel, onde dois texels se encontram. O dono escolheu aceitar até 30 pixels acima da tolerância só nessa cena ([TD-0056](TECH_DEBT.md)); a decisão de fundo continua aberta até o planejamento do M3.
- Na T24 da fatia 5 (2026-12-15), a cena da casca das ferramentas, o mesmo boneco com os painéis por cima, também bateu pixel a pixel no Windows e no macOS, e o llvmpipe desenhou 1 pixel com outra cor na borda do brilho da mão. O dono escolheu até 5 pixels nas duas cenas do boneco, com a volta das duas para 30 se uma delas falhar de novo por esse motivo.
- Nas fatias 6, 8 e 9, as cenas novas passaram nos 3 sistemas da CI, sem falha nova da placa por software: as do boneco, com a tolerância de até 5 pixels, e a da ferramenta do mapa, sem 3D, sem nenhum pixel de folga.
- Última revisão: retrospectiva da fatia 9 (2026-12-27), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta para o `/planejar` da fatia 10, a primeira do M3, porque a cena de prova dela já terá luz e texturas em 3D.
- Feita na T26 da fatia 10 (2027-01-01), com as regras no [guia visual](VISUAL.md#prova-visual). Nas duas cenas do chão, cheias de bordas de textura, os pontos que passam de 1 nível foram 5 e 8 no Windows, 6 e 3 no macOS e 28 e 14 no Linux, de 983.040. O dono escolheu a folga de 40 e 20. A cena comparada com o original continua para o fim do M3 (TD-0016).

### P-0085: a checagem `docs` recusar um "Agora" grande demais e um item provisório que não existe mais
- Origem: a consolidação de 2026-12-27 (achados I-4 e M-6 do `auditor`), pela escada de erros
- Tipo: trava (`scripts/checks/`)
- Evidência: duas coisas que o texto pede e nenhuma máquina confere:
  - **o "Agora" do STATUS cresceu de novo.** Ele virou um resumo curto na fatia 3 e, na fatia 9, tinha 15 KB, com o resumo de cinco fatias. O hook do início da sessão o mostra em toda sessão, e o Claude Code corta uma saída longa: nesta consolidação, a etapa, o próximo passo e o alerta da central ficaram na parte cortada. O hook agora mostra isso primeiro, e o STATUS por último, mas um "Agora" longo ainda é cortado;
  - **um texto cita um item que já saiu do TECH_DEBT.** Eram o TD-0037 e o TD-0041, no ROADMAP, e o TD-0043, numa página de módulo e em três arquivos do código.
  - **A proposta:** a checagem recusa um "Agora" acima de um tamanho fixo, medido no STATUS de hoje com folga, e um `TD-NNNN` que não está na tabela do TECH_DEBT, nos documentos vivos e no código. Ficam de fora as specs, os planos, os reports e os `tasks.md`, os ADRs, as propostas e o "Histórico" do STATUS, que contam o que já foi.
  - **O cuidado:** hoje, dois lugares citam de propósito um item que não existe: o TD-0016 diz que veio do TD-0006, e os testes da própria checagem usam o TD-0001 como exemplo.
- Prioridade sugerida: média (junto com a P-0082 e a P-0083, que mudam a mesma checagem)
- Status: aceita na consolidação de 2026-12-27, com o dono escolhendo "Aceito (Recomendado)", para a fatia 10.
- Destino: uma tarefa da fatia 10, junto com a P-0082 e a P-0083, depois da tarefa que corrige os três comentários do código (a [P-0080](#p-0080-os-achados-menores-da-revisão-da-fatia-9)). A trava volta ao dono na spec.
- Feita na T06 da fatia 10 (2026-12-28). O "Agora" tem no máximo 3.000 caracteres: o de hoje tem 2.133, e o da fatia 5, quando ele já crescia, tinha 5.481. Uma citação de um item que saiu da tabela é recusada em todo arquivo do repositório, fora os que contam o que já foi; o índice dos ADRs e o das cópias da central também são conferidos. As exceções são três, com o motivo de cada uma na própria checagem: o TD-0006, no TECH_DEBT, e o TD-0001 e o TD-0002, nos exemplos dos testes dela. Um teste recusa uma exceção que não serve mais. O limite: só o "Agora" é medido, e o aviso do início da sessão mostra também a "Próxima ação".

### P-0084: cada área do Kit usada também pelo "outro jogo" dos testes
- Origem: escada de erros, na retrospectiva da fatia 9 (o erro voltou com as regras valendo)
- Tipo: trava (`scripts/checks/` e `tests/architecture/OtherGame/`)
- Evidência: pela quarta vez, só a revisão viu o MU perto demais da Engine ou do Kit (INV-03): as fatias 3, 4 e 7, que deram a P-0031, a P-0041 e a [P-0056](#p-0056-os-números-do-jogo-procurados-na-engine-e-no-kit-também-nos-testes), e a fatia 9 (achados I-1 e I-2). Nela, os testes da busca no Kit usavam os custos do MU, e o do "outro jogo" passaria com eles.
  - **Por que não procurar os números pequenos:** medido em 2026-12-27, com um roteiro que lista os arquivos da Engine e do Kit que juntam quatro ou mais dos números do andar. No commit de antes da correção, ele acha três, um deles o do achado; hoje, acha dois, que a revisão leu sem acusar. O 5, o 7 e o 50 aparecem em qualquer teste, e a checagem erraria mais do que acertaria.
  - **A proposta:** a checagem `architecture` recusa uma área do Kit, declarada no `Kit/GridRpg/areas.txt`, que o "outro jogo" (`tests/architecture/OtherGame/`) não usa. O teste de cada área mostra um caso em que os números do MU dão outro resultado, e o revisor confere essa parte.
  - **Hoje:** as duas áreas, `Grid` e `Movement`, já são usadas. O M3 traz mais, como a câmera e a luz em grade, cheias de números do original.
- Prioridade sugerida: média (antes da primeira área nova do Kit)
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceitar as quatro (Recomendado)", para a fatia 10.
- Destino: uma tarefa da fatia 10, antes da primeira área nova do Kit. As duas travas voltam ao dono na spec.
- Feita na T09 da fatia 10 (2026-12-28). O "outro jogo" usa uma área quando um arquivo dele inclui um cabeçalho público dela. As áreas saem das pastas, que a checagem já compara com o `areas.txt`: assim, uma área sem linha na lista também é vista. O "outro jogo" não precisou mudar: na `Grid` e na `Movement`, os números do MU já dão outro resultado nos testes dele. A parte que a máquina não vê está em ["Padrões da casa"](CONVENTIONS.md#padrões-da-casa), que o revisor lê, e no começo do `Kit/GridRpg/areas.txt`, em que mexe quem cria uma área. O limite: ela não vê uma peça nova numa área já usada, nem a Engine.

### P-0083: o passo a passo do dono com uma tabela do que foi rodado antes
- Origem: escada de erros, na retrospectiva da fatia 9 (o erro voltou com a regra valendo)
- Tipo: regra e trava (`templates/report.md`, `.claude/skills/fechar/` e `scripts/checks/`)
- Evidência: o passo a passo do dono prometeu o que não acontece nas fatias 1 (achado 11), 7 (erro 5) e 8 (erro 5), o que deu a [P-0070](#p-0070-o-passo-a-passo-do-dono-rodado-antes-pela-ia-com-o-que-ela-viu): rodar antes e dizer o que não deu para rodar. Na fatia 9, a regra pegou um engano da spec antes do dono (a hora de fuzzing nos checks do PR), mas outro passou: o report dizia que a marca de outro jogador andaria igual com o cliente do MuMain, e isso só tinha sido visto com o próprio Nexum. O dono viu os pulos ([TD-0085](TECH_DEBT.md)). O texto não obrigava a olhar caso por caso.
  - **A proposta:** o report tem uma tabela, "O ensaio do seu teste", com uma linha para cada passo e cada caso opcional: rodado antes ou não, e o que foi visto. A checagem `docs` recusa um passo numerado sem a linha dele, nas fatias concluídas a partir da 10.
  - **O limite:** a máquina confere que a linha existe, e não que ela diz a verdade. Os casos opcionais ficam com o texto do modelo e com quem escreve o report.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceitar as quatro (Recomendado)". A tabela está no modelo do report desde ela; a checagem e a frase do `/fechar` são da fatia 10.
- Destino: a seção "O que você deve testar" do modelo do report (`templates/report.md`), aplicada; e uma tarefa da fatia 10, junto com a P-0082, que muda a mesma checagem. As duas travas voltam ao dono na spec.
- Feita na T06 da fatia 10 (2026-12-28). A linha de um passo tem só o número dele na coluna "Passo" e algo escrito em cada coluna: "3, o caso opcional" e "1 a 4" não valem pela linha de um passo, e dois passos com o mesmo número pedem duas linhas. O limite: um passo sem número não é visto, e por isso o modelo e o `/fechar` pedem o passo a passo numerado.

### P-0082: a checagem `docs` conferir as etiquetas durante a fatia, e não só no fim
- Origem: escada de erros, na retrospectiva da fatia 9 (segunda ocorrência)
- Tipo: trava (`scripts/checks/`)
- Evidência: a checagem liga cada critério ao teste dele só quando a spec está `concluida`, e o erro só aparece no fechamento:
  - na fatia 2, ela recusou o fechamento, porque o CA-11 estava provado por testes em Python, que ela não lia (a P-0024 corrigiu o lugar, e não o momento);
  - na fatia 9 (achado I-4), as duas etiquetas do CA-03 estavam num lugar que ela não liga ao teste desde a T03, e só a revisão viu, 23 tarefas depois. O achado M-18 é do mesmo tipo: ela não lê as etiquetas dos `CMakeLists.txt`, e a cena de prova pode sair sem ela ver.
  - **A proposta, em duas partes:**
    1. com a spec `em-andamento`, a checagem faz as mesmas perguntas do fechamento para cada critério cujas tarefas já estão todas `[x]` no `tasks.md`. Os critérios que o quadro "Testes" do plano prova por verificação manual ficam para o report;
    2. ela lê também as etiquetas dos `CMakeLists.txt`.
  - **O cuidado:** uma tarefa cita o critério que ela começa, e não só o que ela termina. A checagem só cobra quando a última tarefa que cita o critério termina.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceitar as quatro (Recomendado)", para a fatia 10.
- Destino: uma das primeiras tarefas da fatia 10, para valer já nos critérios dela. A trava volta ao dono na spec.
- Feita na T04 da fatia 10 (2026-12-28). A leitura dos `CMakeLists.txt` achou 10 etiquetas das fatias 4 a 9 no meio do texto de um comentário, onde não contavam para teste nenhum, e uma da fatia 8 na cena de prova que hoje é da fatia 9. As 10 foram para antes do teste delas, a última saiu, e a checagem passou a recusar os dois casos. Um critério é provado à mão quando a coluna "Como é provado" começa com "verificação manual". O limite: ela confere que há pelo menos um teste com a etiqueta e que cada etiqueta está num programa citado, e não que cada programa citado tem a sua.

### P-0081: o servidor de verdade testado cedo, na tarefa que envia algo novo
- Origem: escada de erros, na retrospectiva da fatia 9 (três ocorrências na mesma fatia)
- Tipo: regra
- Evidência: na fatia 9, os testes em memória passaram, e o OpenMU de verdade mostrou depois três defeitos no andar:
  - na T22, a primeira ordem depois da entrada saía antes de o servidor mostrar o personagem no mapa;
  - na T24, um pedido que chegava atrasado fazia o seguinte ser corrigido;
  - na revisão (achado I-5), dois cliques no mesmo passo davam 22 correções em 404 pedidos. O plano dizia "nenhum aviso" para esse caso, sem ninguém ter medido.

  O servidor de mentira respondia sempre na hora. O pedido de andar nasceu na T12 e só chegou ao servidor de verdade na T22: 23 casos de teste mudaram depois disso, e os 30 minutos andando foram refeitos desde o começo.
  - **A proposta:** a tarefa que cria uma mensagem nova para o servidor a prova no OpenMU local antes das tarefas que dependem dela, e o servidor de teste ganha o que foi visto lá. O plano só promete o que já foi medido.
  - **O limite:** uma máquina não sabe quando um caso foi medido. O servidor de teste que anda no próprio ritmo (`ServerWithItsOwnPace`, no `HeroWalkTest.cpp`) já corrige como o OpenMU e fica de modelo para o M4 e o M5.
- Prioridade sugerida: alta no M4 e no M5, que trazem a troca de mapa e o ataque
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada nela.
- Destino: a seção "Riscos" do modelo do plano (`templates/plan.md`).

### P-0080: os achados menores da revisão da fatia 9
- Origem: a revisão da fatia 9, em 2026-12-27, com cinco revisores; cada achado está no [report da fatia](../specs/0009-andar/report.md#revisão)
- Tipo: fatia (uma tarefa de arrumação), com três partes em travas (`scripts/dev.py`, `scripts/checks/` e `.claude/hooks/`)
- Evidência: nenhum destes muda o que o personagem faz, e nenhum esconde um erro de hoje. Eles ficaram fora da revisão, que só corrigiu os importantes:
  - **um aviso errado no painel Mapa** (`HeroOrders::WhyNot`): se a releitura do mapa do personagem falha, o clique diz "outro estado do mapa dele", e não que a grade falta. Só acontece com o cache refeito com o programa aberto;
  - **textos que dizem outra coisa que o código:** a mensagem do ponto de controle depois de "a tick without events" (`ReplayServer.cpp`), que desde a T15 é "without events or commands"; quem usa as sementes (`RecordingSeeds.hpp`) e a gravação de referência (o README dela, sem o `MapSessionTest.cpp`); "as duas partes do tick" do `OnlineWalkTest.cpp`, que são três; o CA-12 que falta no comentário do `CMakeLists.txt` dos testes do Kit; a medida velha do TD-0039; de quem é a grade entregue no passo 4, na ARCHITECTURE; as paradas da fatia na linha do histórico do STATUS; a frase "A conta é o pior caso" da página [Kit: Movement](modules/kit-movement.md), porque o servidor ainda pode levar até um passo a mais, dentro da tolerância dele; e uma linha de 174 colunas no `Games/MuOnline/CMakeLists.txt`;
  - **registros que faltam:** os 10 segundos de espera do andar no TD-0027, a correção que põe o personagem na célula na hora, sem deslizar como no original, no ADR 0056 ou no TD-0083, e a fonte da coluna 169, a última da zona segura, no `WalkOnTheServer.cmake`;
  - **cópias:** o texto "(x, y)" de uma célula, em cinco lugares, e a conta do passo entre duas células, em três. Cabem na [P-0066](#p-0066-juntar-as-cópias-escritas-com-outras-palavras-que-a-checagem-não-vê);
  - **testes:** uma conferência vazia no `PredictedWalkTest.cpp`, três casos que afirmam uma ausência sem mostrar antes a presença ([P-0069](#p-0069-o-teste-que-diz-que-algo-não-acontece-mostra-antes-que-sabe-vê-lo)), e a etiqueta do CA-12 num caso que prova outra coisa, a célula de fora do mapa;
  - **o tamanho de duas peças:** o `OnlineClient`, que cuida da fila, da visão e dos andares, e o `Builder.one` do `dev.py`. O primeiro vale separar antes do ataque, no M5;
  - **as travas:** a checagem `docs` não lê as etiquetas dos `CMakeLists.txt`, então uma cena de prova pode sair sem ela ver; a guarda do terminal não vê um `ctest` dentro de um `bash -c` e recusa o do profiler com um conselho que não serve; e duas partes do `dev.py one` não têm teste;
  - **o guia do dev** não avisa, na seção dos testes com o servidor, que a caminhada pode falhar num servidor recém-ligado ([P-0079](#p-0079-o-personagem-que-nasce-numa-célula-bloqueada-fica-parado-sem-ninguém-o-ver)).
  - **O custo:** a mensagem do `ReplayServer.cpp` é compilada no alvo `muonline_recording`, que rodaria a hora de fuzzing de novo; ela vale juntar com a próxima mudança do replay.
- Prioridade sugerida: baixa (decidir na `/retrospectiva` da fatia 9; os textos e os registros cabem no `/consolidar`, que vem logo depois)
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceito (Recomendado)", dividida.
- Destino: quatro lugares:
  - **o `/consolidar` depois da fatia 9:** os textos da documentação (a ARCHITECTURE, o STATUS, a página [Kit: Movement](modules/kit-movement.md), o TD-0027, o TD-0039, o README da gravação de referência e o aviso do guia do dev) e a correção sem deslizar no TD-0083, e não no ADR 0056, porque um ADR não é editado. **Feito na consolidação de 2026-12-27;**
  - **a fatia 10:** o aviso errado do painel Mapa, os comentários no código e nos `CMakeLists.txt` (também os três que citam o TD-0043, que saiu na fatia 4: o `CMakeLists.txt` do `Engine/Animation`, o `KeyPoseTest.cpp` e o `ApproximateNormalsTest.cpp`), a fonte da coluna 169 e os testes, numa tarefa só; as cópias, com a P-0066; e as travas, cada uma com a tarefa da mesma trava (a etiqueta nos `CMakeLists.txt`, com a P-0082; a guarda do terminal, com a P-0074; e os testes e a função longa do `dev.py`, com a P-0076). **A parte do `dev.py` foi feita na T01 (2026-12-27), a da guarda do terminal, na T03, a etiqueta nos `CMakeLists.txt`, na T04, e o aviso, os comentários, a coluna e os testes, na T05 (2026-12-28). A coluna estava errada: a zona segura vai até a 172, no servidor e no cliente. As cópias foram juntadas na T11 (2026-12-28), com o resto da P-0066. O "(x, y)" estava em sete arquivos do módulo MU, e não em cinco, e também dentro das frases de três painéis. Nada mais falta da parte da fatia 10;**
  - **a próxima mudança do replay:** a mensagem do `ReplayServer.cpp`, que pede a hora de fuzzing do `muonline_recording`. **Feita na T11 da fatia 10** (2026-12-28), e a hora passou na T28;
  - **antes do ataque, no M5:** a divisão do `OnlineClient`.

### P-0078: tirar da ferramenta do mapa o desenho de quem anda sem um cliente online
- Origem: fatia 9, T21, em 2026-12-26, com a cena de prova nova
- Tipo: tarefa pequena (código sem uso)
- Evidência: até a T21, a cena de prova do mapa era o único lugar do programa com uma sessão e sem um cliente online. Nela, quem andava aparecia já no destino, com uma linha desde a origem. A cena agora tem um cliente, e o programa não chega mais a esse caso.
  - **O que ficou sem uso no programa:** o `ObjectPlace::cameFrom`, o `ObjectMark::from`, o `DrawWalk` e o texto "Anda da célula" do Inspetor. Só os testes que dão os eventos sem um cliente, quase todos da fatia 8, ainda passam por eles.
  - **Por que não na T21:** tirar isso muda os testes que conferem a linha e o texto, e não muda a imagem. A tarefa era só a cena.
- Prioridade sugerida: baixa (nada aparece errado; é código a menos para manter)
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceito (Recomendado)", para a fatia 10.
- Destino: uma tarefa pequena da fatia 10, antes de a ferramenta do mapa ganhar o 3D.
- Feita na T07 da fatia 10 (2026-12-28), sem mudar a imagem aprovada. Saíram os quatro. Conferido no código antes: com um cliente online, todo objeto na visão tem a caminhada dele, e a sessão e a gravação só entram no mundo uma vez; sem um cliente, o programa mostra um mundo vazio. Saiu também a regra que escondia a direção de quem andava sem um cliente, que valia até a fatia 9: agora é a mesma de uma sessão sem a grade do mapa, a direção que o servidor disse.

### P-0077: o `muonline_tests` com os sanitizers perto do limite de tempo no computador do dono
- Origem: fatia 9, T16, em 2026-12-26, em quatro `verify` seguidos que falharam por tempo
- Tipo: decisão (o limite está no `CMakePresets.json`, uma trava) ou uma tarefa pequena (dividir o programa)
- Evidência: nos quatro `verify` da T16 que chegaram a ele, o `muonline_tests` com os sanitizers foi encerrado pelo limite de 300 s de cada teste, já no fim da lista de casos.
  - **Não foi a T16:** os 21 casos novos dela somam 1,0 s com os sanitizers, e os 151 da fatia 8 levam 113,0 s com o código dela e 112,2 s sem ele. O programa inteiro, sozinho, leva de 273,9 a 279,2 s aqui. Sem os sanitizers, ele leva 102,9 s sozinho e 124,8 s ao lado dos outros.
  - **Na CI, sobra tempo:** o mesmo programa levou 73,9 s no Windows com os sanitizers, na T14. Por que aqui ele é quase quatro vezes mais lento não foi investigado. Os casos mais lentos por fatia são os da ferramenta do mapa, que desenham na placa e abrem janelas.
  - **O risco:** cada tarefa põe mais casos nesse programa, e o `verify` passa a falhar conforme o que mais o computador faz, sem nada errado no código. Uma falha assim custa um `verify` inteiro, e quem se acostuma com ela pode deixar passar um teste que travou de verdade.
  - **Três saídas:**
    1. medir por que é tão lento aqui e corrigir a causa;
    2. dividir o programa, com os testes das ferramentas de autoria num programa próprio, que roda ao lado do outro. Os quadros "Testes" das fatias 7 em diante citam o `muonline_tests`, e a checagem `docs` confere isso ([P-0050](PROPOSALS.md)): a divisão mexe neles ou na checagem;
    3. subir o limite só do build com os sanitizers. É uma linha, mas um teste travado demora mais para aparecer.
  - **O que já foi feito:** a saída 3, só no build do Windows, de 300 para 600 s, escolhida pelo dono em 2026-12-26 ("A. Subir para 600 s (Recomendado)") e aplicada na T16. No `verify` que passou com ela, o programa levou 336,3 s. A causa da lentidão continua sem resposta: as saídas 1 e 2 ficam para a retrospectiva.
- Prioridade sugerida: média (o programa usa pouco mais da metade dos 600 s; a causa, e o tempo que ela custa a cada `verify`, continuam)
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceito (Recomendado)", para a fatia 10: a saída 1, medir a causa.
- Destino: uma tarefa da fatia 10, antes dos testes novos do desenho em 3D: medir por que o programa é quase quatro vezes mais lento no computador do dono e corrigir a causa. Se não houver o que corrigir, a escolha entre a saída 2 (dividir o programa) e deixar como está volta ao dono, com os números. No último `verify` da fatia 9 com o tempo anotado, ele levou 414 s dos 600 s.
- Feita na T08 da fatia 10 (2026-12-28). **A causa:** o programa abria 285 dispositivos de vídeo, um ou mais por caso que desenha. Aqui, quem abre é o driver da placa de verdade, e os detectores de memória anotam cada pedaço de memória que ele pede e devolve, com a lista de quem chamou: isso é três quartos do tempo da abertura, que leva cerca de 103 ms sem eles e 490 ms com eles. A CI do Windows não tem placa, e a dela é imitada por software.
  - **O que mudou:** os casos do mapa e do visualizador que desenham sem janela dividem um dispositivo por arquivo de teste, o que tira 165 aberturas; e a imagem lida da placa é copiada de uma vez, e não ponto por ponto. Nos mesmos 36 casos, com os sanitizers: 49,0 s antes, 39,5 s só com a cópia e 14,8 s com as duas.
  - **O programa inteiro, sozinho neste computador:** com os sanitizers, 373,8 s antes e 240,2 s depois; sem eles, 129,8 e 87,4 s. Os dois rodaram um atrás do outro. Um par anterior deu 350,7 e 226,8 s.
  - **A independência dos casos:** com 10 erros postos de propósito no desenho, as listas dos casos que falham são iguais com um dispositivo por caso e com um por arquivo. Os 168 casos passaram também em 4 ordens sorteadas com um dispositivo só para todos.
  - **O que não era:** o antivírus (as chamadas de arquivo, onde ele seguraria o programa, somam no máximo 3,4% do tempo), os núcleos (14,1 s com 12, 14,3 com 4 e 15,2 com 2, porque o programa usa quase sempre um só), as bibliotecas do driver lidas de novo (467 contra 491 ms por abertura) e a camada de outro programa que o Vulkan carrega sozinho (487 e 504 ms com ela, 448 e 544 ms sem ela).
  - **O que sobra:** cerca de metade do tempo é dos 4 arquivos que abrem a janela de verdade do `MuClient`, com 72 aberturas. Elas ficam, porque são o que esses testes provam. Se um dia faltar tempo, encurtar a lista de quem chamou de 30 para 10 níveis leva os casos de janela de 30,2 para 21,3 s, mas o aviso de um erro de memória diria menos sobre a origem dele. Por isso não foi feito. O limite de 600 s continua.

### P-0076: um build num console em UTF-8 deixa objetos que nunca mais são refeitos
- Origem: fatia 9, T13, em 2026-12-25, ao procurar por que um teste que ninguém mexeu caiu
- Tipo: trava (`scripts/dev.py`, com os testes dele)
- Evidência: o `muonline_tests` caiu com uma falha de memória num teste da fatia 8, e o `dev.py one` dizia que não havia nada a compilar. O objeto desse teste era de antes da mudança num cabeçalho que ele usa. No registro do ninja, 21 objetos do módulo MU, todos feitos entre 16:45:57 e 16:46:26, no meio da T12, estavam com zero dependências, e mais um, o do teste do cache real, das 15:31:57.
  - **A causa, conferida com um exemplo mínimo:** o Visual Studio daqui fala português, e o ninja descobre os cabeçalhos de cada arquivo por uma linha dele, "Observação: incluindo arquivo:". O CMake guardou essa linha nos bytes da página de código 850. Num console em UTF-8 (65001), o compilador a escreve com outros bytes, o ninja não a reconhece, e o objeto fica sem dependências. Dali em diante, mudar um cabeçalho não o refaz.
  - **Quem fez esses builds:** não dá para provar. O horário bate com o `stop-check.ps1` da [P-0075](PROPOSALS.md), que liga o UTF-8, e o console do PowerShell das sessões também está em UTF-8.
  - **O risco:** um objeto velho junto de outros novos cai sem motivo, como aqui, ou passa num teste sem provar o código de agora. A CI não sofre disso, porque compila tudo do zero.
  - **A proposta:** o `dev.py` compila sempre do mesmo jeito, seja qual for o console. Duas saídas para a tarefa medir: pedir ao compilador os textos em inglês (`VSLANG=1033`), que têm os mesmos bytes nas duas páginas, se o pacote de idioma estiver instalado; ou fixar a página de código do console durante o build. Nos dois casos, depois de compilar, o `dev.py` pergunta ao ninja se algum objeto que inclui um cabeçalho ficou sem dependências, e falha dizendo qual.
  - **O conserto à mão, até lá:** o `ninja -C build/windows-dev -t deps` mostra os objetos com `#deps 0`. Marcar a fonte de cada um como mudada, sem editá-la, e compilar de novo pelo Bash resolve. Duas fontes não incluem nada e ficam sempre com zero: `FailingSeedTarget.cpp` e `UseAfterFree.cpp`.
- Prioridade sugerida: alta (o `verify` pode dar um resultado que não é o do código de agora)
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceito (Recomendado)", para a fatia 10.
- Destino: a primeira tarefa da fatia 10, porque todo resultado do `verify` depende dela. A trava volta ao dono na spec dela. Até lá, o `dev.py` roda pelo Bash.
- Feita na T01 da fatia 10 (2026-12-27), com a primeira saída, o inglês (`VSLANG=1033`), e a pergunta ao ninja ([guia do dev](setup/DEV.md#quando-o-verify-cai-sem-erro-no-código)). A página fixa não bastava: numa pasta configurada num console em UTF-8, o próprio CMake grava a linha com os bytes trocados. Uma correção da evidência: o `FailingSeedTarget.cpp` inclui, sim, cabeçalhos, mas só os do compilador, que o ninja deixa de fora.

### P-0075: o build do fim do turno só quando a própria sessão mudou o código
- Origem: a sessão que coordena a fatia 9, em 2026-12-25, durante a T12; o segundo efeito foi achado na T13
- Tipo: trava (`.claude/hooks/stop-check.ps1` e `scripts/dev.py`, com os testes deles)
- Evidência: na fatia 9, uma sessão coordena e outra faz a tarefa, as duas na mesma pasta. Durante a T12, cada resposta da coordenadora ao dono disparou o `stop-check.ps1` dela. Ele viu os arquivos ainda não gravados da T12, rodou o build e as checagens na mesma pasta, acusou erros de um trabalho pela metade e reescreveu o `build/dev-last.log` da T12.
  - **A causa, pela leitura do código:** o hook pergunta ao Git se há alguma mudança na pasta, e não se foi a sessão dele que a fez. Com qualquer `.cpp`, `.hpp` ou `CMakeLists.txt` mudado, ele roda o `py scripts/dev.py build`. O `dev.py` também não sabe se outro já está rodando na mesma pasta.
  - **O risco:** dois builds ao mesmo tempo na mesma pasta podem estragar um `verify`, e a sessão que coordena recebe de volta erros que não são dela para corrigir.
  - **O segundo efeito:** o hook liga o UTF-8 no console antes de compilar, e um build assim deixa objetos sem dependências ([P-0076](PROPOSALS.md)).
  - **A proposta, em duas partes:**
    1. o hook só roda o build e as checagens se a própria sessão editou algum dos arquivos mudados. O Claude Code entrega ao hook o caminho do histórico da sessão, onde estão as edições dela. Sem conseguir ler o histórico, ele faz o que faz hoje;
    2. o `dev.py` marca a pasta de build enquanto roda, e um segundo comando que compila espera ou para com um aviso claro. A marca some se o programa cair.
  - **O cuidado:** a trava não pode enfraquecer para quem trabalha sozinho. Os testes precisam ter a sessão que editou, a que não editou, um arquivo mudado por um comando de terminal e a marca de um `dev.py` que caiu.
  - **O limite:** uma edição feita por um roteiro no terminal não aparece no histórico como uma edição de arquivo. Na dúvida, o hook roda.
- Prioridade sugerida: média (acontece em toda fatia com o `/orquestrar`; até lá, a coordenadora não grava arquivos nem roda o build enquanto uma tarefa corre, mas o hook dela roda sozinho)
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceito (Recomendado)", para a fatia 10.
- Destino: uma das primeiras tarefas da fatia 10, logo depois da P-0076, que acaba com o segundo efeito. As duas travas voltam ao dono na spec dela. Até lá, a sessão que coordena continua sem gravar arquivos enquanto uma tarefa corre.
- Feita na T02 da fatia 10 (2026-12-27). Um arquivo é da sessão se ela o editou, ou se ele mudou pela última vez enquanto um comando dela rodava. Nos 42 turnos reais em que uma sessão que coordena terminou com mudanças de outra na pasta, o build cairia de 34 para 12. Os 12 que sobram são dúvidas: um roteiro em segundo plano ou uma cópia de arquivos. A marca é do sistema, que a tira quando o processo termina, e o segundo comando para, em vez de esperar. O limite: um roteiro que copia, por cima de um arquivo, outro mais antigo que a sessão não escreveu, sem uma palavra de cópia no comando, não deixa rastro.

### P-0074: a guarda da central ver também o acesso pelo terminal com o caminho numa variável
- Origem: a sessão que coordena a fatia 9, em 2026-12-25, ao conferir o aviso da P-0073
- Tipo: trava (`.claude/hooks/guard-central.ps1`, com os casos em `tests/hooks/guard-central.tests.ps1`)
- Evidência: todo acesso à central pelo terminal é proibido ([ADR 0027](adr/0027-central-de-conhecimento-e-sala-limpa.md)), e um passou. A sessão comparou a cópia da spec de referência com a da central por um comando do PowerShell (`git diff --no-index`), com o caminho lido do `.claude/central.local.json` para uma variável. O mesmo acesso, com o caminho escrito no comando, foi bloqueado logo depois. Foi só leitura, e só da pasta `docs/specs/` da central; o acesso não foi repetido para testar.
  - **A causa, pela leitura do código:** para o terminal, a guarda só procura o nome da pasta da central no texto do comando, e as buscas recursivas a partir de uma pasta acima dela. Um caminho que o próprio comando lê de um arquivo não aparece no texto. Nenhum caso dos testes cobre isso.
  - **O risco:** do mesmo jeito, um comando chegaria à pasta do código do MuMain (INV-16), que a guarda existe para fechar.
  - **A proposta:** recusar também o comando de terminal que lê o `.claude/central.local.json`, com o mesmo aviso de hoje, que manda usar o Read, o Grep ou o `/consultar-central`. As skills já leem esse arquivo com o Read, e nenhum uso do guia do dev o lê pelo terminal.
  - **O cuidado:** uma mensagem de commit ou uma busca que só cite o nome do arquivo continua passando, como na guarda da [P-0072](PROPOSALS.md), e os testes têm esses casos.
  - **O limite:** um roteiro gravado num arquivo, que leia o caminho por conta própria, continua fora da vista do hook. A regra escrita vale também para ele.
- Prioridade sugerida: média (a regra já proíbe, e o bloqueio só falha para quem lê o caminho de um arquivo; cabe junto com a próxima mudança em `.claude/hooks/`)
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceito (Recomendado)", para a fatia 10.
- Destino: uma das primeiras tarefas da fatia 10, junto com a parte da guarda do terminal da P-0080. A trava volta ao dono na spec dela.
- Feita na T03 da fatia 10 (2026-12-28). Nos 18.283 comandos de terminal das sessões passadas, a guarda nova recusa os 42 que liam o arquivo local e deixa passar todos os que só citavam o nome dele. Não era um caso raro: muitas sessões começavam por essa leitura, que agora é da ferramenta Read. O limite: além do roteiro gravado num arquivo, ela não vê uma busca na pasta `.claude/` inteira, que mostra o caminho sem citar o arquivo.

### P-0073: trocar a cópia da spec de referência pela versão da central de 2026-12-24
- Origem: o hook do início da sessão, em 2026-12-25, na fatia 9 antes da T01 ("a spec de referencia mudou na central")
- Tipo: doc (a cópia em `docs/referencia/` é uma trava)
- Evidência: a central corrigiu 6 linhas da spec, com as respostas de 2026-12-24 sobre os atributos do terreno. A conta vem da comparação inteira que a sessão que coordena fez (P-0074), e as 6 linhas foram conferidas uma a uma com as ferramentas de leitura. As duas versões têm 3.232 linhas:
  - **I.3.2, a tabela das flags (linhas 321 a 323):** o `TW_CAMERA_UP` afasta a câmera cerca de 2 células, em vez de subi-la, e ninguém o liga; o `TW_NOATTACKZONE` é uma barreira de projétil nas muralhas do cerco e nunca é ligado; e o `TW_ATT1` a `TW_ATT7` não têm uso no jogo;
  - **I.3.2, a contagem dos arquivos (linha 326):** 47 de 59 com 2 bytes por célula, no lugar de 51 de 61. É a medição nova que a fatia 8 pediu e já usa;
  - **Parte VIII, a tabela das lacunas (linhas 2957 e 2968):** a pergunta sobre essas flags e a do `ChangeTerrainAttributes` no S6 original estão respondidas; do `TW_ACTION`, só uma parte é conhecida.

  **Nada disso muda o andar:** as seções dele (I.13.8, IV.15.1 e IV.15.2) são iguais nas duas versões. As flags que mudaram não vêm do arquivo do mapa, e a busca usa a regra do servidor, em que só os valores 0 e 1 deixam passar. Nenhuma decisão da Parte II está entre as 6 linhas.
  - **A proposta:** trocar a cópia inteira no `/consolidar` que vem depois da fatia 9, antes do M3, com o hash, a data e a linha nova no [README da referência](referencia/README.md). O front matter da central ainda diz `atualizado: 2026-12-09`: antes da troca, o dono confirma na central que a versão está num commit, que o README registra.
- Prioridade sugerida: baixa (até a troca, o hook repete o aviso em cada sessão, e a fatia 9 segue sem ela)
- Status: aceita na retrospectiva da fatia 9 (2026-12-27), com o dono escolhendo "Aceito (Recomendado)".
- Destino: aplicada na consolidação de 2026-12-27, com a confirmação do dono em cada trecho. A evidência acima ficou para trás: antes da troca, a central respondeu também sobre o chão e os objetos de Lorencia, no commit `3edf651cb`, e mudaram também a I.3.3, a I.4, a I.5, a **D-09**, a IV.5, a IV.7.6, a IV.8, a IV.17, a V.2.3, o Apêndice C, a Parte VIII e o Apêndice G. A D-09 ganhou a escolha da luz das encostas no modo Classic, e o [ADR 0057](adr/0057-render-forward-e-luz-das-encostas.md), aprovado pelo dono ("Aprovo o ADR (Recomendado)"), substitui o 0030. Depois da troca, o hook do início da sessão confirmou que a cópia é igual à da central, e o hash novo está no [README da referência](referencia/README.md).

### P-0079: o personagem que nasce numa célula bloqueada fica parado, sem ninguém o ver
- Origem: fatia 9, T23, em 2026-12-26, ao gravar a sessão de referência no OpenMU local
- Tipo: decisão (quando fazer) e, depois, uma tarefa pequena
- Evidência: num servidor recém-ligado, a `test0Dk` nasceu em (142, 127), dentro da estátua do meio de Lorencia. O pedido de andar ficou sem resposta, o personagem voltou para a estátua, e a `test1Dk` nunca apareceu para ela. Em outras duas entradas, foi a `test1Dk` que nasceu numa célula bloqueada, em (148, 125) e em (149, 124): ela apareceu para a `test0Dk` e sumiu no mesmo tick, com o programa dela ainda no mundo.
  - **A causa, no código do OpenMU** (`PlayerMapTransitions.cs`, MIT) **e no log do cliente:** o servidor sorteia a célula na área da cidade, de (133, 118) a (151, 135), sem olhar se dá para andar nela. Quando não dá, ele tira o personagem do mapa, manda a mensagem da troca de mapa (`C3 1C 0F`) com a célula nova e só o põe de volta depois do aviso de pronto (`C1 F3 12`). O cliente ignora essa mensagem, que é do M4 ([TD-0078](TECH_DEBT.md)), e o log dele diz "ignored a packet the client does not know, C3 1C".
  - **Com que frequência:** 52 das 342 células dessa área são bloqueadas, cerca de 1 em cada 7. Só acontece na primeira entrada de um personagem depois de o servidor ligar, porque depois ele volta aonde parou.
  - **O que isso atrapalha hoje:** o teste do dono na fatia 9, os 30 minutos da T24 e o `openmu_muclient_walks`, que podem falhar por isso sem defeito no andar. Não estraga nada: ligar o servidor de novo e entrar outra vez sorteia outra célula.
  - **Duas saídas:**
    1. esperar o M4, que já traz a troca de mapa inteira, com a época nova e a carga do mapa. Até lá, o roteiro do teste do dono diz como reconhecer o caso, e o guia do dev já diz isso para a gravação;
    2. tratar agora só a troca para o mesmo mapa: ler a célula nova, pôr o personagem nela e responder o aviso de pronto. É menor, mas mexe na tradução, na sessão e no que o replay confere, e o M4 refaz uma parte.
- Prioridade sugerida: média (recomendo a saída 1; decidir antes do teste do dono na fatia 9)
- Status: aceita em 2026-12-26, com o dono escolhendo "Deixar para o M4. Até lá, religa-se o servidor quando acontecer; nada muda no código agora", a saída 1.
- Destino: o M4, com a troca de mapa inteira ([TD-0078](TECH_DEBT.md)). Até lá, quem vê o caso liga o servidor de teste de novo, e o passo a passo do teste do dono na fatia 9 diz como reconhecê-lo.

### P-0072: rodar um alvo ou um teste só pelo `scripts/dev.py`, e o jeito errado bloqueado
- Origem: escada de erros, na retrospectiva da fatia 8 (terceira ocorrência)
- Tipo: trava (`scripts/dev.py` e `.claude/hooks/guard-bash.ps1`, com os testes deles)
- Evidência: o `cmake`, o `ctest` ou um programa de teste rodado fora do ambiente que o `scripts/dev.py` prepara, de novo:
  - na fatia 3, um `cmake --build` direto estragou a pasta de build, como dizem as notas do `tasks.md` dela;
  - na fatia 6 (T07, erro 5 do report), outro apagou a configuração de `build/windows-dev`;
  - na fatia 8 (erro 9 do report), os testes com sanitizers rodados à mão abriram uma janela de erro do Windows na tela do dono.

  O `scripts/dev.py` só compila e testa tudo. Para um alvo só, desde a fatia 6 cada sessão escreve de novo um roteiro temporário que importa o `dev.py` ([notas da fatia 7](../specs/0007-fim-do-m1/tasks.md#notas-para-a-próxima-sessão)), e a regra só está nessas notas. A investigação da P-0068, que rodou o mesmo programa 31 vezes, é o tipo de uso que falta.
  - **A proposta:** o `scripts/dev.py` ganha um jeito de compilar um alvo e rodar os testes dele, no build comum ou no com sanitizers, com uma opção para repetir. O `guard-bash.ps1` recusa o `cmake --build`, o `ctest` e os programas de teste de `build/` chamados direto pela IA e diz o comando certo.
  - **O cuidado:** o hook olha só o começo de cada comando, para uma mensagem de commit que cite o `ctest` não ser recusada. O [guia do dev](setup/DEV.md) manda usar o `cmake --build` no profiler, nos shaders e no fuzzing do Linux: esses casos passam pelo `dev.py` também ou ficam fora do bloqueio.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceitar as quatro (Recomendado)", para a fatia 9.
- Destino: uma tarefa da fatia 9, uma das primeiras. As duas travas voltam ao dono na spec dela.
- Feita na T01 da fatia 9 (2026-12-25, `0bccf22`): o `py scripts/dev.py one` ([guia do dev](setup/DEV.md#um-alvo-ou-um-teste-só)), e a guarda do terminal recusa os três jeitos diretos.

### P-0071: o resumo dos tempos de quadro escrito pelo próprio programa
- Origem: escada de erros, na retrospectiva da fatia 8 (o erro voltou com a regra valendo)
- Tipo: fatia (uma tarefa pequena)
- Evidência: números medidos que saíram errados num texto, de novo:
  - na fatia 3, a contagem das sementes no corpo de um commit (T22) e o tamanho do cache, o que deu a P-0032 (o número copiado da saída do comando);
  - na fatia 8 (erro 6 do report), o corpo do commit `8157643` diz que o pior 1% dos quadros foi de 17,1 a 18,2 ms, e o log diz 18,6.

  A P-0032 não bastou porque nenhum comando mostra esse número: o programa escreve um relatório a cada 5 segundos, e quem mede junta 120 deles à parte. A sessão de 30 minutos da fatia 9 teria 360.
  - **A proposta:** no fim, o `MuClient` escreve no log uma linha com o resumo da sessão inteira: os quadros, a média, a faixa do pior 1% entre os relatórios, o maior quadro e os ticks perdidos. O lugar é a peça que as três telas já dividem (`Mu/Foundation/TickReports.hpp`), sem pedir memória no quadro (INV-13).
- Prioridade sugerida: média (antes dos 30 minutos andando da fatia 9)
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceitar as quatro (Recomendado)", para a fatia 9.
- Destino: uma tarefa da fatia 9, antes da medição dos 30 minutos.
- Feita na T05 da fatia 9 (2026-12-25, `07b9a31`): cada uma das três janelas escreve uma linha com todos os quadros quando fecha ([Time](modules/time.md#o-resumo-no-fim)).

### P-0070: o passo a passo do dono rodado antes pela IA, com o que ela viu
- Origem: escada de erros, na retrospectiva da fatia 8 (terceira ocorrência)
- Tipo: skill (trava `.claude/skills/fechar/`)
- Evidência: o passo a passo do teste, escrito na spec antes do código, prometeu o que não acontece:
  - na fatia 1 (achado 11 da revisão), uma mensagem em português que o programa escreve em inglês;
  - na fatia 7 (erro 5 do report), "segundos" para uma importação de cerca de 4 minutos, o que deu a parte da P-0059 sobre os tempos;
  - na fatia 8 (erro 5 do report), três pontos velhos, entre eles monstros que "mudam de lugar" onde só há NPCs parados.

  Nas fatias 7 e 8, o `/fechar` rodou os passos antes e corrigiu tudo no report, e por isso o dono não viu nenhum desses erros. Mas nenhum texto da skill manda fazer isso: depende da sessão.
  - **A proposta:** o passo do report no `/fechar` diz que a IA roda antes cada passo de "O que você deve testar", copia do que viu o que deve aparecer e diz quais passos não pôde rodar. O passo a passo do report vale no lugar do da spec.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceitar as quatro (Recomendado)", para a fatia 9.
- Destino: uma tarefa da fatia 9, junto com as outras travas dela e antes do `/fechar` que a usa. A trava volta ao dono na spec.
- Feita na T04 da fatia 9 (2026-12-25, `cb2dcc4`): o passo do report no `/fechar` dá as três ordens, e um teste confere que elas estão lá.

### P-0069: o teste que diz que algo não acontece mostra antes que sabe vê-lo
- Origem: escada de erros, na retrospectiva da fatia 8 (o erro voltou com as regras valendo)
- Tipo: regra
- Evidência: testes que passavam sem provar o que o nome diz já deram três regras, a P-0020 (o motivo exato), a P-0034 (a sabotagem recompilada) e a P-0045 (o efeito onde o critério diz). Os três da fatia 8 passaram por elas e têm a mesma forma, a de um teste que afirma uma ausência:
  - o achado I-2: "só a marca escolhida tem a moldura" procurava a moldura de um monstro onde fica a de um jogador, e nunca a veria;
  - o achado M-8: o painel sem espaço "para de desenhar", mas o teste só via que o programa continuava;
  - o achado M-14: o objeto "que nenhum tick levou" podia nem existir no caso, e o teste passava do mesmo jeito.

  Quem procura no lugar errado, ou sem a situação criada, também não acha nada.
  - **A proposta:** o mesmo caso mostra primeiro a mesma conferência vendo a coisa quando ela acontece, ou confere que a situação existe. A sabotagem desse teste faz a coisa acontecer. Uma máquina não consegue conferir isso.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada nela.
- Destino: a seção "Testes" da [CONVENTIONS](CONVENTIONS.md#testes).

### P-0068: um teste que trava dizer em qual caso parou
- Origem: o fechamento da fatia 8, em 2026-12-24
- Tipo: bug (`tests/support/DoctestMain.cpp`, e o caso que trava, quando ele aparecer)
- Evidência: no primeiro `verify` do fechamento, o `nexum_platform_tests` com os sanitizers ficou parado até o limite de 300 segundos, e o `verify` falhou. No build comum, minutos antes, ele tinha passado em 1,8 segundo.
  - **Não se repetiu:** o mesmo programa, no ambiente do `scripts/dev.py`, passou 31 vezes seguidas, de 2,6 a 4,1 segundos nas 6 primeiras. O código do `Engine/Platform` não mudou na fatia 8. O computador estava com 1,9 GB de memória livre logo depois da falha. A causa não foi achada.
  - **Por que não dá para saber mais:** a saída gravada acaba no meio de uma linha, no `FileBytesTest.cpp`. Um programa de teste guarda o texto e só o entrega em blocos, então o que faltava se perdeu quando o CTest o parou, e o caso preso pode ser qualquer um depois daquele.
  - **A proposta:** o `main` comum dos testes entregar o texto a cada caso, com o nome do caso antes de ele começar, como o `FuzzSeedMain.cpp` já faz com o nome de cada semente. Se o teste travar de novo, a saída diz qual caso é, e a causa pode ser procurada.
- Prioridade sugerida: média (aconteceu uma vez, e cada vez custa um `verify` inteiro)
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceito (Recomendado)", para a fatia 9.
- Destino: uma das primeiras tarefas da fatia 9, para valer já nos testes dela. O `tests/support/` não é uma trava.
- Feita na T03 da fatia 9 (2026-12-25, `0fccbd5`): cada programa de teste escreve o nome e o arquivo de cada caso antes de ele começar ([guia do dev](setup/DEV.md#testes-sem-as-janelas-de-falha-do-windows)).

### P-0067: a área `MapTool` declarar que usa a época da `Session`
- Origem: a revisão da fatia 8 (achado M-11), em 2026-12-24
- Tipo: decisão (`Games/MuOnline/areas.txt` e o plano da fatia 8)
- Evidência: a cena de prova do mapa tem um servidor próprio, que só diz que está no mundo (`ProofServer`, em `Games/MuOnline/Private/MapTool/MapCapture.cpp`). Ele implementa o contrato do servidor, e uma função dele devolve a `session::SessionEpoch`. O nome chega pelo cabeçalho da `Online`, então a checagem `architecture` não vê, e o [ADR 0053](adr/0053-areas-declaradas-e-vigiadas.md) deixa esse caso com o revisor. A lista de áreas não mostra a ligação, e quem puser o `#include` certo tem o commit recusado.
  - **A proposta:** acrescentar `Session` à linha da `MapTool`, com o comentário "só a época", como a da `World`, e citar isso no plano ou no report. É uma ligação que o plano aprovado não cita, e por isso espera a decisão do dono.
  - **A outra opção:** tirar o `ProofServer` da área, para o `App`, que já usa a `Session`. Muda mais código, sem mudar nada na tela.
- Prioridade sugerida: baixa (nada quebra; a lista só está incompleta)
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceito (Recomendado)", para a fatia 9.
- Destino: a fatia 9, com a proposta, e não a outra opção: a linha da `MapTool` no `areas.txt` ganha a `Session`, com o comentário "só a época", e o plano dela cita a ligação, junto com as que o clique para andar pedir.
- Feita na T11 da fatia 9 (2026-12-25): a linha e o comentário estão no `areas.txt`, e o `MapCapture.cpp` inclui o cabeçalho da época direto.

### P-0065: a checagem `terms` não mandar remover uma exceção que está certa
- Origem: a revisão da fatia 8 (achado M-1), em 2026-12-24
- Tipo: trava (`scripts/checks/nexum_checks/terms_check.py`, com um teste novo)
- Evidência: quando um número do jogo aparece duas vezes no mesmo arquivo da Engine ou do Kit, e a exceção é a da segunda linha, a checagem recusa a primeira, como deve, mas diz também que a exceção "matches nothing" e manda removê-la. O revisor reproduziu o caso numa pasta temporária. Nada passa em silêncio; só a mensagem engana, e quem a seguir apaga uma exceção que o dono aprovou.
  - **A causa:** a `_number_findings` pergunta se o número já foi recusado no arquivo antes de perguntar se a linha tem exceção. A `_binary_findings`, logo acima, faz na ordem certa.
  - **A proposta:** trocar a ordem das duas perguntas e acrescentar o teste com a exceção na segunda linha. O que hoje existe só cobre a exceção na primeira.
- Prioridade sugerida: baixa (hoje, nenhum arquivo tem esse caso)
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceito (Recomendado)", para a fatia 9.
- Destino: uma tarefa da fatia 9, junto com as outras travas dela. A trava volta ao dono na spec.
- Feita na T02 da fatia 9 (2026-12-25, `0bbcaf7`): a `terms` procura a exceção da linha antes de recusar a repetição do número.

### P-0063: o replay que só acha a diferença no último instante termina com erro
- Origem: a T22 da fatia 8, em 2026-12-24, ao levar a sessão do `FoundationApp` para um lugar só
- Tipo: bug (`Games/MuOnline/App/Private/ClientSession.cpp` ou `RecordingTools.cpp`)
- Evidência: quando a janela fecha, o cliente ainda aplica as mensagens que esperavam um tick. Se é nessa hora que o replay acha uma diferença, o log diz o erro, mas o programa termina com 0, como se tudo tivesse sido conferido. A regra da página [MU: Online](modules/mu-online.md#como-usar) é terminar com erro.
  - **Conferido:** com a semente `tick-difference.bin`, parada entre a chegada do grupo do tick 2 e o tick, o `End` escreveu "the tick 2 at 340000 us took 3 events in the recording, but 2 in the replay" e devolveu sucesso.
  - **A causa:** o `RecordingTools::EndSession` supõe que um replay que falhou já terminou o programa. Isso vale no fim de cada quadro, e não nesse caso.
  - **Desde quando:** já era assim antes da T22, que só mudou o código de lugar. Vale para a tela da fundação e para a ferramenta do mapa.
  - **A proposta:** a sessão que falhou ao terminar dá sempre o código de erro, com um teste do caso.
- Prioridade sugerida: baixa (só acontece ao fechar a janela, ou no último quadro do `--frames`, em menos de um tick, 40 ms, antes de uma diferença, e o log já mostra o erro)
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceito (Recomendado)", para a fatia 9.
- Destino: uma tarefa da fatia 9, que já mexe na gravação e no replay por causa dos comandos do jogador ([TD-0038](TECH_DEBT.md)), com um teste que usa a semente `tick-difference.bin`.
- Feita na T06 da fatia 9 (2026-12-25, `2d74210`): a sessão pergunta de novo o estado depois de aplicar o que esperava um tick, nas duas janelas que têm uma ([MU: Online](modules/mu-online.md#como-usar)).

### P-0062: o `verify` avisar do parâmetro com o nome de um campo, como o GCC da CI
- Origem: a T19 da fatia 8 (a sugestão da sessão) e a T20 (a medição), em 2026-12-23
- Tipo: trava (`scripts/dev.py`, e o teste dele em `scripts/checks/tests/test_dev.py`)
- Evidência: o GCC do Linux recusa um parâmetro de construtor com o nome de um campo da classe, pelo `-Wshadow`, e o `verify` daqui não vê. O `build-test (linux-gcc)` falhou por isso em dois commits da fatia 8, o `7af3bd9` (T18) e o `d3bc501`, e a correção foi um commit à parte, o `ed5a657` ([notas da fatia 8](../specs/0008-mapa-em-2d/tasks.md#notas-para-a-próxima-sessão)). A análise estática já passa as opções do build do Linux ao clang-tidy (P-0040), com o `-Wshadow` entre elas, mas no Clang essa opção não cobre esse caso.
  - **A proposta:** trocar o `-Wshadow` pelo `-Wshadow-all` na lista `LINUX_WARNINGS` do `dev.py`, só na análise. As opções dos builds não mudam.
  - **Conferido:** num exemplo mínimo com esse erro, o clang-tidy não diz nada com o `-Wshadow` e o recusa com o `-Wshadow-all` ("constructor parameter 'pixels' shadows the field 'pixels' of 'Shell'").
  - **O custo, medido no commit `d1d360e`, em 455 arquivos:** o `-Wshadow-all` acharia hoje um lugar só, a linha 145 do `Engine/Platform/Tests/TextInputTest.cpp`, onde a captura de uma lambda tem o nome do parâmetro da função. Mudar esse nome faz parte da proposta. É mais uma opção na mesma análise, sem uma passada nova.
  - **O limite:** é um pouco mais rígido que o GCC, porque recusa também esse caso da lambda. Os outros avisos que só o GCC dá continuam só na CI.
- Prioridade sugerida: média (o erro só aparece depois do envio, e cada volta da CI custa de 10 a 50 minutos)
- Status: aceita na retrospectiva da fatia 8 (2026-12-24), com o dono escolhendo "Aceito (Recomendado)", para a fatia 9.
- Destino: uma tarefa da fatia 9, a primeira que mexer no `scripts/dev.py`, com o nome trocado no `TextInputTest.cpp`. A trava volta ao dono na spec dela.
- Feita na T02 da fatia 9 (2026-12-25, `0bbcaf7`): a análise estática do `verify` usa o `-Wshadow-all`, e o nome do `TextInputTest.cpp` foi trocado.

### P-0054: as proporções da arrumação padrão escolhidas pela ferramenta, e não pela casca
- Origem: revisão da fatia 6 (achado 4 do revisor, a outra metade), em 2026-12-20, levada à retrospectiva da fatia 6
- Tipo: decisão
- Evidência: a casca do `Engine/Authoring` decide as proporções da arrumação padrão: a esquerda com 0,32 da largura, que o dono aprovou na T27, e o Inspetor com um quinto da largura quando a esquerda está cortada. Hoje só o visualizador do MU usa a casca, e as proporções servem a ele. O revisor sugeriu que o módulo de cada ferramenta passe as proporções à casca quando outra ferramenta pedir outra arrumação. Mudar antes disso criaria uma escolha que ninguém usa ([regra de três](CONVENTIONS.md#regra-de-três)).
- Prioridade sugerida: baixa (decidir no `/planejar` da primeira fatia com uma ferramenta que peça outra arrumação, provavelmente a visão 2D de depuração da parte 2 do M2)
- Status: aceita em 2026-12-23, na aprovação da spec da fatia 8 (decisão 5), com o dono escolhendo "Sim, cada uma a sua (Recomendado)". Aplicada na T14 da fatia 8.
- Registrada na retrospectiva da fatia 6 (2026-12-20), com o dono aceitando a recomendação ("Aceito (Recomendado)"): continua aberta, para o `/planejar` da primeira fatia com uma ferramenta que peça outra arrumação.
- Revista na retrospectiva da fatia 7 (2026-12-23), com o dono aceitando a recomendação ("Aceito (Recomendado)"): a visão do mapa em 2D da fatia 8 é a primeira ferramenta que pode pedir outra arrumação, e a spec dela decide.
- Destino: o `ToolArrangement` e o `ToolShell::Create` do `Engine/Authoring` ([página do módulo](modules/authoring.md#conceitos)). Cada ferramenta escolhe as proporções dos lados e o nome do arquivo da arrumação dela, e pode pôr um painel no centro. O visualizador não escolhe nada e continua como era.

### P-0037: as áreas dentro dos módulos de um alvo só (o Kit e cada jogo), agrupadas e com as fronteiras vigiadas
- Origem: feedback do dono, em 2026-12-11, na fatia 4, depois da T30, numa conversa sobre a organização das pastas
- Tipo: decisão
- Evidência: o dono perguntou: "Mas por que algumas pastas ainda estão soltas dentro de Games/MuOnline, existe algum motivo em especial ? Por exemplo, você citou Protocol, Session e Translate, mas se formos olhar elas ficam no mesmo nivel que as outras pastas, não existe algo chamado Networking/Protocol, Session e Translate". Depois: "você acha que isso é só válido para o MU ? Ou para qualquer projeto no Game e também no Kit ?". Com a resposta da IA, pediu: "registre a proposta."
  - **Como está hoje:** as 12 áreas do módulo MU ficam lado a lado em `Public/Mu/` e em `Private/` (`App`, `Assets`, `Characters`, `Foundation`, `Items`, `Online`, `Protocol`, `Recording`, `Session`, `Translate`, `Viewer` e `World`), e `Rules`, `Effects` e `Ui` ainda vão chegar. A lista plana vem da árvore da [III.2 da spec de referência](referencia/especificacao-engine-propria-caminho-b.md#iii2-repositório-e-módulos), copiada pelo [ADR 0022](adr/0022-organizacao-do-repositorio.md), que deixou o módulo MU e o Kit com um alvo cada; as fatias seguintes puseram as áreas novas no mesmo nível. Nenhum documento discute agrupar as áreas, e nenhuma checagem vigia quem usa quem dentro de um módulo de um alvo só: o `World` não usa o `Protocol` só por disciplina e revisão. Na Engine, cada área é um módulo com as dependências declaradas (o `Engine/Render` usa só o `Core`, o `Debug` e o `Platform`), e o build recusa o resto. O `Kit/GridRpg` ainda está vazio; as 8 áreas dele estão na spec.
  - **A visão da IA:** o corte que mais importa no MU, "tudo antes do evento neutro conhece pacote; tudo depois, não", vem do INV-01 e do contrato dos eventos neutros, e não do MU: vale para qualquer jogo online feito com a engine. Então a regra é escrita uma vez, para todo módulo de um alvo só (o Kit e cada jogo): as áreas se dividem em grupos com uma direção, cada módulo declara os seus grupos num lugar só, e uma checagem os lê, como a `architecture` já acha os jogos pelas pastas, para um segundo jogo entrar sem mudar a checagem. O MU é o primeiro caso; o Kit adota quando as áreas dele nascerem; nada é criado para jogos que ainda não existem (regra de três).
  - **As duas opções para a decisão:**
    1. **A checagem, com as pastas agrupadas** (a recomendação da IA para começar): custa pouco, não muda o build e mostra onde estão as fronteiras de verdade. O limite: ela só vê o que foi ensinada a procurar, e o aviso vem no `verify` e na CI, não na compilação.
    2. **O módulo MU dividido em alguns alvos,** como a Engine, por exemplo "servidor", "mundo" e "app": o próprio build tranca as portas. Custa mais e pede decisões de desenho: os eventos neutros moram no `World`, mas quem os cria é o `Translate` (o "servidor" dependeria do "mundo", ou os eventos viram um quarto alvo pequeno), e o `Online` liga os dois lados. O ADR 0022 recusou "muitos alvos pequenos antes da necessidade". A IA recomenda este passo só se a checagem começar a pedir muitas exceções ou se os grupos crescerem.
  - **Em aberto, para a decisão:** os grupos do MU (um exemplo: "servidor" com `Protocol`, `Session` e `Translate`; "mundo" com `World`, `Characters` e `Items`; e a autoria e a entrada com `App`, `Foundation` e `Viewer`), onde ficam o `Online`, que liga o servidor ao quadro, o `Recording`, que serve ao replay sem rede, e o `Assets`; onde cada módulo declara os grupos; e se o Kit entra já na regra ou só quando tiver áreas. Qualquer opção muda o ADR 0022 (um ADR novo, com a aprovação do dono) e se afasta da árvore da III.2, o que o ADR registra (a cópia da spec é uma trava e não muda).
- Prioridade sugerida: média (analisar antes de chegarem as áreas `Rules`, `Effects` e `Ui`, porque mover arquivos custa mais quanto maior for o módulo)
- Status: aceita em 2026-12-23, na aprovação da spec da fatia 8 (decisão 4), com o dono escolhendo "A vigia agora (Recomendado)". Aplicada na T05 da fatia 8.
- Revista na retrospectiva da fatia 4 (2026-12-11), com o dono aceitando a recomendação: continua aberta. O `/planejar` da próxima fatia que criar uma área nova no módulo MU decide.
- Revista na retrospectiva da fatia 5 (2026-12-16), com o dono aceitando a recomendação: continua aberta. A fatia 5 não criou área nova (os painéis ficaram em `Mu/Viewer`), e o `/planejar` da próxima que criar uma decide.
- Revista na retrospectiva da fatia 6 (2026-12-20), com o dono aceitando a recomendação: continua aberta. A fatia 6 não criou área nova no módulo MU, e o `/planejar` da próxima fatia que criar uma, no módulo MU ou no Kit, decide.
- Revista na retrospectiva da fatia 7 (2026-12-23), com o dono aceitando a recomendação ("Aceito (Recomendado)"): a fatia 7 não criou área nova no módulo MU nem no Kit. A fatia 8, com a grade do mapa, deve criar a primeira área do Kit, e a spec dela decide.
- Destino: a checagem `architecture`, o `areas.txt` do Kit e do módulo MU e o [ADR 0053](adr/0053-areas-declaradas-e-vigiadas.md). Vale a primeira opção, a checagem, mas sem agrupar as pastas: cada área declara as que usa. A segunda opção, os alvos separados, fica como o passo seguinte, se a vigia começar a pedir ligações demais.

### P-0061: os testes novos seguem o padrão do paralelo, com a ordem sorteada e uma checagem
- Origem: feedback do dono, depois da P-0060 (2026-12-23)
- Tipo: trava (`scripts/dev.py` e `scripts/checks/`)
- Evidência: o dono perguntou "Os próximos testes vão seguir esse padrão ? Se a resposta for sim, existe algo que confere que irá ir por esse caminho sempre ?". O paralelo da [P-0060](#p-0060-o-verify-mais-rápido-sem-retirar-testes) vale sozinho para todo teste novo, mas nada recusava um teste com tempo máximo cujo programa esqueceu o `RUN_SERIAL`, nem procurava dois programas que se atrapalham. O esquecimento apareceria como um teste que falha só às vezes.
  - **Medido antes, só lendo os testes:** procurar pelas palavras de tempo apontaria 29 linhas, e só 2 são limites de tempo de verdade. Seguir o relógio real achou exatamente as 2, nos 240 arquivos de teste, sem recusar nenhum dos outros 8 que usam o relógio.
  - **A proposta:**
    1. a ordem dos testes sorteada fora da CI, com o número do sorteio mostrado, para repetir a ordem de uma falha;
    2. uma checagem que recusa o teste que falha quando um tempo do relógio real passa de um máximo, se o programa dele não roda sozinho.
- Prioridade sugerida: média
- Status: aceita em 2026-12-23, com o dono pedindo "Sim, pode registrar a proposta e consolida-la, para já funcionar. Precisamos evitar também os alarmes falsos, conforme você disse." e, depois da explicação de cada trava, "Sim, pode mudar". Aplicada na branch da fatia 8, entre a T03 e a T04.
- O que a checagem não vê, de propósito, para não dar alarme falso: um tempo que vem de uma função, de um cabeçalho ou de um dado de outro objeto; um limite guardado antes numa variável de sim ou não; a quantidade de quadros ou de tentativas que cabe num tempo; e dois programas que dividem um arquivo ou uma porta. Esses casos ficam com o sorteio da ordem e com a revisão.
- Destino: a checagem `timed-tests` e o `scripts/dev.py`, com o [guia de desenvolvimento](setup/DEV.md#comandos-do-dia-a-dia) e a [CONVENTIONS](CONVENTIONS.md#testes).

### P-0060: o `verify` mais rápido, sem retirar testes
- Origem: feedback do dono, depois da T02 da fatia 8 (2026-12-23)
- Tipo: trava (`CMakePresets.json`, `scripts/dev.py` e `.githooks/`)
- Evidência: o dono perguntou "estou vendo que o verify demora mais de 20 min ... quais são os fatores que influencia nesse tempo ? Existe alguma forma de diminuir esse tempo ? É retirando testes que não interferem ou o que ?" e, depois da resposta, pediu "Pode registrar". Medido no `verify` da T02, que levou 18 min 45 s num PC de 12 processadores lógicos:
  - **os testes rodam um de cada vez,** porque os presets de teste não pedem paralelismo. Eles somam 10 min 43 s: 6 min 47 s com os sanitizers, 2 min 57 s no build de desenvolvimento e 59 s no de jogador;
  - **poucos programas gastam quase tudo:** com os sanitizers, 5 dos 129 somam mais da metade do tempo, e o maior, o `muonline_tests`, leva 85 s sozinho. Retirar os pequenos quase não ajuda;
  - **a análise estática** levou 4 min 33 s, e já usa todos os processadores;
  - **o commit repete** a formatação, os testes de desenvolvimento e as checagens (o `quick` do `pre-commit`) logo depois do `verify`, o que soma de 4 a 5 minutos (estimativa pelos tempos de cada etapa).
  - **A proposta,** nesta ordem, sem retirar nenhum teste:
    1. rodar os testes em paralelo, dentro dos limites abaixo. O ganho ainda não foi medido; a estimativa é o `verify` cair para 12 a 14 minutos;
    2. o commit não repetir o que o `verify` acabou de provar, só quando o conteúdo é exatamente o mesmo. Qualquer diferença roda tudo, e a CI continua rodando tudo;
    3. dividir os programas de teste mais longos, que limitam o ganho do paralelo.
  - **Os riscos do paralelo,** que o dono perguntou ("existe algum contra de colocar testes para serem realizados em paralelo ... ?"): um teste que mede tempo falhar só porque o PC estava ocupado; dois testes disputarem o mesmo arquivo, a mesma porta de rede ou a placa de vídeo; o uso de memória, que na fatia 1 já chegou a 93% só com as compilações (P-0016); e uma falha que só aparece com dois testes juntos ser mais difícil de investigar.
  - **Os limites:**
    - começar com poucos testes ao mesmo tempo, por exemplo 4, e não com os 12 processadores;
    - os que medem tempo ou usam a placa de vídeo rodam sozinhos;
    - várias rodadas seguidas antes de adotar. Um teste que falhar às vezes volta a rodar sozinho, e a causa é investigada;
    - medir o tempo e a memória antes e depois. Se o ganho for pequeno, a mudança não entra.
- Prioridade sugerida: média (o tempo se repete em cada tarefa)
- Status: aceita em 2026-12-23, com o dono pedindo "quero que a proposta seja consolidada agora e já fique funcionando", e aplicada na branch da fatia 8, entre a T03 e a T04.
- O limite da placa de vídeo mudou, por decisão do dono ("Placa em paralelo (Recomendado)"): com os testes da placa e os de tempo rodando sozinhos, o ganho seria de uns 40 segundos por `verify`, porque eles são cerca de 85% do tempo. A placa roda em paralelo, e só os programas que falhariam num PC ocupado, por limitarem um tempo, rodam sozinhos: o `nexum_assets_loading_tests` e o `nexum_platform_tests`.
- Medido em 2026-12-23, com 4 programas por vez, em rodadas com a ordem sorteada, sem nenhuma falha: no build de desenvolvimento, de 177 s para 62 a 102 s, em 5 rodadas (e mais uma com 6 por vez); com os sanitizers, de 407 s para 121 a 154 s, em 2; no de jogador, de 59 s para 21 a 26 s, em 2. A memória do PC subiu de 2 a 13 pontos, com o pico de 91% nos sanitizers.
- O que foi feito: o `scripts/dev.py` roda 4 programas por vez fora da CI, e a CI continua com um; o `verify` anota o conteúdo exato que aprovou, e o commit desse mesmo conteúdo só repete as checagens. O `CMakePresets.json` e o `.githooks/` não precisaram mudar.
- O que ficou de fora: dividir os programas longos (o passo 3). O ganho máximo seria de uns 40 segundos, nos sanitizers, e a divisão mudaria os programas que os planos das fatias citam como prova.
- Destino: o `scripts/dev.py`, o [guia de desenvolvimento](setup/DEV.md#comandos-do-dia-a-dia) e a [CONVENTIONS](CONVENTIONS.md#testes).

### P-0059: os documentos não copiam contagens, e um tempo prometido vem da última medição
- Origem: escada de erros, na retrospectiva da fatia 7 (o erro voltou com as regras valendo)
- Tipo: regra
- Evidência: números errados ou velhos nos documentos, de novo:
  - na fatia 3, dois números escritos de memória, o que deu a P-0032 (o número copiado da saída do comando);
  - na fatia 6 (achado 6), o tamanho antigo de uma cena num comentário, o que deu a P-0052 (quem muda um número procura o valor antigo);
  - na fatia 7, a revisão acrescentou uma semente das tabelas, e a página do [muimport](modules/muimport.md) continuou com 36, em vez de 37, até o fechamento. E a spec prometeu "segundos" para a segunda importação, quando a fatia 3 já tinha medido 2 min 6 s; são cerca de 4 minutos.
  - **A proposta:** uma página viva não copia uma contagem que muda com o código e que uma pasta ou um comando já diz, como quantas sementes ou quantos testes existem: ela aponta para o lugar. Um tempo ou um tamanho prometido, numa spec ou num passo a passo, vem da última medição, com o link, ou diz que é uma estimativa.
- Prioridade sugerida: baixa
- Status: aceita na retrospectiva da fatia 7 (2026-12-23), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada nela.
- Destino: a seção "Documentação" da [CONVENTIONS](CONVENTIONS.md#documentação). As contagens das sementes saíram das páginas do [Assets](modules/assets.md) e do [muimport](modules/muimport.md), as únicas que as tinham.

### P-0058: o plano em dia no mesmo commit da tarefa que sai dele
- Origem: escada de erros, na retrospectiva da fatia 7 (segunda ocorrência)
- Tipo: skill (trava `.claude/skills/`)
- Evidência: duas vezes, uma tarefa mexeu em algo que o plano não citava, e só a revisão viu que faltava registrar:
  - na fatia 6 (achado 5), as dependências novas do `Mu/Characters`, a opção `--parts` e a mudança num modelo ficaram fora das notas;
  - na fatia 7 (achado M-4), a T26 pôs uma conferência nova no `Engine/Authoring`, um módulo que o plano não citava, e as tabelas dos dados de fora e dos alvos só ganharam a linha na revisão.

  O modelo do `tasks.md` dizia que os desvios vão direto para o report, que só nasce no `/fechar`, e nenhum passo da tarefa mandava comparar a mudança com o plano.
  - **A proposta:** antes do commit, a tarefa compara os arquivos que mudou com o `plan.md`. Um módulo, uma dependência, um dado de fora ou um alvo de fuzzing que ele não cita ganha a linha no quadro certo, com o número da tarefa, no mesmo commit, e o motivo vai no corpo do commit. Uma mudança que pede a aprovação do dono continua parando para perguntar.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 7 (2026-12-23), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada nela.
- Destino: o passo 2.7 do `/implementar` e o modelo do `tasks.md` (`templates/tasks.md`).

### P-0057: a terceira cópia de uma função recusada por uma checagem
- Origem: escada de erros, na retrospectiva da fatia 7 (o erro voltou com a regra valendo)
- Tipo: trava (`scripts/checks/`)
- Evidência: a [regra de três](CONVENTIONS.md#regra-de-três) e a "Régua de qualidade" já pedem uma função só na terceira cópia, e três revisões acharam cópias:
  - na fatia 2 (achado M7), o plural em três lugares e o `CountOf` em dois;
  - na fatia 6 (achado 8), o "um / vários" em três lugares do visualizador, parte da P-0053;
  - na fatia 7 (achado M-1), o `BytesText` e o `ByteAt` com 5 cópias cada, a P-0055. Cada tarefa roda numa sessão nova, que não vê o ajudante escrito pela anterior.

  Medido em 2026-12-23, com um roteiro que compara o nome e o corpo de cada função fora dos testes: em três ou mais arquivos do mesmo módulo, só o `BytesText` (5 cópias) e o `Counted` (3), os dois no `muimport`. A checagem quase não teria alarme falso. Ela não vê as cópias escritas com palavras diferentes, como parte das do `ByteAt`: essas continuam com o revisor.
  - **A proposta:** a checagem `cpp-rules` recusa uma função com o mesmo nome e o mesmo corpo em três ou mais arquivos de um módulo, fora dos testes, e diz quais são.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 7 (2026-12-23), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada na fatia 8 (T03, `e0d95bc`), depois da P-0055, com a trava `scripts/checks/` aprovada na spec dela (decisão 8).
- Destino: a checagem `cpp-rules`, descrita no [guia de desenvolvimento](setup/DEV.md#as-checagens-do-repositório), e a "Régua de qualidade" da [CONVENTIONS](CONVENTIONS.md#régua-de-qualidade). Não conta a função que só mostra um dado da própria classe, por decisão do dono na T03.

### P-0056: os números do jogo procurados na Engine e no Kit, também nos testes
- Origem: escada de erros, na retrospectiva da fatia 7 (o erro voltou com as regras valendo)
- Tipo: trava (`scripts/checks/`)
- Evidência: pela terceira vez, só a revisão viu o MU perto demais da Engine (INV-03):
  - na fatia 3, a `terms` contornada com números em binário, o que deu a P-0031;
  - na fatia 4 (achado I-1), quatro números do original no `Engine/Animation`, o que deu a P-0041 (a camada de cada regra no plano);
  - na fatia 7 (achado M-3), um teste do `Engine/Assets` com o tamanho e a contagem de uma tabela do jogo e o tamanho do arquivo das alturas. A `terms` procura nomes, e não vê números.

  Medido em 2026-12-23, com um roteiro que procura na Engine e no Kit os números de 1.000 para cima que também aparecem em `Games/`, sem as potências de dois, os vizinhos delas e os números redondos. No arquivo de antes da correção, ele acha o 7.168, o 66.620 e o 262.196, os três do achado. Hoje, só o 262.196 do `HeightFieldTest.cpp`, que é o tamanho de uma grade de 256 × 256 no formato da própria engine. O limite: ele não vê números pequenos nem frações, como os da fatia 4, que continuam com o plano (P-0041) e com o revisor.
  - **A proposta:** a checagem `terms` recusa, na Engine e no Kit, também nos testes, um número desses que também aparece no código do jogo, com a lista de exceções que ela já tem, cada uma com o motivo.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 7 (2026-12-23), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada na fatia 8 (T04, `24378df`), com a trava `scripts/checks/` aprovada na spec dela (decisão 8).
- Destino: a checagem `terms`, com os limites dela no [guia de desenvolvimento](setup/DEV.md#as-checagens-do-repositório), e a lista de exceções (`scripts/checks/terms_exceptions.txt`), que passou a aceitar um número. São dois, em três linhas: o 262.196 e o `0x0123456789ABCDEF`, um valor comum para ver a ordem dos bytes, que a medição acima não listava e o dono aceitou na T04.

### P-0055: os ajudantes repetidos das leituras do `muimport`, e o relatório em partes
- Origem: revisão da fatia 7 (achados M-1 e M-2 do revisor), em 2026-12-23
- Tipo: fatia
- Evidência: a fatia 7 trouxe cinco leituras novas ao `muimport`, e duas coisas passaram da [régua de qualidade](CONVENTIONS.md#régua-de-qualidade):
  - **o código repetido** (na terceira cópia, vira uma função só): o `BytesText` ("1 byte" ou "N bytes") tem 5 cópias, no `Mp3File.cpp`, no `OggFile.cpp`, no `WavFile.cpp`, no `HeightFile.cpp` e no `TableCheck.cpp`; o `ByteAt` tem 5, nos quatro primeiros e no `TgaTexture.cpp`; e o texto em hexadecimal foi escrito de novo no `OggFile.cpp`, no `WavFile.cpp`, no `TableCheck.cpp` e no `ImportReport.cpp`. Nos testes, a função dos bytes 0, 1, 2... e a que junta os avisos num texto também se repetem, embora o `TableFiles.hpp` já tenha a primeira. Hoje os textos são iguais. O risco é uma mudança numa cópia só, e as leituras seguintes copiarem o padrão;
  - **o `Report/ImportReport.cpp`** passou de 304 para 821 linhas, com os modelos, as alturas, as tabelas e os áudios num arquivo só, e a `AddTables` faz várias etapas em sequência.
  - **A proposta:** um cabeçalho privado de `Formats` com os ajudantes, os testes das tabelas pelo `TableFiles.hpp`, um arquivo por parte do relatório e uma função por etapa na `AddTables`. Os textos do relatório já estão fixados byte a byte nos testes, então a divisão não muda nada do que o dono vê. Os alvos de fuzzing das leituras que mudarem rodam a hora de novo.
- Prioridade sugerida: média (a próxima fatia que mexer nas leituras do `muimport`, provavelmente a do `.att`, na parte 2 do M2, antes de a leitura nova copiar o padrão)
- Status: aceita na retrospectiva da fatia 7 (2026-12-23), com o dono escolhendo "Aceito (Recomendado)", e aplicada na fatia 8 (T01, `3fd8729`, os ajudantes, e T02, `9b52508`, o relatório em partes), antes da leitura nova do `.att`.
- Destino: o `Text/MessageText.hpp` e o `Private/Formats/ByteAt.hpp` do `muimport`, o `Tests/TableFiles.hpp` nos testes e um arquivo por parte em `Private/Report/` ([muimport](modules/muimport.md#o-relatório)). Os seis alvos de fuzzing das leituras que mudaram rodaram a hora de novo na T27, sem nenhuma falha.

### P-0052: um comentário diz só o que o código faz, e quem muda um número procura o valor antigo
- Origem: escada de erros, na retrospectiva da fatia 6 (segunda ocorrência)
- Tipo: regra
- Evidência: duas vezes, a revisão achou comentários que diziam outra coisa que o código:
  - na fatia 5 (achado M-10), o comentário do `ReplaceFileBytes` prometia que uma interrupção nunca deixa parte dos bytes, mas os bytes não são forçados para o disco;
  - na fatia 6 (achados 2, 4 e 6), o comentário do pulso do cabelo dizia que a pausa o para, mas só a animação espera; o da casca dizia que a direita tem um quinto da largura, o que só vale com a esquerda cortada; e o `tests/visual/CMakeLists.txt` ainda dizia 1024 × 768 para a cena da casca, que a T27 passou para 1280 × 768.

  Uma máquina não sabe se um comentário diz a verdade, e a revisão pegou os quatro.
  - **A proposta:** na "Régua de qualidade" da [CONVENTIONS](CONVENTIONS.md), um comentário diz só o que o código faz hoje, e quem muda um número, um tamanho ou um comportamento procura o valor antigo no repositório inteiro (código, comentários, testes e páginas) antes do commit.
- Prioridade sugerida: baixa
- Status: aceita na retrospectiva da fatia 6 (2026-12-20), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada nela.
- Destino: a "Régua de qualidade" da [CONVENTIONS](CONVENTIONS.md).

### P-0051: os testes de memória com a placa rodam no Windows também com o Direct3D 12
- Origem: escada de erros, na retrospectiva da fatia 6 (segunda ocorrência)
- Tipo: teste
- Evidência: duas vezes, a correção de um teste de memória com a placa só se provou na CI:
  - na fatia 5 (`b0c8456` e `ccd5159`), o SDL pediu memória depois do aquecimento no macOS, e a primeira correção falhou de novo na CI;
  - na fatia 6 (T26, `621226e`), o caso do monstro passou no Vulkan deste computador e pediu 48 bytes no Windows (Direct3D 12) e no macOS da CI. A sessão reproduziu a falha aqui com o Direct3D 12, escondendo o Vulkan com duas variáveis de ambiente, e a correção (`a2fe83f`) passou 5 vezes em 5 antes do envio.

  O computador do dono desenha com o Vulkan, e o `verify` nunca roda esses testes com o Direct3D 12, que é o que a CI do Windows usa. O Metal do macOS não roda no Windows e continua só na CI.
  - **A proposta:** os programas de teste de memória que usam a placa ganham, no Windows, uma segunda rodada no CTest com o Vulkan escondido, como faz o teste do `MuClient` que cai no Direct3D 12, para o `verify` pegar aqui o que hoje só a CI do Windows pega. É uma tarefa pequena da próxima fatia, provavelmente sem trava: muda o CMake das pastas de testes.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 6 (2026-12-20), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada na fatia 7 (T02, `3e3d6dd`).
- Destino: a fatia 7 ([spec](../specs/0007-fim-do-m1/spec.md), CA-02), sem trava. No Windows, o `nexum_render_allocation_tests`, o `nexum_authoring_allocation_tests` e o `muonline_frame_allocation_tests` rodam de novo no CTest como `<programa>_direct3d12`, com o Vulkan escondido, e um caso de cada um falha se o dispositivo não abriu no Direct3D 12. A regra para um programa novo está na seção "Testes" da [CONVENTIONS](CONVENTIONS.md#testes). No `verify` da T02, a segunda rodada somou 71 segundos nos três builds.

### P-0050: a etiqueta de um critério só nos testes que o plano lista como prova dele
- Origem: escada de erros, na retrospectiva da fatia 6 (segunda ocorrência)
- Tipo: regra e trava (`scripts/checks/`)
- Evidência: duas vezes, a etiqueta de um critério foi posta em testes que não o provam:
  - na fatia 5 (achado M-7), a `[0005-CA-15]` em dois testes da ponte do desenho, quando a prova do critério era a cena de prova. O achado foi julgado "não procede", porque o projeto usava a etiqueta também nos testes "ligados" a um critério;
  - na fatia 6 (achado 1, importante), a `[0006-CA-14]` em dois testes do `EnvironmentPathTest.cpp` e a `[0006-CA-13]` num do `ToolPanelsTest.cpp`. Na CI, onde o teste do cache real é pulado, a etiqueta fazia o CA-14 parecer exercitado.

  A [CONVENTIONS](CONVENTIONS.md) diz que leva a etiqueta "um teste que prova um critério", e o uso dela nos testes ligados deixou a dúvida. A correção da fatia 6 já seguiu o caminho certo: a etiqueta saiu, e um comentário diz a que critério cada caso serve.
  - **A proposta:** a etiqueta `[NNNN-CA-xx]` vai só nos testes dos programas (ou dos arquivos, nos testes em Python) que o quadro "Testes" do plano lista para o critério, como o `muonline_real_cache_tests` no CA-14 da fatia 6; um teste que só ajuda o critério leva um comentário, sem a etiqueta. A regra vai para a seção "Testes" da CONVENTIONS e para o modelo do plano. Como a escada pede, a parte que uma máquina vê vira checagem: o CMake diz de que programa é cada arquivo de teste (`nexum_add_tests(... SOURCES ...)`), e a `docs` recusa, numa fatia concluída, a etiqueta de um critério num programa que o quadro do plano não cita para ele. A checagem vale a partir da fatia que a trouxer, porque os planos antigos não foram escritos com essa regra.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 6 (2026-12-20), com o dono escolhendo "Aceitar as quatro (Recomendado)". A regra foi aplicada na retrospectiva, e a checagem, na fatia 7 (T01, `26963de`), com a trava `scripts/checks/` aprovada na spec da fatia 7 (decisão 5).
- Destino: a regra na seção "Testes" da [CONVENTIONS](CONVENTIONS.md) e no quadro "Testes" do modelo do plano (`templates/plan.md`), aplicada na retrospectiva; e a checagem `docs`, que recusa, no plano de uma fatia concluída a partir da 7, a etiqueta de um critério num teste cujo programa a linha dele no quadro "Testes" não cita, e também o teste cujo programa ela não acha (CA-01 da [fatia 7](../specs/0007-fim-do-m1/spec.md)). As fatias 0 a 6 ficam de fora.

### P-0049: o PR da fatia fica em rascunho até a retrospectiva
- Origem: retrospectiva da fatia 6 (2026-12-20), depois do merge do PR #21 feito antes dela
- Tipo: trava (`.claude/skills/`, o hook do início da sessão e o teste dele em `tests/hooks/`)
- Evidência: o `/fechar` da fatia 6 tirou o [PR #21](https://github.com/ecologycrw/nexum/pull/21) do rascunho para o teste do dono, como a skill manda. A ordem "o teste do dono, a retrospectiva e só depois o merge" estava no STATUS, no aviso do `/fechar` e no [WORKFLOW](WORKFLOW.md), mas não na página do PR, onde fica o botão do merge, e o hook do início da sessão diz só que o dono testa o PR e conta o resultado. Em 2026-12-20, o dono fez o squash merge (`e7fc9ca`) antes de contar o teste, por engano na ordem. A branch da fatia foi apagada no GitHub, e a retrospectiva rodou numa branch nova a partir da `main`, com um PR só de documentos. É a primeira ocorrência, mas a defesa é barata, e quem a garante é o GitHub: ele não deixa fazer o merge de um PR em rascunho.
  - **A proposta:** o `/fechar` atualiza a descrição do PR e o deixa em rascunho, com a primeira linha dizendo que o merge vem depois da retrospectiva. A CI roda no rascunho, como desde a P-0019, e o dono testa nele. A `/retrospectiva`, depois do commit e do push, tira o PR do rascunho (`gh pr ready`) e avisa o dono que o merge está liberado, com os checks verdes. O hook do início da sessão passa a dizer, na etapa "fatia fechada", que o PR fica em rascunho até a retrospectiva.
  - **O que muda:** o `/fechar`, a `/retrospectiva`, a frase do `/implementar` sobre quem tira o PR do rascunho, o hook do início da sessão e o teste dele, e duas frases do WORKFLOW. Cada edição numa trava pede a confirmação do dono.
- Prioridade sugerida: média (vale já para o `/fechar` da próxima fatia)
- Status: aceita na retrospectiva da fatia 6 (2026-12-20), com o dono escolhendo "Aceitar as quatro (Recomendado)", e aplicada nela.
- Destino: o `/fechar` deixa o PR em rascunho, com a primeira linha da descrição dizendo que o merge vem depois da retrospectiva (`gh pr ready --undo`, se ele tiver saído do rascunho), e nunca o tira do rascunho; a `/retrospectiva`, depois do commit e do push, o tira (`gh pr ready`); o `/implementar` diz que o PR fica em rascunho até a retrospectiva; o hook do início da sessão diz, na etapa "fatia fechada", que o PR fica em rascunho até a retrospectiva, com o teste dele em `tests/hooks/`; e o [WORKFLOW](WORKFLOW.md) diz a ordem nova. Vale a partir do `/fechar` da fatia 7. O PR desta retrospectiva, que já é o último passo da fatia 6, foi aberto pronto para o dono.

### P-0048: a troca de modelos do visualizador numa classe própria
- Origem: revisão da fatia 5 (achado M-6 do revisor), em 2026-12-15, levada à retrospectiva da fatia 5
- Tipo: decisão
- Evidência: o `ModelViewer` (`Mu/Viewer/ModelViewer.hpp`) junta a fila de abertura dos modelos, os comandos, a câmera e o desenho. A fatia 5 acrescentou a troca de modelo pela lista e o modelo que não abre, e a classe cresceu. O revisor sugeriu separar a troca de modelos numa classe própria, uma refatoração que ficou fora do escopo da revisão. A fatia 6, que vai animar as classes e os monstros, deve mexer no visualizador, e é a hora de decidir antes de a classe crescer mais.
- Prioridade sugerida: média (decidir no `/planejar` da próxima fatia que mexer no visualizador)
- Status: aceita na aprovação da spec da fatia 6 (2026-12-17), com o dono respondendo "Aprovo" às 10 decisões recomendadas, entre elas a decisão 5, e aplicada na fatia 6 (T19).
- Destino: a fatia 6 ([spec](../specs/0006-classes-e-monstros/spec.md), decisão 5, CA-08): a abertura das figuras saiu do `ModelViewer` para a classe `FigureOpening` (`Mu/Viewer/FigureOpening.hpp`), que guarda o que está aberto, a fila de cargas e os modelos carregados, e os devolve ao carregador ao trocar; uma carga que falha devolve o que já foi carregado e deixa a figura sem abrir, com o motivo. O `ModelViewer` ficou com os comandos, a câmera, os ticks e o desenho. Por enquanto, cada figura é um modelo solto; o personagem e o monstro chegam na T20 e na T21. A página do [visualizador](modules/mu-viewer.md) descreve a classe.

### P-0047: as contagens do quadro com a cena separada da lista 2D
- Origem: revisão da fatia 5 (achado M-4 do revisor), em 2026-12-15, levada à retrospectiva da fatia 5
- Tipo: decisão
- Evidência: desde a T11 da fatia 5 (`6fe41ee`), o `FrameStats` do Render soma os desenhos e os triângulos da cena e os da lista 2D, que é desenhada por cima. Para contar só o modelo, o visualizador refaz a conta da lista no `WithoutTools` (`Mu/Viewer/ViewerTools.hpp`), que o log do primeiro quadro do modelo e a captura usam. É uma conta do Render repetida no jogo: se a lista mudar o jeito de desenhar, o número do visualizador fica errado sem aviso. A sugestão do revisor é o `FrameStats` trazer a cena e a lista separadas, e o visualizador ler só a cena. Ficou fora do escopo da revisão.
- Prioridade sugerida: baixa (decidir no `/planejar` da próxima fatia que mexer no visualizador ou nas contagens do quadro)
- Status: aceita na aprovação da spec da fatia 6 (2026-12-17), com o dono respondendo "Aprovo" às 10 decisões recomendadas, entre elas a decisão 6, e aplicada na fatia 6 (T17).
- Destino: a fatia 6 ([spec](../specs/0006-classes-e-monstros/spec.md), decisão 6, CA-11): o `FrameStats` do Render ganhou a parte da cena e a da lista 2D (`PassStats`), o log do primeiro quadro e a captura do visualizador leem só a da cena, e o `WithoutTools` saiu. As páginas do [Render](modules/render.md) e do [visualizador](modules/mu-viewer.md) descrevem as duas partes.

### P-0046: o dado de fora conferido antes de ir para uma biblioteca, e o plano com o alvo de fuzzing de cada dado de fora
- Origem: escada de erros, na retrospectiva da fatia 5 (segunda ocorrência)
- Tipo: regra e trava (`scripts/checks/`)
- Evidência: duas vezes, um dado de fora chegou ao programa sem toda a conferência (INV-12), e só a revisão viu:
  - na fatia 2 (achado M3), os textos do cabeçalho do `.mucap` eram lidos sem a conferência do UTF-8;
  - na fatia 5 (achado I-2), o texto da arrumação das janelas ia para o leitor do ImGui sem conferência e sem alvo de fuzzing. Um nó do encaixe que é pai de si mesmo derrubava o programa dentro do ImGui a cada abertura.

  Nos dois casos, o plano não listava os dados de fora da fatia. A regra "todo leitor de dados externos tem testes com dados inválidos" já existia, mas quem lia a arrumação era o leitor do ImGui, e ninguém o tratou como um leitor do Nexum.
  - **A proposta:** um dado de fora que vai para uma biblioteca de terceiros é conferido pelo Nexum antes, porque o leitor da biblioteca pode confiar no texto e parar o programa. O plano ganha a tabela "Dados de fora (INV-12)": cada dado que a fatia lê de fora (pacote, arquivo do cache ou do computador do dev, texto digitado), com a conferência do Nexum e o alvo de fuzzing. Como a escada pede, a parte que uma máquina vê vira checagem: a `docs` confere que cada alvo de fuzzing citado na tabela existe no build.
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 5 (2026-12-16), com o dono escolhendo "Aceitar as duas (Recomendado)". A regra foi aplicada na retrospectiva, e a checagem, na fatia 6 (T02, `08af0d8`), com a trava `scripts/checks/` aprovada na spec da fatia 6 (decisões 7 e 8).
- Destino: a regra na seção "Testes" da [CONVENTIONS](CONVENTIONS.md), a tabela "Dados de fora (INV-12)" no modelo do plano (`templates/plan.md`) e o item 7 da lista do `revisor` (`.claude/agents/revisor.md`), aplicados na retrospectiva; e a checagem da fatia 6 ([spec](../specs/0006-classes-e-monstros/spec.md), CA-02): a `docs` recusa, só no plano de uma fatia com a spec `concluida`, um nome da coluna "Alvo de fuzzing" da tabela "Dados de fora (INV-12)" que nenhum `nexum_add_fuzz_target(` de um `CMakeLists.txt` declara, com o plano, a linha e o alvo.

### P-0045: o teste de um critério olha o efeito onde o critério diz, e a sabotagem muda o programa nesse caminho
- Origem: escada de erros, na retrospectiva da fatia 5 (o erro voltou com as regras valendo)
- Tipo: regra
- Evidência: pela terceira vez, um teste passou sem provar o que dizia, e só a revisão viu:
  - na fatia 0, o teste do CA-09 não via a memória que o SDL pede; na fatia 1, o teste do checksum errado falhava antes de chegar ao checksum. Os dois deram a P-0020 (o motivo exato e a sabotagem);
  - na fatia 3, quatro sabotagens não derrubaram o caso certo na primeira tentativa, o que deu a P-0034 (recompilar e conferir o caso que falhou);
  - na fatia 5 (achado I-1), o teste `[0005-CA-13]` do título comparava o `ModelViewer::Title()`, uma constante, com ele mesmo. A sabotagem da T17 mudou a constante que o próprio teste lia, e o teste falhou: as duas regras foram seguidas. Mas o que o critério pedia, o título da janela de verdade, nunca era conferido.

  Uma máquina não sabe o que o critério pede, e o teste de mutação continua para o M7 (P-0020). A regra fica no texto, no plano e na lista do revisor.
  - **A proposta:** o teste de um critério olha o efeito onde o critério diz (a janela, o arquivo gravado, o log, o pacote enviado), e não um valor que ele calcula com o mesmo código do programa. A sabotagem muda o programa nesse caminho, e nunca algo que o próprio teste também lê: se ela muda o valor esperado junto com o resultado, não prova nada. A tabela "Testes" do plano diz onde cada critério é observado.
- Prioridade sugerida: média
- Status: aceita e aplicada na retrospectiva da fatia 5 (2026-12-16), com o dono escolhendo "Aceitar as duas (Recomendado)".
- Destino: a seção "Testes" da [CONVENTIONS](CONVENTIONS.md), a tabela "Testes" do modelo do plano (`templates/plan.md`) e o item 5 da lista do `revisor` (`.claude/agents/revisor.md`).

### P-0044: um orquestrador que abre uma sessão por tarefa e traz as decisões ao dono
- Origem: feedback do dono, na fatia 5, depois da T01 (2026-12-12)
- Tipo: skill (`.claude/skills/`, uma trava, e a lista dos comandos no `AGENTS.md` e no `CLAUDE.md`)
- Evidência: o dono escreveu: "Durante todas essas 4 fatias que foram feitas, eu tive experiencia o suficiente pra ver que ficar tendo que abrir sessões a cada tarefa nova, ficar aprovando quando a edicao mexe em travas e etc ... é um saco. Existe alguma forma mais eficiente ? Algo como um Task Orchestrator algo assim que automatize isso ?". Hoje, entre duas tarefas, a IA mostra um cartão, e o dono abre à mão a sessão da tarefa seguinte, para cada tarefa começar com a memória limpa.
  - **A ideia:** uma sessão coordenadora conversa com o dono e abre, uma de cada vez, uma sessão nova para cada tarefa do `tasks.md`, com a instrução de fazer só aquela tarefa pelo `/implementar` e parar em qualquer decisão do dono.
  - **Quem faz o quê:** a sessão da tarefa testa, implementa, roda o `verify`, faz o commit e o envia; a coordenadora não grava nada durante as tarefas, confere as provas (o commit, o que mudou, o `verify` e a CI, e não só o resumo que recebe) e, se achar um problema, devolve a correção à mesma sessão da tarefa. O Auto-fix do PR fica com a coordenadora. A memória entre as tarefas continua sendo o repositório (`tasks.md`, notas e commits), e o resumo só avisa.
  - **As perguntas:** uma decisão do dono faz a sessão da tarefa parar com a pergunta completa em "Bloqueios"; a coordenadora mostra o cartão com as mesmas palavras e leva a resposta de volta, e a sessão da tarefa a grava em "Decisões do dono". A confirmação de cada edição numa trava continua aparecendo na sessão da tarefa.
  - **Os limites:** o custo é parecido com o de uma sessão aberta à mão por tarefa; as tarefas continuam uma de cada vez (o mesmo build); depois de várias tarefas seguidas sem uma mensagem do dono, o aplicativo pausa a corrente até ele escrever.
  - **O teste, sem mudar trava:** a partir da T02 da fatia 5, o dono abre uma sessão nova e escreve "Orquestre a fatia 5 a partir da T02: uma sessão por tarefa, uma de cada vez, me trazendo as decisões." A IA recomendou um comando (skill `/orquestrar`), e não um agente, porque os agentes do Claude Code não conversam com o dono nem abrem sessões. O dono respondeu "Sim, registre e atualize a nota".
  - **O resultado do teste:** a coordenadora levou a fatia 5 da T02 à T27, uma sessão por tarefa, e as decisões da T19, da T24 e da T25 chegaram ao dono em cartões, com as palavras das sessões das tarefas. Duas lições: o aplicativo só deixa abrir uma sessão no turno de uma mensagem do dono, então, depois do aviso de uma sessão ou da CI, a tarefa seguinte vira um cartão que o dono clica; e a CI cancela a rodada da branch a cada rodada nova, então pedir de novo um job de um commit antigo cancelou a rodada da T02.
- Prioridade sugerida: média (analisar na `/retrospectiva` da fatia 5, com o resultado do teste)
- Status: aceita e aplicada na retrospectiva da fatia 5 (2026-12-16), com o dono escolhendo "Virar o /orquestrar (Recomendado)".
- Destino: o comando `/orquestrar` (`.claude/skills/orquestrar/SKILL.md`), citado no `AGENTS.md`, no `CLAUDE.md` e no [WORKFLOW](WORKFLOW.md), com o teste do ambiente da IA (`tests/hooks/test_claude_environment.py`) conferindo que ele existe.

### P-0043: o ImGui da fatia 5 como a casca de todas as ferramentas de autoria
- Origem: feedback do dono, em 2026-12-11, depois do merge da consolidação e antes do `/planejar` da fatia 5
- Tipo: decisão
- Evidência: o dono perguntou: "Poderíamos pensar em um editor já no começo, ainda na M1 ? Qual sua opinião sobre. Eu sei que nas documentações, o editor foi citado como algo futuro." E: "Se um editor é bem planejado desde o inicio, lidar com ele talvez seria fácil no inicio." Depois, perguntou "a melhor escolha é ImGui ou Qt6 ?", e, com a comparação da IA, escolheu: "Entendi, vamos de ImGui então." Depois da explicação abaixo, pediu: "Então registre".
  - **O que já está decidido:** o [ADR 0013](adr/0013-ferramentas-de-autoria-em-imgui.md) põe o editor dentro do executável de desenvolvimento, no modo de autoria, com o ImGui no ramo de janelas acopláveis, e lista as ferramentas em ordem de prioridade. O que fica para o M15 do [ROADMAP](ROADMAP.md) é o editor completo de mapa e de dados, e não a base dele. O Qt 6 continua adiado, como o ADR 0013 diz: ele só volta se a ferramenta passar do que o ImGui aguenta e se a interface da engine estiver estável. A comparação dada ao dono:
    - **a favor do ImGui:** ele roda dentro do jogo, com o mundo, a rede e as animações vivos, e desenha pela mesma placa de vídeo, com o ligador oficial do SDL GPU. São poucos arquivos, em licença MIT, e ele some do build de jogador (INV-19);
    - **contra o Qt 6:** ele tem o próprio desenho e o próprio laço de eventos, e pôr o SDL GPU numa janela Qt é diferente em cada sistema. A biblioteca é enorme no vcpkg e na CI, a LGPL traz obrigações se o editor for distribuído, e ele pediria uma interface estável da engine, que ainda muda muito;
    - **onde o Qt é melhor:** formulários grandes, tabelas, edição de texto e uma aparência amigável para quem não programa. Isso vale se o editor virar um produto para modders ou equipes, e o momento de rever é o ponto de decisão depois do M7.
  - **O que importa mais do que a biblioteca:** a lógica do editor fica separada das janelas. Por lógica entende-se o que está escolhido, os comandos que se desfazem e a gravação pelos formatos da engine. Assim, trocar de biblioteca um dia refaz só as janelas.
  - **A proposta, para o `/planejar` da fatia 5:** em vez de um ImGui só para o visualizador, a fatia entrega a casca de todas as ferramentas:
    1. **Janelas acopláveis:** cada ferramenta abre numa janela que se arrasta, encaixa, empilha em abas ou solta. A arrumação fica salva no computador do dev, fora do repositório.
    2. **Cada ferramenta entra como um painel, do mesmo jeito:** todo painel tem um nome, um lugar no menu "Ferramentas", o estado aberto ou fechado, e sabe se desenhar. A casca é da engine e não sabe o que é MU (INV-03). Os painéis do MU moram no módulo do jogo e se cadastram nela. Na fatia 5, o visualizador vira os painéis Modelos, Animações e Controles, no lugar das teclas e do título da janela ([TD-0052](TECH_DEBT.md) e [TD-0053](TECH_DEBT.md)).
    3. **Um jeito único de escolher e inspecionar algo:** um lugar só diz o que está escolhido agora, e o painel Inspetor mostra os detalhes. Na fatia 5, o escolhido é um modelo, com os ossos, os materiais e as texturas, ou uma animação, com as chaves e o modo de fim. Mais tarde, a mesma regra serve para uma célula do mapa, uma entidade ou um pacote. O inspetor automático de qualquer tipo da engine fica para o M4, com as entidades.
    4. **Toda edição como um comando que se desfaz:** cada mudança feita pelo editor sabe fazer e desfazer, com uma história de desfazer e refazer. Ela é aplicada entre os ticks e nunca durante o desenho (INV-04), e o editor grava só pelos formatos da engine. Na fatia 5, entra **só a regra**, escrita no ADR sobre onde mora o ImGui, porque o visualizador não edita nada que se grave. O código dos comandos chega com a primeira edição de verdade.
  - **Onde a casca mora:** depende do ADR sobre onde mora o ImGui (veja a "Próxima ação" do [STATUS](STATUS.md)). Um caminho possível é um módulo da engine só para a autoria, acima do `Engine/Platform` e do `Engine/Render`, que existe só no build de desenvolvimento. O `/planejar` compara as opções para o dono decidir.
  - **Fica de fora da fatia 5:** o editor de mapa e o de dados, os plugins em DLL e o Qt. O dono decide depois, quando os formatos de mapa e de dados estiverem estáveis, se o editor de verdade vem antes do M15. Isso muda o ROADMAP e pede a aprovação dele.
  - **O teste do dono, se a proposta entrar:** abrir o `MuClient --authoring`, ver o menu "Ferramentas" e abrir os painéis. Arrastar e encaixar as janelas, e fechar e reabrir o programa com a arrumação mantida. Escolher um modelo e uma animação com o mouse, sem decorar teclas.
- Prioridade sugerida: alta (decidir no `/planejar` da fatia 5, que é a próxima; a IA estimou uma ou duas tarefas a mais do que um ImGui só para o visualizador)
- Status: aceita na aprovação da spec da fatia 5 (2026-12-12), com o dono respondendo "Sim, aprovo" à decisão 2, e aplicada na fatia 5: a regra dos comandos no ADR 0049 (T04, `c84e507`), a casca no `Engine/Authoring` (T06, `821939e`), os painéis e o menu (T14, `8dbc00e`), a arrumação salva (T15, `267cc9b`), a escolha e o Inspetor (T16, `915dd6b`) e os painéis do visualizador (T19 a T22). A página do [Authoring](modules/authoring.md) descreve a casca.
- Destino: a fatia 5 ([spec](../specs/0005-imgui/spec.md), decisão 2): as janelas acopláveis com a arrumação salva na pasta de usuário, os painéis cadastrados na casca do `Engine/Authoring` (Modelos, Animações e Controles, no visualizador), a escolha única com o painel Inspetor e a regra dos comandos que se desfazem no ADR 0049, sem o código deles. A casca mora no `Engine/Authoring`, só no build de desenvolvimento (decisão 1).

### P-0042: a checagem `docs` recusar os destinos vencidos
- Origem: consolidação de 2026-12-11, achado 22(a) do `auditor`
- Tipo: trava (`scripts/checks/`)
- Evidência: hoje a checagem `docs` só confere a forma do destino de cada item do `docs/TECH_DEBT.md` ("fatia 3" ou "M2", em `_DEBT_DESTINATION`), e não se ele já passou. Quem confere é a leitura do `/consolidar` e da `/retrospectiva`, que pegou destinos vencidos antes (P-0013). A checagem poderia recusar "fatia N" quando a spec `specs/NNNN-*/spec.md` dessa fatia está `concluida`, e o "M0", que já fechou; e, talvez, fazer o mesmo com os destinos das propostas aceitas com algo ainda por fazer. Na consolidação de 2026-12-11, nenhum item estava vencido, então é só prevenção. A IA recomendou registrar como proposta em vez de fazer agora, e o dono respondeu "Sim, como recomendou".
- Prioridade sugerida: baixa (prevenção; analisar na próxima `/retrospectiva`, ou antes se um destino vencido escapar da leitura)
- Status: aceita na retrospectiva da fatia 5 (2026-12-16), com o dono escolhendo "Aceito (Recomendado)", e aplicada na fatia 6 (T01, `3c5a302`), com a trava `scripts/checks/` aprovada na spec da fatia 6 (decisões 7 e 8).
- Destino: a fatia 6 ([spec](../specs/0006-classes-e-monstros/spec.md), CA-01): a `docs` recusa, na coluna "Destino" do `docs/TECH_DEBT.md`, um destino "fatia N" cuja spec está `concluida` (citando a spec) e o "M0", com a linha, o item e o motivo. Os destinos das propostas ficaram de fora, como o plano decidiu.

### P-0041: o plano diz em que camada fica cada regra do original
- Origem: escada de erros, na retrospectiva da fatia 4 (segunda ocorrência)
- Tipo: regra
- Evidência: duas vezes, só a revisão viu o MU perto demais da Engine (INV-03).
  - Na fatia 3, a `terms` foi contornada com números escritos em binário no `Engine/Assets` (achado M1, a P-0031). O significado estava certo, mas o atalho ficou aberto.
  - Na fatia 4, o próprio plano aprovado pôs no `Engine/Animation` quatro números do original: a parada em N − 0,01, o salto do quadro 0 para N − 1 e os dois limites do pulo da mistura das rotações. A revisão os achou (achado I-1, corrigido no `951cb6b` com o `ClipRules`).

  Nos dois casos, nada no plano perguntava em que camada cada número fica. O revisor confere a linha vermelha (item 3 de `.claude/agents/revisor.md`), mas no fim da fatia, depois do código. Uma checagem por máquina não sabe que um número veio da central, então a regra fica no plano.
  - **A proposta:** a seção "Suficiência das descrições" do modelo do plano (`templates/plan.md`) tem uma tabela para cada comportamento. Essa tabela ganha a linha "Camada (INV-03)", que diz onde fica cada regra e cada número da descrição. O que é do jogo fica no módulo do jogo. O que vai para a Engine ou para o Kit diz por que não é do jogo, e os números chegam pelo jogo, com um valor neutro na engine, como o `ClipRules` da fatia 4.
- Prioridade sugerida: média
- Status: aceita e aplicada na retrospectiva da fatia 4 (2026-12-11), com o dono escolhendo "Aceito todas (Recomendado)".
- Destino: a seção "Suficiência das descrições" do modelo do plano (`templates/plan.md`), com a linha "Camada (INV-03)" na tabela de cada comportamento e a regra no texto da seção.

### P-0040: o `verify` no Windows confere também os avisos do Linux
- Origem: escada de erros, na retrospectiva da fatia 4 (o erro voltou em todas as fatias)
- Tipo: trava (`scripts/dev.py` e, se preciso, `.clang-tidy` e `scripts/checks/`)
- Evidência: em todas as fatias, um código passou no `verify` do Windows e quebrou a CI do Linux. A partir da fatia 1, a causa foi sempre a mesma: o MSVC não dá os avisos que o GCC e o Clang dão com as opções do `cmake/NexumModule.cmake` (`-Wextra`, `-Wconversion`, `-Wsign-conversion`, `-Wshadow`), e lá esses avisos são erros.
  - fatia 0: um teste que contava com o jeito como o Windows termina o programa (T06). Este é de outro tipo: um comportamento, e não um aviso;
  - fatia 1: duas conversões de sinal (T09 e T14);
  - fatia 2: um inicializador com nomes sem um campo (T05);
  - fatia 3: um inicializador sem campos, uma função sem uso e uma soma com sinal que só o GCC recusou (T13 e T18);
  - fatia 4: um inicializador sem membros (T09, `7a45670`, corrigido no `7d4cb2b`) e um roteiro do CMake que o CMake 3 do Linux lia com as regras antigas (T07, `513a6a7`, corrigido no `77ef490`).

  A defesa da P-0019 funcionou todas as vezes: a CI do PR em rascunho pegou o erro no push seguinte, antes da revisão. Mas cada vez custou uma rodada vermelha da CI e um commit de correção. A única defesa local é uma nota no `tasks.md`, que pede rodar à mão o `clang-tidy` com esses avisos nos arquivos novos, e ela depende de a IA lembrar. Pela escada, um erro que uma máquina pode ver vira checagem.
  - **A proposta:** o passo `tidy` do `verify` passa a pedir ao `clang-tidy` também os avisos do compilador (`clang-diagnostic-*`), com as mesmas opções do `NexumModule.cmake` e como erro, em todos os arquivos C++. Isso inclui os testes, que recebem só esses avisos, sem as outras regras. Uma checagem também confere que cada roteiro do CMake rodado com `-P` declara `cmake_minimum_required(VERSION 3.28)`.
  - **O limite:** o `clang-tidy` usa os comandos do MSVC. Ele não vê o código que só existe no Linux ou no macOS (os `#if` de cada sistema) nem os avisos que só o GCC dá. A CI do PR em rascunho continua sendo a última defesa.
  - **A conferir no plano:** quanto o `verify` fica mais lento e quantos avisos o código de hoje já tem. Cada aviso é corrigido ou entra numa exceção com o motivo.
- Prioridade sugerida: alta (o erro de compilação voltou em quatro fatias seguidas)
- Status: aceita na retrospectiva da fatia 4 (2026-12-11), com o dono escolhendo "Aceito todas (Recomendado)", e aplicada na fatia 5 (T01, `f9240b2`, o `tidy` com os avisos do Linux, e T02, `3280529`, a checagem `cmake-scripts`).
- Destino: a primeira tarefa da fatia 5, com a mudança nas travas (`scripts/dev.py` e, se preciso, `.clang-tidy` e `scripts/checks/`) pedida na spec, para o "sim" do dono. O plano mede o tempo a mais do `verify` e conta os avisos do código de hoje.

### P-0039: as três regras do original que ficaram no `Engine/Animation`
- Origem: feedback do dono, em 2026-12-11, na revisão da fatia 4, depois do achado I-1
- Tipo: decisão
- Evidência: no achado I-1, o dono escolheu "Tirar da engine agora" para os quatro números do MU que a pergunta citava (a parada em N − 0,01, o salto do quadro 0 para N − 1 e os dois limites do pulo da mistura das rotações). Eles foram para o `kModelClipRules`, em `Mu/Assets` (`951cb6b`). A IA avisou que três regras do original continuaram na engine, porque não estavam na pergunta e a spec de referência as põe lá, e o dono pediu: "Faça a proposta para isso aqui que você falou".
  - **As três regras,** todas da spec das animações da central ("7. A mistura das poses") e da spec dos modelos (`LockPositions`, "Na contagem do tempo"):
    1. **O atraso de uma chave:** a pose mistura a chave que o quadro deixou com a chave do quadro, então mostra o quadro menos uma chave. É por causa dela que o `ClipCursor` guarda a `previousKey` (`DisplayedPose.cpp`, `BlendOfCursor`).
    2. **A amostra depois de um salto:** quando o quadro pulou 2 chaves ou mais, a pose é uma amostra no quadro menos um (`SampleBeforeFrame`).
    3. **O período mais curto com a trava:** um clipe com a raiz travada volta em N − 1, e não em N, e a pose mostrada usa o mesmo período, mesmo num clipe que para no fim (`RepeatPeriod`, em `FrameAdvance.cpp`).
  - **Por que ficaram:** a IV.10 da spec de referência põe no `Engine/Animation` a avaliação da pose, o NLERP "que é o que o original usa", os modos de fim e a trava da raiz "seguindo a regra do `LockPositions`". As três são o jeito de o original escolher as chaves, e não números soltos.
  - **O que muda se saírem:** o modo Enhanced ([ADR 0030](adr/0030-render-forward-classic-e-enhanced.md)) ou outro jogo poderia querer a pose sem o atraso de uma chave (a mistura da chave do quadro com a seguinte) e o período N com a trava, e hoje só conseguiria mudando a engine.
  - **As opções para a decisão:**
    1. **Escolhas no `ClipRules`:** a engine ganha um modo neutro (a chave do quadro misturada com a seguinte, e o período sempre N), e o módulo MU liga as três regras do Classic no `kModelClipRules`. Os exemplos do plano da fatia 4 que provam o CA-11 iriam para o teste do módulo MU, como a tabela da central foi no I-1. É a mudança maior: mexe no cursor, na pose mostrada e nos testes delas.
    2. **Um ADR que registra as três como regras da engine:** o `Engine/Animation` tem o modelo de pose do Classic, e o Enhanced, quando chegar, pede uma escolha nova. Não muda código agora.
    3. **Esperar o modo Enhanced** pedir a pose diferente, sem registrar nada além desta proposta.
- Prioridade sugerida: média (analisar antes do M4, quando os personagens e os monstros passarem a usar a pose mostrada no jogo, e mudar o cursor custar mais)
- Status: aceita na aprovação da spec da fatia 6 (2026-12-17), com o dono respondendo "Aprovo" às 10 decisões recomendadas, entre elas a decisão 4 na opção A (a opção 2 acima), e aplicada na fatia 6 (T16): o [ADR 0051](adr/0051-regras-de-escolha-das-chaves-no-engine-animation.md), sem mudar código.
- Revista na retrospectiva da fatia 4 (2026-12-11), com o dono aceitando a recomendação: continua aberta. O `/planejar` da fatia que animar as classes e os monstros decide.
- Na consolidação de 2026-12-11: a "Prioridade sugerida" fala em "antes do M4", mas o momento de decidir é o da linha acima, o `/planejar` da fatia das classes e dos monstros, que ainda é do M1.
- Revista na retrospectiva da fatia 5 (2026-12-16), com o dono aceitando a recomendação: continua aberta. A próxima é a fatia 6, a das classes e dos monstros, escolhida pelo dono, e o `/planejar` dela decide.
- Destino: a fatia 6 ([spec](../specs/0006-classes-e-monstros/spec.md), decisão 4): o ADR 0051 registra as três regras como o modelo de pose do Classic no `Engine/Animation`, e a página do [Animation](modules/animation.md) o cita. O Enhanced ou outro jogo que quiser outra pose pede uma escolha nova, num ADR novo.

### P-0036: trocar a cópia da spec de referência pela versão da central de 2026-12-05
- Origem: o hook do início da sessão, em 2026-12-06, na fatia 4 depois da T01 ("a spec de referencia mudou na central"), e o resumo da central que o dono colou na conversa
- Tipo: doc (a cópia em `docs/referencia/` é uma trava)
- Evidência: o dono levou à central as 9 perguntas da fatia 4 (os 20 monstros do M1, o desenho dos modelos no Classic e o bloco 3). A central mudou a spec de referência nos commits `37a1ceb` e `873da3a`, e uma parte ainda está sem commit. O front matter passou para `atualizado: 2026-12-05` e ganhou os dois achados novos de render. Os trechos que mudaram:
  - **I.5, IV.7.6 e Apêndice C:** a luz dos modelos é a luz do corpo **multiplicada** pelo fator de direção, e não somada; a grade de luz pode passar de 1, e o corte é feito por vértice (esta parte ainda está sem commit);
  - **IV.12:** o radar de canto sai do Enhanced e vira um recurso novo da interface;
  - **Parte VIII:** as lacunas respondidas;
  - **Apêndice G:** ganha o `light-mood.md`, o que fecha o bloco 3.
  Nenhuma decisão da Parte II parece mudar; a troca confere isso.
- Prioridade sugerida: média. A troca espera a central fazer o commit da parte que falta, para o hash do README da referência ficar estável. A fatia 4 não depende dela: as respostas que a fatia usa estão nas specs da central (`render/luz-e-materiais-dos-modelos.md` e `render/animacoes.md`).
- Status: aceita
- Destino: aplicada na branch `fatia/0004-visualizador` em 2026-12-09, a pedido do dono, com a confirmação dele em cada troca da trava. O dono trouxe a resposta da central: a versão nova está no commit `a8f8460` (2026-12-09), que também trouxe o contorno de seleção desenhado antes do corpo (I.7.4 e a linha 8 da IV.9.1), e "não há outra mudança planejada". Depois da troca, o hook do início da sessão confirmou que a cópia é igual à da central, e o hash novo está no [README da referência](referencia/README.md). Nenhuma decisão da Parte II mudou, e nenhum ADR novo foi preciso.

### P-0035: o plano diz o que acontece quando um comando para no meio
- Origem: escada de erros, na retrospectiva da fatia 3 (segunda ocorrência)
- Tipo: regra
- Evidência: duas vezes, o caso de uma operação interrompida só foi achado na revisão. Na fatia 2, o replay interrompido terminava com sucesso (achado M2, corrigido na própria fatia). Na fatia 3, depois de uma importação interrompida, um resultado errado do mesmo tamanho podia ficar no cache como certo (achado I1 do revisor dos comandos, corrigido no `9afbec8`). Nos dois, o plano não dizia o que devia acontecer quando a operação para no meio. Uma checagem por máquina não sabe quais operações podem parar no meio, então a regra fica no plano.
- Prioridade sugerida: média
- Status: aceita e aplicada na retrospectiva da fatia 3 (2026-12-05). O dono escolheu "Interrupção no plano".
- Destino: a seção "Riscos" do modelo do plano (`templates/plan.md`): para cada comando ou operação que grava ou lê arquivos ou uma sequência de dados, o plano diz o que fica gravado, o que a próxima rodada faz e o teste que prova.

### P-0034: a sabotagem vale só com o teste recompilado e o caso certo falhando
- Origem: escada de erros, na retrospectiva da fatia 3 (mais de uma ocorrência na fatia)
- Tipo: regra
- Evidência: na fatia 3, quatro tarefas tiveram sabotagens refeitas (report, "Erros e lições", item 5): na T09, um filtro de nomes pegava outros testes; na T17, a sabotagem só falhou em outro teste; e na T19 e na T21, três sabotagens rodaram com a anterior ainda compilada. Todas foram refeitas e registradas nos commits. Uma sabotagem que não derruba o caso certo dá uma prova falsa.
- Prioridade sugerida: média
- Status: aceita e aplicada na retrospectiva da fatia 3 (2026-12-05). O dono escolheu "Sabotagem certa".
- Destino: a regra da sabotagem na seção "Testes" da [CONVENTIONS](CONVENTIONS.md): recompilar depois de desligar a conferência, rodar o caso pelo nome exato e conferir que foi ele que falhou, pelo motivo esperado. Nenhuma ferramenta nova; se o erro voltar, um comando do `scripts/dev.py` (trava) pode fazer as três coisas.

### P-0033: os programas de teste gravam os arquivos na pasta de build, de onde quer que rodem
- Origem: escada de erros, na retrospectiva da fatia 3 (segunda ocorrência)
- Tipo: bug
- Evidência: duas vezes, na T10 e na T23, rodar um programa de testes fora da pasta de build criou uma pasta de saída na raiz do repositório (`png_test_output/` e `muimport_test_output/`). As duas foram apagadas antes do commit. Hoje, sete arquivos de teste montam a pasta de saída a partir da pasta atual (`std::filesystem::current_path()`): `FileBytesTest.cpp`, `FileBytesAllocationTest.cpp`, `PathStatusTest.cpp` e `PngTest.cpp` (`Engine/Platform/Tests`), `RecordingTest.cpp` (`Games/MuOnline/Tests`), `InstallationFolder.hpp` (`Games/MuOnline/Tools/MuImport/Tests`) e `ImageComparisonTest.cpp` (`Tools/VisualProof/Tests`). A página `muimport` e o guia de desenvolvimento pedem para rodar de dentro da pasta de build, mas é só texto.
- Prioridade sugerida: baixa
- Status: aceita na retrospectiva da fatia 3 (2026-12-05), com o dono escolhendo "Pastas de teste", e aplicada na fatia 4 (T02, `dbe6e71`).
- Destino: uma tarefa da fatia 4: um ajudante em `tests/support` (que não é trava) dá a pasta de saída dentro da pasta de build, os sete testes passam a usá-lo, e o texto sobre de onde rodar sai da página `muimport` e do guia. O plano da fatia 4 decide se uma checagem também recusa o `current_path()` nos testes; ela mudaria uma trava (`scripts/checks/`).
- Aplicada: a `FreshFolder` de `tests/support/Public/Nexum/TestSupport/OutputFolder.hpp` dá a pasta de saída dentro da pasta de build de cada programa; os sete testes a usam, a [CONVENTIONS](CONVENTIONS.md) ganhou a regra na seção "Testes", e o teste `nexum_test_output_stays_in_the_build_folder` roda um programa de outra pasta e confere que nada foi criado nela (CA-02 da fatia 4). Como a spec da fatia 4 recomendou, nenhuma checagem recusa o `current_path()` por enquanto: a escada de erros pede a checagem só na terceira ocorrência.

### P-0032: um número medido é copiado da saída do comando
- Origem: escada de erros, na retrospectiva da fatia 3 (segunda ocorrência)
- Tipo: regra
- Evidência: duas vezes na fatia 3, um número escrito à mão saiu errado: o commit da T22 dizia 29 sementes do `muimport_ozj`, e são 26 (corrigido na T29); e o tamanho do cache estava como 1,13 GiB, e é 1,10 GiB (corrigido no `/fechar`). Os dois foram escritos de memória, e não copiados da medição. Uma checagem por máquina não sabe de onde veio cada número de um texto.
- Prioridade sugerida: média
- Status: aceita e aplicada na retrospectiva da fatia 3 (2026-12-05). O dono escolheu "Números da medição".
- Destino: a seção "Documentação" da [CONVENTIONS](CONVENTIONS.md): um número medido, num documento ou num commit, é copiado da saída do comando que o mediu.

### P-0031: a checagem `terms` confunde os bytes do UTF-8 com os códigos de pacote do MU
- Origem: revisão da fatia 3 (2026-12-05), achado menor M1 do revisor da Engine
- Tipo: trava (`scripts/checks/` é uma trava)
- Evidência: a checagem `terms` proíbe `0xc1` a `0xc4` na Engine e no Kit (`scripts/checks/forbidden_terms.txt`, linhas 72 a 75), porque são os cabeçalhos dos pacotes do MU. Mas `0xC2` também é o primeiro byte de um caractere de UTF-8 de 2 bytes, e `0xC4` apareceu num byte de um SHA-256 de teste. Para passar na checagem, a fatia 3 escreveu esses números em binário: `0b1100'0010` em `Engine/Assets/Private/Text.cpp` (linhas 26 e 36), `0b1100'0011` e `0b1100'0010` em `Engine/Assets/Tests/ModelTest.cpp` e `0b1100'0100` em `Engine/Assets/Tests/CacheIndexTest.cpp`. O significado está certo, e nada do MU vazou para a Engine. Mas é um jeito de contornar uma trava, e o `Text.cpp` agora é código de referência: numa fatia futura, alguém pode escrever o cabeçalho `C1` de um pacote como `0b1100'0001` em `Engine/Net`, "como na fatia 3", e a linha vermelha não vê.
  - **Caminhos possíveis, para o dono escolher:** (1) a `terms` passa a recusar também a grafia em binário e em decimal desses números, e os usos legítimos ganham uma exceção explícita, com o motivo, numa lista da própria checagem; (2) os números saem da lista da `terms`, e a linha vermelha passa a depender da revisão para os códigos de pacote, que já ficam só no módulo MU e no `packetgen`; (3) a exceção fica registrada no TECH_DEBT, com o "sim" do dono, e os números em binário ficam como estão.
- Prioridade sugerida: média (antes da próxima fatia que mexer em `Engine/Net` ou num formato de texto da Engine)
- Status: aceita na retrospectiva da fatia 3 (2026-12-05), com o dono escolhendo "Fechar o atalho (Recomendado)", o caminho 1, e aplicada na fatia 4 (T01, `4c31a02`).
- Destino: uma tarefa da fatia 4, com a mudança na trava `scripts/checks/` pedida na spec, para o "sim" do dono: a `terms` recusa também a grafia em binário de `0xC1` a `0xC4` na Engine e no Kit, e os 5 usos de hoje entram numa lista de exceções da própria checagem, cada um com o motivo, com os testes da checagem e a sabotagem. A grafia em decimal (193 a 196) fica de fora, porque esses números aparecem em código comum; o plano confere quantos casos ela pegaria, e a revisão continua olhando.
- Aplicada: todo termo hexadecimal da lista da `terms` passa a ser recusado também em binário, e o `scripts/checks/terms_exceptions.txt` libera os 5 usos, um por linha (`caminho:linha ; termo ; motivo`); uma exceção sem uso, repetida ou sem motivo é recusada. Os testes da checagem têm a etiqueta do CA-01 da fatia 4, com as sabotagens.

### P-0027: trocar a cópia da spec de referência pela versão da central de 2026-12-03
- Origem: feedback do dono, em 2026-12-03, e o hook do início da sessão ("a spec de referencia mudou na central")
- Tipo: doc (a cópia em `docs/referencia/` é uma trava)
- Evidência: o dono atualizou a spec na central e pediu para consolidar a troca da cópia na hora.
- Prioridade sugerida: alta
- Status: aceita
- Destino: aplicada na branch `fatia/0003-importador`, a pedido do dono. Depois da troca, o hook do início da sessão confirmou que a cópia é igual à da central, e o hash novo está no [README da referência](referencia/README.md). Nenhum ADR novo foi preciso.

### P-0026: os assets por conta do dev de cada jogo, e o `MuImport` em `Games/MuOnline/Tools/`
- Origem: feedback do dono, em 2026-12-01, depois do merge do PR #13 e antes do `/planejar` da fatia 3
- Tipo: decisão (pede ADRs e mudanças em travas)
- Evidência: o dono perguntou "O MuImporter dentro de Games/MuOnline, melhor ?". Hoje, os ADRs [0020](adr/0020-conteudo-original-e-distribuicao.md) e [0036](adr/0036-conversao-offline-por-etapas.md) dizem que o usuário roda o `muimport`, mas as ferramentas não entram no build de jogador (INV-02), e nenhum documento diz como o jogador o receberia. `Tools/` também mistura ferramentas gerais com as que são só do MU.
  - **Decisões do dono (2026-12-01).** Ele respondeu "Sim para as duas" a estas duas perguntas da IA:
    1. **Os assets:** o dev prepara e distribui os assets já no formato que a engine aceita. Antes, o dono tinha dito: "não faz sentido o player precisar dele, o player já tem que ter os assets no formato da engine, distribuido pelo dev que fez o jogo no Games/".
    2. **As pastas:** o `MuImport` fica em `Games/MuOnline/Tools/`, e o `PacketGen` fica para depois. Antes, o dono tinha dito: "eu acho que seja válido deixar em Games/MuOnline/Tools".
  - **O que ainda não está aprovado:** os textos dos ADRs, as mudanças nas travas, no `docs/VISION.md` e, se for preciso, no `docs/ROADMAP.md`. O dono vê cada um antes. Até os ADRs novos serem aceitos, os atuais continuam valendo.
  - **Recomendações da IA para o planejamento:**
    - **As dependências:** `Tools/` fica com as ferramentas para qualquer jogo. As ferramentas de um jogo podem usar as de `Tools/`, mas não o contrário. O código do jogo não depende de nenhuma das duas pastas, e nenhuma ferramenta entra no build de jogador. O `PacketGen` fica como exceção registrada até ter uma proposta própria.
    - **Os ADRs:** um novo substitui o 0020, e outro trata das ferramentas de cada jogo. É preciso conferir se o 0036 também deve ser substituído e se os ADRs 0002, 0022 e 0033 ficariam em contradição. A cópia da spec não é editada. Os documentos vivos, como o README, o ARCHITECTURE e o CONVENTIONS, também precisam de ajuste.
    - **As travas:** as checagens `architecture`, `terms`, `cpp-rules` e `structure` precisam conhecer a pasta nova, com testes. O resto de `Games/` continua com as regras atuais. As mudanças de pasta e das checagens vêm antes do código do importador.
    - **Em aberto:** o formato do pacote de assets que o dev entrega com o jogo, sem marco definido.
  - **A organização do `MuImport`:** o dono gostou da organização da pasta [`Client.Data`](https://github.com/bernatvadell/muonline/tree/main/Client.Data) de outro cliente de MU: "não estou dizendo para você fazer igual, mas para ver a ideia que foi deixar tudo organizadinho". Esta é a sugestão da IA. O dono pediu para registrá-la, mas não a aprovou como desenho final, e os nomes ficam para o plano:
    - `Formats/`: só do MU, com uma pasta por tipo de conteúdo (`Model/`, `Texture/` e depois `Terrain/`, `Tables/` e `Audio/`). Modelos e tabelas ficam separados, mesmo quando a extensão é a mesma. Cada leitor só lê e confere o arquivo, e os dados ficam separados dele. As cifras compartilhadas ficam em `Crypto/`;
    - `Convert/`: passa do MU para os dados gerais;
    - `Output/`: a parte geral, que prepara e grava o cache e exporta glTF. Não depende das pastas do MU e só vai para `Tools/` quando outra ferramenta precisar dela. As definições dos formatos do cache ficam em `Engine/Assets`;
    - `Report/`: o que foi convertido, os avisos e as falhas;
    - `Tests/`: os testes e o fuzzing de cada leitor, com arquivos inválidos.

    Cada pasta só nasce na fatia que precisar dela. A fatia 3 traz os modelos e as texturas.
  - **Sala limpa:** em 2026-12-01, um agente de leitura de páginas viu só os nomes das pastas e dos arquivos, a página inicial do projeto e a busca pela licença. Nenhum arquivo de código foi aberto. Nenhuma licença foi encontrada (o README fala só em fins educacionais e de pesquisa), e não se sabe de onde veio a leitura dos formatos. A recomendação da IA é não abrir esse código no Nexum. Os formatos e as cifras vêm só da central.
- Prioridade sugerida: alta (tratar no `/planejar` da fatia 3, antes do código do importador)
- Status: aceita
- Destino: aplicada na branch `consolidacao/2026-12-01` (PR #14), a pedido do dono, que respondeu "Acho que sim pra tudo" à lista de mudanças da IA. A proposta entrou no commit `84fb052`, e as mudanças, no commit seguinte. A auditoria geral do `/consolidar` não foi feita.
  - **Os assets:** no [ADR 0041](adr/0041-assets-por-conta-do-dev.md), que substitui o 0020, e no [ADR 0042](adr/0042-conversao-offline-pelo-dev.md), que substitui o 0036.
  - **As pastas e as dependências:** no [ADR 0043](adr/0043-ferramentas-de-cada-jogo.md), que completa o 0002, abre uma exceção ao 0022 e atualiza a pasta do `MuImport` na tabela do 0033. O `PacketGen` continua em `Tools/`, e mudá-lo pede uma proposta própria.
  - **Os documentos:** o `AGENTS.md`, o `revisor`, o README da referência, o VISION, dois links do ROADMAP e os outros documentos vivos, além de um comentário do `.gitignore`. A cópia da spec não mudou. O link do `VISUAL.md` para o ADR 0020 ficou como estava, porque não fazia parte da lista aprovada.
  - **As checagens:** ficam para a primeira tarefa da fatia 3, antes do código do importador ([TD-0041](TECH_DEBT.md)). Elas ainda precisam da aprovação do dono.
  - **Para depois:** a organização interna do `MuImport`, que continua como sugestão para o plano da fatia 3, e o formato do pacote de assets. Na aprovação da spec da fatia 3 (2026-12-01), o dono aprovou a organização e decidiu tratar o formato no ponto de decisão depois do M7 e, de qualquer forma, antes de qualquer distribuição.

### P-0025: trocar a cópia da spec de referência pela versão `f200d26` da central
- Origem: feedback do dono, em 2026-12-01, e o hook do início da sessão ("a spec de referencia mudou na central")
- Tipo: doc (a cópia em `docs/referencia/` é uma trava)
- Evidência: o dono pediu "Trocar a cópia da spec do Caminho B inteira pela versão do commit f200d26 da central, numa branch separada da fatia 0002", com ADRs novos no lugar do 0008 (D-08), do 0016 (D-16), do 0019 (D-19) e do 0031 (D-12). Pediu também: "Preserve as decisões próprias do Nexum", "Não volte a ordem do ROADMAP para a da spec", "Se a spec nova contrariar uma decisão do Nexum, não escolha sozinho" e "Mostre todas as diferenças antes do commit". A `libvorbis` e a `libogg` são só candidatas, e dependem de testes e de aprovação separada.
  - **Conferência:** a cópia na pasta de trabalho, com as mudanças do `1b314af` sem commit, tem o SHA-256 esperado com LF (`172cebba37cf200db54f2048e385bafe45215c7f6184c44c4eac90e98f964d53`). Depois da troca, ele precisa ser `8f2641e7f39e48fe62a26063a25625360ed428e5c737a2db395fe6a78db49b22`. A versão nova foi lida só em parte: as seções em que o número de linhas mudou e alguns trechos vizinhos. Depois da troca, falta comparar os dois textos inteiros.
  - **Pré-requisito:** o merge do PR #12. A `main` ainda não tem o ADR 0035, e a fatia 2 muda vários dos mesmos documentos. Uma branch criada antes poderia ter conflitos, e as regras não permitem rebase nem merge sem `--ff-only` para resolvê-los.
  - **Conflitos para o dono decidir:**
    1. **O `.att`:** pelo ADR 0032 e pelo ROADMAP, a parte 2 do M2 usa os atributos importados e depende do importador do M1. No critério do M1, a spec nova troca "a instalação inteira importa sem falha" por uma lista de formatos sem o `.att`. Falta decidir em que marco ele entra.
    2. **Os áudios:** a spec copia os áudios originais sem recodificar e considera as cópias formatos da engine (D-08). Mas a INV-08 diz que o jogo nunca abre um arquivo original, e a própria IV.4 pede um cabeçalho em cada arquivo nos formatos da engine, que uma cópia idêntica não tem.
    3. **As pastas:** a spec usa `Games/MuOnline/Data/` e `Games/MuOnline/Rules/`. O ADR 0022 define o formato dos módulos e põe as áreas de código em subpastas de `Public/` e `Private/`, mas não prevê uma pasta de dados no módulo.
    4. **Os números de animação:** a D-16 guarda no repositório os dados das ações usadas, com a fonte. Falta definir o limite diante da INV-17, dos ADRs 0016 e 0020 e da sala limpa.
  - **Fora da lista do pedido:** o STATUS, com o histórico e a pendência da data da spec; a tabela e o texto do `docs/adr/README.md`; o "Cache convertido" no GLOSSARY, se os áudios forem copiados; e os links e comentários que citam os ADRs substituídos (`docs/modules/time.md`, `Engine/Time` e `.gitignore`).
  - **Decisões do dono (2026-12-01):** "aceito as 4", as quatro recomendações da IA:
    1. o leitor do `.att`, com fuzzing, entra na parte 2 do M2, no `muimport` criado no M1;
    2. o cache pode ter cópias idênticas dos originais, só para os áudios. O jogo abre apenas a cópia do cache, e o tipo, a versão e o hash ficam no índice do cache. O ADR novo da D-08 registra a exceção, e a INV-08 aponta para ele. O dono disse: "embora o jogo proibe abrir arquivos originais, mas se formos pensar bem haverá o muimporter, então querendo ou não isso vai acontecer";
    3. `Games/MuOnline/Data/` guarda só JSON próprio, e o código das regras fica em `Public/` e `Private/`. Um ADR curto registra a exceção ao 0022, sem substituí-lo;
    4. só entram os números das ações usadas, vindos das specs da central, com fonte e nomes próprios, sem tabelas copiadas. Os valores do `pet.bmd` ficam só no cache.
- Prioridade sugerida: alta (antes do `/planejar` da fatia 3)
- Status: aceita
- Destino: aplicada na branch `consolidacao/spec-f200d26`, depois do merge do PR #12, a pedido do dono. Depois da troca, o SHA-256 da cópia bateu com o esperado, e a comparação com a versão anterior não mostrou outros conflitos. As decisões 1 e 2 estão no [ADR 0036](adr/0036-conversao-offline-por-etapas.md), a 3 no [ADR 0040](adr/0040-pasta-de-dados-do-modulo-mu.md) e a 4 no [ADR 0037](adr/0037-dados-do-jogo-e-animacoes.md). A D-19 está no [ADR 0038](adr/0038-convencoes-mao-direita-e-euler.md). A D-12 está no [ADR 0039](adr/0039-audio-com-catalogo-proprio.md), com a `libvorbis` e a `libogg` só como candidatas. Os itens fora da lista do pedido também foram atualizados.

### P-0024: a checagem `docs` procurar a etiqueta do critério também nos testes em Python e em CMake
- Origem: fatia 2, `/fechar` (a lição da checagem `docs` no report)
- Tipo: trava
- Evidência: a checagem `docs` (`_test_sources`, em `scripts/checks/nexum_checks/docs_check.py`) procura a etiqueta `[NNNN-CA-xx]` só nos arquivos `.cpp` das pastas de teste. Na fatia 2, 2 dos 13 critérios não tinham um teste em C++: o CA-11, provado por 8 testes em Python em `scripts/checks/tests`, e o CA-12, provado pelo teste de integração `tests/integration/openmu/RecordAndReplay.cmake`. Os dois precisaram de uma verificação manual no report, e a checagem recusou o fechamento até ela entrar. Uma verificação manual não liga o critério ao teste que o prova. A mudança: os arquivos `.py` e `.cmake` das pastas de teste (`tests/`, `Tests/` e `scripts/checks/tests/`) entram na busca, com um teste para cada tipo de arquivo e a sabotagem
- Prioridade sugerida: baixa
- Status: aceita na retrospectiva da fatia 2 (2026-11-27), com o dono escolhendo "Tarefas na próxima fatia", e aplicada na fatia 3 (T03, `2963529`).
- Destino: a T03 da fatia 3, na trava `scripts/checks/`, com o "sim" do dono na spec. A `docs` lê a etiqueta que abre a docstring de um teste em Python (pelo módulo `ast`) e a que está sozinha num comentário de CMake, fora dos textos e dos colchetes, nas pastas `tests/`, `Tests/` e `scripts/checks/tests/`; os testes têm a sabotagem. A regra de onde pôr a etiqueta fica na seção "Testes" da [CONVENTIONS](CONVENTIONS.md).

### P-0023: os testes de recusa de antes da regra da P-0020 conferem só que houve recusa
- Origem: escada de erros, na retrospectiva da fatia 2 (terceira ocorrência)
- Tipo: regra
- Evidência: três vezes um teste passou sem provar o que dizia: o do CA-09 da fatia 0 e o do checksum da fatia 1, que originaram a [P-0020](#p-0020-o-teste-de-recusa-confere-o-motivo-e-os-testes-de-risco-são-sabotados), e, na fatia 2, o teste de memória do `ReadFileBytes` (T04, achado M6 da revisão, corrigido no `fb1d5ea`), escrito um dia depois da regra. A escada pede uma conferência por máquina, mas uma busca no texto não basta: nos testes, uma recusa sem um `.error()` nas linhas seguintes (`CHECK_FALSE(x.has_value())` e parecidos) aparece 28 vezes, e a maioria é de um `std::optional`, que não tem motivo. Só o tipo distingue os dois casos, e isso pediria uma checagem própria do clang-tidy ou o teste de mutação, que a P-0020 deixou para o M7. A revisão pegou o caso da fatia 2 e continua conferindo a regra. A mesma busca achou 8 conferências, de antes da regra, que só olham se um `Result` falhou: o contador errado da cifra (`ClientCodecTest.cpp`), a senha longa demais (`PacketExamplesTest.cpp`), o mapa pronto antes dos dados do personagem (`SessionTest.cpp`), quatro da arena do quadro (`FrameArenaTest.cpp`) e o depósito sem espaço (`HandlePoolTest.cpp`)
- Prioridade sugerida: média
- Status: aceita na retrospectiva da fatia 2 (2026-11-27), com o dono escolhendo "Tarefas na próxima fatia", e aplicada na fatia 3 (T05, `b407c25` e `aa2b607`).
- Destino: a T05 da fatia 3, que reviu os testes de recusa das fatias 0 e 1, e não só os 8 da busca, cada um com o motivo exato e a sabotagem onde há risco real de falso positivo (a seção "Testes" da [CONVENTIONS](CONVENTIONS.md)). Passaram a conferir o motivo exato 28 testes em C++, os testes gerados dos 613 pacotes e 7 recusas do `test_packetgen.py`; um teste do transporte passava pelo motivo errado e foi corrigido. Com o "sim" do dono, os testes de recusa das travas em Python (os ganchos do Git e o GCC do `dev.py`) também mudaram. A lista completa fica no corpo dos dois commits e no report da fatia 3. Nenhuma checagem nova; o teste de mutação continua para o M7, se a regra não bastar.

### P-0022: a impressão do estado não pode esquecer um campo novo da visão do mundo
- Origem: fatia 2, revisão independente (achado M5)
- Tipo: regra
- Evidência: a impressão do estado (`StateDigestOf`, em `Games/MuOnline/Private/Recording/StateDigest.cpp`) cobre hoje todos os campos do herói, dos objetos na visão, da aparência, dos itens e do inventário, como o revisor conferiu struct por struct. Mas nada obriga a impressão a mudar quando a visão ganhar um campo. No M4, um campo novo no `WorldObject`, no `Item` ou no herói que o `StateDigestOf` esqueça deixa todos os testes verdes, inclusive os dois valores fixos do `StateDigestTest.cpp`, e o replay passa a ignorar esse campo sem que a versão da impressão mude. Além disso, o valor fixo da cena cheia (`kSceneDigest`) foi calculado por um script que não ficou no repositório, e ninguém consegue refazer a conta. O revisor sugere uma trava de forma no `StateDigest.cpp` (um `static_assert` de tamanho ou da quantidade de campos de cada struct, com a mensagem "atualize a impressão e a versão") e guardar o script ao lado do teste. Um `static_assert` de tamanho varia entre o MSVC, o Clang e o GCC quando a struct tem `std::string`, então a forma da trava precisa ser escolhida com cuidado
- Prioridade sugerida: média (antes do M4, que acrescenta campos à visão do mundo)
- Status: aceita na retrospectiva da fatia 2 (2026-11-27). O dono escolheu "Parte 2 do M2".
- Destino: a parte 2 do M2, a próxima que mexe na visão do mundo (o andar), antes do primeiro campo novo. O plano dela escolhe a forma da trava, que não pode variar entre os três compiladores, e põe o script do valor fixo ao lado do teste.
- Feita na T07 da fatia 9 (2026-12-25, `9a0d9f6`): a impressão lê cada struct da visão com o nome de todos os campos, e um campo a mais não compila. O roteiro `Games/MuOnline/Tests/state_digest_values.py` calcula os dois valores fixos, e um teste em Python confere que são os mesmos ([MU: Recording](modules/mu-recording.md#um-campo-novo-na-visão-do-mundo)).

### P-0021: a falha de uma semente de fuzzing no Windows abre uma janela em vez de falhar na hora
- Origem: fatia 2, T11 (a sabotagem do alvo `muonline_recording`), e feedback do dono
- Tipo: bug
- Evidência: o programa que roda as sementes de cada alvo de fuzzing (`tests/support/FuzzSeedMain.cpp`) não troca por texto a janela "Debug Error! ... abort() has been called" do MSVC, como o `tests/support/DoctestMain.cpp` já faz para os testes comuns. No Windows, quando uma semente falha, o teste fica parado até alguém clicar ou até o limite de 300 s do CTest, em vez de falhar na hora com a mensagem. Na T11, a sabotagem da gravação com o maior tempo levou 312 s para falhar, e a janela apareceu na tela do dono, que mandou a imagem: "Em algum momento isso aqui apareceu, não sei se foi a causa que levou você a corrigir. Mas mesmo assim mandando o que de fato apareceu." O `tests/support/` não é trava; a mudança seria a mesma função do `DoctestMain.cpp` no começo do `main` do `FuzzSeedMain.cpp`, com um teste como o `DoctestMainTest.cpp`
- Prioridade sugerida: média (atrapalha o `verify` e a CI do Windows sempre que uma semente falha)
- Status: aceita na retrospectiva da fatia 2 (2026-11-27), com o dono escolhendo "Tarefas na próxima fatia", e aplicada na fatia 3 (T04, `3149cfd`).
- Destino: a T04 da fatia 3, antes do primeiro alvo de fuzzing do importador. Os dois `main` de `tests/support` escrevem as falhas como texto pela mesma função (`FailuresAsText.hpp`), o das sementes diz o nome de cada uma antes de rodá-la, e o teste `nexum_failing_seed_ends_its_test_at_once` roda uma semente que falha de propósito e termina em menos de 1 segundo, com limite de 30 ([guia de desenvolvimento](setup/DEV.md#testes-sem-as-janelas-de-falha-do-windows)).

### P-0020: o teste de recusa confere o motivo, e os testes de risco são sabotados
- Origem: escada de erros, na retrospectiva da fatia 1 (segunda ocorrência)
- Tipo: regra
- Evidência: duas vezes um teste passou sem provar o que dizia, e só a revisão viu. Na fatia 0, o teste do CA-09 não via a memória que o SDL pede por `malloc` (achado importante da revisão, [TD-0019](TECH_DEBT.md)). Na fatia 1, o teste do checksum errado (CA-02) falhava antes de chegar ao checksum: trocar 1 bit do checksum mudava também o tamanho lido, e o teste só esperava que a leitura falhasse (achado importante da revisão, corrigido no `8242de5`). A correção usou o jeito que pega o problema: desligar a conferência de propósito e ver o teste falhar. Uma ferramenta que sabota o código sozinha (o teste de mutação, como o Mull) faria isso por máquina, mas é uma ferramenta externa nova e pesada para a CI.
- Prioridade sugerida: média
- Status: aceita e aplicada na retrospectiva da fatia 1 (2026-11-26). O dono escolheu "Regra da sabotagem" e pediu um escopo enxuto, "para não multiplicar recompilações e gasto de tokens": "Obrigatório em todo teste de recusa: conferir o motivo/código exato da falha, nunca apenas que falhou" e "Sabotagem (desligar conferência → ver falhar → restaurar): aplicar apenas em critérios críticos, de integração ou com risco real de falso-positivo (ex.: memória/SDL, parsers, checksums e etc, o que você achar justificavel), dispensando em testes unitários triviais".
- Destino: a seção "Testes" da [CONVENTIONS](CONVENTIONS.md) é a dona da regra; o `/implementar` a cita no passo do teste, e o `revisor` a confere (travas em `.claude/`). O teste de mutação fica de fora; ele pode voltar no M7, se a regra não bastar.

### P-0019: o PR em rascunho desde a primeira tarefa, para a CI ver cada push
- Origem: escada de erros, na retrospectiva da fatia 1 (terceira ocorrência)
- Tipo: regra
- Evidência: três vezes um código que passava no Windows quebrou no Linux ou no macOS, e só a CI viu. Na fatia 0, o teste do assert contava com o jeito como o Windows encerra o programa (T06). Na fatia 1, o teste de fuzzing da cifra somava um tamanho sem sinal a um iterador (T09, `18c4269`), e o GCC recusou a soma de um `std::size_t` com um `int`, que o Clang e o MSVC aceitaram (T14, `22b35ab`). Nada chegou à `main`, mas a CI só roda quando a branch tem PR (`.github/workflows/ci.yml`), e na fatia 1 o PR só foi aberto na T10, a pedido do dono. Num teste no computador do dono, o aviso C4365 do MSVC pegou o caso da T09, mas não o da T14, que só o GCC acusa. As opções eram: o PR em rascunho na primeira tarefa; o mesmo, com o aviso C4365 (trava `cmake/`); um build com o GCC num contêiner antes de cada push (um download de vários GB e alguns minutos a mais por tarefa); e deixar como estava.
- Prioridade sugerida: média
- Status: aceita e aplicada na retrospectiva da fatia 1 (2026-11-26). O dono escolheu "PR em rascunho na 1ª tarefa".
- Destino: o `/implementar` abre o PR em rascunho logo depois do commit da lista de tarefas e oferece o aviso automático da CI; uma falha da CI é corrigida antes de a tarefa seguinte fechar (trava `.claude/skills/implementar/`). O [WORKFLOW](WORKFLOW.md) diz o mesmo no ciclo e na seção "Git".

### P-0018: o adaptador de servidor entre o protocolo e o jogo
- Origem: feedback do dono, em 2026-11-26, depois da T18 da fatia 1
- Tipo: decisão
- Evidência: o dono perguntou: "existe alguma forma de criar uma abstração para receber qualquer servidor ? Ou isso já existe ? Ou ainda não." Depois dos exemplos, disse: "Sim, registre". Hoje, a rede da engine (`Engine/Net`) só move bytes, e os eventos neutros (`Mu/World/WorldEvent.hpp`) já são o contrato com os sistemas do jogo (IV.14.4 da spec de referência e [ADR 0010](adr/0010-rede-adaptador-em-camadas.md)). Mas o `OnlineClient` (`Mu/Online`) guarda direto a sessão e a tradução do OpenMU 106.3, e ainda não existem comandos neutros de saída. O replay da fatia 2 é a primeira outra fonte de eventos: sem um encaixe, ele obrigaria a duplicar o cliente online ou a remendá-lo.
  - **A proposta:** um contrato no módulo MU (por exemplo, `ServerAdapter`) com quatro partes: o começo da sessão (conta, senha, servidor e personagem), a entrega dos eventos neutros a cada quadro, o envio de comandos neutros (como andar até uma célula ou atacar um objeto) e o estado (conectando, no mundo, ou caiu, com o motivo). Os eventos e os comandos são valores de tamanho fixo, para o encaixe não pedir memória a cada quadro (INV-13). O contrato fica no módulo MU, e não na engine, porque os eventos e os comandos ainda falam de MU (INV-03).
  - **Duas implementações na fatia 2:** o OpenMU 106.3 ao vivo, com as peças de hoje (`NetworkTransport`, `Session` e `Translator`), e o replay do `.mucap`. Os comandos neutros entram de verdade com o andar, na parte 2 do M2.
  - **Fica fora:** apoiar oficialmente outros servidores (a [VISÃO](VISION.md) diz que o servidor é o OpenMU sem modificações), carregar adaptadores por plugins e descrever protocolos por arquivos de configuração. Um servidor novo exigiria a descrição da central (sala limpa, INV-16) e a origem conferida (INV-17). Reavaliar no ponto de decisão depois do M7.
  - **O que pede:** um ADR, por ser uma mudança de arquitetura, e o "sim" do dono no `/planejar` da fatia 2. A [Regra de três](CONVENTIONS.md#regra-de-três) aceita a abstração antes do terceiro caso, porque é uma fronteira entre camadas.
- Prioridade sugerida: média (entra no planejamento da fatia 2, junto com o replay)
- Status: aceita na retrospectiva da fatia 1 (2026-11-26) e aplicada na fatia 2 (T05, [ADR 0035](adr/0035-adaptador-de-servidor-gravacao-e-replay.md)).
- Destino: o `/planejar` da fatia 2, junto com o replay, com o ADR e o "sim" do dono na spec. O contrato `Mu/Online/ServerAdapter.hpp` tem duas implementações, o `LiveServer` (o OpenMU ao vivo) e o `ReplayServer` (o `.mucap`). Os comandos neutros ficam para a parte 2 do M2 ([TD-0038](TECH_DEBT.md)).

### P-0017: as mensagens de erro da rede em UTF-8 no Windows
- Origem: fatia 1, T14, no teste `muclient_reads_the_password_and_reports_a_closed_connect_server`
- Tipo: bug
- Evidência: no Windows, a razão do fim da conexão chegou ao log com as letras acentuadas trocadas: "could not connect to 127.0.0.1:1: Nenhuma conex�o p�de ser feita porque a m�quina de destino as recusou ativamente." O `Engine/Net` junta ao texto a mensagem de erro do Asio (`error.message()`, em `Engine/Net/Private/Connection.cpp`), e o mais provável é que ela venha do Windows na página de código do sistema, e não em UTF-8; isso precisa ser confirmado antes da correção. A [CONVENTIONS](CONVENTIONS.md) pede UTF-8 em tudo, com a conversão só na borda com o sistema operacional. O defeito é parecido com o [TD-0013](TECH_DEBT.md) (os argumentos da linha de comando na página de código). Hoje ele só atrapalha a leitura do log num Windows em português; as mensagens da sessão, como a recusa do login, são do próprio Nexum e não passam por aqui. Opções a comparar: converter a mensagem para UTF-8 no `Engine/Net`, na borda com o Asio; ou escrever a razão só com o código do erro e um texto próprio, sem a mensagem do sistema.
- Prioridade sugerida: baixa (só a leitura do log no Windows; nenhum comportamento muda)
- Status: aceita
- Destino: o M7, junto com o [TD-0013](TECH_DEBT.md), que tem a mesma causa provável: o texto do Windows na página de código do sistema, e não em UTF-8. Antes da correção, confirmar de onde vem a página de código. Decidido na retrospectiva da fatia 1 (2026-11-26).

### P-0015: uma trava que confira os `NOLINT` novos
- Origem: achado 5 do `auditor`, na consolidação de 2026-11-25 (P-0013), deixado fora dela por ser escopo novo
- Tipo: trava
- Evidência: um comentário `NOLINT` ou `NOLINTNEXTLINE` desliga uma regra do clang-tidy naquela linha, e nada no Nexum confere quando um deles entra. A [CONVENTIONS](CONVENTIONS.md) pede que cada exceção tenha o motivo escrito no código, mas isso é só texto: um `NOLINT` novo apaga a checagem em silêncio, e só a revisão o vê. Hoje existem três, todos com motivo: o `currentLaunch` de `Engine/Platform/Private/Application.cpp` e os dois pontos do profiler em `Engine/Debug/Private/Profiler.cpp`. Depois da explicação, o dono disse "Sim, registre". Opções a comparar:
  - **o resumo de segurança do PR contar os `NOLINT` acrescentados** e listar cada um, como já faz com os testes removidos. É o mais barato: não bloqueia nada e põe cada exceção nova diante do dono antes do merge. Trava: `scripts/checks/` (o `pr_summary.py` e os testes dele);
  - **a checagem `cpp-rules` exigir um comentário com o motivo logo acima** de cada `NOLINT`, e que ele cite a regra desligada, sem `NOLINT` genérico. Trava: `scripts/checks/`;
  - **uma lista fixa de arquivos onde o `NOLINT` é aceito**: a mais rígida, e cada exceção nova pediria uma mudança de trava.

  A recomendação é a primeira, talvez junto com a segunda: a primeira mostra, a segunda impede o `NOLINT` sem motivo.
- Prioridade sugerida: baixa (hoje são só três, todos explicados; cresce com o código do M2 e do M1)
- Status: aceita na retrospectiva da fatia 1 (2026-11-26) e aplicada na fatia 2 (T02): a checagem `cpp-rules` recusa o `NOLINT` sem cada regra ou sem o motivo na linha de cima, e o resumo de segurança do PR lista cada linha nova com `NOLINT`.
- Destino: uma tarefa da fatia 2, com a primeira e a segunda opção: o resumo de segurança do PR lista cada `NOLINT` novo, e a checagem `cpp-rules` exige o motivo (trava `scripts/checks/`). Na fatia 1, um `NOLINTBEGIN` sem motivo entrou em todos os cabeçalhos gerados pelo `packetgen`, e só a revisão viu (achado 8, corrigido no `caaa674`). Como ele estava no modelo do gerador, escrito em Python, o resumo precisa olhar também os arquivos de `Tools/`, e não só o C++. Decidido na retrospectiva da fatia 1 (2026-11-26).

### P-0014: os achados da auditoria externa que esperam a parte 1 do M2
- Origem: feedback do dono, em 2026-11-25, na mesma conversa da P-0013
- Tipo: decisão e regra
- Evidência: os itens 2 e 8 da análise da auditoria externa, aprovados pelo dono junto com os da P-0013 ("Eu gostei de todos os outros pontos do 1, 2, 3, 4, 5, 7, 8, 10"). Eles não podem ser feitos numa consolidação: um é uma decisão da spec da fatia, e o outro só existe depois que a fatia acabar. O dono pediu para deixá-los aqui, em "Abertas": "mova o que não vai agora para uma P-0014 e deixe ainda no Abertas". A numeração abaixo é a da conversa.

  **Para o `/planejar` da parte 1 do M2**

  2. **Decidir se o TD-0015 entra na parte 1 do M2.** Com a janela minimizada e o Vulkan, o `MuClient` gasta 92% de um núcleo ([TECH_DEBT](TECH_DEBT.md)). O critério do [ADR 0032](adr/0032-rede-antes-do-importador.md) pede que o cliente entre no mundo e continue lá sem queda, o que significa longos períodos com o programa aberto, muitas vezes minimizado. **Ação:** o dono decide na spec da fatia.

  **Para a `/retrospectiva` da parte 1 do M2**

  8. **Medir o custo da fatia.** A auditoria concluiu que o processo pesa mais que o código, e o PR #9 (P-0012) foi a resposta. **Ação:** na retrospectiva, anotar quantas sessões e quantas correções a fatia teve, e o tamanho do `tasks.md` e do report, e comparar com a fatia 0 (`specs/0000-fundacao/`: `tasks.md` com 78 KB e report com 24 KB). Os números mostram se a P-0012 bastou.
- Prioridade sugerida: alta para o item 2 (antes da spec da parte 1 do M2); baixa para o item 8
- Status: aceita
- Item 2 decidido em 2026-11-25, na aprovação da spec da fatia 1: o TD-0015 entrou nela e saiu do TECH_DEBT na T18.
- Item 8 feito na retrospectiva da fatia 1 (2026-11-26). O custo da fatia 1, comparado com a fatia 0:

  | Medida | Fatia 0 | Fatia 1 |
  |---|---|---|
  | Sessões | cerca de 8 | 11: o planejamento, 7 de implementação, a revisão, o fechamento com o teste do dono e a retrospectiva |
  | Commits na branch (correções) | 56 (10) | 42 (6: 3 da CI e 3 da revisão) |
  | Linhas novas, fora de `third_party/` | 11,3 mil | 13,7 mil |
  | `tasks.md` | 78 KB | 27 KB |
  | `report.md` | 24 KB | 42 KB |
  | `plan.md` e `spec.md` | 17 KB e 11 KB | 35 KB e 16 KB |

  A P-0012 bastou para o `tasks.md` (66% menor), e os documentos da fatia somam menos (120 KB contra 130 KB) numa fatia com mais código. O peso passou para o report e o plano.
- Destino: nenhuma ação nova agora. O próximo `/consolidar` completo (decidido na aprovação da spec da fatia 3, em 2026-12-01) confere se o report e o plano repetem o que já está noutro lugar: a lista da revisão, por exemplo, aparece no `tasks.md` e no report.
- Conferido na consolidação de 2026-12-11. A repetição se confirmou, e o ganho da P-0012 no `tasks.md` se perdeu nas fatias 3 e 4. Os tamanhos, em KB (`tasks.md`, report e plano): fatia 2, 35, 37 e 19; fatia 3, 92, 47 e 44; fatia 4, 77, 51 e 49. O peso veio das "Decisões do dono", com dezenas de linhas sobre o Auto-fix, e das "Notas para a próxima sessão", que repetiam as páginas dos módulos. Com o "sim" do dono:
  - o `/fechar` move a lista da revisão do `tasks.md` para o report, e o `tasks.md` fica só com o link;
  - uma nota sobre o que já está numa página de módulo, no guia do dev, num ADR ou no plano é só o link, e o `/fechar` tira as notas que a documentação viva passou a cobrir;
  - ligar ou não o Auto-fix não entra em "Decisões do dono".

  As mudanças estão nos modelos `templates/tasks.md` e `templates/report.md` e nas skills `/implementar` e `/fechar`. As specs das fatias já fechadas não mudam. O plano ficou de fora: a auditoria não achou nele a cópia de outro documento.

### P-0016: o código gerado dos pacotes sem estourar a memória do build
- Origem: medição na fatia 1, durante o `verify` da T13, a partir de uma pergunta do dono
- Tipo: trava
- Evidência: o dono mandou uma imagem do Gerenciador de Tarefas durante o `verify`, com 8 compiladores do Visual Studio usando de 1,1 a 1,3 GB cada, a memória em 93% e o disco em uso, e perguntou: "porque tanto processo assim ? As vezes a memoria chega a 99% ... qual motivo ?". O computador tem 15,9 GB. O `packetgen` escreve os 391 pacotes do servidor num cabeçalho só (`ServerToClientPackets.hpp`, 1,2 MB, na pasta de build), e todo arquivo que fala com a rede lê esse cabeçalho inteiro, mesmo usando uns 30 pacotes. Hoje são 9 arquivos `.cpp` do módulo MU e dos testes, mais os testes gerados, e cada tarefa da rede acrescenta outros (a T13 trouxe 4). O `scripts/dev.py` não limita as compilações ao mesmo tempo, e o Ninja usa uma por núcleo lógico, mais duas: até 14 nesta máquina. Quando a memória acaba, o Windows usa o disco, e o build fica lento: no `verify` da T13, o build com sanitizers levou 292 s e o build de jogador, 231 s. O plano da fatia 1 já previa isto como risco ("O tamanho do código gerado"), com a saída de dividir o código gerado. Depois da explicação, o dono disse "Sim, registre a proposta". Opções a comparar:
  - **o gerador escrever arquivos menores**, por exemplo um cabeçalho por pacote ou por grupo, e o `Mu/Protocol/Dialect.hpp` incluir só as variantes que o dialeto usa. Ataca a causa: cada compilação lê só o que usa. Muda o `Tools/PacketGen` e a trava `cmake/` (`NexumPacketGen.cmake`), e talvez o [ADR 0034](adr/0034-packetgen-em-python-no-build.md). Os testes gerados continuam cobrindo todos os pacotes;
  - **limitar quantas compilações rodam ao mesmo tempo**. A variável de ambiente `CMAKE_BUILD_PARALLEL_LEVEL` já faz isso sem mudar nenhuma trava, porque o `dev.py` compila com `cmake --build` e os presets não fixam o número; fixar no `dev.py` muda uma trava. Alivia a memória, mas deixa o build mais lento e não resolve o tamanho do cabeçalho, que cresce com cada arquivo novo da rede.

  A recomendação é a primeira, e a segunda, pela variável de ambiente, só como alívio até lá. A medição do tempo de build, que o plano pede no report, entra junto.
- Prioridade sugerida: média (não bloqueia nada, mas cada tarefa da rede piora o build; resolver antes da parte 2 do M2, que traz mais pacotes)
- Status: aceita em 2026-11-26, na própria fatia 1, entre a T13 e a T14. O dono pediu: "Faça aqui ainda nessa sessão a consolidação da proposta P-0016", "Escolha a opção 1", sem cabeçalho que junte todos os pacotes, e com os testes gerados cobrindo todos os pacotes e os tempos novos para comparar. Destino: o `packetgen` gera um cabeçalho por pacote e testes em arquivos de até 40 pacotes; a trava `cmake/NexumPacketGen.cmake` pede a lista dos arquivos ao gerador; o dialeto ficou em quatro partes (`Mu/Protocol/Dialect/`), e o [ADR 0034](adr/0034-packetgen-em-python-no-build.md) foi atualizado. Os números estão no [report da fatia 1](../specs/0001-rede-ate-o-mundo/report.md).

### P-0013: os achados aprovados da auditoria externa de 2026-11-25
- Origem: feedback do dono, em 2026-11-25, depois de uma auditoria da documentação feita com outro modelo e da conferência dela contra o repositório
- Tipo: regra, trava, doc e decisão (vários itens, cada um com o seu destino)
- Evidência: o dono pediu "confira o que está certo ou o que está errado fazendo uma analise. Não deixe pontos cegos na sua analise" e, depois, "Cite o que deve ser trago para o Nexum da sua analise". Dos itens citados, disse "Eu gostei de todos os outros pontos do 1, 2, 3, 4, 5, 7, 8, 10" e "Sim, registre eles". Depois, pediu para separar o que não pode ser feito agora: "mova o que não vai agora para uma P-0014 e deixe ainda no Abertas e as que podem ser processadas agora você coloca como P-0013 e consolida". Os itens 2 e 8 foram para a P-0014. A numeração abaixo é a da conversa.

  **Destinos**

  1. **Rever os destinos que dizem "M1".** O [ADR 0032](adr/0032-rede-antes-do-importador.md) pôs a parte 1 do M2 antes do M1, e com isso o prazo destes itens andou uma fatia: TD-0015, TD-0017, TD-0019, TD-0020 e TD-0021 ([TECH_DEBT](TECH_DEBT.md)) e a P-0004. **Ação:** conferir o destino de cada um e corrigir o que não fizer mais sentido.

  **Travas (cada uma pede o "sim" do dono)**

  3. **Rever os destinos quando o roteiro mudar de ordem.** A checagem `docs` só confere se o destino está escrito, não se ele ainda faz sentido; foi assim que os itens do item 1 ficaram para trás depois do ADR 0032. **Ação:** um passo na `/retrospectiva` (e no `/consolidar`): "se um ADR mudou a ordem dos marcos, revise os destinos do TECH_DEBT e das propostas abertas". Um aviso automático na checagem `docs` é a alternativa. Travas: `.claude/skills/` e, na alternativa, `scripts/checks/`.
  4. **"Sem estado global mutável" verificado por máquina.** A regra está na [CONVENTIONS](CONVENTIONS.md), mas nenhuma checagem a confere: só a revisão. Hoje existe uma exceção justificada, a lista de pontos do profiler em `Engine/Debug/Private/Profiler.cpp`. **Ação:** ligar no `.clang-tidy` a regra `cppcoreguidelines-avoid-non-const-global-variables`, com a exceção do profiler marcada e explicada no código. Se o dono não aprovar, a CONVENTIONS passa a dizer que a regra é garantida só pela revisão. Trava: `.clang-tidy`.
  5. **O texto do `reinterpret_cast` igual à checagem.** A checagem `cpp-rules` libera o `reinterpret_cast` na pasta inteira `Engine/Platform/Private/`, e não em um ponto só. **Ação:** ou os documentos passam a dizer "na pasta `Engine/Platform/Private/`", ou a checagem é apertada para o arquivo que precisa dele. Trava, no segundo caso: `scripts/checks/`.

  **Hábito do dono, escrito no [WORKFLOW](WORKFLOW.md)**

  7. **Ler o "Resumo de segurança do PR" antes de todo merge.** As guardas do terminal procuram no texto do comando sinais de escrita em travas, e um script (em Python, por exemplo) que escreva numa trava não seria pego por elas. A barreira de verdade é a seção "Resumo de segurança do PR", que a CI gera com as travas alteradas e os testes removidos, junto com o merge, que só o dono faz. **Ação:** se o WORKFLOW ainda não pedir isso de forma explícita na etapa do merge, passa a pedir.

  **Item provisório novo**

  10. **O `revisor` e o `auditor` podem escrever pelo terminal.** Os dois têm a ferramenta de terminal, que bloqueia a escrita em travas, mas não em outros arquivos. Hoje, "só lê" depende da instrução de cada agente. O risco é pequeno. **Ação:** registrar no TECH_DEBT, com destino na próxima `/consolidar`, onde se decide se a lista de ferramentas deles muda ou se o risco é aceito.

  **Fora desta proposta**

  - **Retirados pelo dono:** o item 6 (uma auditoria externa de vez em quando, como passo do `/consolidar`) e o item 11 (uma regra na central para as specs não carregarem a estrutura do código do MuMain). O dono disse que verá o item 11 "em outro momento".
  - **Item 9, para o dono olhar com mais cuidado em outro momento:** os hooks do Claude Code chamam o `powershell`, que só existe no Windows. Em outro sistema, eles falhariam, e o Claude Code seguiria sem a guarda do terminal, a guarda da central, o aviso do início da sessão e a checagem do fim do turno, sem avisar. Continuariam valendo as listas de permissões do `.claude/settings.json`, os hooks do Git, a CI e as regras do GitHub. Enquanto o dono trabalhar só no Windows, não há efeito.
- Prioridade sugerida: alta para o item 1 (antes da spec da parte 1 do M2); média para 3, 4, 5 e 7; baixa para 10
- Status: aceita
- Destino: processada no `/consolidar` de 2026-11-25 (branch `consolidacao/2026-11-25-auditoria`), com o "Sim, consolidar" do dono. A auditoria do `auditor` ficou limitada aos arquivos desta consolidação, a pedido do dono, porque a documentação inteira tinha sido auditada no mesmo dia (P-0012). Cada item:
  - **1:** feito (`5c12a2a`). Dos seis itens, só o TD-0015 depende da ordem nova do roteiro: ele ganhou a nota de que o `/planejar` da parte 1 do M2 decide se entra antes (P-0014). Os outros continuam com o M1 como destino, porque cada um está ligado ao que só o M1 traz: o primeiro material (TD-0017), os shaders e os modelos (TD-0019 e P-0004), o importador (TD-0020) e mais de um depósito de texturas (TD-0021). A auditoria corrigiu dois pontos: o TD-0020 passou para o M2, porque o fuzzing do `LoadPng` está marcado para a parte 1 do M2 (TD-0023) e cairia logo no pedido de 14 GB; e a conferência passou a cobrir também as propostas aceitas com destino no M1 e os outros itens do M1. A P-0005, a P-0010, o TD-0007 e o TD-0014 foram conferidos e continuam no M1, ligados ao ImGui, ao visualizador, ao modo de autoria e à saída do cartão de teste.
  - **3:** feito (`5c12a2a`). A `/retrospectiva` e o `/consolidar` passaram a conferir os destinos quando a ordem dos marcos muda. A auditoria pediu que o passo cubra também as propostas aceitas com o destino ainda por cumprir, e as duas skills passaram a dizer isso. O aviso automático na checagem `docs` foi descartado por enquanto: o passo nas skills basta, e o aviso vira proposta se o passo falhar.
  - **4:** feito (`bbdefdf`). O `.clang-tidy` passou a recusar variáveis globais que podem mudar. A regra achou uma global que a conferência da auditoria não tinha visto, o `currentLaunch` de `Engine/Platform/Private/Application.cpp`: o SDL chama a primeira função do programa sem nenhum dado próprio, e ela é o único caminho até a função de início. Ela e os pontos do profiler ficaram marcados com `NOLINTNEXTLINE` e o motivo, e a [CONVENTIONS](CONVENTIONS.md) diz como uma exceção é aceita. As pastas de testes já ficavam fora da análise, então as macros do doctest não deram falsos avisos. O código do profiler só compila com `NEXUM_PROFILER=ON`, e a análise estática roda sem ele; a CONVENTIONS diz isso, e uma global nova ali fica com a revisão.
  - **5:** nada a mudar. O [guia de desenvolvimento](setup/DEV.md) já dizia "`reinterpret_cast` fora de `Engine/Platform/Private`", igual à checagem; a frase "fora de um ponto só" era da auditoria externa, não dos documentos do Nexum. Nenhum código usa `reinterpret_cast` hoje. Isso corrige a evidência do item. A auditoria lembrou que o `.clang-tidy` também recusa o `reinterpret_cast` no código inteiro (`cppcoreguidelines-pro-type-reinterpret-cast`), então, mesmo em `Engine/Platform/Private/`, ele só passa com um `NOLINT` e o motivo.
  - **7:** feito (`5c12a2a`). A seção "O merge" do [WORKFLOW](WORKFLOW.md) pede que o dono leia o resumo de segurança, e diz onde ele fica: na página "Summary" da execução da CI, no quadro "pr-summary summary". No teste do PR, o dono não o achou na aba "Checks", que o texto citava, e o caminho foi corrigido.
  - **10:** feito (`5c12a2a`), como o TD-0025. O destino ficou `M2`, porque a checagem só aceita uma fatia ou um marco: a decisão é tomada na retrospectiva da parte 1 do M2 ou no próximo `/consolidar`, o que vier primeiro.
  - **Fora desta proposta:** os itens 2 e 8 estão na P-0014, aberta; os itens 6, 9 e 11 ficam como descrito acima.
- Na consolidação de 2026-12-11, o item 10 foi decidido, e o TD-0025 saiu. A auditoria corrigiu a evidência dele: um commit feito pelo agente tira a mudança do `git status` e a leva para o `git log`, e o commit e o `git push` da branch estão liberados no `.claude/settings.json`. O dono escolheu "Aceitar e conferir o Git": a lista de ferramentas do `revisor` e do `auditor` não muda, e o `/revisar` e o `/consolidar` passaram a rodar `git status --short` e `git log --oneline -3` quando o agente responde.

### P-0012: enxugar o ambiente da IA (menos tokens e menos texto repetido)
- Origem: feedback do dono, em 2026-11-25, depois de duas análises do ambiente: uma sobre o consumo de tokens e outra sobre excesso nos agentes, hooks, skills e docs
- Tipo: regra, trava, skill, agente, doc e decisão (vários itens, para processar juntos no `/consolidar`)
- Evidência: o dono perguntou primeiro "o ambiente como está, acaba trazendo o uso de mais tokens que o normal ou o não?" e depois "os agents, hooks, skills, docs, specs e demais .md e etc são bem feitos para o que o projeto pede ou tem excesso?". Depois das respostas, pediu: "pode colocar todos os itens encontrados [...] juntando tudo em uma proposta só. Que eu vou usar o consolidar em seguida". As duas análises concluíram que a base é boa: os hooks, as checagens, a CI e os testes delas, as skills, os agentes e os docs vivos estão na medida e **não devem ser enfraquecidos**. O gasto e o excesso vêm dos itens abaixo.

  **Consumo de tokens**

  1. **A saída do `verify` é longa demais.** Medido em 2026-11-25: sem nada para compilar, o `py scripts/dev.py verify` escreveu cerca de 17 mil caracteres (uns 5 mil tokens). Uns dois terços disso é repetição: o aviso do vcpkg aparece 4 vezes, a configuração do CMake roda 4 vezes, e cerca de 150 linhas são de testes que passaram. Com código para compilar, entra uma linha por arquivo. O `verify` roda depois de cada tarefa e de novo no revisor (a fatia 0 teve 17 tarefas e várias correções), e tudo fica no contexto da sessão até o fim. **Ação:** um modo resumido no `scripts/dev.py`, com uma linha por passo e o detalhe só quando algo falha; o vcpkg sem o aviso de uso (`--no-print-usage`); e a configuração uma vez por tipo de build. O `verify` completo continua rodando depois de cada tarefa. Travas: `scripts/dev.py` e, se for preciso, `CMakePresets.json`; os testes de `scripts/checks/tests/test_dev.py`. **Condição para não perder qualidade:** o resumo mostra os números de cada passo (testes que passaram de quantos, em cada build, e os arquivos analisados); o log completo fica salvo num arquivo dentro de `build/`, para a IA abrir quando precisar; uma falha continua aparecendo inteira; e a CI não muda.
  2. **O `tasks.md` virou diário.** O da fatia 0 tem 78 KB (uns 20 mil tokens) e é lido inteiro a cada retomada, porque é a memória entre sessões. Há tarefas com parágrafos de mil caracteres, e o mesmo conteúdo se repete no report e nos commits. **Ação:** uma regra na skill `/implementar` e no `templates/tasks.md`: cada tarefa com 1 a 3 linhas (o estado, o resultado e o commit). O detalhe vai para a mensagem do commit, e as provas, para o report. Trava: `.claude/skills/`. **Condição para não perder qualidade:** encurta-se só o relato técnico. As decisões do dono (como a escolha dos segundos em `double` na T04 da fatia 0), os bloqueios, as correções pedidas e as "Notas para a próxima sessão" continuam no `tasks.md`, porque ele é a memória entre sessões.
  3. **A spec de referência é lida em pedaços grandes demais.** Ela tem 185 KB e 3.052 linhas (uns 50 mil tokens inteira). O `/planejar` pede só algumas partes, mas a ferramenta de leitura lê até 2.000 linhas por padrão. **Ação:** as skills (`/planejar`, `/consultar-central`) e o `auditor` passam a mandar achar o título da seção com a busca e ler só aquele trecho. A cópia em `docs/referencia/` não muda. Travas: `.claude/skills/` e `.claude/agents/`. **Condição para não perder qualidade:** a skill mantém a lista das seções que sempre se leem (a do marco na Parte VI, os subsistemas da Parte IV, as lacunas da Parte VIII e os números do Apêndice C que a fatia usar) e manda seguir as referências cruzadas que o trecho lido fizer.
  4. **O `PROPOSALS.md` é lido inteiro, mas quase tudo nele já foi processado.** São 181 linhas, das quais só cerca de 35 são propostas abertas, e o `/planejar` e o `/situacao` leem o arquivo todo. **Ação:** levar as processadas para um arquivo próprio (por exemplo `docs/PROPOSALS-processadas.md`), com o link no topo do `PROPOSALS.md`. Antes, conferir se a checagem `docs`, o hook do início da sessão e os testes deles dependem das processadas estarem no mesmo arquivo. **Condição para não perder qualidade:** a `/retrospectiva` e a escada de erros continuam lendo o arquivo das processadas quando precisarem do histórico, e a numeração `P-NNNN` continua contando as duas listas.
  5. **Retirado pelo dono (2026-11-25):** a ideia era o `auditor` usar um modelo mais barato. Ele roda só a cada cerca de 5 fatias, então a economia seria pequena, e um modelo mais fraco deixaria passar contradições sem que ninguém notasse. O `auditor` e o `revisor` continuam com o modelo principal. A numeração dos outros itens foi mantida.
  6. **Conectores do app que o Nexum não usa.** Toda sessão carrega a lista de skills e conectores gerais do app (documentos, Chrome, gráficos e outros), alguns milhares de tokens. **Ação do dono, fora do repositório:** desligar no app os conectores que o Nexum não usa.

  **Excesso de texto**

  7. **Os registros de cada fatia são grandes.** A fatia 0 gerou 130 KB de spec, plano, tarefas e report. O modelo do report tem 15 seções, e várias costumam sair "não se aplica". **Ação:** além do item 2, rever o `templates/report.md`, juntando as seções que andam juntas (por exemplo "Itens provisórios criados" com "Itens provisórios resolvidos", e "Travas alteradas" com "Testes removidos"). Trava: a checagem `docs` em `scripts/checks/`, que exige as seções. **Condição para não perder qualidade:** juntar muda só a arrumação. A checagem continua exigindo o conteúdo de cada parte, principalmente os testes removidos e as travas alteradas, que impedem a IA de enfraquecer um teste ou uma trava sem o dono ver.
  8. **A mesma regra está escrita em vários lugares.** A checklist de sala limpa está no `docs/WORKFLOW.md`, no Apêndice E da spec, na lista do `revisor` e no `templates/report.md`. A definição de pronto está no `AGENTS.md`, no `WORKFLOW.md`, na Parte V.6 da spec e na skill `/verificar`. O que exige aprovação está no `AGENTS.md` e no `WORKFLOW.md`. As cópias divergem com o tempo: o PR da consolidação de 2026-11-25 existe para corrigir contradições entre documentos, skills e checagens. **Ação:** cada regra com um único dono, e os outros lugares só apontam para ele. Por exemplo, a checklist de sala limpa fica só no `WORKFLOW.md`, e o que é proibido ou exige aprovação fica só no `AGENTS.md`, que é carregado em toda sessão. Travas: `AGENTS.md`, `.claude/skills/` e `.claude/agents/`. **Condição para não perder qualidade:** os resumos ficam onde são lidos sempre: no `AGENTS.md` e na lista do `revisor`, que trabalha sem o contexto da sessão e precisa ter a sala limpa na própria lista. Saem só as cópias dos documentos explicativos, como o `WORKFLOW.md`, que passam a apontar para o dono da regra.
  9. **Os ADRs 0001 a 0020 copiam as decisões D-01 a D-20 da spec de referência.** São uns 40 KB repetidos, e quando a spec mudou foi preciso criar 3 ADRs (0029 a 0031) só para acompanhar. **Ação (decisão do dono):** daqui para frente, ADR só para decisões do próprio Nexum e para desvios da spec; uma decisão que só segue a spec é citada pelo número D-xx. Os ADRs existentes ficam como estão, porque são documentos históricos. Muda o `docs/adr/README.md` e, se o dono quiser registrar a mudança de prática, um ADR novo. **Condição para não perder qualidade:** todo desvio da spec continua ganhando um ADR com o motivo.
  10. **A guarda do terminal bloqueia comandos que não escrevem em travas.** O `guard-bash.ps1` bloqueia qualquer comando que cite uma trava e tenha `>`, `Out-File` ou parecido, mesmo quando a escrita vai para outro lugar. Em 2026-11-25, guardar a saída do `verify` num arquivo temporário foi bloqueado, e a memória da IA já registrava o mesmo problema com um `>=` dentro de um comando de leitura. Cada bloqueio falso custa uma volta a mais. **Ação:** deixar de bloquear os casos seguros conhecidos. Travas: `.claude/hooks/` e `tests/hooks/`. **Condição para não perder qualidade (o item mais delicado, porque afrouxa uma trava de segurança):** saber com exatidão para onde um comando escreve é difícil (um nome de arquivo guardado numa variável passaria por uma regra fina), e a regra larga de hoje pega esses casos. Por isso, a regra não tenta adivinhar o destino. Ela libera só uma lista curta de casos seguros: a escrita na pasta temporária da sessão e o `>` que aparece dentro de texto entre aspas, como o `>=` de um filtro. Todos os 98 testes atuais continuam, e entram testes novos para os casos liberados e para as tentativas de escapar (o destino numa variável, a escrita encadeada depois de um caso liberado). Se o dono não aprovar, o item é descartado e a regra fica como está.
  11. **Observação de tempo, sem efeito nos tokens.** Cada ação da IA abre um PowerShell novo para as travas, e um comando de terminal abre dois. Medir quanto isso atrasa antes de propor qualquer mudança.

  **O que não muda:** os arquivos da fatia 0 (`specs/0000-fundacao/`), por pedido do dono ("como a spec da fatia 0 já está feita, então não acho que seria legal mexer nos conteúdos internos dela"); os ADRs existentes; e a cópia da spec em `docs/referencia/`. As regras novas valem a partir da próxima fatia.
  **Regra geral:** cada item vem com uma condição para não perder qualidade, e o `/consolidar` só aplica o item se puder cumprir essa condição.
- Prioridade sugerida: alta para os itens 1, 2 e 8; média para 3, 4, 7 e 10; baixa para 6, 9 e 11 (o item 5 foi retirado)
- Status: aceita
- Destino: processada no `/consolidar` de 2026-11-25 (branch `consolidacao/2026-11-25-ambiente`), com o "Aprovo tudo" do dono para a limpeza proposta depois da auditoria. A auditoria corrigiu três pontos da evidência: o modelo do report tinha 14 seções, não 15; a checagem `docs` nunca exigiu as seções de travas e de testes removidos, então o item 7 passou a acrescentar essa exigência em vez de "manter"; e o resumo do item 1 não pode valer na CI, que não guarda o log. Cada item:
  - **1:** feito (`ff3b4ee`). Fora da CI, o `scripts/dev.py` mostra só os números de cada passo e grava a saída completa em `build/dev-last.log`; uma falha aparece inteira, e `--full` ou a CI mostram tudo. Cada tipo de build é configurado uma vez por comando, e o vcpkg não imprime mais o aviso de uso. Medido no `quick`: cerca de 700 caracteres, contra cerca de 17 mil no `verify` de antes.
  - **2:** feito (`d9231a9`). O `/implementar` e o `templates/tasks.md` pedem no máximo 2 linhas depois da primeira linha de cada tarefa, que o hook lê, e o modelo ganhou a seção "Decisões do dono".
  - **3:** feito (`2b35510`). O `/planejar`, o `auditor` e o `/consultar-central` leem as specs longas por seção. O `/planejar` passou a ler também a Parte VII, como o README da referência já dizia, e os apêndices B e C quando a fatia os usar.
  - **4:** feito do jeito mais barato (`2b35510`). As processadas ficam no mesmo arquivo; o `/planejar` lê só até "Processadas", e o `/situacao` usa a contagem do hook.
  - **5:** retirado pelo dono antes da consolidação.
  - **6:** fica com o dono, fora do repositório: desligar no app os conectores que o Nexum não usa.
  - **7:** feito (`ba65502` e `9a5cd3b`). O modelo do report juntou as travas com os testes removidos e os itens provisórios criados com os resolvidos. A checagem `docs` passou a exigir a seção de travas e testes removidos; os reports antigos, como o da fatia 0, podem manter as duas seções separadas. O resumo do PR passou a contar as linhas removidas dos testes em PowerShell.
  - **8:** feito (`35d38ea`). O `AGENTS.md` ficou dono do que exige aprovação e do que é proibido; o `WORKFLOW.md`, da checklist de sala limpa e da definição de pronto. A seção do `AGENTS.md` virou "A prova de que passou", e o `WORKFLOW.md` corrigiu as camadas de travas para "1 a 4".
  - **9:** feito (`ba65502`). O `docs/adr/README.md` diz quando criar um ADR, e o `/fechar` aponta para ele. Os ADRs existentes não mudaram.
  - **10:** feito (`c63959b`). A guarda libera só a saída gravada na pasta temporária do Windows e o `>` entre aspas, quando o comando não roda outro comando por dentro. Os 98 casos continuam, com 30 novos, 22 deles tentativas de escapar. Continua bloqueada uma mensagem de commit que cite um comando de escrita (como `cp` ou `Out-File`) junto com o nome de uma trava; isso não estava no item e fica como está.
  - **11:** fica para medir quando a demora dos hooks incomodar; nada mudou.
  - **Também nesta consolidação:** a linha da INV-05 no `ARCHITECTURE.md` (`5730a9d`), e um passo novo no `/consolidar` e no `/propor` para as propostas tratadas numa consolidação.

### P-0011: trocar a cópia da spec de referência pela versão de 2026-11-22 da central
- Origem: o hook do início da sessão, em 2026-11-25 ("a spec de referencia mudou na central")
- Tipo: doc (a cópia em `docs/referencia/` é uma trava)
- Evidência: ao responder às perguntas do M2, a central corrigiu 3 trechos da spec em 2026-11-22: o `.att` tem 1 ou 2 bytes por célula (I.3.2 e I.3.3); a regra de bloqueio do A\* não é a que a doc do editor descreve (I.3.2); e a IV.15.1 passou a apontar para a spec de protocolo nova, com uma nota sobre os 13 passos. O front matter da central continua dizendo `atualizado: 2026-11-20`.
- Prioridade sugerida: alta (as correções valem para o M2)
- Status: aceita
- Destino: aplicada na retrospectiva da fatia 0, com o "sim" do dono ("Sim, aplicar"). A cópia ficou idêntica à da central, o que o hook do início da sessão confirmou, e o [README da referência](referencia/README.md) ganhou o hash novo e a linha da atualização. Nenhuma decisão mudou, e nenhum ADR novo foi preciso.

### P-0010: a janela do `MuClient` sem a tela preta no início
- Origem: feedback do dono, no teste da fatia 0
- Tipo: fatia (o começo do programa, no M1)
- Evidência: no teste, o dono viu a janela preta antes do cartão e escreveu: "O timing entre o [info] platform: video driver windows e o [info] render: GPU backend vulkan on NVIDIA GeForce GTX 1060 6GB (driver NVIDIA 582.78.0.0) gera esse delay inicial que faz com que a primeira tela fique preta". Depois, perguntou "quais são as soluções pra isso, ou o que engines ou jogos fazem" e escolheu "Virar proposta".
  - **A causa:** o `MuClient` abre a janela antes de ligar a placa de vídeo (`Games/MuOnline/App/Private/FoundationApp.cpp`). Até o primeiro quadro, a janela não tem nada para mostrar, e o Windows a pinta de preto. Não quebra nenhum critério da fatia 0: acontece uma vez, no início, e o ritmo do laço segue normal depois.
  - **A medição** em 2026-11-21, no computador do dono, com `--frames 1` e a hora de cada linha do log, em 5 execuções:

    | Passo | Vulkan | Direct3D 12 |
    |---|---|---|
    | o vídeo ligado e a janela aberta | 0,07 s | 0,06 s |
    | a placa de vídeo ligada (a linha `GPU backend ...`) | 0,44 s | 0,69 s |
    | o primeiro quadro desenhado (a imagem da janela preparada, o cartão enviado à placa e o primeiro desenho) | 0,75 s | 0,72 s |

    A janela fica preta por uns 0,7 s. A maior parte do tempo é o driver da placa começando, e o Nexum não controla isso.
  - **As soluções** levadas ao dono:
    1. a janela criada escondida e mostrada só depois do primeiro quadro;
    2. a placa de vídeo ligada antes de abrir a janela (o preto cairia para uns 0,3 s);
    3. uma tela de abertura com um logo, desenhada pelo sistema, sem a placa;
    4. a janela pintada com a cor de fundo do jogo no lugar do preto;
    5. uma tela de carregamento, com o resto carregando em paralelo pelos *workers*.
  - **O que as engines e os jogos fazem:** Unity, Unreal e Godot mostram uma tela de abertura configurável enquanto a engine começa (a solução 3). Os programas de desktop feitos com o Electron criam a janela escondida e a mostram quando ela está pronta (a solução 1). Os jogos grandes cobrem o começo com logos e vídeos e depois usam telas de carregamento (as soluções 3 e 5).
  - **A recomendação dada ao dono:**
    - as soluções 1 e 2 juntas, no M1. São simples, tiram o preto e não mudam a arquitetura. Pedem uma opção nova na `Window` (`Engine/Platform`) para abrir escondida e mostrar depois, e a ordem nova no início do `MuClient`;
    - a solução 5 também no M1, quando o `MuClient` começar a carregar arquivos de verdade. O quadro nunca espera por disco (INV-06), então a tela de carregamento vai ser necessária de qualquer jeito;
    - a solução 3 só se o início passar de 1 a 2 segundos antes de qualquer coisa aparecer.
- Prioridade sugerida: baixa (é só aparência e dura menos de 1 segundo; fazer no M1, junto com o início do visualizador)
- Status: aceita, e aplicada na fatia 4 (T19, `0eb5a07`, e T26, `b0f59e7`)
- Destino: o M1, junto com o início do visualizador: as soluções 1 e 2, e a 5 com a tela de carregamento. Decidido na retrospectiva da fatia 0 (2026-11-25).
- Aplicada: a `Window` do `Engine/Platform` abre escondida e aparece com o `Show` (T19), e o `MuClient` liga a placa antes da janela e só a mostra com o primeiro quadro pronto (T26, [MU: Online](modules/mu-online.md)). Nem toda placa desenha numa janela escondida: com o Direct3D 12, a janela aparece com a imagem pronta; com o Vulkan no Windows, ela aparece e o mesmo quadro é enviado logo em seguida. Com a escolha do dono em 2026-12-11 ("Sim, opção 1"), o CA-16 da fatia 4 diz isso. Medido com o código final no computador do dono, com o Vulkan: mostrar a janela leva de 14 a 18 ms, e o quadro sai 2 a 5 ms depois; antes, a janela ficava preta por uns 0,7 s. Da solução 5, o visualizador mostra só a cor de fundo, com "carregando" no título, enquanto os workers leem; a tela de carregamento do jogo chega com os mapas. Se o preto ainda aparecer, sobram a solução 4 (conferir antes se o SDL permite) e a 3.

### P-0005: a checagem `structure` conferir também as bibliotecas opcionais do vcpkg
- Origem: fatia 0, T16 (o registro do Tracy no THIRD_PARTY)
- Tipo: trava (a checagem fica em `scripts/checks/`)
- Evidência: a checagem compara o THIRD_PARTY só com as bibliotecas principais do `vcpkg.json`. O Tracy fica numa opção (*feature*) do `vcpkg.json` e, por isso, não é conferido: ele foi registrado numa lista à parte, fora da tabela que a checagem lê. Uma biblioteca opcional nova poderia entrar sem registro e sem licença conferida.
- Prioridade sugerida: baixa
- Status: aceita, e aplicada na fatia 4 (T03, `1f5e774`)
- Destino: trava, antes da próxima biblioteca opcional do `vcpkg.json`, provavelmente o ImGui do modo de autoria, no M1. Decidido na retrospectiva da fatia 0 (2026-11-25).
- Aplicada: a `structure` confere as bibliotecas das opções do `vcpkg.json` com a tabela "Opcionais" do [THIRD_PARTY](THIRD_PARTY.md), nos dois sentidos, e diz qual opção trouxe uma biblioteca sem registro. O Tracy saiu da lista à parte e passou a ser conferido. A próxima biblioteca opcional foram as ferramentas de shader da T05, e não o ImGui. Os testes da checagem têm a etiqueta do CA-03 da fatia 4, com a sabotagem.

### P-0004: o contador de alocações ver também a memória que o SDL pede
- Origem: fatia 0, T15 (os 35 pedidos de memória do macOS)
- Tipo: trava (o contador fica em `tests/architecture/frame_allocations/`)
- Evidência: o teste do quadro (CA-09) só conta os pedidos feitos por `new`. O SDL pede memória por `malloc`, que o contador não vê. Por isso, a fila sem limite do desenho sem janela só apareceu no macOS, onde o driver da Apple pede memória por `new`. No Windows e no Linux, a mesma fila pode ter crescido sem que o teste visse. O SDL permite trocar as suas funções de memória (`SDL_SetMemoryFunctions`) antes do primeiro pedido. Com isso, o contador veria os pedidos do SDL nos 3 sistemas. A troca seria feita só nos programas de teste e precisa respeitar a INV-10 (cada biblioteca externa atrás de um único módulo).
- Prioridade sugerida: média
- Status: aceita, e aplicada na fatia 4 (T04, `089e61d`)
- Destino: trava, na primeira fatia do M1 que desenhar modelos, junto com o TD-0019, quando os shaders e os modelos trouxerem mais trabalho do SDL para dentro do quadro. Decidido na retrospectiva da fatia 0 (2026-11-25) e ajustado na aprovação da spec da fatia 3 (2026-12-01), que não desenha nada.
- Aplicada: todo programa de teste que liga o contador (`tests/architecture/frame_allocations`) troca as funções de memória do SDL pelas do contador antes do `main`, pelo `ReplaceSdlMemoryFunctions` do `Engine/Platform` ([Platform](modules/platform.md)), e os testes de quadro passam a ver os pedidos do SDL nos 3 sistemas (CA-04 da fatia 4). O TD-0019 saiu da tabela. Com isso, a fila do alvo sem janela passou a deixar 1 quadro, e não 2 (`dc90209`): no Metal, o primeiro uso de uma terceira lista de comandos pedia memória depois do aquecimento.

### P-0007: o `MuClient` nos testes sem as janelas de falha do Windows, e um tempo limite geral para os testes
- Origem: feedback do dono na fatia 0, depois da P-0006, comparando com uma proposta de outro projeto dele
- Tipo: trava (os presets de teste ficam no `CMakePresets.json`)
- Evidência: o dono mandou a proposta de outro projeto, em que um programa de teste abriu a janela "Debug Assertion Failed" do Windows e ficou parado até alguém clicar, e pediu: "Verifique pra mim, se o que a proposta propõe já existe funcionando ou documentado no Nexum Project". No Nexum, o `main` comum dos programas de teste (`tests/support/DoctestMain.cpp`, desde o commit `739471f`) já escreve essas falhas como texto (`_set_abort_behavior` e `_CrtSetReportMode`), com um teste em `nexum_test_main_tests`, e o doctest já transforma em texto as quedas graves no Windows. Ficam de fora:
  1. o `MuClient` não usa esse `main`. Os testes do CTest que rodam o `MuClient` do build de desenvolvimento (a versão, os argumentos, os 300 quadros e a captura) abririam a janela se um assert do C++ ou o `NEXUM_ASSERT`, que chama `std::abort`, disparasse dentro do jogo, e o teste ficaria parado;
  2. não há tempo limite geral para os testes: nem os presets, nem o `scripts/dev.py`, nem a CI definem um. Os testes `muclient_reports_its_version`, `muclient_reports_the_build_kind` e `muclient_refuses_unknown_arguments` rodam o `MuClient` direto, sem limite; os outros passam por scripts com 120 ou 300 segundos. Na CI, um teste parado só seria cortado pelo limite do GitHub, de 6 horas;
  3. a regra não está escrita em nenhum documento, só no comentário do código e no teste.

  Sugestão: um tempo limite geral nos presets de teste, como rede de segurança para qualquer travamento; o `MuClient` de desenvolvimento escrever as falhas como texto quando roda dentro de um teste, mas continuar abrindo a janela quando um desenvolvedor o roda à mão, porque ela ajuda a investigar; e uma linha no `docs/setup/DEV.md`
- Prioridade sugerida: média
- Status: aceita
- Destino: trava e código da engine, aplicados na própria branch `fatia/0000-fundacao`, antes do `/revisar`, a pedido do dono ("Mas quero que você já analise a proposta P-0007 agora."). Mudaram:
  - o `CMakePresets.json`: os presets de teste dão a cada teste no máximo 300 segundos e ligam a variável `NEXUM_FAILURES_AS_TEXT`;
  - o `Engine/Platform` ganhou o `Nexum/Platform/FailureReports.hpp`, que, com a variável ligada, desliga as janelas do `abort` e dos asserts da biblioteca do C, encerra na hora quando uma função da biblioteca do C recebe um argumento inválido e desliga a janela de queda do Windows. Um teste novo (`FailureReportsTest.cpp`) confere a variável e o modo das falhas;
  - o `MuClient` e o `visualproof` chamam essa função na primeira linha do `main`. Ela não ficou no `RunApplication`, porque a versão, os argumentos e a captura do `MuClient` terminam antes dele;
  - o `docs/setup/DEV.md` e o `docs/ARCHITECTURE.md` explicam a regra.

  Provas com uma falha de propósito no `MuClient`, desfeita depois. Um índice fora de uma lista saiu como texto ("Assertion failed: vector subscript out of range") em 0,5 s, sem janela; sem a janela de queda desligada, o mesmo teste levou 4 a 5 s, e 28 s na primeira vez. Uma string nula passada ao `fputs` saiu como "a function of the C runtime received an invalid parameter" em 1 s. Nos programas de teste comuns, a mesma falha já terminava em 0,2 s, porque o doctest desliga a janela de queda sozinho. O tempo limite aparece no CTest como "Test timeout computed to be: 300"

### P-0006: a etapa da fatia calculada a partir do tasks.md, para o ciclo inteiro
- Origem: feedback do dono na fatia 0, depois da T17
- Tipo: trava (o hook do início da sessão, as skills do ciclo e os testes dos hooks)
- Evidência: nas palavras do dono, "quando todas as tarefas da fatia são concluídas, uma nova sessão quando chamado o /situacao só sabe que tem o /revisar pendente por causa das tarefas concluídas", "assim como para o restante do fluxo que aparece no WORKFLOW". Depois da última tarefa, nenhuma etapa deixa uma marca que o hook leia: a revisão, o fechamento, o teste do dono, a retrospectiva e o merge. O hook só diz "Todas as tarefas estao feitas". Uma sessão nova depois do `/revisar` não saberia que a revisão já foi feita. O campo `fase` do STATUS, que ninguém atualiza, ainda diz `em-andamento`, com a data de 2026-11-20. Proposta, seguindo a ideia da P-0003 (o estado calculado, não copiado):
  1. o `tasks.md` (e o modelo dele) ganha, depois das tarefas, uma lista de etapas: Revisão, Fechamento, Teste do dono e Retrospectiva. Cada skill marca a sua ao terminar, com a data e o commit; o teste do dono é marcado quando ele conta o resultado;
  2. o hook do início da sessão lê essa lista, a spec e as tarefas, e mostra a etapa, o próximo passo e quem age (o dono ou a IA), para o ciclo inteiro do WORKFLOW: sem fatia, spec em rascunho, tarefas, tarefa bloqueada, revisão, fechamento, teste do dono, retrospectiva, merge e a branch já na `main`;
  3. o hook avisa quando algo não bate: o fechamento marcado sem o `report.md`, uma mudança no código depois da revisão, ou a branch já na `main` com o STATUS ainda apontando para a fatia;
  4. o `/situacao` usa essa linha, em vez de deduzir a etapa;
  5. o campo `fase` sai do STATUS, pelo mesmo motivo da P-0003;
  6. um teste por etapa nos testes dos hooks, e uma linha no WORKFLOW dizendo onde a etapa fica.
  Até a mudança, a linha "Onde parou" das notas do `tasks.md` serve de apoio, atualizada por cada etapa.
- Prioridade sugerida: alta (processar na `/retrospectiva` da fatia 0, no mesmo PR, para a fatia 1 já começar com isso)
- Status: aceita
- Destino: trava e skill, aplicadas na própria branch `fatia/0000-fundacao`, antes do `/revisar`, a pedido do dono ("Faça melhor, já analise essa proposta agora e aqui nessa sessão. Assim na nova sessão as coisas vão funcionar corretamente desde já."). Mudaram:
  - o hook `session-start`, que escreve a etapa, o próximo passo e quem age, com os avisos dos itens 2 e 3;
  - os testes dos hooks (`tests/hooks/session-start.tests.ps1`), com um caso por etapa e por aviso;
  - o modelo `templates/tasks.md` e o `tasks.md` da fatia 0, que ganharam a lista "Etapas";
  - as skills `/revisar`, `/fechar` e `/retrospectiva`, que marcam a sua etapa, e a `/situacao`, que usa a linha do hook;
  - o `docs/WORKFLOW.md`, que diz onde fica a etapa.

  O item 5 ficou de fora: o campo `fase` do STATUS só diz se há uma fatia em andamento, muda só no `/planejar` e na `/retrospectiva`, e a checagem `docs` exige o campo. Ele não estava errado; a etapa fina é que não tinha onde ficar, e agora fica no `tasks.md`.

### P-0003: o estado da fatia calculado a partir do tasks.md, sem repetição
- Origem: feedback do dono na fatia 0, depois da T03
- Tipo: trava
- Evidência: depois das tarefas T01 a T03, o `tasks.md` estava certo, mas o STATUS ainda dizia que a próxima ação "começa pela sondagem", e a memória da IA também. Nenhum lugar dizia que o aviso automático da CI vale só para a sessão que o ligou. Tudo foi corrigido à mão no commit `0e51420`, e a própria correção repetiu no STATUS "3 de 17 tarefas feitas" e "a partir da T04", que vão envelhecer de novo. O dono perguntou "Acha que devemos ter uma skil ou alguma mudança nos docs para quando por exemplo, isso acontecer ? exemplo, uma tarefa é terminada aqui, mas não tenho certeza que existem arquivos desatualizados que fará com que a nova sessão não reconheça as coisas corretamente.", depois "Você acha que as suas 3 sugestões seria melhor que do jeito que está ?" e, com a versão menor, "Sim, registrar". A proposta:
  1. o hook do início da sessão lê o `tasks.md` da fatia atual e mostra quantas tarefas estão feitas, em andamento, bloqueadas e pendentes, e qual é a próxima, com um teste nos testes dos hooks;
  2. uma regra: o STATUS aponta para o `tasks.md` e não repete números de tarefa nem contagens. O "3 de 17" e o "a partir da T04" saem do STATUS;
  3. uma linha no `/situacao`: dizer se o PR está em rascunho e lembrar que o aviso automático da CI vale só para a sessão que o ligou.

  Fica de fora uma checagem da fase do STATUS contra o status da spec: ela não teria pegado este caso, porque o erro estava numa frase. Muda travas: o hook `session-start`, os testes dos hooks e a skill `/situacao`
- Prioridade sugerida: média (aplicar antes de muitas sessões novas na fatia 0)
- Status: aceita
- Destino: trava, regra e skill, aplicadas na branch `consolidacao/proposta-p-0003` a pedido do dono ("Bom, quero que você adiante assim como foi com a P-0002"). A branch sai da `fatia/0000-fundacao`, e o PR dela entra nessa branch, para as sessões da fatia 0 já terem o resumo novo. Mudaram:
  - o hook `session-start`, que conta as tarefas e mostra a próxima;
  - os testes dos hooks (`tests/hooks/session-start.tests.ps1`);
  - a skill `/situacao` (o andamento vem do `tasks.md`; o PR em rascunho e o aviso automático por sessão);
  - o `docs/WORKFLOW.md` (a regra) e o STATUS, que deixou de repetir números de tarefa.

### P-0002: conferir se a descrição da central basta antes de aprovar a spec
- Origem: feedback do dono, depois do merge da preparação
- Tipo: skill
- Evidência: o dono perguntou "como que o planejar confia que a descrição basta para o comportamento e não que a descrição está faltando ou resumida demais ?" e pediu "Sim, registre". Hoje a primeira avaliação é julgamento da IA no passo 3 do `/planejar`. As outras redes (parar no `/implementar`, o revisor, os testes de paridade) pegam a falta tarde, depois de parte do código escrito. A proposta acrescenta ao `/planejar` e ao `templates/plan.md`:
  1. uma checklist por comportamento reproduzido do original (entradas e saídas, ordem dos passos, tempos por tick ou por quadro, limites e casos de erro, números com fonte), em que cada item vazio vira uma pergunta para a central antes da aprovação;
  2. dois ou três exemplos de entrada e resultado esperado, escritos no plano só a partir da descrição; nos casos delicados, pedidos à central.

  A checagem `docs` pode passar a exigir essa seção nos planos aprovados. Muda uma trava (a skill) e o modelo do plano
- Prioridade sugerida: média (aplicar antes do M1 e do M2, os marcos com mais comportamento do original)
- Status: aceita
- Destino: trava e skill, aplicadas na branch `consolidacao/proposta-p-0002` a pedido do dono ("não conseguiria adiantar já a P-0002 aqui nesta sessão mesmo ?"). Mudaram:
  - a skill `/planejar` (passo 3);
  - o `/implementar` (os exemplos viram testes);
  - o revisor;
  - o `templates/plan.md` (seção "Suficiência das descrições");
  - a checagem `docs`, que exige a seção e recusa um plano aprovado com "Perguntas abertas para a central";
  - o `docs/WORKFLOW.md` e o `docs/setup/DEV.md`.
