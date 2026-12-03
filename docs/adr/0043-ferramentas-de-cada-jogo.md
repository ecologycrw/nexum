---
id: 0043
titulo: As ferramentas de cada jogo em Games/<Jogo>/Tools
status: aceita
data: 2026-12-01
substitui:
substituida-por:
---

# ADR 0043: As ferramentas de cada jogo em Games/<Jogo>/Tools

## Contexto

A [III.2 da spec](../referencia/especificacao-engine-propria-caminho-b.md#iii2-repositório-e-módulos) e o [ADR 0022](0022-organizacao-do-repositorio.md) põem todas as ferramentas em `Tools/`, na raiz. Essa pasta misturaria ferramentas para qualquer jogo, como o `VisualProof`, com as que são só do MU, como o `MuImport`. O dev de outro jogo não precisa das ferramentas do MU.

O dono decidiu pôr o `MuImport` em `Games/MuOnline/Tools/` e deixar o `PacketGen` para depois ([P-0026](../PROPOSALS.md)).

## Decisão

1. **`Tools/` guarda as ferramentas para qualquer jogo, e `Games/<Jogo>/Tools/`, as de cada jogo.** O `MuImport` fica em `Games/MuOnline/Tools/MuImport`. Este ADR completa o [ADR 0002](0002-tres-camadas.md) e abre uma exceção ao ADR 0022. Nenhum dos dois é substituído.
2. **As dependências:**
   - as ferramentas de um jogo podem usar a Engine, o Kit, o módulo desse jogo e as ferramentas de `Tools/`;
   - `Tools/` pode continuar usando as três camadas, mas não depende das ferramentas de um jogo;
   - o código do jogo não depende de `Tools/` nem de `Games/<Jogo>/Tools/`. A Engine e o Kit também não.
3. **Nenhuma ferramenta entra no build de jogador** (INV-02), em nenhuma das duas pastas.
4. **As regras das ferramentas valem nas duas pastas:** elas podem usar exceções, que nunca atravessam um módulo do runtime (INV-14), e os relógios do sistema (INV-05). Os nomes dos formatos originais só aparecem nas ferramentas (INV-08). O resto de `Games/` continua com as regras atuais.
5. **Cada ferramenta segue o formato dos módulos do ADR 0022.** A pasta só nasce na fatia que precisar dela.
6. **O `PacketGen` continua em `Tools/PacketGen`,** como exceção, embora seja só do MU. Todo build roda o script dele ([ADR 0034](0034-packetgen-em-python-no-build.md)), e mudá-lo de pasta mexe em `cmake/`, que é uma trava. A mudança fica para uma proposta própria.
7. **As bibliotecas do [ADR 0033](0033-dono-de-cada-biblioteca-externa.md):** onde a tabela dele diz `Tools/MuImport`, agora vale `Games/MuOnline/Tools/MuImport`. O resto da tabela não muda. Este ADR não aprova nenhuma biblioteca.

## Consequências

- Cada jogo fica com as próprias ferramentas. Isso facilita separar os jogos em repositórios próprios, se o dono decidir isso no M7 (P-0001).
- O que o jogo e as ferramentas usam juntos, como as definições dos formatos do cache, fica nas camadas, e não nas ferramentas. Essas definições ficam em `Engine/Assets`.
- **As checagens ainda não conhecem a pasta nova.** A `terms` e a `cpp-rules` a tratam como o resto de `Games/` e não liberam o que as ferramentas podem usar. A `architecture` e a `structure` ainda não conferem as regras novas. As quatro são ajustadas, com testes e a aprovação do dono, na primeira tarefa da fatia 3, antes do código do importador ([TD-0041](../TECH_DEBT.md)). Até lá, essas regras dependem da revisão.

## Alternativas consideradas

- **Manter tudo em `Tools/`, como na spec:** mistura as ferramentas de um jogo com as de todos.
- **Mudar também o `PacketGen` agora:** mexe numa trava e em todo build, sem necessidade para o importador.
- **Ajustar as checagens agora:** a pasta só nasce na fatia 3, e ainda não há código nela para conferir.
