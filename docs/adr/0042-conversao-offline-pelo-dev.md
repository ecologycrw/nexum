---
id: 0042
titulo: Assets convertidos offline pelo dev, com as tabelas por etapas e os áudios copiados
status: aceita
data: 2026-12-01
substitui: 0036
substituida-por:
---

# ADR 0042: Assets convertidos offline pelo dev, com as tabelas por etapas e os áudios copiados

Decisão do dono na [P-0026](../PROPOSALS.md). Substitui o [ADR 0036](0036-conversao-offline-por-etapas.md), que seguia a [D-08 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-08--assets-conversão-offline-para-formatos-próprios). **Só mudam quem usa o `muimport` e a pasta dele.** Os formatos, as etapas das tabelas, a exceção dos áudios e o `.att` continuam iguais.

## Contexto

Ler os arquivos originais dentro do jogo deixaria a lógica de decifrar os arquivos de outra empresa no runtime, obrigaria a engine a carregar formatos ineficientes e amarraria as ferramentas a eles. Por isso, a conversão é offline.

Pelo ADR 0036, o usuário importava os arquivos uma vez e depois jogava, com o `muimport` em `Tools/`. Agora, quem prepara os assets é o dev ([ADR 0041](0041-assets-por-conta-do-dev.md)), e cada jogo tem as próprias ferramentas ([ADR 0043](0043-ferramentas-de-cada-jogo.md)).

## Decisão

- A ferramenta **`muimport`**, em `Games/MuOnline/Tools/MuImport`, é usada pelo **dev**. Ela lê a pasta de dados da instalação dele e grava um **cache convertido**, no computador dele, nos formatos da engine:

| Original | Formato da engine |
|---|---|
| modelos | modelo próprio: malhas, esqueleto, clipes de animação e referências de material, num binário versionado e em blocos |
| texturas | KTX2, com compressão BCn no desktop e mipmaps; nos modelos, com o aumento até potência de 2 |
| arquivos de mapa (terreno, atributos, objetos, altura, luz) | mapa: heightfield, camadas de tiles, atributos, objetos, luz base |
| tabelas de dados, **por etapas** | JSON da engine |
| sons e músicas | WAV, MP3 ou Ogg Vorbis, **copiados sem recodificar** |

- O jogo lê **só** os formatos da engine, por um **VFS** com montagens (cache convertido, conteúdo próprio, mods) e resolução de nomes sem diferenciar maiúsculas. O cache feito com os arquivos da Webzen é só para o desenvolvimento e não é distribuído (ADR 0041).
- O cache é indexado pelo hash do arquivo de entrada mais a versão do importador. Reimportar só refaz o que mudou.
- O `muimport` também **exporta glTF** de qualquer modelo convertido, para conferir no Blender. O caminho inverso (glTF para o modelo da engine) é a porta para conteúdo novo e mods.
- **Tabelas por etapas.** No M1, o `muimport` só reconhece e confere as tabelas descritas na spec da central. Cada uma é convertida quando um recurso precisa dela, na ordem da D-08. Ficam de fora o `Gameguard.csr`, o `Enc1.dat`, o `Dec2.dat` e os arquivos com campos desconhecidos, até haver uma spec.
- **Áudios: a única exceção à conversão.** No M1, o `muimport` só identifica os áudios. No M7, ele os copia para o cache, sem mudar o conteúdo.
  - Só o `muimport` abre a instalação original. O jogo abre apenas a cópia do cache, pelo VFS. A INV-08 continua valendo e aponta para este ADR.
  - O tipo, a versão e o hash de cada cópia ficam no **índice do cache**, no lugar do cabeçalho que a [IV.4](../referencia/especificacao-engine-propria-caminho-b.md#iv4-recursos-engineassets) pede. Os outros formatos da engine continuam com o cabeçalho.
  - A exceção vale só para áudio. Estendê-la a outro tipo de arquivo exige um ADR novo.
- **O `.att`** entra na parte 2 do M2 ([ADR 0032](0032-rede-antes-do-importador.md)). O leitor dele, com fuzzing, é acrescentado ao `muimport` criado no M1. A ordem dos marcos não muda.

## Consequências

- Importar é um passo do dev. O jogador não importa nada.
- O importador vira uma peça crítica, com testes contra arquivos reais (locais, fora do repositório) e fuzzing.
- A engine fica neutra. Os nomes dos formatos originais só aparecem nas ferramentas. Hoje, a checagem `terms` só os aceita em `Tools/` e os recusa em todo `Games/`. Ela precisa aceitar a pasta nova antes do código do importador ([TD-0042](../TECH_DEBT.md)).
- O M1 fica menor e não converte dados sem uso. O relatório dele mostra o que a instalação tem e o que difere das specs.
- O leitor de áudio recebe bytes que o Nexum não gerou. Eles não são confiáveis: precisam de limites e testes com dados inválidos, e os leitores passam por fuzzing (INV-12).
- O `muimport` testa cada áudio até o fim pelo `Engine/Audio`, sem usar a miniaudio diretamente. Assim, o dono da biblioteca continua o mesmo (INV-10 e [ADR 0033](0033-dono-de-cada-biblioteca-externa.md)).

## Alternativas consideradas

- **Manter o ADR 0036 e registrar só uma exceção:** o texto aceito continuaria dizendo que o usuário importa e depois joga, o contrário do ADR 0041.
- **As alternativas do ADR 0036** continuam recusadas pelos mesmos motivos:
  - leitores dos formatos originais no runtime, mesmo só no desenvolvimento;
  - converter todas as tabelas no M1, ou só as que o MuMain abre;
  - pôr um cabeçalho da engine em cada áudio, ou converter as músicas em Ogg para WAV;
  - ler o `.att` no M1.
