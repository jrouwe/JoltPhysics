// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <TestFramework.h>

#include <Renderer/WGPU/RenderPrimitiveWGPU.h>

void RenderPrimitiveWGPU::ReleaseVertexBuffer()
{
	// Note that we only release our reference, command buffers that use the buffer keep it alive until they're done
	if (mVertexBuffer != nullptr)
	{
		wgpuBufferRelease(mVertexBuffer);
		mVertexBuffer = nullptr;
	}
	mVertexBufferSize = 0;

	// A non-indexed wireframe depends on the number of vertices
	if (mIndexBuffer == nullptr)
		ReleaseWireframeIndexBuffer();

	RenderPrimitive::ReleaseVertexBuffer();
}

void RenderPrimitiveWGPU::ReleaseIndexBuffer()
{
	if (mIndexBuffer != nullptr)
	{
		wgpuBufferRelease(mIndexBuffer);
		mIndexBuffer = nullptr;
	}
	mIndexBufferSize = 0;
	mTriangleIndices.clear();

	ReleaseWireframeIndexBuffer();

	RenderPrimitive::ReleaseIndexBuffer();
}

void RenderPrimitiveWGPU::ReleaseWireframeIndexBuffer() const
{
	if (mWireframeIndexBuffer != nullptr)
	{
		wgpuBufferRelease(mWireframeIndexBuffer);
		mWireframeIndexBuffer = nullptr;
	}
	mWireframeIndexBufferSize = 0;
}

void RenderPrimitiveWGPU::CreateVertexBuffer(int inNumVtx, int inVtxSize, const void *inData)
{
	RenderPrimitive::CreateVertexBuffer(inNumVtx, inVtxSize, inData);

	mVertexBufferSize = AlignUp(uint64(inNumVtx) * inVtxSize, 4);
	if (mVertexBufferSize > 0)
		mVertexBuffer = mRenderer->CreateBuffer(mVertexBufferSize, WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst, inData);
}

void *RenderPrimitiveWGPU::LockVertexBuffer()
{
	mLockedVertexData.resize(size_t(mVertexBufferSize));
	return mLockedVertexData.data();
}

void RenderPrimitiveWGPU::UnlockVertexBuffer()
{
	if (mVertexBuffer != nullptr)
		wgpuQueueWriteBuffer(mRenderer->GetQueue(), mVertexBuffer, 0, mLockedVertexData.data(), size_t(mVertexBufferSize));
	mLockedVertexData.clear();
	mLockedVertexData.shrink_to_fit();
}

void RenderPrimitiveWGPU::CreateIndexBuffer(int inNumIdx, const uint32 *inData)
{
	RenderPrimitive::CreateIndexBuffer(inNumIdx, inData);

	mIndexBufferSize = uint64(inNumIdx) * sizeof(uint32);
	if (mIndexBufferSize > 0)
		mIndexBuffer = mRenderer->CreateBuffer(mIndexBufferSize, WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst, inData);

	// Remember the triangles so we can render them as wireframe
	if (inData != nullptr && mTopology == PipelineState::ETopology::Triangle)
		mTriangleIndices.assign(inData, inData + inNumIdx);
}

uint32 *RenderPrimitiveWGPU::LockIndexBuffer()
{
	mLockedIndexData.resize(size_t(mIndexBufferSize));
	return reinterpret_cast<uint32 *>(mLockedIndexData.data());
}

void RenderPrimitiveWGPU::UnlockIndexBuffer()
{
	if (mIndexBuffer != nullptr)
		wgpuQueueWriteBuffer(mRenderer->GetQueue(), mIndexBuffer, 0, mLockedIndexData.data(), size_t(mIndexBufferSize));

	// Remember the triangles so we can render them as wireframe
	if (mTopology == PipelineState::ETopology::Triangle)
	{
		const uint32 *indices = reinterpret_cast<const uint32 *>(mLockedIndexData.data());
		mTriangleIndices.assign(indices, indices + mNumIdx);
		ReleaseWireframeIndexBuffer();
	}

	mLockedIndexData.clear();
	mLockedIndexData.shrink_to_fit();
}

void RenderPrimitiveWGPU::CreateWireframeIndexBuffer() const
{
	// Each triangle becomes 3 lines
	Array<uint32> lines;
	auto add_triangle = [&lines](uint32 inI0, uint32 inI1, uint32 inI2) {
		lines.push_back(inI0); lines.push_back(inI1);
		lines.push_back(inI1); lines.push_back(inI2);
		lines.push_back(inI2); lines.push_back(inI0);
	};
	if (mIndexBuffer != nullptr)
	{
		lines.reserve(2 * mTriangleIndices.size());
		for (size_t t = 0; t + 2 < mTriangleIndices.size(); t += 3)
			add_triangle(mTriangleIndices[t], mTriangleIndices[t + 1], mTriangleIndices[t + 2]);
	}
	else
	{
		lines.reserve(2 * size_t(mNumVtx));
		for (uint32 t = 0; t + 2 < uint32(mNumVtx); t += 3)
			add_triangle(t, t + 1, t + 2);
	}

	if (!lines.empty())
	{
		mWireframeIndexBufferSize = lines.size() * sizeof(uint32);
		mWireframeIndexBuffer = mRenderer->CreateBuffer(mWireframeIndexBufferSize, WGPUBufferUsage_Index, lines.data());
	}
}

uint32 RenderPrimitiveWGPU::Bind() const
{
	if (mVertexBuffer == nullptr)
		return 0;

	WGPURenderPassEncoder pass = mRenderer->GetRenderPass();

	wgpuRenderPassEncoderSetVertexBuffer(pass, 0, mVertexBuffer, 0, mVertexBufferSize);

	if (mRenderer->IsWireframe() && mTopology == PipelineState::ETopology::Triangle)
	{
		// Draw the edges of the triangles
		if (mWireframeIndexBuffer == nullptr)
			CreateWireframeIndexBuffer();
		if (mWireframeIndexBuffer == nullptr)
			return 0;
		wgpuRenderPassEncoderSetIndexBuffer(pass, mWireframeIndexBuffer, WGPUIndexFormat_Uint32, 0, mWireframeIndexBufferSize);
		return 2 * uint32(mIndexBuffer != nullptr? mNumIdxToDraw : mNumVtxToDraw);
	}

	if (mIndexBuffer == nullptr)
		return uint32(mNumVtxToDraw);

	wgpuRenderPassEncoderSetIndexBuffer(pass, mIndexBuffer, WGPUIndexFormat_Uint32, 0, mIndexBufferSize);
	return uint32(mNumIdxToDraw);
}

void RenderPrimitiveWGPU::Draw() const
{
	uint32 count = Bind();
	if (count == 0)
		return;

	WGPURenderPassEncoder pass = mRenderer->GetRenderPass();
	if (mIndexBuffer == nullptr && !(mRenderer->IsWireframe() && mTopology == PipelineState::ETopology::Triangle))
		wgpuRenderPassEncoderDraw(pass, count, 1, 0, 0);
	else
		wgpuRenderPassEncoderDrawIndexed(pass, count, 1, 0, 0, 0);
}
