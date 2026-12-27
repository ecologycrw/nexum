# Referência: a especificação do Caminho B

Esta pasta guarda uma **cópia fiel** da especificação que deu origem ao Nexum:
[especificacao-engine-propria-caminho-b.md](especificacao-engine-propria-caminho-b.md).

A cópia não é editada. Ela é a fonte das decisões que o projeto adotou, e mudar o arquivo exige a aprovação do dono (é uma trava).

## De onde veio

| Item | Valor |
|---|---|
| Origem | central de conhecimento do dono, `docs/specs/arquitetura/especificacao-engine-propria-caminho-b.md` |
| Data da cópia | 2026-11-20, trocada em 2026-11-25, em 2026-12-01, em 2026-12-03, em 2026-12-09 e em 2026-12-27 |
| Versão na central | a do commit `3edf651cb` (2026-12-27), com `atualizado: 2026-12-27` no front matter; o hash abaixo identifica o texto |
| Base analisada pela spec | Server (OpenMU) `b53c704c6` e Client (MuMain) `c405ae907` |
| SHA-256 do texto (finais de linha LF) | `785aaa3069cb80084d88215bbcc4a9cda733073b41f6917a34c58c6af946cb43` |
| Status na central | proposta |

O hook do início da sessão compara este hash com a versão atual da spec na central. Se forem diferentes, ele avisa, e a atualização da cópia vira uma proposta para o dono decidir.

## Atualizações da cópia

Quando a spec muda na central e o dono aprova, a cópia é trocada inteira, sem escolher trechos. As decisões da Parte II que mudaram ganham ADRs novos, que substituem os antigos.

| Data | O que mudou na spec | Efeito no Nexum |
|---|---|---|
| 2026-11-20 | O Enhanced foi reescrito a partir da doc oficial do MuMain: os 7 recursos, os ambientes por mapa, o defeito do D3D12, o Classic sem MSAA e o áudio 3D como opção à parte (0.3, I.5, I.12, D-04, D-09, D-12, IV.9.1, IV.9.7, IV.13, IV.17, V.2.3, M14, Partes VII e VIII, Apêndice A) | Os ADRs [0029](../adr/0029-sdl3-e-sdl-gpu.md), [0030](../adr/0030-render-forward-classic-e-enhanced.md) e [0031](../adr/0031-audio-paridade-primeiro-e-audio-3d.md) substituem os 0004, 0009 e 0012 |
| 2026-11-25 | A central corrigiu, em 2026-11-22, o que a spec dizia do `.att` (1 ou 2 bytes por célula) e da regra de bloqueio do A\* (I.3.2 e I.3.3), e ligou a IV.15.1 à spec de protocolo nova, com uma nota sobre os 13 passos | Nenhuma decisão mudou, e nenhum ADR novo foi preciso. A cópia foi trocada pela proposta P-0011 |
| 2026-12-01 | As versões `1b314af` e `f200d26` trouxeram os formatos dos modelos, das texturas e das alturas, as tabelas por etapas, os dados de animação, os sons e músicas, o catálogo próprio de sons, as candidatas para o Ogg Vorbis, a mão direita e a ordem de Euler (I.3, I.6, I.7.2, I.10, I.11, I.12, D-08, D-12, D-16, D-19, III.2, IV.5, IV.9.3, IV.10, IV.13, M1, M4, M7, Parte VIII, Apêndices A, D e G) | Os ADRs [0036](../adr/0036-conversao-offline-por-etapas.md), [0037](../adr/0037-dados-do-jogo-e-animacoes.md), [0038](../adr/0038-convencoes-mao-direita-e-euler.md) e [0039](../adr/0039-audio-com-catalogo-proprio.md) substituem os 0008, 0016, 0019 e 0031. O [ADR 0040](../adr/0040-pasta-de-dados-do-modulo-mu.md) trata da pasta de dados do módulo MU. A cópia foi trocada pela proposta P-0025 |
| 2026-12-03 | Ajustes de texto feitos pelo dono na central | Nenhuma decisão do Nexum mudou, e nenhum ADR novo foi preciso. A cópia foi trocada pela proposta P-0027 |
| 2026-12-09 | As respostas às perguntas da fatia 4: a luz dos modelos é a luz do corpo **multiplicada** pelo fator de direção, e não somada, e a grade de luz do chão pode passar de 1, com o corte por vértice (I.5, IV.7.6 e Apêndice C, com o recorte das `.OZT`); o contorno de seleção, desenhado antes do corpo (I.7.4 e a linha 8 da IV.9.1); o radar de canto sai do Enhanced e vira um recurso novo da interface (IV.12); as lacunas respondidas (Parte VIII); e o `light-mood.md` e os achados novos (o cabeçalho e o Apêndice G) | Nenhuma decisão do Nexum mudou, e nenhum ADR novo foi preciso. A fatia 4 já segue a spec de luz e materiais da central. A cópia foi trocada pela proposta P-0036 |
| 2026-12-27 | As respostas sobre os atributos do terreno, de 2026-12-24, e sobre o chão e os objetos de Lorencia, de 2026-12-27: o que cada atributo faz e a contagem dos arquivos (I.3.2); o alfa do chão, que vale por canto (I.3.3); a câmera, com o giro fixo, a posição, o ponto para onde ela olha e o plano próximo (I.4, IV.8 e Apêndice C); a soma da direção do terreno entre os mapas, no MuMain (I.5); a luz das encostas à escolha do jogador (**D-09**, IV.5, IV.7.6, IV.17 e V.2.3); as lacunas respondidas (Parte VIII); e os achados novos (Apêndice G) | O [ADR 0057](../adr/0057-render-forward-e-luz-das-encostas.md) substitui o 0030. A cópia foi trocada pela proposta P-0073 |

