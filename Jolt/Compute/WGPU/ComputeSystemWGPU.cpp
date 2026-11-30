// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <Jolt/Jolt.h>

#ifdef JPH_USE_WGPU

#include <Jolt/Compute/WGPU/ComputeSystemWGPU.h>
#include <Jolt/Compute/WGPU/ComputeBufferWGPU.h>
#include <Jolt/Compute/WGPU/ComputeShaderWGPU.h>
#include <Jolt/Compute/WGPU/ComputeQueueWGPU.h>

JPH_NAMESPACE_BEGIN

JPH_IMPLEMENT_RTTI_VIRTUAL(ComputeSystemWGPU)
{
	JPH_ADD_BASE_CLASS(ComputeSystemWGPU, ComputeSystem)
}

bool ComputeSystemWGPU::Initialize(WGPUInstance inInstance, WGPUDevice inDevice)
{
	wgpuInstanceAddRef(inInstance);
	mInstance = inInstance;
	wgpuDeviceAddRef(inDevice);
	mDevice = inDevice;
	mQueue = wgpuDeviceGetQueue(mDevice);

	// Create the dummy buffer. This is bound to all buffer slots of a shader for which no buffer is provided as WebGPU requires all bindings to be set.
	WGPUBufferDescriptor desc = WGPU_BUFFER_DESCRIPTOR_INIT;
	desc.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_Uniform;
	desc.size = 1024;
	mDummyBuffer = wgpuDeviceCreateBuffer(mDevice, &desc);
	return mDummyBuffer != nullptr;
}

void ComputeSystemWGPU::Shutdown()
{
	if (mDummyBuffer != nullptr)
	{
		wgpuBufferRelease(mDummyBuffer);
		mDummyBuffer = nullptr;
	}
	if (mQueue != nullptr)
	{
		wgpuQueueRelease(mQueue);
		mQueue = nullptr;
	}
	if (mDevice != nullptr)
	{
		wgpuDeviceRelease(mDevice);
		mDevice = nullptr;
	}
	if (mInstance != nullptr)
	{
		wgpuInstanceRelease(mInstance);
		mInstance = nullptr;
	}
}

void ComputeSystemWGPU::WaitForFuture(WGPUFuture inFuture) const
{
	WGPUFutureWaitInfo wait_info = WGPU_FUTURE_WAIT_INFO_INIT;
	wait_info.future = inFuture;
	WGPUWaitStatus status = wgpuInstanceWaitAny(mInstance, 1, &wait_info, UINT64_MAX);
	if (status != WGPUWaitStatus_Success)
		Trace("wgpuInstanceWaitAny failed with status %d", int(status));
}

ComputeShaderResult ComputeSystemWGPU::CreateComputeShader(const char *inName, uint32 inGroupSizeX, uint32 inGroupSizeY, uint32 inGroupSizeZ)
{
	ComputeShaderResult result;

	// Load the WGSL source
	Array<uint8> data;
	String error;
	if (!mShaderLoader((String(inName) + ".wgsl").c_str(), data, error))
	{
		result.SetError(error);
		return result;
	}
	const char *source = reinterpret_cast<const char *>(data.data());

	// Get the bindings from the shader
	Array<std::pair<String, ComputeShaderWGPU::Binding>> bindings;
	if (!ComputeShaderWGPU::sParseBindings(source, data.size(), bindings))
	{
		result.SetError("Failed to parse shader bindings");
		return result;
	}

	// Create the shader module
	WGPUShaderSourceWGSL wgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
	wgsl.code = WGPUStringView { source, data.size() };
	WGPUShaderModuleDescriptor module_desc = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
	module_desc.nextInChain = &wgsl.chain;
	module_desc.label = ToWGPUStringView(inName);
	WGPUShaderModule module = wgpuDeviceCreateShaderModule(mDevice, &module_desc);
	if (module == nullptr)
	{
		result.SetError("Failed to create shader module");
		return result;
	}

	// Create the pipeline, using an automatic layout
	WGPUComputePipelineDescriptor pipeline_desc = WGPU_COMPUTE_PIPELINE_DESCRIPTOR_INIT;
	pipeline_desc.label = ToWGPUStringView(inName);
	pipeline_desc.compute.module = module;
	pipeline_desc.compute.entryPoint = ToWGPUStringView("main");
	WGPUComputePipeline pipeline = wgpuDeviceCreateComputePipeline(mDevice, &pipeline_desc);
	wgpuShaderModuleRelease(module);
	if (pipeline == nullptr)
	{
		result.SetError("Failed to create compute pipeline");
		return result;
	}

	result.Set(new ComputeShaderWGPU(pipeline, bindings, inGroupSizeX, inGroupSizeY, inGroupSizeZ));
	return result;
}

ComputeBufferResult ComputeSystemWGPU::CreateComputeBuffer(ComputeBuffer::EType inType, uint64 inSize, uint inStride, const void *inData)
{
	ComputeBufferResult result;

	Ref<ComputeBufferWGPU> buffer = new ComputeBufferWGPU(this, inType, inSize, inStride);
	if (!buffer->Initialize(inData))
	{
		result.SetError("Failed to create compute buffer");
		return result;
	}

	result.Set(buffer.GetPtr());
	return result;
}

ComputeQueueResult ComputeSystemWGPU::CreateComputeQueue()
{
	ComputeQueueResult result;
	result.Set(new ComputeQueueWGPU(this));
	return result;
}

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
