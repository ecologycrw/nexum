# Módulo: Core

> Documento vivo. Nasce na fatia que cria o sistema e é atualizado no mesmo PR que muda o sistema.

## Responsabilidade

A base que todos os outros módulos usam: o assert, os erros por valor, os handles geracionais, a memória do quadro, uma imagem RGBA simples, o FNV-1a de 64 bits, a matemática, o SHA-256 a leitura e a escrita de bytes com limites e a conferência do UTF-8. Não depende de nenhum outro módulo da engine, não abre arquivo, não fala com o sistema operacional e não sabe o que é MU.

## Onde fica

| Alvo do build | Camada | Papel |
|---|---|---|
| `nexum_core` (`Nexum::Core`) | Engine | biblioteca; liga só o `tl::expected` e os cabeçalhos da GLM |

Cabeçalhos públicos em `Engine/Core/Public/Nexum/Core/`.

## Conceitos

- **`NEXUM_ASSERT(condição)`** (`Assert.hpp`): no build de desenvolvimento, uma condição falsa escreve `NEXUM_ASSERT failed: <condição> at <arquivo>:<linha>` e encerra o programa. No build de jogador, a condição nem é avaliada, então ela nunca pode ter efeito colateral. Serve só para erro de programação; erro de dado de fora volta por valor.
- **`Result<T>` e `Error`** (`Result.hpp`): o resultado ou o erro, com uma mensagem. Hoje é o `tl::expected` ([TD-0004](../TECH_DEBT.md)).
- **`Handle<T>` e `HandlePool<T>`** (`Handle.hpp`, `HandlePool.hpp`): o handle guarda o lugar e a geração, e o tipo do objeto faz parte dele. O pool reserva toda a memória ao ser criado e nunca cresce: cheio, ele devolve um erro. Um handle de objeto removido é recusado, mesmo com o lugar reaproveitado. Os objetos não mudam de endereço enquanto outros entram e saem. Um lugar cuja geração chegaria ao fim é aposentado.
- **`FrameArena`** (`FrameArena.hpp`): memória reservada de uma vez, entregue em pedaços alinhados e zerada a cada quadro (`Reset`). Sem espaço, devolve um erro e não muda nada. Nunca roda destrutores, por isso o `AllocateArray<T>` só aceita tipos que não precisam deles.
- **`Image` e `Rgba8`** (`Image.hpp`, `Rgba8.hpp`): largura × altura pixels, linha a linha a partir do canto de cima à esquerda. O `FromPixels` recusa uma lista com o tamanho errado. O `At(x, y)` fora da imagem é um assert.
- **`Version`** (`Version.hpp`): a versão da engine e a leitura de um texto de versão, tratado como dado de fora.
- **`Fnv1a64`** (`Fnv1a.hpp`, só no cabeçalho e `constexpr`): o FNV-1a de 64 bits (Fowler, Noll e Vo). Cada byte entra no estado com um "ou exclusivo" e uma multiplicação pelo primo. Não usa tabela nem memória, então serve para a impressão de um estado que muda a cada tick, como a da gravação ([MU: Recording](mu-recording.md)). Entram bytes (`Add`), textos sem o terminador e números (`AddLittleEndian`), estes sempre em little-endian, um byte por vez: o resultado é o mesmo em todo sistema. O `Fnv1a64Of` dá o valor de uma vez. Não é um hash criptográfico: ele acha diferenças por acidente, não as feitas de propósito.
- **A matemática** (`Math.hpp`): os tipos da GLM com os nomes da engine (`Vec2`, `Vec3`, `Vec4`, `Quat` e `Mat4` em `float`, o que a engine guarda; `DVec3`, `DQuat` e `DMat4` em `double`, para as contas que só se arredondam no fim) e as operações que a engine usa: `Dot`, `Cross`, `Length`, `Normalize`, `AngleBetween`, `RotationFromEuler`, `MakeTransform`, `TransformPoint`, `TransformDirection` e `Inverse`. As câmeras também ficam aqui: o `LookAt` (o olho olha para o próprio −Z, com o +Y para cima na tela), o `Orthographic` e o `Perspective`, que levam ao espaço da placa de vídeo do SDL GPU (x e y de −1 a 1, com o y para cima, e a profundidade de 0, perto, a 1, longe), e o `ProjectPoint`, que dá onde um ponto cai nesse espaço, já dividido por w. Os operadores (`+`, `-`, `*` e `==`) são os da GLM. As convenções são as do [ADR 0038](../adr/0038-convencoes-mao-direita-e-euler.md): mão direita, Z para cima, radianos e os ângulos de Euler girados `Rz × Ry × Rx`. Os pontos são colunas, então a matriz de um osso é pai × local, e uma matriz local é T × R. O `AngleBetween` usa o arco tangente do seno e do cosseno, que continua preciso nos ângulos pequenos. A GLM é configurada pelo `Engine/Core/CMakeLists.txt`, igual para todo arquivo que vê o cabeçalho: a troca entre `double` e `float` é sempre escrita (`Vec3{valorDouble}`), um vetor sem valores começa em zero e um quaternion ou uma matriz, na identidade, e o quaternion se escreve x, y, z, w, a ordem em que fica na memória, no modelo do cache e no glTF.
- **`Sha256`** (`Sha256.hpp`): o SHA-256 da norma FIPS 180-4, escrito à mão, sem biblioteca: o importador e a arrumação da casca das ferramentas ([Authoring](authoring.md)) só precisam saber se um arquivo mudou. O `Add` recebe a mensagem em partes de qualquer tamanho, sem pedir memória, e o `Value` dá o resultado até ali, sem encerrar a conta. O `Sha256Of` dá o valor de uma vez, e o `ToString`, os 64 dígitos hexadecimais em minúsculas, como a norma e a central os escrevem.
- **UTF-8** (`Utf8.hpp`): a única conferência de UTF-8 da engine (RFC 3629), usada pelos textos do cache, pelo texto digitado e pela arrumação das ferramentas de autoria. O `Utf8CharacterAt` dá o tamanho e o número do caractere que começa num byte, ou tamanho 0 quando nenhum começa ali: um byte de continuação sozinho, a forma mais longa de um caractere, um surrogate do UTF-16, um número depois de U+10FFFF e um caractere cortado pelo fim do texto. O `FindNotUtf8` dá o primeiro byte onde o texto deixa de ser UTF-8. Os caracteres de controle são aceitos: quem os recusa confere o número.
- **`ByteReader`** (`ByteReader.hpp`): lê dados de fora, em little-endian, byte a byte, nunca convertendo bytes em struct, então o resultado é o mesmo em todo sistema. Cada leitura diz o nome do que lê e confere os bytes que restam antes; quando não cabe, devolve o erro com o lugar ("the data is cut in the bone count: 4 bytes from byte 0, but the data ends at byte 3") e não anda. O `ReadFloat` devolve o `float` como veio, inclusive o infinito e o NaN, que cada formato decide se aceita. O `ReadPart` dá um leitor só para um bloco de tamanho conhecido, que continua contando o lugar a partir do começo dos dados. Antes de pedir memória para uma contagem lida, quem lê chama o `CheckFits`, que confere se a contagem cabe nos bytes que restam sem multiplicar; no fim de cada bloco e do arquivo, o `CheckEnd` recusa os bytes que sobram.
- **`ByteWriter`** (`ByteWriter.hpp`): escreve na ordem em que o `ByteReader` lê, com os números em little-endian e os `float` com todos os bits, inclusive o −0. Ele cresce o próprio espaço e pede memória enquanto cresce, por isso serve às ferramentas e à carga, nunca ao caminho quente. O `TakeBytes` entrega os bytes sem copiar.