## Como ler a cópia

- Os links internos da spec são relativos à pasta dela **na central** (por exemplo, `../../../knowledge/...`). Aqui eles não abrem. Por isso a checagem de links ignora esta pasta.
- As citações `arquivo:linha` apontam para o código do MuMain e do OpenMU **na central**. O Nexum nunca abre o código do MuMain (sala limpa, [ADR 0027](../adr/0027-central-de-conhecimento-e-sala-limpa.md)).
- Os rótulos **Fato**, **Interpretação**, **Decisão**, **Recomendação** e **Meta** continuam valendo como estão na spec.

## Como a spec virou o Nexum

As decisões D-01 a D-20 da Parte II foram adotadas uma por uma, como os ADRs [0001](../adr/0001-caminho-b-sala-limpa.md) a [0020](../adr/0020-conteudo-original-e-distribuicao.md). Os ADRs 0021 a 0028 registram as decisões do ambiente de desenvolvimento, espelhado do outro projeto do dono, o Lemuria. Os ADRs 0029 e 0030 trazem as versões novas de D-04 e D-09, e os ADRs 0036 a 0039, as de D-08, D-16, D-19 e D-12, nessa ordem. O ADR 0031, uma versão anterior de D-12, foi substituído pelo 0039. Depois, por decisão do próprio Nexum, o [ADR 0041](../adr/0041-assets-por-conta-do-dev.md) substituiu o 0020 (D-20), e o [ADR 0042](../adr/0042-conversao-offline-pelo-dev.md) substituiu o 0036 (D-08). Nas fatias 3 e 4, três ADRs registraram desvios sem substituir nenhuma decisão: o [ADR 0044](../adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md) (as texturas sem a compressão BCn e sem os mipmaps até o M3), o [ADR 0045](../adr/0045-recusa-dos-modelos-da-versao-0x0e.md) (a recusa dos modelos da versão `0x0E`) e o [ADR 0048](../adr/0048-shaders-compilados-no-windows.md) (os shaders compilados pelo dev, só no Windows, no lugar do [ADR 0047](../adr/0047-shaders-compilados-pelo-dev.md)). Na fatia 5, o [ADR 0049](../adr/0049-imgui-no-engine-authoring.md) registrou outro desvio: o ImGui num módulo novo, o `Engine/Authoring`, e não na pasta `Debug/` da III.2. Na fatia 6, o [ADR 0050](../adr/0050-dados-dos-personagens-e-dos-monstros.md) registrou mais um: a biblioteca JSON `yyjson`, que não é uma das duas do Apêndice D. Nas fatias 7 a 9, vieram mais três: os ADRs [0052](../adr/0052-grade-de-alturas-e-valores-novos-do-indice.md) e [0054](../adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md) (as alturas e os atributos de um mapa em arquivos separados) e o [ADR 0056](../adr/0056-andar-do-personagem.md) (o caminho pela regra do servidor). Todos estão em "Ajustes feitos na adoção", abaixo. Em 2026-12-27, a D-09 ganhou outra versão, e o [ADR 0057](../adr/0057-render-forward-e-luz-das-encostas.md) substituiu o 0030.

