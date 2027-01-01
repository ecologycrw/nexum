# Decisões de arquitetura (ADRs)

Cada ADR registra uma decisão importante, o motivo e as alternativas. Um ADR aceito não é editado: se a decisão mudar, um ADR novo o substitui e diz isso no front matter (`substitui` / `substituida-por`). O modelo fica em `templates/adr.md`.

**Quando criar um ADR:**

- para cada decisão do próprio Nexum (o ambiente, o fluxo, a ordem do roteiro, uma escolha que a spec não faz);
- para cada desvio da [especificação de referência](../referencia/README.md): o Nexum decidiu diferente de uma D-xx;
- quando a spec muda uma decisão que já tem ADR aqui: um ADR novo substitui o antigo, como os 0029 a 0031, os 0036 a 0039 e o 0057;
- uma decisão nova da spec que o Nexum só segue não ganha ADR: os documentos a citam pelo número (D-xx).

Os ADRs 0001 a 0020 são as decisões D-01 a D-20 da [especificação de referência](../referencia/README.md), adotadas uma por uma, e os 0021 a 0028, quase todos, as do ambiente de desenvolvimento. Os seguintes são versões novas de uma D-xx, desvios da spec ou decisões do próprio Nexum: cada um diz no começo de onde vem, e a tabela mostra quem substituiu quem. Como cada decisão da spec virou um ADR, com os desvios, está no [README da referência](../referencia/README.md#como-a-spec-virou-o-nexum).

O que a tabela não mostra:

- **uma exceção à regra acima:** o ADR 0046 registra a revisão dos textos que o dono fez em 2026-12-03, também nos ADRs aceitos;
- **ADRs que mudam só um ponto de outro, sem substituí-lo:** os 0040 e 0043, a organização das pastas do 0022; o 0048, o lugar onde os shaders do 0029 são compilados; e o 0049, o dono do ImGui nos 0013 e 0033;
- **onde o 0059 para:** ele fala do que a engine carrega. A carga do chão de um mapa junta as contas do Kit e as regras do MU, que a engine não conhece, e por isso fica no módulo MU, como o plano da fatia 10 diz ([AssetLoading](../modules/asset-loading.md#como-usar));
- **uma mudança sem ADR:** o 0024 diz que o `/fechar` abre o PR. Desde a P-0019, quem o abre é o `/implementar`, em rascunho, e, desde a P-0049, ele sai do rascunho na `/retrospectiva` ([WORKFLOW](../WORKFLOW.md)).

| ADR | Decisão | Status |
|---|---|---|
| [0001](0001-caminho-b-sala-limpa.md) | Caminho B, engine do zero em sala limpa | aceita |
| [0002](0002-tres-camadas.md) | Três camadas, engine, kit do gênero e módulo MU | aceita |
| [0003](0003-linguagem-build-e-dependencias.md) | Linguagem, build e dependências | aceita |
| [0004](0004-sdl3-e-sdl-gpu.md) | Plataforma e GPU com SDL3 e SDL GPU | substituída pelo 0029 |
| [0005](0005-tick-fixo-de-25-hz.md) | Tick fixo de 25 Hz com desenho interpolado | aceita |
| [0006](0006-modelo-de-threads.md) | Modelo de threads | aceita |
| [0007](0007-mundo-entidades-e-handles.md) | Mundo com entidades, componentes e handles | aceita |
| [0008](0008-conversao-offline-de-assets.md) | Assets convertidos offline para formatos próprios | substituída pelo 0036 |
| [0009](0009-render-forward-e-classic.md) | Render forward com passes fixos e Classic em espaço gama | substituída pelo 0030 |
| [0010](0010-rede-adaptador-em-camadas.md) | Rede com adaptador em camadas, codec gerado e dialeto 106.3 | aceita |
| [0011](0011-interface-rmlui-640x480.md) | Interface com RmlUi e base 640x480 | aceita |
| [0012](0012-audio-paridade-primeiro.md) | Áudio com paridade primeiro | substituída pelo 0031 |
| [0013](0013-ferramentas-de-autoria-em-imgui.md) | Ferramentas de autoria em ImGui dentro da engine | aceita |
| [0014](0014-qualidade-e-paridade-medida.md) | Qualidade com testes, paridade medida e CI | aceita |
| [0015](0015-aleatoriedade-deterministica.md) | Aleatoriedade determinística | aceita |
| [0016](0016-dados-do-jogo.md) | Dados do jogo | substituída pelo 0037 |
| [0017](0017-seguranca-modelo-honesto.md) | Segurança com um modelo honesto | aceita |
| [0018](0018-configuracao-logs-e-diagnostico.md) | Configuração, logs e diagnóstico | aceita |
| [0019](0019-convencoes.md) | Convenções do mundo e do código | substituída pelo 0038 |
| [0020](0020-conteudo-original-e-distribuicao.md) | Conteúdo original e distribuição | substituída pelo 0041 |
| [0021](0021-repositorio-publico-mit.md) | Repositório público com licença MIT | aceita |
| [0022](0022-organizacao-do-repositorio.md) | Organização do repositório em Engine, Kit, Games e Tools | aceita |
| [0023](0023-arquivos-e-includes-em-pascalcase.md) | Arquivos C++ e pastas de include em PascalCase | aceita |
| [0024](0024-fluxo-git.md) | Fluxo Git com merge só pelo dono e começo em modo local | aceita |
| [0025](0025-ferramentas-de-verificacao.md) | Ferramentas de verificação | aceita |
| [0026](0026-documentacao-como-memoria.md) | Documentação como memória do projeto | aceita |
| [0027](0027-central-de-conhecimento-e-sala-limpa.md) | Central de conhecimento em sessão separada e sala limpa vigiada | aceita |
| [0028](0028-prova-visual-e-paridade.md) | Prova visual e paridade visual | aceita |
| [0029](0029-sdl3-e-sdl-gpu.md) | Plataforma e GPU com SDL3 e SDL GPU, com o Vulkan como padrão no Windows | aceita |
| [0030](0030-render-forward-classic-e-enhanced.md) | Render forward com passes fixos, Classic em espaço gama e o Enhanced do MuMain como referência | substituída pelo 0057 |
| [0031](0031-audio-paridade-primeiro-e-audio-3d.md) | Áudio com paridade primeiro e o Áudio 3D como opção à parte | substituída pelo 0039 |
| [0032](0032-rede-antes-do-importador.md) | A rede antes do importador, com o M2 dividido em duas partes | aceita |
| [0033](0033-dono-de-cada-biblioteca-externa.md) | O módulo dono de cada biblioteca externa e os tipos de vocabulário | aceita |
| [0034](0034-packetgen-em-python-no-build.md) | O gerador do codec (packetgen) em Python, rodando no build | aceita |
| [0035](0035-adaptador-de-servidor-gravacao-e-replay.md) | O adaptador de servidor, e a gravação e o replay no módulo MU | aceita |
| [0036](0036-conversao-offline-por-etapas.md) | Assets convertidos offline, com as tabelas por etapas e os áudios copiados | substituída pelo 0042 |
| [0037](0037-dados-do-jogo-e-animacoes.md) | Dados do jogo, com os dados de animação em JSON próprio | aceita |
| [0038](0038-convencoes-mao-direita-e-euler.md) | Convenções do mundo e do código, com a mão direita e a ordem de Euler | aceita |
| [0039](0039-audio-com-catalogo-proprio.md) | Áudio com paridade primeiro, catálogo próprio e o leitor de Ogg Vorbis a decidir | aceita |
| [0040](0040-pasta-de-dados-do-modulo-mu.md) | A pasta de dados do módulo MU | aceita |
| [0041](0041-assets-por-conta-do-dev.md) | Assets e distribuição por conta do dev de cada jogo | aceita |
| [0042](0042-conversao-offline-pelo-dev.md) | Assets convertidos offline pelo dev, com as tabelas por etapas e os áudios copiados | aceita |
| [0043](0043-ferramentas-de-cada-jogo.md) | As ferramentas de cada jogo em Games/<Jogo>/Tools | aceita |
| [0044](0044-formatos-do-cache-e-bibliotecas-do-importador.md) | Os três formatos do cache, o KTX2 sem a KTX-Software e as bibliotecas do importador | aceita |
| [0045](0045-recusa-dos-modelos-da-versao-0x0e.md) | A recusa dos modelos da versão 0x0E | aceita |
| [0046](0046-revisao-dos-textos-pelo-dono.md) | A revisão dos textos feita pelo dono em 2026-12-03 | aceita |
| [0047](0047-shaders-compilados-pelo-dev.md) | Os shaders compilados pelo dev e gravados no repositório | substituída pelo 0048 |
| [0048](0048-shaders-compilados-no-windows.md) | Os shaders compilados pelo dev no Windows e gravados no repositório | aceita |
| [0049](0049-imgui-no-engine-authoring.md) | O ImGui no módulo Engine/Authoring, só no build de desenvolvimento | aceita |
| [0050](0050-dados-dos-personagens-e-dos-monstros.md) | Os dados dos personagens e dos monstros, e a biblioteca yyjson para ler JSON | aceita |
| [0051](0051-regras-de-escolha-das-chaves-no-engine-animation.md) | As três regras de escolha das chaves no Engine/Animation, como o modelo de pose do Classic | aceita |
| [0052](0052-grade-de-alturas-e-valores-novos-do-indice.md) | A grade de alturas do cache, dois valores novos no índice e a versão 2 da conversão | aceita |
| [0053](0053-areas-declaradas-e-vigiadas.md) | As áreas do Kit e de cada jogo, declaradas num arquivo e vigiadas por uma checagem | aceita |
| [0054](0054-grade-de-celulas-e-resultado-novo-do-indice.md) | A grade de células do cache e o resultado "células" no índice, sem mudar a versão da conversão | aceita |
| [0055](0055-comandos-no-contrato-e-mucap-2.md) | O comando de andar no contrato do servidor e a versão 2 da gravação | aceita |
| [0056](0056-andar-do-personagem.md) | O que o andar do personagem faz de diferente do cliente original | aceita |
| [0057](0057-render-forward-e-luz-das-encostas.md) | Render forward com passes fixos, o Classic com a luz das encostas à escolha e o Enhanced do MuMain como referência | aceita |
| [0058](0058-grade-do-chao-e-versao-3-da-conversao.md) | A grade do chão do cache e a versão 3 da conversão | aceita |
| [0059](0059-carga-num-modulo-proprio.md) | A carga dos arquivos num módulo próprio, o Engine/AssetLoading | aceita |
