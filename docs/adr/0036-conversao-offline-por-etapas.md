---
id: 0036
titulo: Assets convertidos offline, com as tabelas por etapas e os áudios copiados
status: substituida
data: 2026-12-01
substitui: 0008
substituida-por: 0042
---

# ADR 0036: Assets convertidos offline, com as tabelas por etapas e os áudios copiados

Fonte: [D-08 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-08--assets-conversão-offline-para-formatos-próprios). Substitui o [ADR 0008](0008-conversao-offline-de-assets.md): a conversão offline continua. Mudam as tabelas, que entram por etapas, e os áudios, que são copiados sem recodificar.

## Contexto

Ler os arquivos originais dentro do jogo deixaria a lógica de decifrar os arquivos de outra empresa no runtime, obrigaria a engine a carregar formatos ineficientes e amarraria as ferramentas a eles.

A central descreveu os formatos dos modelos, das texturas, das alturas, das tabelas e dos sons. A versão nova da spec, adotada pela [P-0025](../PROPOSALS.md), deixou três pontos para o Nexum resolver:

- **Os áudios são copiados sem recodificar,** e a D-08 diz que as cópias contam como formatos da engine. A INV-08 diz que o jogo nunca abre um arquivo original, e a [IV.4](../referencia/especificacao-engine-propria-caminho-b.md#iv4-recursos-engineassets) pede um cabeçalho em cada arquivo nos formatos da engine, que uma cópia idêntica não tem.
- **O critério do M1 não cita mais "a instalação inteira",** e sim uma lista de formatos sem o `.att`. A parte 2 do M2 precisa dele ([ADR 0032](0032-rede-antes-do-importador.md)).
- **As tabelas** deixam de ser convertidas todas de uma vez.

## Decisão

- A ferramenta **`muimport`**, em `Tools/`, lê a pasta de dados da instalação do usuário e grava um **cache convertido**, na máquina dele, nos formatos da engine:

| Original | Formato da engine |
|---|---|
| modelos | modelo próprio: malhas, esqueleto, clipes de animação e referências de material, num binário versionado e em blocos |
| texturas | KTX2, com compressão BCn no desktop e mipmaps; nos modelos, com o aumento até potência de 2 |
| arquivos de mapa (terreno, atributos, objetos, altura, luz) | mapa: heightfield, camadas de tiles, atributos, objetos, luz base |
| tabelas de dados, **por etapas** | JSON da engine |
| sons e músicas | WAV, MP3 ou Ogg Vorbis, **copiados sem recodificar** |

- O jogo lê **só** os formatos da engine, por um **VFS** com montagens (cache convertido, conteúdo próprio, mods) e resolução de nomes sem diferenciar maiúsculas.
- O cache é indexado pelo hash do arquivo de entrada mais a versão do importador. Reimportar só refaz o que mudou.
- O `muimport` também **exporta glTF** de qualquer modelo convertido, para conferir no Blender. O caminho inverso (glTF para o modelo da engine) é a porta para conteúdo novo e mods.
- **Tabelas por etapas.** No M1, o `muimport` só reconhece e confere as tabelas descritas na spec da central. Cada uma é convertida quando um recurso precisa dela, na ordem da D-08. Ficam de fora o `Gameguard.csr`, o `Enc1.dat`, o `Dec2.dat` e os arquivos com campos desconhecidos, até haver uma spec.
- **Áudios: a única exceção à conversão.** No M1, o `muimport` só identifica os áudios. No M7, ele os copia para o cache, sem mudar o conteúdo.
  - Só o `muimport` abre a instalação original. O jogo abre apenas a cópia do cache, pelo VFS. A INV-08 continua valendo e aponta para este ADR.
  - O tipo, a versão e o hash de cada cópia ficam no **índice do cache**, no lugar do cabeçalho que a IV.4 pede. Os outros formatos da engine continuam com o cabeçalho.
  - A exceção vale só para áudio. Estendê-la a outro tipo de arquivo exige um ADR novo.
- **O `.att`** entra na parte 2 do M2. O leitor dele, com fuzzing, é acrescentado ao `muimport` criado no M1. A ordem dos marcos do ADR 0032 não muda.

## Consequências

- O usuário faz dois passos: importar uma vez e depois jogar.
- O importador vira uma peça crítica, com testes contra arquivos reais (locais, fora do repositório) e fuzzing.
- A engine fica neutra. Os nomes dos formatos originais só aparecem em `Tools/`, e a checagem `terms` confere (INV-08).
- O M1 fica menor e não converte dados sem uso. O relatório dele mostra o que a instalação tem e o que difere das specs.
- O leitor de áudio recebe bytes que o Nexum não gerou. Eles não são confiáveis: precisam de limites e testes com dados inválidos, e os leitores passam por fuzzing (INV-12).
- O `muimport` testa cada áudio até o fim pelo `Engine/Audio`, sem usar a miniaudio diretamente. Assim, o dono da biblioteca continua o mesmo (INV-10 e [ADR 0033](0033-dono-de-cada-biblioteca-externa.md)).

## Alternativas consideradas

- **Leitores dos formatos originais dentro do runtime:** a proposta da versão original da spec.
- **Híbrido, com leitores no runtime só no desenvolvimento:** dois caminhos para manter.
- **Converter todas as tabelas no M1:** atrasaria o marco com dados sem uso.
- **Converter só as tabelas que o MuMain abre:** faltariam as antigas, necessárias para ler os dados originais.
- **Pôr um cabeçalho da engine em cada áudio:** a cópia deixaria de ser idêntica à original, e o índice do cache já guarda os mesmos dados.
- **Converter as músicas em Ogg para WAV:** as 3 passariam de 4,5 MB para uns 50 MB, e o `muimport` ainda precisaria de um leitor.
- **Ler o `.att` no M1:** o M1 não usa os atributos.
