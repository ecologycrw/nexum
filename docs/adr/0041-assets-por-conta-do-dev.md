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

Pelo ADR 0020, o jogador usaria o `muimport` na própria instalação. Mas as ferramentas não entram no build de jogador (`(INV-02)`), e nenhum documento dizia como ele receberia o `muimport`. Para o dono, o jogador deve receber o jogo pronto, com os assets já convertidos no formato da engine.

## Decisão

- **Preparação e entrega pelo dev:** cada dev converte os assets para os formatos da engine e os distribui junto com o jogo. **O jogador não importa nada.**
- **Uso do `muimport` e cache local:** no caso do cliente de MU, o dev usa o `muimport` na própria instalação. O cache convertido fica apenas na máquina do dev para desenvolvimento, fora do repositório público e de pacotes de distribuição.
- **Conteúdo do repositório público:** permanecem proibidos arquivos com formatos, extensões ou nomes do cliente do MuMain (modelos, texturas, sons, tabelas de dados ou imagens originais). O repositório público mantém apenas **conteúdo de teste próprio** em `Content/` (malhas simples, texturas geradas e um mapa pequeno) para a CI rodar sem arquivos originais.
- **Testes de paridade:** as imagens de referência ficam **fora** do repositório público; apenas os parâmetros das cenas e as métricas entram nele.
- **Licenças:** avisos de OpenMU (MIT) quando o código ou os XML dele forem usados; as dependências, em [THIRD_PARTY.md](../THIRD_PARTY.md).

## Consequências

- O `muimport` é uma ferramenta só de desenvolvimento. As ferramentas continuam fora do build de jogador (INV-02).
- Sem assets próprios ou autorização para distribuir os usados, não há versão pública do cliente de MU. O desenvolvimento pode seguir.
- O [ADR 0037](0037-dados-do-jogo-e-animacoes.md) fala da instalação do usuário e, no caso do `pet.bmd`, da do jogador. Agora, as duas são a instalação do dev. A regra do 0037 não muda: as velocidades dos pets lidas do `pet.bmd` ficam só no cache.
- O formato do pacote de assets entregue com o jogo fica em aberto, sem marco definido. Ele precisa de uma decisão própria.
- A checagem `structure` continua recusando arquivos com as extensões e os nomes dos originais (INV-17). O `.gitignore` continua excluindo a pasta `cache/`. Nenhuma checagem reconhece um asset do MuMain: isso depende da revisão.

## Alternativas consideradas

- **O jogador importar a própria instalação (ADR 0020):** evitaria distribuir os assets, mas o jogador precisaria da ferramenta e de um passo antes de jogar. O dono preferiu que o dev entregue o jogo pronto.
- **Entregar o `muimport` ao jogador, como um programa separado:** tem o mesmo passo a mais e exige um build de distribuição só para a ferramenta.
