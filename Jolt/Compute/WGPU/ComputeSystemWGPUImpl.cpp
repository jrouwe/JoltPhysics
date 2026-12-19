// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <Jolt/Jolt.h>

#ifdef JPH_USE_WGPU

#include <Jolt/Compute/WGPU/ComputeSystemWGPUImpl.h>

JPH_NAMESPACE_BEGIN

JPH_IMPLEMENT_RTTI_VIRTUAL(ComputeSystemWGPUImpl)
{
	JPH_ADD_BASE_CLASS(ComputeSystemWGPUImpl, ComputeSystemWGPU)
}

ComputeSystemWGPUImpl::~ComputeSystemWGPUImpl()
{
	Shutdown();

	if (mAdapter != nullptr)
		wgpuAdapterRelease(mAdapter);
}

bool ComputeSystemWGPUImpl::Initialize()
{
	// Create the instance, we need timed waits to be able to block on asynchronous operations
	WGPUInstanceFeatureName instance_features[] = { WGPUInstanceFeatureName_TimedWaitAny };
	WGPUInstanceDescriptor instance_desc = WGPU_INSTANCE_DESCRIPTOR_INIT;
	instance_desc.requiredFeatureCount = std::size(instance_features);
	instance_desc.requiredFeatures = instance_features;
	WGPUInstance instance = wgpuCreateInstance(&instance_desc);
	if (instance == nullptr)
	{
		Trace("Failed to create WebGPU instance");
		return false;
	}

	// Request the adapter
	WGPURequestAdapterOptions adapter_options = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
	WGPURequestAdapterCallbackInfo adapter_callback = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
	adapter_callback.mode = WGPUCallbackMode_WaitAnyOnly;
	adapter_callback.callback = [](WGPURequestAdapterStatus inStatus, WGPUAdapter inAdapter, WGPUStringView inMessage, void *inUserData1, void *) {
		if (inStatus == WGPURequestAdapterStatus_Success)
			*static_cast<WGPUAdapter *>(inUserData1) = inAdapter;
		else
			Trace("Failed to get WebGPU adapter: %s", FromWGPUStringView(inMessage).c_str());
	};
	adapter_callback.userdata1 = &mAdapter;
	WGPUFutureWaitInfo wait_info = WGPU_FUTURE_WAIT_INFO_INIT;
	wait_info.future = wgpuInstanceRequestAdapter(instance, &adapter_options, adapter_callback);
	wgpuInstanceWaitAny(instance, 1, &wait_info, UINT64_MAX);
	if (mAdapter == nullptr)
	{
		wgpuInstanceRelease(instance);
		return false;
	}

	// Request the maximum limits that the adapter supports (the default limits are too low for some of our shaders, e.g. the number of storage buffers per shader stage)
	WGPULimits limits = WGPU_LIMITS_INIT;
	wgpuAdapterGetLimits(mAdapter, &limits);

	// Request the device
	WGPUDevice device = nullptr;
	WGPUDeviceDescriptor device_desc = WGPU_DEVICE_DESCRIPTOR_INIT;
	device_desc.label = ToWGPUStringView("Jolt");
	device_desc.requiredLimits = &limits;
	device_desc.deviceLostCallbackInfo.mode = WGPUCallbackMode_AllowSpontaneous;
	device_desc.deviceLostCallbackInfo.callback = [](const WGPUDevice *, WGPUDeviceLostReason inReason, WGPUStringView inMessage, void *, void *) {
		if (inReason != WGPUDeviceLostReason_Destroyed && inReason != WGPUDeviceLostReason_CallbackCancelled)
			Trace("WebGPU device lost: %s", FromWGPUStringView(inMessage).c_str());
	};
	device_desc.uncapturedErrorCallbackInfo.callback = [](const WGPUDevice *, WGPUErrorType inType, WGPUStringView inMessage, void *, void *) {
		Trace("WebGPU error (%d): %s", int(inType), FromWGPUStringView(inMessage).c_str());
	};
	WGPURequestDeviceCallbackInfo device_callback = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
	device_callback.mode = WGPUCallbackMode_WaitAnyOnly;
	device_callback.callback = [](WGPURequestDeviceStatus inStatus, WGPUDevice inDevice, WGPUStringView inMessage, void *inUserData1, void *) {
		if (inStatus == WGPURequestDeviceStatus_Success)
			*static_cast<WGPUDevice *>(inUserData1) = inDevice;
		else
			Trace("Failed to get WebGPU device: %s", FromWGPUStringView(inMessage).c_str());
	};
	device_callback.userdata1 = &device;
	wait_info.future = wgpuAdapterRequestDevice(mAdapter, &device_desc, device_callback);
	wgpuInstanceWaitAny(instance, 1, &wait_info, UINT64_MAX);
	if (device == nullptr)
	{
		wgpuInstanceRelease(instance);
		return false;
	}

	// Initialize the base class (this takes a reference to the instance and device)
	bool result = ComputeSystemWGPU::Initialize(instance, device);
	wgpuDeviceRelease(device);
	wgpuInstanceRelease(instance);
	return result;
}

ComputeSystemResult CreateComputeSystemWGPU()
{
	ComputeSystemResult result;

	Ref<ComputeSystemWGPUImpl> compute = new ComputeSystemWGPUImpl;
	if (!compute->Initialize())
	{
		result.SetError("Failed to initialize compute system");
		return result;
	}

	result.Set(compute.GetPtr());
	return result;
}

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
