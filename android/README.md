# Eldoria 0.2.0 para Android

O módulo Android compila o jogo em C99 com Raylib 5.5 e o Next Engine inicial. Os assets são empacotados a partir da pasta `assets/` do projeto. O jogo foi configurado para `minSdk 23`, `compileSdk 35`, `targetSdk 35` e as ABIs `arm64-v8a` e `armeabi-v7a`.

## Ferramentas necessárias

Use JDK 17 ou superior, Gradle 8.7, Android SDK Platform 35, Build Tools 35.0.0, Android NDK `26.3.11579264` e CMake `3.22.1`. Defina `ANDROID_HOME` ou `ANDROID_SDK_ROOT` para a pasta do SDK. Em GitHub Actions, o workflow `.github/workflows/build-020.yml` instala essas versões.

## Compilar

Na pasta `android/`, rode:

```bash
gradle --no-daemon :app:assembleDebug :app:assembleRelease :app:bundleRelease
```

Os arquivos esperados são:

- `app/build/outputs/apk/debug/app-debug.apk` — instalação para QA;
- `app/build/outputs/apk/release/app-release.apk` — APK assinado;
- `app/build/outputs/bundle/release/app-release.aab` — Android App Bundle.

## Assinatura

Sem keystore fornecido, o build release usa a chave debug local criada para QA. **Esse APK/AAB assinado por chave debug não está pronto para publicar na Play Store.** Para distribuição, configure um keystore de upload próprio e as variáveis `ELDORIA_KEYSTORE_PATH`, `ELDORIA_KEYSTORE_PASSWORD`, `ELDORIA_KEY_ALIAS` e `ELDORIA_KEY_PASSWORD` (ou os secrets equivalentes do workflow). Nunca inclua a chave privada dentro do ZIP-fonte.

Antes de uma publicação comercial, conclua a verificação de licenças e atribuições de assets descrita em `docs/ASSET_ATTRIBUTION_AUDIT.md`. A compatibilidade e o desempenho também precisam ser testados em aparelhos Android reais.
