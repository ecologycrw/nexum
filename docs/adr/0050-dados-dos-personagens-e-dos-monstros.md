---
id: 0050
titulo: Os dados dos personagens e dos monstros, e a biblioteca yyjson para ler JSON
status: aceita
data: 2026-12-17
substitui:
substituida-por:
---

# ADR 0050: Os dados dos personagens e dos monstros, e a biblioteca yyjson para ler JSON

## Contexto

A fatia 6 ([spec](../../specs/0006-classes-e-monstros/spec.md)) traz o primeiro arquivo de dados próprio do jogo, o `Games/MuOnline/Data/characters.json`, na pasta que o [ADR 0040](0040-pasta-de-dados-do-modulo-mu.md) criou. Ele guarda a velocidade e o modo de fim de cada ação, como o [ADR 0037](0037-dados-do-jogo-e-animacoes.md) pede, e o Nexum ainda não tem quem leia JSON.

O ADR 0037 só fala dos dados de animação. Para abrir as 7 classes e os 20 monstros do M1, o visualizador precisa de outros dados que também não estão nos arquivos dos modelos: as 5 peças do corpo de cada forma, a ação de cada classe em cada estado e, nos monstros, o modelo, a pasta das texturas, a malha escondida, a malha de brilho com a força e o nível visual. A central os descreve nas specs das animações e de luz e materiais. As tabelas de texto que o cliente original usa para isso não podem ser lidas: elas podem ser do MuMain ([ADR 0027](0027-central-de-conhecimento-e-sala-limpa.md)).

