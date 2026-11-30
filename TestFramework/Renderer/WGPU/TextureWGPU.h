// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Renderer/Texture.h>
#include <Jolt/Compute/WGPU/IncludeWGPU.h>

class RendererWGPU;

/// WebGPU texture
class TextureWGPU : public Texture
{
public:
	/// Constructor, called by Renderer::CreateTextureWGPU
									TextureWGPU(RendererWGPU *inRenderer, const Surface *inSurface);	// Create a normal Texture
									TextureWGPU(RendererWGPU *inRenderer, int inWidth, int inHeight);	// Create a render target (depth only)
	virtual							~TextureWGPU() override;

	/// Bind texture to the pixel shader
	virtual void					Bind() const override;

	/// Access to the texture view
	WGPUTextureView					GetTextureView() const				{ return mTextureView; }

private:
	void							CreateBindGroup(WGPUBindGroupLayout inLayout, WGPUSampler inSampler);

	RendererWGPU *					mRenderer;
	WGPUTexture						mTexture = nullptr;
	WGPUTextureView					mTextureView = nullptr;
	WGPUBindGroup					mBindGroup = nullptr;
};
