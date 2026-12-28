// Nothing is disabled: the switches are the server's, not the collision data's.
#pragma once
#include "World.h"
namespace DisableMgr { inline bool IsVMAPDisabledFor(uint32, uint8) { return false; } inline bool IsPathfindingEnabled(Map const*) { return false; } }
