// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Renderer/Renderer.h>
#include <Renderer/WGPU/TextureWGPU.h>
#include <Jolt/Compute/WGPU/ComputeSystemWGPUImpl.h>

/// WebGPU renderer
class RendererWGPU : public Renderer, public ComputeSystemWGPUImpl
{
public:
	/// Constructor / destructor
									RendererWGPU();
	virtual							~RendererWGPU() override;

	// See: Renderer
	virtual void					Initialize(ApplicationWindow *inWindow) override;
	virtual ComputeSystem &			GetComputeSystem() override										{ return *this; }
	virtual bool					BeginFrame(const CameraState &inCamera, float inWorldScale) override;
	virtual void					EndShadowPass() override;
	virtual void					EndFrame() override;
	virtual void					SetProjectionMode() override;
	virtual void					SetOrthoMode() override;
	virtual Ref<Texture>			CreateTexture(const Surface *inSurface) override;
	virtual Ref<VertexShader>		CreateVertexShader(const char *inName) override;
	virtual Ref<PixelShader>		CreatePixelShader(const char *inName) override;
	virtual std::unique_ptr<PipelineState> CreatePipelineState(const VertexShader *inVertexShader, const PipelineState::EInputDescription *inInputDescription, uint inInputDescriptionCount, const PixelShader *inPixelShader, PipelineState::EDrawPass inDrawPass, PipelineState::EFillMode inFillMode, PipelineState::ETopology inTopology, PipelineState::EDepthTest inDepthTest, PipelineState::EBlendMode inBlendMode, PipelineState::ECullMode inCullMode) override;
	virtual RenderPrimitive *		CreateRenderPrimitive(PipelineState::ETopology inType) override;
	virtual RenderInstances *		CreateRenderInstances() override;
	virtual Texture *				GetShadowMap() const override									{ return mShadowMap.GetPtr(); }
	virtual void					OnWindowResize() override;

	/// Access to the render pass that is currently being recorded
	WGPURenderPassEncoder			GetRenderPass() const											{ JPH_ASSERT(mRenderPass != nullptr); return mRenderPass; }

	/// If the active pipeline state renders triangles as wireframe (WebGPU doesn't support this natively, so we render the edges as lines)
	bool							IsWireframe() const												{ return mIsWireframe; }
	void							SetWireframe(bool inWireframe)									{ mIsWireframe = inWireframe; }

	/// Format of the back buffer
	WGPUTextureFormat				GetSurfaceFormat() const										{ return mSurfaceFormat; }

	/// Format of the depth buffer
	static constexpr WGPUTextureFormat cDepthFormat = WGPUTextureFormat_Depth32Float;

	/// Bind group layouts
	WGPUBindGroupLayout				GetConstantsBindGroupLayout() const								{ return mConstantsBindGroupLayout; }
	WGPUBindGroupLayout				GetTextureBindGroupLayout() const								{ return mTextureBindGroupLayout; }
	WGPUBindGroupLayout				GetShadowBindGroupLayout() const								{ return mShadowBindGroupLayout; }

	/// Samplers
	WGPUSampler						GetTextureSampler() const										{ return mTextureSampler; }
	WGPUSampler						GetShadowSampler() const										{ return mShadowSampler; }

	/// Create a buffer and fill it with data
	WGPUBuffer						CreateBuffer(uint64 inSize, WGPUBufferUsage inUsage, const void *inData = nullptr);

private:
	void							CreateDepthBuffer();
	void							ConfigureSurface();
	Array<uint8>					ReadShaderSource(const char *inName);
	WGPUShaderModule				CreateShaderModule(const char *inName, const Array<uint8> &inSource);

	WGPUSurface						mSurface = nullptr;
	WGPUTextureFormat				mSurfaceFormat = WGPUTextureFormat_BGRA8Unorm;
	int								mSurfaceWidth = 0;
	int								mSurfaceHeight = 0;
	WGPUTexture						mDepthTexture = nullptr;
	WGPUTextureView					mDepthTextureView = nullptr;
	Ref<TextureWGPU>				mShadowMap;
	WGPUBindGroupLayout				mConstantsBindGroupLayout = nullptr;
	WGPUBindGroupLayout				mTextureBindGroupLayout = nullptr;
	WGPUBindGroupLayout				mShadowBindGroupLayout = nullptr;
	WGPUSampler						mTextureSampler = nullptr;
	WGPUSampler						mShadowSampler = nullptr;
	WGPUBuffer						mVertexShaderConstantBufferProjection = nullptr;
	WGPUBuffer						mVertexShaderConstantBufferOrtho = nullptr;
	WGPUBuffer						mPixelShaderConstantBuffer = nullptr;
	WGPUBindGroup					mConstantsBindGroupProjection = nullptr;
	WGPUBindGroup					mConstantsBindGroupOrtho = nullptr;
	WGPUCommandEncoder				mCommandEncoder = nullptr;
	WGPURenderPassEncoder			mRenderPass = nullptr;
	WGPUTexture						mSurfaceTexture = nullptr;
	WGPUTextureView					mSurfaceTextureView = nullptr;
	bool							mIsWireframe = false;
};
