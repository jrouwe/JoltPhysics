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
	@location(0) vPos : vec3f,
	@location(1) vNorm : vec3f,
	@location(2) vTex : vec2f,
	@location(3) vCol : vec4f,
	@location(4) iModel0 : vec4f,
	@location(5) iModel1 : vec4f,
	@location(6) iModel2 : vec4f,
	@location(7) iModel3 : vec4f,
	@location(8) iModelInvTrans0 : vec4f,
	@location(9) iModelInvTrans1 : vec4f,
	@location(10) iModelInvTrans2 : vec4f,
	@location(11) iModelInvTrans3 : vec4f,
	@location(12) iCol : vec4f,
};

struct VertexOutput
{
	@builtin(position) Position : vec4f,
	@location(0) Normal : vec3f,
	@location(1) WorldPos : vec3f,
	@location(2) Tex : vec2f,
	@location(3) PositionL : vec4f,
	@location(4) Color : vec4f,
};

@vertex
fn main(input : VertexInput) -> VertexOutput
{
	let model = mat4x4f(input.iModel0, input.iModel1, input.iModel2, input.iModel3);
	let model_inv_trans = mat4x4f(input.iModelInvTrans0, input.iModelInvTrans1, input.iModelInvTrans2, input.iModelInvTrans3);

	var output : VertexOutput;

	// Get world position
	let world_pos = model * vec4f(input.vPos, 1.0);

	// Transform the position from world space to homogeneous projection space
	output.Position = c.Projection * c.View * world_pos;

	// Transform the position from world space to projection space of the light
	output.PositionL = c.LightProjection * c.LightView * world_pos;

	// Output normal
	output.Normal = normalize(model_inv_trans * vec4f(input.vNorm, 0.0)).xyz;

	// Output world position of the vertex
	output.WorldPos = world_pos.xyz;

	// Output texture coordinates
	output.Tex = input.vTex;

	// Output color
	output.Color = input.vCol * input.iCol;

	return output;
}
