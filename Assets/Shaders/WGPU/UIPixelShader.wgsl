@group(1) @binding(0) var Texture : texture_2d<f32>;
@group(1) @binding(1) var Sampler : sampler;

@fragment
fn main(@location(0) iColor : vec4f, @location(1) iTex : vec2f) -> @location(0) vec4f
{
	return iColor * textureSample(Texture, Sampler, iTex);
}
