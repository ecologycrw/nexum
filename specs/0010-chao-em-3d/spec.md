---
id: 0010
titulo: O chão de Lorencia em 3D, com as texturas, a luz do mapa, a câmera do jogo e o mouse
status: em-andamento
aprovada-em: 2026-12-27
marco: M3
---

# Fatia 10: O chão de Lorencia em 3D

## Resumo para o dono

No fim desta fatia, você abre a ferramenta do mapa e vê o chão de Lorencia em 3D, com as texturas do jogo, o rio andando, a luz do mapa e a câmera na mesma posição do original. A célula embaixo do mouse fica marcada. Com uma sessão no OpenMU, a câmera segue o seu personagem, e o botão direito no chão em 3D manda andar, como já faz no mapa em 2D.

É só o chão: as casas, as árvores, a grama e os bonecos vêm nas fatias seguintes. Antes do chão entram os consertos e as regras que você já aceitou.

## Decisões desta fatia

Estes pontos pedem o seu "sim" junto com a spec. Cada um traz a opção recomendada. O dono aprovou a spec em 2026-12-27, com as 13 decisões recomendadas: "Aprovo a spec".

1. **O tamanho: uma fatia só, sem a grama (recomendado).** São cerca de 29 tarefas: 12 de consertos e regras já aceitos e 17 do chão. As fatias 8 e 9 tiveram 28 e 26. Se ela crescer no caminho, a água é o que pode sair sem quebrar o resto, e a escolha é sua.
   - As outras opções: duas fatias, uma até o chão parado na tela e outra com a câmera, o mouse, a água e a grama (o que você escolheu na retrospectiva só ficaria pronto na segunda); ou tudo junto com a grama, com cerca de 32 tarefas, mais do que qualquer fatia até hoje.
2. **A água entra; a grama fica para a próxima fatia do M3 (recomendado).**
   - **A água** é a mesma textura do chão, que anda. É uma tarefa pequena, e sem ela o rio fica congelado.
   - **A grama** são milhares de folhinhas em pé que balançam. Ela pede outro jeito de desenhar e o gerador de sorteios ([TD-0022](../../docs/TECH_DEBT.md)), porque cada fileira sorteia o desenho dela. Combina com a fatia dos objetos, que traz os tufos e as plantas. **O que muda para você:** até lá, o campo aparece com a textura verde, mas liso.
3. **A luz das encostas se troca num painel da ferramenta do mapa (recomendado).** São as duas opções que você pediu na central: a do MuMain, sem sombra nas encostas, que é o padrão, e a do código de 2021, com sombra. A troca muda a imagem na hora. É provisório, só no build de desenvolvimento, até a tela de configurações do M7, e entra no [TECH_DEBT](../../docs/TECH_DEBT.md).
4. **Liberar mais um tipo de arquivo da sua pasta:** os `World{N}/EncTerrain{N}.map`, os 49 em que o número do arquivo é igual ao da pasta. São os únicos que o jogo abre. Os outros 14 `.map` continuam fechados. Só o `muimport` e os testes dele leem esses arquivos, como os outros.
5. **O chão em 3D aparece na ferramenta do mapa, numa aba ao lado do mapa em 2D (recomendado).** A aba em 3D abre primeiro, e a do mapa em 2D continua como é hoje. A tela do jogo (o `MuClient` sem a ferramenta) só troca o cartão de teste pelo mundo em 3D numa fatia seguinte do M3, quando houver mais do que o chão para mostrar.
6. **O mouse no chão em 3D funciona como no mapa em 2D (recomendado):** o esquerdo escolhe uma célula e, arrastando, move a câmera; a roda aproxima e afasta, nas 8 distâncias do original; o direito manda andar. No jogo de verdade, no M4, o andar volta para o botão esquerdo.
7. **Os outros mapas também abrem em 3D, quando seguem a mesma regra de Lorencia (recomendado),** mas só Lorencia é conferida. Os que têm um chão especial, como Atlans (a água animada), Kalima e Icarus, dizem no painel por que não abrem em 3D, e continuam no 2D. Eles chegam até o M4, com a troca de mapa.
8. **Um formato novo no cache e uma mudança de arquitetura, com dois ADRs:**
   - **ADR 0058:** a grade do chão (`.nxtiles`), com as duas texturas de cada célula e a mistura entre elas. É um arquivo para cada parte do mapa, como as alturas e os atributos. A versão da conversão sobe, e o cache do seu computador é refeito inteiro uma vez; quem roda sou eu.
   - **ADR 0059:** a carga dos arquivos num módulo próprio da engine ([P-0038](../../docs/PROPOSALS.md)). Hoje, um programa que só lê um formato do cache leva junto a placa de vídeo inteira. Nada muda na tela.
