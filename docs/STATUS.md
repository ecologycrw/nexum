---
fase: em-andamento
spec-atual: 0004
branch: fatia/0004-visualizador
atualizado-em: 2026-12-05
---

# Status

## Agora

**Fatia 4 em andamento: o visualizador de modelos** ([spec](../specs/0004-visualizador/spec.md) e [plano](../specs/0004-visualizador/plan.md)), na branch `fatia/0004-visualizador`. É a segunda fatia do M1. No modo de autoria, o `MuClient` vai carregar um modelo do cache convertido, desenhá-lo com as texturas e tocar as animações dele, comandado pelo teclado e pelo mouse. A fatia traz o VFS, os workers (`Engine/Jobs`), as animações (`Engine/Animation`) e o desenho de modelos com shaders próprios, e a janela deixa de abrir preta ([P-0010](PROPOSALS.md)). Também entram a [P-0031](PROPOSALS.md), a [P-0033](PROPOSALS.md), a [P-0005](PROPOSALS.md) e a [P-0004](PROPOSALS.md). O dono aprovou a spec em 2026-12-05, com as 7 decisões: o ImGui fica para a fatia 5; os shaders são compilados pelo dev e gravados no repositório (o ADR 0047 vem na fatia); a luz e os materiais do visualizador são provisórios, até o M3; e o cartão de teste continua como a tela do `MuClient` sem `--authoring` até o M3 ([TD-0014](TECH_DEBT.md)). O andamento das tarefas fica no `tasks.md` da fatia.

