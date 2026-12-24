---
id: 0008
titulo: O mapa em 2D, com os atributos de cada célula, o personagem e os objetos em volta
status: em-andamento
aprovada-em: 2026-12-23
marco: M2
---

# Fatia 8: O mapa em 2D

## Resumo para o dono

No fim desta fatia, você abre o `MuClient` no modo de autoria e vê um mapa do MU de cima, como numa planta: cada célula pintada pelo que ela é (zona segura, sem passagem, água, abismo e outras), com zoom e arrasto. Entrando num OpenMU, o mapa mostra também o seu personagem e tudo o que o servidor diz que está em volta dele, entrando, saindo e mudando de lugar. O mesmo vale para uma sessão gravada, sem servidor nenhum.

Os atributos vêm dos arquivos `.att` da sua instalação, que o `muimport` passa a ler e a converter para o cache. É a primeira das duas fatias que terminam o M2. Andar com o clique fica para a fatia 9, que depende deste mapa: o servidor recusa um passo numa célula bloqueada.

A ferramenta, com os painéis na arrumação padrão:

```
+---------------------------------------------------------------+
| Ferramentas                                                   |
+-----------+-------------------------------------+-------------+
| Mapas     |                                     | Inspetor    |
|  World1   |                                     |  célula     |
|  World2   |            Mapa                     |  escolhida  |
|  ...      |   (as células, o personagem e       |  ou objeto  |
+-----------+    os objetos em volta)             +-------------+
| Camadas   |                                     | Em volta    |
|  cores e  |                                     |  a sessão e |
|  contagem |                                     |  a lista    |
+-----------+-------------------------------------+-------------+
```

## Decisões desta fatia

Estes pontos pedem o seu "sim" junto com a spec. Cada um traz a opção recomendada. O dono aprovou a spec em 2026-12-23, com as 10 decisões recomendadas: "Aprovo a spec (Recomendado)". Antes, ele respondeu a quatro delas em separado: "Sim, liberar (Recomendado)" (decisão 2), "A vigia agora (Recomendado)" (decisão 4), "Sim, cada uma a sua (Recomendado)" (decisão 5) e "No M4 (Recomendado)" (decisão 6).

1. **O mapa é uma ferramenta própria, com a mesma casca (recomendado).** Ela abre com `MuClient --authoring --map`, no lugar do visualizador de modelos, e usa as mesmas janelas que se arrastam e se encaixam. Junto com `--connect`, ela mostra a sessão ao vivo; com `--replay`, uma gravação; sem os dois, só o mapa.
   - A outra opção, pôr o mapa como mais um painel do visualizador de modelos, não é recomendada: o centro do visualizador é o modelo em 3D, e o mapa precisa desse espaço. No M3, quando o centro virar o mundo em 3D, o painel do mapa passa para lá sem ser refeito.
