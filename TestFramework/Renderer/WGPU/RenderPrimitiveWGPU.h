// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Renderer/RenderPrimitive.h>
#include <Renderer/WGPU/RendererWGPU.h>

/// WebGPU implementation of a render primitive
class RenderPrimitiveWGPU : public RenderPrimitive
{
public:
	/// Constructor
							RenderPrimitiveWGPU(RendererWGPU *inRenderer, PipelineState::ETopology inTopology) : mRenderer(inRenderer), mTopology(inTopology) { }
	virtual					~RenderPrimitiveWGPU() override													{ Clear(); }

	/// Vertex buffer management functions
	virtual void			CreateVertexBuffer(int inNumVtx, int inVtxSize, const void *inData = nullptr) override;
	virtual void			ReleaseVertexBuffer() override;
	virtual void *			LockVertexBuffer() override;
	virtual void			UnlockVertexBuffer() override;

	/// Index buffer management functions
	virtual void			CreateIndexBuffer(int inNumIdx, const uint32 *inData = nullptr) override;
	virtual void			ReleaseIndexBuffer() override;
	virtual uint32 *		LockIndexBuffer() override;
	virtual void			UnlockIndexBuffer() override;

	/// Draw the primitive
	virtual void			Draw() const override;

private:
	friend class 			RenderInstancesWGPU;

	/// Bind the vertex and index buffers and return the number of indices (or vertices when there is no index buffer) to draw
	uint32					Bind() const;

	/// WebGPU doesn't support wireframe rendering, so we emulate it by rendering the edges of the triangles as lines.
	/// This creates an index buffer containing these lines.
	void					CreateWireframeIndexBuffer() const;
	void					ReleaseWireframeIndexBuffer() const;

	RendererWGPU *			mRenderer;
	PipelineState::ETopology mTopology;
	WGPUBuffer				mVertexBuffer = nullptr;
	uint64					mVertexBufferSize = 0;
	WGPUBuffer				mIndexBuffer = nullptr;
	uint64					mIndexBufferSize = 0;
	Array<uint32>			mTriangleIndices;																///< Copy of the indices for triangle primitives, used to create the wireframe index buffer
	mutable WGPUBuffer		mWireframeIndexBuffer = nullptr;
	mutable uint64			mWireframeIndexBufferSize = 0;
	Array<uint8>			mLockedVertexData;																///< WebGPU buffers cannot be mapped while in use by the GPU, so we lock a CPU copy and upload it on unlock
	Array<uint8>			mLockedIndexData;
};
