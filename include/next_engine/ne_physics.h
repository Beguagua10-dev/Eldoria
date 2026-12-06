/* Next Engine - fisica fixa, colisao AABB/SAT e character controller cinemático. */
#ifndef NE_PHYSICS_H
#define NE_PHYSICS_H
#include "next_engine/ne_math.h"
#define NE_PHYSICS_MAX_BODIES 512
#define NE_PHYSICS_MAX_CONTACTS 32
#define NE_PHYSICS_FIXED_DT (1.0f/60.0f)
typedef enum NeBodyType { NE_BODY_STATIC=0, NE_BODY_DYNAMIC=1, NE_BODY_KINEMATIC=2 } NeBodyType;
typedef struct NeBody {
    int id; bool active; NeBodyType type;
    Vector3 position, previousPosition, velocity, angularVelocity;
    Quaternion rotation;
    Vector3 halfExtents;
    float inverseMass, friction, restitution, gravityScale, damping;
    bool sleeping, grounded, trigger;
    void *userData;
} NeBody;
typedef struct NeContact { int bodyA, bodyB; Vector3 point, normal; float penetration, impulse; } NeContact;
typedef struct NePhysicsWorld {
    NeBody bodies[NE_PHYSICS_MAX_BODIES];
    NeContact contacts[NE_PHYSICS_MAX_CONTACTS];
    int bodyCount, contactCount;
    Vector3 gravity;
    float accumulator, fixedDt;
    int maxSubsteps;
    uint64_t stepIndex;
    bool deterministic;
} NePhysicsWorld;
typedef struct NeCharacterController {
    Vector3 position, velocity;
    float radius, height, stepHeight, slopeLimit;
    bool grounded;
} NeCharacterController;
void ne_physics_init(NePhysicsWorld *world, Vector3 gravity);
int ne_physics_add_body(NePhysicsWorld *world, NeBody body);
void ne_physics_remove_body(NePhysicsWorld *world, int id);
NeBody *ne_physics_body(NePhysicsWorld *world, int id);
void ne_physics_step(NePhysicsWorld *world, float dt);
void ne_physics_apply_impulse(NePhysicsWorld *world, int id, Vector3 impulse);
bool ne_physics_ray_cast(const NePhysicsWorld *world, Vector3 origin, Vector3 direction, float maxDistance, int *hitBody, Vector3 *hitPoint, Vector3 *hitNormal);
void ne_character_init(NeCharacterController *c, Vector3 position, float radius, float height);
void ne_character_move(NeCharacterController *c, const NePhysicsWorld *world, Vector3 displacement);
#endif
