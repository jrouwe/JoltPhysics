// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <Jolt/Jolt.h>

#ifdef JPH_USE_WGPU

#include <Jolt/Compute/WGPU/ComputeQueueWGPU.h>
#include <Jolt/Compute/WGPU/ComputeShaderWGPU.h>
#include <Jolt/Compute/WGPU/ComputeBufferWGPU.h>
#include <Jolt/Compute/WGPU/ComputeSystemWGPU.h>

JPH_NAMESPACE_BEGIN

ComputeQueueWGPU::ComputeQueueWGPU(ComputeSystemWGPU *inComputeSystem) :
	mComputeSystem(inComputeSystem)
{
}

ComputeQueueWGPU::~ComputeQueueWGPU()
{
	Wait();

	EndComputePass();
	if (mCommandEncoder != nullptr)
		wgpuCommandEncoderRelease(mCommandEncoder);
}

void ComputeQueueWGPU::BeginCommandEncoder()
{
	JPH_ASSERT(!mIsExecuting, "Call Wait before adding new commands");

	if (mCommandEncoder == nullptr)
		mCommandEncoder = wgpuDeviceCreateCommandEncoder(mComputeSystem->GetDevice(), nullptr);
}

void ComputeQueueWGPU::BeginComputePass()
{
	BeginCommandEncoder();

	// Note that WebGPU automatically synchronizes storage buffer accesses between dispatches, so we can keep a single pass open
	if (mComputePass == nullptr)
		mComputePass = wgpuCommandEncoderBeginComputePass(mCommandEncoder, nullptr);
}

void ComputeQueueWGPU::EndComputePass()
{
	if (mComputePass != nullptr)
	{
		wgpuComputePassEncoderEnd(mComputePass);
		wgpuComputePassEncoderRelease(mComputePass);
		mComputePass = nullptr;
	}
}

void ComputeQueueWGPU::SetShader(const ComputeShader *inShader)
{
	BeginCommandEncoder();

	mShader = static_cast<const ComputeShaderWGPU *>(inShader);

	// Reset all bindings
	uint32 num_bindings = 0;
	for (const ComputeShaderWGPU::Binding &b : mShader->GetBindings())
		num_bindings = max(num_bindings, b.mIndex + 1);
	mBoundBuffers.clear();
	mBoundBuffers.resize(num_bindings, nullptr);
}

void ComputeQueueWGPU::BindBuffer(const char *inName, const ComputeBuffer *inBuffer)
{
	JPH_ASSERT(mShader != nullptr, "Call SetShader first");

	// Ignore bindings that were optimized out of the shader
	const ComputeShaderWGPU::Binding *binding = mShader->NameToBinding(inName);
	if (binding == nullptr)
		return;

	mBoundBuffers[binding->mIndex] = static_cast<const ComputeBufferWGPU *>(inBuffer)->GetBuffer();
	mUsedBuffers.push_back(inBuffer);
}

void ComputeQueueWGPU::SetConstantBuffer(const char *inName, const ComputeBuffer *inBuffer)
{
	if (inBuffer == nullptr)
		return;
	JPH_ASSERT(inBuffer->GetType() == ComputeBuffer::EType::ConstantBuffer);

	BindBuffer(inName, inBuffer);
}

void ComputeQueueWGPU::SetBuffer(const char *inName, const ComputeBuffer *inBuffer)
{
	if (inBuffer == nullptr)
		return;
	JPH_ASSERT(inBuffer->GetType() == ComputeBuffer::EType::UploadBuffer || inBuffer->GetType() == ComputeBuffer::EType::Buffer || inBuffer->GetType() == ComputeBuffer::EType::RWBuffer);

	BindBuffer(inName, inBuffer);
}

void ComputeQueueWGPU::SetRWBuffer(const char *inName, ComputeBuffer *inBuffer, EBarrier inBarrier)
{
	if (inBuffer == nullptr)
		return;
	JPH_ASSERT(inBuffer->GetType() == ComputeBuffer::EType::RWBuffer);

	// Note that WebGPU automatically inserts barriers between dispatches, so we ignore inBarrier
	BindBuffer(inName, inBuffer);
}

