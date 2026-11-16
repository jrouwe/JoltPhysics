// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2025 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#ifndef JPH_SHADER_OVERRIDE_MACROS

#ifdef __cplusplus
	JPH_SUPPRESS_WARNING_PUSH
	JPH_SUPPRESS_WARNINGS

	using JPH_float = float;
	using JPH_float3 = JPH::Float3;
	using JPH_float4 = JPH::Float4;
	using JPH_uint = JPH::uint32;
	using JPH_uint3 = JPH::uint32[3];
	using JPH_uint4 = JPH::uint32[4];
	using JPH_int = int;
	using JPH_int3 = int[3];
	using JPH_int4 = int[4];
	using JPH_atomic_int = int;
	using JPH_Quat = JPH::Float4;
	using JPH_Plane = JPH::Float4;
	using JPH_Mat44 = JPH::Float4[4]; // matrix, column major

	#define JPH_SHADER_CONSTANT(type, name, value)	constexpr type name = value;

	#define JPH_SHADER_CONSTANTS_BEGIN(type, name)	struct type {
	#define JPH_SHADER_CONSTANTS_MEMBER(type, name)	type c##name;
	#define JPH_SHADER_CONSTANTS_END(type)			};

	#define JPH_SHADER_BIND_BEGIN(name)
	#define JPH_SHADER_BIND_END(name)
	#define JPH_SHADER_BIND_BUFFER(type, name)
	#define JPH_SHADER_BIND_RW_BUFFER(type, name)

	JPH_SUPPRESS_WARNING_POP
