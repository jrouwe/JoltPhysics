struct VertexShaderConstantBuffer
{
	View : mat4x4f,
	Projection : mat4x4f,
	LightView : mat4x4f,
	LightProjection : mat4x4f,
};

@group(0) @binding(0) var<uniform> c : VertexShaderConstantBuffer;

struct VertexInput
{
	@location(0) iPosition : vec3f,
	@location(1) iColor : vec4f,
};

struct VertexOutput
{
	@builtin(position) Position : vec4f,
	@location(0) Color : vec4f,
};

@vertex
fn main(input : VertexInput) -> VertexOutput
{
	var output : VertexOutput;
	output.Position = c.Projection * c.View * vec4f(input.iPosition, 1.0);
	output.Color = input.iColor;
	return output;
}