## Como usar

O código de referência está em [CONVENTIONS](../CONVENTIONS.md#código-de-referência): handles no lugar de ponteiros e o quadro sem pedir memória. A tela da fundação (`Games/MuOnline/Private/Foundation/FoundationScreen.cpp`) monta o retrato do quadro numa `FrameArena`. Os três formatos do [Assets](assets.md) e as leituras do [muimport](muimport.md) leem e escrevem pelo `ByteReader` e pelo `ByteWriter`, e a conversão dos modelos do `muimport` faz as contas em `double` com a `Math.hpp`. A gravação `.mucap` e o protocolo ainda têm leitores próprios, de antes do `ByteReader`.

## Fontes da central

Não se aplica: o módulo não reproduz nada do original.

## Invariantes relevantes

- **INV-11:** memória com dono claro e handles. O pool e a arena são as peças que tornam isso possível.
- **INV-13:** caminho quente sem alocação. O pool e a arena reservam tudo no começo.
- **INV-14:** erros por valor (`Result`); o assert é só para erro de programação.
- **INV-12:** o `FromPixels` e o `ParseVersion` validam o que vem de fora, e o `ByteReader` confere os limites antes de cada acesso.
- **INV-10:** a GLM é um tipo de vocabulário: só a `Math.hpp` e a pasta `Private/` do Core escrevem `glm::`, e o resto do código usa os nomes da engine.

## Testes

Em `Engine/Core/Tests/` (`nexum_core_tests`): `HandlePoolTest.cpp`, `FrameArenaTest.cpp`, `ImageTest.cpp`, `AssertTest.cpp`, `ResultTest.cpp`, `VersionTest.cpp`, `Fnv1aTest.cpp` (os valores de teste publicados do algoritmo no documento do IETF, o mesmo valor em partes, os números em little-endian com o seu tamanho, os negativos e o cálculo em tempo de compilação), `MathTest.cpp` (as opções da GLM, a mão direita, a ordem de Euler, T × R, pai × filho, as inversas, o ângulo pequeno e as câmeras), `Sha256Test.cpp` (os valores publicados da FIPS 180-2 e do NIST, um milhão de letras em partes de todo tamanho e as bordas de um bloco), `ByteReaderTest.cpp` (cada leitura, cada corte com o lugar, as partes, o `CheckFits` sem multiplicar e os bytes que sobram), `ByteWriterTest.cpp` e `Utf8Test.cpp` (os caracteres de 1 a 4 bytes nas bordas de cada tamanho e cada jeito de um texto deixar de ser UTF-8). O `ParseVersion` tem um alvo de fuzzing (`ParseVersionFuzzTest.cpp`, com as sementes em `FuzzSeeds/ParseVersion`), que roda as sementes como um teste comum nos 3 sistemas e roda de verdade na CI do Linux com Clang. O assert falso roda num programa próprio, conferido pelo script `CheckAssertFailure.cmake` (teste do CTest `nexum_core_assert_failure_tests`), porque o assert encerra o programa inteiro.

## Itens provisórios

- [TD-0004](../TECH_DEBT.md): o `Result` usa o `tl::expected` até o C++23.
- Quando um pool enche, quem o usa decide o que fazer por cima do erro. Os pools de partículas e efeitos, que descartam o mais velho, chegam no M5.
