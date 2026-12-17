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

O [ADR 0033](0033-dono-de-cada-biblioteca-externa.md) já reservou o lugar da biblioteca JSON: a pasta `Private/` do `Engine/Core`, por trás de um leitor neutro, que os dados, a configuração (M7) e o socket de automação usam. O [Apêndice D da spec](../referencia/especificacao-engine-propria-caminho-b.md#apêndice-d--dependências-e-licenças) prevê "nlohmann/json ou simdjson". Três candidatas estão na linha de base do vcpkg do projeto: o `yyjson` 0.13.0, o `simdjson` 5.1.1 e o nlohmann/json 3.12.0.

Um arquivo de dados é dado de fora (INV-12): quem o edita à mão pode errar, e ele pode chegar cortado ou estragado. O jogo não pode usar exceções (INV-14), e quem edita o arquivo precisa saber onde está o erro.

O dono aprovou esta decisão junto com a spec da fatia 6 (decisão 1), em 2026-12-17. A parte do arquivo de dados (decisão 2) entra neste ADR junto com o próprio arquivo, ainda nesta fatia.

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

## Consequências

- **Melhor:** os erros voltam por valor, sem exceções para cercar em cada leitura, e com a posição, o que ajuda quem edita o arquivo à mão.
- **Melhor:** a biblioteca é pequena, escrita em C, com uma licença só, e a gravação que a configuração vai pedir vem do mesmo pacote.
- **Melhor:** os módulos de cima só veem o leitor neutro. Trocar de biblioteca mexe só na pasta `Private/` do Core.
- **Pior:** a biblioteca não é uma das duas que a spec de referência cita, e o Nexum registra o desvio.
- **Pior:** o leitor neutro é código nosso a mais: a conferência do texto, a vista dos valores e a tradução dos erros, cada recusa com o seu teste.
- **Exigido:** o INV-10 da [ARCHITECTURE](../ARCHITECTURE.md#invariantes) cita o `yyjson` e este ADR. A checagem `architecture` aceita o `yyjson` só na pasta `Private/` e no `CMakeLists.txt` do `Engine/Core` e o recusa no resto. A linha do `yyjson` no [THIRD_PARTY](../THIRD_PARTY.md) cita este ADR.

## Alternativas consideradas

- **O `simdjson` 5.1.1,** citado pela spec de referência: também devolve os erros por valor, mas é bem maior, só lê (a gravação da configuração pediria outro código), não diz a posição do erro e traz partes com outras licenças (BSL-1.0 e BSD-3-Clause, além da Apache-2.0 ou MIT).
- **O nlohmann/json 3.12.0,** também citado: é o mais conhecido, mas avisa os erros por exceções, e o jogo teria de cercá-las em cada leitura (INV-14).
