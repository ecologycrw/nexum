---
id: 0040
titulo: A pasta de dados do módulo MU
status: aceita
data: 2026-12-01
substitui:
substituida-por:
---

# ADR 0040: A pasta de dados do módulo MU

## Contexto

O [ADR 0022](0022-organizacao-do-repositorio.md) dá a todo módulo o mesmo formato: `Public/`, `Private/`, `Tests/` e `CMakeLists.txt`. As áreas de código do módulo MU ficam em subpastas de `Public/` e `Private/`.

A versão nova da spec ([D-12](../referencia/especificacao-engine-propria-caminho-b.md#d-12--áudio-paridade-primeiro), [D-16](../referencia/especificacao-engine-propria-caminho-b.md#d-16--dados-do-jogo) e [III.2](../referencia/especificacao-engine-propria-caminho-b.md#iii2-repositório-e-módulos)) põe os JSONs próprios em `Games/MuOnline/Data/` e o código das regras em `Games/MuOnline/Rules/`. O ADR 0022 não prevê uma pasta de dados. O dono aprovou esta exceção na [P-0025](../PROPOSALS.md).

## Decisão

1. **`Games/MuOnline/Data/` guarda só JSON próprio:** os dados de animação ([ADR 0037](0037-dados-do-jogo-e-animacoes.md)) e o catálogo de sons ([ADR 0039](0039-audio-com-catalogo-proprio.md)), com as fontes. Código, arquivos e JSONs do cliente do MuMain não entram nela.
2. **O código das regras segue o ADR 0022.** A área `Rules` fica em subpastas de `Public/` e `Private/`, e não em `Games/MuOnline/Rules/`.
3. **A exceção vale só para o módulo MU.** O ADR 0022 continua valendo no resto e não é substituído.
4. **A pasta nasce na fatia que precisar dela.** O plano dessa fatia define como o jogo carrega os dados pelo VFS.

## Consequências

- Os dados do MU ficam junto do módulo MU, e a Engine e o Kit continuam sem saber o que é MU (INV-03).
- `Content/` continua só com o conteúdo próprio de teste.
- A checagem `structure` não muda: ela exige as pastas obrigatórias e não recusa a `Data/`. A checagem `terms` também vale para os JSONs.
- O conteúdo da pasta, inclusive a regra de "só JSON próprio", é conferido na revisão.

## Alternativas consideradas

- **Pôr os JSONs em `Private/`:** misturaria código com dados que alguém teria motivo para ajustar.
- **Pôr os JSONs em `Content/`:** misturaria os dados do jogo com o conteúdo de teste.
- **Usar também `Games/MuOnline/Rules/`:** quebraria, sem necessidade, a separação entre `Public/` e `Private/`.
