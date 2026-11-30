// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <TestFramework.h>

#include <Renderer/WGPU/RendererWGPU.h>
#include <Renderer/WGPU/RenderPrimitiveWGPU.h>
#include <Renderer/WGPU/RenderInstancesWGPU.h>
#include <Renderer/WGPU/PipelineStateWGPU.h>
#include <Renderer/WGPU/VertexShaderWGPU.h>
#include <Renderer/WGPU/PixelShaderWGPU.h>
#include <Renderer/WGPU/TextureWGPU.h>
#include <Window/ApplicationWindowWeb.h>
#include <Utils/Log.h>
#include <Utils/ReadData.h>
#include <Jolt/Core/Profiler.h>

RendererWGPU::RendererWGPU()
{
	// Ensure ComputeSystem doesn't get destructed
	ComputeSystem::SetEmbedded();
}

RendererWGPU::~RendererWGPU()
{
	// Release all objects that we created
	mShadowMap = nullptr;
	if (mSurfaceTextureView != nullptr)
		wgpuTextureViewRelease(mSurfaceTextureView);
	if (mSurfaceTexture != nullptr)
		wgpuTextureRelease(mSurfaceTexture);
	if (mConstantsBindGroupProjection != nullptr)
		wgpuBindGroupRelease(mConstantsBindGroupProjection);
	if (mConstantsBindGroupOrtho != nullptr)
		wgpuBindGroupRelease(mConstantsBindGroupOrtho);
	if (mVertexShaderConstantBufferProjection != nullptr)
		wgpuBufferRelease(mVertexShaderConstantBufferProjection);
	if (mVertexShaderConstantBufferOrtho != nullptr)
		wgpuBufferRelease(mVertexShaderConstantBufferOrtho);
	if (mPixelShaderConstantBuffer != nullptr)
		wgpuBufferRelease(mPixelShaderConstantBuffer);
	if (mTextureSampler != nullptr)
		wgpuSamplerRelease(mTextureSampler);
	if (mShadowSampler != nullptr)
		wgpuSamplerRelease(mShadowSampler);
	if (mConstantsBindGroupLayout != nullptr)
		wgpuBindGroupLayoutRelease(mConstantsBindGroupLayout);
	if (mTextureBindGroupLayout != nullptr)
		wgpuBindGroupLayoutRelease(mTextureBindGroupLayout);
	if (mShadowBindGroupLayout != nullptr)
		wgpuBindGroupLayoutRelease(mShadowBindGroupLayout);
	if (mDepthTextureView != nullptr)
		wgpuTextureViewRelease(mDepthTextureView);
	if (mDepthTexture != nullptr)
		wgpuTextureRelease(mDepthTexture);
	if (mSurface != nullptr)
	{
		wgpuSurfaceUnconfigure(mSurface);
		wgpuSurfaceRelease(mSurface);
	}
}

