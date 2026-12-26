---
id: 0009
titulo: O andar, com o clique no mapa, o caminho e a previsão
status: em-andamento
aprovada-em: 2026-12-25
marco: M2
---

# Fatia 9: O andar

## Resumo para o dono

No fim desta fatia, você entra no OpenMU com o mapa em 2D aberto, clica num lugar com o botão direito, e o seu personagem anda até lá, desviando das paredes. Ele começa a andar na hora, sem esperar a resposta, e obedece quando o servidor corrige a posição. Os outros também passam a andar passo a passo, em vez de pular para o destino.

Esta fatia fecha o M2. Para isso, o personagem precisa andar 30 minutos no seu OpenMU local sem queda, sem nenhuma correção e sem nenhum aviso no log do servidor, e cada um dos 8 alvos de fuzzing que faltam precisa rodar 1 hora sem falha. Antes do andar entram os consertos e as regras que você já aceitou.

## Decisões desta fatia

Estes pontos pedem o seu "sim" junto com a spec. Cada um traz a opção recomendada. O dono aprovou a spec em 2026-12-25, com as 11 decisões recomendadas: "Aprovo a spec (Recomendado)". Antes, ele respondeu a seis delas em separado: "Nenhum aviso (Recomendado)" (decisão 1), "Botão direito (Recomendado)" (decisão 2), "Só a versão 2 (Recomendado)" (decisão 5), "Deixar para o M7 (Recomendado)" (decisão 7), "Passar para o M3 (Recomendado)" (decisão 8) e "Sim, autorizo todas (Recomendado)" (decisão 9).

1. **O critério dos 30 minutos fica rígido: nenhum aviso (recomendado).** A central avisou que a versão do OpenMU que usamos (0.10.1) pode dar um aviso de posição sem culpa do cliente. Conferi de onde ele vem: só do pacote "parei aqui", que esta fatia não envia. Então não preciso de exceção: qualquer aviso conta como falha e é investigado. Se eu provar que um aviso é só da 0.10.1, trago a prova, e a escolha é sua. A 0.10.1 ainda é a versão mais nova publicada (conferido em 2026-12-25).
   - As outras opções: ignorar de antemão esse aviso (deixaria uma porta aberta sem necessidade) ou montar um servidor a partir do código mais novo do OpenMU (mais trabalho, e deixaria de ser o servidor publicado).
2. **Quem manda andar é o botão direito do mouse (recomendado).** Na ferramenta do mapa, o esquerdo já escolhe uma célula ou um objeto e arrasta o mapa. No jogo em 3D, o andar volta para o botão esquerdo, como no original.
   - A outra opção, andar com o esquerdo, tiraria a escolha com o clique ou faria as duas coisas de uma vez.
3. **O personagem continua sozinho até onde você clicou (recomendado).** O cliente original para no fim do primeiro trecho, porque lá o clique nunca passa da tela. No mapa em 2D, dá para clicar bem mais longe. A spec de referência já diz que continuar é uma escolha válida do Nexum.
   - A outra opção, parar como o original, obrigaria a clicar várias vezes num caminho longo.
4. **O caminho usa a regra mais rígida, a do servidor (recomendado).** O cliente original aceita algumas células que o servidor recusa, e lá o personagem volta para trás. O Nexum nunca pede um passo que a grade do mapa mostra bloqueado para o servidor. O resto da busca segue o original: no mapa de Lorencia, ela deu exatamente os caminhos que o cliente original pediu nas capturas da central.
5. **Dois formatos crescem, com dois ADRs.** O contrato entre o jogo e o servidor ganha o primeiro comando do jogador, o andar, e a gravação `.mucap` passa para a versão 2, que guarda esses comandos ([TD-0038](../../docs/TECH_DEBT.md)). Vira o ADR 0055. As escolhas do andar que diferem do original (as decisões 3 e 4 e o trecho de até 13 passos) viram o ADR 0056. O pacote enviado ao servidor é o do OpenMU, sem mudança.
   - **O que muda para você:** as gravações da versão 1, como o `build\mapa.mucap` do seu último teste, deixam de abrir, com um motivo claro. A gravação de referência do repositório é refeita.
   - A outra opção, ler as duas versões, manteria código para gravações que se refazem em 1 minuto.
