---
id: 0004
titulo: O visualizador de modelos
status: concluida
aprovada-em: 2026-12-05
revisao-aprovada-em: 2026-12-06
marco: M1
---

# Fatia 4: O visualizador de modelos

## Resumo para o dono

No fim desta fatia, o `MuClient` do build de desenvolvimento abre um modelo do cache convertido pela fatia 3, desenha-o com as texturas e toca as animações dele. Você escolhe o modelo na linha de comando, gira a câmera com o mouse e troca de animação e de velocidade pelo teclado. A janela também deixa de abrir preta: ela só aparece com o primeiro quadro pronto.

É o primeiro desenho 3D de verdade do Nexum, a parte mais arriscada que falta no M1. Por baixo, a fatia traz quatro peças da engine: o carregador de arquivos por nome (o VFS), os workers que leem o disco sem travar a tela, as animações e o desenho de modelos com shaders próprios. A pose, o ritmo da animação, a luz dos modelos e a mistura das cores seguem a central. Só a luz que vem do chão é própria, porque o visualizador não tem mapa (decisão 3). Também entram as correções já aceitas para esta fatia (a P-0031, a P-0033, a P-0005 e a P-0004) e a correção da marca "tem buracos" das texturas no `muimport` (decisão 8).

## Revisão de 2026-12-06

O dono aprovou esta spec em 2026-12-05, com a luz e os materiais provisórios até o M3, porque a central ainda não os descrevia. Depois da T01, o dono levou as perguntas à central, que respondeu no mesmo dia, e o dono pediu a revisão ("Sim, revise"). O dono aprovou a revisão em 2026-12-06 ("Sim, aprovo"). O que mudou:

- **A decisão 3:** a luz dos modelos e os três estados de cada malha seguem a spec de luz e materiais da central; só a luz do corpo do modelo é um valor próprio.
- **A decisão 8, nova:** a marca "tem buracos" do `muimport` deixa de ser chamada de recorte, e o glTF passa a recortar toda textura com canal alfa.
- **Os critérios:** o CA-11 ganha a regra do pulo da mistura das rotações, o CA-13 ganha os três estados das malhas, e entram o CA-21 (a luz) e o CA-22 (a marca "tem buracos").
- **O escopo, o "Fora do escopo", a paridade e a prova visual** acompanham essas mudanças.

**Registro de 2026-12-09:** a central respondeu a uma segunda pergunta do dono, sobre a asa com fundo preto (a Wings of Elf), e mostrou que o brilho também pode vir dos dados de cada item, monstro e objeto. O dono aprovou registrar isso ("Sim, registre"). Nenhuma regra nem critério da fatia muda: entra um item em "Fora do escopo", e o CA-20 e o teste do dono passam a dizer quais asas usar.

**Registro de 2026-12-11:** na T26, a medição no computador do dono mostrou que o Vulkan no Windows, a placa padrão, não desenha numa janela escondida, e o Direct3D 12 desenha. O dono escolheu a opção recomendada ("Sim, opção 1"): a janela tenta desenhar escondida e, quando a placa não desenha, aparece logo antes do primeiro quadro. Só o texto do CA-16 e o item do escopo mudam.

