# Decisões de arquitetura (ADRs)

Cada ADR registra uma decisão importante, o motivo e as alternativas. Um ADR aceito não é editado: se a decisão mudar, um ADR novo o substitui e diz isso no front matter (`substitui` / `substituida-por`). O modelo fica em `templates/adr.md`.

**Quando criar um ADR:**

- para cada decisão do próprio Nexum (o ambiente, o fluxo, a ordem do roteiro, uma escolha que a spec não faz);
- para cada desvio da [especificação de referência](../referencia/README.md): o Nexum decidiu diferente de uma D-xx;
- quando a spec muda uma decisão que já tem ADR aqui: um ADR novo substitui o antigo, como os 0029 a 0031 e os 0036 a 0039;
- uma decisão nova da spec que o Nexum só segue não ganha ADR: os documentos a citam pelo número (D-xx).

Os ADRs 0001 a 0020 são as decisões D-01 a D-20 da [especificação de referência](../referencia/README.md), adotadas uma por uma. Os ADRs 0021 a 0028 são decisões do Nexum, a maioria sobre o ambiente de desenvolvimento. Os ADRs 0029 a 0031 trazem as versões novas de D-04, D-09 e D-12, depois que a spec reescreveu o Enhanced. O ADR 0032 muda a ordem do roteiro da Parte VI: a rede do M2 vem antes do M1. O ADR 0033 dá um dono a cada biblioteca externa. O ADR 0034 põe o gerador do codec, o `packetgen`, em Python, rodando no build. O ADR 0035 põe o adaptador de servidor entre o protocolo e o jogo, e a gravação e o replay no módulo MU. Os ADRs 0036 a 0039 trazem as versões novas de D-08, D-16, D-19 e D-12, nessa ordem, e o 0039 substitui o 0031. O ADR 0040 cria a pasta de dados do módulo MU, uma exceção ao ADR 0022. Os ADRs 0041 a 0043 são decisões do Nexum sobre os assets e as ferramentas: o 0041 substitui o 0020, o 0042 substitui o 0036, e o 0043 põe as ferramentas de cada jogo na pasta dele, outra exceção ao ADR 0022. Os ADRs 0044 e 0045 vêm da fatia 3, o importador: o 0044 define os três formatos do cache, deixa as texturas sem compressão até o M3 e escolhe as bibliotecas do importador, e o 0045 recusa os modelos da versão `0x0E`, um desvio da IV.5. O ADR 0046 registra a revisão dos textos que o dono fez em 2026-12-03, inclusive nos ADRs aceitos, uma exceção à regra acima. O ADR 0047, da fatia 4, põe os shaders compilados pelo dev e gravados no repositório, um desvio do "no build" da D-04 que muda só esse ponto do ADR 0029. O ADR 0048, da retrospectiva da fatia 4, substitui o 0047: as ferramentas de shader ficam só no Windows, porque os termos da Microsoft no pacote do DXC permitem o uso só no Windows. O ADR 0049, da fatia 5, põe o ImGui num módulo novo, o `Engine/Authoring`, só no build de desenvolvimento, e não no `Engine/Debug`: um desvio da III.2 que muda só o dono do ImGui nos ADRs 0013 e 0033. O ADR 0050, da fatia 6, escolhe o `yyjson` como a biblioteca JSON, no lugar que o ADR 0033 reservou no `Engine/Core`, atrás de um leitor neutro: um desvio do Apêndice D, que cita outras duas. Ele também registra os dados dos personagens e dos monstros, no arquivo `Games/MuOnline/Data/characters.json`: além dos dados de animação do ADR 0037, os dados de desenho dos monstros e as peças de cada forma, com a mesma regra. O ADR 0051, também da fatia 6, registra as três regras de escolha das chaves que vieram do original (o atraso de uma chave, a amostra depois de um salto e o período N − 1 com a trava) como o modelo de pose do Classic no `Engine/Animation`, sem mudar código: outra pose, no Enhanced ou em outro jogo, pede uma escolha nova.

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
| [0030](0030-render-forward-classic-e-enhanced.md) | Render forward com passes fixos, Classic em espaço gama e o Enhanced do MuMain como referência | aceita |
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
