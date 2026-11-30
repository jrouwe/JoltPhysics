// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#ifdef JPH_USE_WGPU

#include <Jolt/Compute/ComputeQueue.h>
#include <Jolt/Compute/WGPU/IncludeWGPU.h>

JPH_NAMESPACE_BEGIN

class ComputeSystemWGPU;
class ComputeShaderWGPU;
class ComputeBufferWGPU;

/// A command queue for WebGPU for executing compute workloads on the GPU.
class JPH_EXPORT ComputeQueueWGPU final : public ComputeQueue
{
public:
	JPH_OVERRIDE_NEW_DELETE

	/// Constructor / destructor
	explicit							ComputeQueueWGPU(ComputeSystemWGPU *inComputeSystem);
	virtual								~ComputeQueueWGPU() override;

	// See: ComputeQueue
	virtual void						SetShader(const ComputeShader *inShader) override;
	virtual void						SetConstantBuffer(const char *inName, const ComputeBuffer *inBuffer) override;
	virtual void						SetBuffer(const char *inName, const ComputeBuffer *inBuffer) override;
	virtual void 						SetRWBuffer(const char *inName, ComputeBuffer *inBuffer, EBarrier inBarrier = EBarrier::Yes) override;
	virtual void						ScheduleReadback(ComputeBuffer *inDst, const ComputeBuffer *inSrc) override;
	virtual void						Dispatch(uint inThreadGroupsX, uint inThreadGroupsY, uint inThreadGroupsZ) override;
	virtual void						Execute() override;
	virtual void						Wait() override;

private:
	void								BeginCommandEncoder();
	void								BeginComputePass();
	void								EndComputePass();
	void								BindBuffer(const char *inName, const ComputeBuffer *inBuffer);

	ComputeSystemWGPU *					mComputeSystem;
	WGPUCommandEncoder					mCommandEncoder = nullptr;
	WGPUComputePassEncoder				mComputePass = nullptr;
	RefConst<ComputeShaderWGPU>			mShader;
	Array<WGPUBuffer>					mBoundBuffers;						///< Buffers bound to the current shader, indexed by binding index
	Array<RefConst<ComputeBuffer>>		mUsedBuffers;						///< Keeps buffers alive until execution finishes
	Array<Ref<ComputeBufferWGPU>>		mReadBackBuffers;					///< Buffers that need to be read back when execution finishes
	bool								mIsExecuting = false;
};

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
