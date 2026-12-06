#include "next_engine/ne_physics.h"
#include <string.h>
#include <float.h>

void ne_physics_init(NePhysicsWorld *w, Vector3 gravity)
{
    if (!w) return;
    memset(w, 0, sizeof(*w));
    w->gravity = gravity;
    w->fixedDt = NE_PHYSICS_FIXED_DT;
    w->maxSubsteps = 4;
    w->deterministic = true;
}

int ne_physics_add_body(NePhysicsWorld *w, NeBody body)
{
    if (!w || w->bodyCount >= NE_PHYSICS_MAX_BODIES) return -1;
    int id = w->bodyCount++;
    body.id = id; body.active = true;
    if (body.rotation.x == 0 && body.rotation.y == 0 && body.rotation.z == 0 && body.rotation.w == 0) body.rotation.w = 1;
    if (body.friction < 0) body.friction = 0;
    if (body.friction > 1) body.friction = 1;
    if (body.restitution < 0) body.restitution = 0;
    if (body.restitution > 1) body.restitution = 1;
    if (body.damping <= 0) body.damping = 0.02f;
    w->bodies[id] = body;
    return id;
}

void ne_physics_remove_body(NePhysicsWorld *w, int id)
{
    if (!w || id < 0 || id >= w->bodyCount) return;
    w->bodies[id].active = false;
}

NeBody *ne_physics_body(NePhysicsWorld *w, int id)
{
    if (!w || id < 0 || id >= w->bodyCount || !w->bodies[id].active) return NULL;
    return &w->bodies[id];
}

void ne_physics_apply_impulse(NePhysicsWorld *w, int id, Vector3 impulse)
{
    NeBody *b = ne_physics_body(w, id);
    if (!b || b->type != NE_BODY_DYNAMIC || b->inverseMass <= 0) return;
    b->velocity = Vector3Add(b->velocity, Vector3Scale(impulse, b->inverseMass));
    b->sleeping = false;
}

static bool ne_overlap_aabb(const NeBody *a, const NeBody *b, Vector3 *normal, float *depth)
{
    Vector3 d = Vector3Subtract(b->position, a->position);
    float px = a->halfExtents.x + b->halfExtents.x - fabsf(d.x);
    float py = a->halfExtents.y + b->halfExtents.y - fabsf(d.y);
    float pz = a->halfExtents.z + b->halfExtents.z - fabsf(d.z);
    if (px <= 0 || py <= 0 || pz <= 0) return false;
    if (px < py && px < pz) { *depth = px; *normal = (Vector3){d.x > 0 ? 1.0f : -1.0f, 0, 0}; }
    else if (py < pz) { *depth = py; *normal = (Vector3){0, d.y > 0 ? 1.0f : -1.0f, 0}; }
    else { *depth = pz; *normal = (Vector3){0, 0, d.z > 0 ? 1.0f : -1.0f}; }
    return true;
}