**Registro da retrospectiva, em 2026-12-11:** o pacote do DXC do Linux traz os mesmos termos da Microsoft do pacote do Windows, que permitem o uso só no Windows. O dono escolheu "Sim, tire agora": as ferramentas de shader ficam só no Windows ([ADR 0048](../../docs/adr/0048-shaders-compilados-no-windows.md), no lugar do 0047). Só o texto do CA-05 muda: o teste passa a ser pulado também no Linux. A decisão 2, abaixo, fica como foi aprovada.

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
3. **A luz e os materiais do original, com a luz do corpo própria** (revisada em 2026-12-06). Na primeira aprovação, esta decisão era uma aparência provisória, porque a central não descrevia a luz dos modelos. Agora ela descreve, na spec de luz e materiais dos modelos no Classic, e o visualizador usa as regras dela:
   - **a luz:** a cor de cada vértice é a luz do corpo do modelo, cortada entre 0 e 1, vezes um fator que depende da direção da normal, também cortado em 1. A luz vem de uma direção fixa no mundo, e não da câmera: girar a câmera não muda a cor. A tecla `L` desliga o fator, e o modelo fica com a cor chapada, como o original faz com a luz desligada;
   - **a textura com transparência (`.OZT`):** recortada onde o alfa fica em 25% ou menos, misturada pelo alfa no resto, com os dois lados e gravando a profundidade;
   - **a textura `.OZJ`:** opaca, com as costas escondidas;
   - **a malha com brilho (a letra `R`):** somada à imagem, com os dois lados e sem gravar a profundidade. A força é a luz do corpo, e não um valor fixo.

   **O que continua próprio:** no jogo, a luz do corpo vem do chão embaixo do modelo e do nível do monstro, e o visualizador não tem mapa. Ele usa 0,7, a luz de um monstro comum num chão de luz média (0,5 do chão mais 0,2 do monstro), que é o valor que a central recomenda para o visualizador. Vira um item provisório com destino no M3, quando o mapa traz a luz do chão.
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
   - **continuam abertas:** a P-0029 (os nomes dos ossos em UTF-8: o visualizador não mostra nomes de ossos), a P-0028 (a queda do Windows da CI, que não voltou) e a P-0036 (a troca da cópia da spec de referência, depois que a central fizer o commit da parte que falta).
8. **A marca "tem buracos" do `muimport`** (nova em 2026-12-06). A central corrigiu a spec das texturas: a marca que o `muimport` grava quando uma `.OZT` tem um pixel com alfa até 63 **não** liga o recorte; ela só serve às camadas dos itens. Toda `.OZT` é recortada, com ou sem buracos. Hoje, o `muimport` chama essa marca de "recorte ligado", e o glTF exportado só recorta quando ela está ligada. A correção:
   - a marca passa a se chamar "tem buracos" no código e nas páginas, **sem mudar nenhum byte do cache**: o bit continua no mesmo lugar e com o mesmo valor, e nenhum cache precisa ser refeito;
   - o glTF passa a recortar em 25% toda textura com canal alfa. O glTF não sabe recortar e misturar ao mesmo tempo, e o recorte é o que mais se parece com o original;
   - o visualizador escolhe o estado da malha pelo canal alfa da textura, e não pela marca.

## Escopo

- **As correções já aceitas,** antes do código novo: P-0031, P-0033, P-0005 e P-0004 com o TD-0019.
- **Os shaders:** o HLSL, o comando do dev que grava os três formatos, o embutir no build e o teste que confere (decisão 2), com o ADR 0047.
- **`Engine/Jobs`, um módulo novo:** os workers (N = núcleos − 1, de 1 a 8), com uma fila de tarefas e uma fila de conclusões que a thread principal lê a cada quadro. Os workers nunca chamam a placa de vídeo (IV.3 da spec de referência).
- **O VFS no `Engine/Assets`:** montagens em ordem de prioridade, nomes achados sem diferenciar maiúsculas, a lista das pastas lida uma vez na montagem, e nenhum caminho que saia da montagem. Hoje só existe a montagem de uma pasta; a de um pacote fica para depois, sem mudar quem lê (P-0030).
- **A carga em duas fases:** um worker lê e confere o modelo e as texturas pelo VFS; a principal envia tudo à placa de vídeo com um orçamento por quadro. O quadro nunca espera pelo disco (INV-06).
- **`Engine/Animation`, um módulo novo:** o esqueleto e os clipes do modelo, a pose de uma chave (que sai do `muimport`, TD-0043), o avanço por tick com os modos `Repetir` e `ParaNoFim` e a trava da raiz, a pose mostrada com o atraso de uma chave, a mistura com LERP e NLERP, e a pose entre dois ticks com o α (IV.10).
- **O desenho de modelos no `Engine/Render`:** os buffers das malhas, a profundidade, o skinning na placa de vídeo com o osso da posição e o osso da normal, as texturas com o filtro e a repetição da central, a luz com os números que o jogo passa, os três estados das malhas (opaca, recortada e misturada, e brilho), as costas dos triângulos conforme a tabela da central, os opacos agrupados e os transparentes na ordem de envio, a câmera e a contagem dos samplers no build de desenvolvimento (TD-0017).
- **A entrada no `Engine/Platform`:** as teclas e o mouse chegam ao jogo como eventos neutros. E a janela pode abrir escondida e aparecer depois (P-0010).
- **O visualizador no módulo MU, só no build de desenvolvimento:** `MuClient --authoring --cache PASTA --model NOME [--textures PASTA]...`, com o "carregando", a câmera que gira em volta do modelo, as teclas das animações e da velocidade, e as malhas `hid` e `H` fora do desenho. O build de jogador recusa as opções.
- **A janela sem a tela preta,** em todo `MuClient`: a placa de vídeo liga antes da janela, e a janela só aparece com o primeiro quadro pronto (P-0010, soluções 1 e 2; o CA-16 diz como, conforme a placa).
- **A cena de prova do visualizador,** com um boneco próprio feito no código, e a captura de um modelo do cache para a IA olhar, que fica fora do repositório.
- **A conferência do build de jogador** (TD-0007): um teste confere que o programa do build de jogador não tem o modo de autoria.
- **A marca "tem buracos" no `muimport`** (decisão 8): o nome certo no código e nas páginas, sem mudar os bytes do cache, e o glTF que recorta toda textura com canal alfa.
- **A documentação:** as páginas novas dos módulos (Jobs, Animation e o visualizador), as páginas que mudam (Assets, Render, Platform, MU Assets e MuImport), o ARCHITECTURE, a CONVENTIONS, o guia de desenvolvimento e o TECH_DEBT.