**A fatia 3, o importador de modelos e texturas,** está na `main` desde 2026-12-05 ([PR #17](https://github.com/ecologycrw/nexum/pull/17), [report](../specs/0003-importador/report.md)). O `muimport` grava o cache convertido com um relatório e exporta glTF, e nos arquivos reais todos os números batem com a central. As páginas dela são [Assets](modules/assets.md), [MU: Assets](modules/mu-assets.md) e [MuImport](modules/muimport.md), e os ADRs são o 0044, o 0045 e o 0046.

**Os arquivos reais:** o dono liberou uma pasta no computador dele, e o caminho fica fora do repositório. Só o `muimport` e os testes dele os leem, e só `.bmd`, `.OZJ` e `.OZT`. Os arquivos de texto da pasta (como `.json`, `.rml`, `.rcss`, `.md`, `.txt` e `.ini`) podem ser do MuMain e **não devem ser abertos**. O visualizador lê só o cache convertido (INV-08). Nada dessa pasta, nem as capturas dos modelos reais, entra no repositório (INV-17).

As fatias 0 (Fundação, marco M0), 1 (a rede até o mundo), 2 (a gravação e o replay) e 3 (o importador) estão na `main`, assim como as faxinas da documentação (PRs #7, #9, #10, #15 e #16), a cópia da spec de referência ([P-0025](PROPOSALS.md) e [P-0027](PROPOSALS.md)) e os assets por conta do dev de cada jogo ([P-0026](PROPOSALS.md), ADRs 0041 a 0043). A conta de máquina é, por enquanto, a `lemuria-ci-dev` ([TD-0009](TECH_DEBT.md)).

## Próxima ação

1. `/implementar` da fatia 4: cria o `tasks.md`, abre o PR em rascunho e começa pelas correções aceitas (a primeira é a P-0031).
2. Antes do M3, o dono leva à central quatro perguntas sobre o desenho dos modelos (agente `render`), registradas no [plano da fatia 4](../specs/0004-visualizador/plan.md#suficiência-das-descrições): como o original ilumina um modelo no Classic; como uma malha com textura `.OZT` é misturada (o recorte e o limite, ou a mistura pelo alfa, e a profundidade); o valor do `blendMeshLight` num desenho comum, e se o brilho grava a profundidade; e qual rotação fica quando o NLERP pula a mistura.
3. Antes da fatia que animar os 20 monstros, o dono leva à central a escolha dos 20 monstros do M1 e as exceções de velocidade e de modo de fim de cada um (agentes `formatos` e `render`).
4. Em paralelo, sem pressa: levar à central o bloco 3 (as pontas soltas da IV.12 e do Apêndice G).
5. Em paralelo, o dono pede ao suporte do GitHub a revisão da conta `nexum-ci-dev`. Quando ela for liberada, a conta provisória sai e o PR #1, escondido junto com a conta, é fechado sem merge.

## Bloqueios

Nenhum. Os dois da T27 (o NaN do `Item/dark_05.bmd` e os nomes de ossos em CP949) foram resolvidos em 2026-12-04, com as respostas da central e as decisões do dono.

## Histórico

| Data | O que aconteceu |
|---|---|
| 2026-11-20 | Plano da preparação aprovado pelo dono, com Git só local, leitura do OpenMU liberada, MuMain bloqueado e licença MIT |
| 2026-11-20 | Spec do Caminho B copiada da central para `docs/referencia/`, e as decisões D-01 a D-20 adotadas como ADRs |
| 2026-11-20 | Preparação concluída na branch `preparacao/ambiente`: documentos, esqueleto, checagens, hooks do Git, CI e ambiente de IA |
| 2026-11-20 | Conta de máquina `nexum-ci-dev`, chave de assinatura e hooks do Git configurados pelo dono; os commits anteriores, do modo local, ficam sem assinatura |
| 2026-11-20 | Repositório publicado (`ecologycrw/nexum`), `main` enviada com a regra desligada por um instante e protegida de novo, e PR #1 aberto |
| 2026-11-20 | A `nexum-ci-dev` aparece restrita pelo GitHub: perfil e PR #1 escondidos do público, nenhuma execução da CI, commits assinados sem verificação e a conta não aparece na busca de colaboradores. Os 4 commits do modo local, sem assinatura, também impediriam o merge do PR #1 |
| 2026-11-20 | O dono adotou a `lemuria-ci-dev` como conta de máquina provisória. A preparação foi para a branch `preparacao/publicacao` num único commit assinado, sem reescrever o histórico da `preparacao/ambiente`, e o PR #2 substitui o #1 |
| 2026-11-20 | CI do PR #2 verde nos 10 checks, pela primeira vez em Linux (Clang e GCC) e macOS; o dono aprovou e fez o squash merge na `main` |
| 2026-11-20 | Propostas P-0001 (separar os jogos em repositórios próprios) e P-0002 (conferir se a descrição da central basta) registradas a pedido do dono; a P-0002 foi adotada logo em seguida |
| 2026-11-20 | A central reescreveu o Enhanced da spec a partir da doc oficial do MuMain. A pedido do dono, a cópia em `docs/referencia/` foi trocada inteira, os ADRs 0029 a 0031 substituíram os 0004, 0009 e 0012, e o VISUAL, a VISÃO, o ROADMAP, o glossário e o TD-0005 foram atualizados |
| 2026-11-20 | O dono fez o merge do PR #3 (proposta P-0002) e do PR #4 (a spec com o Enhanced reescrito) |
| 2026-11-20 | Spec da fatia 0 (Fundação) aprovada pelo dono, com o Tracy, as mudanças nas travas e a lista de requisitos do SDL GPU na VISÃO. O SDL 3.4.20 ainda tem o defeito do D3D12 (SDL #16369, correção prevista para o 3.6.0), e o Vulkan segue como padrão no Windows |
| 2026-11-21 | Fatia 0: as 17 tarefas concluídas e a revisão independente feita, sem achados críticos, com 2 importantes e 9 menores. As correções vão até o commit `3444b67` |
| 2026-11-21 | Fatia 0 fechada: report com a prova dos 13 critérios, as páginas dos módulos em `docs/modules`, e o PR #5 pronto para o teste do dono |
| 2026-11-21 | Teste do dono: tudo certo. A janela preta por uns 0,7 s no início virou a proposta P-0010 |
| 2026-11-22 | A central escreveu a spec de protocolo do cliente 106.3 e a spec dos atributos de terreno, a pedido do dono, e corrigiu 3 trechos da spec de referência |
| 2026-11-25 | Retrospectiva da fatia 0: o M2 foi dividido, e a parte 1 vem antes do M1 (ADR 0032); a cópia da spec foi trocada (P-0011); as propostas P-0004, P-0005, P-0010 e P-0011 foram aceitas |
| 2026-11-25 | O dono fez o squash merge do PR #5: a fatia 0 está na `main`. O contêiner e o volume `nexum-linux-ci` do Docker foram apagados no mesmo dia |
| 2026-11-25 | Faxina da documentação a partir da revisão trazida pelo dono: ADR 0033 (o dono de cada biblioteca externa), os itens provisórios TD-0022 a TD-0024, as skills sem o modo local, a checagem `cpp-rules` aceitando o `#include <new>` e o filtro morto da etiqueta `gpu` removido dos presets |
| 2026-11-25 | O dono fez o squash merge do PR #7 (a faxina da documentação) |
| 2026-11-25 | Consolidação do ambiente da IA (P-0012): a saída curta do `verify`, o `tasks.md` com tarefas curtas, as specs longas lidas por seção, cada regra com um único dono e ADR novo só para decisões próprias e desvios da spec. O dono fez o squash merge do PR #9 |
| 2026-11-25 | Consolidação dos achados de uma auditoria externa trazida pelo dono (P-0013): o clang-tidy passou a recusar variáveis globais que podem mudar, a retrospectiva e a consolidação revisam os destinos quando a ordem dos marcos muda, o dono lê o resumo de segurança antes de cada merge e entrou o TD-0025. A P-0014 ficou aberta para a parte 1 do M2 |
| 2026-11-25 | O dono fez o squash merge do PR #10 (P-0013) |
| 2026-11-25 | Spec da fatia 1 (A rede até o mundo, M2 parte 1) aprovada pelo dono, com a parte 1 do M2 em duas fatias, o OpenMU 0.10.1 fixado pela impressão digital, só os vetores escritos nos documentos da central, o número de série `NEXUM-CLIENT-001`, o TD-0015 dentro da fatia, o Asio e o ADR 0034 (o `packetgen` em Python) |
| 2026-11-26 | Fatia 1: tarefas T01 a T10 feitas. O PR #11 foi aberto em rascunho, a pedido do dono, para a CI rodar no Linux e no macOS. A primeira CI achou uma conversão de sinal num teste de fuzzing e a análise estática sem os cabeçalhos gerados (o `tidy` do `scripts/dev.py` passou a compilar antes, com o "sim" do dono). Depois das duas correções, os 10 checks passaram |
| 2026-11-26 | Fatia 1: as 18 tarefas feitas. O `MuClient` entrou no OpenMU 0.10.1 local, sem modificações, ficou 3 minutos no mundo com 9 pings e recusou a senha errada, sem nenhum erro no log do servidor. A documentação da fatia foi atualizada, e o TD-0015, o TD-0020 e o TD-0023 saíram |
| 2026-11-26 | Revisão independente da fatia 1: nenhum achado crítico, 1 importante e 12 menores. O importante (o teste do checksum) e cinco menores foram corrigidos; quatro menores entraram no TD-0028 e no TD-0032 ou viraram o TD-0036 e o TD-0037; três ficam para o `/fechar`. As correções vão até o commit `18b8420` |
| 2026-11-26 | Fatia 1 fechada: report com a prova dos 15 critérios, a contagem dos vetores (100% em cada grupo), a checklist de sala limpa e a medição de 30 minutos no mundo com a janela minimizada. O PR #11 saiu do rascunho para o teste do dono |
| 2026-11-26 | Teste do dono da fatia 1: tudo passou, e a CI ficou verde nos 10 checks |
| 2026-11-26 | Retrospectiva da fatia 1: a próxima é a fatia 2 (a gravação `.mucap` e o replay). A escada de erros trouxe a P-0019 (o PR em rascunho desde a lista de tarefas) e a P-0020 (o teste de recusa confere o motivo, e os testes de risco são sabotados), aplicadas. A P-0015 e a P-0018 foram aceitas para a fatia 2, e a P-0017 para o M7. A P-0014 fechou com a medição do custo da fatia |
| 2026-11-26 | O dono fez o squash merge do PR #11: a fatia 1 está na `main` |
| 2026-11-26 | Spec da fatia 2 (A gravação e o replay, M2 parte 1) aprovada pelo dono, com o adaptador de servidor (P-0018, ADR 0035), o formato `.mucap` versão 1, a gravação e o replay só no build de desenvolvimento e no módulo MU, a gravação na memória até o fim (16 MiB), a gravação de referência do OpenMU local e a trava dos `NOLINT` (P-0015) |
| 2026-11-27 | Fatia 2: as 16 tarefas feitas. O `MuClient` gravou 60 s no OpenMU 0.10.1 local, com a `test1Dk` entrando na visão e saindo, e o replay da gravação, com o servidor desligado, conferiu cada tick e ponto de controle e mostrou as mesmas linhas do mundo. A gravação de referência de 20 s está no repositório e é reproduzida nos 3 sistemas. Saiu o TD-0037; entraram o TD-0038 e o TD-0039 |
| 2026-11-27 | Revisão independente da fatia 2: nenhum achado crítico ou importante, e 11 menores. Cinco foram corrigidos (o replay interrompido passa a terminar com erro, os textos do cabeçalho da gravação são conferidos, um teste confere o motivo exato, e a página e a licença da gravação de referência); um virou o TD-0040, um virou a P-0022, três ficam para o report e um espera o "sim" do dono no `/fechar`. As correções vão até o commit `a97dc54` |
| 2026-11-27 | Fatia 2 fechada: report com a prova dos 13 critérios, a medição de 60 s e a checklist de sala limpa. O teste que grava e reproduz passou de novo no OpenMU local, com o código final. O ROADMAP deixou de citar o TD-0037, com o "sim" do dono, e o PR #12 saiu do rascunho para o teste do dono |
| 2026-11-27 | Teste do dono da fatia 2: tudo passou, os passos do report e a CI verde nos 10 checks |
| 2026-11-27 | Retrospectiva da fatia 2: a próxima é a fatia 3, o importador do M1. A escada de erros não trouxe regra nova: o campo que o MSVC deixou passar foi pego pela CI do PR em rascunho (P-0019), e o teste de recusa sem o motivo exato, terceira ocorrência, virou a P-0023 (rever os testes de antes da regra), porque uma busca no texto não distingue um `Result` de um `std::optional`. A P-0021, a P-0023 e a P-0024 foram aceitas para a fatia 3, e a P-0022 para a parte 2 do M2. A P-0015 e a P-0018 ficaram como aplicadas, e o TD-0009 passou para o M1 |
| 2026-12-01 | O dono fez o squash merge do PR #12: a fatia 2 está na `main` |
| 2026-12-01 | A pedido do dono, a cópia da spec de referência foi trocada pela versão `f200d26` (P-0025). O dono aceitou as 4 recomendações: o `.att` na parte 2 do M2, os áudios copiados sem recodificar, a pasta `Games/MuOnline/Data/` só para JSON próprio e o limite dos números de animação. Entraram os ADRs 0036 a 0040. A `libvorbis` e a `libogg` ficaram só como candidatas |
| 2026-12-01 | O dono fez o squash merge do PR #13: a spec de referência na versão `f200d26` está na `main` |
| 2026-12-01 | A pedido do dono, a P-0026 foi consolidada: os assets por conta do dev de cada jogo, e o `MuImport` em `Games/MuOnline/Tools/`. Entraram os ADRs 0041 a 0043 e o TD-0041. As checagens ficam para a primeira tarefa da fatia 3. A auditoria geral não foi feita |
| 2026-12-01 | O dono fez o squash merge do PR #14: a P-0026 está na `main` |
| 2026-12-01 | Conferência da documentação depois do PR #14, a pedido do dono, por assunto e sem a auditoria geral: 5 trechos corrigidos, com o "sim" dele, no STATUS, no VISUAL e no README da referência |
| 2026-12-01 | O dono fez o squash merge do PR #15: as 5 correções da documentação estão na `main` |
| 2026-12-01 | A pedido do dono, a IA leu os 111 arquivos `.md` inteiros e os comparou com o código, sem a auditoria formal do `/consolidar`. Com o "sim" do dono, 13 correções foram aplicadas, e o `/planejar` passou a procurar também as propostas aceitas que ainda faltam fazer |
| 2026-12-01 | O dono fez o squash merge do PR #16: as 13 correções e a busca de propostas aceitas no `/planejar` estão na `main` |
| 2026-12-01 | O dono pediu o `/planejar` da fatia 3. A conferência de suficiência parou antes da spec: faltam na central a conta da pose dos ossos, o osso da normal e o sentido do V |
| 2026-12-01 | A central respondeu às cinco perguntas, com a mesma base do cliente (`c405ae907`). A pedido do dono, a IA conferiu as respostas: as 100 conferências de uma implementação própria bateram (exemplos, SHA-256 e somas das tabelas), e nada contradiz a cópia da spec de referência nem os ADRs. O bloqueio da spec da fatia 3 saiu. Sobraram dois ajustes para a central, só para o visualizador |
| 2026-12-01 | A central fez os dois ajustes: a fase do servidor nas regras dos monstros e as 11 peças de itens do `PartModels.json`. A IA conferiu: o achado e as specs concordam nos dois pontos, os exemplos novos fecham, e as posições do byte da fase (92 e 15) batem com os XML do OpenMU do repositório. O dono liberou uma pasta com arquivos reais e deixou o `/planejar` para uma sessão nova |
| 2026-12-01 | Spec da fatia 3 (O importador de modelos e texturas, M1) aprovada pelo dono, com as 10 decisões: a recusa da versão `0x0E` (ADR 0045), a `libjpeg-turbo`, a `glm` e a `cgltf`, os três formatos do cache (ADR 0044), as texturas sem compressão nem mipmaps até o M3, a organização do `MuImport`, as travas `scripts/checks/` e `vcpkg.json`, o uso dos arquivos reais, as duas ferramentas da Khronos e os destinos novos da P-0004, do TD-0025, do item 8 da P-0014 e do pacote de assets. As 36 conferências dos exemplos da central bateram |
| 2026-12-03 | A pedido do dono, a cópia da spec de referência foi trocada pela versão da central de 2026-12-03 (P-0027), com ajustes de texto. Nenhum ADR novo foi preciso |
| 2026-12-05 | Fatia 3: as 29 tarefas feitas. Nos arquivos reais da pasta liberada pelo dono, o `muimport` bateu com a central em todos os números (5.179 modelos, 5.828 `.OZJ` e 1.819 `.OZT` convertidos e as 13 recusas que o original também faz), sem falha, e dois caches feitos do zero ficaram iguais byte a byte. A fatia parou duas vezes para perguntar à central (um NaN numa chave e os nomes de ossos em CP949). As ferramentas da Khronos aprovaram as texturas e os modelos gravados, e a documentação ficou em dia |
| 2026-12-05 | Revisão independente da fatia 3, dividida entre três revisores: nenhum achado crítico, 3 importantes e 17 menores. Os dois importantes de código foram corrigidos, e o terceiro, o registro da revisão dos textos que o dono fez em 2026-12-03, virou o ADR 0046. As correções vão até o commit `f27d5e6` |
| 2026-12-05 | Fatia 3 fechada: report com a prova dos 17 critérios, a medição dos arquivos reais, as ferramentas da Khronos, a revisão dos testes de recusa e a checklist de sala limpa. A seção "Agora" do STATUS virou um resumo curto, e o tamanho do cache foi corrigido para 1,10 GiB. O PR #17 saiu do rascunho para o teste do dono |
| 2026-12-05 | Teste do dono da fatia 3: tudo passou, o `check`, as duas importações, a pasta errada e os três modelos no Blender, com as texturas e as animações. A CI do fechamento ficou verde nos 10 checks |
| 2026-12-05 | Retrospectiva da fatia 3: a próxima é a fatia 4, o visualizador do M1. A escada de erros trouxe três regras, aplicadas: os números medidos copiados da saída do comando (P-0032), a sabotagem com o teste recompilado e o caso certo falhando (P-0034) e o plano dizendo o que acontece quando um comando para no meio (P-0035). O código que passa no Windows e quebra no Linux voltou, e a CI do PR em rascunho o pegou antes da revisão (P-0019). A P-0031 e a P-0033 foram aceitas para a fatia 4. A P-0028 continua aberta, porque a queda não voltou, e a P-0030 entra no plano da fatia que criar o VFS |
| 2026-12-05 | O dono fez o squash merge do PR #17: a fatia 3 está na `main` |
| 2026-12-05 | Spec da fatia 4 (O visualizador de modelos, M1) aprovada pelo dono, com as 7 decisões: o ImGui na fatia 5; os shaders em HLSL compilados pelo dev com o `sdl3-shadercross` e gravados no repositório (ADR 0047), com o `sdl3-shadercross`, o `directx-dxc` e o `spirv-cross` só como ferramentas do dev; a luz e os materiais provisórios até o M3, com quatro perguntas para a central; as seis travas; o cartão de teste até o M3 (TD-0014); nenhuma mudança nos formatos nem no contrato de rede; e as pendências que entram, as que ficam no M1 e as que continuam abertas. Todas as descrições da central que a fatia reproduz passaram na conferência de suficiência |