O [ADR 0033](0033-dono-de-cada-biblioteca-externa.md) já reservou o lugar da biblioteca JSON: a pasta `Private/` do `Engine/Core`, por trás de um leitor neutro, que os dados, a configuração (M7) e o socket de automação usam. O [Apêndice D da spec](../referencia/especificacao-engine-propria-caminho-b.md#apêndice-d--dependências-e-licenças) prevê "nlohmann/json ou simdjson". Três candidatas estão na linha de base do vcpkg do projeto: o `yyjson` 0.13.0, o `simdjson` 5.1.1 e o nlohmann/json 3.12.0.

Um arquivo de dados é dado de fora (INV-12): quem o edita à mão pode errar, e ele pode chegar cortado ou estragado. O jogo não pode usar exceções (INV-14), e quem edita o arquivo precisa saber onde está o erro.

O dono aprovou as duas partes desta decisão junto com a spec da fatia 6, em 2026-12-17: a biblioteca (decisão 1) e o arquivo de dados (decisão 2).

## Decisão

1. **O `yyjson` 0.13.0 (MIT) é a biblioteca JSON do Nexum,** no lugar que o ADR 0033 reservou: só a pasta `Private/` e o `CMakeLists.txt` do `Engine/Core` o usam. O cabeçalho público do leitor não o mostra (INV-10).
2. **Só a leitura entra.** O pacote do vcpkg vem só com a leitura e com a conversão de números própria da biblioteca, que não depende do idioma do sistema (as opções `reader` e `fast-fp-conv`), sem a gravação e sem o JSON fora do padrão (comentários, vírgula sobrando, `NaN` e infinito). A gravação entra quando a configuração do M7 pedir, pela opção do próprio pacote, sem trocar de biblioteca.
3. **O leitor neutro do Core** (`Nexum/Core/Json.hpp`) é o único caminho até a biblioteca, e nenhuma função dele lança exceção (INV-14):
   - **a conferência antes da biblioteca** ([P-0046](../PROPOSALS.md)): o texto tem no máximo 1 MiB e é UTF-8 válido, sem o byte 0;
   - **o modo estrito:** sem comentários, sem vírgula sobrando e sem `NaN` nem infinito; um membro repetido num objeto é recusado;
   - **o motivo de cada recusa é do Nexum,** com a linha e a coluna contadas no texto, mesmo quando o erro vem da biblioteca;
   - **a vista de cada valor:** o tipo, o membro de um objeto pelo nome, os itens de uma lista em ordem, o número como `double` finito, o inteiro quando o número é inteiro, o texto e o verdadeiro ou falso. O documento lido é o dono da memória;
   - **um alvo de fuzzing,** o `nexum_core_json`, com as sementes rodando como teste nos três sistemas (INV-12).

   O detalhe está no [plano da fatia 6](../../specs/0006-classes-e-monstros/plan.md#o-leitor-de-json) e, a partir do fim dela, na página do módulo [`core`](../modules/core.md).
4. **Um desvio do Apêndice D:** a spec de referência cita duas bibliotecas JSON, e o Nexum usa uma terceira. O desvio está em "Ajustes feitos na adoção" da [cópia da spec](../referencia/README.md#ajustes-feitos-na-adoção). O dono no ADR 0033 não muda.
5. **O arquivo de dados `Games/MuOnline/Data/characters.json`** (decisão 2), na pasta do ADR 0040, em JSON com estrutura e nomes próprios, menos os três campos do formato do jogo do item 6. Ele guarda, além dos dados de animação do ADR 0037, os dados de desenho dos monstros e as peças de cada forma:
   - **as ações do jogador** que algum estado usa: a velocidade base, o modo de fim e o tipo de bônus;
   - **as classes:** a ação de cada estado (parado, andar, correr, soco, dano e morte), as velocidades de andar e de correr, o pulso do cabelo e as formas, de 1 a 3, cada uma com as 5 peças do corpo (cabeça, armadura, calça, luvas e botas);
   - **os modelos de monstro:** o modelo, a pasta das texturas e a velocidade e o modo de fim das 7 ações do ciclo;
   - **os monstros, pelo número do servidor:** o nome; o mapa e o nível no servidor, que o painel Monstros do visualizador mostra; o modelo de monstro ou o corpo de um personagem (os modelos desenhados sobre a pose do jogador, a pasta das texturas, a classe de que ele toma as velocidades e a ação de cada estado); a malha escondida; a malha de brilho com a força; e o nível visual. O mapa e o nível são valores do servidor OpenMU (MIT), que a central leu (seções 8.1 e 8.2 da spec das animações): a fonte deles fica em cada monstro, e a origem e a licença, no [THIRD_PARTY](../THIRD_PARTY.md), como o ADR 0037 pede. O dono os pôs no arquivo na T11 da fatia 6, em 2026-12-18 ("A: no arquivo de dados").
6. **A regra do ADR 0037 vale para tudo o que o arquivo guarda:** só o que é usado, cada entrada com a fonte (a spec da central e a seção, sem nomes de formatos do original) e nomes próprios. A exceção são os campos do formato do jogo que a central descreve: a malha escondida (`hiddenMesh`), a malha de brilho (`glowMesh`) e o nível visual (`lookLevel`) têm o nome do campo do arquivo de monstros do jogo descrito na spec dos JSONs da central, como o [CONVENTIONS](../CONVENTIONS.md) pede para os campos de formato do MU, para comparar o arquivo com a central. O "nomes próprios" do ADR 0037 se opõe aos nomes de variáveis do MuMain, e estes três são campos de formato, que o [WORKFLOW](../WORKFLOW.md#sala-limpa) permite. O dono decidiu manter os três nomes no fechamento da fatia 6, em 2026-12-20 ("A: manter os nomes (Recomendado)"). Um modelo de monstro ou uma ação que nenhum estado usa não entra. As regras continuam em código, no módulo MU: a escolha da velocidade de cada estado, no `Mu/Characters`; a luz de cada nível visual e o pulso do cabelo, no `Mu/Assets`.
7. **O leitor do módulo MU** (`Mu/Characters/CharactersData.hpp`) lê o texto pelo leitor neutro do Core e confere cada campo (INV-12): o tipo, a faixa, as repetições e as referências entre as partes. A recusa diz o caminho do campo e o motivo, como em `monsters[3].glowMesh`. O arquivo tem o número do formato, 1, e o leitor recusa outro. Um alvo de fuzzing, o `muonline_characters_data`, roda as sementes como teste nos três sistemas.
8. **O programa lê o arquivo pelo VFS,** numa pasta `data` ao lado dele, que o build copia de `Games/MuOnline/Data/`, uma vez, antes do primeiro quadro (INV-06). O detalhe está no [plano da fatia 6](../../specs/0006-classes-e-monstros/plan.md#o-arquivo-de-dados).

## Consequências

- **Melhor:** os erros voltam por valor, sem exceções para cercar em cada leitura, e com a posição, o que ajuda quem edita o arquivo à mão.
- **Melhor:** a biblioteca é pequena, escrita em C, com uma licença só, e a gravação que a configuração vai pedir vem do mesmo pacote.
- **Melhor:** os módulos de cima só veem o leitor neutro. Trocar de biblioteca mexe só na pasta `Private/` do Core.
- **Pior:** a biblioteca não é uma das duas que a spec de referência cita, e o Nexum registra o desvio.
- **Pior:** o leitor neutro é código nosso a mais: a conferência do texto, a vista dos valores e a tradução dos erros, cada recusa com o seu teste.
- **Melhor:** os números das figuras ficam num lugar só, fora do código, cada um com a fonte ao lado. Quem edita o arquivo à mão vê de onde cada número veio, e um erro aparece com o caminho do campo.
- **Pior:** o arquivo é mais um formato próprio do módulo MU para manter. Um campo novo pede o leitor, os testes de recusa, o escritor do alvo de fuzzing e uma semente aceita.
- **Pior:** o arquivo cresce a cada marco, com os monstros de cada mapa no M4 e depois os NPCs. Se ficar grande, ele se divide por família, sem mudar o leitor neutro.
- **Exigido:** cada número do arquivo é conferido contra a seção da central que ele cita, por um teste que lê o arquivo do repositório com tabelas escritas à parte, a partir das seções. A revisão compara o arquivo com as tabelas da central, entrada por entrada (ADR 0037).
- **Exigido:** o INV-10 da [ARCHITECTURE](../ARCHITECTURE.md#invariantes) cita o `yyjson` e este ADR. A checagem `architecture` aceita o `yyjson` só na pasta `Private/` e no `CMakeLists.txt` do `Engine/Core` e o recusa no resto. A linha do `yyjson` no [THIRD_PARTY](../THIRD_PARTY.md) cita este ADR.
- **Exigido:** os valores do OpenMU que o arquivo guarda (hoje, o mapa e o nível dos monstros) têm a linha deles no [THIRD_PARTY](../THIRD_PARTY.md), com a licença MIT, e vão com o jogo, na pasta `data`. Um valor novo do servidor entra na mesma linha.

## Alternativas consideradas

- **O `simdjson` 5.1.1,** citado pela spec de referência: também devolve os erros por valor, mas é bem maior, só lê (a gravação da configuração pediria outro código), não diz a posição do erro e traz partes com outras licenças (BSL-1.0 e BSD-3-Clause, além da Apache-2.0 ou MIT).
- **O nlohmann/json 3.12.0,** também citado: é o mais conhecido, mas avisa os erros por exceções, e o jogo teria de cercá-las em cada leitura (INV-14).
- **Os dados das figuras em C++, no módulo MU:** cada ajuste pediria recompilar, e a fonte de cada número ficaria num comentário, longe de quem edita os dados. O ADR 0037 já recusou essa opção para os dados de animação.
- **Um arquivo para os personagens e outro para os monstros:** o corpo do Skeleton usa uma classe e as ações do jogador, então um arquivo citaria o outro, e a ordem da carga entre os dois viraria regra. Fica para quando o arquivo crescer.
- **Os dados de desenho dos monstros no cache, pelo `muimport`:** a malha escondida, o brilho e o nível visual não estão nos modelos, e as tabelas de texto do original que os guardam podem ser do MuMain, que o Nexum não lê.
