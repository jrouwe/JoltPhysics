// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "HairStructs.h"

JPH_SHADER_BIND_BEGIN(JPH_HairGridAccumulate)
	JPH_SHADER_BIND_BUFFER(JPH_uint, gVerticesFixed)
	JPH_SHADER_BIND_BUFFER(JPH_HairPosition, gPositions)
	JPH_SHADER_BIND_BUFFER(JPH_HairVelocity, gVelocities)
	JPH_SHADER_BIND_RW_BUFFER(JPH_atomic_int, gVelocityAndDensity) // Grid of int4 (velocity xyz, density), accessed as an array of ints so we can do atomic adds on all platforms
JPH_SHADER_BIND_END(JPH_HairGridAccumulate)