6. **O jeito de andar 30 minutos sem ninguém clicando (recomendado).** A ferramenta do mapa ganha uma opção de linha de comando, `--walk X,Y`, repetida para cada ponto de uma volta. O personagem anda de um ponto ao outro e recomeça. Só o build de desenvolvimento a tem.
7. **A rodada de fuzzing de toda noite ([TD-0072](../../docs/TECH_DEBT.md)): passar para o M7 (recomendado).** Hoje, cada leitor que muda ganha a hora dele, e o M2 fecha com a hora de todos os 8 que faltam. Uma rodada noturna simples recomeçaria do zero toda noite, sobre um código que quase não muda, e cada falha dela pediria uma sessão. A versão que vale a pena guarda o que cada noite aprendeu, e é trabalho para o fechamento da Fase 1.
   - A outra opção, fazer agora: um rodízio de 4 alvos por noite, no GitHub, sem custo. É mais uma tarefa e uma mudança na trava `.github/`.
8. **A conta de máquina ([TD-0009](../../docs/TECH_DEBT.md)): passar para o M3 (recomendado),** como o próprio item prevê enquanto o suporte do GitHub não libera a `nexum-ci-dev`. Nada muda no dia a dia.
   - A outra opção, adotar de vez a `lemuria-ci-dev`, pede um ADR no lugar da regra que não mistura as contas dos dois projetos.
9. **As travas, num "sim" só.** Cada edição ainda pede a sua confirmação na hora, com a explicação:
   - **`scripts/dev.py`:** o aviso do parâmetro com o nome de um campo, que hoje só a CI pega ([P-0062](../../docs/PROPOSALS.md)), e o comando para rodar um alvo ou um teste só ([P-0072](../../docs/PROPOSALS.md));
   - **`scripts/checks/`:** a checagem `terms` que manda apagar uma exceção certa ([P-0065](../../docs/PROPOSALS.md)), os testes em Python desta fatia, que só rodam nessa pasta (os do `dev.py`, os do roteiro da P-0022 e os do roteiro que lê o log do servidor), e, com o M2 fechado, a checagem `docs` recusando o M2 como destino;
   - **`.claude/hooks/` e `tests/hooks/`:** a guarda do terminal, que passa a recusar o jeito errado de compilar e testar e diz o certo (P-0072);
   - **`.claude/skills/fechar/`:** a regra de eu rodar antes o seu passo a passo ([P-0070](../../docs/PROPOSALS.md));
   - **`tests/architecture/OtherGame/`:** o "outro jogo", que prova que a busca de caminho do Kit serve a um jogo que não é o MU;
   - **`tests/visual/approved/`:** a imagem nova da cena do mapa, que só você copia para lá.
10. **Tudo cabe numa fatia só (recomendado).** São cerca de 26 tarefas, menos que as 28 da fatia 8. Todas as propostas que você aceitou para ela entram: a P-0022, a P-0062, a P-0063, a P-0065, a P-0067, a P-0068, a P-0070, a P-0071 e a P-0072. Se a fatia crescer no caminho, o que pode sair sem quebrar o resto é o andar passo a passo dos outros ([TD-0074](../../docs/TECH_DEBT.md)), e a escolha é sua.
11. **Nenhuma biblioteca nova.**

## Escopo

**Os consertos e as regras que você já aceitou, antes do andar:**

- rodar um alvo ou um teste só pelo `scripts/dev.py`, com o jeito errado bloqueado (P-0072);
- o aviso do parâmetro com o nome de um campo no `verify` (P-0062) e a exceção certa que a `terms` mandava apagar (P-0065);
- um teste que trava diz em qual caso parou (P-0068);
- um replay que só acha a diferença ao fechar termina com erro (P-0063);
- o resumo dos tempos de quadro da sessão inteira, escrito pelo programa (P-0071);
- a impressão do estado que não deixa esquecer um campo novo, com o roteiro que calcula os valores fixos dos testes (P-0022);
- a lista das áreas completa (P-0067) e o `/fechar` com o passo a passo rodado antes (P-0070).

