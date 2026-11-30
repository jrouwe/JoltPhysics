// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#ifdef JPH_USE_WGPU

#include <Jolt/Compute/WGPU/ComputeSystemWGPU.h>

JPH_NAMESPACE_BEGIN

/// Interface to run a workload on the GPU that fully initializes WebGPU.
class JPH_EXPORT ComputeSystemWGPUImpl : public ComputeSystemWGPU
{
public:
	JPH_DECLARE_RTTI_VIRTUAL(JPH_EXPORT, ComputeSystemWGPUImpl)

	/// Destructor
	virtual							~ComputeSystemWGPUImpl() override;

	/// Initialize the compute system: creates an instance, adapter and device
	bool							Initialize();

	/// Access to the adapter
	WGPUAdapter						GetAdapter() const						{ return mAdapter; }

private:
	WGPUAdapter						mAdapter = nullptr;
};

JPH_NAMESPACE_END

#endif // JPH_USE_WGPU