void RendererWGPU::Initialize(ApplicationWindow *inWindow)
{
	Renderer::Initialize(inWindow);

	// Create instance, adapter and device
	if (!ComputeSystemWGPUImpl::Initialize())
		FatalError("Failed to initialize WebGPU. Your browser may not support WebGPU.");

	// Create the surface for the canvas
	WGPUEmscriptenSurfaceSourceCanvasHTMLSelector canvas_desc = WGPU_EMSCRIPTEN_SURFACE_SOURCE_CANVAS_HTML_SELECTOR_INIT;
	canvas_desc.selector = ToWGPUStringView(static_cast<ApplicationWindowWeb *>(inWindow)->GetCanvasSelector());
	WGPUSurfaceDescriptor surface_desc = WGPU_SURFACE_DESCRIPTOR_INIT;
	surface_desc.nextInChain = &canvas_desc.chain;
	mSurface = wgpuInstanceCreateSurface(GetInstance(), &surface_desc);
	if (mSurface == nullptr)
		FatalError("Failed to create WebGPU surface");

	// Select the format for the surface
	WGPUSurfaceCapabilities capabilities = WGPU_SURFACE_CAPABILITIES_INIT;
	if (wgpuSurfaceGetCapabilities(mSurface, GetAdapter(), &capabilities) == WGPUStatus_Success && capabilities.formatCount > 0)
	{
		mSurfaceFormat = capabilities.formats[0];
		for (size_t i = 0; i < capabilities.formatCount; ++i)
			if (capabilities.formats[i] == WGPUTextureFormat_BGRA8Unorm || capabilities.formats[i] == WGPUTextureFormat_RGBA8Unorm)
			{
				mSurfaceFormat = capabilities.formats[i];
				break;
			}
	}
	wgpuSurfaceCapabilitiesFreeMembers(capabilities);

	// Configure the surface and create the depth buffer
	ConfigureSurface();

	// Bind group layout for the shader constants
	WGPUBindGroupLayoutEntry constants_entries[2] = { WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT, WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT };
	constants_entries[0].binding = 0;
	constants_entries[0].visibility = WGPUShaderStage_Vertex;
	constants_entries[0].buffer.type = WGPUBufferBindingType_Uniform;
	constants_entries[0].buffer.minBindingSize = sizeof(VertexShaderConstantBuffer);
	constants_entries[1].binding = 1;
	constants_entries[1].visibility = WGPUShaderStage_Fragment;
	constants_entries[1].buffer.type = WGPUBufferBindingType_Uniform;
	constants_entries[1].buffer.minBindingSize = sizeof(PixelShaderConstantBuffer);
	WGPUBindGroupLayoutDescriptor layout_desc = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
	layout_desc.entryCount = std::size(constants_entries);
	layout_desc.entries = constants_entries;
	mConstantsBindGroupLayout = wgpuDeviceCreateBindGroupLayout(GetDevice(), &layout_desc);

	// Bind group layout for a color texture
	WGPUBindGroupLayoutEntry texture_entries[2] = { WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT, WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT };
	texture_entries[0].binding = 0;
	texture_entries[0].visibility = WGPUShaderStage_Fragment;
	texture_entries[0].texture.sampleType = WGPUTextureSampleType_Float;
	texture_entries[0].texture.viewDimension = WGPUTextureViewDimension_2D;
	texture_entries[1].binding = 1;
	texture_entries[1].visibility = WGPUShaderStage_Fragment;
	texture_entries[1].sampler.type = WGPUSamplerBindingType_Filtering;
	layout_desc.entryCount = std::size(texture_entries);
	layout_desc.entries = texture_entries;
	mTextureBindGroupLayout = wgpuDeviceCreateBindGroupLayout(GetDevice(), &layout_desc);

	// Bind group layout for the shadow map
	WGPUBindGroupLayoutEntry shadow_entries[2] = { WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT, WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT };
	shadow_entries[0].binding = 0;
	shadow_entries[0].visibility = WGPUShaderStage_Fragment;
	shadow_entries[0].texture.sampleType = WGPUTextureSampleType_Depth;
	shadow_entries[0].texture.viewDimension = WGPUTextureViewDimension_2D;
	shadow_entries[1].binding = 1;
	shadow_entries[1].visibility = WGPUShaderStage_Fragment;
	shadow_entries[1].sampler.type = WGPUSamplerBindingType_Comparison;
	layout_desc.entryCount = std::size(shadow_entries);
	layout_desc.entries = shadow_entries;
	mShadowBindGroupLayout = wgpuDeviceCreateBindGroupLayout(GetDevice(), &layout_desc);

	// Texture sampler
	WGPUSamplerDescriptor sampler_desc = WGPU_SAMPLER_DESCRIPTOR_INIT;
	sampler_desc.addressModeU = WGPUAddressMode_Repeat;
	sampler_desc.addressModeV = WGPUAddressMode_Repeat;
	sampler_desc.addressModeW = WGPUAddressMode_Repeat;
	sampler_desc.magFilter = WGPUFilterMode_Linear;
	sampler_desc.minFilter = WGPUFilterMode_Linear;
	sampler_desc.mipmapFilter = WGPUMipmapFilterMode_Linear;
	mTextureSampler = wgpuDeviceCreateSampler(GetDevice(), &sampler_desc);

	// Shadow sampler, a texel passes when it is further away than the reference depth (reverse-Z)
	sampler_desc.addressModeU = WGPUAddressMode_ClampToEdge;
	sampler_desc.addressModeV = WGPUAddressMode_ClampToEdge;
	sampler_desc.addressModeW = WGPUAddressMode_ClampToEdge;
	sampler_desc.magFilter = WGPUFilterMode_Nearest;
	sampler_desc.minFilter = WGPUFilterMode_Nearest;
	sampler_desc.mipmapFilter = WGPUMipmapFilterMode_Nearest;
	sampler_desc.compare = WGPUCompareFunction_GreaterEqual;
	mShadowSampler = wgpuDeviceCreateSampler(GetDevice(), &sampler_desc);

	// Create depth only texture (no color buffer, as seen from light)
	mShadowMap = new TextureWGPU(this, cShadowMapSize, cShadowMapSize);

	// Create constant buffers
	mVertexShaderConstantBufferProjection = CreateBuffer(sizeof(VertexShaderConstantBuffer), WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst);
	mVertexShaderConstantBufferOrtho = CreateBuffer(sizeof(VertexShaderConstantBuffer), WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst);
	mPixelShaderConstantBuffer = CreateBuffer(sizeof(PixelShaderConstantBuffer), WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst);

	// Create bind groups for the constants
	auto create_constants_bind_group = [this](WGPUBuffer inVertexShaderConstants) {
		WGPUBindGroupEntry entries[2] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
		entries[0].binding = 0;
		entries[0].buffer = inVertexShaderConstants;
		entries[0].size = sizeof(VertexShaderConstantBuffer);
		entries[1].binding = 1;
		entries[1].buffer = mPixelShaderConstantBuffer;
		entries[1].size = sizeof(PixelShaderConstantBuffer);
		WGPUBindGroupDescriptor desc = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
		desc.layout = mConstantsBindGroupLayout;
		desc.entryCount = std::size(entries);
		desc.entries = entries;
		return wgpuDeviceCreateBindGroup(GetDevice(), &desc);
	};
	mConstantsBindGroupProjection = create_constants_bind_group(mVertexShaderConstantBufferProjection);
	mConstantsBindGroupOrtho = create_constants_bind_group(mVertexShaderConstantBufferOrtho);
}