**O andar, no Kit, sem nada do MU:**

- a camada de ocupação da grade: as células onde há alguém, refeita a cada tick;
- a busca de caminho (o A\*), com os custos, os limites e as regras vindos do jogo;
- os passos no ritmo do jogo, com a posição entre duas células;
- a previsão: o trecho pedido, o confirmado, o encurtado e o corrigido.

**O andar, no módulo MU:**

- os números e as regras do original, cada um com a fonte da central;
- o comando de andar no contrato do servidor, e o pacote que o OpenMU espera;
- o `.mucap` versão 2, com os comandos, na gravação e no replay;
- os outros jogadores e os monstros andando passo a passo (TD-0074).

**Na ferramenta do mapa:**

- o botão direito manda andar, e o mapa mostra o caminho e o destino;
- as marcas andam de célula em célula, com o traço da direção de volta;
- os avisos do que o servidor corrigiu ou não respondeu;
- a volta automática do `--walk`.

**Para fechar o M2:** os 30 minutos andando, a hora de fuzzing dos 8 alvos que faltam ([TD-0026](../../docs/TECH_DEBT.md)) e os documentos.

## Fora do escopo

- **O andar no mundo em 3D,** com o clique na tela do jogo, e as animações: M3 e M4.
- **A velocidade de cada personagem e de cada monstro.** Todos andam no ritmo básico do original. Quem tem botas +5, asas, montaria ou uma classe que já corre anda mais rápido no servidor do que na tela: M4, com a pergunta que o roteiro já reserva para a central.
- **Segurar o botão para seguir o ponteiro,** a curva suave entre as células, parar no meio e virar sem andar: M4.
- **Quem conta como obstáculo:** por enquanto, todo objeto na visão, também os mortos e as armadilhas. Isso só muda o desvio, porque o servidor não confere personagens no caminho: M4.
- **Morrer e renascer.** O personagem que morre não volta a andar sem entrar de novo: M5.
- **As células que o servidor muda durante a sessão** continuam sem entrar no caminho ([TD-0075](../../docs/TECH_DEBT.md)): M4. Lorencia não muda células.
- **A troca de mapa:** M4 ([TD-0078](../../docs/TECH_DEBT.md)).
- **A rodada de fuzzing de toda noite:** M7, pela decisão 7.
- **As outras propostas abertas** continuam abertas, cada uma com o momento de decidir que a retrospectiva da fatia 8 anotou.

## Critérios de aceitação

**Os consertos e as regras:**

- **CA-01:** Um comando do `scripts/dev.py` compila um alvo e roda os testes dele, no build comum ou no com sanitizers, com um caso só se pedido, e repete quantas vezes eu pedir, parando na primeira falha. A guarda do terminal recusa o `cmake --build`, o `ctest` e um programa de teste de `build/` chamados direto, e diz o comando certo. Uma mensagem de commit ou uma busca que cite esses nomes passa. Os usos que o guia do dev manda (o profiler, os shaders e os testes com o servidor e com os arquivos reais) continuam possíveis.
- **CA-02:** O `verify` daqui recusa um parâmetro de construtor com o nome de um campo da classe, como o GCC da CI, e o código de hoje passa. A `terms` recusa um número do jogo na primeira linha de um arquivo sem mandar apagar a exceção que vale para a segunda.
- **CA-03:** Um programa de teste que é parado no meio de um caso, ou que cai, já escreveu o nome desse caso na saída.
- **CA-04:** Uma sessão cujo replay só acha a diferença ao fechar termina com o código de erro, nas duas janelas que têm sessão.
- **CA-05:** No fim, o `MuClient` escreve no log uma linha com o resumo dos tempos de quadro da sessão inteira: os quadros, a média, a menor e a maior marca do pior 1% entre os relatórios, o maior quadro e os ticks perdidos. Vale para as três janelas, e os quadros não pedem memória por causa dela.
- **CA-06:** Um campo novo no herói, nos objetos, na aparência, nos itens ou no inventário da visão do mundo não compila, nos três compiladores, enquanto a impressão do estado não o tratar. O roteiro que calcula os valores fixos do teste fica no repositório, e um teste confere que ele dá os mesmos valores.
- **CA-07:** O `/fechar` manda rodar antes cada passo do teste do dono, copiar o que foi visto e dizer o que não deu para rodar. A área `MapTool` declara que usa a `Session` (só a época), e o cabeçalho que a cena de prova usa é incluído direto.

