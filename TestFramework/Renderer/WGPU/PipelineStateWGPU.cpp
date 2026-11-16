// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <TestFramework.h>

#include <Renderer/WGPU/PipelineStateWGPU.h>
#include <Renderer/WGPU/RendererWGPU.h>

PipelineStateWGPU::PipelineStateWGPU(RendererWGPU *inRenderer, const VertexShaderWGPU *inVertexShader, const EInputDescription *inInputDescription, uint inInputDescriptionCount, const PixelShaderWGPU *inPixelShader, EDrawPass inDrawPass, EFillMode inFillMode, ETopology inTopology, EDepthTest inDepthTest, EBlendMode inBlendMode, ECullMode inCullMode) :
	mRenderer(inRenderer),
	mVertexShader(inVertexShader),
	mPixelShader(inPixelShader)
{
	// Create the vertex attributes, locations are assigned sequentially
	Array<WGPUVertexAttribute> vertex_attributes;
	Array<WGPUVertexAttribute> instance_attributes;
	uint64 vertex_offset = 0;
	uint64 instance_offset = 0, instance_alignment = 4;
	uint32 location = 0;
	auto add_attribute = [&location](Array<WGPUVertexAttribute> &ioAttributes, WGPUVertexFormat inFormat, uint64 &ioOffset, uint64 inSize) {
		WGPUVertexAttribute attribute = WGPU_VERTEX_ATTRIBUTE_INIT;
		attribute.format = inFormat;
		attribute.offset = ioOffset;
		attribute.shaderLocation = location++;
		ioAttributes.push_back(attribute);
		ioOffset += inSize;
	};
	for (uint i = 0; i < inInputDescriptionCount; ++i)
		switch (inInputDescription[i])
		{
		case EInputDescription::Position:
		case EInputDescription::Normal:
			add_attribute(vertex_attributes, WGPUVertexFormat_Float32x3, vertex_offset, 3 * sizeof(float));
			break;

		case EInputDescription::Color:
			add_attribute(vertex_attributes, WGPUVertexFormat_Unorm8x4, vertex_offset, 4 * sizeof(uint8));
			break;

		case EInputDescription::TexCoord:
			add_attribute(vertex_attributes, WGPUVertexFormat_Float32x2, vertex_offset, 2 * sizeof(float));
			break;

		case EInputDescription::InstanceColor:
			add_attribute(instance_attributes, WGPUVertexFormat_Unorm8x4, instance_offset, 4 * sizeof(uint8));
			break;

		case EInputDescription::InstanceTransform:
		case EInputDescription::InstanceInvTransform:
			instance_alignment = max<uint64>(instance_alignment, 16);
			instance_offset = AlignUp(instance_offset, 16);
			for (int j = 0; j < 4; ++j)
				add_attribute(instance_attributes, WGPUVertexFormat_Float32x4, instance_offset, 4 * sizeof(float));
			break;
		}

	WGPUVertexBufferLayout buffers[2] = { WGPU_VERTEX_BUFFER_LAYOUT_INIT, WGPU_VERTEX_BUFFER_LAYOUT_INIT };
	buffers[0].stepMode = WGPUVertexStepMode_Vertex;
	buffers[0].arrayStride = vertex_offset;
	buffers[0].attributeCount = vertex_attributes.size();
	buffers[0].attributes = vertex_attributes.data();
	buffers[1].stepMode = WGPUVertexStepMode_Instance;
	buffers[1].arrayStride = AlignUp(instance_offset, instance_alignment);
	buffers[1].attributeCount = instance_attributes.size();
	buffers[1].attributes = instance_attributes.data();

	// Create the pipeline layout
	WGPUBindGroupLayout bind_group_layouts[2] = { mRenderer->GetConstantsBindGroupLayout(), nullptr };
	size_t num_bind_group_layouts = 1;
	switch (inPixelShader->mTextureType)
	{
	case PixelShaderWGPU::ETextureType::None:
		break;

	case PixelShaderWGPU::ETextureType::Color:
		bind_group_layouts[num_bind_group_layouts++] = mRenderer->GetTextureBindGroupLayout();
		break;

	case PixelShaderWGPU::ETextureType::Shadow:
		bind_group_layouts[num_bind_group_layouts++] = mRenderer->GetShadowBindGroupLayout();
		break;
	}
	WGPUPipelineLayoutDescriptor layout_desc = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
	layout_desc.bindGroupLayoutCount = num_bind_group_layouts;
	layout_desc.bindGroupLayouts = bind_group_layouts;
	WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(mRenderer->GetDevice(), &layout_desc);

	// Depth state
	WGPUDepthStencilState depth_stencil = WGPU_DEPTH_STENCIL_STATE_INIT;
	depth_stencil.format = RendererWGPU::cDepthFormat;
	depth_stencil.depthWriteEnabled = inDepthTest == EDepthTest::On? WGPUOptionalBool_True : WGPUOptionalBool_False;
	depth_stencil.depthCompare = inDepthTest == EDepthTest::On? WGPUCompareFunction_GreaterEqual : WGPUCompareFunction_Always; // Reverse-Z, greater is closer

	// Color target
	WGPUBlendState blend_state = WGPU_BLEND_STATE_INIT;
	blend_state.color.operation = WGPUBlendOperation_Add;
	blend_state.color.srcFactor = WGPUBlendFactor_SrcAlpha;
	blend_state.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
	blend_state.alpha.operation = WGPUBlendOperation_Add;
	blend_state.alpha.srcFactor = WGPUBlendFactor_Zero;
	blend_state.alpha.dstFactor = WGPUBlendFactor_Zero;
	WGPUColorTargetState color_target = WGPU_COLOR_TARGET_STATE_INIT;
	color_target.format = mRenderer->GetSurfaceFormat();
	color_target.blend = inBlendMode == EBlendMode::AlphaBlend? &blend_state : nullptr;
	color_target.writeMask = WGPUColorWriteMask_Red | WGPUColorWriteMask_Green | WGPUColorWriteMask_Blue; // Keep alpha at 1 (from the clear), shaders use alpha for blending / shadows and some browsers (Firefox) composite the canvas using alpha even when configured as opaque

	// Fragment state, the shadow pass only writes depth so has no fragment shader
	WGPUFragmentState fragment = WGPU_FRAGMENT_STATE_INIT;
	fragment.module = inPixelShader->mShaderModule;
	fragment.entryPoint = ToWGPUStringView("main");
	fragment.targetCount = 1;
	fragment.targets = &color_target;

	// Create the pipeline
	// Note that WebGPU doesn't support wireframe rendering, so we render the edges of the triangles as lines (see RenderPrimitiveWGPU)
	mIsWireframe = inFillMode == EFillMode::Wireframe && inTopology == ETopology::Triangle;
	WGPURenderPipelineDescriptor desc = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
	desc.layout = layout;
	desc.vertex.module = inVertexShader->mShaderModule;
	desc.vertex.entryPoint = ToWGPUStringView("main");
	desc.vertex.bufferCount = instance_attributes.empty()? 1 : 2;
	desc.vertex.buffers = buffers;
	desc.primitive.topology = inTopology == ETopology::Triangle && !mIsWireframe? WGPUPrimitiveTopology_TriangleList : WGPUPrimitiveTopology_LineList;
	desc.primitive.frontFace = WGPUFrontFace_CCW;
	desc.primitive.cullMode = mIsWireframe? WGPUCullMode_None : (inCullMode == ECullMode::Backface? WGPUCullMode_Back : WGPUCullMode_Front);
	desc.depthStencil = &depth_stencil;
	desc.multisample.count = 1;
	desc.multisample.mask = 0xFFFFFFFF;
	desc.fragment = inDrawPass == EDrawPass::Shadow? nullptr : &fragment;
	mPipeline = wgpuDeviceCreateRenderPipeline(mRenderer->GetDevice(), &desc);

	wgpuPipelineLayoutRelease(layout);
}

PipelineStateWGPU::~PipelineStateWGPU()
{
	if (mPipeline != nullptr)
		wgpuRenderPipelineRelease(mPipeline);
}

void PipelineStateWGPU::Activate()
{
	wgpuRenderPassEncoderSetPipeline(mRenderer->GetRenderPass(), mPipeline);
	mRenderer->SetWireframe(mIsWireframe);
}
