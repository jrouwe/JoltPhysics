// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <Jolt/Jolt.h>

#ifdef JPH_USE_WGPU

#include <Jolt/Compute/WGPU/ComputeBufferWGPU.h>

JPH_NAMESPACE_BEGIN

ComputeBufferWGPU::ComputeBufferWGPU(ComputeSystemWGPU *inComputeSystem, EType inType, uint64 inSize, uint inStride) :
	ComputeBuffer(inType, inSize, inStride),
	mComputeSystem(inComputeSystem),
	mAlignedSize(AlignUp(max<uint64>(inSize * inStride, 16), 16)) // WebGPU requires buffer sizes to be a multiple of 4 and uniform buffers to be a multiple of 16
{
}

ComputeBufferWGPU::~ComputeBufferWGPU()
{
	if (mBuffer != nullptr)
	{
		wgpuBufferDestroy(mBuffer);
		wgpuBufferRelease(mBuffer);
	}
}

bool ComputeBufferWGPU::Initialize(const void *inData)
{
	WGPUBufferDescriptor desc = WGPU_BUFFER_DESCRIPTOR_INIT;
	desc.size = mAlignedSize;
	switch (mType)
	{
	case EType::UploadBuffer:
		desc.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst;
		break;

	case EType::ConstantBuffer:
		desc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
		break;

	case EType::Buffer:
	case EType::RWBuffer:
		desc.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst | WGPUBufferUsage_CopySrc;
		break;

	case EType::ReadbackBuffer:
		desc.usage = WGPUBufferUsage_MapRead | WGPUBufferUsage_CopyDst;
		break;
	}

	// Upload initial data through mapping at creation
	bool has_data = inData != nullptr && mType != EType::ReadbackBuffer;
	desc.mappedAtCreation = has_data;

	mBuffer = wgpuDeviceCreateBuffer(mComputeSystem->GetDevice(), &desc);
	if (mBuffer == nullptr)
		return false;

	// Buffers that can be mapped on the CPU get a CPU side copy of the data
	if (mType == EType::UploadBuffer || mType == EType::ConstantBuffer || mType == EType::ReadbackBuffer)
		mShadowData.resize(size_t(mAlignedSize), 0);

	if (has_data)
	{
		size_t size = size_t(mSize * mStride);
		void *dst = wgpuBufferGetMappedRange(mBuffer, 0, size_t(mAlignedSize));
		if (dst == nullptr)
			return false;
		memcpy(dst, inData, size);
		memset(static_cast<uint8 *>(dst) + size, 0, size_t(mAlignedSize) - size);
		wgpuBufferUnmap(mBuffer);

		if (!mShadowData.empty())
			memcpy(mShadowData.data(), inData, size);
	}

	return true;
}

void *ComputeBufferWGPU::MapInternal(EMode inMode)
{
	// WebGPU doesn't allow mapping buffers that are used by the GPU, so we map a CPU side copy instead
	JPH_ASSERT(!mShadowData.empty(), "Buffer type cannot be mapped");
	JPH_ASSERT(inMode == EMode::Write || mType == EType::ReadbackBuffer, "Only readback buffers can be mapped for reading");
	JPH_ASSERT(inMode == EMode::Read || mType != EType::ReadbackBuffer, "Readback buffers cannot be mapped for writing");

	mMapMode = inMode;
	return mShadowData.data();
}

void ComputeBufferWGPU::UnmapInternal()
{
	// Send the written data to the GPU. Note that this executes on the queue before any command buffers that are submitted after this call.
	if (mMapMode == EMode::Write)
		wgpuQueueWriteBuffer(mComputeSystem->GetQueue(), mBuffer, 0, mShadowData.data(), size_t(mAlignedSize));
}

ComputeBufferResult ComputeBufferWGPU::CreateReadBackBuffer() const
{
	return mComputeSystem->CreateComputeBuffer(EType::ReadbackBuffer, mSize, mStride);
}

WGPUFuture ComputeBufferWGPU::BeginReadBack()
{
	JPH_ASSERT(mType == EType::ReadbackBuffer);

	WGPUBufferMapCallbackInfo callback_info = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
	callback_info.mode = WGPUCallbackMode_WaitAnyOnly;
	callback_info.callback = [](WGPUMapAsyncStatus inStatus, WGPUStringView inMessage, void *inUserData1, void *) {
		ComputeBufferWGPU *buffer = static_cast<ComputeBufferWGPU *>(inUserData1);
		buffer->mReadBackSucceeded = inStatus == WGPUMapAsyncStatus_Success;
		if (!buffer->mReadBackSucceeded)
			Trace("Failed to map buffer: %s", FromWGPUStringView(inMessage).c_str());
	};
	callback_info.userdata1 = this;
	mReadBackSucceeded = false;
	return wgpuBufferMapAsync(mBuffer, WGPUMapMode_Read, 0, size_t(mAlignedSize), callback_info);
}

void ComputeBufferWGPU::EndReadBack()
{
	if (!mReadBackSucceeded)
		return;

	const void *src = wgpuBufferGetConstMappedRange(mBuffer, 0, size_t(mAlignedSize));
	if (src != nullptr)
		memcpy(mShadowData.data(), src, size_t(mAlignedSize));
	wgpuBufferUnmap(mBuffer);
	mReadBackSucceeded = false;
}

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
