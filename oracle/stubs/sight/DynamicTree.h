// Doors and other game objects: not compared.
#pragma once
#include "Common.h"
#include <G3D/Vector3.h>
class DynamicMapTree { public: bool GetObjectHitPos(uint32, G3D::Vector3 const&, G3D::Vector3 const&, G3D::Vector3&, float) const { return false; } };
