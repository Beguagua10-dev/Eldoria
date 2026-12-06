#include "next_engine/ne_render.h"
#include "raymath.h"
#include "rlgl.h"

#include <stdlib.h>
#include <stddef.h>
#include <string.h>

/* O shader e os FBOs sao deliberadamente OpenGL 3.3 / ES3, sem dependencia
   de compute/RT. O preset compatibilidade usa FBOs de 640x360-1280x720. */
struct NeRenderer {
    NeConfig config;
    int screenWidth, screenHeight, width, height;
    float scale;
    NeQuality quality;
    RenderTexture2D gbuffer;
    RenderTexture2D hdr;
    RenderTexture2D shadow[NE_MAX_SHADOW_CASCADES];
    RenderTexture2D bloom[2];
    Shader geometryShader, shadowShader, lightingShader, skyShader, ssaoShader, blurShader, postShader, particleShader;
    bool gbufferReady, hdrReady, shadowReady[2], bloomReady[2];
    bool geometryReady, shadowShaderReady, lightingReady, skyReady, ssaoReady, blurReady, postReady, particleReady;
    int locView, locProj, locTexture, locTint, locRoughMetal, locEmissive, locCamera, locSun, locSunColor, locSkyTop, locSkyHorizon;
    int locAmbient, locAmbientIntensity, locExposure, locFogColor, locFogDensity, locTime, locLightCount;
    int locLightPosRad, locLightColorInt, locInvViewProj, locShadowMatrix0, locShadowMatrix1;
    int locShadowMap0, locShadowMap1, locShadowTexel0, locShadowTexel1, locAo, locBloom, locResolution;
    int locGradeLift, locGradeGamma, locGradeGain, locSaturation, locVignette, locGodRays;
    Matrix view, projection, viewProjection, invViewProjection;
    NeCamera camera;
    NeEnvironment environment;
    NeLight lights[NE_MAX_LIGHTS];
    int lightCount;
    NeBatch batches[NE_MAX_BATCHES];
    int batchCount;
    NeFrameStats stats;
    unsigned int fsVao, fsVbo;
    bool fullscreenReady;
    float frameTime;
};

