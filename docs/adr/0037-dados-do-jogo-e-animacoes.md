---
id: 0037
titulo: Dados do jogo, com os dados de animação em JSON próprio
status: aceita
data: 2026-12-01
substitui: 0016
substituida-por:
---

# ADR 0037: Dados do jogo, com os dados de animação em JSON próprio

Fonte: [D-16 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-16--dados-do-jogo). Substitui o [ADR 0016](0016-dados-do-jogo.md): as origens dos dados e a regra de ouro continuam. Entram os números suspeitos, os dados de animação e o limite do que pode ficar no repositório.

## Contexto

O cliente precisa de dados visuais (modelos, nomes, ícones) e de alguns dados para exibir regras (a janela de atributos). As regras de verdade são do servidor.

A central descobriu que a velocidade e o modo de fim das animações não estão nos arquivos dos modelos. Esses dados precisam ficar em algum lugar do Nexum, que tem o repositório público. Ao mesmo tempo, a INV-17 e o [ADR 0020](0020-conteudo-original-e-distribuicao.md) proíbem tabelas da Webzen no repositório, e a sala limpa proíbe copiar o MuMain ([ADR 0001](0001-caminho-b-sala-limpa.md)). O dono definiu o limite na [P-0025](../PROPOSALS.md).

## Decisão

- **De onde vêm:**
  - os dados **visuais e de interface** (modelos, nomes, tamanhos no inventário, ícones, textos, minimapa) vêm dos arquivos originais da instalação do usuário, inclusive os formatos antigos, pelo `muimport`. A ordem das tabelas está no [ADR 0036](0036-conversao-offline-por-etapas.md);
  - as **regras** (dano, drop, requisitos) são do servidor;
  - os dados que o cliente precisa para **exibir** regras são conferidos contra as definições do OpenMU, e qualquer divergência vira aviso no importador.
- **Números suspeitos:** o importador guarda o valor do arquivo. Nos 10 campos de skill marcados como suspeitos na spec da central, a interface exibe o valor do OpenMU, com aviso no relatório. Nas outras divergências, só há o aviso. O servidor continua mandando e pode ter sido personalizado, então o valor padrão do OpenMU pode ser diferente do dele.
- **Dados de animação que não estão nos arquivos dos modelos:**
  - em JSON próprio, em `Games/MuOnline/Data/` ([ADR 0040](0040-pasta-de-dados-do-modulo-mu.md)): a velocidade base, o modo de fim, o tipo de bônus e a **fonte** de cada ação usada;
  - em C++, no módulo MU: as faixas de bônus, o gelo e os ajustes por quadro, que no Nexum são por tick ([ADR 0005](0005-tick-fixo-de-25-hz.md)). Os exemplos da spec da central viram testes;
  - as velocidades dos pets lidas do `pet.bmd` vêm da instalação do jogador e ficam **só no cache**;
  - cada personagem calcula a própria velocidade. Uma opção define de quem são os atributos usados nos outros jogadores. O teste no laboratório decide o valor dela antes do fim do M4.
- **O limite do que entra no repositório:** só os números das **ações usadas**, vindos das specs da central, cada um com a fonte, e com estrutura e nomes próprios. Não entram tabelas copiadas, ações "para usar depois" nem nomes de variáveis do MuMain. A INV-17 continua igual.
- **Formato:** JSON legível no conteúdo e no cache. Um binário compacto só se a medição de carga pedir.
- **Regra de ouro:** vai para dados o que alguém teria motivo para ajustar; o resto fica em código. Cada conteúdo movido para dados é comparado, entrada por entrada, com a fonte original.
- **Efeitos:** o comportamento é código do módulo MU, escrito a partir de specs. O catálogo em dados só guarda parâmetros.

## Consequências

- Nenhuma tabela de dados da Webzen entra no repositório (INV-17).
- Cada fatia que acrescenta ações mostra na revisão quais números entraram, por que são usados e de qual spec vieram.
- A fonte de cada número cita o título e a seção da spec da central (por exemplo, "spec das animações, seção 3.2"). Ela não cita nomes de formatos originais, que a checagem `terms` recusa em qualquer arquivo de `Games/`. A trava não muda.
- Se uma fatia guardar valores do OpenMU no repositório, ela mantém o aviso da licença MIT e registra a origem no [THIRD_PARTY](../THIRD_PARTY.md).
- Citar a fonte e limitar a quantidade não garantem que o uso dos números seja juridicamente seguro. A spec recomenda consultar um advogado antes de distribuir o Nexum, e isso está no [TD-0041](../TECH_DEBT.md).

## Alternativas consideradas

- **Tudo em dados, até as regras de animação:** criaria quase uma linguagem de programação dentro do JSON, e comportamento que ninguém teria motivo para ajustar viraria configuração sem dono.
- **Todos os dados de animação em C++:** cada ajuste exigiria recompilar.
- **Todas as ações de uma vez:** traria centenas de números sem uso e aumentaria a dúvida jurídica.
