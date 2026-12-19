// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Renderer/PixelShader.h>
#include <Jolt/Compute/WGPU/IncludeWGPU.h>

/// Pixel shader handle for WebGPU
class PixelShaderWGPU : public PixelShader
{
public:
	/// Which kind of texture the pixel shader samples (bound in bind group 1)
	enum class ETextureType
	{
		None,							///< Shader doesn't use a texture
		Color,							///< Shader samples a color texture
		Shadow,							///< Shader samples the shadow map using a comparison sampler
	};

	/// Constructor
									PixelShaderWGPU(WGPUShaderModule inShaderModule, ETextureType inTextureType) : mShaderModule(inShaderModule), mTextureType(inTextureType) { }
	virtual							~PixelShaderWGPU() override								{ wgpuShaderModuleRelease(mShaderModule); }

	WGPUShaderModule				mShaderModule;
	ETextureType					mTextureType;
};
