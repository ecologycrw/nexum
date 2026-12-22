---
id: 0007
titulo: O fim do M1, com as alturas, as tabelas, os áudios e 1 hora de fuzzing
status: em-andamento
aprovada-em: 2026-12-20
marco: M1
---

# Fatia 7: O fim do M1, com as alturas, as tabelas, os áudios e 1 hora de fuzzing

## Resumo para o dono

No fim desta fatia, o `muimport` faz tudo o que o M1 pede da sua instalação do jogo. Ele passa a converter as alturas dos 48 mapas para o cache, num formato novo da engine. Ele também confere as tabelas de dados do jogo contra os perfis que a central descreveu (o tamanho, as quantidades e o checksum de cada uma) e identifica cada som e cada música pelo conteúdo, sem converter nem copiar nada deles ([ADR 0042](../../docs/adr/0042-conversao-offline-pelo-dev.md)). O relatório da importação ganha três partes novas: as alturas, as tabelas e os áudios.

Depois, cada leitor de dados de fora do M1 passa 1 hora sendo alimentado com dados estragados (o fuzzing), sem nenhuma falha ([TD-0044](../../docs/TECH_DEBT.md)). Com isso, o M1 fecha. A fatia traz também as duas tarefas da retrospectiva da fatia 6: a checagem da etiqueta de cada critério ([P-0050](../../docs/PROPOSALS.md)) e os testes de memória com a placa também com o Direct3D 12 no Windows ([P-0051](../../docs/PROPOSALS.md)). A tela não muda: o visualizador continua igual.

## Decisões desta fatia

Estes pontos pedem o seu "sim" junto com a spec. Cada um traz a opção recomendada. O dono aprovou a spec em 2026-12-20, com as 8 decisões recomendadas: "Aprovo a spec da fatia 7, com a opção A do fuzzing".

