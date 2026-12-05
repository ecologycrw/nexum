---
id: 0004
titulo: O visualizador de modelos
status: em-andamento
aprovada-em: 2026-12-05
marco: M1
---

# Fatia 4: O visualizador de modelos

## Resumo para o dono

No fim desta fatia, o `MuClient` do build de desenvolvimento abre um modelo do cache convertido pela fatia 3, desenha-o com as texturas e toca as animações dele. Você escolhe o modelo na linha de comando, gira a câmera com o mouse e troca de animação e de velocidade pelo teclado. A janela também deixa de abrir preta: ela só aparece com o primeiro quadro pronto.

É o primeiro desenho 3D de verdade do Nexum, a parte mais arriscada que falta no M1. Por baixo, a fatia traz quatro peças da engine: o carregador de arquivos por nome (o VFS), os workers que leem o disco sem travar a tela, as animações e o desenho de modelos com shaders próprios. A pose e o ritmo da animação seguem a central. A luz e a mistura das cores ainda não seguem o original: são uma aparência provisória, só para ver o modelo (decisão 3). Também entram as correções já aceitas para esta fatia: a P-0031, a P-0033, a P-0005 e a P-0004.

## Decisões desta fatia

Estes pontos pedem o seu "sim" junto com a spec. Cada um traz a opção recomendada.

1. **O ImGui fica para a fatia 5 (recomendado).** A spec de referência põe o visualizador dentro do ImGui, a interface das ferramentas do modo de autoria. Juntar as duas coisas deixaria esta fatia grande demais. O ImGui pede uma biblioteca nova e uma forma de ligá-lo ao SDL sem quebrar a regra do dono de cada biblioteca (INV-10). Por isso, nesta fatia, o visualizador é comandado pelo teclado e pelo mouse, e o nome do modelo, a animação e a velocidade aparecem no título da janela. A fatia 5 traria o ImGui, com a lista de modelos e animações para escolher com o mouse. A outra opção é trazer o ImGui já nesta fatia, que ficaria uns 30% maior.
2. **Os shaders, escritos em HLSL e compilados por você (pelo comando do dev), ficam gravados no repositório.** Os shaders são os pequenos programas que rodam na placa de vídeo. O [ADR 0029](../../docs/adr/0029-sdl3-e-sdl-gpu.md) já escolheu o HLSL e o `SDL_shadercross`, que traduz cada shader para os três formatos das placas (SPIR-V para o Vulkan, DXIL para o Direct3D 12 e MSL para o Metal do macOS). Mas o tradutor depende do compilador da Microsoft (DXC), que o vcpkg não tem para o macOS.
   - **A recomendação:** um comando do dev, no Windows, compila os shaders e grava os três formatos no repositório. O build só os embute, nos 3 sistemas, sem precisar do tradutor. Um teste no Windows e no Linux compila de novo e confere, byte a byte, que o que está gravado é o que o HLSL dá. No macOS, esse teste é pulado e conta como pulado, nunca como aprovado. Isso também deixa o tradutor fora do build de jogador.
   - **As bibliotecas novas,** só como ferramentas do dev, no Windows e no Linux, numa opção do `vcpkg.json` ligada só nos presets de desenvolvimento. Nenhuma entra no jogo:

     | Biblioteca | Versão na linha de base do vcpkg | Licença | Para quê |
     |---|---|---|---|
     | `sdl3-shadercross` | 3.0.0-preview2 | Zlib | traduzir os shaders |
     | `directx-dxc` | 2026-09-29 | a conferir (o vcpkg não a declara; a esperada é a NCSA, da Universidade de Illinois) | compilar o HLSL |
     | `spirv-cross` | a da linha de base | Apache-2.0 | traduzir o SPIR-V para MSL |

     As licenças são conferidas nos pacotes instalados antes de entrarem no [THIRD_PARTY](../../docs/THIRD_PARTY.md). O `sdl3-shadercross` está numa versão de pré-lançamento. Se ele falhar de um jeito que não dê para contornar, eu paro e trago opções.
   - **O ADR 0047** registra a mudança: o ADR 0029 dizia "compilados no build", e agora são compilados pelo dev e gravados.
3. **Uma aparência provisória, sem prometer o visual do original.** A central descreve a pose, a animação, quais triângulos mostram as costas, o filtro das texturas e as letras do nome da textura (o Texture Script). Ela **não** descreve como o original ilumina um modelo, como ele mistura uma textura transparente nem a força do brilho. Esses pontos só importam para comparar imagens com o original, o que começa no M3. Até lá, o visualizador usa regras próprias, escritas no plano:
   - uma luz simples, que você liga e desliga com a tecla `L`;
   - a textura com transparência (`.OZT`) é cortada onde o alfa fica abaixo de 25%, como no glTF da fatia 3;
   - a malha com brilho (a letra `R`) é somada à imagem (aditiva), com força 1.

   Vira um item provisório com destino no M3. As perguntas para a central entram no STATUS, para você levar antes do M3.
