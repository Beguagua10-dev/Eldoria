/*
    Next Engine - ne_render.h
    Renderer deferred com G-buffer, iluminacao tiled, sombras em cascata,
    SSAO, bloom, tonemap ACES, FXAA e resolucao adaptativa.
*/
#ifndef NE_RENDER_H
#define NE_RENDER_H

#include "next_engine/ne_core.h"

#define NE_MAX_BATCHES 160
#define NE_MAX_LIGHTS 128
#define NE_MAX_SHADOW_CASCADES 2
#define NE_LIGHT_GRID_TILE 16
#define NE_MAX_LIGHTS_PER_TILE 32

typedef enum NeMaterialFlag {
    NE_MAT_OPAQUE = 0,
    NE_MAT_ALPHA_TEST = 1 << 0,
    NE_MAT_UNLIT = 1 << 1,
    NE_MAT_TRANSPARENT = 1 << 2,
    NE_MAT_NO_SHADOW = 1 << 3,
    NE_MAT_DOUBLE_SIDED = 1 << 4,
    NE_MAT_PARTICLE = 1 << 5
} NeMaterialFlag;

typedef struct NeCamera {
    Vector3 position;
    Vector3 target;
    Vector3 up;
    float fovy;
    float nearPlane;
    float farPlane;
    float roll;
} NeCamera;

typedef struct NeLight {
    Vector3 position;
    float radius;
    Vector3 color;
    float intensity;
    Vector3 direction;      /* usado por spot */
    float spotCos;          /* cosseno do angulo externo; <= 0 => point light */
    bool castShadow;
} NeLight;

typedef struct NeMaterial {
    Texture2D albedo;
    Color tint;
    float roughness;
    float metallic;
    float emissive;
    float uvScale;
    int flags;
} NeMaterial;

typedef struct NeEnvironment {
    Vector3 sunDirection;       /* direcao DO mundo PARA o sol */
    Vector3 sunColor;
    float sunIntensity;
    Vector3 skyTop;
    Vector3 skyHorizon;
    Vector3 groundColor;
    Vector3 fogColor;
    float fogDensity;
    float fogHeightFalloff;
    Vector3 ambientColor;
    float ambientIntensity;
    float exposure;
    Vector3 gradeLift;
    Vector3 gradeGamma;
    Vector3 gradeGain;
    float saturation;
    float vignette;
    float timeOfDay;            /* 0..1, usado para estrelas e nuvens */
    float cloudCoverage;
    float godRays;
    bool enableShadows;
    bool enableSsao;
    bool enableBloom;
    bool enableFxaa;
} NeEnvironment;

typedef struct NeInstance {
    Matrix model;
    Vector4 tint;
    Vector4 params;     /* x=uvScale, y=emissive, z=roughness, w=metallic */
} NeInstance;

typedef struct NeBatch {
    Mesh mesh;
    NeMaterial material;
    NeInstance *items;
    int count;
    int capacity;
    unsigned int vbo;
    int vboCapacity;
    bool castShadow;
    bool isParticle;
    bool visible;
} NeBatch;

typedef struct NeRenderer NeRenderer;

bool ne_renderer_init(NeRenderer **out, const NeConfig *config, int width, int height);
void ne_renderer_shutdown(NeRenderer *r);
void ne_renderer_resize(NeRenderer *r, int width, int height);
void ne_renderer_set_render_scale(NeRenderer *r, float scale);
void ne_renderer_set_quality(NeRenderer *r, NeQuality quality);

void ne_renderer_begin(NeRenderer *r, const NeCamera *camera, const NeEnvironment *environment);
void ne_renderer_clear_lights(NeRenderer *r);
int ne_renderer_add_light(NeRenderer *r, const NeLight *light);

/* Retorna um lote reutilizavel para a mesh/material informados. */
NeBatch *ne_renderer_batch(NeRenderer *r, Mesh mesh, NeMaterial material, bool castShadow, bool particle);
void ne_batch_push(NeBatch *batch, Matrix model, Color tint, float emissive);
void ne_batch_push_ex(NeBatch *batch, Matrix model, Vector4 tint, float emissive, float uvScale, float roughness, float metallic);

/* Renderiza toda a cena e faz o post-processing para o framebuffer padrao. */
void ne_renderer_end(NeRenderer *r);

/* Desenha um quad de tela cheia com um shader qualquer (util para debug/UI 3D). */
void ne_renderer_fullscreen_quad(NeRenderer *r, unsigned int shaderId);

const NeFrameStats *ne_renderer_stats(const NeRenderer *r);
unsigned int ne_renderer_hdr_texture(const NeRenderer *r);

#endif /* NE_RENDER_H */