1. **Um formato novo no cache, a grade de alturas, e dois valores novos no índice.** Vira o ADR 0052, porque muda os formatos da engine:
   - **A grade de alturas (`.nxheight`), versão 1,** no `Engine/Assets`, sem nada do MU: o mesmo tipo de cabeçalho do modelo (a marca, as versões e o SHA-256 da fonte), as colunas, as linhas e uma altura em número decimal por célula. O byte a byte está no [plano](plan.md#a-grade-de-alturas-nxheight-versão-1). As regras do MU (de onde vêm as alturas, o modo de cada pasta e o fator) ficam no `muimport`. Cada arquivo de altura vira um arquivo no cache, e o mapa inteiro do M3 vai apontar para ele. A outra opção, um formato de "mapa" inteiro já agora, não é recomendada: o M3 ainda não sabe o que mais o mapa vai guardar.
   - **O índice do cache (`cache.nxindex`)** ganha a situação "conferido" (o arquivo foi lido e conferido, e nada foi gravado no cache), para as tabelas e os áudios, e o resultado "altura". A disposição dos bytes não muda, então a versão do formato continua 1, e um cache feito antes desta fatia continua sendo lido.
   - **A versão da conversão sobe para 2.** Hoje as tabelas aparecem como "não é modelo". Com a versão nova, a primeira importação depois desta fatia refaz tudo uma vez, inclusive os modelos e as texturas, que ficam iguais. Leva alguns minutos, como na fatia 3.
2. **A sua pasta de arquivos reais passa a ser lida um pouco mais.** Hoje o `muimport` abre só `.bmd`, `.OZJ` e `.OZT`. Nesta fatia, ele passa a abrir também:
   - os 48 `TerrainHeight.OZB` (as alturas), que são convertidos para o cache;
   - as tabelas, que também são `.bmd`, e o `World74/CWScript74.cws` (o caminho da câmera do login), só para conferir;
   - os `.wav`, `.mp3` e `.ogg`, que na sua pasta ficam só em `Sound` e `Music`: ele lê o cabeçalho de cada um e calcula o SHA-256, sem tocar, decodificar nem copiar nada.

   Os arquivos de texto da pasta (`.txt`, `.json`, `.ini` e os outros) continuam fechados e só são contados por extensão, como hoje. Isso inclui a tabela antiga `NpcName_<L>.txt` e os textos da loja. O teste dos arquivos reais, que só roda no seu computador, guarda no código os números que a central mediu (contagens, checksums e os SHA-256 das tabelas e das duas pastas de áudio). Nada do conteúdo dos arquivos entra no repositório, nem o caminho da pasta.
3. **As tabelas: o tamanho, as quantidades e o checksum, sem os textos (recomendado).**
   - A lacuna da Parte VIII da spec de referência sobre a codificação dos textos precisa de uma instalação original identificada. A sua pasta tem as mesmas contagens da cópia que a central já mediu, então contar os textos fora do UTF-8 só repetiria os números dela. A contagem entra quando cada tabela for convertida, nas etapas da D-08, e vira um item provisório.
   - Uma tabela diferente do perfil é um **aviso** no relatório, e não uma falha. As tabelas ainda não são convertidas, e uma instalação diferente não deve impedir a importação dos modelos. Quando uma tabela for convertida, um checksum errado passa a ser falha, como a central recomenda.
   - A outra opção é contar já os textos fora do UTF-8 de cada tabela. Custa umas duas tarefas a mais, com os campos de texto de cada tabela, e não responde à lacuna.
4. **Onde roda a hora de fuzzing de cada alvo.** São 13 alvos: os 9 das fatias 3 a 6 e os 4 desta.
   - **A (recomendada e escolhida pelo dono): na nuvem do GitHub,** num fluxo novo da CI. Ele só roda quando um arquivo do repositório (`tests/fuzz/one-hour.txt`) muda, e esse arquivo diz quais alvos rodar. Um computador do GitHub compila os alvos uma vez, e outros 13 rodam um alvo cada, ao mesmo tempo. Leva cerca de 1 hora e meia, sem ocupar o seu computador, e não custa nada num repositório público. A prova fica no GitHub, com o link no report. O mesmo fluxo serve depois ao M2 (a hora dos alvos da rede, [TD-0026](../../docs/TECH_DEBT.md)) e à rodada de toda noite que a spec de referência pede. Muda a trava `.github/`.
   - **B: no seu computador,** num contêiner Docker do Linux, com 6 dos 12 núcleos. Leva cerca de 3 horas, com metade do computador ocupada, e pede downloads (a imagem do Linux, o compilador e as bibliotecas). Não muda `.github/`, mas a prova fica só no report.
5. **As travas.** Cada mudança é explicada na tarefa, antes da edição:
   - **`scripts/checks/`:** a checagem da P-0050 na `docs`;
   - **`.github/`:** o fluxo da hora de fuzzing, pela opção A da decisão 4.
6. **O [TD-0021](../../docs/TECH_DEBT.md) vai para o M6 (recomendado).** O item diz que um handle de textura não sabe de qual depósito veio, e ele só importa quando houver dois depósitos de texturas numa tela. Hoje há um só, e o ImGui usa o mesmo. Esta fatia não cria outro. O candidato mais provável a criar um segundo é a interface do M6, com o RmlUi. A outra opção é fazer já a conferência no build de desenvolvimento, uma tarefa a mais, para um caso que ainda não existe.
7. **Nenhuma biblioteca nova e nenhuma mudança no contrato de rede.** A leitura dos áudios é só dos cabeçalhos, escrita pelo Nexum a partir das normas públicas de cada formato.
8. **As pendências com destino nesta fatia ou perto dela:**
   - **entram:** o TD-0044, que sai (a hora de fuzzing); a [P-0050](../../docs/PROPOSALS.md) e a [P-0051](../../docs/PROPOSALS.md), as duas tarefas da retrospectiva da fatia 6; e o TD-0021 (decisão 6);
   - **já valem nesta fatia, sem tarefa:** a [P-0049](../../docs/PROPOSALS.md) (o `/fechar` deixa o PR em rascunho, e só a `/retrospectiva` o tira) e a P-0052 (o comentário diz só o que o código faz);
   - **não são acionadas:** a [P-0053](../../docs/PROPOSALS.md) (o visualizador não muda) e a [P-0037](../../docs/PROPOSALS.md) (nenhuma área nova nasce no módulo MU nem no Kit; as áreas novas ficam dentro do `muimport`, que é uma ferramenta);
   - **mudam de destino na retrospectiva:** o [TD-0009](../../docs/TECH_DEBT.md) (a conta de máquina), cujo destino é sempre o próximo marco, passa para o M2;
   - **continuam abertas:** as outras propostas, cada uma com o seu momento.

## Escopo

- **A checagem da P-0050** (trava `scripts/checks/`), primeiro.
- **A segunda rodada dos testes de memória com a placa** no Windows, com o Vulkan escondido (P-0051).
- **Peças da engine, sem nada do MU:** a grade de alturas e os dois valores novos do índice, no `Engine/Assets`.
- **O módulo MU:** o nome da grade de alturas no cache, em `Mu/Assets`, para o `muimport` e o jogo usarem o mesmo.
- **O `muimport`:**
  - lê os `TerrainHeight.OZB` (8 e 24 bits) e os converte para o cache;
  - reconhece cada tabela pelo caminho e confere o tamanho, as quantidades e o checksum dela;
  - identifica cada áudio pelo conteúdo, com o tipo, os canais e a taxa;
  - mostra tudo no relatório e no resumo do terminal.
- **Fuzzing:** um alvo para cada leitor novo, e a hora de cada um dos 13 alvos do M1.
- **O teste dos arquivos reais,** que confere as alturas, as tabelas e os áudios contra as medições da central e só roda no seu computador.
- **Documentação:** o ADR 0052, a ARCHITECTURE, as páginas `assets`, `muimport` e `mu-assets`, o guia de desenvolvimento, a CONVENTIONS e os itens provisórios.

## Fora do escopo

- **Converter as tabelas:** cada uma é convertida quando um recurso precisar dela, nas etapas da D-08 da spec de referência. Contar os textos fora do UTF-8 e marcar os campos que um nome longo estraga vêm junto (decisão 3).
- **Copiar, decodificar, testar até o fim ou tocar os áudios:** M7 ([ADR 0042](../../docs/adr/0042-conversao-offline-pelo-dev.md)).
- **Usar as alturas:** a altura num ponto qualquer, a altura especial que vem do `.att` e o desenho do chão chegam com a parte 2 do M2 (o `.att`) e com o M3 (o mundo em 3D).
- **Os outros arquivos de mapa:** o `.att` na parte 2 do M2; o `.map`, o `.obj`, a luz do chão e o minimapa no M3 e no M6.
- **A tabela `MapCharacters.bmd`:** a central não sabe o caminho, os campos nem o checksum dela. Ela aparece como um `.bmd` sem perfil.
- **A hora de fuzzing dos alvos da rede:** M2 ([TD-0026](../../docs/TECH_DEBT.md)). **A rodada de toda noite:** um item provisório, também no M2.
- **O visualizador:** não muda.

## Critérios de aceitação

- CA-01: A checagem `docs` recusa, no plano de uma fatia concluída a partir da fatia 7, a etiqueta de um critério num teste que a linha desse critério no quadro "Testes" não cita (P-0050). A recusa diz o plano, o critério, o arquivo do teste e o programa. O programa de cada teste em C++ vem do `CMakeLists.txt` da pasta dele (`nexum_add_tests(` ou `nexum_add_fuzz_target(`, que vale pelo nome do alvo). Um teste em Python vale pelo caminho do arquivo. Uma etiqueta num comentário de CMake vale pelo nome do teste declarado logo depois dela. Um arquivo com a etiqueta cujo programa a checagem não consegue achar é recusado, com o motivo. As fatias 0 a 6 ficam de fora. Os testes da checagem cobrem cada caso, com a sabotagem.
- CA-02: No Windows, os três programas de teste de memória que usam a placa (`nexum_render_allocation_tests`, `nexum_authoring_allocation_tests` e `muonline_frame_allocation_tests`) rodam no CTest uma segunda vez, com o Vulkan escondido. Nessa rodada, cada programa confere que o dispositivo abriu mesmo no Direct3D 12 e falha, com o motivo, se não abriu. O `verify` roda as duas. A sabotagem é rodar a segunda vez sem esconder o Vulkan: o teste falha dizendo que abriu no Vulkan (P-0051).
- CA-03: A grade de alturas da engine (`.nxheight`), versão 1, segue o formato do plano:
  - um teste fixa os bytes de uma grade pequena, iguais nos 3 sistemas e conferidos por uma conta à parte em Python, e a escreve e lê de novo;
  - a leitura recusa, com o motivo exato, cada caso da lista do plano, sem pedir memória para mais dados do que os bytes que restam podem conter;
  - o cabeçalho, lido sozinho, dá a versão da conversão e o SHA-256 da fonte, para a importação seguinte reaproveitar o resultado;
  - o `Engine/Assets` continua sem nenhum nome do MU nem dos formatos originais.
- CA-04: O índice do cache aceita a situação "conferido", sem resultado, e o resultado "altura", com as regras de antes para o resto. O índice de 5 entradas que o teste de hoje fixa continua sendo lido igual, byte a byte. O visualizador continua listando só os modelos.
- CA-05: A leitura do `TerrainHeight.OZB` segue a spec da central:
  - **os vetores:** os dois arquivos sintéticos da central (com os mesmos SHA-256) dão as 8 alturas dos exemplos dela, no modo de 8 bits (× 1,5 e, no mapa 55, × 3,0) e no de 24 bits (o valor menos 500). A primeira linha do arquivo é a de y = 0, sem inverter;
  - **o modo vem da pasta, nunca do cabeçalho:** `World43`, `World64` e `World67` são de 24 bits, `World56` (o mapa 55) usa × 3,0, e as outras pastas `World{N}` são de 8 bits, com × 1,5, sem diferenciar maiúsculas. Só o `World{N}/TerrainHeight.OZB` logo abaixo da pasta de dados é aberto;
  - **as recusas, com o motivo:** o arquivo menor que o tamanho do modo dele, inclusive no de 24 bits, que o original não confere;
  - **os avisos:** os bytes que sobram no fim, o cabeçalho que não é o de um BMP do modo escolhido, e a grade com um valor só.
- CA-06: O `import` grava cada altura no cache, em `heights/world{n}/terrainheight.nxheight`. No índice, a entrada fica "convertido", com o resultado "altura". O `check` confere tudo sem gravar e soma as alturas ao tamanho que o cache teria. A segunda importação não regrava nenhuma altura, e a mudança da versão da conversão para 2 refaz tudo uma vez.
- CA-07: O `check` e o `import` reconhecem cada tabela pelo caminho, sem diferenciar maiúsculas, com os perfis da spec da central: as 21 tabelas que o jogo abre, o `World74/CWScript74.cws` e os 9 formatos antigos com caminho conhecido, com os idiomas `Eng`, `Por` e `Spn`. Para cada uma, eles conferem:
  - o tamanho;
  - as quantidades do cabeçalho, com as contas em 64 bits antes de qualquer memória;
  - o checksum, com a BUX e o checksum que dão os 5 vetores da central.

  Nada é convertido nem copiado. A tabela entra no índice como "conferido". Uma diferença do perfil é um aviso com o motivo, e não uma falha (decisão 3). No `Filter`, a chave do checksum, que a central achou testando todas as chaves e que não vem do código do jogo, só gera aviso. Um `.bmd` que não é modelo e não tem perfil continua contando como "não é modelo".
- CA-08: O relatório das tabelas mostra, por perfil e por idioma, o arquivo achado, o tamanho, o checksum gravado e o calculado, as quantidades e cada diferença. Ele também lista os perfis que faltam na instalação e os `.bmd` que não são modelos nem têm perfil.
- CA-09: Cada `.wav`, `.mp3` e `.ogg` é identificado pelo conteúdo, e não pela extensão:
  - **os tipos:** WAV PCM (com os bits por amostra), WAV ADPCM, outro WAV, MP3 (com a versão e a camada do MPEG, com ou sem a etiqueta ID3v2), Ogg Vorbis e outro Ogg;
  - **os números de cada um:** os canais e a taxa;
  - **os avisos, com o motivo:** um tipo desconhecido e um cabeçalho cortado.

  Nenhum áudio é decodificado, convertido nem copiado. Cada um entra no índice como "conferido". O relatório resume os áudios por tipo, canais e taxa, e dá o hash de cada pasta com áudios (`Sound` e `Music`), pela regra da spec dos sons da central.
- CA-10: Cada leitor novo tem um alvo de fuzzing, com sementes de conteúdo próprio que rodam como teste nos 3 sistemas: `muimport_ozb`, `muimport_tables`, `muimport_audio` e `nexum_assets_height_field`. O alvo das alturas também converte, grava e lê de novo cada entrada válida, que tem de voltar igual. A CI roda cada um por 60 segundos no Linux com Clang, sem falha, como os outros.
- CA-11: O programa `muimport_real_data_tests` confere a sua pasta liberada contra as medições da central. Ele só roda com a variável `NEXUM_REAL_DATA`; sem ela, como no `verify` e na CI, o CTest o conta como pulado, nunca como aprovado. Ele confere:
  - **as alturas:** as 48 convertidas sem falha, 45 de 8 bits e 3 de 24 bits, com a grade da `World11` toda em 285, a da `World19` toda em 0 e as da `World73` e da `World74` todas em 169,5, e os 6 avisos esperados (o valor único dessas quatro e o cabeçalho da `World11` e da `World19`);
  - **as tabelas:** 96 `.bmd` e o `World74/CWScript74.cws` iguais ao perfil, com os tamanhos, os checksums, as quantidades e os SHA-256 do achado da central, e 60 `.bmd` e o `World78/CWScript78.cws` sem perfil;
  - **os áudios:** os 911 efeitos e as 47 músicas, com os tipos, os canais e as taxas da central, e os dois hashes de pasta iguais aos dela.
- CA-12: No seu computador, com a pasta liberada, o `check` e o `import` terminam com 0. Os números do CA-15 da fatia 3 continuam iguais, e somam-se as 48 alturas, as tabelas conferidas e os 958 áudios identificados. A segunda importação não regrava nada, dois caches feitos do zero ficam iguais byte a byte, e a instalação não muda. É uma verificação manual minha, com a saída dos comandos copiada no report. Uma diferença é investigada e explicada no report. Se a explicação depender de como o original funciona, a fatia para nesse ponto, e a pergunta vai para a central.
- CA-13: Cada um dos 13 alvos de fuzzing do M1 roda 1 hora com o libFuzzer e os sanitizers, no build de fuzzing do Linux com Clang, sem nenhuma falha: `nexum_assets_model`, `nexum_assets_texture`, `nexum_assets_cache_index`, `nexum_assets_height_field`, `muimport_model`, `muimport_ozj`, `muimport_ozt`, `muimport_ozb`, `muimport_tables`, `muimport_audio`, `nexum_authoring_layout`, `nexum_core_json` e `muonline_characters_data`. O report traz o link da rodada e o tempo de cada alvo. Um alvo cujo leitor mudar depois da rodada roda a hora de novo. O TD-0044 sai do TECH_DEBT.
- CA-14: Estes documentos ficam atualizados, e uma verificação manual no fechamento confere cada um:
  - o ADR 0052, com a linha dele no [índice dos ADRs](../../docs/adr/README.md);
  - a [ARCHITECTURE](../../docs/ARCHITECTURE.md), com os alvos novos, e a [CONVENTIONS](../../docs/CONVENTIONS.md), com a segunda rodada de um teste de memória com a placa;
  - as páginas `assets` (a grade de alturas e os valores novos do índice, byte a byte), `muimport` e `mu-assets`;
  - o guia de desenvolvimento, com o teste dos arquivos reais e o pedido da hora de fuzzing;
  - o [TECH_DEBT](../../docs/TECH_DEBT.md), sem o TD-0044, com o TD-0021 no M6 e com os itens provisórios novos, cada um com destino;
  - as [propostas](../../docs/PROPOSALS.md), com o resultado da P-0050 e da P-0051.

## Paridade

A fatia não mede um nível novo. Ela prepara o **P2 (visual clássico)** do M3: as alturas convertidas são as que o original lê, conferidas pelos vetores da central e pelas medições dela nos arquivos reais (CA-05 e CA-11). As tabelas e os áudios só são conferidos e identificados, sem nada que o jogo use ainda.

## Prova visual

Não se aplica: a tela não muda. O visualizador continua com as cenas de prova da fatia 6, e o índice com os valores novos não muda o que ele mostra (CA-04).

## Como o dono testa

No Windows, com um terminal do PowerShell aberto na pasta do Nexum. Nos passos 2 e 5, troque `CAMINHO_DA_PASTA` pelo caminho da pasta `Data` que você liberou. Mantenha as aspas e não ponha esse caminho em nenhum arquivo do projeto.

1. Compile o build de desenvolvimento. No fim, aparece `OK  build`:

   ```powershell
   py scripts/dev.py build
   ```

2. Importe a sua pasta para o cache de sempre. Como a versão da conversão mudou, esta primeira vez refaz tudo e leva alguns minutos. No fim, o resumo mostra as alturas convertidas (48), as tabelas conferidas e os áudios identificados (958), sem nenhuma falha:

   ```powershell
   .\build\windows-dev\Games\MuOnline\Tools\MuImport\muimport.exe import --data "CAMINHO_DA_PASTA" --cache cache\mu
   ```

3. Confira que o programa terminou bem. O número que aparece é 0:

   ```powershell
   $LASTEXITCODE
   ```

4. Abra o relatório completo e procure as três partes novas:

   ```powershell
   notepad cache\mu\import-report.txt
   ```

   - **as alturas:** 48 arquivos, 45 de 8 bits e 3 de 24 bits, e os avisos da `World11`, da `World19`, da `World73` e da `World74`;
   - **as tabelas:** as 97 que têm perfil, cada uma com o tamanho, o checksum e "igual ao perfil", e a lista dos arquivos sem perfil;
   - **os áudios:** as contagens por tipo e os dois hashes de pasta. O da `Sound` começa com `8df41e3e` e o da `Music` com `0aae34a1`: são os da cópia que a central analisou.

5. Rode o comando do passo 2 de novo. Agora termina em segundos, sem converter nada, porque nada mudou, e o `$LASTEXITCODE` dá 0 de novo.
6. Abra o visualizador e escolha um monstro no painel Monstros, para ver que o cache novo continua abrindo. Feche com `Esc`:

   ```powershell
   .\build\windows-dev\Games\MuOnline\App\MuClient.exe --authoring --cache cache\mu
   ```

7. No PR, confira que os checks estão verdes, inclusive a rodada da hora de fuzzing, e leia o "Resumo de segurança do PR". Ele deve listar só as travas da decisão 5 e o ROADMAP, e nenhum teste removido. O PR fica em rascunho até a retrospectiva (P-0049): o merge só vem depois dela.

Você não precisa enviar nenhum arquivo do jogo nem captura de tela. Basta contar o que viu.