9. **As duas arrumações que esperavam o formato novo entram (recomendado):** a [P-0064](../../docs/PROPOSALS.md), o aviso errado do `muimport`, e a [P-0066](../../docs/PROPOSALS.md), as cópias escritas com outras palavras. Assim, um pedido só da hora de fuzzing serve às duas e aos dois leitores novos.
10. **A imagem aprovada e as placas de vídeo da CI ([P-0008](../../docs/PROPOSALS.md) e [P-0009](../../docs/PROPOSALS.md)).** As máquinas grátis do GitHub não têm placa de vídeo e podem desenhar alguns pontos diferentes. Recomendo dois tipos de cena, cada um com a sua regra, no [guia visual](../../docs/VISUAL.md):
    - **a cena de conteúdo próprio,** como a desta fatia: a imagem sai no seu computador, você aprova, e a CI compara nos 3 sistemas. A folga de cada cena é medida na CI e aprovada por você junto com a imagem;
    - **a cena comparada com o original,** que vem no fim do M3: tem a arte do jogo, então não pode ir para o GitHub. Ela roda só no seu computador, com a comparação perceptual ([TD-0016](../../docs/TECH_DEBT.md)).
    - A CI continua sem placa de verdade (P-0009), para rever no M7. As outras opções custam dinheiro ou deixam o código de estranhos rodar no seu computador.
11. **Os itens provisórios que venciam no M3 (recomendado).** Só um avança aqui, o [TD-0024](../../docs/TECH_DEBT.md): esta fatia mede quanto o processador gasta por quadro, e a meta volta para você com os números, na retrospectiva. Os outros continuam no TECH_DEBT com o prazo no M3, nas fatias seguintes dele:
    - **com os objetos do mapa:** a compressão das texturas (TD-0042), a importação em vários núcleos (TD-0045), a escolha das texturas de cada família (TD-0046), a carga com prioridade e com os grupos de vida (TD-0048 e TD-0049), a luz do mapa no visualizador (TD-0050) e o desenho dos objetos pelos dados deles (TD-0051, TD-0057, TD-0058 e TD-0066). O chão de um mapa é pequeno, com 9 texturas em Lorencia, e a carga dele não precisa de nada disso. As texturas do chão ficam sem mipmaps, porque o original não suaviza;
    - **com as luzes, a tela do jogo e a cena comparada com o original:** o cartão de teste (TD-0014), a comparação perceptual (TD-0016), a entrada no mundo que espera o mapa (TD-0033), a folga das cenas do boneco (TD-0056) e a checagem de que o desenho só lê (TD-0086);
    - **em qualquer fatia do M3:** a conta de máquina (TD-0009), os shaders recompilados com o programa aberto (TD-0047), a ferramenta do mapa e o visualizador numa tela só (TD-0077) e a imagem do mapa em 2D pintada num quadro só (TD-0079).
