// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <TestFramework.h>

#include <Renderer/WGPU/TextureWGPU.h>
#include <Renderer/WGPU/RendererWGPU.h>
#include <Image/BlitSurface.h>

TextureWGPU::TextureWGPU(RendererWGPU *inRenderer, const Surface *inSurface) :
	Texture(inSurface->GetWidth(), inSurface->GetHeight()),
	mRenderer(inRenderer)
{
	// WebGPU doesn't support 16 bit or 24 bit formats, so convert everything except L8 to A8R8G8B8
	ESurfaceFormat format = inSurface->GetFormat();
	WGPUTextureFormat wgpu_format = WGPUTextureFormat_BGRA8Unorm;
	switch (format)
	{
	case ESurfaceFormat::L8:			wgpu_format = WGPUTextureFormat_R8Unorm;			break;
	case ESurfaceFormat::A4L4:
	case ESurfaceFormat::A8L8:
	case ESurfaceFormat::A8:
	case ESurfaceFormat::R5G6B5:
	case ESurfaceFormat::X1R5G5B5:
	case ESurfaceFormat::X4R4G4B4:
	case ESurfaceFormat::A1R5G5B5:
	case ESurfaceFormat::A4R4G4B4:
	case ESurfaceFormat::R8G8B8:
	case ESurfaceFormat::B8G8R8:
	case ESurfaceFormat::X8R8G8B8:
	case ESurfaceFormat::X8B8G8R8:
	case ESurfaceFormat::A8R8G8B8:
	case ESurfaceFormat::A8B8G8R8:		wgpu_format = WGPUTextureFormat_BGRA8Unorm;			format = ESurfaceFormat::A8R8G8B8; break;
	case ESurfaceFormat::Invalid:
	default:							JPH_ASSERT(false);									break;
	}

	// Blit the surface to another temporary surface if the format changed
	const Surface *surface = inSurface;
	Ref<Surface> tmp;
	if (format != inSurface->GetFormat())
	{
		tmp = new SoftwareSurface(mWidth, mHeight, format);
		BlitSurface(inSurface, tmp);
		surface = tmp;
	}

	// Create the texture
	WGPUTextureDescriptor desc = WGPU_TEXTURE_DESCRIPTOR_INIT;
	desc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
	desc.dimension = WGPUTextureDimension_2D;
	desc.size = { uint32(mWidth), uint32(mHeight), 1 };
	desc.format = wgpu_format;
	desc.mipLevelCount = 1;
	desc.sampleCount = 1;
	mTexture = wgpuDeviceCreateTexture(mRenderer->GetDevice(), &desc);

	// Upload the data
	WGPUTexelCopyTextureInfo destination = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
	destination.texture = mTexture;
	WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
	surface->Lock(ESurfaceLockMode::Read);
	layout.bytesPerRow = uint32(surface->GetStride());
	layout.rowsPerImage = uint32(mHeight);
	wgpuQueueWriteTexture(mRenderer->GetQueue(), &destination, surface->GetData(), size_t(surface->GetStride()) * mHeight, &layout, &desc.size);
	surface->UnLock();

	mTextureView = wgpuTextureCreateView(mTexture, nullptr);

	CreateBindGroup(mRenderer->GetTextureBindGroupLayout(), mRenderer->GetTextureSampler());
}

TextureWGPU::TextureWGPU(RendererWGPU *inRenderer, int inWidth, int inHeight) :
	Texture(inWidth, inHeight),
	mRenderer(inRenderer)
{
	WGPUTextureDescriptor desc = WGPU_TEXTURE_DESCRIPTOR_INIT;
	desc.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_RenderAttachment;
	desc.dimension = WGPUTextureDimension_2D;
	desc.size = { uint32(mWidth), uint32(mHeight), 1 };
	desc.format = RendererWGPU::cDepthFormat;
	desc.mipLevelCount = 1;
	desc.sampleCount = 1;
	mTexture = wgpuDeviceCreateTexture(mRenderer->GetDevice(), &desc);

	mTextureView = wgpuTextureCreateView(mTexture, nullptr);

	CreateBindGroup(mRenderer->GetShadowBindGroupLayout(), mRenderer->GetShadowSampler());
}

TextureWGPU::~TextureWGPU()
{
	if (mBindGroup != nullptr)
		wgpuBindGroupRelease(mBindGroup);
	if (mTextureView != nullptr)
		wgpuTextureViewRelease(mTextureView);
	if (mTexture != nullptr)
		wgpuTextureRelease(mTexture);
}

void TextureWGPU::CreateBindGroup(WGPUBindGroupLayout inLayout, WGPUSampler inSampler)
{
	WGPUBindGroupEntry entries[2] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
	entries[0].binding = 0;
	entries[0].textureView = mTextureView;
	entries[1].binding = 1;
	entries[1].sampler = inSampler;

	WGPUBindGroupDescriptor desc = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
	desc.layout = inLayout;
	desc.entryCount = std::size(entries);
	desc.entries = entries;
	mBindGroup = wgpuDeviceCreateBindGroup(mRenderer->GetDevice(), &desc);
}

void TextureWGPU::Bind() const
{
	wgpuRenderPassEncoderSetBindGroup(mRenderer->GetRenderPass(), 1, mBindGroup, 0, nullptr);
}
