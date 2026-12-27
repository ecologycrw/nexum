# Roteiro

> Muda só com a aprovação do dono. A retrospectiva de cada fatia recomenda a próxima, que passa de "Próximas" para "Agora" quando o dono aprova a spec dela no `/planejar`. A fonte é a Parte VI da [especificação de referência](referencia/especificacao-engine-propria-caminho-b.md#parte-vi--roteiro-em-fatias-verticais).

**Sem datas.** O tamanho de cada marco é relativo: P (pequeno), M (médio), G (grande), GG (muito grande). Depois das duas partes do M2, a velocidade real permite estimar o resto.

**Fatias e marcos.** Um marco M ou P costuma ser uma fatia só. Um marco G ou GG vira duas ou mais fatias, decididas na retrospectiva da fatia anterior. Cada fatia termina em algo que roda e se mede.

**Investigar antes.** A sala limpa exige a spec antes do código. A coluna "Investigar antes" diz o que precisa existir na central antes do marco; o `/planejar` confere e, se faltar, escreve a pergunta para o dono levar à central.

## Concluídas

- **Preparação.** Documentos e ADRs a partir da spec do Caminho B, a cópia da spec, o esqueleto do código com as três camadas, as checagens automáticas (camadas, linha vermelha, regras de C++, docs e estrutura), os hooks do Git, a CI, verde nos 3 sistemas desde o PR #2, e o ambiente de IA. Parte do M0 já veio daqui: CMake com presets e vcpkg, módulos com `Public/` e `Private/`, os testes de fronteira e de palavras proibidas, `Result`, doctest, as convenções e os primeiros ADRs.

- **Fatia 0, Fundação** (marco M0): [spec](../specs/0000-fundacao/spec.md) e [report](../specs/0000-fundacao/report.md). O `MuClient` abre uma janela e desenha um cartão de teste pela placa de vídeo, com o laço de ticks, as peças de base, o profiler e a ferramenta de prova visual. A CI fica verde nos 3 sistemas.

- **Fatia 1, a rede até o mundo** (M2, parte 1): [spec](../specs/0001-rede-ate-o-mundo/spec.md) e [report](../specs/0001-rede-ate-o-mundo/report.md). O `MuClient` entra num OpenMU 0.10.1 local sem modificações, faz o login, escolhe o personagem e fica no mundo, recebendo os objetos que entram e saem da visão. 100% dos vetores passam, e o cliente ficou 30 minutos no mundo sem queda.

- **Fatia 2, a gravação e o replay** (M2, parte 1): [spec](../specs/0002-gravacao-e-replay/spec.md) e [report](../specs/0002-gravacao-e-replay/report.md). O `MuClient` grava a sessão no mundo num arquivo `.mucap` e a reproduz sem servidor, conferindo o estado do mundo a cada tick e ponto de controle. Ela trouxe também o adaptador de servidor ([P-0018](PROPOSALS.md)), a época nos eventos neutros (o TD-0037, resolvido na fatia) e a conferência dos `NOLINT` novos ([P-0015](PROPOSALS.md)). Com ela, a parte 1 do M2 está feita.

- **Fatia 3, o importador de modelos e texturas** (M1): [spec](../specs/0003-importador/spec.md) e [report](../specs/0003-importador/report.md). O `muimport`, a ferramenta do dev, lê os modelos e as texturas da instalação do jogo sem mudar nada nela, grava o cache da engine com um relatório e exporta glTF, que abre no Blender. Nos arquivos reais, todos os números batem com a central, sem nenhuma falha. As checagens passaram a conhecer as ferramentas de cada jogo ([TD-0041](TECH_DEBT.md)), e vieram três correções pequenas ([P-0021](PROPOSALS.md), [P-0023](PROPOSALS.md) e [P-0024](PROPOSALS.md)). É a primeira fatia do M1.

- **Fatia 4, o visualizador de modelos** (M1): [spec](../specs/0004-visualizador/spec.md) e [report](../specs/0004-visualizador/report.md). No modo de autoria, o `MuClient` abre um modelo do cache convertido, desenha-o com as texturas e toca as animações dele, comandado pelo teclado e pelo mouse, e a janela não abre mais preta. No computador do dono, 12 modelos reais de famílias diferentes abriram com as texturas e animando. A luz e os materiais seguem a central; só a luz do corpo é fixa até o M3, porque o visualizador não tem mapa. A fatia trouxe os workers (`Engine/Jobs`), o VFS e a carga em duas fases, as animações (`Engine/Animation`) e o desenho de modelos com shaders próprios, compilados pelo dev no Windows ([ADR 0048](adr/0048-shaders-compilados-no-windows.md)).

- **Fatia 5, o ImGui e a casca das ferramentas de autoria** (M1): [spec](../specs/0005-imgui/spec.md) e [report](../specs/0005-imgui/report.md). O visualizador ganhou janelas que se arrastam e se encaixam, com o menu "Ferramentas", a lista dos modelos do cache com busca, as animações e os controles no mouse e o painel Inspetor, e a arrumação fica salva no computador do dev. No computador do dono, a lista mostrou os 5.179 modelos do cache, e 70 deles abriram e animaram. Por baixo, nasceu o `Engine/Authoring`, só no build de desenvolvimento, com o Dear ImGui ([ADR 0049](adr/0049-imgui-no-engine-authoring.md)): a casca que todas as ferramentas de autoria vão usar ([P-0043](PROPOSALS.md)). O `verify` passou a conferir também os avisos do Linux ([P-0040](PROPOSALS.md)).

- **Fatia 6, as classes e os 20 monstros** (M1): [spec](../specs/0006-classes-e-monstros/spec.md) e [report](../specs/0006-classes-e-monstros/report.md). O visualizador abre um personagem de cada classe, nas 18 formas, montado pelas 5 peças do corpo sobre o esqueleto do jogador, e os 20 monstros do M1, cada estado no ritmo do jogo, com a velocidade e o modo de fim de cada ação no arquivo de dados próprio `characters.json` ([ADR 0037](adr/0037-dados-do-jogo-e-animacoes.md) e [ADR 0050](adr/0050-dados-dos-personagens-e-dos-monstros.md)). No computador do dono, as classes e os monstros abriram em cada estado, e o teste do cache real conferiu 11.199 números contra a central. Por baixo, entraram a biblioteca que lê JSON (`yyjson`), no `Engine/Core`, e o [ADR 0051](adr/0051-regras-de-escolha-das-chaves-no-engine-animation.md) ([P-0039](PROPOSALS.md)), e a checagem `docs` passou a recusar os destinos vencidos ([P-0042](PROPOSALS.md)) e os alvos de fuzzing do plano que faltam no build ([P-0046](PROPOSALS.md)).

- **Fatia 7, o fim do M1** (M1): [spec](../specs/0007-fim-do-m1/spec.md) e [report](../specs/0007-fim-do-m1/report.md). O `muimport` converte as alturas dos 48 mapas para o cache, num formato novo da engine, a grade de alturas ([ADR 0052](adr/0052-grade-de-alturas-e-valores-novos-do-indice.md)), e grava no relatório a conferência das tabelas de dados e a identificação dos sons e das músicas, sem converter nem copiar nada deles ([ADR 0042](adr/0042-conversao-offline-pelo-dev.md)). Na instalação do dono, todos os números bateram com a central, sem nenhuma falha. Cada um dos 13 alvos de fuzzing do M1 rodou 1 hora sem falha, na nuvem do GitHub ([a hora de fuzzing](setup/DEV.md#a-hora-de-fuzzing)). Entraram também a checagem da etiqueta de cada critério ([P-0050](PROPOSALS.md)) e a segunda rodada dos testes de memória com a placa ([P-0051](PROPOSALS.md)). Com ela, o M1 está fechado.

- **Fatia 8, o mapa em 2D** (M2, parte 2): [spec](../specs/0008-mapa-em-2d/spec.md) e [report](../specs/0008-mapa-em-2d/report.md). O `muimport` lê os atributos dos mapas da instalação e os converte para o cache, num formato novo da engine, a grade de células ([ADR 0054](adr/0054-grade-de-celulas-e-resultado-novo-do-indice.md)), e o `MuClient --authoring --map` mostra o mapa visto de cima, com os atributos de cada célula, o personagem e os objetos em volta, ao vivo ou numa gravação. Na instalação do dono, as 59 grades foram convertidas sem falha e bateram com a medição da central, e a ferramenta ficou 10 minutos no OpenMU local sem queda. Entraram também a primeira área do Kit, a grade com a regra de andar; a vigia das áreas do Kit e do módulo MU ([P-0037](PROPOSALS.md), [ADR 0053](adr/0053-areas-declaradas-e-vigiadas.md)); as checagens dos números do jogo ([P-0056](PROPOSALS.md)) e da terceira cópia de uma função ([P-0057](PROPOSALS.md)); as leituras do `muimport` sem código repetido ([P-0055](PROPOSALS.md)); e o `verify` mais rápido, com os testes em paralelo ([P-0060](PROPOSALS.md) e [P-0061](PROPOSALS.md)).

- **Fatia 9, o andar** (M2, parte 2): [spec](../specs/0009-andar/spec.md) e [report](../specs/0009-andar/report.md). Na ferramenta do mapa, um clique com o botão direito manda o personagem andar até a célula, com o A\* do Kit, a previsão e a correção do servidor ([ADR 0056](adr/0056-andar-do-personagem.md)), e os outros andam passo a passo. A gravação `.mucap` passou para a versão 2, com as ordens de andar ([ADR 0055](adr/0055-comandos-no-contrato-e-mucap-2.md)). No OpenMU local, o personagem andou 30 minutos seguidos sem queda, sem nenhuma correção e sem nenhum aviso no log do servidor, e cada um dos 8 alvos de fuzzing que faltavam rodou 1 hora sem falha. Entraram também o comando para rodar um teste só, com o jeito errado bloqueado ([P-0072](PROPOSALS.md)), o passo a passo do dono rodado antes pela IA ([P-0070](PROPOSALS.md)), o resumo dos tempos de quadro escrito pelo programa ([P-0071](PROPOSALS.md)) e os outros consertos aceitos na retrospectiva da fatia 8. Com ela, o M2 está fechado.

## Agora

Nenhuma fatia em andamento. Primeiro vem o `/consolidar`, pela escolha do dono. Depois, a próxima é a fatia 10, o chão de Lorencia em 3D, que começa pelo `/planejar`.

## Próximas

### Fase 1: do zero a jogável

A ordem segue o [ADR 0032](adr/0032-rede-antes-do-importador.md): a rede do M2 vem antes do M1, e o M2 fica dividido em duas partes. Só a segunda parte depende do ImGui e do importador do M1.

A parte 1 do M2 está feita, com a fatia 1 (a rede até o mundo) e a fatia 2 (a gravação `.mucap` e o replay). O M1 está fechado, com as fatias 3 (o importador de modelos e texturas), 4 (o visualizador), 5 (o ImGui e a casca das ferramentas de autoria), 6 (as classes e os 20 monstros) e 7 (as alturas, as tabelas, os áudios e a hora de fuzzing).

O M2 também está fechado, com a parte 2 em duas fatias, pela escolha do dono na retrospectiva da fatia 7: a 8 (o mapa em 2D), que veio antes porque o servidor recusa um passo numa célula bloqueada, e a 9 (o andar).

O próximo marco é o M3, em mais de uma fatia. A primeira foi escolhida pelo dono na retrospectiva da fatia 9:

- **a fatia 10, o chão de Lorencia em 3D:** o `muimport` lê o arquivo do chão e a luz do mapa, e o chão aparece com as texturas, a luz e a câmera do jogo, com o mouse acertando a célula. Ela só começa depois de a central descrever o arquivo do chão. Traz também os consertos e as checagens aceitos nessa retrospectiva, que estão em "Processadas" nas [propostas](PROPOSALS.md);
- **depois dela,** os objetos do mapa, as luzes dinâmicas e a cena comparada com o original. A divisão exata é decidida na retrospectiva da fatia 10.

| Marco | Tamanho | O que entrega, do ponto de vista de quem testa | Investigar antes (central) |
|---|---|---|---|
| **M3 Mundo 3D estático** | G | Lorencia em 3D, igual ao original no modo Classic: a cena passa na comparação de imagem e o picking acerta a célula em 100 pontos de teste | o arquivo do chão (`.map`) e o dos objetos (`.obj`), byte a byte; as texturas de cada tipo de chão e como elas se misturam; os modelos dos objetos de Lorencia; a água, a grama e o céu (agentes `formatos` e `render`). O perfil de luz e a névoa já têm resposta: no modo Classic, os dois ficam desligados |
| **M4 Personagens e movimento online** | GG | Andar por Lorencia conectado, vendo outros jogadores e monstros, cada um com a própria velocidade de animação; trocar de mapa 50 vezes sem vazar nada. O teste no laboratório define de quem são os atributos usados nos outros jogadores ([ADR 0037](adr/0037-dados-do-jogo-e-animacoes.md)) | se o ataque de outro jogador segue os atributos do jogador local (teste no laboratório), sockets dos monstros, ritmo do andar com itens de velocidade (agentes `render` e `gameplay`) |
| **M5 Combate e VFX base** | G | Matar monstros e pegar o que cai: 10 minutos de caça sem nenhum ataque descartado pelo servidor | efeitos do golpe básico e das primeiras skills, números de dano, morte e drop (agentes `render` e `gameplay`) |
| **M6 UI núcleo** | G | Jogar sem a interface de depuração: criar personagem, entrar, caçar, organizar o inventário e conversar só pela UI | layout de cada janela, textos e ícones (agente `interface`) |
| **M7 Fechamento da Fase 1** | M | Áudio de paridade, com o catálogo próprio da primeira área jogável, os áudios copiados pelo `muimport` e testados até o fim, e as 3 músicas em Ogg tocando e recomeçando, com o fuzzing do leitor sem falha ([ADR 0039](adr/0039-audio-com-catalogo-proprio.md)); configurações, reconexão, relatório de falhas, medição completa dos orçamentos e build de jogador limpo | a música de cada mapa, zona e evento da primeira área jogável, e os sons que ela usa (agente `interface`). À parte, o dono decide sobre o leitor de Ogg Vorbis depois dos testes |

### ★ Ponto de decisão

Antes da Fase 2, um ADR novo responde por escrito:

1. A arquitetura aguentou? Qual decisão precisa mudar?
2. Qual é a velocidade real de entrega, e o que ela diz sobre a Fase 2?
3. A paridade P0–P2 foi atingida? Onde não foi, por quê?

## Depois

Fase 2, conteúdo. A ordem é revista no ponto de decisão.

- **M8 Itens (G):** aparência completa de itens, pilhas de reflexo por nível, asas, brilho de excelentes, conjuntos.
- **M9 Skills (GG):** skills e efeitos por classe, o catálogo por prioridade de uso.
- **M10 Buffs, tecido, pets, montarias, fauna e clima (GG).**
- **M11 Eventos (GG):** Blood Castle, Devil Square, Chaos Castle, Kalima, Kanturu, Crywolf, Castle Siege e os demais.
- **M12 Social e economia (GG):** party, guild, amigos, chat, troca, loja pessoal, baú, NPCs de loja, mix.
- **M13 Helper, Master Tree e quests (G).**
- **M14 Enhanced Look (G):** os 7 recursos do Enhanced do MuMain (filtragem de textura, iluminação aprimorada, luzes dinâmicas, luz do sol com nuvens, light mood, pós-processamento com bloom, LUT e AO, antialiasing), os ambientes por mapa e os ajustes do jogador. À parte, a opção "Áudio 3D". Investigar antes: as fórmulas e os valores do Enhanced (agentes `render` e `interface`) e, de novo, o defeito do D3D12.
- **M15 Autoria completa e mods (G):** editor de mapa e de dados, mods com glTF.

Quando uma fatia depende de algo que ainda não existe, uma fatia de fundação técnica entra antes dela.