## Fora do escopo

- **O ImGui** e a lista de modelos e animações com o mouse: fatia 5, se você aprovar a decisão 1.
- **A velocidade de cada animação no jogo** (os dados próprios de cada ação, da D-16) e a escolha dos 20 monstros: a fatia que animar as classes e os monstros. Aqui, a velocidade é a que você escolhe no visualizador, e o título avisa que ela não é a do jogo.
- **O personagem montado por partes** (corpo, armadura, calça, luvas e botas no mesmo esqueleto) e as peças presas a ossos: a fatia que animar as classes.
- **A mistura entre duas animações** quando a animação muda (o crossfade e o `PoseFade`), o giro da cabeça, o `BodyHeight` e as escalas: o M4, com os personagens. No visualizador, trocar de animação recomeça a nova do começo, sem mistura.
- **A luz do corpo que vem do mapa** (a luz do chão, as luzes das magias e das tochas, o nível de cada monstro e a luz dos itens): o M3 e o M4. No visualizador, a luz do corpo é fixa (decisão 3).
- **Os reflexos dos itens, as camadas por nível de item, o brilho que pisca e os efeitos:** os marcos dos itens e dos efeitos, depois do M3.
- **O brilho que vem dos dados de cada item, monstro e objeto** (registrado em 2026-12-09). No original, a malha de brilho e a força também vêm da ficha de efeitos e dos estilos de desenho de cada item, da ficha de cada monstro e do código de cada tipo de objeto e de NPC (a seção 8 da spec de luz e materiais da central). O visualizador abre um modelo sozinho, sem saber a que item, monstro ou objeto ele pertence, e só reconhece o brilho pela letra `R` do nome da textura. Por isso, a Wings of Elf e a Wings of Spirits aparecem com o fundo preto, e os monstros, os objetos e os NPCs com brilho próprio aparecem sem ele. Esses dados são próprios do Nexum e chegam com quem os usa: os 20 monstros, na fatia que animá-los (M1); os objetos de Lorencia, no M3; e os itens, no M4.
- **Os passes por situação e a luz do inventário** (o contorno ao passar o mouse, o gelo, a sombra no chão, o doppelganger, a invisibilidade, o item excelente, e o item no chão e no inventário): do M4 ao M6, com os personagens, o combate e a interface.
- **A escolha automática da pasta das texturas de cada família** ([TD-0046](../../docs/TECH_DEBT.md)): fica no M1, depois desta fatia.
- **O pacote de assets do jogo** (P-0030): o ponto de decisão depois do M7.
- **As alturas (`.ozb`), o relatório das tabelas e dos áudios e a rodada de 1 hora de fuzzing:** outras fatias do M1.

## Critérios de aceitação

Cada critério é provado por um teste automático com a etiqueta `[0004-CA-xx]` ou por uma verificação manual descrita no report.

