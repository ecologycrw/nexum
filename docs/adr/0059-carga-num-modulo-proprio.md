---
id: 0059
titulo: A carga dos arquivos num módulo próprio, o Engine/AssetLoading
status: aceita
data: 2026-12-30
substitui:
substituida-por:
---

# ADR 0059: A carga dos arquivos num módulo próprio, o Engine/AssetLoading

## Contexto

O [ADR 0044](0044-formatos-do-cache-e-bibliotecas-do-importador.md) criou o `Engine/Assets` com os formatos do cache, dependendo só do Core. Na fatia 4, ele ganhou o VFS e a carga de um modelo (`ModelLoader`), e com ela passou a ligar o Render, o Jobs e o Time, e por dentro o Platform. Desde então, todo programa que só lê um formato, como os alvos de fuzzing, levava junto a placa de vídeo, o SDL e os workers. E o Render nunca poderia usar o VFS, porque isso faria uma volta ([P-0038](../PROPOSALS.md)).

A carga cresce no M3: a dos mapas, a prioridade ([TD-0048](../TECH_DEBT.md)), os grupos de vida e a contagem de referências ([TD-0049](../TECH_DEBT.md)). Ela precisa de um lugar próprio antes disso.

O dono aprovou esta decisão junto com a [spec da fatia 10](../../specs/0010-chao-em-3d/spec.md#decisões-desta-fatia) (decisão 8), em 2026-12-27: "Aprovo a spec".

## Decisão

1. **O `Engine/Assets` volta a ligar só o Core.** Ele fica com os formatos e com o VFS: recebe bytes e devolve dados. Não abre arquivos, não usa threads e não fala com a placa.
2. **O módulo novo `Engine/AssetLoading`** (`nexum_asset_loading`, `Nexum::AssetLoading`) fica acima do Assets, do Render, do Jobs e do Time, e usa o Platform por dentro. Tudo o que abre um arquivo do cache e o leva até a placa mora nele. Como o resto da engine, ele não sabe o que é MU (INV-03).
3. **Duas peças mudam de lugar, sem mudar o que fazem:**
   - a carga de um modelo (`ModelLoader.hpp`);
   - a pasta do disco como fonte do VFS (`FolderSource.hpp`). Ela lista e lê arquivos pelo Platform, que leva o SDL junto: se ficasse no Assets, o SDL ficaria também. O `Vfs` e a interface `VfsSource` continuam no Assets.
4. **O que mudou de nome:**

   | Antes | Agora |
   |---|---|
   | `Nexum/Assets/ModelLoader.hpp` e `Nexum/Assets/FolderSource.hpp` | `Nexum/AssetLoading/ModelLoader.hpp` e `Nexum/AssetLoading/FolderSource.hpp` |
   | `nexum::assets::`, nos nomes desses dois cabeçalhos | `nexum::asset_loading::`, com a mesma palavra do alvo |
   | `nexum_assets_loading_tests` | `nexum_asset_loading_tests` |

   Os nomes dos tipos, das funções e das constantes são os mesmos.
5. **Um teste vigia as ligações** (`scripts/checks/tests/test_asset_modules.py`). Ele falha se o `nexum_assets` ligar outra coisa além do Core, ou se um programa que só lê os formatos voltar a levar o Render, o Platform, o SDL, o Jobs ou as threads, também por meio de outro alvo.

## Consequências

- **Melhor:** um programa que só lê os formatos liga só o `nexum_assets` e o `nexum_core`, e não espera mais a compilação do Render para ficar pronto.
- **Melhor:** o Render pode usar o VFS sem fazer uma volta, o que a recompilação dos shaders com o programa aberto ([TD-0047](../TECH_DEBT.md)) pode pedir.
- **Melhor:** a prioridade, os grupos de vida e a contagem de referências têm onde entrar, sem pesar em quem só lê um formato.
- **Pior:** um programa que lê uma pasta pelo VFS leva a placa junto, mesmo sem desenhar. Hoje, todos os que fazem isso já a levavam pelo módulo MU.
- **Exigido:** o que abre um arquivo, usa uma thread ou fala com a placa nunca entra no `Engine/Assets`. Um formato novo do cache continua entrando nele.

## Alternativas consideradas

- **Deixar a `FolderSource` no Assets:** o Platform continuaria ligado e, com ele, o SDL.
- **Um terceiro alvo, só para a `FolderSource`:** nenhum programa de hoje lê uma pasta pelo VFS sem ter a placa. Se aparecer um, a peça sai do `Engine/AssetLoading` sem mudar quem lê pelo VFS.
- **Separar do Platform a parte dos arquivos, sem o SDL:** o Platform lê os arquivos com o SDL e é um dos dois donos dele (INV-10). Seria uma mudança bem maior, sem outro ganho.
- **Pôr a carga dentro do Render:** ele passaria a conhecer os formatos do cache, e hoje ele recebe só imagens, vértices e índices.
- **Manter o namespace `nexum::assets` na carga:** quem usa não mudaria nada, mas o nome diria o módulo errado, contra as [convenções](../CONVENTIONS.md#nomes).
