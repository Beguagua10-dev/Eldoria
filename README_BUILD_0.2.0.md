# Eldoria 0.2.0 — build e distribuição

Este projeto C99 usa Raylib 5.5 vendorizada e CMake. O código foi extraído do arquivo-fonte anexado à release `v0.1.5` e atualizado para a linha 0.2.0.

## Plataformas

- Windows x86_64: workflow GitHub Actions e pacote portátil.
- macOS Intel: workflow em runner Intel, alvo declarado macOS 10.13.6+.
- macOS Apple Silicon: workflow em runner arm64, alvo macOS 11+.
- Android: workflows geram APK e AAB. Sem secrets de keystore, os arquivos usam chave debug e são apenas para QA.
- Linux não é uma plataforma oficial de distribuição; o código pode ser compilado localmente para testes.

## Build desktop local

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DELDORIA_BUILD_LINUX=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## GitHub Actions

O workflow `.github/workflows/build-020.yml` aceita `workflow_dispatch` e a tag `v0.2.0`; gera artefatos, não cria/publica uma GitHub Release por si só. Os jobs nativos macOS e Android precisam de runners GitHub com SDKs correspondentes. Para Android, configure os quatro secrets documentados nas notas de versão para assinatura de upload.

## Estado técnico

O núcleo, matemática e física iniciais do Next Engine estão integrados; o jogo ainda desenha a cena existente pelo caminho Raylib. O renderer Next Engine está experimental e não foi validado visualmente nem integrado à cena. O pipeline é ponto de partida e requer QA de dispositivo, licenças, ícones, acessibilidade, desempenho e regressão antes da venda.
