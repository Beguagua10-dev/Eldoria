const API_BASE = "https://eldoria-downloads-api.lomeu10.workers.dev/api";

async function refreshStatus() {
  const icon = document.querySelector("#status-icon");
  const title = document.querySelector("#status-title");
  const message = document.querySelector("#status-message");
  try {
    const response = await fetch(`${API_BASE}/health`, { headers: { Accept: "application/json" } });
    const data = await response.json();
    if (!response.ok) throw new Error(data.message || "API indisponível");
    icon.textContent = data.verificationReady ? "✓" : "!";
    icon.className = data.verificationReady ? "status-icon ok" : "status-icon";
    title.textContent = data.verificationReady ? "API pronta; fluxo de login ainda precisa ser conectado" : "Verificação real ainda em configuração";
    message.textContent = data.message || "A página e os arquivos estão públicos; a checagem OAuth/R2 não está ativa.";
  } catch {
    icon.textContent = "!";
    icon.className = "status-icon error";
    title.textContent = "Worker indisponível";
    message.textContent = "Os arquivos do GitHub Release continuam acessíveis. A verificação automática ainda não está ativa.";
  }
}

refreshStatus();
