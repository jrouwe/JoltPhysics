// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Math/Float2.h>

JPH_NAMESPACE_BEGIN

// Prevent MSVC from combining the 2 divisions in GetClosestPoint into a SIMD division that triggers an invalid operation exception
JPH_PRECISE_MATH_ON_WITH_EXCEPTIONS

/// Ellipse centered around the origin
/// @see https://en.wikipedia.org/wiki/Ellipse
class Ellipse
{
public:
	JPH_OVERRIDE_NEW_DELETE

	/// Construct ellipse with radius A along the X-axis and B along the Y-axis
					Ellipse(float inA, float inB) : mA(inA), mB(inB) { JPH_ASSERT(inA > 0.0f); JPH_ASSERT(inB > 0.0f); }

	/// Check if inPoint is inside the ellipse
	bool			IsInside(const Float2 &inPoint) const
	{
		return Square(inPoint.x / mA) + Square(inPoint.y / mB) <= 1.0f;
	}

	/// Get the closest point on the ellipse to inPoint
	/// Assumes inPoint is outside the ellipse
	/// @see Rotation Joint Limits in Quaternion Space by Gino van den Bergen, section 10.1 in Game Engine Gems 3.
	Float2			GetClosestPoint(const Float2 &inPoint) const
	{
		float a_sq = Square(mA);
		float b_sq = Square(mB);

		// Equation of ellipse: f(x, y) = (x/a)^2 + (y/b)^2 - 1 = 0											[1]
		// Normal on surface: (df/dx, df/dy) = (2 x / a^2, 2 y / b^2)
		// Closest point (x', y') on ellipse to point (x, y): (x', y') + t (x / a^2, y / b^2) = (x, y)
		// <=> (x', y') = (a^2 x / (t + a^2), b^2 y / (t + b^2))
		// Requiring point to be on ellipse (substituting into [1]): g(t) = (a x / (t + a^2))^2 + (b y / (t + b^2))^2 - 1 = 0

		// Newton Raphson iteration. g(t) is convex and decreasing for t > -min(a^2, b^2), so starting at a t for which g(t) >= 0
		// the iteration approaches the root monotonically from the left. Since a |x| / (t + a^2) >= 1 for t <= a |x| - a^2 (and
		// similarly for y), t0 = max(a |x| - a^2, b |y| - b^2) is such a starting point (and since the point is outside the ellipse,
		// so is t = 0). For points far away, where the root t* is much larger than a^2 and b^2, g(t) ~ (a^2 x^2 + b^2 y^2) / t^2 - 1,
		// so t* ~ sqrt(a^2 x^2 + b^2 y^2) while t0 ~ max(a |x|, b |y|). This means that t0 is approximately within a factor sqrt(2)
		// of the root. Newton Raphson converges quadratically from there in about 5 steps. Starting at t = 0 would be much slower
		// as t only grows by a factor ~1.5 per step while it is far below the root (~70 steps for a point at 1e12).
		float t = max(0.0f, max(mA * abs(inPoint.x) - a_sq, mB * abs(inPoint.y) - b_sq));
		for (int iteration = 0;; ++iteration)
		{
			// Calculate g(t)
			float t_plus_a_sq = t + a_sq;
			float t_plus_b_sq = t + b_sq;
			float gx_sq = Square(mA * inPoint.x / t_plus_a_sq);
			float gy_sq = Square(mB * inPoint.y / t_plus_b_sq);
			float gt = gx_sq + gy_sq - 1.0f;

			// Check if g(t) it is close enough to zero. Also stop on NaN input and as a safety net when we don't converge.
			if (!(abs(gt) >= 1.0e-6f) || iteration >= 100)
				return Float2(a_sq * inPoint.x / t_plus_a_sq, b_sq * inPoint.y / t_plus_b_sq);

			// Get derivative dg/dt = g'(t) = -2 (a^2 x^2 / (t + a^2)^3 + b^2 y^2 / (t + b^2)^3)
			// = -2 (gx^2 / (t + a^2) + gy^2 / (t + b^2)), written like this to avoid overflow in (t + a^2)^3 for points far away
			float gt_accent = -2.0f * (gx_sq / t_plus_a_sq + gy_sq / t_plus_b_sq);

			// Calculate t for next iteration: tn+1 = tn - g(t) / g'(t)
			t -= gt / gt_accent;
		}
	}

	/// Get normal at point inPoint (non-normalized vector)
	Float2			GetNormal(const Float2 &inPoint) const
	{
		// Calculated by [d/dx f(x, y), d/dy f(x, y)], where f(x, y) is the ellipse equation from above
		return Float2(inPoint.x / Square(mA), inPoint.y / Square(mB));
	}

private:
	float			mA;				///< Radius along X-axis
	float			mB;				///< Radius along Y-axis
};

JPH_PRECISE_MATH_OFF

JPH_NAMESPACE_END
