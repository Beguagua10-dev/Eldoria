/*
    Next Engine - ne_core.h
    Inicializacao, perfis de qualidade, estatisticas de frame e sistema de jobs.
*/
#ifndef NE_CORE_H
#define NE_CORE_H

#include "next_engine/ne_math.h"

typedef enum NeQuality {
    NE_QUALITY_COMPATIBLE = 0,  /* iMac 2011, GPUs integradas, Android antigo */
    NE_QUALITY_HIGH = 1,
    NE_QUALITY_ULTRA = 2
} NeQuality;

typedef struct NeConfig {
    int windowWidth;
    int windowHeight;
    const char *title;
    NeQuality quality;
    bool vsync;
    int targetFps;
    bool allowResize;
    int msaa;              /* 0, 2, 4 (aplicado apenas ao framebuffer final) */
    bool enableShadows;
    bool enableSsao;
    bool enableBloom;
    bool enableFxaa;
    bool enableVolumetric; /* raios de luz / god rays */
    float renderScale;     /* 0.5 .. 1.0 - resolucao interna do renderer */
    int shadowResolution;
    int maxLights;
} NeConfig;

typedef struct NeFrameStats {
    float frameTimeMs;
    float cpuTimeMs;
    float gpuTimeMs;
    int drawCalls;
    int instances;
    int lights;
    int triangles;
    float fps;
    float renderScale;
    int renderWidth;
    int renderHeight;
} NeFrameStats;

typedef struct NeEngine {
    NeConfig config;
    NeFrameStats stats;
    double startTime;
    double lastTime;
    float deltaTime;
    float totalTime;
    int frameIndex;
    bool initialized;
    void *renderer;
    void *physics;
    int workerCount;
    void *jobs;
} NeEngine;

/* Inicializa janela, audio e subsistemas. Retorna false em caso de falha fatal. */
bool ne_init(NeEngine *engine, const NeConfig *config);
void ne_shutdown(NeEngine *engine);

/* Atualiza relogio interno e estatisticas. Chamar uma vez por frame, antes de atualizar o jogo. */
void ne_tick(NeEngine *engine);

/* Perfis prontos. O perfil compativel foi calibrado para 512 MB de VRAM. */
NeConfig ne_config_default(NeQuality quality, int width, int height, const char *title);
const char *ne_quality_name(NeQuality quality);

/* Ajuste automatico de resolucao interna para manter a taxa de quadros alvo. */
void ne_adaptive_resolution(NeEngine *engine, float targetFps, float dt);

/* ---- Jobs (fork/join simples) ---- */
typedef void (*NeJobFn)(void *user, int index);
void ne_jobs_init(int workerCount);
void ne_jobs_shutdown(void);
void ne_jobs_run(NeJobFn fn, void *user, int count);
int ne_jobs_worker_count(void);

/* ---- Utilidades ---- */
const char *ne_platform_name(void);
bool ne_platform_is_mobile(void);
double ne_now_seconds(void);
void ne_log(const char *fmt, ...);

#endif /* NE_CORE_H */
