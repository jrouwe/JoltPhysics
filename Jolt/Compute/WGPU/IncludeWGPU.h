// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#ifdef JPH_USE_WGPU

JPH_SUPPRESS_WARNINGS_STD_BEGIN
#include <webgpu/webgpu.h>
JPH_SUPPRESS_WARNINGS_STD_END

JPH_NAMESPACE_BEGIN

/// Convert a null terminated string to a WebGPU string view
inline WGPUStringView	ToWGPUStringView(const char *inString)
{
	return WGPUStringView { inString, WGPU_STRLEN };
}

/// Convert a WebGPU string view to a string
inline String			FromWGPUStringView(WGPUStringView inString)
{
	if (inString.data == nullptr)
		return String();
	return inString.length == WGPU_STRLEN? String(inString.data) : String(inString.data, inString.length);
}

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
