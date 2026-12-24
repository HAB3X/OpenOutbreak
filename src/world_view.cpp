#include "world_view.h"

#include <cmath>

namespace WorldView
{
namespace
{
constexpr float MiddleX = 320.0f, MiddleY = 224.0f; // the middle of the 640 x 448 picture
constexpr float Pi = 3.14159265358979f;
// A point nearer the camera than this (in the room's units) is not placed: so close, a small error throws it across the picture
constexpr float NearestDepth = 10.0f;

Vec Sub(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float Dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec Cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float Length(Vec a) { return std::sqrt(Dot(a, a)); }
Vec Scaled(Vec a, float k) { return {a.x * k, a.y * k, a.z * k}; }
}

bool MakeCamera(Vec eye, Vec target, float fovDegrees, Camera& camera)
{
    if (!(fovDegrees > 1.0f && fovDegrees < 179.0f))
    {
        return false;
    }
    const Vec toward = Sub(target, eye);
    const float distance = Length(toward);
    if (!(distance > 1e-6f))
    {
        return false;
    }
    camera.eye = eye;
    camera.forward = Scaled(toward, 1.0f / distance);
    // Right is level with the floor; a camera looking straight up or down has no level right, and is given the x axis
    const Vec right = Cross(camera.forward, {0, 1, 0});
    const float rightLength = Length(right);
    camera.right = rightLength > 1e-6f ? Scaled(right, 1.0f / rightLength) : Vec{1, 0, 0};
    camera.up = Cross(camera.right, camera.forward);
    const float fovRadians = fovDegrees * (Pi / 180.0f);
    camera.scale = MiddleY / std::tan(fovRadians * 0.5f);
    return true;
}

bool Project(const Camera& camera, Vec point, int& x, int& y)
{
    const Vec d = Sub(point, camera.eye);
    const float depth = Dot(d, camera.forward);
    if (depth < NearestDepth)
    {
        return false;
    }
    x = static_cast<int>(MiddleX) + static_cast<int>(Dot(d, camera.right) / depth * camera.scale);
    y = static_cast<int>(MiddleY) - static_cast<int>(Dot(d, camera.up) / depth * camera.scale);
    return true;
}

bool FloorPoint(const Camera& camera, float pictureX, float pictureY, float floorY, Vec& point)
{
    // The direction from the camera through that place of the picture (Project turned round)
    const float across = (pictureX - MiddleX) / camera.scale, upward = (MiddleY - pictureY) / camera.scale;
    const Vec ray = {camera.forward.x + camera.right.x * across + camera.up.x * upward,
                     camera.forward.y + camera.right.y * across + camera.up.y * upward,
                     camera.forward.z + camera.right.z * across + camera.up.z * upward};
    // How far along the line the floor is: the line must be going toward the floor's height, not level with it or away from it
    const float drop = floorY - camera.eye.y;
    if (std::fabs(ray.y) < 1e-6f || drop / ray.y <= 0)
    {
        return false;
    }
    const float along = drop / ray.y;
    point = {camera.eye.x + ray.x * along, floorY, camera.eye.z + ray.z * along};
    return true;
}

float HeadingTo(Vec from, Vec to) { return std::atan2(to.x - from.x, to.z - from.z) * (180.0f / Pi); }
}
