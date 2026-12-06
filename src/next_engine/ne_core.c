#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif
#include "next_engine/ne_core.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
    /* Windows possui nomes globais iguais a tipos/funções públicos do Raylib. */
    #define Rectangle Win32Rectangle
    #define CloseWindow Win32CloseWindow
    #define ShowCursor Win32ShowCursor
    #include <windows.h>
    #undef Rectangle
    #undef CloseWindow
    #undef ShowCursor
#else
    #include <pthread.h>
    #include <unistd.h>
    #include <time.h>
#endif

/* ------------------------------------------------------------------ */
/* Configuracao / perfis                                              */
/* ------------------------------------------------------------------ */

NeConfig ne_config_default(NeQuality quality, int width, int height, const char *title)
{
    NeConfig c;
    memset(&c, 0, sizeof(c));
    c.windowWidth = width;
    c.windowHeight = height;
    c.title = title;
    c.quality = quality;
    c.vsync = true;
    c.targetFps = 60;
    c.allowResize = true;
    c.msaa = 0;
    c.enableShadows = true;
    c.enableSsao = true;
    c.enableBloom = true;
    c.enableFxaa = true;
    c.enableVolumetric = false;
    c.renderScale = 1.0f;
    c.shadowResolution = 1024;
    c.maxLights = 96;

    switch (quality)
    {
        case NE_QUALITY_COMPATIBLE:
            /* iMac 2011: Radeon HD 6xxx, 512 MB VRAM. Tudo escalavel, nada de
               render targets gigantes. 0.75 de escala interna + sombras 1024. */
            c.renderScale = 0.75f;
            c.shadowResolution = 1024;
            c.enableSsao = true;
            c.enableBloom = true;
            c.enableVolumetric = false;
            c.maxLights = 64;
            break;
        case NE_QUALITY_HIGH:
            c.renderScale = 1.0f;
            c.shadowResolution = 2048;
            c.enableVolumetric = true;
            c.maxLights = 96;
            break;
        case NE_QUALITY_ULTRA:
            c.renderScale = 1.0f;
            c.shadowResolution = 2048;
            c.enableVolumetric = true;
            c.maxLights = 128;
            c.msaa = 0;
            break;
        default: break;
    }
    return c;
}

const char *ne_quality_name(NeQuality quality)
{
    switch (quality)
    {
        case NE_QUALITY_COMPATIBLE: return "COMPATIVEL";
        case NE_QUALITY_HIGH: return "ALTO";
        case NE_QUALITY_ULTRA: return "ULTRA";
        default: return "?";
    }
}

const char *ne_platform_name(void)
{
#if defined(PLATFORM_ANDROID)
    return "ANDROID";
#elif defined(__APPLE__)
    return "MACOS";
#elif defined(_WIN32)
    return "WINDOWS";
#elif defined(__linux__)
    return "LINUX";
#else
    return "DESCONHECIDO";
#endif
}

bool ne_platform_is_mobile(void)
{
#if defined(PLATFORM_ANDROID)
    return true;
#else
    return false;
#endif
}

double ne_now_seconds(void)
{
#if defined(_WIN32)
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

void ne_log(const char *fmt, ...)
{
    char buffer[2048];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    TraceLog(LOG_INFO, "NEXT: %s", buffer);
}

/* ------------------------------------------------------------------ */
/* Inicializacao                                                      */
/* ------------------------------------------------------------------ */

bool ne_init(NeEngine *engine, const NeConfig *config)
{
    if (engine == NULL || config == NULL) return false;
    memset(engine, 0, sizeof(*engine));
    engine->config = *config;

    unsigned int flags = 0;
#if !defined(PLATFORM_ANDROID)
    if (config->allowResize) flags |= FLAG_WINDOW_RESIZABLE;
    if (config->vsync) flags |= FLAG_VSYNC_HINT;
    if (config->msaa > 1) flags |= FLAG_MSAA_4X_HINT;
#endif

    SetConfigFlags(flags);
    InitWindow(config->windowWidth, config->windowHeight, config->title);
    if (!IsWindowReady())
    {
        TraceLog(LOG_ERROR, "NEXT: falha ao criar a janela");
        return false;
    }
    SetTargetFPS(config->targetFps);
    SetExitKey(KEY_NULL);

    int cpus = 0;
#if defined(_WIN32)
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    cpus = (int)si.dwNumberOfProcessors;
#elif defined(__APPLE__)
    /* _SC_NPROCESSORS_ONLN pode ficar oculto pelo modo POSIX do AppleClang. */
    cpus = 4;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    cpus = (int)(n > 0 ? n : 1);
#endif
    if (cpus < 1) cpus = 1;
    if (cpus > 4) cpus = 4; /* mais que 4 threads nao ajuda e esquenta o celular */
    ne_jobs_init(cpus);

    engine->startTime = ne_now_seconds();
    engine->lastTime = engine->startTime;
    engine->workerCount = ne_jobs_worker_count();
    engine->initialized = true;
    ne_log("Next Engine inicializado em %s (%d threads, %dx%d)",
           ne_platform_name(), engine->workerCount, config->windowWidth, config->windowHeight);
    return true;
}

void ne_shutdown(NeEngine *engine)
{
    if (engine == NULL) return;
    ne_jobs_shutdown();
    if (IsWindowReady()) CloseWindow();
    engine->initialized = false;
}

void ne_tick(NeEngine *engine)
{
    if (engine == NULL) return;
    double now = ne_now_seconds();
    float dt = (float)(now - engine->lastTime);
    engine->lastTime = now;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.25f) dt = 0.25f;
    engine->deltaTime = dt;
    engine->totalTime += dt;
    engine->frameIndex++;

    engine->stats.frameTimeMs = dt * 1000.0f;
    engine->stats.fps = dt > 0.0f ? 1.0f / dt : 0.0f;
}