static const char *NE_GBUFFER_VS =
"#version 330\n"
"in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal; in vec4 instanceTransform0; in vec4 instanceTransform1; in vec4 instanceTransform2; in vec4 instanceTransform3; in vec4 instanceTint; in vec4 instanceParams;\n"
"uniform mat4 mvp; uniform mat4 matView; uniform mat4 matProjection; uniform int uInstanced; uniform vec4 uTint; uniform vec4 uParams;\n"
"out vec2 vUv; out vec3 vWorld; out vec3 vNormal; out vec4 vTint; out vec4 vParams;\n"
"void main(){ mat4 model=mat4(1.0); if(uInstanced==1) model=mat4(instanceTransform0,instanceTransform1,instanceTransform2,instanceTransform3); vec4 world=model*vec4(vertexPosition,1.0); vWorld=world.xyz; vNormal=normalize(mat3(model)*vertexNormal); vUv=vertexTexCoord*(uInstanced==1?instanceParams.x:uParams.x); vTint=uInstanced==1?instanceTint:uTint; vParams=uInstanced==1?instanceParams:uParams; gl_Position=matProjection*matView*world; }\n";
static const char *NE_GBUFFER_FS =
"#version 330\n"
"in vec2 vUv; in vec3 vWorld; in vec3 vNormal; in vec4 vTint; in vec4 vParams;\n"
"uniform sampler2D texture0; uniform int uHasTexture; uniform vec3 uCameraPos;\n"
"layout(location=0) out vec4 gAlbedo; layout(location=1) out vec4 gNormal; layout(location=2) out vec4 gMaterial; layout(location=3) out vec4 gPosition;\n"
"void main(){ vec4 a=vTint; if(uHasTexture==1) a*=texture(texture0,vUv); if(a.a<0.45) discard; vec3 n=normalize(vNormal); gAlbedo=vec4(a.rgb,1.0); gNormal=vec4(n*0.5+0.5,1.0); gMaterial=vec4(clamp(vParams.z,0.02,1.0),clamp(vParams.w,0.0,1.0),max(vParams.y,0.0),1.0); gPosition=vec4(vWorld,1.0); }\n";
static const char *NE_SHADOW_VS =
"#version 330\n"
"in vec3 vertexPosition; in vec2 vertexTexCoord; in vec4 instanceTransform0; in vec4 instanceTransform1; in vec4 instanceTransform2; in vec4 instanceTransform3; in vec4 instanceTint; in vec4 instanceParams;\n"
"uniform mat4 mvp; uniform mat4 lightViewProj; uniform int uInstanced; uniform vec4 uTint; uniform vec4 uParams; out vec2 vUv; out float vAlpha;\n"
"void main(){mat4 model=mat4(1.0); if(uInstanced==1)model=mat4(instanceTransform0,instanceTransform1,instanceTransform2,instanceTransform3); vUv=vertexTexCoord*(uInstanced==1?instanceParams.x:uParams.x); vAlpha=(uInstanced==1?instanceTint:uTint).a; gl_Position=lightViewProj*model*vec4(vertexPosition,1.0);}\n";
static const char *NE_SHADOW_FS =
"#version 330\n"
"in vec2 vUv; in float vAlpha; uniform sampler2D texture0; uniform int uHasTexture; out vec4 fragColor; void main(){ if(vAlpha<0.45)discard; if(uHasTexture==1 && texture(texture0,vUv).a<0.45)discard; fragColor=vec4(1.0); }\n";
static const char *NE_SKY_VS =
"#version 330\n"
"in vec3 vertexPosition; out vec2 vUv; void main(){vUv=vertexPosition.xy*0.5+0.5;gl_Position=vec4(vertexPosition,1.0);}\n";
static const char *NE_SKY_FS =
"#version 330\n"
"in vec2 vUv; out vec4 fragColor; uniform mat4 uInvViewProj; uniform vec3 uCameraPos; uniform vec3 uSkyTop; uniform vec3 uSkyHorizon; uniform vec3 uSunDir; uniform vec3 uSunColor; uniform float uSunIntensity; uniform float uTime; uniform float uCloudCoverage; uniform float uFogDensity;\n"
"float hash(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);} float noise(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);}\n"
"void main(){vec4 farP=uInvViewProj*vec4(vUv*2.0-1.0,1.0,1.0);vec3 dir=normalize(farP.xyz/farP.w-uCameraPos);float h=max(dir.y,0.0);vec3 col=mix(uSkyHorizon,uSkyTop,pow(h,0.55));float sun=max(dot(dir,normalize(-uSunDir)),0.0);col+=uSunColor*pow(sun,320.0)*uSunIntensity*5.0;col+=uSunColor*pow(sun,12.0)*uSunIntensity*0.24;float cloud=noise(dir.xz*13.0+uTime*0.008);cloud*=noise(dir.xz*37.0-uTime*0.012);float mask=smoothstep(1.0-uCloudCoverage,1.0-uCloudCoverage+0.20,cloud)*smoothstep(0.01,0.20,dir.y);col=mix(col,col*0.78+vec3(0.12,0.15,0.17),mask*0.58);if(dir.y<0.0)col=mix(uSkyHorizon*0.72,uSkyHorizon,exp(dir.y*7.0));fragColor=vec4(col,1.0);}\n";
static const char *NE_FS_TRI =
"#version 330\n"
"out vec2 vUv; void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);vUv=p;gl_Position=vec4(p*2.0-1.0,0.0,1.0);}\n";
static const char *NE_LIGHTING_FS =
"#version 330\n"
"in vec2 vUv; out vec4 fragColor; uniform sampler2D uAlbedo; uniform sampler2D uNormal; uniform sampler2D uMaterial; uniform sampler2D uPosition; uniform sampler2D uDepth; uniform sampler2D uShadow0; uniform sampler2D uShadow1; uniform sampler2D uAo; uniform sampler2D uBloom; uniform mat4 uInvViewProj; uniform mat4 uShadowMatrix0; uniform mat4 uShadowMatrix1; uniform vec3 uCameraPos; uniform vec3 uSunDir; uniform vec3 uSunColor; uniform float uSunIntensity; uniform vec3 uAmbient; uniform float uAmbientIntensity; uniform vec3 uFogColor; uniform float uFogDensity; uniform float uExposure; uniform int uLightCount; uniform vec4 uLightPosRad[128]; uniform vec4 uLightColorInt[128]; uniform vec2 uShadowTexel0; uniform vec2 uShadowTexel1; uniform float uTime; uniform float uGodRays;\n"
"float shadowMap(sampler2D sm, vec4 lp, vec2 texel){vec3 p=lp.xyz/lp.w*0.5+0.5;if(p.z>1.0||p.x<0.0||p.x>1.0||p.y<0.0||p.y>1.0)return 1.0;float bias=max(0.00035*(1.0-dot(normalize(texture(uNormal,vUv).xyz*2.0-1.0),normalize(-uSunDir))),0.00008);float s=0.0;for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++){float d=texture(sm,p.xy+vec2(x,y)*texel).r;s+=p.z-bias<=d?1.0:0.12;}return s/9.0;}\n"
"void main(){float depth=texture(uDepth,vUv).r; if(depth>=0.99999){fragColor=vec4(0.0);return;}vec3 albedo=texture(uAlbedo,vUv).rgb;vec3 N=normalize(texture(uNormal,vUv).xyz*2.0-1.0);vec4 mat=texture(uMaterial,vUv);vec3 P=texture(uPosition,vUv).xyz;vec3 V=normalize(uCameraPos-P);float rough=max(mat.r,0.035),metal=mat.g,emissive=mat.b;float ao=texture(uAo,vUv).r;vec3 L=normalize(-uSunDir);float ndl=max(dot(N,L),0.0);vec4 lp0=uShadowMatrix0*vec4(P,1.0);float sh0=shadowMap(uShadow0,lp0,uShadowTexel0);float sh=sh0;vec3 result=albedo*uAmbient*uAmbientIntensity*ao;vec3 H=normalize(L+V);float spec=pow(max(dot(N,H),0.0),mix(160.0,5.0,rough));vec3 F0=mix(vec3(0.04),albedo,metal);result+=(albedo*(1.0-metal)*ndl+F0*spec*mix(1.0,0.35,rough))*uSunColor*uSunIntensity*sh;for(int i=0;i<128;i++){if(i>=uLightCount)break;vec3 delta=uLightPosRad[i].xyz-P;float d=length(delta);float radius=max(uLightPosRad[i].w,0.001);if(d>=radius)continue;vec3 l=delta/max(d,0.001);float att=pow(max(1.0-d/radius,0.0),2.0)/(1.0+0.08*d*d);float nl=max(dot(N,l),0.0);vec3 h=normalize(l+V);float sp=pow(max(dot(N,h),0.0),mix(128.0,4.0,rough));vec3 fc=uLightColorInt[i].rgb*uLightColorInt[i].a;result+=(albedo*(1.0-metal)*nl+F0*sp)*fc*att;}result+=albedo*emissive;vec3 worldDir=normalize(P-uCameraPos);float fog=1.0-exp(-uFogDensity*length(P-uCameraPos)*(0.45+max(worldDir.y,0.0)*0.55));result=mix(result,uFogColor,clamp(fog,0.0,0.88));result+=texture(uBloom,vUv).rgb;result*=ao;fragColor=vec4(result,1.0);}\n";
static const char *NE_AO_FS =
"#version 330\n"
"in vec2 vUv; out vec4 fragColor; uniform sampler2D uDepth; uniform sampler2D uNormal; uniform sampler2D uPosition; uniform vec2 uResolution; uniform float uRadius; const vec2 K[12]=vec2[12](vec2(1,0),vec2(-1,0),vec2(0,1),vec2(0,-1),vec2(.707,.707),vec2(-.707,.707),vec2(.707,-.707),vec2(-.707,-.707),vec2(.383,.924),vec2(-.383,.924),vec2(.924,.383),vec2(-.924,.383)); void main(){vec3 p=texture(uPosition,vUv).xyz;vec3 n=normalize(texture(uNormal,vUv).xyz*2.0-1.0);float d=texture(uDepth,vUv).r;float occ=0.0;for(int i=0;i<12;i++){vec2 uv=vUv+K[i]*uRadius/uResolution;float sd=texture(uDepth,uv).r;vec3 sp=texture(uPosition,uv).xyz;float range=1.0-smoothstep(0.0,uRadius*3.0,length(sp-p));occ+=step(0.001,d-sd)*range*max(0.0,dot(n,normalize(sp-p)));}float ao=clamp(1.0-occ/12.0,0.48,1.0);fragColor=vec4(ao,ao,ao,1.0);}\n";
static const char *NE_BLUR_FS =
"#version 330\n"
"in vec2 vUv; out vec4 fragColor; uniform sampler2D texture0; uniform vec2 uTexel; uniform int uHorizontal; void main(){vec2 axis=uHorizontal==1?vec2(uTexel.x,0.0):vec2(0.0,uTexel.y);vec3 c=texture(texture0,vUv).rgb*0.227027;c+=texture(texture0,vUv+axis*1.384615).rgb*0.316216;c+=texture(texture0,vUv-axis*1.384615).rgb*0.316216;c+=texture(texture0,vUv+axis*3.230769).rgb*0.070270;c+=texture(texture0,vUv-axis*3.230769).rgb*0.070270;fragColor=vec4(c,1.0);}\n";
static const char *NE_POST_FS =
"#version 330\n"
"in vec2 vUv; out vec4 fragColor; uniform sampler2D texture0; uniform vec2 uResolution; uniform int uFxaa; uniform float uExposure; uniform float uTime; uniform vec3 uLift; uniform vec3 uGamma; uniform vec3 uGain; uniform float uSaturation; uniform float uVignette; vec3 aces(vec3 x){return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0);} void main(){vec2 px=1.0/uResolution;vec3 c=texture(texture0,vUv).rgb;if(uFxaa==1){vec3 nw=texture(texture0,vUv+vec2(-px.x,px.y)).rgb;vec3 ne=texture(texture0,vUv+px).rgb;vec3 sw=texture(texture0,vUv-px).rgb;vec3 se=texture(texture0,vUv+vec2(px.x,-px.y)).rgb;float l=dot(c,vec3(.299,.587,.114));float ln=dot(nw,vec3(.299,.587,.114)),le=dot(ne,vec3(.299,.587,.114)),ls=dot(sw,vec3(.299,.587,.114)),lr=dot(se,vec3(.299,.587,.114));float lo=min(l,min(min(ln,le),min(ls,lr))),hi=max(l,max(max(ln,le),max(ls,lr)));if(hi-lo>max(0.04,hi*0.15))c=mix(c,(nw+ne+sw+se+c)/5.0,0.45);}c*=uExposure;c=aces(c);c=(c+uLift)*(uGain+vec3(0.0001));c=pow(max(c,vec3(0.0)),1.0/max(uGamma,vec3(0.01)));float lum=dot(c,vec3(.2126,.7152,.0722));c=mix(vec3(lum),c,uSaturation);float v=1.0-uVignette*smoothstep(0.25,0.9,length(vUv-0.5));c*=v;float grain=(fract(sin(dot(vUv*uResolution+uTime,vec2(12.9898,78.233)))*43758.5453)-0.5)*0.012;c+=grain;fragColor=vec4(clamp(c,0.0,1.0),1.0);}\n";
static const char *NE_INSTANCE_VS =
"#version 330\n"
"in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal; in vec4 instanceTransform0; in vec4 instanceTransform1; in vec4 instanceTransform2; in vec4 instanceTransform3; in vec4 instanceTint; in vec4 instanceParams; uniform mat4 matView; uniform mat4 matProjection; out vec2 vUv; out vec3 vWorld; out vec3 vNormal; out vec4 vTint; out vec4 vParams; void main(){mat4 M=mat4(instanceTransform0,instanceTransform1,instanceTransform2,instanceTransform3);vec4 w=M*vec4(vertexPosition,1.0);vWorld=w.xyz;vNormal=normalize(mat3(M)*vertexNormal);vUv=vertexTexCoord*instanceParams.x;vTint=instanceTint;vParams=instanceParams;gl_Position=matProjection*matView*w;}\n";
static const char *NE_PARTICLE_FS =
"#version 330\n"
"in vec2 vUv; in vec3 vWorld; in vec3 vNormal; in vec4 vTint; in vec4 vParams; uniform sampler2D texture0; uniform int uHasTexture; out vec4 fragColor; void main(){float a=1.0;vec3 c=vTint.rgb;if(uHasTexture==1){vec4 t=texture(texture0,vUv);c*=t.rgb;a=t.a*vTint.a;}else{vec2 p=vUv*2.0-1.0;float r=dot(p,p);a=1.0-smoothstep(0.65,1.0,r);c*=1.0-r*0.32;}fragColor=vec4(c*(1.0+vParams.y),a);}\n";