**O andar:**

- **CA-08:** A busca de caminho do Kit dá os caminhos dos exemplos do plano: os três pedidos das capturas reais, a parede, o canto, o destino bloqueado, o personagem no destino, o clique longe e os que não têm caminho. Ela não pede memória depois de criada, e o "outro jogo" a usa com outros custos. Na grade de Lorencia do cache do dono, a caminhada de 39 células medida pela central sai com os mesmos três pedidos.
- **CA-09:** Cada passo leva o tempo do servidor, 333,3 ms reto e 471,4 ms na diagonal, em ticks de 40 ms, com a sobra de um passo passando para o seguinte: os ticks em que cada passo termina são os do plano.
- **CA-10:** A previsão segue a tabela do plano: o trecho confirmado, o encurtado pelo servidor, a correção, o andar que o servidor manda sem pedido e o pedido sem resposta. Nenhum trecho novo sai antes de o personagem chegar ao fim do anterior e de o servidor responder a ele, a não ser por um clique novo.
- **CA-11:** Os pedidos de andar saem com os bytes exatos dos vetores da central. Nenhum tem mais de 13 passos, nenhum pisa numa célula que a regra do servidor bloqueia na grade, e cada um parte da célula em que o personagem está.
- **CA-12:** O comando de andar passa pelo contrato do servidor: ao vivo, ele vira o pacote e entra na gravação; no replay, ele vem da gravação e o personagem o encena igual, sem calcular o caminho. O clique durante um replay não faz nada.
- **CA-13:** O `.mucap` versão 2 tem os bytes fixados num teste, guarda os comandos no tick em que saíram e recusa cada caso inválido com o motivo exato, inclusive um arquivo da versão 1. A gravação de referência nova tem uma caminhada, e o replay dela confere todos os ticks e pontos de controle nos 3 sistemas.
- **CA-14:** No mapa, o botão direito manda andar até a célula, e o caminho e o destino aparecem. Um clique novo no meio do caminho muda o destino. Um clique numa parede leva até a célula mais próxima que a busca acha. Sem sessão, sem a grade do mapa ou num mapa que não é o do personagem, o painel diz por que não anda. O botão esquerdo, o arrasto e o zoom continuam como na fatia 8.
- **CA-15:** As marcas do personagem e dos outros andam de célula em célula, no ritmo do CA-09, com o traço na direção do passo, e param no destino que o servidor disse. O Inspetor e o Em volta mostram a célula de agora, e o painel Mapa conta as correções e os pedidos sem resposta.
- **CA-16:** O `--walk X,Y`, repetido, faz o personagem dar a volta nos pontos até o programa fechar. Ele é recusado, com o motivo, sem `--map`, sem `--connect`, com `--replay`, com `--capture`, com um valor que não é uma célula e no build de jogador. No fim, o log diz quantas células o personagem andou, quantos pedidos saíram, e quantos foram confirmados, encurtados, corrigidos ou ficaram sem resposta.
- **CA-17:** 1.000 quadros com o personagem e os outros andando não pedem memória, nas duas rodadas do Windows.
- **CA-18:** A cena de prova do mapa, com alguém no meio de um passo, o caminho e o destino, sai igual à imagem que o dono aprovou, nos 3 sistemas.

**O fechamento do M2:**

- **CA-19:** No OpenMU local, um teste de integração anda por alguns pontos e termina sem nenhuma correção, e um roteiro lê o log do servidor e recusa qualquer aviso ou erro sobre o andar. Antes, o mesmo roteiro mostra que vê o aviso quando ele acontece, com um pedido errado de propósito.
- **CA-20:** O personagem anda 30 minutos seguidos no OpenMU local, por dentro e por fora da zona segura: nenhuma queda, nenhuma correção, nenhum pedido sem resposta e nenhum aviso ou erro sobre o andar no log do servidor. O report traz o resumo do cliente e os tempos de quadro.
- **CA-21:** Cada um dos 8 alvos do TD-0026 roda 1 hora sem falha, depois da última mudança nos leitores.
- **CA-22:** Os documentos vivos, os ADRs 0055 e 0056 e os itens provisórios ficam em dia, e o ROADMAP diz que o M2 está fechado.