4. **As travas.** A fatia muda seis:
   - **`scripts/checks/`:** a `terms` passa a recusar a grafia em binário de `0xC1` a `0xC4` na Engine e no Kit, com uma lista de exceções que diz o motivo de cada uso ([P-0031](../../docs/PROPOSALS.md)); a `structure` passa a conferir também as bibliotecas das opções do `vcpkg.json` ([P-0005](../../docs/PROPOSALS.md)), antes de o `sdl3-shadercross` entrar;
   - **`vcpkg.json`:** a opção com as ferramentas de shader;
   - **`CMakePresets.json`:** a opção ligada nos presets de desenvolvimento;
   - **`tests/architecture/frame_allocations/`:** o contador de alocações passa a ver a memória que o SDL pede ([P-0004](../../docs/PROPOSALS.md) e [TD-0019](../../docs/TECH_DEBT.md)), pela função que o `Engine/Platform` oferece (INV-10);
   - **`tests/visual/approved/`:** a imagem aprovada da cena nova. Só você a copia para lá;
   - **`cmake/`:** só se embutir os shaders pedir uma função nova. Se pedir, eu explico antes.

   Na [P-0033](../../docs/PROPOSALS.md), a recomendação é **não** acrescentar agora uma checagem que recuse o `current_path()` nos testes: foi a segunda vez, e a escada de erros pede a regra na segunda e a checagem na terceira. O ajudante novo e o texto bastam por enquanto.
5. **O cartão de teste continua como a tela do `MuClient` sem `--authoring`, até o M3.** O [TD-0014](../../docs/TECH_DEBT.md) dizia que o cartão sairia com o visualizador. Mas o visualizador só existe no build de desenvolvimento e precisa de um cache e de um modelo, e o build de jogador não teria o que mostrar no lugar. A recomendação é mudar o destino do TD-0014 para o M3, quando o mundo em 3D ocupar a tela. A [CONVENTIONS](../../docs/CONVENTIONS.md) passa a apontar também para o visualizador, como o código de referência do quadro em 3D.
6. **Nenhuma mudança nos formatos da engine nem no contrato de rede.** O visualizador lê o modelo e as texturas da fatia 3 como estão. A regra que transforma o nome de uma textura no caminho dela no cache passa do `muimport` para o módulo MU, para o jogo e o importador usarem a mesma.
7. **As pendências com destino nesta fatia ou perto dela:**
   - **entram:** a P-0031, a P-0033, a P-0005, a P-0004 com o TD-0019, a P-0010 (a janela escondida até o primeiro quadro, a placa de vídeo ligada antes da janela e o "carregando" enquanto os workers leem), o TD-0007 (a conferência de que o build de jogador não tem o modo de autoria), o TD-0017 (a contagem dos samplers), o TD-0043 (a pose de uma chave passa para o `Engine/Animation`) e a parte da P-0030 que cabe aqui (o VFS pronto para montar um pacote depois, sem criá-lo);
   - **continuam no M1, para depois desta fatia:** o [TD-0046](../../docs/TECH_DEBT.md) (a escolha automática da pasta das texturas de cada família pede dados próprios com as pastas, que vêm com a fatia que animar as classes e os monstros), o TD-0021 (o handle de textura que diz de qual depósito veio: o visualizador tem um depósito só), o TD-0044 (a rodada de 1 hora de fuzzing, antes de o M1 fechar) e o TD-0009 (a conta de máquina);
   - **continuam abertas:** a P-0029 (os nomes dos ossos em UTF-8: o visualizador não mostra nomes de ossos) e a P-0028 (a queda do Windows da CI, que não voltou).

## Escopo

