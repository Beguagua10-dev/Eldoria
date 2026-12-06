# Android SDK local e build 0.2.0 — referências e versões

Consulta feita em 29 de novembro de 2026 para preparar o build Android nativo.

- Android SDK Command-line Tools para Linux: pacote oficial revisionado `commandlinetools-linux-15859902_latest.zip`; URL `https://dl.google.com/android/repository/commandlinetools-linux-15859902_latest.zip`; SHA-256 oficial publicado: `4e4c464f145a7512b57d088ac6c278c03c9eea610886b35a5e0804e74eedf583`. Fonte: [Android Studio downloads](https://developer.android.com/studio).
- A cópia vendorizada de Raylib 5.5 estava sem `CMakeOptions.txt`; o arquivo foi restaurado da [tag oficial 5.5 do Raylib](https://github.com/raysan5/raylib/tree/5.5) e o guard CMake foi ajustado para não exigir X11/Wayland em Android.
- A tentativa Gradle local não gerou APK/AAB: o sandbox é `aarch64` e o AAPT2 Linux distribuído com Android Gradle Plugin falhou ao iniciar (`Syntax error: "(" unexpected`), indicando incompatibilidade do executável com a arquitetura host. O workflow usa runner `ubuntu-24.04`; ainda requer execução Actions no repositório para validação final.
- Projeto Eldoria fixa Android Platform 35, Android NDK `26.3.11579264` e CMake `3.22.1`; instalar essas versões específicas via `sdkmanager` para corresponder ao Gradle/CMake já configurados. Fonte: [Instalar e configurar NDK e CMake](https://developer.android.com/studio/projects/install-ndk).
- As tarefas Gradle para compilar release são `assembleRelease` e `bundleRelease`. Um AAB para Play precisa ser assinado com a chave privada de upload; a chave debug só serve para QA. Fonte: [Build de apps pela linha de comando](https://developer.android.com/build/building-cmdline).

## Comandos-base

```sh
sdkmanager --sdk_root="$ANDROID_HOME" --licenses
sdkmanager --sdk_root="$ANDROID_HOME" \
  "platform-tools" "platforms;android-35" "build-tools;35.0.0" \
  "ndk;26.3.11579264" "cmake;3.22.1"
cd android && gradle --no-daemon assembleRelease bundleRelease
```

A validade do pacote deve ser verificada com `apksigner verify` no APK e com `bundletool validate` no AAB. Um build assinado por debug-key não constitui artefato pronto para upload na Play Store.