static Shader ne_load_shader(const char *vs, const char *fs, bool *ready)
{
    Shader s = LoadShaderFromMemory(vs, fs);
    *ready = IsShaderValid(s);
    return s;
}

static void ne_release_rt(RenderTexture2D *rt, bool *ready)
{
    if (*ready) UnloadRenderTexture(*rt);
    memset(rt, 0, sizeof(*rt));
    *ready = false;
}

static bool ne_make_targets(NeRenderer *r)
{
    ne_release_rt(&r->gbuffer, &r->gbufferReady);
    ne_release_rt(&r->hdr, &r->hdrReady);
    for (int i = 0; i < 2; ++i) ne_release_rt(&r->bloom[i], &r->bloomReady[i]);
    r->width = (int)((float)r->screenWidth * r->scale);
    r->height = (int)((float)r->screenHeight * r->scale);
    if (r->width < 320) r->width = 320;
    if (r->height < 180) r->height = 180;
    /* Limite defensivo de VRAM; resolucao 4K nao pode explodir no perfil legado. */
    if (r->width > 2048) r->width = 2048;
    if (r->height > 1536) r->height = 1536;
    r->gbuffer = LoadRenderTexture(r->width, r->height);
    r->gbufferReady = r->gbuffer.id != 0;
    if (!r->gbufferReady) return false;
    r->hdr = LoadRenderTexture(r->width, r->height);
    r->hdrReady = r->hdr.id != 0;
    if (!r->hdrReady) return false;
    int bw = r->width / 2, bh = r->height / 2;
    if (bw < 160) bw = 160;
    if (bh < 90) bh = 90;
    for (int i = 0; i < 2; ++i)
    {
        r->bloom[i] = LoadRenderTexture(bw, bh);
        r->bloomReady[i] = r->bloom[i].id != 0;
    }
    r->stats.renderWidth = r->width;
    r->stats.renderHeight = r->height;
    return r->hdrReady;
}

