# Módulo: MU, MapTool

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A ferramenta do mapa do modo de autoria, que mostra um mapa do cache visto de cima. A área nasceu na fatia 8 e é montada por partes. Por enquanto, ela tem o que fica por trás dos painéis: a lista dos mapas do cache e a abertura de um deles, as duas lidas num worker. Nada aqui usa o ImGui; os painéis e o `--map` do `MuClient` ainda não existem. A área só existe no build de desenvolvimento (INV-19). Ela não lê nenhum arquivo original, só o cache (INV-08), e nunca vê um pacote.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `MuOnline` | Games | biblioteca do módulo MU; esta área fica em `Mu/MapTool`, só no build de desenvolvimento; usa o `Nexum::Jobs`, pelos workers, o `Nexum::Assets`, pelo VFS, pelo índice e pela grade de células, e o `Nexum::GridRpg`, pela grade do mapa |

Cabeçalhos públicos em `Games/MuOnline/Public/Mu/MapTool/`: `MapList.hpp` e `MapOpening.hpp`. O código fica em `Games/MuOnline/Private/MapTool/`. O `Games/MuOnline/areas.txt` deixa a área usar `Assets`, `Characters`, `Online` e `World`; hoje ela só usa a primeira.

## Conceitos

- **A lista dos mapas** (`MapList`): ao nascer, ela dá a um worker a leitura do `cache.nxindex`, que é conferido inteiro (`ParseCacheIndex`). Os mapas são as entradas com o resultado "células" cujo caminho o `AttributeGridCacheName` do [MU: Assets](mu-assets.md) dá, cada um pelos dois números desse caminho: o da pasta e o da grade. Uma grade de células com outro nome fica fora, com um aviso no log, e não derruba a lista.
- **A ordem da lista:** pelo número da pasta, então a 9 vem antes da 10. Dentro da pasta, vem primeiro a grade base, a que tem o número da pasta, e depois as variantes de estado, na ordem dos números delas.
- **O mapa pedido** (`MapOpening` e `AskedMap`): o `Open` pede um mapa, e o `Asked` mostra o último que foi pedido e em que pé ele está: nenhum, lendo, aberto ou recusado. Um worker lê a grade, confere (`ParseCellField`) e a entrega como a `AttributeGrid` do kit ([Kit: Grid](kit-grid.md)), sem copiar as células. Pedir de novo o mapa aberto, ou o que está sendo lido, não lê nada; pedir de novo um recusado lê outra vez.
- **Trocar de mapa:** o anterior sai na hora, com a grade dele. Uma leitura que ainda estava em andamento não tem mais a quem se entregar, então um mapa que chega atrasado nunca aparece com o número de outro. Se ela ainda estava na fila, nem é feita.
- **Fechar a ferramenta com uma leitura pendente:** é o mesmo caso. O que o worker leu sai junto com a tarefa, no próximo `Poll` ou quando os workers param, e nada vai para o log. Quem faz isso, para a lista e para o mapa, é o `CacheReading`, em `Private/MapTool`: a tarefa olha para quem espera por ela sem segurá-lo.

**Os problemas,** cada um com um estado e o motivo pronto para um painel, em inglês, como os outros motivos da engine. Nenhum fecha o programa.

| Problema | Onde aparece | Estado | Motivo |
|---|---|---|---|
| nenhum cache aberto | lista e mapa | `NoCache`; no mapa, `Refused` | `no cache is open` |
| o índice não tem nenhum mapa, como o de um cache de antes da fatia 8 | lista | `NoMaps` | `cache.nxindex has no attribute grid of a map` |
| o índice falta ou não se lê | lista | `Refused` | `could not read cache.nxindex: ...` |
| o índice é inválido | lista | `Refused` | `cache.nxindex is not valid: ...` |
| a grade falta, não se lê ou é maior que a maior do formato | mapa | `Refused` | `could not read the map attributes/world1/terrain1.nxcells: ...` |
| a grade é inválida | mapa | `Refused` | `the map attributes/world1/terrain1.nxcells is not valid: ...` |
| os workers recusam a leitura | lista e mapa | `Refused` | `could not start reading ...` |

O log usa a categoria `map`: quantos mapas a lista tem, o mapa que abriu, com o tamanho dele, e cada problema.

## Como usar

```cpp
mu::maptool::MapList list(jobs, &cache, log);
mu::maptool::MapOpening opening(jobs, &cache, log);
// A cada quadro, depois do JobSystem::Poll:
if (list.State() == mu::maptool::MapListState::Listed && nothingAskedYet) {
    opening.Open(list.Maps().front());
}
if (const auto& grid = opening.Asked().grid) {
    const auto walkable = grid->CountWalkable(mu::world::kServerWalkRule);
}
```

O sistema de workers para antes de o VFS ser destruído, porque um worker ainda pode estar lendo dele. A lista e o `MapOpening` podem sair antes, com uma leitura pendente.

## Fontes da central

Não se aplica: a ferramenta não existe no original. O significado dos números de uma grade está em [MU: World](mu-world.md), com as fontes.

## Invariantes relevantes

- **INV-06:** nem o índice nem uma grade é lido no quadro. O `Open` só põe a leitura na fila, e o resultado chega num `Poll`.
- **INV-12:** o índice e a grade são conferidos inteiros antes de valer, e o caminho de cada grade, que também vem de fora, só conta quando é exatamente o que o `AttributeGridCacheName` dá.
- **INV-14:** cada problema é um valor, com o motivo.
- **INV-19:** a área não entra no build de jogador.

## Testes

Em `Games/MuOnline/Tests/` (`muonline_tests`), com a etiqueta `[0008-CA-13]` e um cache que os próprios testes escrevem (`MapTestCache.hpp`): em `MapListTest.cpp`, a ordem, só as grades de mapa na lista, cada índice com problema e a lista fechada durante a leitura; em `MapOpeningTest.cpp`, a grade aberta célula por célula, cada mapa com problema, a maior grade do formato, a troca de mapa durante uma leitura, com um e com dois workers, e a ferramenta fechada com uma leitura na fila, em andamento e já terminada. Uma leitura espera até o teste deixá-la seguir (`GatedSource.hpp`), então a ordem não depende da velocidade do computador. Os números a partir do nome estão em `CacheNamesTest.cpp`.

## Itens provisórios

- [TD-0073](../TECH_DEBT.md): os mapas aparecem pela pasta e pelo número, sem o nome (M4).