void RendererWGPU::ConfigureSurface()
{
	mSurfaceWidth = max(mWindow->GetWindowWidth(), 1);
	mSurfaceHeight = max(mWindow->GetWindowHeight(), 1);

	WGPUSurfaceConfiguration config = WGPU_SURFACE_CONFIGURATION_INIT;
	config.device = GetDevice();
	config.format = mSurfaceFormat;
	config.usage = WGPUTextureUsage_RenderAttachment;
	config.width = uint32(mSurfaceWidth);
	config.height = uint32(mSurfaceHeight);
	config.alphaMode = WGPUCompositeAlphaMode_Opaque;
	config.presentMode = WGPUPresentMode_Fifo;
	wgpuSurfaceConfigure(mSurface, &config);

	CreateDepthBuffer();
}

void RendererWGPU::CreateDepthBuffer()
{
	if (mDepthTextureView != nullptr)
		wgpuTextureViewRelease(mDepthTextureView);
	if (mDepthTexture != nullptr)
		wgpuTextureRelease(mDepthTexture);

	WGPUTextureDescriptor desc = WGPU_TEXTURE_DESCRIPTOR_INIT;
	desc.usage = WGPUTextureUsage_RenderAttachment;
	desc.dimension = WGPUTextureDimension_2D;
	desc.size = { uint32(mSurfaceWidth), uint32(mSurfaceHeight), 1 };
	desc.format = cDepthFormat;
	desc.mipLevelCount = 1;
	desc.sampleCount = 1;
	mDepthTexture = wgpuDeviceCreateTexture(GetDevice(), &desc);
	mDepthTextureView = wgpuTextureCreateView(mDepthTexture, nullptr);
}

void RendererWGPU::OnWindowResize()
{
	JPH_ASSERT(!mInFrame);

	ConfigureSurface();
}

WGPUBuffer RendererWGPU::CreateBuffer(uint64 inSize, WGPUBufferUsage inUsage, const void *inData)
{
	WGPUBufferDescriptor desc = WGPU_BUFFER_DESCRIPTOR_INIT;
	desc.usage = inUsage;
	desc.size = AlignUp(inSize, 4);
	desc.mappedAtCreation = inData != nullptr;
	WGPUBuffer buffer = wgpuDeviceCreateBuffer(GetDevice(), &desc);
	if (inData != nullptr)
	{
		void *dst = wgpuBufferGetMappedRange(buffer, 0, size_t(desc.size));
		memcpy(dst, inData, size_t(inSize));
		wgpuBufferUnmap(buffer);
	}
	return buffer;
}

