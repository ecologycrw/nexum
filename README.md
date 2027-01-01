# Nexum

> *Nexum is a clean-room C++20 engine for a game client compatible with the unmodified OpenMU server. Documentation is currently in Portuguese.*

O Nexum (do latim *nexum*, "laço, vínculo") é uma engine escrita do zero, em C++20, para um cliente de MU compatível com o servidor [OpenMU](https://github.com/MUnique/OpenMU) **sem nenhuma modificação** no servidor.

São três camadas num mesmo repositório, e a dependência só aponta para baixo:

- **Engine (Nexum):** janela, GPU, recursos, entidades, animação, efeitos, áudio, rede em bytes, interface e diagnóstico. Não sabe o que é MU.
- **Kit do gênero (Nexum GridRpg):** o que todo RPG de ação em grade, com câmera aérea e servidor autoritativo, precisa: grade do mundo, movimento por passos com predição e correção, câmera, inventário em grade, texto flutuante, cursor e minimapa. Também não sabe o que é MU.
- **Módulo MU:** tudo o que é do MU e do OpenMU: protocolo, regras do lado do cliente, efeitos, interface e eventos. Gera o executável `MuClient`.

Ao lado delas fica a ferramenta `muimport`, usada só pelo dev do cliente de MU: ela converte os arquivos da instalação dele para os formatos próprios da engine. O jogo nunca abre um arquivo original, e o jogador não importa nada.

## Estado atual

**Em desenvolvimento, ainda sem versão jogável.** O `MuClient` já entra num OpenMU sem modificações e fica no mundo. No build de desenvolvimento, ele também grava a sessão e a reproduz sem servidor. A janela do jogo ainda mostra só um cartão de teste, sem o mundo do jogo. O `muimport` já converte os modelos, as texturas e, dos mapas, as alturas, os atributos das células e o chão, confere as tabelas de dados, identifica os áudios e exporta um modelo para glTF, e, no build de desenvolvimento, o visualizador do `MuClient` desenha um modelo convertido, com as texturas, e toca as animações dele, com as ferramentas de autoria por cima: a lista dos modelos do cache, os personagens, os monstros, as animações, os controles e o Inspetor, em janelas que se encaixam. Outra ferramenta mostra um mapa convertido, com o chão em 3D, pela câmera do jogo, e o mapa visto de cima, e, neles, o personagem e os objetos em volta dele, numa sessão ao vivo ou gravada; ao vivo, um clique manda o personagem andar até a célula, desviando das paredes. O andamento e os próximos passos estão em [docs/STATUS.md](docs/STATUS.md) e [docs/ROADMAP.md](docs/ROADMAP.md).

## Documentação

- [Visão](docs/VISION.md): o que o produto é e o que ele não é
- [Arquitetura](docs/ARCHITECTURE.md): como as peças se encaixam e as regras que nunca mudam
- [Fluxo de trabalho](docs/WORKFLOW.md): como o projeto é desenvolvido, inclusive a sala limpa
- [Guia visual](docs/VISUAL.md): os modos Classic e Enhanced e como a paridade visual é medida
- [Decisões (ADRs)](docs/adr/README.md): por que cada decisão foi tomada
- [Especificação de referência](docs/referencia/README.md): a spec do Caminho B, de onde vêm as decisões
- [Glossário](docs/GLOSSARY.md): os termos usados no projeto
- [Bibliotecas de terceiros](docs/THIRD_PARTY.md): as dependências e as licenças delas

## Sala limpa

O Nexum é escrito a partir de **descrições de comportamento**, com texto, tabelas e pseudo-código próprios. Nenhum código do cliente MuMain é lido ou copiado. O código e os documentos do OpenMU, que usa a licença MIT, podem ser reaproveitados, sempre com o aviso da licença. Veja [docs/WORKFLOW.md](docs/WORKFLOW.md#sala-limpa).

## Desenvolvimento assistido por IA

Quase todo o código deste projeto é escrito por IA, com revisão e aprovação humana. Os commits da IA são identificados como coautoria do Claude. Veja [docs/WORKFLOW.md](docs/WORKFLOW.md).

## Contribuições

Ainda não estão abertas. Isso vai mudar quando a base estiver estável.

## Segurança

Para relatar uma vulnerabilidade, veja [SECURITY.md](SECURITY.md).

## Licença

[MIT](LICENSE).

## Aviso

O Nexum é um projeto independente, sem afiliação com outras empresas, com o OpenMU ou com qualquer outra empresa ou marca.