12. **As travas, num "sim" só.** Cada edição ainda pede a sua confirmação na hora, com a explicação:
    - **`scripts/dev.py`:** o build que dá sempre o mesmo resultado, em qualquer janela do terminal ([P-0076](../../docs/PROPOSALS.md)); a marca que impede dois builds ao mesmo tempo ([P-0075](../../docs/PROPOSALS.md)); e uma função longa dividida, com os testes que faltavam ([P-0080](../../docs/PROPOSALS.md));
    - **`scripts/checks/`:** a checagem `docs`, com as etiquetas conferidas durante a fatia ([P-0082](../../docs/PROPOSALS.md)), o ensaio do seu teste ([P-0083](../../docs/PROPOSALS.md)) e o tamanho do "Agora" e os itens que não existem mais ([P-0085](../../docs/PROPOSALS.md)); a `architecture`, com o "outro jogo" ([P-0084](../../docs/PROPOSALS.md)); e os testes em Python desta fatia;
    - **`.claude/hooks/` e `tests/hooks/`:** o build do fim do turno só quando a própria sessão mudou o código (P-0075) e a guarda da central e do terminal ([P-0074](../../docs/PROPOSALS.md) e P-0080);
    - **`CLAUDE.md`:** a linha que descreve o build do fim do turno, para dizer o mesmo que o hook;
    - **`.claude/skills/fechar/`:** a frase do ensaio do seu teste (P-0083);
    - **`tests/architecture/OtherGame/`:** o "outro jogo" usando a câmera, a luz e o chão do Kit, com os números dele;
    - **`tests/visual/approved/`:** as duas imagens novas, que só você copia para lá;
    - **`docs/VISUAL.md`,** que pede a sua aprovação: as regras da decisão 10 e as cenas novas.
13. **Nenhuma biblioteca nova.**

**As outras propostas abertas** continuam abertas, com o momento que já tinham: a P-0001 e a P-0030 (depois do M7), a P-0028 (se a queda voltar), a P-0029 (M7) e a P-0053, sobre o visualizador, que esta fatia não muda (a próxima fatia que mexer nele, no máximo antes do M4).

## Escopo

**Os consertos e as regras que você já aceitou, antes do chão:**

- o build igual em qualquer janela do terminal, e a conferência de que nada ficou velho (P-0076);
- o build do fim do turno só na sessão que mudou o código, e um build por vez na mesma pasta (P-0075);
- a guarda da central e a do terminal, com os dois casos que passavam (P-0074 e P-0080);
- o aviso errado do painel Mapa, os comentários e os testes que a revisão da fatia 9 apontou (P-0080), e o desenho sem uso da ferramenta do mapa (P-0078);
- as três conferências novas da checagem `docs` (P-0082, P-0083 e P-0085) e a da `architecture` (P-0084);
- a medição de por que um dos programas de teste é quase quatro vezes mais lento no seu computador ([P-0077](../../docs/PROPOSALS.md));
- as cópias escritas com outras palavras (P-0066) e o aviso do `muimport` (P-0064), com a mensagem do replay que esperava a próxima mudança dele (P-0080);
- a carga num módulo próprio (P-0038).

**O chão no cache:**

- a leitura do arquivo do chão no `muimport`, com as recusas e os avisos;
- a grade do chão, o formato novo da engine, no cache, no índice e no relatório.

**O chão no Kit, sem nada do MU:**

- a altura de qualquer ponto, e a célula que um raio atinge;
- a câmera aérea, com os números vindos do jogo;
- a grade de luz, com o fator das encostas como uma regra do jogo;
- o chão dividido em partes de 16 × 16 células, das quais só as visíveis são desenhadas.

**O chão na tela:**

- o desenho com duas texturas por célula, a mistura entre os cantos, a luz por canto e a água que anda;
- a carga do mapa sem travar a janela;
- a aba em 3D da ferramenta do mapa: a câmera, a célula sob o mouse, a escolha, a ordem de andar, as marcas do personagem e dos outros, e a troca da luz das encostas.

**Para fechar:** as cenas de prova, os números de Lorencia de verdade, os tempos, a hora de fuzzing e os documentos.