#else
	#define JPH_SUPPRESS_WARNING_PUSH
	#define JPH_SUPPRESS_WARNING_POP
	#define JPH_SUPPRESS_WARNINGS

	typedef float JPH_float;
	typedef float3 JPH_float3;
	typedef float4 JPH_float4;
	typedef uint JPH_uint;
	typedef uint3 JPH_uint3;
	typedef uint4 JPH_uint4;
	typedef int JPH_int;
	typedef int3 JPH_int3;
	typedef int4 JPH_int4;
	typedef int JPH_atomic_int; // An int that can be used with JPH_AtomicAdd
	typedef float4 JPH_Quat; // xyz = imaginary part, w = real part
	typedef float4 JPH_Plane; // xyz = normal, w = constant
	typedef float4 JPH_Mat44[4]; // matrix, column major

	#define JPH_SHADER_CONSTANT(type, name, value)	static const type name = value;

	#define JPH_SHADER_CONSTANTS_BEGIN(type, name)	cbuffer name {
	#define JPH_SHADER_CONSTANTS_MEMBER(type, name)	type c##name;
	#define JPH_SHADER_CONSTANTS_END(type)			};

	#define JPH_SHADER_FUNCTION_BEGIN(return_type, name, group_size_x, group_size_y, group_size_z) \
		[numthreads(group_size_x, group_size_y, group_size_z)] \
		return_type name(
	#define JPH_SHADER_PARAM_THREAD_ID(name)		uint3 name : SV_DispatchThreadID
	#define JPH_SHADER_FUNCTION_END					)

	#define JPH_SHADER_BUFFER(type)					StructuredBuffer<type>
	#define JPH_SHADER_RW_BUFFER(type)				RWStructuredBuffer<type>

	#define JPH_SHADER_BIND_BEGIN(name)
	#define JPH_SHADER_BIND_END(name)
	#define JPH_SHADER_BIND_BUFFER(type, name)		JPH_SHADER_BUFFER(type) name;
	#define JPH_SHADER_BIND_RW_BUFFER(type, name)	JPH_SHADER_RW_BUFFER(type) name;

	#define JPH_AtomicAdd							InterlockedAdd
#endif

#ifdef JPH_SHADER_WGSL
	// WGSL (compiled through Slang) aligns vec3 and vec4 to 16 bytes in storage buffers, while HLSL structured buffers and the C++ structs are tightly packed.
	// We therefore store vector members of shader structs as individual floats and expose them through a property of the vector type.
	#define JPH_SHADER_STORE_FLOAT3(name) \
		float name##_x, name##_y, name##_z; \
		property float3 name { get { return float3(name##_x, name##_y, name##_z); } set { name##_x = newValue.x; name##_y = newValue.y; name##_z = newValue.z; } }
	#define JPH_SHADER_STORE_FLOAT4(name) \
		float name##_x, name##_y, name##_z, name##_w; \
		property float4 name { get { return float4(name##_x, name##_y, name##_z, name##_w); } set { name##_x = newValue.x; name##_y = newValue.y; name##_z = newValue.z; name##_w = newValue.w; } }

	// WGSL can only do atomic operations on atomic types
	#undef JPH_AtomicAdd
	#define JPH_atomic_int						Atomic<int>
	#define JPH_AtomicAdd(ioValue, inValue)		(ioValue).add(inValue)

	#define JPH_SHADER_STORE_JPH_float(name)		JPH_float name;
	#define JPH_SHADER_STORE_JPH_uint(name)			JPH_uint name;
	#define JPH_SHADER_STORE_JPH_int(name)			JPH_int name;
	#define JPH_SHADER_STORE_JPH_float3(name)		JPH_SHADER_STORE_FLOAT3(name)
	#define JPH_SHADER_STORE_JPH_float4(name)		JPH_SHADER_STORE_FLOAT4(name)
	#define JPH_SHADER_STORE_JPH_Quat(name)			JPH_SHADER_STORE_FLOAT4(name)
	#define JPH_SHADER_STORE_JPH_Plane(name)		JPH_SHADER_STORE_FLOAT4(name)
	#define JPH_SHADER_STORE_JPH_Mat44(name) \
		JPH_SHADER_STORE_FLOAT4(name##_c0) JPH_SHADER_STORE_FLOAT4(name##_c1) JPH_SHADER_STORE_FLOAT4(name##_c2) JPH_SHADER_STORE_FLOAT4(name##_c3) \
		property JPH_Mat44 name { get { JPH_Mat44 m = { name##_c0, name##_c1, name##_c2, name##_c3 }; return m; } set { name##_c0 = newValue[0]; name##_c1 = newValue[1]; name##_c2 = newValue[2]; name##_c3 = newValue[3]; } }

	// For the same reason, buffers of float3 are stored as buffers of floats and accessed through a wrapper.
	// Note that the buffer will be called <name>_mData in the generated WGSL.
	struct JPH_Float3Buffer
	{
		StructuredBuffer<float> mData;

		__subscript(uint inIndex) -> float3
		{
			get { uint i = 3 * inIndex; return float3(mData[i], mData[i + 1], mData[i + 2]); }
		}
	};

	struct JPH_RWFloat3Buffer
	{
		RWStructuredBuffer<float> mData;

		__subscript(uint inIndex) -> float3
		{
			get { uint i = 3 * inIndex; return float3(mData[i], mData[i + 1], mData[i + 2]); }
			[nonmutating] set { uint i = 3 * inIndex; mData[i] = newValue.x; mData[i + 1] = newValue.y; mData[i + 2] = newValue.z; }
		}
	};

	// Detect if a type is JPH_float3 so that we can select the right buffer type
	#define JPH_SHADER_SECOND_ARG(a, b, ...)		b
	#define JPH_SHADER_IS_PROBE(...)				JPH_SHADER_SECOND_ARG(__VA_ARGS__, 0)
	#define JPH_SHADER_IS_FLOAT3_JPH_float3			~, 1
	#define JPH_SHADER_IS_FLOAT3(type)				JPH_SHADER_IS_PROBE(JPH_SHADER_IS_FLOAT3_##type)
	#define JPH_SHADER_CONCAT(a, b)					JPH_SHADER_CONCAT2(a, b)
	#define JPH_SHADER_CONCAT2(a, b)				a##b

	#define JPH_SHADER_BUFFER_0(type)				StructuredBuffer<type>
	#define JPH_SHADER_BUFFER_1(type)				JPH_Float3Buffer
	#define JPH_SHADER_RW_BUFFER_0(type)			RWStructuredBuffer<type>
	#define JPH_SHADER_RW_BUFFER_1(type)			JPH_RWFloat3Buffer

	#undef JPH_SHADER_BUFFER
	#undef JPH_SHADER_RW_BUFFER
	#define JPH_SHADER_BUFFER(type)					JPH_SHADER_CONCAT(JPH_SHADER_BUFFER_, JPH_SHADER_IS_FLOAT3(type))(type)
	#define JPH_SHADER_RW_BUFFER(type)				JPH_SHADER_CONCAT(JPH_SHADER_RW_BUFFER_, JPH_SHADER_IS_FLOAT3(type))(type)
#endif

#ifdef __cplusplus
	#define JPH_SHADER_STRUCT_BEGIN(name)			struct name { JPH_OVERRIDE_NEW_DELETE
#else
	#define JPH_SHADER_STRUCT_BEGIN(name)			struct name {
#endif
#ifdef JPH_SHADER_WGSL
	#define JPH_SHADER_STRUCT_MEMBER(type, name)	JPH_SHADER_STORE_##type(m##name)
#else
	#define JPH_SHADER_STRUCT_MEMBER(type, name)	type m##name;
#endif
#define JPH_SHADER_STRUCT_END(name)					};

#define JPH_IN(type)								in type
#define JPH_OUT(type)								out type
#define JPH_IN_OUT(type)							in out type

#endif // JPH_OVERRIDE_SHADER_MACROS
