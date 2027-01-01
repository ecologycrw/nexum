# Módulo: AssetLoading

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

O que abre os arquivos do cache e os leva até a placa de vídeo ([ADR 0059](../adr/0059-carga-num-modulo-proprio.md)). O módulo tem duas peças: uma pasta do disco como fonte do VFS (`FolderSource.hpp`) e a carga de um modelo em duas fases (`ModelLoader.hpp`), em que um worker do [Jobs](jobs.md) lê e confere o modelo e as texturas pelo VFS, e a thread principal os envia à placa pelo [Render](render.md), um pouco a cada quadro. Os formatos e o próprio VFS ficam no [Assets](assets.md), que não conhece este módulo. Ele não sabe o que é MU: os nomes das texturas a tentar vêm do jogo. Os grupos de vida e a contagem de referências chegam com os mapas ([TD-0049](../TECH_DEBT.md)).

As duas peças nasceram na fatia 4, dentro do Assets, e vieram para cá na fatia 10, sem mudar o que fazem.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_asset_loading` (`Nexum::AssetLoading`) | Engine | biblioteca; liga o `Nexum::Assets`, o `Nexum::Core`, o `Nexum::Jobs`, o `Nexum::Render` e o `Nexum::Time`; por dentro, o `Nexum::Platform` |
| `nexum_asset_loading_tests` | Engine | os testes da pasta e da carga, com os workers e a placa de vídeo |

Cabeçalhos públicos em `Engine/AssetLoading/Public/Nexum/AssetLoading/`: `FolderSource.hpp` e `ModelLoader.hpp`. O namespace é o `nexum::asset_loading`.

**O que entra aqui:** o que abre um arquivo do cache, usa um worker para isso ou envia o resultado à placa. Um formato novo entra no [Assets](assets.md), que liga só o Core.

## Conceitos

### Uma pasta como fonte do VFS

A `FolderSource` (`FolderSource.hpp`) é a fonte do [VFS](assets.md#o-vfs) para uma pasta do disco:

- **O `Open`** lista os arquivos da pasta e das pastas dentro dela uma vez, pelo `ListFolderFiles` do [Platform](platform.md), sem seguir links, então o VFS nunca lê fora da pasta. Um arquivo criado depois só aparece numa pasta aberta de novo.
- **O limite:** a lista tem no máximo `kMostFolderEntries` entradas (262.144, contando as pastas), para uma pasta de fora não pedir mais memória do que isso permite (INV-12).
- **O `NotFollowed`** dá o que a lista não seguiu (um link e o que não é arquivo nem pasta), para quem chama avisar no log.
- **Os motivos das recusas** chamam a própria pasta de "it": quem chama a nomeia.

### A carga de um modelo

O `ModelLoader` (`ModelLoader.hpp`) carrega um modelo do VFS em duas fases ([III.6 e IV.4 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md#iv4-recursos-engineassets)), sem nenhum quadro esperar pelo disco:

1. **No worker:** o `Start(ModelRequest)` manda a tarefa a um worker do [Jobs](jobs.md). O worker lê o modelo pelo VFS (até `kLargestModelFile`, 1 GiB), confere-o com o `ParseModel` e, para a textura de cada material, tenta os nomes que o jogo dá, em ordem, conferindo a que achar com o `ParseTexture`. Os nomes vêm do `ModelRequest::textureNames`, uma função do jogo que roda no worker e por isso só lê. O jogo sabe como as suas texturas se chamam no cache; a carga só tenta os nomes.
2. **Na thread principal:** a cada quadro, depois do `Poll` dos workers, o `Step` envia à placa o que foi lido, uma textura ou uma malha por vez: pelo menos uma, e mais enquanto o tempo da chamada fica abaixo do orçamento (`kSendingBudget`, 2 ms, medido pelo relógio monotônico). O resto fica para o quadro seguinte. O `Step` nunca espera pelo worker.

- **Os estados** (`LoadState`): `Idle`, `Reading` (o worker lê), `Sending` (a principal envia) e `Done`. Com `Done`, o `Take` dá o `LoadedModel` ou o erro, e a carga volta a `Idle`.
- **O `LoadedModel`:** o nome, o modelo inteiro (os vértices e os índices ficam também na CPU, para a câmera enquadrar o modelo), um `MeshHandle` por malha (vazio numa malha sem vértices ou sem triângulos, que não tem o que desenhar e não é enviada) e, por material, a textura na placa, o nome achado, os nomes tentados (para o log, quando nenhum foi achado) e o `hasAlpha` e o `hasHoles` do arquivo da textura. O `Release` solta as malhas e as texturas de um modelo.
- **A textura que falta:** quando nenhum nome é achado, o material usa um xadrez magenta e preto de 64 × 64 pixels, com quadrados de 8 (`MissingTextureImage`), que é da carga, e não do modelo. A malha continua sendo desenhada.
- **As recusas:** um modelo ou uma textura inválida, um arquivo que não dá para ler e a placa que recusa uma malha ou uma textura dão um erro com o nome do arquivo e o motivo. O que já tinha sido enviado de um modelo que falhou é solto.
- **Quem vive mais:** o sistema de workers, o VFS e os dois depósitos da placa (`MeshStore` e `TextureStore`) vivem mais que a carga, e o sistema de workers para antes de o VFS ser destruído, porque um worker ainda pode estar lendo dele.

## Como usar

O visualizador ([MU: Viewer](mu-viewer.md)) abre o `--cache` com o `FolderSource` e o monta no VFS (`OpenToolCache`, em `Games/MuOnline/App/Private/ToolFiles.cpp`), e confere que o modelo existe antes de abrir a janela. Depois, ele carrega o modelo com o `ModelLoader`, com os nomes das texturas dados pela regra de [MU: Assets](mu-assets.md), e chama o `Step` a cada quadro. A ferramenta do mapa ([MU: MapTool](mu-maptool.md)) abre o `--cache` do mesmo jeito e lê os mapas com tarefas próprias nos workers. A carga do chão de um mapa ([MU: Ground](mu-ground.md#a-carga-de-um-mapa)) segue as mesmas duas fases e o mesmo tempo por quadro, mas fica no módulo MU: ela junta as grades do cache, as contas do kit e as regras do jogo, que este módulo não conhece.

## Fontes da central

Não se aplica: a carga é do próprio Nexum.

## Invariantes relevantes

- **INV-02:** o Assets, o Render, o Jobs e o Time nunca dependem deste módulo.
- **INV-03:** a carga não sabe como o jogo nomeia as texturas nem o que as marcas de um material querem dizer.
- **INV-06:** a lista de uma pasta e a leitura dos arquivos ficam fora do quadro: a lista antes da janela, e a leitura no worker. No quadro, a carga só envia à placa, dentro do orçamento.
- **INV-12:** a lista de uma pasta tem um limite de entradas, e cada leitura, um limite de bytes. O conteúdo passa pelas leituras do Assets antes do uso.
- **INV-14:** os erros voltam por valor (`Result`).

## Testes

Em `Engine/AssetLoading/Tests/` (`nexum_asset_loading_tests`), num programa que roda sozinho, porque limita o tempo de um quadro ([P-0060](../PROPOSALS.md)):

- **`FolderSourceTest.cpp`** (CA-06 da fatia 4): os nomes de uma pasta achados pelo VFS sem diferenciar as letras ASCII; o link dentro da pasta, que não é seguido (no Windows, com uma junção); o arquivo criado depois; o arquivo maior que o limite; e a pasta que não existe ou tem entradas demais.
- **`ModelLoaderTest.cpp`** (CA-08 da fatia 4): a carga com os workers e a placa de vídeo de verdade (por software, na CI). Os arquivos lidos fora da thread principal; a leitura atrasada em 2 segundos, com os quadros seguindo no ritmo; o orçamento do quadro, com um envio por quadro no orçamento 0; o xadrez magenta da textura que falta; os arquivos cortados e inválidos recusados com o nome e o motivo; e a placa que recusa uma malha, com o que já foi enviado solto. O caso `[0010-CA-09]` leva um modelo e a textura dele de uma pasta do disco até a placa.

## Itens provisórios

- [TD-0048](../TECH_DEBT.md): os workers não têm prioridade entre as cargas, até o M3.
- [TD-0049](../TECH_DEBT.md): a carga leva um modelo por vez, sem os grupos de vida e sem a contagem de referências, até o M3.
- [TD-0057](../TECH_DEBT.md): a carga lê e envia à placa também as malhas que o jogo nunca desenha, e uma textura inválida numa delas faz o modelo falhar, até o M3.