static void ne_resolve_pair(NePhysicsWorld *w, NeBody *a, NeBody *b)
{
    Vector3 n; float penetration;
    if (!ne_overlap_aabb(a, b, &n, &penetration)) return;
    if (a->trigger || b->trigger) return;
    float ia = a->type == NE_BODY_DYNAMIC ? a->inverseMass : 0;
    float ib = b->type == NE_BODY_DYNAMIC ? b->inverseMass : 0;
    float sum = ia + ib;
    if (sum <= 0) return;
    const float slop = 0.002f, percent = 0.82f;
    Vector3 correction = Vector3Scale(n, fmaxf(penetration - slop, 0.0f) * percent / sum);
    if (ia > 0) a->position = Vector3Subtract(a->position, Vector3Scale(correction, ia));
    if (ib > 0) b->position = Vector3Add(b->position, Vector3Scale(correction, ib));
    Vector3 relative = Vector3Subtract(b->velocity, a->velocity);
    float along = Vector3DotProduct(relative, n);
    if (along < 0.0f)
    {
        float e = fminf(a->restitution, b->restitution);
        float j = -(1.0f + e) * along / sum;
        Vector3 impulse = Vector3Scale(n, j);
        if (ia > 0) a->velocity = Vector3Subtract(a->velocity, Vector3Scale(impulse, ia));
        if (ib > 0) b->velocity = Vector3Add(b->velocity, Vector3Scale(impulse, ib));
        Vector3 tangent = Vector3Subtract(relative, Vector3Scale(n, along));
        float tl = Vector3Length(tangent);
        if (tl > 1e-6f)
        {
            tangent = Vector3Scale(tangent, 1.0f / tl);
            float jt = -Vector3DotProduct(relative, tangent) / sum;
            float mu = sqrtf(fmaxf(0.0f, a->friction * b->friction));
            jt = ne_clampf(jt, -j * mu, j * mu);
            Vector3 friction = Vector3Scale(tangent, jt);
            if (ia > 0) a->velocity = Vector3Subtract(a->velocity, Vector3Scale(friction, ia));
            if (ib > 0) b->velocity = Vector3Add(b->velocity, Vector3Scale(friction, ib));
        }
    }
    if (n.y > 0.5f && ib > 0) b->grounded = true;
    if (n.y < -0.5f && ia > 0) a->grounded = true;
    if (w->contactCount < NE_PHYSICS_MAX_CONTACTS)
    {
        NeContact *c = &w->contacts[w->contactCount++];
        c->bodyA = a->id; c->bodyB = b->id; c->normal = n; c->penetration = penetration;
        c->point = Vector3Scale(Vector3Add(a->position, b->position), 0.5f);
        c->impulse = fabsf(along);
    }
}

static void ne_physics_substep(NePhysicsWorld *w, float dt)
{
    w->contactCount = 0;
    for (int i = 0; i < w->bodyCount; ++i)
    {
        NeBody *b = &w->bodies[i];
        if (!b->active) continue;
        b->previousPosition = b->position;
        b->grounded = false;
        if (b->type == NE_BODY_DYNAMIC && !b->sleeping)
        {
            b->velocity = Vector3Add(b->velocity, Vector3Scale(w->gravity, dt * b->gravityScale));
            b->velocity = Vector3Scale(b->velocity, fmaxf(0.0f, 1.0f - b->damping * dt));
            b->position = Vector3Add(b->position, Vector3Scale(b->velocity, dt));
            b->rotation = ne_quat_integrate(b->rotation, b->angularVelocity, dt);
        }
        else if (b->type == NE_BODY_KINEMATIC)
        {
            b->position = Vector3Add(b->position, Vector3Scale(b->velocity, dt));
        }
    }
    /* Broadphase sweep-and-prune: sort indices by X then test Y/Z. */
    int order[NE_PHYSICS_MAX_BODIES];
    for (int i = 0; i < w->bodyCount; ++i) order[i] = i;
    for (int i = 1; i < w->bodyCount; ++i)
    {
        int key = order[i], j = i - 1;
        while (j >= 0 && w->bodies[order[j]].position.x - w->bodies[order[j]].halfExtents.x > w->bodies[key].position.x - w->bodies[key].halfExtents.x)
        { order[j + 1] = order[j]; j--; }
        order[j + 1] = key;
    }
    for (int oi = 0; oi < w->bodyCount; ++oi)
    {
        NeBody *a = &w->bodies[order[oi]];
        if (!a->active) continue;
        float xmax = a->position.x + a->halfExtents.x;
        for (int oj = oi + 1; oj < w->bodyCount; ++oj)
        {
            NeBody *b = &w->bodies[order[oj]];
            if (b->position.x - b->halfExtents.x > xmax) break;
            if (!b->active || (a->type != NE_BODY_DYNAMIC && b->type != NE_BODY_DYNAMIC)) continue;
            ne_resolve_pair(w, a, b);
        }
    }
    w->stepIndex++;
}