## Paridade

- **P0, protocolo:** o pacote de andar, medido byte a byte contra os vetores da central (o teste do próprio OpenMU, três capturas reais e um derivado), e aceito pelo OpenMU sem modificações, medido pelas correções e pelo log do servidor.
- **P1, comportamento:** o caminho, medido contra os pedidos que o cliente original mandou nas capturas e no laboratório da central, e o ritmo dos passos, medido em ticks. As diferenças de propósito (continuar sozinho, a regra mais rígida e andar só o que foi pedido) ficam no ADR 0056.

## Prova visual

A ferramenta do mapa é uma tela de depuração: não há imagem do original para comparar. Valem as regras do [guia visual](../../docs/VISUAL.md#prova-visual) para o conteúdo próprio.

- **Cena de prova:** a mesma da fatia 8, um mapa pequeno feito no código, em 1280 × 768. Agora o personagem está andando, com o caminho que falta e o destino à vista, e o monstro que andava aparece no meio de um passo, entre duas células, com o traço da direção. O tick e os tempos são fixos: `MuClient --capture ARQUIVO.png --authoring --map`.
- **O que a imagem precisa mostrar:**
  - o caminho e o destino legíveis sobre todas as cores do mapa, e diferentes da moldura da célula escolhida;
  - a marca de quem anda entre as duas células, com o traço apontando para onde ela vai;
  - tudo o que a imagem da fatia 8 já mostrava, sem mudança: as cores, o "F", os painéis e os textos.
- **O que reprova:** o caminho escondendo as marcas, um traço para o lado errado, um texto cortado ou qualquer arte do jogo.
- **Comparação:** com a imagem que você aprovar (`tests/visual/approved/0009-map-tool.png`), que toma o lugar da `0008-map-tool.png`, com tolerância de 1 nível por canal e nenhum pixel acima dela.
- **Fluidez:** as metas do guia valem a partir do M3. O report traz os tempos de quadro dos 30 minutos no seu computador. O esperado é o da fatia 8, cerca de 16,7 ms de média num monitor de 60 Hz.

## Como o dono testa

No Windows, com um terminal do PowerShell aberto na pasta do Nexum. Antes de você testar, eu rodo cada passo e corrijo este texto no report, que vale no lugar deste.

1. Compile o programa. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Abra o Docker Desktop, espere ele dizer que está pronto e ligue o servidor de teste:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml up -d
   ```

3. Entre no mundo com o mapa aberto, gravando a sessão. Quando o terminal pedir a senha, digite `test0` (ela não aparece) e tecle Enter:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0 --record build\andar.mucap
   ```

   - Clique com o **botão direito** numa célula livre: a marca do personagem anda até lá, passo a passo, e o caminho aparece na frente dela.
   - Clique do outro lado de uma parede: ele dá a volta. Clique em cima da parede: ele vai até perto e para.
   - No meio de um caminho, clique em outro lugar: ele muda de rumo.
   - O painel do mapa não deve falar em correção nenhuma.
   - Se quiser, entre com o cliente do MuMain na conta `test1` e ande perto: a marca dele anda junto, célula a célula, e ele vê o seu personagem andando.
   - Feche com `Esc`.

4. Desligue o servidor e veja a mesma caminhada de novo, sem ele. Espere o "Em volta" dizer que a sessão terminou antes de fechar:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml down
   ```

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --replay build\andar.mucap
   ```

5. No PR, confira que os checks estão verdes, inclusive a rodada da hora de fuzzing, e leia o "Resumo de segurança do PR". Ele deve listar só as travas da decisão 9 e o ROADMAP. O PR fica em rascunho até a retrospectiva: o merge só vem depois dela.

Os 30 minutos andando, quem roda sou eu, e o report traz a saída. Se quiser repetir, o comando estará lá.