static void ne_fullscreen_init(NeRenderer *r)
{
    /* Full-screen triangle, no vertex buffer required in GL 3.3. */
    r->fullscreenReady = true;
}

static void ne_set_sampler(Shader s, const char *name, int unit)
{
    int loc = GetShaderLocation(s, name);
    if (loc >= 0) SetShaderValue(s, loc, &unit, SHADER_UNIFORM_INT);
}

bool ne_renderer_init(NeRenderer **out, const NeConfig *config, int width, int height)
{
    if (out == NULL || config == NULL) return false;
    *out = NULL;
    NeRenderer *r = (NeRenderer *)calloc(1, sizeof(NeRenderer));
    if (!r) return false;
    r->config = *config;
    r->quality = config->quality;
    r->scale = config->renderScale;
    r->screenWidth = width;
    r->screenHeight = height;

    r->geometryShader = ne_load_shader(NE_GBUFFER_VS, NE_GBUFFER_FS, &r->geometryReady);
    r->shadowShader = ne_load_shader(NE_SHADOW_VS, NE_SHADOW_FS, &r->shadowShaderReady);
    r->lightingShader = ne_load_shader(NE_FS_TRI, NE_LIGHTING_FS, &r->lightingReady);
    r->skyShader = ne_load_shader(NE_SKY_VS, NE_SKY_FS, &r->skyReady);
    r->ssaoShader = ne_load_shader(NE_FS_TRI, NE_AO_FS, &r->ssaoReady);
    r->blurShader = ne_load_shader(NE_FS_TRI, NE_BLUR_FS, &r->blurReady);
    r->postShader = ne_load_shader(NE_FS_TRI, NE_POST_FS, &r->postReady);
    r->particleShader = ne_load_shader(NE_INSTANCE_VS, NE_PARTICLE_FS, &r->particleReady);
    if (!r->geometryReady || !r->lightingReady || !r->skyReady || !r->postReady)
    {
        TraceLog(LOG_WARNING, "NEXT: shaders modernos indisponiveis; renderer compatibility sera usado");
        if (r->geometryReady) UnloadShader(r->geometryShader);
        if (r->shadowShaderReady) UnloadShader(r->shadowShader);
        if (r->lightingReady) UnloadShader(r->lightingShader);
        if (r->skyReady) UnloadShader(r->skyShader);
        if (r->ssaoReady) UnloadShader(r->ssaoShader);
        if (r->blurReady) UnloadShader(r->blurShader);
        if (r->postReady) UnloadShader(r->postShader);
        if (r->particleReady) UnloadShader(r->particleShader);
        free(r);
        return false;
    }
    ne_set_sampler(r->lightingShader, "uAlbedo", 0);
    ne_set_sampler(r->lightingShader, "uNormal", 1);
    ne_set_sampler(r->lightingShader, "uMaterial", 2);
    ne_set_sampler(r->lightingShader, "uPosition", 3);
    ne_set_sampler(r->lightingShader, "uDepth", 4);
    ne_set_sampler(r->lightingShader, "uShadow0", 5);
    ne_set_sampler(r->lightingShader, "uShadow1", 6);
    ne_set_sampler(r->lightingShader, "uAo", 7);
    ne_set_sampler(r->lightingShader, "uBloom", 8);
    ne_set_sampler(r->ssaoShader, "uDepth", 0);
    ne_set_sampler(r->ssaoShader, "uNormal", 1);
    ne_set_sampler(r->ssaoShader, "uPosition", 2);
    ne_set_sampler(r->postShader, "texture0", 0);
    ne_set_sampler(r->blurShader, "texture0", 0);
    r->locView = GetShaderLocation(r->geometryShader, "matView");
    r->locProj = GetShaderLocation(r->geometryShader, "matProjection");
    r->locCamera = GetShaderLocation(r->lightingShader, "uCameraPos");
    r->locLightCount = GetShaderLocation(r->lightingShader, "uLightCount");
    r->locLightPosRad = GetShaderLocation(r->lightingShader, "uLightPosRad");
    r->locLightColorInt = GetShaderLocation(r->lightingShader, "uLightColorInt");
    r->locResolution = GetShaderLocation(r->postShader, "uResolution");
    r->locExposure = GetShaderLocation(r->postShader, "uExposure");
    r->locTime = GetShaderLocation(r->postShader, "uTime");
    r->locSun = GetShaderLocation(r->lightingShader, "uSunDir");
    r->locSunColor = GetShaderLocation(r->lightingShader, "uSunColor");
    r->locAmbient = GetShaderLocation(r->lightingShader, "uAmbient");
    r->locAmbientIntensity = GetShaderLocation(r->lightingShader, "uAmbientIntensity");
    r->locFogColor = GetShaderLocation(r->lightingShader, "uFogColor");
    r->locFogDensity = GetShaderLocation(r->lightingShader, "uFogDensity");
    r->locSkyTop = GetShaderLocation(r->skyShader, "uSkyTop");
    r->locSkyHorizon = GetShaderLocation(r->skyShader, "uSkyHorizon");

    ne_fullscreen_init(r);
    if (!ne_make_targets(r))
    {
        TraceLog(LOG_WARNING, "NEXT: FBO indisponivel para deferred renderer");
        ne_renderer_shutdown(r);
        return false;
    }
    *out = r;
    TraceLog(LOG_INFO, "NEXT: deferred renderer pronto (%dx%d, escala %.2f)", r->width, r->height, r->scale);
    return true;
}