void ne_physics_step(NePhysicsWorld *w, float dt)
{
    if (!w || dt <= 0) return;
    if (dt > 0.25f) dt = 0.25f;
    w->accumulator += dt;
    int steps = 0;
    while (w->accumulator >= w->fixedDt && steps < w->maxSubsteps)
    {
        ne_physics_substep(w, w->fixedDt);
        w->accumulator -= w->fixedDt;
        steps++;
    }
    if (steps == w->maxSubsteps && w->accumulator > w->fixedDt * 2.0f) w->accumulator = 0.0f;
}

bool ne_physics_ray_cast(const NePhysicsWorld *w, Vector3 origin, Vector3 direction, float maxDistance, int *hitBody, Vector3 *hitPoint, Vector3 *hitNormal)
{
    if (!w) return false;
    direction = ne_v3_safe_normalize(direction);
    float best = maxDistance;
    int found = -1;
    Vector3 bestN = {0};
    for (int i = 0; i < w->bodyCount; ++i)
    {
        const NeBody *b = &w->bodies[i];
        if (!b->active || b->trigger) continue;
        NeAABB box = ne_aabb(b->position, b->halfExtents);
        float t;
        if (!ne_ray_aabb(origin, direction, box, &t) || t > best) continue;
        Vector3 p = Vector3Add(origin, Vector3Scale(direction, t));
        Vector3 n = {0};
        float eps = 0.002f;
        if (fabsf(p.x - box.min.x) < eps) n.x = -1;
        else if (fabsf(p.x - box.max.x) < eps) n.x = 1;
        else if (fabsf(p.y - box.min.y) < eps) n.y = -1;
        else if (fabsf(p.y - box.max.y) < eps) n.y = 1;
        else if (fabsf(p.z - box.min.z) < eps) n.z = -1;
        else n.z = 1;
        best = t; found = i; bestN = n;
    }
    if (found < 0) return false;
    if (hitBody) *hitBody = found;
    if (hitPoint) *hitPoint = Vector3Add(origin, Vector3Scale(direction, best));
    if (hitNormal) *hitNormal = bestN;
    return true;
}

void ne_character_init(NeCharacterController *c, Vector3 position, float radius, float height)
{
    if (!c) return;
    memset(c, 0, sizeof(*c));
    c->position = position; c->radius = radius; c->height = height;
    c->stepHeight = 0.35f; c->slopeLimit = 0.72f;
}

static bool ne_character_overlaps(const NeCharacterController *c, const NePhysicsWorld *w, Vector3 p)
{
    NeAABB player = ne_aabb(Vector3Add(p, (Vector3){0, c->height * 0.5f, 0}), (Vector3){c->radius, c->height * 0.5f, c->radius});
    for (int i = 0; i < w->bodyCount; ++i)
    {
        const NeBody *b = &w->bodies[i];
        if (!b->active || b->trigger) continue;
        if (ne_aabb_overlap(player, ne_aabb(b->position, b->halfExtents))) return true;
    }
    return false;
}

void ne_character_move(NeCharacterController *c, const NePhysicsWorld *w, Vector3 displacement)
{
    if (!c || !w) return;
    Vector3 p = c->position;
    Vector3 horizontal = { displacement.x, 0, displacement.z };
    /* Move and slide, then attempt a small stair-step if blocked. */
    Vector3 candidate = Vector3Add(p, horizontal);
    if (!ne_character_overlaps(c, w, candidate)) p = candidate;
    else
    {
        candidate = Vector3Add(p, (Vector3){horizontal.x, 0, 0});
        if (!ne_character_overlaps(c, w, candidate)) p = candidate;
        candidate = Vector3Add(p, (Vector3){0, 0, horizontal.z});
        if (!ne_character_overlaps(c, w, candidate)) p = candidate;
    }
    Vector3 vertical = {0, displacement.y, 0};
    candidate = Vector3Add(p, vertical);
    c->grounded = false;
    if (!ne_character_overlaps(c, w, candidate)) p = candidate;
    else if (displacement.y < 0) { c->grounded = true; c->velocity.y = 0; }
    else if (displacement.y > 0) c->velocity.y = 0;
    c->position = p;
}
