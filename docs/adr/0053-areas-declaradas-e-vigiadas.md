---
id: 0053
titulo: As áreas do Kit e de cada jogo, declaradas num arquivo e vigiadas por uma checagem
status: aceita
data: 2026-12-23
substitui:
substituida-por:
---

# ADR 0053: As áreas do Kit e de cada jogo, declaradas num arquivo e vigiadas por uma checagem

## Contexto

O [ADR 0022](0022-organizacao-do-repositorio.md) deixou o Kit e o módulo MU com um alvo do build cada, com as áreas em subpastas de `Public/` e `Private/`. Na Engine, cada área é um módulo, e o build recusa uma dependência que ninguém declarou. Dentro de um alvo só, não: a visão do mundo (`World`) não usa os pacotes (`Protocol`) só por disciplina e revisão.

O dono levantou a organização das áreas na fatia 4 ([P-0037](../PROPOSALS.md)). A fatia 8 cria a primeira área do Kit (`Grid`) e uma área nova no módulo MU (`MapTool`), e por isso decide.

Medido em 2026-12-23, com um roteiro que lê os `#include`: as ligações entre as 12 áreas do módulo MU já formam uma ordem sem voltas. Nada precisa mudar de lugar.

O dono aprovou esta decisão junto com a [spec da fatia 8](../../specs/0008-mapa-em-2d/spec.md) (decisão 4), em 2026-12-23: "A vigia agora (Recomendado)".

## Decisão

1. **Cada módulo com áreas tem um arquivo `areas.txt`,** na raiz dele, com uma linha por área e as áreas que ela usa: `World: Characters, Items, Session`. Uma área que não usa nenhuma leva a linha sem nada depois dos dois-pontos. O `#` começa um comentário.
2. **A checagem `architecture` lê o arquivo e recusa,** com o arquivo, a linha e as áreas:
   - um `#include` de uma área para outra que a linha dela não declara;
   - uma área que existe na pasta e não está no arquivo;
   - uma área declarada que não existe;
   - uma volta, em que uma área acaba usando a si mesma por meio das outras.
3. **Os módulos são achados pelas pastas,** em `Kit/` e em `Games/`, sem uma lista na checagem. Um jogo novo entra sem mudar a checagem, e um módulo com mais de uma área e sem o arquivo é recusado.
4. **Só o código de `Public/` e `Private/` segue o arquivo.** Os testes, o programa do jogo (`App/`, na raiz do módulo) e as ferramentas dele podem usar todas as áreas. Um cabeçalho gerado conta na área do caminho dele: os pacotes são do `Protocol`.
5. **Um arquivo solto na raiz do módulo,** como o `ModuleIdentity.hpp`, não é de nenhuma área. Todas podem usá-lo, e por isso ele não pode usar nenhuma: seria uma ponte por fora da lista.
6. **O `areas.txt` não é uma trava; a checagem que o lê é.** Uma ligação nova aparece no PR, o plano da fatia a cita ([P-0058](../PROPOSALS.md)) e o revisor a confere.

O ADR 0022 continua valendo: o Kit e o módulo MU continuam com um alvo cada, e nenhuma pasta muda de lugar. As áreas também não ganham pastas de grupo, como "servidor" e "mundo", que a P-0037 sugeria: a lista de cada área já diz mais do que o grupo diria.

## Consequências

- **Melhor:** as fronteiras de dentro do módulo ficam escritas num lugar só e são conferidas no `verify` e na CI.
- **Melhor:** as áreas que ainda vão chegar (`Rules`, `Effects` e `Ui` no módulo MU, e as do Kit) nascem com as ligações decididas.
- **Pior:** o aviso vem da checagem, e não da compilação, e cada área nova pede uma linha.
- **O limite:** a checagem vê só os `#include` escritos no arquivo. Ela não vê um nome que chega por meio de outro cabeçalho: uma área que usa a `Session` enxerga os nomes do `Protocol` que os cabeçalhos dela incluem. Também não recusa uma ligação declarada que ninguém usa mais. Os dois casos ficam com o revisor.
- **Exigido:** uma área nova entra no `areas.txt` no mesmo commit em que nasce, e o plano da fatia diz o que ela usa.

## Alternativas consideradas

- **O módulo MU dividido em alguns alvos,** como a Engine: o próprio build trancaria as portas, mas pede decisões de desenho agora, como onde moram os eventos neutros, que o `World` define e o `Translate` cria. Fica como o passo seguinte, se a vigia começar a pedir ligações demais.
- **As pastas agrupadas,** com a checagem por grupo: moveria quase todos os arquivos do módulo, sem impedir uma ligação ruim dentro do mesmo grupo.
- **A lista das áreas dentro da checagem:** cada área nova mudaria uma trava, e a checagem saberia os nomes das áreas de cada jogo.
- **Continuar só com a revisão:** o Kit ganha o primeiro código nesta fatia, e o módulo MU, a 13ª área. É mais fácil vigiar antes de crescer.