| Parte da spec | Onde está no Nexum |
|---|---|
| Parte 0, Visão geral | [VISION.md](../VISION.md) |
| Parte II, decisões D-01 a D-20 | [ADRs 0001 a 0020](../adr/README.md); D-04 e D-09 nos ADRs 0029 e 0057; D-16, D-19 e D-12 nos ADRs 0037 a 0039, nessa ordem; D-20 e D-08, com as mudanças do Nexum, nos ADRs 0041 e 0042 |
| Parte III, Arquitetura | [ARCHITECTURE.md](../ARCHITECTURE.md) |
| Parte V, Qualidade e paridade | [ADR 0014](../adr/0014-qualidade-e-paridade-medida.md), [WORKFLOW.md](../WORKFLOW.md#definição-de-pronto) e [VISUAL.md](../VISUAL.md) |
| Parte VI, Roteiro | [ROADMAP.md](../ROADMAP.md), com a ordem do [ADR 0032](../adr/0032-rede-antes-do-importador.md) |
| Parte VII e VIII, Riscos e Lacunas | consultadas pelo `/planejar` antes de cada marco |
| Apêndice D, Dependências | [THIRD_PARTY.md](../THIRD_PARTY.md) |
| Apêndice E, Sala limpa | [WORKFLOW.md](../WORKFLOW.md#sala-limpa) e o modelo de relatório |
| D-03 e D-19, `CODING_RULES.md` | [CONVENTIONS.md](../CONVENTIONS.md) |

Se o Nexum mudar uma decisão por conta própria, um ADR novo substitui o antigo e diz isso no front matter, e a cópia da spec continua como estava. A cópia só muda quando a spec muda na central (veja "Atualizações da cópia").

## Ajustes feitos na adoção

Pontos em que o Nexum escolheu um caminho que a spec deixava em aberto, ou em que foi preciso ajustar algo:

| Tema | O que a spec diz | O que o Nexum faz | Por quê |
|---|---|---|---|
| Ferramentas internas | não fala delas | scripts em Python ficam em `scripts/` | No Windows, `tools/` e `Tools/` (visualproof, packetgen) são a mesma pasta ([ADR 0022](../adr/0022-organizacao-do-repositorio.md)) |
| Erros por valor | `std::expected` do C++23 | `Result<T>` sobre `tl::expected`, em C++20 | O `std::expected` exige o modo C++23 nos três compiladores; a interface é a mesma, mas a troca não é uma linha só ([TD-0004](../TECH_DEBT.md)) |
| Alvos do build | `Nexum::<Módulo>` | alvo real `nexum_<módulo>`, com o alias `Nexum::<Módulo>` | O CMake reserva nomes com `::` para alias |
| Módulos do kit e do jogo | subpastas `Grid/`, `Protocol/`... | um alvo por camada; as áreas ficam em subpastas de `Public/` e `Private/` | Mantém a convenção `Public/` e `Private/` |
| Teste de mutação | não fala | fica de fora | Ferramenta extra do Lemuria; pode voltar por proposta |
| Ordem do roteiro | o M1 antes do M2 (Parte VI) | o M2 dividido: a parte 1 (a rede sem mapa) antes do M1, e a parte 2 (a grade e o andar) depois dele | A rede é o maior risco do produto, e só a segunda metade do M2 depende do ImGui e do importador do M1 ([ADR 0032](../adr/0032-rede-antes-do-importador.md)) |
| Quem importa os assets | o usuário, na própria instalação (D-08 e D-20) | o dev converte os assets; o jogador não importa nada | O jogador recebe o jogo pronto, e as ferramentas continuam fora do build de jogador (ADRs [0041](../adr/0041-assets-por-conta-do-dev.md) e [0042](../adr/0042-conversao-offline-pelo-dev.md)) |
| Ferramentas de cada jogo | todas em `Tools/` (III.2) | as gerais em `Tools/` e as de cada jogo em `Games/<Jogo>/Tools/`, começando pelo `MuImport`; o `PacketGen` continua em `Tools/`, como exceção | Outro jogo não precisa das ferramentas do MU ([ADR 0043](../adr/0043-ferramentas-de-cada-jogo.md)) |
| Gravação e replay | em `Tools/capture-replay/` (III.2) | no módulo MU: a gravação em `Mu/Recording`, e o replay em `Mu/Online` | O próprio `MuClient` grava e reproduz, e o jogo não pode depender de `Tools/` ([ADR 0035](../adr/0035-adaptador-de-servidor-gravacao-e-replay.md)) |
| Código das regras do MU | em `Games/MuOnline/Rules/` (III.2 e D-16) | em subpastas de `Public/` e `Private/` do módulo MU | Mantém a separação entre `Public/` e `Private/` ([ADR 0040](../adr/0040-pasta-de-dados-do-modulo-mu.md)) |
| Texturas do cache | KTX2 com compressão BCn no desktop e mipmaps (D-08 e IV.5) | KTX2 com RGBA de 8 bits, sem compressão e com um nível só, escrito pelo próprio Nexum, sem a KTX-Software | Desvio provisório até o M3, quando entram a compressão e os mipmaps no mesmo formato ([ADR 0044](../adr/0044-formatos-do-cache-e-bibliotecas-do-importador.md), [TD-0042](../TECH_DEBT.md)) |
| Versões dos modelos | o `muimport` lê os `.bmd` das versões `0x0A`, `0x0C` e `0x0E` (IV.5) | lê a `0x0A` e a `0x0C` e recusa a `0x0E`, com uma mensagem própria | Se um arquivo `0x0E` aparecer, o assunto volta para o dono, e um ADR novo substitui este ([ADR 0045](../adr/0045-recusa-dos-modelos-da-versao-0x0e.md)) |
| Compilação dos shaders | HLSL compilado offline, no build, para os três formatos (D-04) | o dev compila os shaders no Windows e grava o resultado no repositório; o build dos três sistemas só embute os arquivos gravados | As ferramentas de shader não têm porta para o macOS, e os termos da Microsoft no pacote do DXC permitem o uso só no Windows ([ADR 0048](../adr/0048-shaders-compilados-no-windows.md), no lugar do [0047](../adr/0047-shaders-compilados-pelo-dev.md)) |
| Dono do ImGui | o ImGui na pasta `Debug/` da engine, junto com o inspetor, o console e o profiler (III.2) | o ImGui num módulo novo, o `Engine/Authoring`, só no build de desenvolvimento, ligado ao Platform e ao Render pelo texto digitado e pela lista 2D; o `Engine/Debug` fica com o log e o profiler | O `Engine/Debug` fica abaixo do Platform e do Render, de que o ImGui precisa, e entra no build de jogador ([ADR 0049](../adr/0049-imgui-no-engine-authoring.md)) |
| Biblioteca JSON | nlohmann/json ou simdjson (Apêndice D) | o `yyjson` 0.13.0 (MIT), só na pasta `Private/` do `Engine/Core`, atrás de um leitor neutro de JSON, no lugar que o [ADR 0033](../adr/0033-dono-de-cada-biblioteca-externa.md) reservou; por enquanto, só a leitura | Devolve os erros por valor, sem exceções (INV-14), e diz a posição do erro, o que ajuda quem edita os dados à mão. A nlohmann/json avisa os erros por exceções; a simdjson não diz a posição, só lê e traz partes com outras licenças ([ADR 0050](../adr/0050-dados-dos-personagens-e-dos-monstros.md)) |
| O mapa no cache | os arquivos de um mapa viram um "Mapa" (D-08) | um arquivo para cada parte: a grade de alturas (`.nxheight`) e a grade de células (`.nxcells`) | Cada parte é lida e conferida sozinha, e a ferramenta do mapa só precisa das células (ADRs [0052](../adr/0052-grade-de-alturas-e-valores-novos-do-indice.md) e [0054](../adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md)) |
| O caminho do personagem | o A\* usa as regras de célula do cliente (IV.15.1, passo 2) | usa a regra do servidor, a mais rígida das duas | O personagem não anda até uma célula que o servidor recusa ([ADR 0056](../adr/0056-andar-do-personagem.md)) |
| O `.att` do servidor | o `muimport` exporta também no formato do servidor (IV.5) | ainda não exporta: fica para o M15, com o editor de mapa | A [spec da fatia 8](../../specs/0008-mapa-em-2d/spec.md#fora-do-escopo) o deixou de fora |
