// A ray against a room's collision triangles (collision_ray.h)
#include "collision_ray.h"

#include <cmath>

namespace CollisionRay
{
bool Cast(const float (&a)[3], const float (&b)[3], int count, const std::function<bool(int, Triangle&)>& triangle, Hit& hit)
{
    hit = Hit{};
    const float ray[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    Triangle t;
    for (int i = 0; i < count; i++)
    {
        if (!triangle(i, t))
        {
            continue;
        }
        const float* n = t.normal;
        float along = n[0] * ray[0] + n[1] * ray[1] + n[2] * ray[2];
        if (std::fabs(along) < 1e-6f)
        {
            continue;
        }
        float k = (-t.d - n[0] * a[0] - n[1] * a[1] - n[2] * a[2]) / along;
        if (k < 0.0f || k > 1.0f || k >= hit.along)
        {
            continue;
        }
        // the crossing point inside the triangle: on the same side of each of its edges (about the plane's normal)
        const float p[3] = {a[0] + k * ray[0], a[1] + k * ray[1], a[2] + k * ray[2]};
        int positive = 0, negative = 0;
        for (int v = 0; v < 3; v++)
        {
            const float* e0 = t.corner[v];
            const float* e1 = t.corner[(v + 1) % 3];
            float ex = e1[0] - e0[0], ey = e1[1] - e0[1], ez = e1[2] - e0[2];
            float qx = p[0] - e0[0], qy = p[1] - e0[1], qz = p[2] - e0[2];
            float side = n[0] * (ey * qz - ez * qy) + n[1] * (ez * qx - ex * qz) + n[2] * (ex * qy - ey * qx);
            positive += side > 0;
            negative += side < 0;
        }
        if (positive != 0 && negative != 0)
        {
            continue;
        }
        hit.along = k;
        hit.triangle = i;
        const float facing = along > 0.0f ? -1.0f : 1.0f;    // the side the ray came from
        for (int k3 = 0; k3 < 3; k3++)
        {
            hit.at[k3] = p[k3];
            hit.normal[k3] = facing * n[k3];
        }
    }
    return hit.along <= 1.0f;
}
}  // namespace CollisionRay