2. **A sua pasta de arquivos reais passa a ser lida também nos `.att`.** O dono liberou a leitura ao aprovar a spec, e a pasta não foi aberta durante o planejamento. O `muimport` abre só os `World{N}/EncTerrain{número}.att` logo abaixo da pasta `Data`; na cópia que a central mediu, são 59 (número corrigido pela [decisão do dono na T25](tasks.md#decisões-do-dono)). Os outros `.att` continuam fechados e só são contados, como o `EncTerrain1_SERVER.att` e os `Terrain.att`, que o jogo não lê. Os arquivos de texto continuam fechados. Nada do conteúdo entra no repositório, nem o caminho da pasta.
3. **Um formato novo no cache, a grade de células (`.nxcells`), e um valor novo no índice.** Vira o ADR 0054, porque muda os formatos da engine. O arquivo guarda um número de 0 a 255 por célula, com o mesmo tipo de cabeçalho da grade de alturas e sem nada do MU. A disposição do índice não muda, e a versão da conversão continua 2: a próxima importação acrescenta os mapas novos e reaproveita o resto do seu cache.
   - A outra opção, um formato de "mapa" inteiro, continua cedo: só o M3 vai saber o que mais o mapa guarda.
4. **A P-0037, as áreas dentro do Kit e do módulo MU: a vigia agora, sem mover pastas (recomendado).** Cada módulo passa a ter um arquivo curto que diz quais áreas existem e quem pode usar quem, e a checagem `architecture` recusa o resto. Assim, por exemplo, a visão do mundo nunca passa a depender dos pacotes por descuido. Medi hoje: as ligações entre as 12 áreas do módulo MU já formam uma ordem sem voltas, então nada precisa mudar de lugar. Vira o ADR 0053.
   - As outras opções: agrupar também as pastas (mexe em quase todos os arquivos do módulo, sem ganho na vigia), dividir o módulo em vários alvos do build (mais caro, e só vale se a vigia começar a pedir exceções) ou adiar para a fatia 9.
5. **A P-0054, a arrumação das janelas de cada ferramenta: aceitar (recomendado).** O mapa precisa de um centro maior e de um painel no meio, o que a casca ainda não sabe fazer. Cada ferramenta passa a escolher as próprias proporções e a guardar a própria arrumação, num arquivo dela. O visualizador fica como está, com a sua arrumação salva.
   - A outra opção, uma arrumação só para as duas, faria uma ferramenta estragar a arrumação da outra.
6. **O TD-0035, os vetores gerados com a biblioteca do OpenMU: passar para o M4 (recomendado).** O item pede um programa em C# que gera exemplos de pacotes. Esta fatia não lê nenhum pacote novo, e os exemplos da central (os testes do próprio OpenMU e as capturas reais) já cobrem o que o M2 usa, inclusive o andar da fatia 9. O M4 traz pacotes novos, e lá a escolha volta para você.
   - A outra opção, fazer agora, exige o .NET no build e na CI, sem um pacote que precise dele.
7. **A P-0022, a impressão do estado que não pode esquecer um campo novo: esperar a fatia 9 (recomendado).** Ela já está aceita, para antes do primeiro campo novo na visão do mundo. Esta fatia só lê a visão do mundo e não acrescenta campo nenhum. O andar, na fatia 9, provavelmente acrescenta.
8. **As travas.** Cada mudança é explicada na tarefa, antes da edição:
   - **`scripts/checks/`:** as duas checagens que você já aceitou na retrospectiva, a dos números do jogo na Engine e no Kit ([P-0056](../../docs/PROPOSALS.md)) e a da terceira cópia de uma função ([P-0057](../../docs/PROPOSALS.md)), e a vigia das áreas (decisão 4);
   - **`tests/visual/approved/`:** a imagem da cena de prova do mapa, que só você copia para lá.
9. **Nenhuma biblioteca nova e nenhuma mudança no contrato de rede.**
10. **As outras pendências:**
    - **entra:** a [P-0055](../../docs/PROPOSALS.md) (os ajudantes repetidos e o relatório do `muimport` em partes), já aceita, antes do leitor novo;
    - **entra só uma parte:** da [P-0053](../../docs/PROPOSALS.md), o ajudante dos textos "um / vários" do visualizador, porque o mapa seria a quarta cópia dele. A outra parte, o estado que toca numa classe própria, continua aberta, no máximo antes do M4: esta fatia não muda o visualizador de modelos;
    - **esperam a fatia 9:** o [TD-0026](../../docs/TECH_DEBT.md) e o [TD-0072](../../docs/TECH_DEBT.md) (a hora de fuzzing dos alvos da rede e a rodada de toda noite), o [TD-0038](../../docs/TECH_DEBT.md) (os comandos do jogador) e o [TD-0009](../../docs/TECH_DEBT.md) (a conta de máquina), todos com o destino no M2, que ela fecha;
    - **continuam abertas:** as outras propostas, cada uma com o seu momento.

## Escopo

- **As tarefas aceitas, primeiro:** a P-0055, a P-0057 e a P-0056, e a vigia das áreas (decisão 4).
- **O `muimport`:** lê os `.att` dos mapas, converte cada um para o cache, confere o que o jogo confere e mostra no relatório quantas células cada regra deixa andar.
- **Peças da engine, sem nada do MU:** a grade de células, o resultado novo do índice, a textura desenhada com as bordas nítidas na lista 2D e a arrumação própria de cada ferramenta.
- **A primeira área do Kit, `Grid`:** a grade de atributos, com a regra de "dá para andar" recebida do jogo.
- **O módulo MU:** o significado de cada atributo, as duas regras de andar (a do cliente e a do servidor), a pasta de cada mapa e a ferramenta do mapa, com os painéis Mapa, Mapas, Camadas, Em volta e Inspetor.
- **O `MuClient`:** a opção `--map`, sozinha ou com a sessão ao vivo, a gravação e o replay.
- **Fuzzing:** um alvo para cada leitor novo, e a hora de cada alvo cujo leitor mudar.
- **O teste dos arquivos reais,** com os números que a central mediu nos `.att`.
- **Documentação:** os ADRs 0053 e 0054, a ARCHITECTURE, as páginas dos módulos, o guia de desenvolvimento, o glossário e os itens provisórios.

## Fora do escopo

- **O andar:** o clique, o caminho (o A\*), o envio do pedido, os 30 minutos sem queda e a hora de fuzzing dos 8 alvos da rede são a fatia 9.
- **Os objetos andando passo a passo:** o servidor só diz de onde e para onde cada um vai, e o caminho pede o A\*. Aqui, o objeto aparece no destino, com uma linha desde a origem.
- **As mudanças do mapa durante os eventos:** quando o servidor muda células (portões e pontes), a ferramenta avisa quantas mudanças chegaram, sem repintar as células.
- **O nome de cada mapa:** a lista mostra a pasta e o número.
- **Editar os atributos e exportar para o servidor:** M15.
- **O mundo em 3D, as alturas, os outros arquivos do mapa e o minimapa do jogo:** M3 e M6.
- **O visualizador de modelos:** não muda.

## Critérios de aceitação

- CA-01: O `muimport` não tem mais as cópias dos ajudantes da P-0055: o texto dos bytes, o byte numa posição, o texto em hexadecimal e o "um / vários" ficam numa função só cada, e os testes usam uma só dos bytes em sequência e uma só dos avisos. O relatório fica dividido em um arquivo por parte, com uma função por etapa. Os textos do relatório e dos motivos não mudam: os testes que os fixam passam sem mudar nenhum texto esperado.
- CA-02: A checagem `cpp-rules` recusa uma função com o mesmo nome e o mesmo corpo em três ou mais arquivos de um módulo, fora dos testes, e diz a função e os arquivos (P-0057). Não conta a função que só mostra um dado da própria classe (o corpo inteiro é `return` de um membro, `m_...`); qualquer outra coisa nela volta a contar ([decisão do dono na T03](tasks.md#decisões-do-dono)). O repositório passa por ela sem exceção. Os testes da checagem cobrem duas cópias (aceitas), três cópias, espaços e comentários diferentes, o mesmo nome com outro corpo, a função que só mostra um dado da classe e a que faz algo além disso, com a sabotagem.
- CA-03: A checagem `terms` recusa, na Engine e no Kit, também nos testes, um número de 1.000 para cima que também aparece no código de `Games/`, fora as potências de dois, os vizinhos delas e os números redondos (P-0056). A recusa diz o arquivo, a linha, o número e onde ele aparece no jogo. Um uso com outro significado vai para a lista de exceções, com o motivo, e uma exceção que não serve mais é recusada. Os testes cobrem cada caso, com a sabotagem.
- CA-04: A checagem `architecture` lê o arquivo de áreas do Kit e do módulo MU e recusa: um `#include` de uma área para outra que o arquivo não declara, uma área que existe na pasta e não está no arquivo, uma área declarada que não existe e uma lista com volta (a área A usa a B, que usa a A). Cada recusa diz o arquivo, a linha e as áreas. Um módulo novo com áreas entra sem mudar a checagem. Os testes cobrem cada caso, com a sabotagem.
- CA-05: A grade de células da engine (`.nxcells`), versão 1, segue o formato do plano:
  - um teste fixa os bytes de uma grade pequena, iguais nos 3 sistemas e conferidos por uma conta à parte em Python, e a escreve e lê de novo;
  - a leitura recusa, com o motivo exato, cada caso da lista do plano, sem pedir memória para mais dados do que os bytes que restam;
  - o cabeçalho, lido sozinho, dá a versão da conversão e o SHA-256 da fonte.
- CA-06: O índice do cache aceita o resultado novo, "células", com as regras de antes para o resto. Um índice feito antes desta fatia continua sendo lido igual, byte a byte, e o visualizador continua listando só os modelos.
- CA-07: A leitura do `.att` segue a spec da central:
  - **os vetores:** a cifra, o Xor3 e os dois arquivos sintéticos da central (com os mesmos SHA-256) dão a mesma grade, com 1 e com 2 bytes por célula. A célula (x, y) é a de índice `y × 256 + x`;
  - **só o byte baixo vale.** Um byte alto diferente de zero dá um aviso, com a quantidade de células;
  - **as recusas, com o motivo:** um tamanho que não é 65.540 nem 131.076; a versão, a largura ou a altura do cabeçalho; e uma célula com o byte baixo de 128 para cima;
  - **os avisos, com o motivo:** o número do mapa diferente do da pasta e a célula de controle (a sentinela) dos mapas 1 a 5 com outro valor. O original fecha o jogo nesses casos, e a central recomenda só avisar.
- CA-08: O `import` grava cada `.att` no cache como uma grade de células, e o índice a registra como convertida, com as contagens do plano. O `check` confere tudo sem gravar. A importação por cima de um cache da fatia 7 converte só os mapas novos e reaproveita o resto; a importação seguinte não regrava nenhuma grade.
- CA-09: O relatório ganha a parte dos atributos: quantas grades foram convertidas, reaproveitadas ou falharam, com 1 e com 2 bytes por célula, e, em cada mapa, quantas células a regra do cliente deixa andar, quantas a do servidor deixa e quantas só o cliente deixa. Os avisos de cada arquivo aparecem nele. O resumo do terminal mostra os totais.
- CA-10: A grade de atributos do Kit (`Grid`) diz o valor de uma célula, recusa uma célula fora dela e responde se dá para andar por uma regra que o jogo passa. As duas regras do MU ficam no módulo MU e dão o resultado da central para os 14 valores da tabela do [plano](plan.md#suficiência-das-descrições). O "outro jogo" dos testes de arquitetura usa a mesma grade com uma regra diferente.
- CA-11: Cada ferramenta da casca tem as próprias proporções, pode pôr um painel no centro e guarda a própria arrumação num arquivo dela. Abrir, mudar e fechar a ferramenta do mapa não muda o arquivo do visualizador, e o contrário também vale. A arrumação padrão do visualizador e o arquivo salvo por uma versão anterior continuam valendo.
- CA-12: O painel Mapa mostra a grade inteira com cada célula na cor do seu atributo, no lugar certo: X cresce para a direita e Y para cima, e as bordas das células ficam nítidas em qualquer zoom. A roda do mouse aproxima e afasta em torno do ponteiro, e arrastar move o mapa. A linha de baixo mostra a célula sob o ponteiro, com a posição, o valor e os atributos por extenso.
- CA-13: O painel Mapas lista as grades do cache pela pasta e pelo número, na ordem dos números, e abre a escolhida sem travar o quadro. O painel Camadas mostra a cor, o nome e a quantidade de células de cada atributo, liga e desliga cada um, e tem a camada "só o cliente anda", que marca as células onde o servidor recusaria o passo. Clicar numa célula a escolhe, e o Inspetor mostra os dados dela e o que cada regra diz. Um cache sem mapas, um índice inválido e uma grade inválida aparecem no painel com o motivo, sem fechar o programa.
- CA-14: Com uma sessão, o painel Mapa abre sozinho o mapa em que o personagem está e mostra o personagem e cada objeto na visão, com uma marca diferente para o personagem, os outros jogadores e os NPCs e monstros. Um objeto que entra aparece, um que sai some, um que anda aparece no destino com uma linha desde a origem, e um corrigido vai para a célula que o servidor disse. O painel Em volta mostra o estado da sessão, o personagem e a lista dos objetos, com o nome ou o número do tipo, a célula e a distância; clicar num deles o escolhe e o centraliza. O teste usa a gravação de referência do repositório e eventos escritos no teste, e confere o que o painel desenhou.
- CA-15: O `MuClient` aceita `--map` com `--authoring` e `--cache`, e, com ele, também a sessão ao vivo (`--connect` e as opções dela), a gravação (`--record`) e o replay (`--replay`). O replay da gravação de referência na ferramenta do mapa confere todos os ticks e pontos de controle, como hoje. Cada combinação errada é recusada com o motivo, e o build de jogador recusa `--map`.
- CA-16: Depois do aquecimento, 1.000 quadros da ferramenta do mapa, com um replay em andamento e os painéis abertos, não pedem memória, também na segunda rodada, com o Direct3D 12 no Windows.
- CA-17: A cena de prova do mapa (veja "Prova visual") é igual à imagem que você aprovar, nos 3 sistemas da CI.
- CA-18: Cada leitor novo tem um alvo de fuzzing, com sementes de conteúdo próprio que rodam como teste nos 3 sistemas: `muimport_att`, que também converte, grava e lê de novo cada entrada válida, e `nexum_assets_cell_field`. A CI roda cada um por 60 segundos no Linux com Clang. Esses dois, o `nexum_assets_cache_index` e cada alvo do `muimport` cujo leitor a P-0055 mudar rodam 1 hora sem nenhuma falha, no fluxo `fuzz-hour`. O report traz o link da rodada e o tempo de cada alvo.
- CA-19: O programa `muimport_real_data_tests` confere os `.att` da sua pasta contra as medições da central: 59 grades convertidas sem falha, 47 com 2 bytes por célula e 12 com 1, as 5 células de controle certas, e a quantidade de células com o byte alto em cada pasta (números corrigidos pela [decisão do dono na T25](tasks.md#decisões-do-dono)). Sem a variável `NEXUM_REAL_DATA`, ele conta como pulado, nunca como aprovado.
- CA-20: No seu computador, com a pasta liberada, o `import` por cima do seu cache termina com 0, com os números das fatias 3 e 7 iguais e as 59 grades a mais. E, com o OpenMU 0.10.1 local, a ferramenta do mapa fica 10 minutos no mundo com a conta `test0`, sem queda, com o mapa de Lorencia, o personagem e os objetos em volta iguais aos do log. O report traz a saída dos comandos, o tempo médio e o do pior 1% dos quadros. É uma verificação manual minha. Uma diferença é investigada; se a explicação depender de como o original funciona, a fatia para nesse ponto, e a pergunta vai para a central.
- CA-21: Estes documentos ficam atualizados, e uma verificação manual no fechamento confere cada um:
  - os ADRs 0053 e 0054, com as linhas deles no [índice dos ADRs](../../docs/adr/README.md);
  - a [ARCHITECTURE](../../docs/ARCHITECTURE.md) e a [CONVENTIONS](../../docs/CONVENTIONS.md), com as checagens novas e as áreas;
  - as páginas `assets`, `authoring`, `render`, `muimport`, `mu-assets` e `mu-world`, e as páginas novas do Kit e da ferramenta do mapa;
  - o guia de desenvolvimento, o [glossário](../../docs/GLOSSARY.md) e o [TECH_DEBT](../../docs/TECH_DEBT.md), com o TD-0035 no M4 e os itens novos, cada um com destino;
  - as [propostas](../../docs/PROPOSALS.md), com o resultado da P-0037, da P-0053, da P-0054, da P-0055, da P-0056 e da P-0057.

## Paridade

A fatia não mede um nível novo. Ela prepara o **P1 (comportamento)** da fatia 9: a grade convertida é a que o original lê, conferida pelos vetores da central (CA-07) e pelas medições dela nos arquivos reais (CA-19), e as duas regras de andar são as que a central descreveu (CA-10). O **P0 (protocolo)** não muda: o replay da gravação de referência continua conferindo tudo (CA-15).

## Prova visual

A ferramenta do mapa é uma tela de depuração: ela não é o Classic nem o Enhanced, e não há imagem do original para comparar. Valem as regras do [guia visual](../../docs/VISUAL.md#prova-visual) para o conteúdo próprio.

- **Cena de prova:** um mapa pequeno feito no código, sem nada do jogo, com uma região de cada atributo, uma célula com dois atributos juntos e algumas onde só o cliente anda. Em volta do personagem, no centro, há outro jogador, um monstro parado e um monstro andando. A cena sai em 1280 × 768, na arrumação padrão, com a célula do personagem escolhida no Inspetor, sem o ponteiro do mouse e com tempos de quadro fixos: `MuClient --capture ARQUIVO.png --authoring --map`.
- **O que a imagem precisa mostrar:**
  - o mapa no centro, com as células nítidas, sem borrão entre uma cor e outra;
  - X para a direita e Y para cima: a cena tem um desenho em forma de "F", que mostra na hora um mapa espelhado ou de cabeça para baixo;
  - as três marcas (o personagem, o outro jogador e os monstros) diferentes entre si e legíveis sobre todas as cores, e a linha do monstro que anda;
  - os cinco painéis com os títulos e os textos legíveis, e as cores do painel Camadas iguais às do mapa.
- **O que reprova:** o centro vazio, preto ou de uma cor só, duas camadas com cores que se confundem, um texto cortado ou qualquer arte do jogo.
- **Comparação:** com a imagem que você aprovar (`tests/visual/approved/0008-map-tool.png`), com tolerância de 1 nível por canal e nenhum pixel acima dela. Se uma placa por software da CI desenhar algum pixel diferente, eu trago a diferença para você decidir. As cenas aprovadas das outras fatias não mudam.
- **Fluidez:** as metas do guia valem a partir do M3. O report traz o tempo médio e o do pior 1% dos quadros no seu computador (CA-20). O esperado é o de hoje com os painéis abertos, cerca de 16,7 ms de média num monitor de 60 Hz, como nas fatias [5](../0005-imgui/report.md) e [6](../0006-classes-e-monstros/report.md).

## Como o dono testa

No Windows, com um terminal do PowerShell aberto na pasta do Nexum. No passo 2, troque `CAMINHO_DA_PASTA` pelo caminho da pasta `Data` que você liberou. Mantenha as aspas e não ponha esse caminho em nenhum arquivo do projeto.

1. Compile o build de desenvolvimento. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Importe a sua pasta para o cache de sempre. Os mapas novos entram, e o resto é reaproveitado. Na última medição, uma importação que reaproveita tudo levou 4 min 14 s ([report da fatia 7](../0007-fim-do-m1/report.md)). No fim, o resumo mostra 59 grades de atributos convertidas, sem nenhuma falha:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
   ```

3. Abra o mapa, sem servidor:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu
   ```

   - O `World1`, que é Lorencia, abre sozinho. Aproxime com a roda do mouse e arraste o mapa.
   - Passe o ponteiro pelas células e leia a linha de baixo. Clique numa delas e veja o Inspetor.
   - Em "Camadas", ligue e desligue as cores, e ligue "só o cliente anda".
   - Em "Mapas", escolha outros mapas. O `World19` deve ter muitas células de "só o cliente anda".
   - Arraste um painel para outro lugar, feche com `Esc`, abra de novo e veja se ele ficou onde você deixou.

4. Suba o servidor de teste e espere alguns segundos. A imagem é a mesma das outras fatias, então o Docker não baixa nada:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml up -d
   ```

5. Entre no mundo com o mapa aberto e gravando a sessão. Quando o terminal pedir a senha, digite `test0` (ela não aparece) e tecle Enter:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0 --record build\mapa.mucap
   ```

   - O mapa em que o personagem está abre sozinho, com ele no centro e os outros em volta. Os monstros mudam de lugar.
   - Em "Em volta", clique num objeto e veja o Inspetor.
   - Se quiser, deixe aberto e entre com o cliente do MuMain na conta `test1`: quando ele chegar perto, aparece no mapa, e some quando se afasta.
   - Feche com `Esc`.

6. Desligue o servidor e veja a mesma sessão de novo, sem ele:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml down
   ```

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --replay build\mapa.mucap
   ```

7. No PR, confira que os checks estão verdes, inclusive a rodada da hora de fuzzing, e leia o "Resumo de segurança do PR". Ele deve listar só as travas da decisão 8 e o ROADMAP, e nenhum teste removido. O PR fica em rascunho até a retrospectiva: o merge só vem depois dela.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela dos mapas reais. Basta contar o que viu.
