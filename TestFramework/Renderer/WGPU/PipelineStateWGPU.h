// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Renderer/PipelineState.h>
#include <Renderer/WGPU/VertexShaderWGPU.h>
#include <Renderer/WGPU/PixelShaderWGPU.h>

class RendererWGPU;

/// WebGPU pipeline state object
class PipelineStateWGPU : public PipelineState
{
public:
	/// Constructor
										PipelineStateWGPU(RendererWGPU *inRenderer, const VertexShaderWGPU *inVertexShader, const EInputDescription *inInputDescription, uint inInputDescriptionCount, const PixelShaderWGPU *inPixelShader, EDrawPass inDrawPass, EFillMode inFillMode, ETopology inTopology, EDepthTest inDepthTest, EBlendMode inBlendMode, ECullMode inCullMode);
	virtual								~PipelineStateWGPU() override;

	/// Make this pipeline state active (any primitives rendered after this will use this state)
	virtual void						Activate() override;

private:
	RendererWGPU *						mRenderer;
	RefConst<VertexShaderWGPU>			mVertexShader;
	RefConst<PixelShaderWGPU>			mPixelShader;
	WGPURenderPipeline					mPipeline = nullptr;
	bool								mIsWireframe = false;
};