## Fora do escopo

- **A grama:** a próxima fatia do M3 (decisão 2).
- **Os objetos do mapa** (casas, pontes, árvores, postes), as luzes dinâmicas e a cena comparada com o original por números: as fatias seguintes do M3.
- **Os bonecos.** O personagem e os outros são as mesmas marcas do mapa em 2D, sobre o chão: M4.
- **O mundo em 3D na tela do jogo,** sem a ferramenta, e no build de jogador: uma fatia seguinte do M3 (decisão 5).
- **Os mapas com um chão especial** e o Enhanced, que não foi investigado: M4 e M14.
- **A câmera livre e a orbital.** A ferramenta usa só a câmera do jogo.
- **As células que o servidor muda durante a sessão** ([TD-0075](../../docs/TECH_DEBT.md)): M4.

## Critérios de aceitação

**Os consertos e as regras:**

- **CA-01:** O `scripts/dev.py` compila do mesmo jeito num console em UTF-8 e num com a página de código do Windows. Depois de compilar, ele pergunta ao ninja e falha, dizendo o nome, se um objeto que inclui cabeçalhos ficou sem as dependências dele. As partes do `one` que não tinham teste passam a ter.
- **CA-02:** No fim do turno, o hook só compila se a própria sessão mudou o código. Na dúvida, compila. Um segundo comando do `dev.py` que compila na mesma pasta espera ou para com um aviso claro, e a marca de um `dev.py` que caiu não prende o seguinte.
- **CA-03:** A guarda recusa um comando de terminal que lê o caminho da central do arquivo local, e um `ctest` dentro de outro comando do terminal. Uma mensagem de commit ou uma busca que cite esses nomes passa, e o aviso sobre o profiler diz o comando que serve.
- **CA-04:** A checagem `docs` recusa: durante a fatia, um critério cujas tarefas terminaram e que não tem o teste com a etiqueta onde o plano diz; uma etiqueta de um `CMakeLists.txt` no lugar errado; numa fatia concluída a partir da 10, um passo numerado do teste do dono sem a linha dele no ensaio; um "Agora" grande demais no STATUS; e um item do TECH_DEBT que não existe mais, citado num documento vivo ou no código.
- **CA-05:** A checagem `architecture` recusa uma área do Kit que o "outro jogo" não usa.
- **CA-06:** Cada grupo de cópias da P-0066 e da P-0080 fica num lugar só, e os arquivos do cache saem com os mesmos bytes de antes, menos a versão da conversão. Num `.att` com o número de outro mapa, o aviso diz que o jogo não o abre, e não que ele fecha. A mensagem do replay diz "eventos ou comandos".
- **CA-07:** A causa da lentidão do `muonline_tests` com os sanitizers no computador do dono está medida e corrigida. Se não houver o que corrigir, a escolha volta ao dono, com os números.
- **CA-08:** O desenho sem uso da ferramenta do mapa saiu, sem mudar a imagem. Quando a releitura do mapa do personagem falha, o clique diz que falta a grade, e não que é outro estado do mapa.
- **CA-09:** Um programa que só lê os formatos do cache não leva mais a placa de vídeo, o SDL nem os workers. A carga dos modelos continua igual.

**O chão no cache:**

- **CA-10:** O arquivo de exemplo da central, em claro e cifrado, é lido com os valores que ela dá, e cada caso errado é recusado ou avisado com o motivo exato: o tamanho, o número do mapa, a versão e um índice de textura fora da lista.
- **CA-11:** A grade do chão tem os bytes fixados num teste, um só jeito de ser escrita, e recusa cada caso inválido com o motivo exato, sem pedir mais memória do que o arquivo pode conter.
- **CA-12:** Na instalação do dono, os 49 arquivos viram grades sem nenhuma falha, os outros 14 `.map` continuam fechados, e Lorencia tem, em cada textura, o mesmo número de células que a central mediu. Uma segunda importação não refaz nada.

