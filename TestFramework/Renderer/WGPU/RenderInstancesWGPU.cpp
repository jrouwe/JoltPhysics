// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <TestFramework.h>

#include <Renderer/WGPU/RenderInstancesWGPU.h>
#include <Renderer/WGPU/RenderPrimitiveWGPU.h>

void RenderInstancesWGPU::Clear()
{
	if (mBuffer != nullptr)
	{
		wgpuBufferRelease(mBuffer);
		mBuffer = nullptr;
	}
	mBufferSize = 0;
}

void RenderInstancesWGPU::CreateBuffer(int inNumInstances, int inInstanceSize)
{
	mInstanceSize = uint64(inInstanceSize);
	uint64 size = AlignUp(mInstanceSize * inNumInstances, 4);
	if (mBuffer == nullptr || mBufferSize < size)
	{
		Clear();

		mBuffer = mRenderer->CreateBuffer(size, WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst);
		mBufferSize = size;
	}
}

void *RenderInstancesWGPU::Lock()
{
	mLockedData.resize(size_t(mBufferSize));
	return mLockedData.data();
}

void RenderInstancesWGPU::Unlock()
{
	if (mBuffer != nullptr)
		wgpuQueueWriteBuffer(mRenderer->GetQueue(), mBuffer, 0, mLockedData.data(), size_t(mBufferSize));
}

void RenderInstancesWGPU::Draw(RenderPrimitive *inPrimitive, int inStartInstance, int inNumInstances) const
{
	if (inNumInstances <= 0 || mBuffer == nullptr)
		return;

	RenderPrimitiveWGPU *prim = static_cast<RenderPrimitiveWGPU *>(inPrimitive);
	uint32 count = prim->Bind();
	if (count == 0)
		return;

	WGPURenderPassEncoder pass = mRenderer->GetRenderPass();
	wgpuRenderPassEncoderSetVertexBuffer(pass, 1, mBuffer, 0, mBufferSize);
	if (prim->mIndexBuffer == nullptr && !(mRenderer->IsWireframe() && prim->mTopology == PipelineState::ETopology::Triangle))
		wgpuRenderPassEncoderDraw(pass, count, uint32(inNumInstances), 0, uint32(inStartInstance));
	else
		wgpuRenderPassEncoderDrawIndexed(pass, count, uint32(inNumInstances), 0, 0, uint32(inStartInstance));
}
