---
id: 0041
titulo: Assets e distribuição por conta do dev de cada jogo
status: aceita
data: 2026-12-01
substitui: 0020
substituida-por:
---

# ADR 0041: Assets e distribuição por conta do dev de cada jogo

Decisão do dono na [P-0026](../PROPOSALS.md). Substitui o [ADR 0020](0020-conteudo-original-e-distribuicao.md) e é um desvio da [D-20 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-20--conteúdo-original-e-distribuição): quem importa os assets deixa de ser o jogador e passa a ser o dev. As regras sobre o conteúdo do repositório continuam.

## Contexto

Pelo ADR 0020, o jogador usaria o `muimport` na própria instalação. Mas as ferramentas não entram no build de jogador (INV-02), e nenhum documento dizia como ele receberia o `muimport`. Para o dono, o jogador deve receber o jogo pronto, com os assets já no formato da engine.

O cliente de MU usa arquivos que pertencem à Webzen. Convertê-los para outro formato não dá o direito de distribuí-los.

## Decisão

- **O dev prepara os assets.** Ele os converte para os formatos da engine e os entrega junto com o jogo. **O jogador não importa nada.**
- **O dev só distribui os assets que tem direito de distribuir:** os próprios, se os direitos forem dele, ou os licenciados, se a licença permitir distribuí-los no jogo, inclusive convertidos.
- **Os assets da Webzen não são distribuídos, nem convertidos.** O dev do cliente de MU usa o `muimport` na própria instalação. O cache convertido a partir dela fica no computador dele, só para o desenvolvimento, fora do repositório e de qualquer pacote.
- **O cliente de MU só é lançado ao público** com assets que o dev tem direito de distribuir, e depois da consulta ao advogado ([TD-0041](../TECH_DEBT.md)).
- **Nada da Webzen no repositório:** nem modelos, nem texturas, nem sons, nem tabelas de dados, nem imagens de referência com a arte do jogo.
- O repositório tem **conteúdo de teste próprio** (malhas simples, texturas geradas, um mapa pequeno) em `Content/`, para que a CI rode sem os arquivos originais.
- As imagens de referência dos testes de paridade ficam **fora** do repositório público. Nele ficam só os parâmetros das cenas e as métricas.
- Avisos de licença: OpenMU (MIT) quando o código ou os XML dele forem usados; as dependências, em [THIRD_PARTY.md](../THIRD_PARTY.md).

## Consequências

- O `muimport` é uma ferramenta só de desenvolvimento. As ferramentas continuam fora do build de jogador (INV-02).
- Sem assets próprios ou autorização para distribuir os usados, não há versão pública do cliente de MU. O desenvolvimento pode seguir.
- Trocar os assets não resolve tudo: marca, nomes e outros conteúdos também entram na consulta ao advogado.
- O [ADR 0037](0037-dados-do-jogo-e-animacoes.md) fala da instalação do usuário e, no caso do `pet.bmd`, da do jogador. Agora, as duas são a instalação do dev. A regra do 0037 não muda: as velocidades dos pets lidas do `pet.bmd` ficam só no cache.
- O formato do pacote de assets entregue com o jogo fica em aberto, sem marco definido. Ele precisa de uma decisão própria.
- A checagem `structure` continua recusando arquivos com as extensões e os nomes dos originais (INV-17). O `.gitignore` continua excluindo a pasta `cache/`. Nenhuma checagem reconhece um asset da Webzen já convertido: isso depende da revisão.

## Alternativas consideradas

- **O jogador importar a própria instalação (ADR 0020):** evitaria distribuir os assets, mas o jogador precisaria da ferramenta e de um passo antes de jogar. O dono preferiu entregar o jogo pronto.
- **Entregar o `muimport` ao jogador, como um programa separado:** tem o mesmo passo a mais e exige um build de distribuição só para a ferramenta.
- **Distribuir os assets da Webzen convertidos:** mudar o formato não muda o dono da arte.