bool RendererWGPU::BeginFrame(const CameraState &inCamera, float inWorldScale)
{
	JPH_PROFILE_FUNCTION();

	// Make sure the surface matches the size of the window
	if (mWindow->GetWindowWidth() != mSurfaceWidth || mWindow->GetWindowHeight() != mSurfaceHeight)
		ConfigureSurface();

	Renderer::BeginFrame(inCamera, inWorldScale);

	// Update frame index
	mFrameIndex = (mFrameIndex + 1) % cFrameCount;

	// Upload the constants, note that this happens on the queue before the command buffer of this frame executes
	wgpuQueueWriteBuffer(GetQueue(), mVertexShaderConstantBufferProjection, 0, &mVSBuffer, sizeof(mVSBuffer));
	wgpuQueueWriteBuffer(GetQueue(), mVertexShaderConstantBufferOrtho, 0, &mVSBufferOrtho, sizeof(mVSBufferOrtho));
	wgpuQueueWriteBuffer(GetQueue(), mPixelShaderConstantBuffer, 0, &mPSBuffer, sizeof(mPSBuffer));

	// Create a new command encoder
	mCommandEncoder = wgpuDeviceCreateCommandEncoder(GetDevice(), nullptr);

	// Start the shadow pass
	WGPURenderPassDepthStencilAttachment depth_attachment = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
	depth_attachment.view = mShadowMap->GetTextureView();
	depth_attachment.depthLoadOp = WGPULoadOp_Clear;
	depth_attachment.depthStoreOp = WGPUStoreOp_Store;
	depth_attachment.depthClearValue = 0.0f; // Reverse-Z clears to 0
	WGPURenderPassDescriptor pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
	pass_desc.depthStencilAttachment = &depth_attachment;
	mRenderPass = wgpuCommandEncoderBeginRenderPass(mCommandEncoder, &pass_desc);

	// Start with projection mode
	SetProjectionMode();

	return true;
}

void RendererWGPU::EndShadowPass()
{
	JPH_PROFILE_FUNCTION();

	// Finish the shadow pass
	wgpuRenderPassEncoderEnd(mRenderPass);
	wgpuRenderPassEncoderRelease(mRenderPass);
	mRenderPass = nullptr;

	// Get the texture to render to
	WGPUSurfaceTexture surface_texture = WGPU_SURFACE_TEXTURE_INIT;
	wgpuSurfaceGetCurrentTexture(mSurface, &surface_texture);
	if (surface_texture.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal && surface_texture.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal)
		FatalError("Failed to get surface texture: %d", int(surface_texture.status));
	mSurfaceTexture = surface_texture.texture;
	mSurfaceTextureView = wgpuTextureCreateView(mSurfaceTexture, nullptr);

	// Start the main pass
	WGPURenderPassColorAttachment color_attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
	color_attachment.view = mSurfaceTextureView;
	color_attachment.loadOp = WGPULoadOp_Clear;
	color_attachment.storeOp = WGPUStoreOp_Store;
	color_attachment.clearValue = { 0.098, 0.098, 0.439, 1.0 };
	WGPURenderPassDepthStencilAttachment depth_attachment = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
	depth_attachment.view = mDepthTextureView;
	depth_attachment.depthLoadOp = WGPULoadOp_Clear;
	depth_attachment.depthStoreOp = WGPUStoreOp_Store;
	depth_attachment.depthClearValue = 0.0f; // Reverse-Z clears to 0
	WGPURenderPassDescriptor pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
	pass_desc.colorAttachmentCount = 1;
	pass_desc.colorAttachments = &color_attachment;
	pass_desc.depthStencilAttachment = &depth_attachment;
	mRenderPass = wgpuCommandEncoderBeginRenderPass(mCommandEncoder, &pass_desc);

	// Start with projection mode
	SetProjectionMode();
}

void RendererWGPU::EndFrame()
{
	JPH_PROFILE_FUNCTION();

	// Finish the main pass
	wgpuRenderPassEncoderEnd(mRenderPass);
	wgpuRenderPassEncoderRelease(mRenderPass);
	mRenderPass = nullptr;

	// Submit the command buffer
	WGPUCommandBuffer command_buffer = wgpuCommandEncoderFinish(mCommandEncoder, nullptr);
	wgpuCommandEncoderRelease(mCommandEncoder);
	mCommandEncoder = nullptr;
	wgpuQueueSubmit(GetQueue(), 1, &command_buffer);
	wgpuCommandBufferRelease(command_buffer);

	// Release the surface texture, the browser presents it when we return control to the browser
	wgpuTextureViewRelease(mSurfaceTextureView);
	mSurfaceTextureView = nullptr;
	wgpuTextureRelease(mSurfaceTexture);
	mSurfaceTexture = nullptr;

	Renderer::EndFrame();
}

