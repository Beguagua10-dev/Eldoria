# Eldoria devbeta 0.2.3

## Novidades

- Esquiva com custo de stamina, breve invulnerabilidade e direção baseada no movimento do jogador.
- Combos de três golpes com janela de continuidade.
- Chefes entram em fase enfurecida quando a vida cai abaixo da metade.
- Experiência e níveis aumentam os limites de vida e stamina.
- Fluxo do jogo separado em inicialização, atualização e encerramento para desktop, Android e iOS.
- Controles touch exibidos no iOS; saves e configurações gravados em Documents.
- Versão Android atualizada para `versionCode 23`.
- A abertura mantém as três cartelas de crédito na ordem e com o texto exato solicitado.
- Permanecem as dimensões Vale das Lanternas, Grutas de Basalto, Fenda de Cobalto e Fornalha Rubra. A história continua sobre chefes drenando a energia do Canto para permitir a invasão do Vazio.

## Builds e validação

- Build Linux Release e testes locais do Next Engine e do combate: aprovados.
- Android: workflow preparado para APK e AAB; execução remota ainda precisa confirmar os artefatos.
- iOS: workflow prepara um IPA `arm64` sem assinatura. O SideStore deverá assiná-lo durante a instalação; a compatibilidade final será confirmada após a execução do GitHub Actions.

## Distribuição Android

Sem um keystore de upload próprio nos secrets do GitHub Actions, os artefatos Android usam chave de debug e servem apenas para QA. Publicar na Play Store exige configurar a chave de upload da conta.