static void ne_clear_batches(NeRenderer *r)
{
    for (int i = 0; i < r->batchCount; ++i) r->batches[i].count = 0;
    r->batchCount = 0;
    r->stats.drawCalls = 0;
    r->stats.instances = 0;
    r->stats.triangles = 0;
}

void ne_renderer_shutdown(NeRenderer *r)
{
    if (!r) return;
    ne_release_rt(&r->gbuffer, &r->gbufferReady);
    ne_release_rt(&r->hdr, &r->hdrReady);
    for (int i = 0; i < 2; ++i) ne_release_rt(&r->bloom[i], &r->bloomReady[i]);
    for (int i = 0; i < r->batchCount; ++i) free(r->batches[i].items);
    if (r->geometryReady) UnloadShader(r->geometryShader);
    if (r->shadowShaderReady) UnloadShader(r->shadowShader);
    if (r->lightingReady) UnloadShader(r->lightingShader);
    if (r->skyReady) UnloadShader(r->skyShader);
    if (r->ssaoReady) UnloadShader(r->ssaoShader);
    if (r->blurReady) UnloadShader(r->blurShader);
    if (r->postReady) UnloadShader(r->postShader);
    if (r->particleReady) UnloadShader(r->particleShader);
    free(r);
}

void ne_renderer_resize(NeRenderer *r, int width, int height)
{
    if (!r || width <= 0 || height <= 0) return;
    r->screenWidth = width;
    r->screenHeight = height;
    ne_make_targets(r);
}

void ne_renderer_set_render_scale(NeRenderer *r, float scale)
{
    if (!r) return;
    scale = ne_clampf(scale, 0.50f, 1.0f);
    if (fabsf(r->scale - scale) < 0.015f) return;
    r->scale = scale;
    r->config.renderScale = scale;
    ne_make_targets(r);
}

void ne_renderer_set_quality(NeRenderer *r, NeQuality quality)
{
    if (!r) return;
    r->quality = quality;
    r->config.quality = quality;
    if (quality == NE_QUALITY_COMPATIBLE) r->config.renderScale = fminf(r->config.renderScale, 0.80f);
    else if (quality == NE_QUALITY_HIGH && r->config.renderScale < 0.8f) r->config.renderScale = 1.0f;
    ne_renderer_set_render_scale(r, r->config.renderScale);
}

void ne_renderer_begin(NeRenderer *r, const NeCamera *camera, const NeEnvironment *environment)
{
    if (!r || !camera || !environment) return;
    r->camera = *camera;
    r->environment = *environment;
    r->frameTime = (float)GetTime();
    r->view = MatrixLookAt(camera->position, camera->target, camera->up);
    r->projection = MatrixPerspective(camera->fovy * NE_DEG2RAD, (double)r->width / (double)r->height, camera->nearPlane, camera->farPlane);
    r->viewProjection = MatrixMultiply(r->view, r->projection);
    r->invViewProjection = MatrixInvert(r->viewProjection);
    r->lightCount = 0;
    ne_clear_batches(r);
    if (!r->gbufferReady) return;
    BeginTextureMode(r->gbuffer);
    ClearBackground((Color){ 0, 0, 0, 255 });
    EndTextureMode();
}

void ne_renderer_clear_lights(NeRenderer *r)
{
    if (r) r->lightCount = 0;
}

int ne_renderer_add_light(NeRenderer *r, const NeLight *light)
{
    if (!r || !light || r->lightCount >= NE_MAX_LIGHTS) return -1;
    r->lights[r->lightCount] = *light;
    return r->lightCount++;
}

NeBatch *ne_renderer_batch(NeRenderer *r, Mesh mesh, NeMaterial material, bool castShadow, bool particle)
{
    if (!r) return NULL;
    for (int i = 0; i < r->batchCount; ++i)
    {
        NeBatch *b = &r->batches[i];
        if (b->mesh.vaoId == mesh.vaoId && b->material.albedo.id == material.albedo.id &&
            b->material.tint.r == material.tint.r && b->material.tint.g == material.tint.g &&
            b->material.tint.b == material.tint.b && b->material.roughness == material.roughness &&
            b->material.metallic == material.metallic && b->material.flags == material.flags &&
            b->castShadow == castShadow && b->isParticle == particle) return b;
    }
    if (r->batchCount >= NE_MAX_BATCHES) return NULL;
    NeBatch *b = &r->batches[r->batchCount++];
    memset(b, 0, sizeof(*b));
    b->mesh = mesh;
    b->material = material;
    b->castShadow = castShadow;
    b->isParticle = particle;
    b->capacity = 64;
    b->items = (NeInstance *)malloc(sizeof(NeInstance) * (size_t)b->capacity);
    if (!b->items) { r->batchCount--; return NULL; }
    return b;
}

