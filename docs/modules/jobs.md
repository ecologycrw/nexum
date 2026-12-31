# Módulo: Jobs

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

Os workers da engine ([IV.3 da spec de referência](../referencia/especificacao-engine-propria-caminho-b.md#iv3-jobs-enginejobs)): threads que fazem o trabalho pesado longe da thread principal (ler, conferir, decodificar e montar dados na CPU) e devolvem o resultado por uma fila que a principal lê a cada quadro, sem esperar (INV-06). Os workers nunca falam com a placa de vídeo e nunca mexem no mundo: o que uma tarefa faz fica dentro dela até a principal a completar. O módulo ainda não tem prioridades nem o `parallel_for` ([TD-0048](../TECH_DEBT.md)).

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_jobs` (`Nexum::Jobs`) | Engine | biblioteca; liga o `Nexum::Core` e, por dentro, as threads do sistema |
| `nexum_jobs_tests` | Engine | os testes dos workers e das duas filas |

Cabeçalho público em `Engine/Jobs/Public/Nexum/Jobs/JobSystem.hpp`.

## Conceitos

- **`Job`:** uma tarefa em duas partes. O `Run` roda uma vez, num worker, e faz o trabalho na CPU. O `Complete` roda depois, uma vez, na thread que chama o `Poll`, e entrega o resultado. A tarefa guarda os próprios erros por valor e nunca lança exceção (INV-14). Um `Complete` não pode chamar o `Poll`.
- **`JobSystem`:** os workers, a fila de tarefas e a fila de conclusões.
  - **Quantos workers** (`WorkersFor`): um a menos que os núcleos lógicos, para a principal ficar com um, e no mínimo 1 e no máximo 8. Um computador que não diz quantos núcleos tem conta como um. O `JobSystemOptions::cores` em 0 pergunta ao computador.
  - **`Start`:** liga os workers e reserva o espaço das filas (`JobSystemOptions::capacity`, 64 por padrão). Depois disso, nem o `Submit`, nem os workers, nem o `Poll` pedem memória.
  - **`Submit`:** põe a tarefa no fim da fila, e um worker livre a roda. A `capacity` conta cada tarefa do `Submit` até o `Poll` que a completa: com o sistema cheio ou parando, o `Submit` recusa e destrói a tarefa ali, sem rodar nenhuma das duas partes.
  - **`Poll`:** completa, na thread que o chama, toda tarefa que terminou desde a chamada anterior, na ordem em que terminaram, e as destrói. Ele nunca espera por um worker. Só a thread principal chama o `Poll`, no passo 4 do quadro ([ARCHITECTURE](../ARCHITECTURE.md#o-quadro)).
  - **`RequestStop` e `Stop`:** o `RequestStop` impede que outra tarefa comece, sem esperar. O `Stop` (e o destrutor) espera as tarefas que já rodam e o fim de cada worker, e destrói as que não começaram, sem rodar nenhuma parte delas. Nenhuma tarefa que começou se perde ou roda duas vezes: o `Poll` ainda completa as que terminaram.
- **A ordem:** hoje toda tarefa tem a mesma prioridade, e elas começam na ordem em que chegaram. As prioridades da IV.3 (o mapa atual antes da pré-carga, e esta antes das miniaturas) vão entrar como um parâmetro do `Submit`, sem mudar quem chama.

## Como usar

A carga de um modelo do [AssetLoading](asset-loading.md) é o primeiro uso: o `ModelLoader` escreve uma classe filha de `Job` (`Engine/AssetLoading/Private/ModelLoader.cpp`), cujo `Run` lê e confere o modelo e as texturas pelo VFS e cujo `Complete` entrega o resultado à thread principal. O visualizador ([MU: Viewer](mu-viewer.md)) chama o `Poll` a cada quadro, antes do `Step` da carga. A leitura do índice do cache, para a lista dos modelos e para a dos mapas, e a abertura de um mapa ([MU: MapTool](mu-maptool.md)) também são tarefas dos workers. A carga do chão de um mapa ([MU: Ground](mu-ground.md#a-carga-de-um-mapa)) é a maior: ela lê os arquivos e monta tudo o que a placa recebe, e é a primeira que existe também no build de jogador. O sistema de workers para antes de o VFS ser destruído, porque um worker ainda pode estar lendo dele.

## Fontes da central

Não se aplica: o módulo não reproduz nada do original. As regras vêm da IV.3 da spec de referência.

## Invariantes relevantes

- **INV-06:** a principal nunca espera por um worker; o `Poll` só pega o que já terminou.
- **INV-13:** as filas reservam a memória no `Start`, e nada depois pede memória.
- **INV-14:** uma tarefa guarda os erros por valor, e o `Start` e o `Submit` devolvem `Result`.
- **INV-04:** o que os workers fazem nunca muda o estado do jogo; só a principal o entrega, no `Complete`.

## Testes

Em `Engine/Jobs/Tests/JobSystemTest.cpp` (`nexum_jobs_tests`), com a etiqueta do CA-07 da fatia 4: a conta dos workers pelos núcleos (de 1 a 8); quantas tarefas rodam ao mesmo tempo; as tarefas que rodam nos workers e cada resultado que só chega pelo `Poll`, na thread principal; o `Poll` que não espera enquanto as tarefas rodam; a ordem dos resultados com um worker só; o `Stop` e o destrutor com tarefas na fila, sem nenhuma tarefa perdida ou rodada duas vezes; o sistema cheio, que recusa até o `Poll` completar uma; e as recusas de uma tarefa vazia e de opções sem espaço.

## Itens provisórios

- [TD-0048](../TECH_DEBT.md): sem prioridade entre as tarefas e sem o `parallel_for`; as poses dos esqueletos são calculadas só na thread principal.
