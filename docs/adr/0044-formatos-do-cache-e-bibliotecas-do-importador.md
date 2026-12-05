---
id: 0044
titulo: Os três formatos do cache, o KTX2 sem a KTX-Software e as bibliotecas do importador
status: aceita
data: 2026-12-01
substitui:
substituida-por:
---

# ADR 0044: Os três formatos do cache, o KTX2 sem a KTX-Software e as bibliotecas do importador

## Contexto

A fatia 3 é a primeira a gravar o cache convertido. O [ADR 0042](0042-conversao-offline-pelo-dev.md), que segue a [D-08 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-08--assets-conversão-offline-para-formatos-próprios), já diz o que cada formato guarda, mas não diz como:

- **o modelo** é um binário próprio, versionado e em blocos, com malhas, esqueleto, clipes de animação e referências de material;
- **a textura** é um KTX2, com compressão BCn no desktop e mipmaps, e, nos modelos, com o aumento até potência de 2;
- **o cache** é indexado pelo hash do arquivo de entrada e pela versão do importador, para uma nova importação refazer só o que mudou.

A [IV.4](../referencia/especificacao-engine-propria-caminho-b.md#iv4-recursos-engineassets) pede que cada formato da engine tenha um cabeçalho com o tipo, a versão e o hash da fonte. O [Apêndice D](../referencia/especificacao-engine-propria-caminho-b.md#apêndice-d--dependências-e-licenças) prevê a KTX-Software para o KTX2, "libjpeg-turbo ou stb_image" para o JPEG e a `cgltf` para o glTF. O [ADR 0033](0033-dono-de-cada-biblioteca-externa.md) dá o dono de cada uma, e o [ADR 0043](0043-ferramentas-de-cada-jogo.md) põe o `MuImport` em `Games/MuOnline/Tools/`.

Duas coisas pedem uma escolha agora:

- **A compressão BCn perde qualidade,** e essa perda só se mede comparando imagens com o original, o que começa no M3 ([ADR 0028](0028-prova-visual-e-paridade.md)). Os mipmaps (cópias menores, para uso à distância) também dependem do desenho, que só chega com o M3.
- **O `muimport` lê arquivos que o Nexum não criou,** então cada biblioteca que os abre é uma porta de entrada para dados ruins (INV-12).

O dono aprovou esta decisão junto com a spec da [fatia 3](../../specs/0003-importador/spec.md) (decisões 2, 3 e 4), em 2026-12-01.

## Decisão

1. **Três formatos da engine,** escritos e lidos pelo `Engine/Assets`, que só depende do Core e não sabe o que é MU (INV-03). O byte a byte está no [plano da fatia 3](../../specs/0003-importador/plan.md#os-formatos-do-cache) e, a partir do fim dela, na página do módulo `assets`:
   - **o modelo (`.nxmodel`), versão 1:** um cabeçalho com a marca `NXMODEL`, a versão do formato, a versão da conversão e o SHA-256 da fonte, seguido de quatro blocos numa ordem fixa: o esqueleto (`SKEL`), os clipes (`CLIP`), os materiais (`MATL`) e as malhas (`MESH`). Cada vértice guarda o osso da posição **e** o osso da normal. O U, o V e a ordem dos cantos não mudam. Cada chave guarda a posição, o quaternion e os ângulos de Euler ([ADR 0038](0038-convencoes-mao-direita-e-euler.md)). O material guarda o nome da textura e 32 bits de marcas, que a engine só guarda: quem sabe o que cada marca significa é o módulo do jogo. A velocidade e o modo de fim das animações não ficam no modelo ([ADR 0037](0037-dados-do-jogo-e-animacoes.md));
   - **a textura (`.ktx2`):** um subconjunto do KTX 2.0, com RGBA de 8 bits, um nível só, sem supercompressão e com a transferência linear, porque o Classic usa as texturas como estão ([IV.9.2](../referencia/especificacao-engine-propria-caminho-b.md#iv92-espaços-de-cor)). Nos modelos, a imagem já vem aumentada até potência de 2. Uma chave própria, `NexumTexture`, guarda o tamanho da imagem original, o tamanho lógico, se a textura tem canal alfa, se liga o recorte por transparência, a versão da conversão e o SHA-256 da fonte;
   - **o índice (`cache.nxindex`), versão 1:** um cabeçalho com a marca `NXCACHE`, a versão e a versão da conversão, e uma entrada por arquivo de origem, na ordem dos bytes do caminho. Cada entrada traz o caminho, o tamanho e o SHA-256 da fonte, a situação (convertido, outro conteúdo, recusado por uma regra ou falhou), o resultado, as contagens e as mensagens. Assim, o relatório continua completo quando um arquivo não é refeito.
2. **As regras comuns aos três:** little-endian; `float` de 32 bits, sempre finito; textos em UTF-8, sem caracteres de controle; campos reservados em 0. Cada conteúdo tem uma só forma de ser gravado, então ler e gravar de novo um arquivo válido dá os mesmos bytes. A leitura recusa, com o motivo, tudo o que fugir do formato, inclusive bytes que sobram no fim, e confere cada contagem contra os bytes que restam antes de reservar memória (INV-12). Cada leitor tem um alvo de fuzzing.
3. **O cabeçalho da IV.4:** o modelo traz a marca, a versão e o hash da fonte no próprio cabeçalho. Na textura, o identificador do KTX2 dá o tipo, e a versão e o hash ficam na chave `NexumTexture`, porque o cabeçalho do KTX2 não tem campo livre. O índice tem marca e versão, e o hash fica em cada entrada, porque ele não vem de uma fonte só.
4. **Duas versões:** a do formato sobe quando a estrutura do arquivo muda, e a da conversão, quando a mesma fonte passa a dar outro resultado. Nos dois casos, o dev importa de novo.
5. **Nenhuma biblioteca para o KTX2.** O Nexum escreve e lê só o subconjunto do item 1, que é pequeno e conferido byte a byte. A KTX-Software não entra no M1. A linha dela no ADR 0033 continua dizendo onde ela ficaria se fosse aprovada um dia. Se a compressão das texturas, ou outra necessidade, pedir uma biblioteca, a escolha volta para o dono.
6. **As texturas sem compressão BCn e sem mipmaps até o M3.** É um desvio provisório do ADR 0042, registrado no [TD-0042](../TECH_DEBT.md). Até lá, cada textura fica com o tamanho cheio, e o `muimport check` mostra o tamanho do cache antes de gravar. A compressão e os mipmaps entram no mesmo formato KTX2, sem mudar os nomes dos arquivos do cache. O ADR 0042 continua valendo como destino.
7. **As bibliotecas do importador,** com os donos do ADR 0033 e a pasta do ADR 0043:
   - **`libjpeg-turbo`, e não a `stb_image`,** para abrir o JPEG das texturas, só dentro de `Private/Formats/Texture` do `MuImport`. Ela pode parar no primeiro aviso e limita as etapas de um JPEG progressivo e a memória usada. O projeto da `stb_image` avisa que discute as falhas de segurança em público e que a correção pode demorar. A `zlib` e a `libspng` vêm junto com ela no vcpkg e também ficam fora do jogo;
   - **`cgltf` só nos testes do `MuImport`,** para validar e conferir o glTF que ele escreve. A exportação é escrita pelo próprio `MuImport`, e o caminho inverso, do glTF para o modelo da engine, fica para o M15;
   - **GLM** como tipo de vocabulário do Core, como o ADR 0033 já diz, num único cabeçalho de matemática. Só os cabeçalhos dela são usados.

   A `libjpeg-turbo` e a `cgltf` nunca entram no build de jogador (INV-02).

## Consequências

- **Melhor:** o jogo e as ferramentas usam as mesmas definições, que ficam numa camada e não numa ferramenta. Um formato canônico permite conferir pelo fuzzing que ler e gravar de novo não muda nada, e conferir pelos bytes que duas importações dão o mesmo cache.
- **Melhor:** o modelo já tem o que o desenho e a animação vão precisar: os dois ossos de cada vértice, os quaternions e os ângulos de Euler para o giro da cabeça.
- **Melhor:** sem a KTX-Software, o código que lê texturas no jogo fica pequeno e todo conferido pelo Nexum.
- **Pior:** o cache fica bem maior até o M3. O limite teórico é de uns 30 GiB, e o tamanho real deve ficar bem abaixo.
- **Pior:** quando a compressão entrar, o KTX2 do Nexum terá de aceitar mais formatos, e talvez uma biblioteca. Isso pede uma decisão nova do dono.
- **Exigido:** cada formato tem um teste com os bytes fixos de um exemplo pequeno, iguais nos 3 sistemas: o modelo sintético da central ocupa 414 bytes, e uma textura de 2 × 2, 332 bytes. Cada recusa da lista do plano tem um teste com o motivo exato.
- **Exigido:** a checagem `architecture` confere que a `libjpeg-turbo` e a `cgltf` só aparecem no `MuImport`, e a `cgltf` só nos testes dele.

## Alternativas consideradas

- **A KTX-Software já no M1:** traria muita coisa que o M1 não usa, como a compressão e a transcodificação, para ler e gravar um único formato sem compressão.
- **A compressão BCn e os mipmaps já no M1:** a perda de qualidade não teria como ser medida antes do M3, e uma escolha errada pediria outra importação de qualquer jeito.
- **Um formato próprio para as texturas:** o KTX2 é aberto, as ferramentas da Khronos o conferem, e a compressão entra nele depois sem trocar de formato.
- **Um formato texto (JSON) para o índice:** um binário com uma só forma de gravar é mais simples de conferir byte a byte e de submeter ao fuzzing.
- **A `stb_image` no lugar da `libjpeg-turbo`:** é menor, mas não tem as proteções prontas, e o próprio projeto avisa sobre o risco de segurança.
- **A `cgltf` também para escrever o glTF:** a escrita do glTF é simples, e usar a mesma biblioteca para escrever e conferir esconderia um erro dela.
