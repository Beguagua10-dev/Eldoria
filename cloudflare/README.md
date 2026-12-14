# Eldoria Downloads — Cloudflare Worker

O Worker `eldoria-downloads-api` fornece estado e uma API de verificação preparada para a página estática do GitHub Pages. O script é separado dos demais Workers da conta. Os binários da versão 0.2.3 são publicados publicamente nos ativos do GitHub Release `v0.2.3`; o site aponta diretamente para esses ativos, não para este Worker.

## Estado inicial

- `GET /api/health` informa se OAuth e R2 estão configurados.
- `POST /api/verify` valida um token OAuth do GitHub e um token Google com acesso `youtube.readonly`.
- `POST /api/download/{android|windows|macosIntel|macosAppleSilicon}` repete a validação e entrega o objeto do binding R2 privado `BUILDS` em streaming.
- **Estado publicado:** os seis artefatos da build aprovada são downloads públicos do GitHub Release, sem bloqueio por inscrição/follow. O endpoint de saúde informa que a verificação ainda não está pronta.
- As rotas `/api/download/*` que servem objetos privados do R2 não estão configuradas nem são usadas pelo site nesta versão.

## Variáveis e binding necessários

1. `ALLOWED_ORIGIN` (texto): `https://beguagua10-dev.github.io`.
2. `GITHUB_CLIENT_ID` (texto): ID público de um OAuth App com Device Flow ativado e escopo de leitura adequado. Não usar client secret no HTML.
3. `YOUTUBE_CHANNEL_ID` (texto): ID do canal associado ao handle `@ghostedgamesdeveloper`.
4. `BUILDS` (binding R2 privado): bucket com estes objetos:
   - `Eldoria-0.2.3-Android.apk`
   - `Eldoria-0.2.3-Windows-x86_64.zip`
   - `Eldoria-0.2.3-macOS-Intel.zip`
   - `Eldoria-0.2.3-macOS-Apple-Silicon.zip`

O cliente Google deve ser configurado para a origem do Pages e solicitar `https://www.googleapis.com/auth/youtube.readonly`. Não envie access tokens ao repositório, em links ou em query strings; a API aceita os tokens somente em POST e não os registra.

## Configuração pendente

R2 precisa ser habilitado no Dashboard da conta Cloudflare antes de criar o bucket e fazer upload. Também faltam os dois OAuth Client IDs e os arquivos de build em armazenamento privado. Até isso ocorrer, a página exibe o estado pendente e mantém os downloads desativados.