void ComputeQueueWGPU::ScheduleReadback(ComputeBuffer *inDst, const ComputeBuffer *inSrc)
{
	if (inDst == nullptr || inSrc == nullptr)
		return;
	JPH_ASSERT(inDst->GetType() == ComputeBuffer::EType::ReadbackBuffer);

	// Copies need to happen outside of a compute pass
	BeginCommandEncoder();
	EndComputePass();

	ComputeBufferWGPU *dst = static_cast<ComputeBufferWGPU *>(inDst);
	const ComputeBufferWGPU *src = static_cast<const ComputeBufferWGPU *>(inSrc);
	JPH_ASSERT(dst->GetAlignedSize() == src->GetAlignedSize());
	wgpuCommandEncoderCopyBufferToBuffer(mCommandEncoder, src->GetBuffer(), 0, dst->GetBuffer(), 0, src->GetAlignedSize());

	mUsedBuffers.push_back(inSrc);
	mReadBackBuffers.push_back(dst);
}

void ComputeQueueWGPU::Dispatch(uint inThreadGroupsX, uint inThreadGroupsY, uint inThreadGroupsZ)
{
	JPH_ASSERT(mShader != nullptr, "Call SetShader first");

	BeginComputePass();

	// Create the bind group, unbound slots get a dummy buffer
	Array<WGPUBindGroupEntry> entries;
	entries.reserve(mShader->GetBindings().size());
	for (const ComputeShaderWGPU::Binding &b : mShader->GetBindings())
	{
		WGPUBindGroupEntry entry = WGPU_BIND_GROUP_ENTRY_INIT;
		entry.binding = b.mIndex;
		WGPUBuffer buffer = mBoundBuffers[b.mIndex];
		entry.buffer = buffer != nullptr? buffer : mComputeSystem->GetDummyBuffer();
		entry.offset = 0;
		entry.size = WGPU_WHOLE_SIZE;
		entries.push_back(entry);
	}
	WGPUBindGroupDescriptor bind_group_desc = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
	bind_group_desc.layout = mShader->GetBindGroupLayout();
	bind_group_desc.entryCount = entries.size();
	bind_group_desc.entries = entries.data();
	WGPUBindGroup bind_group = wgpuDeviceCreateBindGroup(mComputeSystem->GetDevice(), &bind_group_desc);

	// Dispatch
	wgpuComputePassEncoderSetPipeline(mComputePass, mShader->GetPipeline());
	wgpuComputePassEncoderSetBindGroup(mComputePass, 0, bind_group, 0, nullptr);
	wgpuComputePassEncoderDispatchWorkgroups(mComputePass, inThreadGroupsX, inThreadGroupsY, inThreadGroupsZ);

	// The pass keeps the bind group alive
	wgpuBindGroupRelease(bind_group);
}

void ComputeQueueWGPU::Execute()
{
	JPH_ASSERT(!mIsExecuting);

	mShader = nullptr;

	if (mCommandEncoder == nullptr)
		return;

	EndComputePass();

	// Submit the command buffer
	WGPUCommandBuffer command_buffer = wgpuCommandEncoderFinish(mCommandEncoder, nullptr);
	wgpuCommandEncoderRelease(mCommandEncoder);
	mCommandEncoder = nullptr;
	wgpuQueueSubmit(mComputeSystem->GetQueue(), 1, &command_buffer);
	wgpuCommandBufferRelease(command_buffer);

	mIsExecuting = true;
}

void ComputeQueueWGPU::Wait()
{
	if (!mIsExecuting)
		return;

	// Map all readback buffers, this implicitly waits until the GPU is done writing to them.
	// Note that we don't need to wait for other commands to finish: buffers are only written to by the CPU through wgpuQueueWriteBuffer which is ordered with respect to the submitted work.
	Array<WGPUFuture> futures;
	futures.reserve(mReadBackBuffers.size());
	for (ComputeBufferWGPU *buffer : mReadBackBuffers)
		futures.push_back(buffer->BeginReadBack());
	for (WGPUFuture future : futures)
		mComputeSystem->WaitForFuture(future);
	for (ComputeBufferWGPU *buffer : mReadBackBuffers)
		buffer->EndReadBack();

	mReadBackBuffers.clear();
	mUsedBuffers.clear();
	mIsExecuting = false;
}

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