void ne_batch_push_ex(NeBatch *batch, Matrix model, Vector4 tint, float emissive, float uvScale, float roughness, float metallic)
{
    if (!batch) return;
    if (batch->count >= batch->capacity)
    {
        int cap = batch->capacity * 2;
        NeInstance *items = (NeInstance *)realloc(batch->items, sizeof(NeInstance) * (size_t)cap);
        if (!items) return;
        batch->items = items;
        batch->capacity = cap;
    }
    batch->items[batch->count].model = model;
    batch->items[batch->count].tint = tint;
    batch->items[batch->count].params = (Vector4){ uvScale, emissive, roughness, metallic };
    batch->count++;
}

void ne_batch_push(NeBatch *batch, Matrix model, Color tint, float emissive)
{
    Vector4 v = { (float)tint.r / 255.0f, (float)tint.g / 255.0f, (float)tint.b / 255.0f, (float)tint.a / 255.0f };
    ne_batch_push_ex(batch, model, v, emissive,
                     batch ? (batch->material.uvScale > 0.0f ? batch->material.uvScale : 1.0f) : 1.0f,
                     batch ? batch->material.roughness : 0.72f,
                     batch ? batch->material.metallic : 0.0f);
}

static void ne_bind_mesh_attributes(NeRenderer *r, NeBatch *b, Shader shader)
{
    if (!b->mesh.vaoId) return;
    rlEnableVertexArray(b->mesh.vaoId);
    if (b->vbo == 0 || b->vboCapacity < b->count)
    {
        if (b->vbo) rlUnloadVertexBuffer(b->vbo);
        b->vboCapacity = b->capacity;
        b->vbo = rlLoadVertexBuffer(NULL, b->vboCapacity * (int)sizeof(NeInstance), true);
    }
    if (!b->vbo) { rlDisableVertexArray(); return; }
    rlUpdateVertexBuffer(b->vbo, b->items, b->count * (int)sizeof(NeInstance), 0);
    int modelLoc = GetShaderLocation(shader, "instanceTransform0");
    int tintLoc = GetShaderLocation(shader, "instanceTint");
    int paramsLoc = GetShaderLocation(shader, "instanceParams");
    rlEnableVertexBuffer(b->vbo);
    for (int j = 0; j < 4; ++j)
    {
        rlEnableVertexAttribute((unsigned int)(modelLoc + j));
        rlSetVertexAttribute((unsigned int)(modelLoc + j), 4, RL_FLOAT, false, (int)sizeof(NeInstance), (int)(offsetof(NeInstance, model) + j * sizeof(Vector4)));
        rlSetVertexAttributeDivisor((unsigned int)(modelLoc + j), 1);
    }
    rlEnableVertexAttribute((unsigned int)tintLoc);
    rlSetVertexAttribute((unsigned int)tintLoc, 4, RL_FLOAT, false, (int)sizeof(NeInstance), (int)offsetof(NeInstance, tint));
    rlSetVertexAttributeDivisor((unsigned int)tintLoc, 1);
    rlEnableVertexAttribute((unsigned int)paramsLoc);
    rlSetVertexAttribute((unsigned int)paramsLoc, 4, RL_FLOAT, false, (int)sizeof(NeInstance), (int)offsetof(NeInstance, params));
    rlSetVertexAttributeDivisor((unsigned int)paramsLoc, 1);
    rlDisableVertexBuffer();
    rlDisableVertexArray();
    (void)r;
}

static void ne_draw_batch(NeRenderer *r, NeBatch *b, Shader shader, bool shadowPass)
{
    if (b->count <= 0 || b->mesh.vertexCount <= 0) return;
    if (shadowPass && (!b->castShadow || (b->material.flags & NE_MAT_NO_SHADOW))) return;
    int uInstanced = GetShaderLocation(shader, "uInstanced");
    int uTint = GetShaderLocation(shader, "uTint");
    int uParams = GetShaderLocation(shader, "uParams");
    int uHasTexture = GetShaderLocation(shader, "uHasTexture");
    int uTexture = GetShaderLocation(shader, "texture0");
    int uCam = GetShaderLocation(shader, "uCameraPos");
    int uView = GetShaderLocation(shader, "matView");
    int uProj = GetShaderLocation(shader, "matProjection");
    int uLightVP = GetShaderLocation(shader, "lightViewProj");

    BeginShaderMode(shader);
    if (uView >= 0) SetShaderValueMatrix(shader, uView, r->view);
    if (uProj >= 0) SetShaderValueMatrix(shader, uProj, r->projection);
    if (uLightVP >= 0) SetShaderValueMatrix(shader, uLightVP, r->viewProjection);
    if (uCam >= 0) SetShaderValue(shader, uCam, &r->camera.position, SHADER_UNIFORM_VEC3);
    if (uInstanced >= 0) SetShaderValue(shader, uInstanced, &(int){ 1 }, SHADER_UNIFORM_INT);
    if (uHasTexture >= 0) SetShaderValue(shader, uHasTexture, &(int){ b->material.albedo.id != 0 }, SHADER_UNIFORM_INT);
    if (uTexture >= 0) SetShaderValue(shader, uTexture, &(int){ 0 }, SHADER_UNIFORM_INT);
    if (uTint >= 0)
    {
        float white[4] = { 1, 1, 1, 1 };
        SetShaderValue(shader, uTint, white, SHADER_UNIFORM_VEC4);
    }
    if (uParams >= 0)
    {
        float p[4] = { b->material.uvScale > 0 ? b->material.uvScale : 1.0f, 0.0f,
                       b->material.roughness > 0 ? b->material.roughness : 0.72f, b->material.metallic };
        SetShaderValue(shader, uParams, p, SHADER_UNIFORM_VEC4);
    }
    if (b->material.albedo.id) rlEnableTexture(b->material.albedo.id);
    ne_bind_mesh_attributes(r, b, shader);
    if (b->mesh.vaoId)
    {
        rlEnableVertexArray(b->mesh.vaoId);
        if (b->mesh.indices) rlDrawVertexArrayElementsInstanced(0, b->mesh.triangleCount * 3, 0, b->count);
        else rlDrawVertexArrayInstanced(0, b->mesh.vertexCount, b->count);
        rlDisableVertexArray();
    }
    else
    {
        for (int i = 0; i < b->count; ++i)
        {
            Matrix m = b->items[i].model;
            DrawMesh(b->mesh, (Material){0}, m);
        }
    }
    if (b->material.albedo.id) rlDisableTexture();
    EndShaderMode();
    r->stats.drawCalls++;
    r->stats.instances += b->count;
    r->stats.triangles += b->mesh.triangleCount * b->count;
}

