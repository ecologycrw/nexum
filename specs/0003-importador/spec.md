---
id: 0003
titulo: O importador de modelos e texturas
status: em-andamento
aprovada-em: 2026-12-01
marco: M1
---

# Fatia 3: O importador de modelos e texturas

## Resumo para o dono

No fim desta fatia, o `muimport` lê os modelos e as texturas da sua instalação do jogo, sem mudar nada nela, e grava tudo nos formatos da engine, numa pasta só sua (o cache). No fim, ele mostra um relatório com o que foi convertido, o que foi recusado e por quê. Ele também exporta qualquer modelo convertido para glTF, e você abre o arquivo no Blender para ver o modelo com os ossos, as animações e as texturas.

É a primeira fatia do M1 e ataca a parte mais arriscada dele: os formatos e a cifra. O `MuClient` ainda não desenha os modelos, e a janela continua com o cartão de teste. A fatia também ensina as checagens a reconhecer as ferramentas de cada jogo ([TD-0041](../../docs/TECH_DEBT.md)) e traz três correções pequenas já aceitas (P-0021, P-0023 e P-0024).

## Decisões desta fatia

Estes pontos pedem o seu "sim" junto com a spec. Cada um traz a opção recomendada.

1. **Recusar os modelos da versão `0x0E`.** O `muimport` lê as versões `0x0A` e `0x0C` e recusa a `0x0E` com uma mensagem clara. A IV.5 da spec de referência inclui a `0x0E`, então isto é um desvio e vira o ADR 0045. O motivo: nenhum dos 5.179 modelos medidos pela central usa essa versão, e faltam os detalhes de 6 das 8 cifras dela. Se um dia aparecer um arquivo assim, a mensagem avisa, e o assunto volta para você.
2. **Três bibliotecas novas,** nas versões da linha de base fixada do vcpkg:

   | Biblioteca | Licença | Para quê | Entra no jogo distribuído |
   |---|---|---|---|
   | `libjpeg-turbo` 3.2.1 | BSD-3-Clause e IJG | abrir o JPEG das texturas, só no `muimport` | não |
   | `glm` 1.0.3 | MIT | a matemática da engine (vetores, matrizes e rotações), num único cabeçalho do Core ([ADR 0033](../../docs/adr/0033-dono-de-cada-biblioteca-externa.md)) | sim |
   | `cgltf` 1.15 | MIT | conferir, **só nos testes**, o glTF que o `muimport` escreve | não |

   - **Por que a `libjpeg-turbo`, e não a `stb_image`:** as duas abrem JPEG, e o `muimport` lê arquivos que o Nexum não criou.
     - O projeto da `stb_image` avisa que discute as falhas de segurança em público e que a correção pode demorar. Quem não puder aceitar esse risco não deve usá-la ([README](https://github.com/nothings/stb)).
     - A `libjpeg-turbo` tem proteções prontas: pode parar no primeiro aviso, e limita as etapas de um JPEG progressivo e a memória usada.
     - O custo: no vcpkg, ela traz mais duas bibliotecas, a `zlib` (Zlib) e a `libspng` (BSD-2-Clause e libpng-2.0). Nenhuma das duas entra no jogo.
   - **As licenças das cinco bibliotecas** são conferidas nos pacotes instalados antes de entrarem no [THIRD_PARTY](../../docs/THIRD_PARTY.md).
   - **Nenhuma biblioteca para o KTX2.** O Nexum escreve e lê só a parte do KTX2 de que precisa. A KTX-Software, prevista na spec de referência, traria muita coisa que esta fatia não usa. Se a compressão das texturas pedir uma biblioteca, ela volta para você decidir. O ADR 0044 registra isso.
   - **Nenhuma das três é opcional no `vcpkg.json`.** Por isso, a P-0005 continua esperando a próxima biblioteca opcional.
3. **Três formatos da engine,** descritos byte a byte no [plano](plan.md#os-formatos-do-cache). A decisão vira o ADR 0044:
   - **o modelo (`.nxmodel`), versão 1:** cada vértice guarda o osso da posição **e** o osso da normal. U, V e a ordem dos cantos não mudam. As rotações ficam em quaternions **e** em ângulos de Euler ([ADR 0038](../../docs/adr/0038-convencoes-mao-direita-e-euler.md)). Do material, o modelo guarda o nome da textura e um número com as marcas. A engine só guarda esse número, e quem sabe o que ele significa é o módulo MU;
   - **a textura (`.ktx2`):** a imagem já aumentada até potência de 2, com o tamanho original, o tamanho lógico e as informações de transparência;
   - **o índice do cache (`cache.nxindex`), versão 1:** o que cada arquivo de origem virou, para uma nova importação refazer só o que mudou.
4. **As texturas sem compressão e sem mipmaps, por enquanto.** O [ADR 0042](../../docs/adr/0042-conversao-offline-pelo-dev.md) pede as duas coisas. A compressão BCn perde qualidade, e só dá para medir essa perda comparando imagens, a partir do M3. Os mipmaps (cópias menores, para uso à distância) também esperam esse desenho. Vira item provisório, com destino no M3. Até lá, cada textura fica com o tamanho cheio: no máximo 4 MiB cada uma, sem o marcador `MUX`. Com as 7.647 texturas esperadas, o limite teórico é de uns 30 GiB, e o tamanho real deve ficar bem abaixo. O seu disco C: tem 168 GB livres. O comando `muimport check` mostra o tamanho real **antes** de gravar, e, se ele passar de 10 GiB, eu paro e trago opções.
5. **A organização do `MuImport`.** Ela parte da sugestão da [P-0026](../../docs/PROPOSALS.md), dentro do formato dos módulos ([ADR 0022](../../docs/adr/0022-organizacao-do-repositorio.md)). As áreas `Formats` (com `Crypto`, `Model` e `Texture`), `Convert`, `Output` e `Report` ficam dentro de `Public/MuImport/` e `Private/`, e os testes, em `Tests/`. A árvore está no [plano](plan.md#a-organização-do-muimport).
6. **As travas.** A fatia muda duas:
   - **`scripts/checks/`:** as checagens `architecture`, `terms`, `cpp-rules` e `structure` passam a conhecer `Games/<Jogo>/Tools/` (TD-0041). A `architecture` também passa a conhecer os donos das bibliotecas novas. A `docs` procura as etiquetas dos critérios também nos testes em Python e em CMake (P-0024). O resto de `Games/` continua com as regras de hoje. Sem isso, as checagens recusariam o importador só por ele citar os formatos originais, e ninguém impediria o jogo de depender dele;
   - **`vcpkg.json`:** as três bibliotecas.
7. **Os arquivos reais.** Só o `muimport` os lê, e só `.bmd`, `.OZJ` e `.OZT`. O caminho da sua pasta entra na linha de comando e nunca no repositório. Dos outros arquivos, o `muimport` só olha o nome, o tamanho e a data, sem abrir nenhum. Isso serve para contar cada extensão e para provar que a instalação não mudou. O cache fica em `cache/mu/`, dentro da pasta do Nexum, que o `.gitignore` já deixa fora do Git.
8. **Duas ferramentas oficiais da Khronos, baixadas uma vez.** A Khronos cria os formatos glTF e KTX2. Quero baixar, do GitHub dela, o `ktx` (KTX-Software 4.4.2) e o glTF Validator (2.0.0-dev.3.10), para conferir alguns arquivos gerados.
   - O glTF Validator só tem versões marcadas como pré-lançamento.
   - As duas ficam numa pasta temporária, fora do projeto, e rodam só no seu computador, sem enviar os arquivos para nenhum site.
   - Ainda não sei o tamanho dos downloads nem se o `ktx` vem como instalador. Antes de baixar, confiro as licenças e digo os tamanhos. Se for preciso instalar algo, eu paro e pergunto.
   - Se você disser não, o report diz que essa conferência não foi feita.
9. **A P-0004 e o TD-0019 passam para a primeira fatia do M1 que desenhar modelos.** A P-0004 estava marcada para a primeira fatia do M1, mas esta não desenha nada. O TD-0019 continua com o destino M1.
10. **Três pendências com o prazo vencido ou sem prazo:**
    - **O TD-0025** (o `revisor` e o `auditor` podem escrever fora das travas): o prazo era a retrospectiva da parte 1 do M2 ou o próximo `/consolidar`, o que viesse primeiro. Os dois já passaram. Recomendo decidir no próximo `/consolidar` completo.
    - **O item 8 da P-0014** (conferir se o report e o plano repetem informações): o prazo era o próximo `/consolidar`, mas os de 2026-12-01 não fizeram a auditoria geral. Recomendo o mesmo destino.
    - **O formato do pacote de assets** que o dev entrega com o jogo (P-0026 e [ADR 0041](../../docs/adr/0041-assets-por-conta-do-dev.md)): está sem marco. Recomendo decidir no ponto de decisão depois do M7 e, de qualquer forma, antes de qualquer distribuição.

## Escopo

- **As checagens** ([TD-0041](../../docs/TECH_DEBT.md)), antes do código do importador, com os dois trechos antigos que o item cita.
- **As três correções:** P-0021, P-0023 e P-0024.
- **Peças da engine, sem nada do MU:**
  - `Engine/Core`: a matemática (GLM), o SHA-256 e a leitura e a escrita de bytes com limites;
  - `Engine/Platform`: gravar um PNG na memória;
  - `Engine/Assets` (módulo novo): os três formatos do cache, com a escrita e a leitura.
- **O módulo MU:** as marcas dos materiais (`Mu/Assets`), que o `muimport` grava e o visualizador vai usar.
- **O `muimport`** (`Games/MuOnline/Tools/MuImport`), só no build de desenvolvimento, com três comandos:
  - `check` lê e confere tudo, sem gravar nada;
  - `import` converte para o cache;
  - `export` gera o glTF de um modelo do cache.
- **Fuzzing:** um alvo para cada leitor novo.
- **Documentação:** os ADRs 0044 e 0045, a ARCHITECTURE, as páginas dos módulos, o guia de desenvolvimento, o THIRD_PARTY, o glossário e os itens provisórios.

## Fora do escopo

- **Outras fatias do M1:**
  - desenhar os modelos, o visualizador, o modo de autoria e a tela de carregamento (P-0010);
  - o VFS, a carga em segundo plano e os workers (`Engine/Jobs`);
  - as alturas (`.ozb`) e o relatório das tabelas e dos áudios;
  - as velocidades e os modos de fim das animações, que não estão no `.bmd` ([ADR 0037](../../docs/adr/0037-dados-do-jogo-e-animacoes.md)), e a escolha dos 20 monstros;
  - escolher sozinho a textura de cada modelo. Ela pode depender do slot, do mapa e da fase do servidor. O modelo guarda só o nome da textura. No glTF, você escolhe as pastas onde procurar.
- **A compressão BCn e os mipmaps:** M3 (decisão 4).
- **O caminho inverso, do glTF para o modelo da engine:** M15.
- **O `.att`:** parte 2 do M2. Os outros arquivos de mapa ficam para o M3.

## Critérios de aceitação

- CA-01: As checagens conhecem `Games/<Jogo>/Tools/`, e só essa pasta exata. `Games/MuOnline/Private/Tools/`, por exemplo, continua com as regras do jogo. Os testes das checagens cobrem cada caso aceito e cada recusa:
  - **`terms`:** aceita os nomes dos formatos originais nas ferramentas do jogo e continua a recusá-los no resto de `Games/`, na Engine e no Kit;
  - **`cpp-rules`:** aceita exceções e relógios do sistema nas ferramentas do jogo;
  - **`architecture`:** recusa, nos `#include` e nos alvos do CMake, que a Engine, o Kit ou o código do jogo dependam de uma ferramenta, que `Tools/` dependa da ferramenta de um jogo, e que um jogo, ou uma ferramenta dele, dependa de outro jogo ou das ferramentas dele. A GLM só aparece no cabeçalho de matemática e na parte privada do Core. A `libjpeg-turbo` e a `cgltf` só aparecem no `MuImport`, e a `cgltf`, só nos testes dele;
  - **`structure`:** confere o formato de cada ferramenta de jogo e recusa uma ferramenta, das duas pastas, que o `CMakeLists.txt` principal junte ao build fora do bloco `if(NEXUM_AUTHORING)`.
- CA-02: Quando uma semente de fuzzing falha, o teste termina com erro em até 30 segundos, com a falha escrita no terminal e sem abrir janela, inclusive no Windows (P-0021). Um teste com uma semente que falha de propósito prova isso nos 3 sistemas.
- CA-03: Cada teste de recusa das fatias 0 e 1 em que a função devolve um motivo confere o motivo exato, inclusive os 8 da P-0023. O report lista todos os testes revistos, com o que mudou em cada um. Onde há risco real de o teste passar pelo motivo errado, a conferência é desligada de propósito, o teste falha, e o commit registra o resultado. É uma verificação manual, e nenhum teste é removido nem enfraquecido.
- CA-04: A checagem `docs` encontra a etiqueta `[NNNN-CA-xx]` também nos testes `.py` e `.cmake` de `tests/`, `Tests/` e `scripts/checks/tests/` (P-0024). No `.py`, ela precisa abrir a docstring do teste. No `.cmake`, precisa estar num comentário só dela. Uma etiqueta dentro de um texto de exemplo não vale. Cada caso tem um teste, com a sabotagem.
- CA-05: O leitor de modelos abre as versões `0x0A` e `0x0C` do modelo sintético da central, com os mesmos SHA-256, offsets e valores. Ele recusa, com o motivo exato:
  - um arquivo cortado em qualquer bloco, um tamanho cifrado inválido e uma versão desconhecida;
  - a versão `0x0E`, com uma mensagem própria (decisão 1);
  - contagens negativas ou acima dos limites da spec, inclusive quando o produto pelo tamanho passa dos bytes que restam. Nada é reservado antes dessa conferência;
  - um triângulo que não tenha 3 cantos ou que tenha um índice fora dos limites;
  - um pai inválido ou um ciclo entre os ossos;
  - um índice de textura que não seja o de uma malha do arquivo;
  - um vértice, uma normal ou um UV com um número que seja infinito ou não seja um número (NaN).

  Um `.bmd` que não começa com `BMD` conta como "não é modelo", e não como falha.
- CA-06: Os casos incomuns seguem a spec da central, cada um com um teste:
  - **com aviso:** triângulos degenerados com um osso inválido, que são descartados; o índice de textura diferente do da malha; pais depois dos filhos; bytes que sobram no fim; um número infinito ou NaN na posição ou na rotação de uma chave, trocado pelo da chave anterior (na chave 0, pelo da primeira chave seguinte em que ele é finito, ou por 0); um número de chave acima de 1.000.000 ou abaixo de −1.000.000, que fica como está (decidido na T27, com o "sim" do dono);
  - **sem aviso:** várias raízes, ossos vazios (*dummy*) e pais vazios, com os índices mantidos; malhas sem triângulos, que continuam na lista; nomes sem o zero no fim.

  Um triângulo com um osso inválido e **sem** vértice repetido é recusado.
- CA-07: A conversão para o modelo da engine:
  - guarda os dois ossos de cada vértice, o U e o V sem mudança e os cantos na ordem 0, 1, 2. Cada combinação de vértice, normal e UV vira um vértice só, na ordem em que aparece;
  - guarda as posições, os quaternions na ordem `Rz × Ry × Rx` e os ângulos de Euler de cada chave, e mantém as ações sem chaves na lista;
  - guarda a trava da raiz e ignora `Positions`;
  - transforma as letras do nome da textura em marcas do material, com os exemplos da central e a exceção `mu_rgb_lights.jpg`. O prefixo `hid` tem uma marca própria;
  - guarda sem perda um nome com bytes fora do ASCII: cada um desses bytes vira `%XX`, um `%` do próprio nome vira `%25`, e o relatório avisa.

  A pose dos três ossos da central sai certa, com tolerância de 0,0001, inclusive a normal num osso diferente do vértice. Os testes mostram que os cinco erros de pose e os três erros de normal que a central lista dão valores diferentes dos certos.
- CA-08: O modelo da engine (`.nxmodel`) versão 1 segue o formato do plano. Um teste fixa os bytes de um modelo pequeno, iguais nos 3 sistemas, e o escreve e lê de novo. A leitura confere tudo antes de devolver o modelo, recusa cada caso inválido da lista do plano com o motivo exato e nunca reserva memória para mais dados do que os bytes que restam podem conter. O `Engine/Assets` não tem nenhum nome do MU nem dos formatos originais.
- CA-09: Os leitores de textura seguem a spec da central:
  - **`.OZJ`:** pulam os 24 bytes, abrem o JPEG e põem alfa 255. O prefixo não importa, como mostram os dois vetores da central. O tamanho vem do cabeçalho e é conferido antes de reservar a memória da imagem. Um erro ou um aviso do decodificador, ou um JPEG em CMYK ou YCCK, conta como falha;
  - **`.OZT`:** dão os pixels e as quatro amostras de U e V do vetor da central. São recusados os arquivos que não tenham 32 bits por pixel, com tamanho inválido ou cortados. Um arquivo com identificação, paleta, outro tipo ou outra origem também é recusado, porque lê-lo como o original poderia dar uma imagem errada;
  - **o aumento até potência de 2 e o marcador `MUX`:** dão os resultados dos 7 exemplos da central. A imagem fica no canto superior esquerdo, com bordas pretas no `.OZJ` e transparentes no `.OZT`;
  - **o recorte por transparência:** liga com um alfa de 0 a 63 e não liga só com alfas a partir de 64. As bordas não contam.
- CA-10: A textura da engine é um KTX2 com RGBA de 8 bits e um nível. Os dados próprios têm o tamanho da imagem original, o tamanho lógico, se a textura tem canal alfa, se liga o recorte, a versão da conversão e o SHA-256 da fonte. Um teste fixa os bytes de uma textura pequena e a escreve e lê de novo. A leitura recusa, com o motivo exato, tudo o que estiver fora desse subconjunto. Com a decisão 8 aprovada, o `ktx validate` aprova as amostras. Essa conferência é uma verificação manual.
- CA-11: O `muimport import` grava o cache e o índice e segue estas regras:
  - **repetível:** a mesma entrada, com a mesma versão do programa, dá os mesmos arquivos, byte a byte, inclusive o índice e o relatório;
  - **incremental:** a segunda importação não regrava nenhuma textura nem modelo. Depois que um arquivo muda, só ele é refeito. Um arquivo do cache que sumiu ou mudou de tamanho também é refeito. Quando muda a versão da conversão, tudo é refeito. O resultado de um arquivo de origem que saiu, ou passou a ser recusado, é apagado do cache;
  - **seguro:** a instalação nunca muda, e o programa recusa um cache dentro dela ou acima dela. No começo e no fim, o `import` compara a lista, os tamanhos e as datas dos arquivos da instalação, sem abrir nenhum para isso. Ele só apaga arquivos que o índice aponta e que ficam mesmo dentro do cache, inclusive depois de resolver os links de pasta. O índice é gravado por último, então uma importação interrompida é refeita na próxima vez;
  - **nomes:** dois arquivos que dariam o mesmo nome no cache são recusados, com os dois caminhos.

  O `muimport check` faz as mesmas conferências, mostra o tamanho que o cache teria e não grava nada.
- CA-12: O relatório aparece no terminal, resumido, e o `import` grava a versão completa em `import-report.txt`, no cache. Ele mostra quantos arquivos foram convertidos, reaproveitados, não eram modelos, foram recusados como no original ou falharam. Cada recusa, falha e aviso traz o arquivo e o motivo, inclusive os dos arquivos reaproveitados. O relatório completo traz também as contagens da medição do CA-15 e quantos arquivos não foram abertos, por extensão. O programa termina com:
  - **0:** o comando terminou, e nenhum arquivo falhou;
  - **1:** algum arquivo falhou, inclusive um modelo `0x0E`, o comando não terminou, ou a instalação mudou durante a importação;
  - **2:** a linha de comando está errada.

  Contam como "recusado como no original" os casos que, segundo a central, o MuMain também recusa: o `.OZJ` sem um JPEG depois dos 24 bytes, a imagem acima do limite e o `.OZT` que não tem 32 bits por pixel. Qualquer outra recusa conta como falha, como um arquivo cortado ou dois arquivos com o mesmo nome no cache.
- CA-13: O `muimport export` gera um `.glb` (glTF 2.0 num arquivo só) a partir do modelo do cache. Um teste lê o arquivo com a `cgltf`, que o valida, e confere:
  - **a pose:** a hierarquia dos ossos, as chaves e as posições dos três vértices da central em coordenadas glTF, com tolerância de 0,0001;
  - **a normal:** com ossos diferentes, ela fica exata na pose de referência, que é a primeira chave da primeira ação com chaves. Quando o giro entre os dois ossos muda mais de 0,1° em alguma chave, o `import` e o `export` avisam que a normal é aproximada e dizem quantos cantos isso afeta;
  - **as malhas:** U, V e a ordem dos cantos, com a frente do triângulo sintético no lado certo;
  - **as texturas:** vão dentro do arquivo, como PNG. Elas são procuradas pelo nome só nas pastas pedidas com `--textures`, na ordem pedida. Sem a opção, ou sem achar a textura, o material vai sem imagem, e o terminal avisa.

  As malhas escondidas pelo prefixo `hid` ficam de fora, e o terminal diz quantas são. As animações usam 10 chaves por segundo. Essa velocidade serve só para conferir o modelo, e o terminal avisa que ela **não** é a do jogo.
- CA-14: Cada leitor novo tem um alvo de fuzzing: o modelo original, as duas texturas originais e os três formatos do cache. O alvo do modelo também converte cada entrada válida, grava e lê o resultado de novo, que tem de ficar igual. As sementes, todas de conteúdo próprio, rodam nos 3 sistemas. A CI roda cada alvo por 60 segundos no Linux com Clang, sem nenhuma falha.
- CA-15: No seu computador, com a pasta liberada, uma verificação manual registrada no report confere:
  - **os resultados:** o `check` e o `import` terminam com 0. São 5.179 modelos convertidos e 156 `.bmd` que não são modelos. Dos `.OZJ`, 5.828 são convertidos e 12 são recusados como no original (8 sem JPEG e 4 grandes demais). Dos `.OZT`, 1.819 são convertidos e 1 é recusado (24 bits);
  - **as medições da central:** 1.096 modelos `0x0A` e 4.083 `0x0C`; 9.225 malhas, 147 delas com o prefixo `hid`; 1.736.575 triângulos, 64 deles descartados; 175.563 cantos, de 428 modelos, com ossos diferentes; e 11.415 cantos, de 124 modelos, com a normal aproximada. Também são comparadas as marcas de material, as várias raízes, os ossos e pais vazios, os pais depois dos filhos e os bytes que sobram;
  - **a repetição:** a segunda importação não regrava nenhuma textura nem modelo, dois caches feitos do zero ficam iguais byte a byte, e a instalação não muda (a lista, os tamanhos e as datas dos arquivos, e os SHA-256 dos que foram lidos);
  - **o tamanho e o tempo:** o tamanho do cache e o tempo de cada comando.

  Uma diferença nos resultados ou nas medições é investigada e explicada no report. Se a explicação depender de como o original funciona, a fatia para nesse ponto, e a pergunta vai para a central. O report não traz o caminho da pasta, e nada dos arquivos reais entra no repositório.
- CA-16: No Blender, três modelos exportados abrem sem erro: um monstro animado, um objeto de mapa e um item. Eles aparecem inteiros, em pé e com as texturas no lugar, e a animação do monstro toca. Com a decisão 8 aprovada, o glTF Validator não acha erros nesses três arquivos nem no modelo sintético. É uma verificação manual sua e minha, registrada no report.
- CA-17: Estes documentos ficam atualizados, e uma verificação manual no fechamento confere cada um:
  - os ADRs 0044 e 0045, com as linhas deles no [índice dos ADRs](../../docs/adr/README.md);
  - a [ARCHITECTURE](../../docs/ARCHITECTURE.md), com as ferramentas de cada jogo nas garantias das invariantes, e a [CONVENTIONS](../../docs/CONVENTIONS.md);
  - as páginas novas `assets`, com os três formatos byte a byte, `mu-assets` e `muimport`, e as páginas `core` e `platform`;
  - o guia de desenvolvimento, o [THIRD_PARTY](../../docs/THIRD_PARTY.md) e o [glossário](../../docs/GLOSSARY.md);
  - o [TECH_DEBT](../../docs/TECH_DEBT.md), sem o TD-0041 e com os itens provisórios novos, cada um com destino;
  - as [propostas](../../docs/PROPOSALS.md), com o resultado da P-0021, da P-0023 e da P-0024 e, se aprovados, os destinos novos das decisões 9 e 10.

## Paridade

A fatia não mede um nível novo. Ela prepara o **P2 (visual clássico)**: a leitura dos modelos e das texturas é conferida contra os exemplos e as medições da central (CA-05 a CA-07, CA-09 e CA-15). Ainda não há comparação com imagens do original, que começa no M3. As cores do JPEG não têm vetor na central, porque cada decodificador pode dar uma cor um pouco diferente. Essa diferença também será medida a partir do M3.

## Prova visual

Não se aplica: a janela do `MuClient` continua com o cartão de teste da fatia 0, e a prova visual dele continua valendo. Os modelos são conferidos no Blender (CA-16). As imagens desse teste ficam fora do repositório público.

## Como o dono testa

No Windows, com um terminal do PowerShell aberto na pasta do Nexum. Nos passos 2 a 4, troque `CAMINHO_DA_PASTA` pelo caminho da pasta `Data` que você liberou. Mantenha as aspas e não ponha esse caminho em nenhum arquivo do projeto. Você também precisa do [Blender](https://www.blender.org/download/), que é gratuito.

1. Compile o build de desenvolvimento. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Confira os arquivos sem gravar nada. Pode levar alguns minutos, e o report vai trazer o tempo medido. No fim aparecem as contagens do CA-15 e o tamanho que o cache teria:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe check --data "CAMINHO_DA_PASTA"
   ```

3. Importe. No fim aparece o mesmo resumo, e o relatório completo fica em `cache\mu\import-report.txt`:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
   ```

4. Rode o comando do passo 3 de novo. Agora, nenhuma textura nem modelo é convertido, porque nada mudou. Confira com o comando abaixo que o programa terminou bem. O número que aparece é 0:

   ```powershell
   $LASTEXITCODE
   ```

5. Exporte um monstro e um objeto de mapa. O report vai trazer o comando do item, com um modelo escolhido depois da importação:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe export --cache cache\mu --model monster/monster97 --textures monster --out build\monstro.glb
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe export --cache cache\mu --model object1/tree01 --textures object1 --out build\arvore.glb
   ```

6. No Blender, apague o cubo inicial. Depois, use **File > Import > glTF 2.0 (.glb/.gltf)** e escolha `build\monstro.glb`. Com o mouse sobre a cena, aperte `Home` para ver o modelo inteiro. Para ver as texturas, escolha **Material Preview** no canto superior direito da cena. Aperte a barra de espaço para tocar a animação.
7. Confira se o modelo está inteiro, em pé e com as texturas no lugar. Compare com o que você lembra do jogo e me conte qualquer parte espelhada, torta ou trocada. A velocidade da animação não é a do jogo. Repita com os outros modelos.
8. Teste uma pasta errada. O `muimport` recusa gravar o cache dentro da pasta de origem, e o `$LASTEXITCODE` dá 2. Este teste usa a pasta `docs` do Nexum no lugar da instalação:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data docs --cache docs\cache
   ```

9. No PR, confira que os 10 checks estão verdes e leia o "Resumo de segurança do PR". Ele deve listar só as travas da decisão 6 e o ROADMAP, e nenhum teste removido.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela. Basta contar o que viu. Se quiser, apague a pasta `cache\mu` no fim. Para usá-la de novo, é só importar outra vez.
