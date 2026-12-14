const SITE = "https://beguagua10-dev.github.io";
const FOLLOW = "beguagua10";
const FILES = {
  android: ["Eldoria-0.2.3-Android.apk", "application/vnd.android.package-archive"],
  androidAab: ["Eldoria-0.2.3-Android.aab", "application/octet-stream"],
  windows: ["Eldoria-0.2.3-Windows-x86_64.zip", "application/zip"],
  macosIntel: ["Eldoria-0.2.3-macOS-Intel.zip", "application/zip"],
  macosAppleSilicon: ["Eldoria-0.2.3-macOS-Apple-Silicon.zip", "application/zip"],
  iosUnsigned: ["Eldoria-0.2.3-iOS-arm64-unsigned-SideStore.ipa", "application/octet-stream"]
};

function reply(data, status, origin) {
  const h = new Headers({ "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" });
  if (origin === SITE) {
    h.set("Access-Control-Allow-Origin", SITE);
    h.set("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    h.set("Access-Control-Allow-Headers", "Content-Type");
    h.set("Vary", "Origin");
  }
  return new Response(JSON.stringify(data), { status, headers: h });
}

async function verify(body, env) {
  const gh = typeof body.githubToken === "string" ? body.githubToken : "";
  const yt = typeof body.googleToken === "string" ? body.googleToken : "";
  if (!gh || !yt) return { error: "Tokens OAuth do GitHub e Google são necessários.", status: 400 };
  if (!env.YOUTUBE_CHANNEL_ID) return { error: "YOUTUBE_CHANNEL_ID ainda não está configurado.", status: 503 };
  const headers = { Authorization: `Bearer ${gh}`, Accept: "application/vnd.github+json", "X-GitHub-Api-Version": "2022-11-28", "User-Agent": "Eldoria-Downloads" };
  const [profile, following, subscription] = await Promise.all([
    fetch("https://api.github.com/user", { headers }),
    fetch(`https://api.github.com/user/following/${FOLLOW}`, { headers }),
    fetch(`https://youtube.googleapis.com/youtube/v3/subscriptions?part=snippet&mine=true&forChannelId=${encodeURIComponent(env.YOUTUBE_CHANNEL_ID)}&maxResults=1`, { headers: { Authorization: `Bearer ${yt}`, Accept: "application/json" } })
  ]);
  if (!profile.ok) return { error: "Token GitHub inválido ou sem acesso de leitura.", status: 401 };
  if (subscription.status === 401 || subscription.status === 403) return { error: "O token Google precisa do escopo youtube.readonly.", status: 401 };
  if (!subscription.ok) return { error: "Falha ao consultar a API do YouTube.", status: 502 };
  const data = await subscription.json();
  const githubFollowing = following.status === 204;
  const youtubeSubscribed = Array.isArray(data.items) && data.items.length > 0;
  return { githubFollowing, youtubeSubscribed, verified: githubFollowing && youtubeSubscribed };
}

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const origin = request.headers.get("Origin");
    if (origin && origin !== SITE) return reply({ ok: false, message: "Origem não autorizada." }, 403, origin);
    if (request.method === "OPTIONS") return new Response(null, { status: 204, headers: { "Access-Control-Allow-Origin": SITE, "Access-Control-Allow-Methods": "GET, POST, OPTIONS", "Access-Control-Allow-Headers": "Content-Type", "Access-Control-Max-Age": "86400", Vary: "Origin" } });
    if (url.pathname === "/api/health" && request.method === "GET") {
      const verificationReady = Boolean(env.GITHUB_CLIENT_ID && env.YOUTUBE_CHANNEL_ID);
      const downloadReady = Boolean(verificationReady && env.BUILDS);
      return reply({ ok: true, verificationReady, downloadReady, message: downloadReady ? "OAuth e R2 estão configurados." : "OAuth e/ou R2 precisam ser configurados; os links estáticos são públicos." }, 200, origin);
    }
    if (url.pathname === "/api/verify" && request.method === "POST") {
      let body; try { body = await request.json(); } catch { return reply({ ok: false, message: "JSON inválido." }, 400, origin); }
      const result = await verify(body, env);
      if (result.error) return reply({ ok: false, message: result.error }, result.status, origin);
      return reply({ ok: true, ...result }, 200, origin);
    }
    const match = url.pathname.match(/^\/api\/download\/([a-zA-Z]+)$/);
    if (match && request.method === "POST") {
      if (!env.BUILDS) return reply({ ok: false, message: "Binding R2 privado BUILDS ainda não configurado." }, 503, origin);
      const file = FILES[match[1]];
      if (!file) return reply({ ok: false, message: "Plataforma inválida." }, 404, origin);
      let body; try { body = await request.json(); } catch { return reply({ ok: false, message: "JSON inválido." }, 400, origin); }
      const result = await verify(body, env);
      if (result.error) return reply({ ok: false, message: result.error }, result.status, origin);
      if (!result.verified) return reply({ ok: false, ...result, message: "Inscreva-se no YouTube e siga no GitHub antes de baixar." }, 403, origin);
      const object = await env.BUILDS.get(file[0]);
      if (!object) return reply({ ok: false, message: "Arquivo não encontrado no R2." }, 404, origin);
      const headers = new Headers({ "Content-Type": file[1], "Content-Disposition": `attachment; filename*=UTF-8''${encodeURIComponent(file[0])}`, "Cache-Control": "private, no-store", "Access-Control-Allow-Origin": SITE, Vary: "Origin" });
      if (object.size) headers.set("Content-Length", String(object.size));
      return new Response(object.body, { headers });
    }
    return reply({ ok: false, message: "Rota não encontrada." }, 404, origin);
  }
};
