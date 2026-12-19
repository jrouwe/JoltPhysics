@group(1) @binding(0) var Texture : texture_2d<f32>;
@group(1) @binding(1) var Sampler : sampler;

@fragment
fn main(@location(0) iTex : vec2f, @location(1) iColor : vec4f) -> @location(0) vec4f
{
	let t = textureSample(Texture, Sampler, iTex).x;
	if (t < 0.5)
	{
		discard;
	}

	return vec4f(iColor.xyz, t);
}
