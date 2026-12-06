# Eldoria 0.2.0 — notas de versão (prévia de desenvolvimento)

## Conteúdo desta atualização

- Base reconstruída a partir do código-fonte distribuído no asset da release 0.1.5, mantendo Raylib 5.5.
- Versão atualizada para 0.2.0; dimensão Vale das Lanternas, Grutas de Basalto, Fenda de Cobalto e Fornalha Rubra preservadas.
- Prólogo em três cartelas na ordem e com o texto solicitado, seguido pelo menu.
- Entrada jogável de memórias/história no menu e bíblia de campanha ampliada em `docs/HISTORIA.md`.
- Novo núcleo Next Engine com relógio de frame, perfis de qualidade, pool de jobs, matemática e física inicial; renderer experimental também compila, mas ainda não substitui o desenho Raylib da cena do jogo.
- Smoke tests para matemática, colisões/raycast/física e jobs; build Linux de desenvolvimento e cross-build Windows x86_64 concluídos.

## Ainda não é release final

A narrativa detalhada neste pacote é uma proposta de campanha, não a promessa de que todas as missões, diálogos ramificados, bosses e finais já estejam implementados. O renderizador experimental ainda exige validação visual e integração. Faltam builds executados em runners nativos para macOS e Android, testes em hardware físico, QA de controles/telas e assinatura de publicação Android com uma chave de upload que o proprietário controle. Sem testes, não se pode garantir compatibilidade nem qualidade final.

O arquivo AAB assinado com debug-key serve somente para QA e não pode ser enviado à Play Store. Configure os secrets `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS` e `ANDROID_KEY_PASSWORD` antes do build assinado de distribuição. Guarde uma cópia segura e independente do keystore.

## Requisitos macOS

- Intel: alvo declarado a partir de macOS 10.13.6.
- Apple Silicon: alvo macOS 11.0 ou posterior; não é tecnicamente correto prometer suporte do Apple Silicon ao macOS 10.13.

## Distribuição e marcas

O pipeline não publica artefatos na release automaticamente; ele os disponibiliza como artifacts da execução do GitHub Actions. A publicação requer acesso de escrita ao repositório e ação do proprietário. Linux não faz parte dos pacotes oficiais desta versão; continua disponível apenas para desenvolvimento e testes locais. Verifique autorizações de uso de Ghosted Studios, Raycast Corp. e Softman Software, além das licenças de Raylib e dos assets, antes de qualquer lançamento comercial.
