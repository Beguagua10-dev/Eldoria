# Notas técnicas de suporte iOS (devbeta 0.2.3)

## Fontes e fatos consultados

- [Raylib on iOS: Building a C++ Game with Xcode](https://debugplay.com/posts/raylib-on-IOS): guia de 17/09/2026 conclui que raylib 5.5 sem backend iOS não vira app iOS só com `CMAKE_SYSTEM_NAME=iOS`; usa fork raylib-iOS com Xcode project, callbacks `ios_ready`, `ios_update`, `ios_destroy` e preparação de bundle. O fork citado no artigo é não oficial.
- [ghera/raylib-iOS](https://github.com/ghera/raylib-iOS): repositório tem tag `5.5.7-iOS` em `0fa3228e90c7f2717b6ad7858b3438326d957059`; a branch `release/5.5` não existe. Cópia de inspeção está fora do projeto ativo em `/home/ubuntu/work/ios-backend-review/raylib-ios`; não executar seus scripts sem revisão.
- [SDL iOS documentation](https://github.com/libsdl-org/SDL/blob/main/docs/README-ios.md): recomenda SDL3 XCFramework em apps iOS; esta não é compatibilidade direta comprovada com o backend SDL2 de Raylib 5.5.
- [SideStore](https://sidestore.io/): o projeto descreve-se como loja alternativa para sideloading e informa instalação de arquivos `.ipa` sem jailbreak.

## Limitação local comprovada

A Raylib 5.5 vendorizada em `external/raylib-5.5` não tem `PLATFORM_IOS`, UIKit backend nem app lifecycle iOS. A CMake atual configura macOS frameworks em `APPLE` e não produz IPA. A revisão alternativa precisa usar callbacks nativos em vez de `main()` e projeto Xcode. A build por Actions ainda não foi iniciada.