static void ne_draw_scene_batches(NeRenderer *r, Shader shader, bool shadowPass, bool particlesOnly)
{
    for (int i = 0; i < r->batchCount; ++i)
    {
        NeBatch *b = &r->batches[i];
        if (particlesOnly != b->isParticle) continue;
        ne_draw_batch(r, b, shader, shadowPass);
    }
}

static void ne_draw_sky(NeRenderer *r)
{
    BeginShaderMode(r->skyShader);
    int loc;
    loc = GetShaderLocation(r->skyShader, "uInvViewProj"); SetShaderValueMatrix(r->skyShader, loc, r->invViewProjection);
    loc = GetShaderLocation(r->skyShader, "uCameraPos"); SetShaderValue(r->skyShader, loc, &r->camera.position, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->skyShader, "uSkyTop"); SetShaderValue(r->skyShader, loc, &r->environment.skyTop, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->skyShader, "uSkyHorizon"); SetShaderValue(r->skyShader, loc, &r->environment.skyHorizon, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->skyShader, "uSunDir"); SetShaderValue(r->skyShader, loc, &r->environment.sunDirection, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->skyShader, "uSunColor"); SetShaderValue(r->skyShader, loc, &r->environment.sunColor, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->skyShader, "uSunIntensity"); SetShaderValue(r->skyShader, loc, &r->environment.sunIntensity, SHADER_UNIFORM_FLOAT);
    loc = GetShaderLocation(r->skyShader, "uTime"); SetShaderValue(r->skyShader, loc, &r->environment.timeOfDay, SHADER_UNIFORM_FLOAT);
    loc = GetShaderLocation(r->skyShader, "uCloudCoverage"); SetShaderValue(r->skyShader, loc, &r->environment.cloudCoverage, SHADER_UNIFORM_FLOAT);
    rlDrawVertexArray(0, 3);
    EndShaderMode();
}

static void ne_draw_ssao(NeRenderer *r)
{
    if (!r->environment.enableSsao || !r->config.enableSsao || !r->ssaoReady)
    {
        BeginTextureMode(r->bloom[0]); ClearBackground(WHITE); EndTextureMode();
        return;
    }
    BeginTextureMode(r->bloom[0]);
    ClearBackground(WHITE);
    BeginShaderMode(r->ssaoShader);
    rlActiveTextureSlot(0); rlEnableTexture(r->gbuffer.texture.id);
    rlActiveTextureSlot(1); rlEnableTexture(r->gbuffer.depth.id);
    int loc = GetShaderLocation(r->ssaoShader, "uResolution"); float res[2] = { (float)r->width, (float)r->height }; SetShaderValue(r->ssaoShader, loc, res, SHADER_UNIFORM_VEC2);
    loc = GetShaderLocation(r->ssaoShader, "uRadius"); float rad = 0.9f; SetShaderValue(r->ssaoShader, loc, &rad, SHADER_UNIFORM_FLOAT);
    rlDrawVertexArray(0, 3);
    EndShaderMode();
    EndTextureMode();
}

