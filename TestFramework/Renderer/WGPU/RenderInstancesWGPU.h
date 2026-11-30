// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Renderer/RenderInstances.h>
#include <Renderer/WGPU/RendererWGPU.h>

class RenderPrimitive;

/// WebGPU buffer that holds a list of instances (usually model transform etc.) for instance based rendering
class RenderInstancesWGPU : public RenderInstances
{
public:
	/// Constructor
	explicit				RenderInstancesWGPU(RendererWGPU *inRenderer)									: mRenderer(inRenderer) { }
	virtual					~RenderInstancesWGPU() override													{ Clear(); }

	/// Erase all instance data
	virtual void			Clear() override;

	/// Instance buffer management functions
	virtual void			CreateBuffer(int inNumInstances, int inInstanceSize) override;
	virtual void *			Lock() override;
	virtual void			Unlock() override;

	/// Draw the instances when context has been set by Renderer::BindShader
	virtual void			Draw(RenderPrimitive *inPrimitive, int inStartInstance, int inNumInstances) const override;

private:
	RendererWGPU *			mRenderer;
	WGPUBuffer				mBuffer = nullptr;
	uint64					mBufferSize = 0;
	uint64					mInstanceSize = 0;
	Array<uint8>			mLockedData;
};