- **CA-01:** a checagem `terms` recusa, na Engine e no Kit, os números de `0xC1` a `0xC4` escritos em binário, como já recusa em hexadecimal. Os 5 usos de hoje passam por uma lista de exceções da própria checagem, cada um com o arquivo, a linha e o motivo, e um uso novo fora da lista é recusado. Os testes da checagem provam os dois casos, com a sabotagem (P-0031).
- **CA-02:** os sete programas de teste da [P-0033](../../docs/PROPOSALS.md) gravam os arquivos de saída dentro da pasta de build, mesmo quando rodam de outra pasta. Um teste roda um deles a partir de uma pasta temporária e confere que nada foi criado nela.
- **CA-03:** a checagem `structure` recusa uma biblioteca de uma opção do `vcpkg.json` que não esteja registrada no THIRD_PARTY, e uma registrada que não esteja nem nas bibliotecas principais nem nas opções. Testes da checagem, com a sabotagem (P-0005).
- **CA-04:** o contador de alocações dos testes vê também a memória que o SDL pede, nos 3 sistemas. Um teste faz o SDL pedir memória dentro da janela contada e confere que o pedido aparece; com a troca das funções desligada de propósito, o mesmo teste falha (P-0004 e TD-0019).
- **CA-05:** cada shader gravado no repositório é igual, byte a byte, ao que o `SDL_shadercross` gera do HLSL, nos três formatos (SPIR-V, DXIL e MSL), no Windows. No Linux e no macOS, que não têm as ferramentas de shader, o teste é pulado e aparece como pulado.
- **CA-06:** o VFS acha um arquivo pelo nome sem diferenciar as letras maiúsculas e minúsculas do ASCII. Com duas montagens que têm o mesmo nome, vence a de maior prioridade. Um nome que não existe dá um erro com o nome. Um nome vazio, com `\`, `:`, `.` ou `..` como parte é recusado antes de qualquer leitura, e nada fora da pasta montada é lido.
- **CA-07:** os workers rodam as tarefas fora da thread principal, e cada resultado chega à principal pela fila de conclusões. São N = núcleos − 1 workers, no mínimo 1 e no máximo 8. Fechar o sistema com tarefas na fila termina todas as threads, sem perder nem repetir nenhuma tarefa já começada.
- **CA-08:** o modelo e as texturas são lidos e conferidos num worker e enviados à placa de vídeo na thread principal, com um orçamento por quadro. Com uma leitura atrasada de propósito em 2 segundos, os quadros continuam no ritmo, e nenhum espera pela leitura. Um modelo ou uma textura inválida no cache vira um erro com o nome do arquivo e o motivo, sem derrubar o programa.
- **CA-09:** a pose de uma chave dá os valores dos vetores da central "Pose de três ossos" e "Vértice e normal em ossos diferentes", com tolerância de 0,0001. Num modelo de teste, a pose de cada osso numa chave exata é a mesma no `Engine/Animation` e no glTF exportado pelo `muimport`, lido pela `cgltf`.
- **CA-10:** o avanço de cada tick dá os valores da tabela da central "Avanço a 25 FPS", com os modos `Repetir` e `ParaNoFim` e a trava da raiz, inclusive a volta do quadro 0 com velocidade 0 para N − 1.
- **CA-11:** a pose mostrada segue os exemplos do plano: o atraso de uma chave, a mistura da última chave com a primeira depois da volta, a trava de X e Y do osso 0, o NLERP pelo caminho mais curto, o pulo da mistura quando as duas rotações diferem até 0,001 em cada componente (fica a rotação da chave de baixo) e a pose entre dois ticks com o α, inclusive na volta da animação.
- **CA-12:** o `Engine/Render` desenha um modelo com o skinning na placa de vídeo, com a posição girada pelo osso dela e a normal pelo osso dela, com a profundidade e com as texturas no filtro mais próximo e repetidas. A imagem é igual à mesma cena calculada na CPU, pixel a pixel, em cada backend que o sistema oferece.
- **CA-13:** cada malha tem um dos três estados da central: opaca (`.OZJ`), recortada e misturada (`.OZT`: some com alfa até 0,25, mistura pelo alfa acima disso e grava a profundidade) ou brilho (a letra `R`: somada à imagem, sem gravar a profundidade). O estado vem do canal alfa da textura, e não da marca "tem buracos". Os opacos são desenhados antes, e os recortados e os de brilho depois, na ordem em que foram enviados. As costas aparecem ou somem conforme a tabela da central: somem numa `.OZJ`, aparecem numa `.OZT` e numa malha com brilho. As malhas `hid` e as malhas com a letra `H` ficam fora do desenho do corpo. Testes com os exemplos da central (o alfa 63 some, e o 64 fica misturado).
- **CA-14:** no build de desenvolvimento, cada quadro conta os samplers usados, os desenhos, os triângulos e as trocas de pipeline, e um quadro com mais de 2.048 samplers escreve um aviso (TD-0017).
- **CA-15:** `MuClient --authoring --cache PASTA --model NOME` abre a janela, mostra a cor de "carregando" enquanto os workers leem, e depois desenha o modelo com as texturas, tocando a primeira animação. As teclas e o mouse da tabela do plano funcionam, e o título mostra o modelo, a animação, a chave e a velocidade. Um modelo que não existe no cache termina com uma mensagem clara e o código 1, e uma linha de comando errada, com o código 2. O build de jogador recusa `--authoring`, `--cache`, `--model` e `--textures`.
- **CA-16:** a placa de vídeo liga antes da janela, e a janela abre escondida e só aparece com o primeiro quadro pronto, no cartão de teste e no visualizador: depois de desenhá-lo, quando a placa desenha numa janela escondida, ou logo antes de enviá-lo, quando não desenha (como o Vulkan no Windows). Um teste do `Engine/Platform` confere que a janela aberta escondida não aparece até ser mostrada, e um teste do `MuClient` confere a ordem pelo log.
- **CA-17:** com um modelo carregado e animando, depois de 3 quadros de aquecimento, 1.000 quadros desenhados não pedem memória, contando também o SDL (INV-13).
- **CA-18:** a cena de prova do visualizador (o boneco próprio, numa chave e num α fixos, com a câmera fixa) é igual à imagem aprovada por você, com tolerância de 1 nível por canal e no máximo 30 pixels acima dela (0,01% da imagem), nos 3 sistemas da CI.
- **CA-19:** o programa do build de jogador não contém o modo de autoria: um teste procura nele a marca que só o código do modo de autoria tem e não a acha; no build de desenvolvimento, o mesmo teste a acha (TD-0007).
- **CA-20 (verificação manual):** na sua pasta de arquivos reais, já importada no cache, pelo menos 8 modelos de famílias diferentes (monstros, itens, asas com transparência, um com brilho, um com a letra `H` e o maior modelo do cache) abrem no visualizador com as texturas e animam. A asa com transparência tem textura `.OZT`, como a 12,1, e o modelo com brilho tem a letra `R`, como a Wings of Soul. A Wings of Elf entra à parte, como o caso conhecido do fundo preto ("Fora do escopo"). O report traz o tempo de carga e o tempo de quadro de cada um, copiados da saída do programa.
- **CA-21:** a cor de cada vértice segue a luz da central: a luz do corpo, cortada entre 0 e 1, vezes o fator `max(0,8 × (N · L) + 0,4; 0,2)`, com L = (1,3; 0; 2) fixo no mundo e sem normalizar, e o resultado cortado em 1; na malha de brilho, a força é a luz do corpo, sem o fator. Com a luz do corpo 0,7, a conta dá os vetores da central ("fator" e "monstro de nível 0, terreno 0,5"), com tolerância de 0,001. A imagem da placa de vídeo é igual à conta na CPU, com tolerância de 1 nível por canal, e girar a câmera não muda a cor.
- **CA-22:** o `muimport` chama a marca de uma `.OZT` com alfa até 63 de "tem buracos", sem mudar nenhum byte do cache (os caches e os arquivos de teste de antes continuam iguais, byte a byte), e o glTF exportado recorta em 0,25 toda textura com canal alfa, com ou sem buracos. Testes do `muimport`, com a sabotagem.

## Paridade

Toca a base da P2 (visual clássico) sem medi-la. A pose dos ossos, o avanço da animação, o atraso de uma chave, a trava da raiz, as costas dos triângulos e o filtro das texturas seguem a central e são provados pelos vetores dela e pelos exemplos do plano (CA-09 a CA-13). A luz dos modelos e os estados das malhas também seguem a central (CA-13 e CA-21); só a luz do corpo é própria, sem mapa (decisão 3). Nada disso foi comparado com a imagem do original, o que começa no M3.

## Prova visual

- **Cena de prova:** um boneco próprio, feito no código e sem nada do jogo: um tronco e um braço em caixas, com 3 ossos e um clipe de 4 chaves que gira o braço. Ele tem três materiais: um opaco com uma textura xadrez e a letra "F", para mostrar se a imagem ficou espelhada ou de cabeça para baixo; um recortado e misturado, com furos e uma borda semitransparente, que mostra as costas; e um de brilho, somado à imagem. A câmera fica fixa, de frente e um pouco acima, e a cena é capturada sem janela, no tick 10 com α 0,5, com a luz ligada e a luz do corpo 0,7, em 640 × 480.
- **O que a imagem precisa mostrar:** o boneco inteiro, sem espelhamento, com a letra "F" legível, o braço na pose da chave do meio, as faces de cima claras e as da frente mais escuras (a luz vem de cima e do lado +X, e a câmera olha a frente), as costas do material recortado visíveis pelos furos, a borda semitransparente misturada ao que está atrás e o brilho somado ao fundo. Nada pode estar preto, vazio ou de uma cor só (o guia visual).
- **Comparação:** com a imagem aprovada por você (`tests/visual/approved/0004-model-viewer.png`), com tolerância de 1 nível por canal e no máximo 30 pixels acima dela. No começo, nenhum pixel podia passar; na T28, o llvmpipe do Linux da CI desenhou 5 pixels com outro texel, onde dois texels se encontram, e você escolheu, em 2026-12-11, aceitar até 30 ([TD-0056](../../docs/TECH_DEBT.md), ligado à [P-0008](../../docs/PROPOSALS.md)).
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

   - A janela deve aparecer já com a cor de fundo, sem o preto do começo (com o Vulkan, a placa padrão, ela aparece logo antes do primeiro quadro, e o preto, se você chegar a vê-lo, dura uma piscada), e logo depois com o monstro animando.
   - Arraste com o botão esquerdo para girar a câmera, use a roda para aproximar e afastar, e teste as teclas da tabela que vai estar no report (próxima e anterior animação, pausa, chave a chave, velocidade, luz e câmera de volta ao começo).
   - Confira no título o nome do modelo, a animação, a chave e a velocidade.
   - Gire a câmera em volta do monstro: a luz vem sempre do mesmo lado do mundo, então o lado claro do monstro não acompanha a câmera. Com a tecla `L`, o monstro fica com a cor chapada.
5. **Abra outros modelos,** com a pasta das texturas quando ela for outra. O report traz a lista dos 8 modelos do CA-20, com o comando de cada um. Veja principalmente:
   - uma asa ou uma roupa com partes transparentes: os furos devem aparecer, as bordas devem se misturar ao fundo, e as costas também aparecem;
   - um modelo com brilho, como a Wings of Soul: a parte que brilha deve somar luz à imagem, sem um retângulo preto em volta;
   - a Wings of Elf, se quiser ver o caso conhecido: ela aparece com o fundo preto, porque o brilho dela vem dos dados do item, que o visualizador ainda não tem.
6. **Um nome errado:** troque o nome do modelo por um que não existe. A mensagem deve dizer qual nome não foi achado, e a janela não deve abrir.
7. **O build de jogador recusa o visualizador:**

   ```powershell
   py scripts/dev.py release
   .\build\windows-release\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu --model monster/monster01
   ```

   A resposta deve ser uma mensagem de opção desconhecida, com o código 2.
8. **A imagem da prova visual:** quando a cena estiver pronta, eu mostro a imagem e o comando para você copiá-la para `tests/visual/approved/`, se aprovar.
9. **O glTF de uma asa** (decisão 8): exporte uma asa ou uma roupa com transparência, com o comando `export` da página [MuImport](../../docs/modules/muimport.md#como-usar), e abra no Blender. Os furos devem aparecer, mesmo numa textura que antes saía opaca.
