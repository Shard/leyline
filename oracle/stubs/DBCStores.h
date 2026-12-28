#pragma once
#include "Common.h"
struct LiquidTypeEntry { uint32 Type; };
struct AreaTableEntry { uint32 zone; uint32 LiquidTypeOverride[4]; };
template <class T> struct EmptyStore { T const* LookupEntry(uint32) const { return nullptr; } };
inline EmptyStore<LiquidTypeEntry> sLiquidTypeStore; inline EmptyStore<AreaTableEntry> sAreaTableStore;
