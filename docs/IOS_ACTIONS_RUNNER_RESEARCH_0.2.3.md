# Runner iOS do GitHub Actions: verificação

Pesquisa realizada em 12/12/2026 para o workflow iOS da devbeta 0.2.3.

- A referência oficial lista `macos-26` em arm64 e mantém `macos-15-intel` para Intel. Ela também lista `macos-26-intel`: https://docs.github.com/en/actions/reference/runners/github-hosted-runners
- O README oficial arm64 da imagem `macos-26` lista Xcode 26.6 como padrão, iOS SDK 26.5 e Xcodes 26.0.1 a 26.6 instalados: https://raw.githubusercontent.com/actions/runner-images/main/images/macos/macos-26-arm64-Readme.md
- O projeto Xcode da tag `5.5.7-iOS` tem build setting `IPHONEOS_DEPLOYMENT_TARGET=15.6`, compatível com iPhone 11 Pro Max em versões mais novas de iOS. A build de CI proposta será unsigned; instalação física exigirá assinatura/resignatura via SideStore.

Fontes oficiais consultadas diretamente, não apenas por snippets de busca. Nenhum script do fork foi executado.
