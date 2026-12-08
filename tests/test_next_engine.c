#include "next_engine/ne_physics.h"
#include "next_engine/ne_core.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

static void test_math(void) {
    assert(ne_clampf(2.0f, 0.0f, 1.0f) == 1.0f);
    assert(ne_hash2(1, 2, 99) == ne_hash2(1, 2, 99));
    assert(ne_hash2(1, 2, 99) != ne_hash2(2, 2, 99));
    assert(ne_value_noise(1.25f, 2.75f, 44) == ne_value_noise(1.25f, 2.75f, 44));
    float t = 0;
    assert(ne_ray_sphere((Vector3){0,0,-3}, (Vector3){0,0,1}, (Vector3){0,0,0}, 1, &t));
    assert(t > 1.99f && t < 2.01f);
}
static void test_physics(void) {
    NePhysicsWorld w; ne_physics_init(&w, (Vector3){0,-9.81f,0});
    NeBody floor = {0}; floor.type=NE_BODY_STATIC; floor.position=(Vector3){0,-0.5f,0}; floor.halfExtents=(Vector3){10,0.5f,10}; floor.friction=0.7f;
    assert(ne_physics_add_body(&w, floor) == 0);
    NeBody box = {0}; box.type=NE_BODY_DYNAMIC; box.position=(Vector3){0,3,0}; box.halfExtents=(Vector3){0.5f,0.5f,0.5f}; box.inverseMass=1; box.gravityScale=1; box.friction=0.5f;
    int id=ne_physics_add_body(&w, box); assert(id==1);
    for (int i=0;i<240;i++) ne_physics_step(&w, 1.0f/60.0f);
    NeBody *b=ne_physics_body(&w,id); assert(b != NULL); assert(b->position.y > 0.45f && b->position.y < 0.6f);
    int hit=-1; Vector3 point, normal;
    assert(ne_physics_ray_cast(&w, (Vector3){0,3,0}, (Vector3){0,-1,0}, 5.0f, &hit, &point, &normal));
    assert(hit==id); assert(normal.y>0.9f);

    NePhysicsWorld collisionWorld; ne_physics_init(&collisionWorld, (Vector3){0,-9.81f,0});
    NeBody wall = {0}; wall.type=NE_BODY_STATIC; wall.position=(Vector3){1,0.85f,0}; wall.halfExtents=(Vector3){0.25f,0.85f,2};
    assert(ne_physics_add_body(&collisionWorld, wall) == 0);
    NeCharacterController controller; ne_character_init(&controller, (Vector3){0,0,0}, 0.35f, 1.7f);
    ne_character_move(&controller, &collisionWorld, (Vector3){1,0,0.5f});
    assert(fabsf(controller.position.x) < 0.001f);
    assert(controller.position.z > 0.49f);

    NePhysicsWorld impulseWorld; ne_physics_init(&impulseWorld, (Vector3){0,0,0});
    NeBody body = {0}; body.type=NE_BODY_DYNAMIC; body.inverseMass=0.5f; body.gravityScale=0;
    int impulseId=ne_physics_add_body(&impulseWorld, body); assert(impulseId==0);
    ne_physics_apply_impulse(&impulseWorld, impulseId, (Vector3){4,0,0});
    assert(ne_physics_body(&impulseWorld, impulseId)->velocity.x > 1.99f);
}
static int g_count;
static void job(void *user, int index) { int *arr=(int*)user; arr[index]=index*index; }
int main(void) {
    test_math(); test_physics();
    int values[100]={0}; ne_jobs_init(2); ne_jobs_run(job, values, 100); ne_jobs_shutdown();
    for (int i=0;i<100;i++) assert(values[i]==i*i);
    (void)g_count;
    puts("Next Engine smoke tests OK"); return 0;
}
