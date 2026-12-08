# Eldoria devbeta 0.2.1

## Novidades

- Movimento do jogador com aceleração e desaceleração graduais.
- Colisão deslizante contra estruturas construídas, sem bloquear o movimento tangencial.
- Modelos low-poly GLB para a Lanterna do Canto, o chefe Escavador de Cinzas e o chefe Vigia de Cobalto e o chefe Arconte da Fornalha Rubra.
- Fallbacks geométricos mantêm o jogo funcional quando um modelo não está disponível.
- Os assets do jogo são sincronizados para o pacote Android durante a preparação do build.
- Versão Android atualizada para `versionCode 21`.

## Validação

Build Linux de Release concluído localmente com CMake. O teste `next_engine_tests` passou, incluindo os casos de colisão deslizante e impulso. Windows, macOS e Android ainda dependem da execução do workflow `build-021.yml`.

## Observação

Os builds Android assinados com chave debug servem para teste. A publicação na Play Store exige uma chave de upload própria configurada nos secrets do GitHub Actions.
