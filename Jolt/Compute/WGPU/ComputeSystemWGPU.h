// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Compute/ComputeSystem.h>

#ifdef JPH_USE_WGPU

#include <Jolt/Compute/WGPU/IncludeWGPU.h>

JPH_NAMESPACE_BEGIN

/// Interface to run a workload on the GPU using WebGPU.
///
/// WebGPU is asynchronous by nature while the ComputeQueue interface is blocking (e.g. ComputeQueue::Wait).
/// The implementation uses wgpuInstanceWaitAny to block, so the application needs to be linked with -sJSPI or -sASYNCIFY.
/// Compute shaders are loaded as WGSL source code (compiled from the HLSL shaders by Slang).
class JPH_EXPORT ComputeSystemWGPU : public ComputeSystem
{
public:
	JPH_DECLARE_RTTI_VIRTUAL(JPH_EXPORT, ComputeSystemWGPU)

	/// Initialize / shutdown the compute system
	bool							Initialize(WGPUInstance inInstance, WGPUDevice inDevice);
	void							Shutdown();

	// See: ComputeSystem
	virtual ComputeShaderResult		CreateComputeShader(const char *inName, uint32 inGroupSizeX, uint32 inGroupSizeY, uint32 inGroupSizeZ) override;
	virtual ComputeBufferResult		CreateComputeBuffer(ComputeBuffer::EType inType, uint64 inSize, uint inStride, const void *inData = nullptr) override;
	virtual ComputeQueueResult		CreateComputeQueue() override;

	/// Access to the WebGPU objects
	WGPUInstance					GetInstance() const						{ return mInstance; }
	WGPUDevice						GetDevice() const						{ return mDevice; }
	WGPUQueue						GetQueue() const						{ return mQueue; }

	/// Block until a future has completed
	void							WaitForFuture(WGPUFuture inFuture) const;

	/// Buffer that is bound to all bindings of a shader that are not explicitly set
	WGPUBuffer						GetDummyBuffer() const					{ return mDummyBuffer; }

private:
	WGPUInstance					mInstance = nullptr;
	WGPUDevice						mDevice = nullptr;
	WGPUQueue						mQueue = nullptr;
	WGPUBuffer						mDummyBuffer = nullptr;
};

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