**O chão no Kit:**

- **CA-13:** A câmera fica na posição do original em relação ao personagem e põe os cinco pontos da central nos pixels que ela dá. O ângulo vertical não muda com a largura da janela. O zoom tem as 8 distâncias e anda um terço do que falta a cada tick. O "outro jogo" usa a mesma câmera com outros números.
- **CA-14:** A luz de cada canto sai como nos exemplos da central, nas duas opções das encostas. Em Lorencia, nenhum canto escurece na opção do MuMain, e 15.310 escurecem na de 2021. Trocar a opção não carrega o mapa de novo.
- **CA-15:** A altura de um ponto segue a regra da central, também fora do mapa e nas células de altura especial. Os quatro cliques de exemplo dão a célula e o ponto certos. Em 100 pontos da tela, em lugares diferentes de Lorencia, a célula é a mesma que a busca do original acha, triângulo por triângulo.

**O chão na tela:**

- **CA-16:** O chão desenhado pela placa é igual, com até 1 nível de diferença por canal, à mesma imagem calculada à parte pela descrição: as texturas sem suavizar, a mistura pelos cantos dentro de cada triângulo, a diagonal certa e a luz cortada em cada canto antes de se espalhar.
- **CA-17:** A água anda com o tempo como nos exemplos da central, só nas células em que a central diz que ela se move.
- **CA-18:** Só as partes do chão que a câmera vê vão para a placa, e a imagem é a mesma que a de todas elas. Uma célula sem chão, o lado de fora do mapa e a última coluna e a última linha mostram o fundo, um verde quase preto.
- **CA-19:** O mapa carrega sem a janela parar. Abrir 50 mapas seguidos não deixa nada para trás na placa. Um mapa sem a grade do chão, com um arquivo inválido ou com um chão especial diz o motivo no painel, e o mapa em 2D dele continua abrindo.

**A ferramenta do mapa:**

- **CA-20:** A ferramenta abre no chão em 3D, com o mapa em 2D na aba ao lado. Sem sessão, o arrasto e a roda movem a câmera. Com uma sessão, ao vivo ou gravada, ela segue o personagem, sem atraso, até você arrastar, e um botão a faz seguir de novo. A escolha da luz das encostas começa na do MuMain e muda a imagem na hora. Num mapa sem o chão, a aba diz o motivo.
- **CA-21:** A célula sob o mouse fica marcada no lugar certo do chão, também numa encosta. O esquerdo a escolhe, com os mesmos dados do mapa em 2D no Inspetor. O direito dá a mesma ordem de andar que o mapa em 2D, com o caminho e o destino no chão. O personagem e os outros aparecem como marcas sobre o chão, na altura certa.
- **CA-22:** 1.000 quadros com o chão em 3D, a câmera e as marcas andando não pedem memória, nas duas rodadas do Windows.

**O fechamento:**

- **CA-23:** As duas cenas de prova saem iguais às imagens que o dono aprovou, nos 3 sistemas, com a folga que ele aprovou junto.
- **CA-24:** Com o cache de Lorencia de verdade, a cor média da célula (163, 129), vista da ponte, bate com a da foto do MuMain que a central mediu, com até 3 níveis por canal. O report traz os tempos medidos no computador do dono: a carga do mapa, o maior quadro durante ela, o tempo do processador por quadro e o do quadro inteiro em 1.920 × 1.080, ao lado das metas do guia visual.
- **CA-25:** Cada leitor novo ou mudado roda 1 hora de fuzzing sem falha, depois da última mudança nele.
- **CA-26:** Os documentos vivos, os ADRs 0058 e 0059 e os itens provisórios ficam em dia.

## Paridade

- **P2, visual clássico:** a primeira parte. A fatia mede o chão contra os números da central (a câmera, a luz, a mistura, a água e a cor de uma célula numa foto do MuMain). A comparação de uma cena inteira com o MuMain só vale com os objetos, no fim do M3. Até lá, o nível P2 não é declarado (INV-20).
- **P1, comportamento:** a célula que o clique acha, contra a busca do original, em 100 pontos.

