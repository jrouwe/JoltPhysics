// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include <Jolt/Physics/Constraints/PathConstraint.h>
#include <Jolt/Physics/Constraints/PathConstraintPathHermite.h>
#include <Jolt/Physics/Constraints/PathConstraintPath.h>
#include <Jolt/Core/StreamWrapper.h>
#include <Jolt/ObjectStream/ObjectStreamIn.h>
#include <Jolt/ObjectStream/ObjectStreamOut.h>
#include "Layers.h"

TEST_SUITE("PathConstraintTests")
{
	// Test a straight line using a hermite spline.
	TEST_CASE("TestPathConstraintPathHermite")
	{
		// A straight spline
		// This has e.g. for t = 0.1 a local minimum at 0.7 which breaks the Newton Raphson root finding if not doing the bisection algorithm first.
		Vec3 p1 = Vec3(1424.96313f, 468.565399f, 483.655975f);
		Vec3 t1 = Vec3(61.4222832f, 42.8926392f, -1.70530257e-13f);
		Vec3 n1 = Vec3(0, 0, 1);
		Vec3 p2 = Vec3(1445.20105f, 482.364319f, 483.655975f);
		Vec3 t2 = Vec3(20.2380009f, 13.7989082f, -5.68434189e-14f);
		Vec3 n2 = Vec3(0, 0, 1);

		// Construct path
		Ref<PathConstraintPathHermite> path = new PathConstraintPathHermite;
		path->AddPoint(p1, t1, n1);
		path->AddPoint(p2, t2, n2);

		// Test that positions before and after the line return 0 and 1
		float before_start = path->GetClosestPoint(p1 - 0.01f * t1, 0.0f);
		CHECK(before_start == 0.0f);
		float after_end = path->GetClosestPoint(p2 + 0.01f * t2, 0.0f);
		CHECK(after_end == 1.0f);

		for (int i = 0; i <= 10; ++i)
		{
			// Get point on the curve
			float fraction = 0.1f * i;
			Vec3 pos, tgt, nrm, bin;
			path->GetPointOnPath(fraction, pos, tgt, nrm, bin);

			// Let the path determine the fraction of the closest point
			float closest_fraction = path->GetClosestPoint(pos, 0.0f);

			// Validate that it is equal to what we put in
			CHECK_APPROX_EQUAL(fraction, closest_fraction, 1.0e-4f);
		}
	}

	// Test that the looping flag is preserved when saving / restoring a path
	TEST_CASE("TestPathConstraintPathSaveRestoreLooping")
	{
		for (bool looping : { false, true })
		{
			Ref<PathConstraintPathHermite> path = new PathConstraintPathHermite;
			path->AddPoint(Vec3(1, 0, 0), Vec3(0, 0, 1), Vec3(0, 1, 0));
			path->AddPoint(Vec3(0, 0, 1), Vec3(-1, 0, 0), Vec3(0, 1, 0));
			path->AddPoint(Vec3(-1, 0, 0), Vec3(0, 0, -1), Vec3(0, 1, 0));
			path->SetIsLooping(looping);

			// Binary state
			{
				stringstream data;
				StreamOutWrapper stream_out(data);
				path->SaveBinaryState(stream_out);
				StreamInWrapper stream_in(data);
				PathConstraintPath::PathResult result = PathConstraintPath::sRestoreFromBinaryState(stream_in);
				CHECK(result.IsValid());
				CHECK(result.Get()->IsLooping() == looping);
				CHECK(result.Get()->GetPathMaxFraction() == path->GetPathMaxFraction());
			}

		#ifdef JPH_OBJECT_STREAM
			// Object stream
			{
				stringstream data;
				CHECK(ObjectStreamOut::sWriteObject(data, ObjectStreamOut::EStreamType::Text, *path));
				Ref<PathConstraintPathHermite> restored;
				CHECK(ObjectStreamIn::sReadObject(data, restored));
				CHECK(restored->IsLooping() == looping);
				CHECK(restored->GetPathMaxFraction() == path->GetPathMaxFraction());
			}
		#endif // JPH_OBJECT_STREAM
		}
	}

	// Test getting a point on the path for a fraction that is out of range
	TEST_CASE("TestPathConstraintPathHermiteFractionOutOfRange")
	{
		for (bool looping : { false, true })
		{
			Ref<PathConstraintPathHermite> path = new PathConstraintPathHermite;
			path->AddPoint(Vec3(1, 0, 0), Vec3(0, 0, 1), Vec3(0, 1, 0));
			path->AddPoint(Vec3(0, 0, 1), Vec3(-1, 0, 0), Vec3(0, 1, 0));
			path->AddPoint(Vec3(-1, 0, 0), Vec3(0, 0, -1), Vec3(0, 1, 0));
			path->SetIsLooping(looping);
			float max_fraction = path->GetPathMaxFraction();

			for (float fraction = -2.0f * max_fraction; fraction <= 2.0f * max_fraction; fraction += 0.25f)
			{
				// Looping paths should wrap around, others should clamp
				float expected_fraction = looping? fraction - max_fraction * floor(fraction / max_fraction) : Clamp(fraction, 0.0f, max_fraction);

				Vec3 pos, tangent, normal, binormal;
				path->GetPointOnPath(fraction, pos, tangent, normal, binormal);
				Vec3 expected_pos, expected_tangent, expected_normal, expected_binormal;
				path->GetPointOnPath(expected_fraction, expected_pos, expected_tangent, expected_normal, expected_binormal);

				INFO("looping: ", looping, " fraction: ", fraction);
				CHECK_APPROX_EQUAL(pos, expected_pos, 1.0e-5f);
				CHECK_APPROX_EQUAL(tangent, expected_tangent, 1.0e-5f);
				CHECK_APPROX_EQUAL(normal, expected_normal, 1.0e-5f);
				CHECK_APPROX_EQUAL(binormal, expected_binormal, 1.0e-5f);
			}
		}
	}
}
