// getMinHeight is not compared yet, so these only have to compile.
#pragma once
namespace G3D {
struct Vector3 { float x = 0, y = 0, z = 0; Vector3() {} Vector3(float a, float b, float c) : x(a), y(b), z(c) {} static Vector3 unitZ() { return { 0, 0, 1 }; } };
struct Plane { Plane() {} Plane(Vector3, Vector3, Vector3) {} };
struct Ray { static Ray fromOriginAndDirection(Vector3, Vector3) { return {}; } Vector3 intersection(Plane const&) const { return {}; } };
}