void ne_adaptive_resolution(NeEngine *engine, float targetFps, float dt)
{
    if (engine == NULL) return;
    static float accumulator = 0.0f;
    static int samples = 0;
    static float averageMs = 16.6f;
    if (dt <= 0.0f) return;
    averageMs = ne_lerpf(averageMs, dt * 1000.0f, 0.05f);
    accumulator += dt;
    samples++;
    if (accumulator < 0.75f || samples < 20) return;
    accumulator = 0.0f;
    samples = 0;

    float scale = engine->config.renderScale;
    float targetMs = 1000.0f / targetFps;
    if (averageMs > targetMs * 1.18f && scale > 0.55f)
    {
        engine->config.renderScale = ne_clampf(scale - 0.05f, 0.55f, 1.0f);
    }
    else if (averageMs < targetMs * 0.78f && scale < 1.0f)
    {
        engine->config.renderScale = ne_clampf(scale + 0.03f, 0.55f, 1.0f);
    }
}

/* ------------------------------------------------------------------ */
/* Thread pool fork/join                                              */
/* ------------------------------------------------------------------ */

typedef struct NeJobContext {
    NeJobFn fn;
    void *user;
    int count;
    int nextIndex;
    int completed;
} NeJobContext;

typedef struct NeJobSystem {
    int workerCount;
    bool running;
    NeJobContext *context;
#if defined(_WIN32)
    HANDLE threads[8];
    HANDLE mutex;
    HANDLE semWork;
    HANDLE semDone;
#else
    pthread_t threads[8];
    pthread_mutex_t mutex;
    pthread_cond_t condWork;
    pthread_cond_t condDone;
#endif
} NeJobSystem;

static NeJobSystem gJobs;

static int ne_job_fetch(NeJobContext *ctx)
{
    int index = -1;
#if defined(_WIN32)
    WaitForSingleObject(gJobs.mutex, INFINITE);
    if (ctx->nextIndex < ctx->count) index = ctx->nextIndex++;
    ReleaseMutex(gJobs.mutex);
#else
    pthread_mutex_lock(&gJobs.mutex);
    if (ctx->nextIndex < ctx->count) index = ctx->nextIndex++;
    pthread_mutex_unlock(&gJobs.mutex);
#endif
    return index;
}

static void ne_job_finish(NeJobContext *ctx)
{
#if defined(_WIN32)
    WaitForSingleObject(gJobs.mutex, INFINITE);
    ctx->completed++;
    bool done = (ctx->completed >= gJobs.workerCount);
    ReleaseMutex(gJobs.mutex);
    if (done) SetEvent(gJobs.semDone);
#else
    pthread_mutex_lock(&gJobs.mutex);
    ctx->completed++;
    bool done = (ctx->completed >= gJobs.workerCount);
    pthread_mutex_unlock(&gJobs.mutex);
    if (done) pthread_cond_signal(&gJobs.condDone);
#endif
}

static void ne_worker_loop(void)
{
    for (;;)
    {
#if defined(_WIN32)
        WaitForSingleObject(gJobs.semWork, INFINITE);
        if (!gJobs.running) break;
#else
        pthread_mutex_lock(&gJobs.mutex);
        while (gJobs.running && gJobs.context == NULL) pthread_cond_wait(&gJobs.condWork, &gJobs.mutex);
        if (!gJobs.running) { pthread_mutex_unlock(&gJobs.mutex); break; }
        pthread_mutex_unlock(&gJobs.mutex);
#endif
        NeJobContext *ctx = gJobs.context;
        if (ctx == NULL) continue;
        for (;;)
        {
            int index = ne_job_fetch(ctx);
            if (index < 0) break;
            ctx->fn(ctx->user, index);
        }
        ne_job_finish(ctx);
#if !defined(_WIN32)
        pthread_mutex_lock(&gJobs.mutex);
        while (gJobs.running && gJobs.context == ctx)
            pthread_cond_wait(&gJobs.condWork, &gJobs.mutex);
        pthread_mutex_unlock(&gJobs.mutex);
#endif
    }
}