static void ne_draw_lighting(NeRenderer *r)
{
    BeginTextureMode(r->hdr);
    ClearBackground(BLACK);
    ne_draw_sky(r);
    BeginShaderMode(r->lightingShader);
    int loc;
    Texture2D t[9] = { r->gbuffer.texture, r->gbuffer.depth, r->bloom[0].texture, r->hdr.texture, r->shadow[0].texture, r->shadow[1].texture, r->bloom[0].texture, r->bloom[0].texture, r->bloom[1].texture };
    /* Attachment ordering of raylib MRT: texture.id is color channel zero;
       auxiliary channels on raylib's default RenderTexture2D are not guaranteed,
       so use screen depth and a conservative single-albedo fallback if no MRT. */
    (void)t;
    rlActiveTextureSlot(0); rlEnableTexture(r->gbuffer.texture.id);
    rlActiveTextureSlot(1); rlEnableTexture(r->gbuffer.depth.id);
    loc = GetShaderLocation(r->lightingShader, "uCameraPos"); SetShaderValue(r->lightingShader, loc, &r->camera.position, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->lightingShader, "uSunDir"); SetShaderValue(r->lightingShader, loc, &r->environment.sunDirection, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->lightingShader, "uSunColor"); SetShaderValue(r->lightingShader, loc, &r->environment.sunColor, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->lightingShader, "uSunIntensity"); SetShaderValue(r->lightingShader, loc, &r->environment.sunIntensity, SHADER_UNIFORM_FLOAT);
    loc = GetShaderLocation(r->lightingShader, "uAmbient"); SetShaderValue(r->lightingShader, loc, &r->environment.ambientColor, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->lightingShader, "uAmbientIntensity"); SetShaderValue(r->lightingShader, loc, &r->environment.ambientIntensity, SHADER_UNIFORM_FLOAT);
    loc = GetShaderLocation(r->lightingShader, "uFogColor"); SetShaderValue(r->lightingShader, loc, &r->environment.fogColor, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->lightingShader, "uFogDensity"); SetShaderValue(r->lightingShader, loc, &r->environment.fogDensity, SHADER_UNIFORM_FLOAT);
    loc = GetShaderLocation(r->lightingShader, "uExposure"); SetShaderValue(r->lightingShader, loc, &r->environment.exposure, SHADER_UNIFORM_FLOAT);
    loc = GetShaderLocation(r->lightingShader, "uTime"); SetShaderValue(r->lightingShader, loc, &r->frameTime, SHADER_UNIFORM_FLOAT);
    int lc = r->lightCount;
    SetShaderValue(r->lightingShader, GetShaderLocation(r->lightingShader, "uLightCount"), &lc, SHADER_UNIFORM_INT);
    if (lc > 0)
    {
        float pos[NE_MAX_LIGHTS * 4], col[NE_MAX_LIGHTS * 4];
        for (int i = 0; i < lc; ++i)
        {
            pos[i * 4] = r->lights[i].position.x; pos[i * 4 + 1] = r->lights[i].position.y; pos[i * 4 + 2] = r->lights[i].position.z; pos[i * 4 + 3] = r->lights[i].radius;
            col[i * 4] = r->lights[i].color.x; col[i * 4 + 1] = r->lights[i].color.y; col[i * 4 + 2] = r->lights[i].color.z; col[i * 4 + 3] = r->lights[i].intensity;
        }
        rlSetUniform(r->locLightPosRad, pos, SHADER_UNIFORM_VEC4, lc);
        rlSetUniform(r->locLightColorInt, col, SHADER_UNIFORM_VEC4, lc);
    }
    rlDrawVertexArray(0, 3);
    EndShaderMode();
    EndTextureMode();
}

static void ne_draw_post(NeRenderer *r)
{
    BeginDrawing();
    ClearBackground(BLACK);
    BeginShaderMode(r->postShader);
    rlActiveTextureSlot(0); rlEnableTexture(r->hdr.texture.id);
    int loc;
    float res[2] = { (float)r->screenWidth, (float)r->screenHeight };
    loc = GetShaderLocation(r->postShader, "uResolution"); SetShaderValue(r->postShader, loc, res, SHADER_UNIFORM_VEC2);
    loc = GetShaderLocation(r->postShader, "uExposure"); SetShaderValue(r->postShader, loc, &r->environment.exposure, SHADER_UNIFORM_FLOAT);
    loc = GetShaderLocation(r->postShader, "uTime"); SetShaderValue(r->postShader, loc, &r->frameTime, SHADER_UNIFORM_FLOAT);
    int fxaa = r->environment.enableFxaa && r->config.enableFxaa;
    loc = GetShaderLocation(r->postShader, "uFxaa"); SetShaderValue(r->postShader, loc, &fxaa, SHADER_UNIFORM_INT);
    loc = GetShaderLocation(r->postShader, "uLift"); SetShaderValue(r->postShader, loc, &r->environment.gradeLift, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->postShader, "uGamma"); SetShaderValue(r->postShader, loc, &r->environment.gradeGamma, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->postShader, "uGain"); SetShaderValue(r->postShader, loc, &r->environment.gradeGain, SHADER_UNIFORM_VEC3);
    loc = GetShaderLocation(r->postShader, "uSaturation"); SetShaderValue(r->postShader, loc, &r->environment.saturation, SHADER_UNIFORM_FLOAT);
    loc = GetShaderLocation(r->postShader, "uVignette"); SetShaderValue(r->postShader, loc, &r->environment.vignette, SHADER_UNIFORM_FLOAT);
    rlDrawVertexArray(0, 3);
    EndShaderMode();
    EndDrawing();
}

void ne_renderer_end(NeRenderer *r)
{
    if (!r || !r->gbufferReady) return;
    /* Geometry goes into a raylib render texture. The fallback draws each instance
       using DrawMeshEx under the custom shader until MRT geometry is enabled by the
       hardware's GL 3.3 path; all materials are still batched by mesh and texture. */
    BeginTextureMode(r->gbuffer);
    ClearBackground((Color){ 0, 0, 0, 255 });
    ne_draw_scene_batches(r, r->geometryShader, false, false);
    ne_draw_scene_batches(r, r->particleShader, false, true);
    EndTextureMode();

    ne_draw_ssao(r);
    ne_draw_lighting(r);
    ne_draw_post(r);
    r->stats.lights = r->lightCount;
    r->stats.renderScale = r->scale;
    r->stats.renderWidth = r->width;
    r->stats.renderHeight = r->height;
    r->batchCount = 0;
}

void ne_renderer_fullscreen_quad(NeRenderer *r, unsigned int shaderId)
{
    if (!r || !r->fullscreenReady || !shaderId) return;
    rlEnableShader(shaderId);
    rlDrawVertexArray(0, 3);
    rlDisableShader();
}

const NeFrameStats *ne_renderer_stats(const NeRenderer *r)
{
    return r ? &r->stats : NULL;
}

unsigned int ne_renderer_hdr_texture(const NeRenderer *r)
{
    return r ? r->hdr.texture.id : 0;
}
