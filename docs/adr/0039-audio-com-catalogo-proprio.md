---
id: 0039
titulo: Áudio com paridade primeiro, catálogo próprio e o leitor de Ogg Vorbis a decidir
status: aceita
data: 2026-12-01
substitui: 0031
substituida-por:
---

# ADR 0039: Áudio com paridade primeiro, catálogo próprio e o leitor de Ogg Vorbis a decidir

Fonte: [D-12 da spec](../referencia/especificacao-engine-propria-caminho-b.md#d-12--áudio-paridade-primeiro). Substitui o [ADR 0031](0031-audio-paridade-primeiro-e-audio-3d.md): o áudio de paridade e a opção "Áudio 3D" continuam iguais. Entram o catálogo próprio e as condições para escolher o leitor de Ogg Vorbis.

## Contexto

No original, os efeitos sonoros tocam sempre em 2D, o jogador tem dois volumes e só os sons de objetos do mapa caem com a distância. O Enhanced do MuMain, que é a referência do modo Enhanced do Nexum, é só visual e não mexe no som. O áudio 3D é uma ideia do Nexum.

O MuMain guarda os dados de som em JSONs, mas não declara licença. Na cópia que a central analisou, as músicas são MP3 e Ogg Vorbis, e 3 delas são Ogg. A miniaudio leu esses arquivos com o `stb_vorbis`. A versão 1.22 dele, usada no laboratório, aparece como afetada por uma falha de segurança conhecida, e ninguém conferiu se aquela cópia tem correções. Isso importa porque o Nexum prevê mods.

## Decisão

- **miniaudio** (domínio público ou MIT-0), só dentro de `Engine/Audio`.
- **Modo Classic (paridade):**
  - efeitos em 2D;
  - dois volumes, música e efeitos;
  - sons de objetos do mapa com queda linear (1,0 até 300 unidades; 0,25 a partir de 1500);
  - passos só do herói, escolhidos pelo mundo e pela textura da camada 1 do chão.
- **Opção "Áudio 3D"**, proposta do Nexum: som posicional 3D e barramentos extras (ambiente, UI), configuráveis. Ela fica separada do Enhanced visual, para o jogador escolher uma coisa sem a outra.
- **Eventos de som em dados:** qual som toca em qual momento.
- **Catálogo próprio, por etapas.** Os JSONs do MuMain não são copiados nem convertidos:
  1. a central descreve só o comportamento necessário, com a fonte e a confiança. Quando der, o laboratório confirma;
  2. o Nexum cria o catálogo a partir dessa descrição, com estrutura e nomes próprios, em `Games/MuOnline/Data/` ([ADR 0040](0040-pasta-de-dados-do-modulo-mu.md)). Ele começa pela primeira área jogável e cresce com cada recurso;
  3. o jogo usa ids próprios, e a engine só recebe esses ids. Só o `muimport` associa cada id ao arquivo original;
  4. se faltar um som, o jogo registra o erro e continua sem ele.
- **Ogg Vorbis: `libvorbis` e `libogg` são só candidatas.** Este ADR **não aprova** nenhuma das duas. Antes de entrarem, é preciso:
  - conferir as versões, as licenças e as falhas conhecidas;
  - ler as 3 músicas em Ogg, com streaming e recomeço;
  - terminar o fuzzing sem falha;
  - ter uma aprovação separada do dono para as duas.
- **Se forem aprovadas,** elas se ligam à miniaudio por um adaptador em `Engine/Audio`, e o leitor de Vorbis embutido fica desligado. A versão da miniaudio fica fixa, porque esse tipo de adaptador vai mudar a partir da 0.12.
- **Se não passarem,** a alternativa é o `stb_vorbis` com as correções de segurança conferidas. Ele passa pelos mesmos testes e também precisa de uma nova aprovação do dono.

## Consequências

- O áudio de paridade entra no M7; a opção "Áudio 3D", no M14.
- A seção `audio` das configurações guarda os dois volumes, a opção "Áudio 3D" e os barramentos extras dela.
- O M7 passa a ter a cópia dos áudios pelo `muimport` ([ADR 0036](0036-conversao-offline-por-etapas.md)), o catálogo da primeira área jogável e o leitor de Ogg Vorbis.
- O `vcpkg.json` e a tabela do [ADR 0033](0033-dono-de-cada-biblioteca-externa.md) não mudam agora. Se as candidatas forem aprovadas, a fatia que as trouxer confirma o `Engine/Audio` como dono.
- Antes do "Áudio 3D", é preciso definir como tratar os arquivos estéreo marcados como `spatial` nos JSONs analisados: são 29 das 52 entradas marcadas.

## Alternativas consideradas

- **Áudio 3D com quatro barramentos desde a base:** muda a experiência original e não é paridade.
- **Áudio 3D dentro do Enhanced** (uma versão anterior da spec): misturava visual com som, e o Enhanced de referência não mexe no som.
- **Copiar ou converter os JSONs do MuMain:** ele não declara licença, e converter o formato não muda a origem.
- **Montar o catálogo só ouvindo o jogo:** é lento, e sons raros podem ficar de fora.
- **Usar o `stb_vorbis` desde o início:** ele leu as 3 músicas, mas a versão do laboratório aparece como afetada por uma falha conhecida. A spec cita as duas falhas e as fontes.
- **Converter as músicas em Ogg para WAV na importação:** veja o ADR 0036.
