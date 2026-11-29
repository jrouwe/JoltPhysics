// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Renderer/VertexShader.h>
#include <Jolt/Compute/WGPU/IncludeWGPU.h>

/// Vertex shader handle for WebGPU
class VertexShaderWGPU : public VertexShader
{
public:
	/// Constructor
	explicit						VertexShaderWGPU(WGPUShaderModule inShaderModule) : mShaderModule(inShaderModule) { }
	virtual							~VertexShaderWGPU() override							{ wgpuShaderModuleRelease(mShaderModule); }

	WGPUShaderModule				mShaderModule;
};
