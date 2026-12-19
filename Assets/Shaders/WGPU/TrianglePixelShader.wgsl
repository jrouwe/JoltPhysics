struct PixelShaderConstantBuffer
{
	CameraPos : vec4f,
	LightPos : vec4f,
};

@group(0) @binding(1) var<uniform> c : PixelShaderConstantBuffer;

@group(1) @binding(0) var LightDepthTexture : texture_depth_2d;
@group(1) @binding(1) var LightDepthSampler : sampler_comparison;

struct PixelInput
{
	@location(0) Normal : vec3f,
	@location(1) WorldPos : vec3f,
	@location(2) Tex : vec2f,
	@location(3) PositionL : vec4f,
	@location(4) Color : vec4f,
};

@fragment
fn main(input : PixelInput) -> @location(0) vec4f
{
	// Constants
	let AmbientFactor = 0.3;
	let DiffuseColor = input.Color.rgb;
	let SpecularColor = vec3f(1.0, 1.0, 1.0);
	let SpecularPower = 100.0;
	let bias = 1.0e-7;

	// Fade out checkerboard pattern when it tiles too often (derivatives need to be calculated in uniform control flow)
	let dx = dpdx(input.Tex);
	let dy = dpdy(input.Tex);

	// Homogenize position in light space
	let position_l = input.PositionL.xyz / input.PositionL.w;

	// Calculate dot product between direction to light and surface normal and clamp between [0, 1]
	let view_dir = normalize(c.CameraPos.xyz - input.WorldPos);
	let world_to_light = c.LightPos.xyz - input.WorldPos;
	let light_dir = normalize(world_to_light);
	var normal = normalize(input.Normal);
	if (dot(view_dir, normal) < 0.0) // If we're viewing the triangle from the back side, flip the normal to get the correct lighting
	{
		normal = -normal;
	}
	let normal_dot_light_dir = clamp(dot(normal, light_dir), 0.0, 1.0);

	// Calculate texture coordinates in light depth texture
	let tex_coord = vec2f(position_l.x / 2.0 + 0.5, -position_l.y / 2.0 + 0.5);

	// Check that the texture coordinate is inside the depth texture, if not we don't know if it is lit or not so we assume lit
	var shadow_factor = 1.0;
	if (input.Color.a > 0.0 // Alpha = 0 means don't receive shadows
		&& all(tex_coord == clamp(tex_coord, vec2f(0.0), vec2f(1.0))))
	{
		// Modify shadow bias according to the angle between the normal and the light dir
		var modified_bias = bias * tan(acos(normal_dot_light_dir));
		modified_bias = min(modified_bias, 10.0 * bias);

		// Get texture size
		let width = 1.0 / 4096.0;
		let height = 1.0 / 4096.0;

		// Calculate depth of this pixel relative to the light
		let light_depth = position_l.z + modified_bias;

		// Sample shadow factor
		shadow_factor = 0.0;
		for (var y = 0; y < 4; y++)
		{
			for (var x = 0; x < 4; x++)
			{
				let offset = vec2f((f32(x) - 1.5) * width, (f32(y) - 1.5) * height);
				shadow_factor += textureSampleCompareLevel(LightDepthTexture, LightDepthSampler, tex_coord + offset, light_depth);
			}
		}
		shadow_factor /= 16.0;
	}

	// Calculate diffuse and specular
	let diffuse = normal_dot_light_dir;
	var specular = 0.0;
	if (diffuse > 0.0)
	{
		specular = pow(clamp(-dot(reflect(light_dir, normal), view_dir), 0.0, 1.0), SpecularPower);
	}

	// Apply procedural pattern based on the uv coordinates
	let less_half = (input.Tex - floor(input.Tex)) < vec2f(0.5, 0.5);
	var darken_factor = 1.0;
	if (less_half.x != less_half.y)
	{
		darken_factor = 0.5;
	}

	// Fade out checkerboard pattern when it tiles too often
	let texel_distance = sqrt(dot(dx, dx) + dot(dy, dy));
	darken_factor = mix(darken_factor, 0.75, clamp(5.0 * texel_distance - 1.5, 0.0, 1.0));

	// Calculate color
	return vec4f(clamp((AmbientFactor + diffuse * shadow_factor) * darken_factor * DiffuseColor + SpecularColor * specular * shadow_factor, vec3f(0.0), vec3f(1.0)), 1.0);
}