#if defined(_WIN32)
static DWORD WINAPI ne_worker_entry(LPVOID param)
{
    (void)param;
    ne_worker_loop();
    return 0;
}
#else
static void *ne_worker_entry(void *param)
{
    (void)param;
    ne_worker_loop();
    return NULL;
}
#endif

void ne_jobs_init(int workerCount)
{
    memset(&gJobs, 0, sizeof(gJobs));
    if (workerCount < 1) workerCount = 1;
    if (workerCount > 8) workerCount = 8;
    gJobs.workerCount = workerCount;
    gJobs.running = true;
#if defined(_WIN32)
    gJobs.mutex = CreateMutex(NULL, FALSE, NULL);
    gJobs.semWork = CreateSemaphore(NULL, 0, 64, NULL);
    gJobs.semDone = CreateEvent(NULL, FALSE, FALSE, NULL);
    for (int i = 0; i < workerCount; ++i)
        gJobs.threads[i] = CreateThread(NULL, 0, ne_worker_entry, NULL, 0, NULL);
#else
    pthread_mutex_init(&gJobs.mutex, NULL);
    pthread_cond_init(&gJobs.condWork, NULL);
    pthread_cond_init(&gJobs.condDone, NULL);
    for (int i = 0; i < workerCount; ++i)
        pthread_create(&gJobs.threads[i], NULL, ne_worker_entry, NULL);
#endif
}

void ne_jobs_shutdown(void)
{
    if (gJobs.workerCount <= 0) return;
#if defined(_WIN32)
    gJobs.running = false;
    for (int i = 0; i < gJobs.workerCount; ++i) ReleaseSemaphore(gJobs.semWork, 1, NULL);
    WaitForMultipleObjects((DWORD)gJobs.workerCount, gJobs.threads, TRUE, 2000);
    for (int i = 0; i < gJobs.workerCount; ++i) CloseHandle(gJobs.threads[i]);
    CloseHandle(gJobs.mutex);
    CloseHandle(gJobs.semWork);
    CloseHandle(gJobs.semDone);
#else
    pthread_mutex_lock(&gJobs.mutex);
    gJobs.running = false;
    pthread_cond_broadcast(&gJobs.condWork);
    pthread_mutex_unlock(&gJobs.mutex);
    for (int i = 0; i < gJobs.workerCount; ++i) pthread_join(gJobs.threads[i], NULL);
    pthread_mutex_destroy(&gJobs.mutex);
    pthread_cond_destroy(&gJobs.condWork);
    pthread_cond_destroy(&gJobs.condDone);
#endif
    memset(&gJobs, 0, sizeof(gJobs));
}

void ne_jobs_run(NeJobFn fn, void *user, int count)
{
    if (fn == NULL || count <= 0) return;
    if (gJobs.workerCount <= 0 || count == 1)
    {
        for (int i = 0; i < count; ++i) fn(user, i);
        return;
    }
    NeJobContext ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.fn = fn;
    ctx.user = user;
    ctx.count = count;

#if defined(_WIN32)
    gJobs.context = &ctx;
    ResetEvent(gJobs.semDone);
    ReleaseSemaphore(gJobs.semWork, gJobs.workerCount, NULL);
    /* A thread principal tambem trabalha. */
    for (;;)
    {
        int index = ne_job_fetch(&ctx);
        if (index < 0) break;
        fn(user, index);
    }
    WaitForSingleObject(gJobs.semDone, 5000);
#else
    pthread_mutex_lock(&gJobs.mutex);
    gJobs.context = &ctx;
    pthread_cond_broadcast(&gJobs.condWork);
    pthread_mutex_unlock(&gJobs.mutex);
    for (;;)
    {
        int index = ne_job_fetch(&ctx);
        if (index < 0) break;
        fn(user, index);
    }
    pthread_mutex_lock(&gJobs.mutex);
    while (ctx.completed < gJobs.workerCount) pthread_cond_wait(&gJobs.condDone, &gJobs.mutex);
    pthread_mutex_unlock(&gJobs.mutex);
#endif
#if defined(_WIN32)
    gJobs.context = NULL;
#else
    pthread_mutex_lock(&gJobs.mutex);
    gJobs.context = NULL;
    pthread_cond_broadcast(&gJobs.condWork);
    pthread_mutex_unlock(&gJobs.mutex);
#endif
}

int ne_jobs_worker_count(void)
{
    return gJobs.workerCount;
}
