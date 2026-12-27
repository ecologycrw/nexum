# A gravação de referência do OpenMU

O `openmu-two-players.mucap` é uma sessão de cerca de 20 segundos no mundo, gravada pelo `MuClient` no [OpenMU](https://github.com/MUnique/OpenMU) 0.10.1 local, a imagem de teste do `tests/integration/openmu/compose.yaml`. A gravação guarda o que o servidor enviou no mundo e as ordens de andar do personagem. O que o servidor enviou vem do OpenMU: os números de itens e de NPCs, as posições e os nomes dos personagens de teste `test0Dk` e `test1Dk`. Esse conteúdo segue a licença MIT do OpenMU, copiada em [third_party/openmu/LICENSE](../../../../third_party/openmu/LICENSE) (Copyright 2017 MUnique). Conta e senha nunca entram no arquivo ([spec da fatia 2](../../../../specs/0002-gravacao-e-replay/spec.md), decisão 5).

- **O que ela tem** (fatia 9, T23, no lugar da gravação da fatia 2): 2.271 bytes, com 32 mensagens, 8 ordens de andar, 21 ticks e 4 pontos de controle.
  - A `test0Dk` entra em (135, 125), no mapa 0, vai até (140, 124) e anda entre esse ponto e (144, 130), em volta da estátua do meio da cidade. O servidor confirmou os 8 pedidos, e a gravação acaba no meio do último.
  - A `test1Dk` aparece aos 2,3 s, em (137, 134), e sai da visão aos 10,4 s.
  - No fim, a visão tem 6 objetos: a `test0Dk` e cinco NPCs.
- **Cópia:** a semente `../FuzzSeeds/Recording/openmu-two-players.bin` do alvo de fuzzing `muonline_recording` tem os mesmos bytes.
- **Quem usa:** os testes da biblioteca em `../ReplayServerTest.cpp`, `../AroundPanelTest.cpp` e `../MapSessionTest.cpp` e, em `Games/MuOnline/App/CMakeLists.txt`, o `muclient_replays_the_reference_recording`, o `muclient_fails_a_replay_stopped_before_its_end` e os dois iguais da ferramenta do mapa.
- **Para refazer:** siga o [DEV.md](../../../../docs/setup/DEV.md#refazer-a-gravação-de-referência), e troque as duas cópias juntas.
