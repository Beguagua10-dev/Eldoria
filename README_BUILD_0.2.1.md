# Eldoria devbeta 0.2.1 — compilação

## Linux (CMake)

```sh
cmake -S . -B build-devbeta-021 -DCMAKE_BUILD_TYPE=Release -DELDORIA_BUILD_LINUX=ON -DELDORIA_BUILD_TESTS=ON
cmake --build build-devbeta-021 --parallel 2
ctest --test-dir build-devbeta-021 --output-on-failure
```

O executável fica em `build-devbeta-021/bin/eldoria`.

## Windows, macOS e Android

O workflow `.github/workflows/build-021.yml` mantém os alvos Windows x86_64, macOS Intel e Apple Silicon, e Android APK/AAB. Execute manualmente no GitHub Actions ou publique a tag `v0.2.1`. Os artefatos Android com assinatura debug são para QA; use os secrets `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS` e `ANDROID_KEY_PASSWORD` para assinatura de upload.

Veja também [notas da versão](docs/RELEASE_NOTES_0.2.1.md) e [história](docs/HISTORIA.md).
