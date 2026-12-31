// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Math/Mat44.h>

JPH_NAMESPACE_BEGIN

/// Symmetric 3x3 matrix:
/// 
/// [ a d f ]
/// [ d b e ]
/// [ f e c ]
class [[nodiscard]] SymMat33
{
public:
								SymMat33() = default;
								SymMat33(const SymMat33 &) = default;
	SymMat33 &					operator = (const SymMat33 &inM2) = default;
	JPH_INLINE explicit			SymMat33(float inA, float inB, float inC, float inD, float inE, float inF) : mElements { inA, inB, inC, inD, inE, inF } { }
	JPH_INLINE					SymMat33(Mat44Arg inM) : mElements { inM(0, 0), inM(1, 1), inM(2, 2), inM(1, 0), inM(2, 1), inM(2, 0) } { }

	JPH_INLINE explicit			operator Mat44 () const
	{

		return Mat44(Vec4(mElements[0], mElements[3], mElements[5], 0.0f),
						Vec4(mElements[3], mElements[1], mElements[4], 0.0f),
						Vec4(mElements[5], mElements[4], mElements[2], 0.0f),
						Vec4(0.0f, 0.0f, 0.0f, 1.0f));
	}

	JPH_INLINE static SymMat33	sZero()
	{
		return SymMat33 { 0, 0, 0, 0, 0, 0 };
	}

	JPH_INLINE static SymMat33	sIdentity()
	{
		return SymMat33 { 1, 1, 1, 0, 0, 0 };
	}

	/// Add two matrices
	JPH_INLINE SymMat33			operator + (const SymMat33 &inM2) const
	{
		SymMat33 result;
		for (int i = 0; i < 6; ++i)
			result.mElements[i] = mElements[i] + inM2.mElements[i];
		return result;
	}

	JPH_INLINE SymMat33			operator * (float inScalar) const
	{
		SymMat33 result;
		for (int i = 0; i < 6; ++i)
			result.mElements[i] = mElements[i] * inScalar;
		return result;
	}

	JPH_INLINE Vec3				operator * (Vec3Arg inV) const
	{
		Vec3 diagonal(Vec4::sLoadFloat4(reinterpret_cast<const Float4 *>(mElements))); // (a, b, c)
		Vec3 off_diagonal(Vec4::sLoadFloat4(reinterpret_cast<const Float4 *>(mElements + 2)).Swizzle<SWIZZLE_Y, SWIZZLE_Z, SWIZZLE_W, SWIZZLE_UNUSED>()); // (d, e, f)

		// M * v = (a, b, c) * (x, y, z) + (d, e, f) * (y, z, x) + (f, d, e) * (z, x, y)
		// The last term is equal to (d, e, f) * (x, y, z) with its components rotated
		return diagonal * inV
			+ off_diagonal * inV.Swizzle<SWIZZLE_Y, SWIZZLE_Z, SWIZZLE_X>()
			+ (off_diagonal * inV).Swizzle<SWIZZLE_Z, SWIZZLE_X, SWIZZLE_Y>();
	}

	/// Comparison
	JPH_INLINE bool				operator == (const SymMat33 &inM2) const	{ return memcmp(mElements, inM2.mElements, sizeof(mElements)) == 0; }
	JPH_INLINE bool				operator != (const SymMat33 &inM2) const	{ return !(*this == inM2); }

	/// Multiply matrix with float
	JPH_INLINE SymMat33 &		operator *= (float inV)
	{
		for (float &e : mElements)
			e *= inV;
		return *this;
	}

private:
	float						mElements[6];								///< Storage for the symmetric matrix, diagonal first: a, b, c, d, e, f
};

using SymMat33Arg = const SymMat33 &;

static_assert(std::is_trivially_default_constructible<SymMat33>() && std::is_trivially_copyable<SymMat33>(), "Is supposed to be a trivial type!");

JPH_NAMESPACE_END
