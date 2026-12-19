// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#ifdef JPH_USE_WGPU

#include <Jolt/Compute/WGPU/ComputeSystemWGPU.h>

JPH_NAMESPACE_BEGIN

/// Buffer that can be read from / written to by a compute shader
class JPH_EXPORT ComputeBufferWGPU final : public ComputeBuffer
{
public:
	JPH_OVERRIDE_NEW_DELETE

	/// Constructor / destructor
									ComputeBufferWGPU(ComputeSystemWGPU *inComputeSystem, EType inType, uint64 inSize, uint inStride);
	virtual							~ComputeBufferWGPU() override;

	bool							Initialize(const void *inData);

	virtual ComputeBufferResult		CreateReadBackBuffer() const override;

	/// Access to the WebGPU buffer
	WGPUBuffer						GetBuffer() const							{ return mBuffer; }

	/// Size of the buffer in bytes (rounded up to a multiple of 16 bytes)
	uint64							GetAlignedSize() const						{ return mAlignedSize; }

	/// For readback buffers: Start mapping the buffer for reading after the GPU has written to it
	WGPUFuture						BeginReadBack();

	/// For readback buffers: Copy the data to the CPU after BeginReadBack's future has completed
	void							EndReadBack();

private:
	virtual void *					MapInternal(EMode inMode) override;
	virtual void					UnmapInternal() override;

	ComputeSystemWGPU *				mComputeSystem;
	WGPUBuffer						mBuffer = nullptr;
	uint64							mAlignedSize;
	Array<uint8>					mShadowData;								///< CPU copy of the data, used for mapping the buffer
	EMode							mMapMode = EMode::Read;
	bool							mReadBackSucceeded = false;
};

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