## Prova visual

São duas cenas de conteúdo próprio, em 1.280 × 768, com o tempo, a câmera e a luz fixos. Nenhuma tem arte do jogo.

- **Cena 1, só o chão:** um mapa pequeno feito no código, com texturas próprias, visto pela câmera do jogo, sem painéis.
- **O que ela precisa mostrar:**
  - um caminho que se mistura com o campo, sem degrau entre as células;
  - um morro e uma margem de rio com a inclinação certa, e o rio com a ondulação;
  - a letra "F" escrita no chão, sem espelhar e de pé para quem olha do lado da câmera;
  - uma área mais escura pela luz do mapa, sem nenhuma sombra a mais nas encostas (a opção do MuMain);
  - um buraco e a borda do mapa com a cor do fundo;
  - as texturas nítidas, sem borrão.
- **Cena 2, a ferramenta do mapa:** a mesma tela da fatia 9, agora com as duas abas, a do 3D na frente, com a célula sob o mouse, o caminho e as marcas sobre o chão. Ela toma o lugar da `0009-map-tool.png`.
- **O que reprova:** o chão espelhado ou de cabeça para baixo, uma emenda visível entre duas células iguais, uma textura borrada, uma marca flutuando ou enterrada, um texto cortado ou qualquer arte do jogo.
- **Comparação:** com as imagens que você aprovar, com tolerância de 1 nível por canal. Quantos pontos podem passar dela é medido na CI e levado a você junto com as imagens (decisão 10).
- **A Lorencia de verdade:** a cada tarefa visual, eu gero e abro imagens de três lugares (o calçamento da entrada, a ponte leste e o campo). Elas ficam só no seu computador, fora do repositório.
- **Fluidez:** as metas do guia passam a ser medidas aqui. O report diz as que foram cumpridas e as que não foram.

## Como o dono testa

No Windows, com um terminal do PowerShell aberto na pasta do Nexum. Antes de você testar, eu rodo cada passo e corrijo este texto no report, que vale no lugar deste. O seu cache já vai estar com o chão.

1. Compile o programa. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Abra a ferramenta do mapa, sem servidor:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu
   ```

   - Lorencia aparece em 3D. Arraste com o botão esquerdo para andar pelo mapa e gire a roda para aproximar e afastar.
   - Procure o rio: a água anda, devagar, e ondula.
   - Passe o mouse pelo chão: a célula embaixo dele fica marcada, também nas margens do rio.
   - Troque a luz das encostas no painel e veja a margem do rio escurecer e clarear.
   - Clique numa célula e passe para a aba do mapa em 2D: a célula escolhida é a mesma.
   - Feche com `Esc`.

3. Abra o Docker Desktop, espere ele dizer que está pronto e ligue o servidor de teste:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml up -d
   ```

4. Entre no mundo com o chão em 3D. Quando o terminal pedir a senha, digite `test0` (ela não aparece) e tecle Enter:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --map --cache cache\mu --connect 127.0.0.1:44406 --account test0
   ```

   - A câmera fica sobre a marca do seu personagem.
   - Clique no chão com o **botão direito**: a marca anda até lá, e a câmera vai junto.
   - Se quiser, ponha o cliente do MuMain na mesma célula, em Classic, e compare o chão dos dois. O nosso ainda não tem casas, árvores nem grama.

5. Desligue o servidor:

   ```powershell
   docker compose -f tests/integration/openmu/compose.yaml down
   ```

6. No PR, confira que os checks estão verdes, inclusive a rodada da hora de fuzzing, e leia o "Resumo de segurança do PR". Ele deve listar só as travas da decisão 12 e o ROADMAP. O PR fica em rascunho até a retrospectiva: o merge só vem depois dela.