- **As correções já aceitas,** antes do código novo: P-0031, P-0033, P-0005 e P-0004 com o TD-0019.
- **Os shaders:** o HLSL, o comando do dev que grava os três formatos, o embutir no build e o teste que confere (decisão 2), com o ADR 0047.
- **`Engine/Jobs`, um módulo novo:** os workers (N = núcleos − 1, de 1 a 8), com uma fila de tarefas e uma fila de conclusões que a thread principal lê a cada quadro. Os workers nunca chamam a placa de vídeo (IV.3 da spec de referência).
- **O VFS no `Engine/Assets`:** montagens em ordem de prioridade, nomes achados sem diferenciar maiúsculas, a lista das pastas lida uma vez na montagem, e nenhum caminho que saia da montagem. Hoje só existe a montagem de uma pasta; a de um pacote fica para depois, sem mudar quem lê (P-0030).
- **A carga em duas fases:** um worker lê e confere o modelo e as texturas pelo VFS; a principal envia tudo à placa de vídeo com um orçamento por quadro. O quadro nunca espera pelo disco (INV-06).
- **`Engine/Animation`, um módulo novo:** o esqueleto e os clipes do modelo, a pose de uma chave (que sai do `muimport`, TD-0043), o avanço por tick com os modos `Repetir` e `ParaNoFim` e a trava da raiz, a pose mostrada com o atraso de uma chave, a mistura com LERP e NLERP, e a pose entre dois ticks com o α (IV.10).
- **O desenho de modelos no `Engine/Render`:** os buffers das malhas, a profundidade, o skinning na placa de vídeo com o osso da posição e o osso da normal, as texturas com o filtro e a repetição da central, as costas dos triângulos conforme a tabela da central, os opacos agrupados e os transparentes na ordem de envio, a câmera e a contagem dos samplers no build de desenvolvimento (TD-0017).
- **A entrada no `Engine/Platform`:** as teclas e o mouse chegam ao jogo como eventos neutros. E a janela pode abrir escondida e aparecer depois (P-0010).
- **O visualizador no módulo MU, só no build de desenvolvimento:** `MuClient --authoring --cache PASTA --model NOME [--textures PASTA]...`, com o "carregando", a câmera que gira em volta do modelo, as teclas das animações e da velocidade, e as malhas `hid` e `H` fora do desenho. O build de jogador recusa as opções.
- **A janela sem a tela preta,** em todo `MuClient`: a placa de vídeo liga antes da janela, e a janela só aparece com o primeiro quadro desenhado (P-0010, soluções 1 e 2).
- **A cena de prova do visualizador,** com um boneco próprio feito no código, e a captura de um modelo do cache para a IA olhar, que fica fora do repositório.
- **A conferência do build de jogador** (TD-0007): um teste confere que o programa do build de jogador não tem o modo de autoria.
- **A documentação:** as páginas novas dos módulos (Jobs, Animation e o visualizador), as páginas que mudam (Assets, Render, Platform, MU Assets e MuImport), o ARCHITECTURE, a CONVENTIONS, o guia de desenvolvimento e o TECH_DEBT.

## Fora do escopo

- **O ImGui** e a lista de modelos e animações com o mouse: fatia 5, se você aprovar a decisão 1.
- **A velocidade de cada animação no jogo** (os dados próprios de cada ação, da D-16) e a escolha dos 20 monstros: a fatia que animar as classes e os monstros. Aqui, a velocidade é a que você escolhe no visualizador, e o título avisa que ela não é a do jogo.
- **O personagem montado por partes** (corpo, armadura, calça, luvas e botas no mesmo esqueleto) e as peças presas a ossos: a fatia que animar as classes.
- **A mistura entre duas animações** quando a animação muda (o crossfade e o `PoseFade`), o giro da cabeça, o `BodyHeight` e as escalas: o M4, com os personagens. No visualizador, trocar de animação recomeça a nova do começo, sem mistura.
- **A luz e os materiais do original** (o Classic fiel, os reflexos e a força do brilho): o M3, depois das respostas da central (decisão 3).
- **A escolha automática da pasta das texturas de cada família** ([TD-0046](../../docs/TECH_DEBT.md)): fica no M1, depois desta fatia.
- **O pacote de assets do jogo** (P-0030): o ponto de decisão depois do M7.
- **As alturas (`.ozb`), o relatório das tabelas e dos áudios e a rodada de 1 hora de fuzzing:** outras fatias do M1.

## Critérios de aceitação

Cada critério é provado por um teste automático com a etiqueta `[0004-CA-xx]` ou por uma verificação manual descrita no report.

