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

@vertex
fn main(input : VertexInput) -> @builtin(position) vec4f
{
	// Check if the alpha = 0
	if (input.vCol.a * input.iCol.a == 0.0)
	{
		// Don't draw the triangle by moving it to an invalid location
		return vec4f(0.0, 0.0, 0.0, 0.0);
	}

	// Transform the position from world space to homogeneous projection space for the light
	let model = mat4x4f(input.iModel0, input.iModel1, input.iModel2, input.iModel3);
	return c.LightProjection * c.LightView * model * vec4f(input.vPos, 1.0);
}