void RendererWGPU::SetProjectionMode()
{
	JPH_ASSERT(mInFrame);

	wgpuRenderPassEncoderSetBindGroup(mRenderPass, 0, mConstantsBindGroupProjection, 0, nullptr);
}

void RendererWGPU::SetOrthoMode()
{
	JPH_ASSERT(mInFrame);

	wgpuRenderPassEncoderSetBindGroup(mRenderPass, 0, mConstantsBindGroupOrtho, 0, nullptr);
}

Ref<Texture> RendererWGPU::CreateTexture(const Surface *inSurface)
{
	return new TextureWGPU(this, inSurface);
}

Array<uint8> RendererWGPU::ReadShaderSource(const char *inName)
{
	return ReadData((String("Shaders/WGPU/") + inName + ".wgsl").c_str());
}

WGPUShaderModule RendererWGPU::CreateShaderModule(const char *inName, const Array<uint8> &inSource)
{
	WGPUShaderSourceWGSL wgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
	wgsl.code = WGPUStringView { reinterpret_cast<const char *>(inSource.data()), inSource.size() };
	WGPUShaderModuleDescriptor desc = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
	desc.nextInChain = &wgsl.chain;
	desc.label = ToWGPUStringView(inName);
	WGPUShaderModule module = wgpuDeviceCreateShaderModule(GetDevice(), &desc);
	if (module == nullptr)
		FatalError("Failed to create shader module %s", inName);
	return module;
}

Ref<VertexShader> RendererWGPU::CreateVertexShader(const char *inName)
{
	return new VertexShaderWGPU(CreateShaderModule(inName, ReadShaderSource(inName)));
}

Ref<PixelShader> RendererWGPU::CreatePixelShader(const char *inName)
{
	Array<uint8> source = ReadShaderSource(inName);

	// Determine which texture the shader samples from its declaration (@group(1) @binding(0) var <name> : <type>), this determines the bind group layout
	PixelShaderWGPU::ETextureType texture_type = PixelShaderWGPU::ETextureType::None;
	string_view code(reinterpret_cast<const char *>(source.data()), source.size());
	size_t decl = code.find("@group(1) @binding(0)");
	if (decl != string_view::npos)
	{
		size_t colon = code.find(':', decl);
		if (colon != string_view::npos)
		{
			string_view type = code.substr(colon + 1);
			type.remove_prefix(min(type.find_first_not_of(" \t"), type.size()));
			if (type.compare(0, 16, "texture_depth_2d") == 0)
				texture_type = PixelShaderWGPU::ETextureType::Shadow;
			else if (type.compare(0, 10, "texture_2d") == 0)
				texture_type = PixelShaderWGPU::ETextureType::Color;
			else
				FatalError("Pixel shader %s: Unsupported texture type", inName);
		}
	}

	return new PixelShaderWGPU(CreateShaderModule(inName, source), texture_type);
}

std::unique_ptr<PipelineState> RendererWGPU::CreatePipelineState(const VertexShader *inVertexShader, const PipelineState::EInputDescription *inInputDescription, uint inInputDescriptionCount, const PixelShader *inPixelShader, PipelineState::EDrawPass inDrawPass, PipelineState::EFillMode inFillMode, PipelineState::ETopology inTopology, PipelineState::EDepthTest inDepthTest, PipelineState::EBlendMode inBlendMode, PipelineState::ECullMode inCullMode)
{
	return std::make_unique<PipelineStateWGPU>(this, static_cast<const VertexShaderWGPU *>(inVertexShader), inInputDescription, inInputDescriptionCount, static_cast<const PixelShaderWGPU *>(inPixelShader), inDrawPass, inFillMode, inTopology, inDepthTest, inBlendMode, inCullMode);
}

RenderPrimitive *RendererWGPU::CreateRenderPrimitive(PipelineState::ETopology inType)
{
	return new RenderPrimitiveWGPU(this, inType);
}

RenderInstances *RendererWGPU::CreateRenderInstances()
{
	return new RenderInstancesWGPU(this);
}

Renderer *Renderer::sCreate()
{
	return new RendererWGPU;
}