- **CA-01:** a checagem `terms` recusa, na Engine e no Kit, os números de `0xC1` a `0xC4` escritos em binário, como já recusa em hexadecimal. Os 5 usos de hoje passam por uma lista de exceções da própria checagem, cada um com o arquivo, a linha e o motivo, e um uso novo fora da lista é recusado. Os testes da checagem provam os dois casos, com a sabotagem (P-0031).
- **CA-02:** os sete programas de teste da [P-0033](../../docs/PROPOSALS.md) gravam os arquivos de saída dentro da pasta de build, mesmo quando rodam de outra pasta. Um teste roda um deles a partir de uma pasta temporária e confere que nada foi criado nela.
- **CA-03:** a checagem `structure` recusa uma biblioteca de uma opção do `vcpkg.json` que não esteja registrada no THIRD_PARTY, e uma registrada que não esteja nem nas bibliotecas principais nem nas opções. Testes da checagem, com a sabotagem (P-0005).
- **CA-04:** o contador de alocações dos testes vê também a memória que o SDL pede, nos 3 sistemas. Um teste faz o SDL pedir memória dentro da janela contada e confere que o pedido aparece; com a troca das funções desligada de propósito, o mesmo teste falha (P-0004 e TD-0019).
- **CA-05:** cada shader gravado no repositório é igual, byte a byte, ao que o `SDL_shadercross` gera do HLSL: o SPIR-V e o MSL no Windows e no Linux, e o DXIL no Windows. No macOS, o teste é pulado e aparece como pulado.
- **CA-06:** o VFS acha um arquivo pelo nome sem diferenciar as letras maiúsculas e minúsculas do ASCII. Com duas montagens que têm o mesmo nome, vence a de maior prioridade. Um nome que não existe dá um erro com o nome. Um nome vazio, com `\`, `:`, `.` ou `..` como parte é recusado antes de qualquer leitura, e nada fora da pasta montada é lido.
- **CA-07:** os workers rodam as tarefas fora da thread principal, e cada resultado chega à principal pela fila de conclusões. São N = núcleos − 1 workers, no mínimo 1 e no máximo 8. Fechar o sistema com tarefas na fila termina todas as threads, sem perder nem repetir nenhuma tarefa já começada.
- **CA-08:** o modelo e as texturas são lidos e conferidos num worker e enviados à placa de vídeo na thread principal, com um orçamento por quadro. Com uma leitura atrasada de propósito em 2 segundos, os quadros continuam no ritmo, e nenhum espera pela leitura. Um modelo ou uma textura inválida no cache vira um erro com o nome do arquivo e o motivo, sem derrubar o programa.
- **CA-09:** a pose de uma chave dá os valores dos vetores da central "Pose de três ossos" e "Vértice e normal em ossos diferentes", com tolerância de 0,0001. Num modelo de teste, a pose de cada osso numa chave exata é a mesma no `Engine/Animation` e no glTF exportado pelo `muimport`, lido pela `cgltf`.
- **CA-10:** o avanço de cada tick dá os valores da tabela da central "Avanço a 25 FPS", com os modos `Repetir` e `ParaNoFim` e a trava da raiz, inclusive a volta do quadro 0 com velocidade 0 para N − 1.
- **CA-11:** a pose mostrada segue os exemplos do plano: o atraso de uma chave, a mistura da última chave com a primeira depois da volta, a trava de X e Y do osso 0, o NLERP pelo caminho mais curto e a pose entre dois ticks com o α, inclusive na volta da animação.
- **CA-12:** o `Engine/Render` desenha um modelo com o skinning na placa de vídeo, com a posição girada pelo osso dela e a normal pelo osso dela, com a profundidade e com as texturas no filtro mais próximo e repetidas. A imagem é igual à mesma cena calculada na CPU, pixel a pixel, em cada backend que o sistema oferece.
- **CA-13:** os opacos são desenhados antes, e os transparentes e os aditivos depois, na ordem em que foram enviados. As costas aparecem ou somem conforme a tabela da central: somem numa textura `.OZJ` opaca, aparecem numa `.OZT` e numa malha com brilho. As malhas `hid` e as malhas com a letra `H` ficam fora do desenho do corpo.
- **CA-14:** no build de desenvolvimento, cada quadro conta os samplers usados, os desenhos, os triângulos e as trocas de pipeline, e um quadro com mais de 2.048 samplers escreve um aviso (TD-0017).
- **CA-15:** `MuClient --authoring --cache PASTA --model NOME` abre a janela, mostra a cor de "carregando" enquanto os workers leem, e depois desenha o modelo com as texturas, tocando a primeira animação. As teclas e o mouse da tabela do plano funcionam, e o título mostra o modelo, a animação, a chave e a velocidade. Um modelo que não existe no cache termina com uma mensagem clara e o código 1, e uma linha de comando errada, com o código 2. O build de jogador recusa `--authoring`, `--cache`, `--model` e `--textures`.
- **CA-16:** a placa de vídeo liga antes da janela, e a janela só aparece depois do primeiro quadro desenhado, no cartão de teste e no visualizador. Um teste do `Engine/Platform` confere que a janela aberta escondida não aparece até ser mostrada, e um teste do `MuClient` confere a ordem pelo log.
- **CA-17:** com um modelo carregado e animando, depois de 3 quadros de aquecimento, 1.000 quadros desenhados não pedem memória, contando também o SDL (INV-13).
- **CA-18:** a cena de prova do visualizador (o boneco próprio, numa chave e num α fixos, com a câmera fixa) é igual à imagem aprovada por você, com tolerância de 1 nível por canal, nos 3 sistemas da CI.
- **CA-19:** o programa do build de jogador não contém o modo de autoria: um teste procura nele a marca que só o código do modo de autoria tem e não a acha; no build de desenvolvimento, o mesmo teste a acha (TD-0007).
- **CA-20 (verificação manual):** na sua pasta de arquivos reais, já importada no cache, pelo menos 8 modelos de famílias diferentes (monstros, itens, asas com transparência, um com brilho, um com a letra `H` e o maior modelo do cache) abrem no visualizador com as texturas e animam. O report traz o tempo de carga e o tempo de quadro de cada um, copiados da saída do programa.

## Paridade

Toca a base da P2 (visual clássico) sem medi-la. A pose dos ossos, o avanço da animação, o atraso de uma chave, a trava da raiz, as costas dos triângulos e o filtro das texturas seguem a central e são provados pelos vetores dela e pelos exemplos do plano (CA-09 a CA-13). A luz e os materiais são provisórios (decisão 3). A comparação de imagem com o original começa no M3.

## Prova visual

- **Cena de prova:** um boneco próprio, feito no código e sem nada do jogo: um tronco e um braço em caixas, com 3 ossos e um clipe de 4 chaves que gira o braço. Ele tem três materiais: um opaco com uma textura xadrez e a letra "F", para mostrar se a imagem ficou espelhada ou de cabeça para baixo; um recortado, com furos, que mostra as costas; e um aditivo, que brilha. A câmera fica fixa, de frente e um pouco acima, e a cena é capturada sem janela, no tick 10 com α 0,5, com a luz provisória ligada, em 640 × 480.
- **O que a imagem precisa mostrar:** o boneco inteiro, sem espelhamento, com a letra "F" legível, o braço na pose da chave do meio, as costas do material recortado visíveis pelos furos e o brilho somado ao fundo. Nada pode estar preto, vazio ou de uma cor só (o guia visual).
- **Comparação:** com a imagem aprovada por você (`tests/visual/approved/0004-model-viewer.png`), com tolerância de 1 nível por canal e nenhum pixel acima. Se as placas por software da CI derem alguns pixels diferentes nas bordas, eu paro e trago as opções, que se ligam à [P-0008](../../docs/PROPOSALS.md).
- **Fluidez:** as metas valem a partir do M3. O report traz o tempo médio e o do pior 1% dos quadros nos modelos reais do CA-20, medidos no seu computador.

## Como o dono testa

1. **A prova de que passou:** a CI verde no PR. Se quiser rodar no seu computador:

   ```powershell
   py scripts/dev.py verify
   ```

2. **Compile o build de desenvolvimento,** se ainda não estiver compilado:

   ```powershell
   py scripts/dev.py build
   ```

3. **O cache:** use o `cache\mu` da fatia 3. Se ele não existir mais, refaça com o comando da página [MuImport](../../docs/modules/muimport.md#como-usar).
4. **Abra um monstro:**

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/monster01
   ```

   - A janela deve aparecer já com a cor de fundo, sem o preto do começo, e logo depois com o monstro animando.
   - Arraste com o botão esquerdo para girar a câmera, use a roda para aproximar e afastar, e teste as teclas da tabela que vai estar no report (próxima e anterior animação, pausa, chave a chave, velocidade, luz e câmera de volta ao começo).
   - Confira no título o nome do modelo, a animação, a chave e a velocidade.
5. **Abra outros modelos,** com a pasta das texturas quando ela for outra. O report traz a lista dos 8 modelos do CA-20, com o comando de cada um. Veja principalmente:
   - uma asa ou uma roupa com partes transparentes: os furos devem aparecer, e as costas também;
   - um modelo com brilho: a parte que brilha deve somar luz à imagem, sem um retângulo preto em volta.
6. **Um nome errado:** troque o nome do modelo por um que não existe. A mensagem deve dizer qual nome não foi achado, e a janela não deve abrir.
7. **O build de jogador recusa o visualizador:**

   ```powershell
   py scripts/dev.py release
   .\build\windows-release\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/monster01
   ```

   A resposta deve ser uma mensagem de opção desconhecida, com o código 2.
8. **A imagem da prova visual:** quando a cena estiver pronta, eu mostro a imagem e o comando para você copiá-la para `tests/visual/approved/`, se aprovar.
