// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Geometry/Ellipse.h>
#include <Jolt/Core/FPException.h>

TEST_SUITE("EllipseTests")
{
	TEST_CASE("TestEllipseIsInside")
	{
		Ellipse e(1.0f, 2.0f);

		CHECK(e.IsInside(Float2(0.1f, 0.1f)));

		CHECK_FALSE(e.IsInside(Float2(2.0f, 0.0f)));
	}

	TEST_CASE("TestEllipseClosestPoint")
	{
		Ellipse e(1.0f, 2.0f);

		Float2 c = e.GetClosestPoint(Float2(2.0f, 0.0f));
		CHECK(c == Float2(1.0f, 0.0f));

		c = e.GetClosestPoint(Float2(-2.0f, 0.0f));
		CHECK(c == Float2(-1.0f, 0.0f));

		c = e.GetClosestPoint(Float2(0.0f, 4.0f));
		CHECK(c == Float2(0.0f, 2.0f));

		c = e.GetClosestPoint(Float2(0.0f, -4.0f));
		CHECK(c == Float2(0.0f, -2.0f));

		Ellipse e2(2.0f, 2.0f);

		c = e2.GetClosestPoint(Float2(4.0f, 4.0f));
		CHECK_APPROX_EQUAL(c, Float2(Sqrt(2.0f), Sqrt(2.0f)));
	}

	TEST_CASE("TestEllipseClosestPointFarAway")
	{
		// For a point this far away, (t + a^2)^3 in the derivative of g(t) used to overflow to infinity, the derivative became 0
		// and t became NaN, after which the Newton Raphson iteration never terminated. Check that the algorithm terminates
		// without triggering FP exceptions and returns the correct point.
		Ellipse e(1.0f, 1.0f);
		CHECK_APPROX_EQUAL(e.GetClosestPoint(Float2(1.0e13f, 0.0f)), Float2(1.0f, 0.0f));
		CHECK_APPROX_EQUAL(e.GetClosestPoint(Float2(0.0f, -1.0e13f)), Float2(0.0f, -1.0f));
		CHECK_APPROX_EQUAL(e.GetClosestPoint(Float2(-1.0e20f, 1.0e20f)), Float2(-Sqrt(0.5f), Sqrt(0.5f)));

		Ellipse e2(0.5f, 0.25f);
		CHECK_APPROX_EQUAL(e2.GetClosestPoint(Float2(1.0e13f, 0.0f)), Float2(0.5f, 0.0f));
		CHECK_APPROX_EQUAL(e2.GetClosestPoint(Float2(0.0f, 1.0e13f)), Float2(0.0f, 0.25f));

		// For a point far away the closest point is the point where the normal is parallel to the point
		Float2 p(3.0e12f, 4.0e12f);
		Float2 c = e2.GetClosestPoint(p);
		CHECK_APPROX_EQUAL(Square(c.x / 0.5f) + Square(c.y / 0.25f), 1.0f, 1.0e-5f);
		Vec3 n = Vec3(e2.GetNormal(c).x, e2.GetNormal(c).y, 0.0f).Normalized();
		CHECK_APPROX_EQUAL(n, Vec3(0.6f, 0.8f, 0.0f), 1.0e-5f);
	}

	TEST_CASE("TestEllipseClosestPointNaN")
	{
		[[maybe_unused]] FPExceptionDisableInvalid disable_invalid;

		{
			// Check that the algorithm terminates with a NaN input
			Ellipse e(1.0f, 1.0f);
			Float2 c = e.GetClosestPoint(Float2(numeric_limits<float>::quiet_NaN(), 0.0f));
			CHECK(isnan(c.x));
			CHECK(c.y == 0.0f);
		}

		{
			// Check that the algorithm terminates with a NaN input
			Ellipse e(1.0f, 1.0f);
			Float2 c = e.GetClosestPoint(Float2(0.0f, numeric_limits<float>::quiet_NaN()));
			CHECK(c.x == 0.0f);
			CHECK(isnan(c.y));
		}
	}
}
