// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include "LoggingContactListener.h"
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCylinderShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/MutableCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/TriangleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/PlaneShape.h>
#include <Jolt/Physics/Collision/Shape/ScaleHelpers.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/CollidePointResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionDispatch.h>
#include <Jolt/Physics/Collision/CollideSoftBodyVertexIterator.h>
#include <Jolt/Physics/SoftBody/SoftBodyVertex.h>
#include <Jolt/Core/StreamWrapper.h>
#include <Jolt/Physics/Collision/ShapeCast.h>

TEST_SUITE("ShapeTests")
{
	// Test convex hull shape
	TEST_CASE("TestConvexHullShape")
	{
		const float cDensity = 1.5f;

		// Create convex hull shape of a box
		Array<Vec3> box;
		box.push_back(Vec3(5, 6, 7));
		box.push_back(Vec3(5, 6, 14));
		box.push_back(Vec3(5, 12, 7));
		box.push_back(Vec3(5, 12, 14));
		box.push_back(Vec3(10, 6, 7));
		box.push_back(Vec3(10, 6, 14));
		box.push_back(Vec3(10, 12, 7));
		box.push_back(Vec3(10, 12, 14));
		ConvexHullShapeSettings settings(box);
		settings.SetDensity(cDensity);
		RefConst<Shape> shape = settings.Create().Get();

		// Validate calculated center of mass
		Vec3 com = shape->GetCenterOfMass();
		CHECK_APPROX_EQUAL(Vec3(7.5f, 9.0f, 10.5f), com, 1.0e-5f);

		// Calculate reference value of mass and inertia of a box
		MassProperties reference;
		reference.SetMassAndInertiaOfSolidBox(Vec3(5, 6, 7), cDensity);

		// Mass is easy to calculate, double check if SetMassAndInertiaOfSolidBox calculated it correctly
		CHECK_APPROX_EQUAL(5.0f * 6.0f * 7.0f * cDensity, reference.mMass, 1.0e-6f);

		// Get calculated inertia tensor
		MassProperties m = shape->GetMassProperties();
		CHECK_APPROX_EQUAL(reference.mMass, m.mMass, 1.0e-6f);
		CHECK_APPROX_EQUAL(reference.mInertia, m.mInertia, 1.0e-4f);

		// Check inner radius
		CHECK_APPROX_EQUAL(shape->GetInnerRadius(), 2.5f);
	}

	// Test that the supporting face of a convex hull contains the vertex that sticks out the most in the direction of the face
	TEST_CASE("TestConvexHullShapeSupportingFace")
	{
		UnitTestRandom random;
		uniform_real_distribution<float> coordinate(-1.0f, 1.0f);

		for (int hull = 0; hull < 10; ++hull)
		{
			// Hulls of random point clouds have sharp edges next to small faces
			Array<Vec3> points;
			for (int i = 0; i < 40; ++i)
				points.push_back(Vec3(0.15f * coordinate(random), 0.05f * coordinate(random), 0.075f * coordinate(random)));
			ConvexHullShapeSettings shape_settings(points);
			shape_settings.mHullTolerance = 1.0e-5f; // Hull should closely match the points, otherwise we can't use the original points to check the supporting face
			RefConst<ConvexHullShape> shape = StaticCast<ConvexHullShape>(shape_settings.Create().Get());
			Vec3 center = shape->GetCenterOfMass();

			for (int i = 0; i < 100; ++i)
			{
				Vec3 direction = Vec3(coordinate(random), coordinate(random), coordinate(random)).NormalizedOr(Vec3::sAxisY());
				Shape::SupportingFace face;
				shape->GetSupportingFace(SubShapeID(), direction, Vec3::sOne(), Mat44::sIdentity(), face);

				// The face should reach as far as the hull does
				float hull_max = -FLT_MAX;
				for (Vec3 v : points)
					hull_max = max(hull_max, -(v - center).Dot(direction));
				float face_max = -FLT_MAX;
				for (Vec3 v : face)
					face_max = max(face_max, -v.Dot(direction));
				CHECK_APPROX_EQUAL(face_max, hull_max, 1.0e-4f);
			}
		}
	}

	// Test inertia calculations for a capsule vs that of a convex hull of a capsule
	TEST_CASE("TestCapsuleVsConvexHullInertia")
	{
		const float half_height = 5.0f;
		const float radius = 3.0f;

		// Create a capsule
		CapsuleShape capsule(half_height, radius);
		capsule.SetDensity(7.0f);
		capsule.SetEmbedded();
		MassProperties mp_capsule = capsule.GetMassProperties();

		// Verify mass
		float mass_cylinder = 2.0f * half_height * JPH_PI * Square(radius) * capsule.GetDensity();
		float mass_sphere = 4.0f / 3.0f * JPH_PI * Cubed(radius) * capsule.GetDensity();
		CHECK_APPROX_EQUAL(mp_capsule.mMass, mass_cylinder + mass_sphere);

		// Extract support points
		ConvexShape::SupportBuffer buffer;
		const ConvexShape::Support *support = capsule.GetSupportFunction(ConvexShape::ESupportMode::IncludeConvexRadius, buffer, Vec3::sOne());
		Array<Vec3> capsule_points;
		capsule_points.reserve(Vec3::sUnitSphere.size());
		for (const Vec3 &v : Vec3::sUnitSphere)
			capsule_points.push_back(support->GetSupport(v));

		// Create a convex hull using the support points
		ConvexHullShapeSettings capsule_hull(capsule_points);
		capsule_hull.SetDensity(capsule.GetDensity());
		RefConst<Shape> capsule_hull_shape = capsule_hull.Create().Get();
		MassProperties mp_capsule_hull = capsule_hull_shape->GetMassProperties();

		// Check that the mass and inertia of the convex hull match that of the capsule (within certain tolerance since the convex hull is an approximation)
		float mass_error = (mp_capsule_hull.mMass - mp_capsule.mMass) / mp_capsule.mMass;
		CHECK(mass_error > -0.05f);
		CHECK(mass_error < 0.0f); // Mass is smaller since the convex hull is smaller
		for (int i = 0; i < 3; ++i)
			for (int j = 0; j < 3; ++j)
			{
				if (i == j)
				{
					float inertia_error = (mp_capsule_hull.mInertia(i, j) - mp_capsule.mInertia(i, j)) / mp_capsule.mInertia(i, j);
					CHECK(inertia_error > -0.05f);
					CHECK(inertia_error < 0.0f); // Inertia is smaller since the convex hull is smaller
				}
				else
				{
					CHECK(mp_capsule.mInertia(i, j) == 0.0f);
					float scaled_inertia = mp_capsule_hull.mInertia(i, j) / mp_capsule_hull.mMass;
					CHECK_APPROX_EQUAL(scaled_inertia, 0.0f, 1.0e-3f);
				}
			}
	}

	// Test IsValidScale function
	TEST_CASE("TestIsValidScale")
	{
		constexpr float cMinScaleToleranceSq = Square(1.0e-6f * ScaleHelpers::cMinScale);

		// Test simple shapes
		Ref<Shape> sphere = new SphereShape(2.0f);
		CHECK(!sphere->IsValidScale(Vec3::sZero()));
		CHECK(sphere->IsValidScale(Vec3(2, 2, 2)));
		CHECK(sphere->IsValidScale(Vec3(-1, 1, -1)));
		CHECK(!sphere->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!sphere->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!sphere->IsValidScale(Vec3(1, 1, 2)));
		CHECK(sphere->MakeScaleValid(Vec3::sZero()).IsClose(Vec3::sReplicate(ScaleHelpers::cMinScale), cMinScaleToleranceSq)); // Averaging can cause a slight error
		CHECK(sphere->MakeScaleValid(Vec3(-2, 3, 4)) == Vec3(-3, 3, 3));

		Ref<Shape> capsule = new CapsuleShape(2.0f, 0.5f);
		CHECK(!capsule->IsValidScale(Vec3::sZero()));
		CHECK(!capsule->IsValidScale(Vec3(0, 1, 0)));
		CHECK(!capsule->IsValidScale(Vec3(1, 0, 1)));
		CHECK(capsule->IsValidScale(Vec3(2, 2, 2)));
		CHECK(capsule->IsValidScale(Vec3(-1, 1, -1)));
		CHECK(!capsule->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!capsule->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!capsule->IsValidScale(Vec3(1, 1, 2)));
		CHECK(capsule->MakeScaleValid(Vec3::sZero()).IsClose(Vec3::sReplicate(ScaleHelpers::cMinScale), cMinScaleToleranceSq));
		CHECK(capsule->MakeScaleValid(Vec3(-2, 3, 4)) == Vec3(-3, 3, 3));

		Ref<Shape> tapered_capsule = TaperedCapsuleShapeSettings(2.0f, 0.5f, 0.7f).Create().Get();
		CHECK(!tapered_capsule->IsValidScale(Vec3::sZero()));
		CHECK(tapered_capsule->IsValidScale(Vec3(2, 2, 2)));
		CHECK(tapered_capsule->IsValidScale(Vec3(-1, 1, -1)));
		CHECK(!tapered_capsule->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!tapered_capsule->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!tapered_capsule->IsValidScale(Vec3(1, 1, 2)));
		CHECK(tapered_capsule->MakeScaleValid(Vec3::sZero()).IsClose(Vec3::sReplicate(ScaleHelpers::cMinScale), cMinScaleToleranceSq));
		CHECK(tapered_capsule->MakeScaleValid(Vec3(2, -3, 4)) == Vec3(3, -3, 3));

		Ref<Shape> cylinder = new CylinderShape(0.5f, 2.0f);
		CHECK(!cylinder->IsValidScale(Vec3::sZero()));
		CHECK(!cylinder->IsValidScale(Vec3(0, 1, 0)));
		CHECK(!cylinder->IsValidScale(Vec3(1, 0, 1)));
		CHECK(cylinder->IsValidScale(Vec3(2, 2, 2)));
		CHECK(cylinder->IsValidScale(Vec3(-1, 1, -1)));
		CHECK(!cylinder->IsValidScale(Vec3(2, 1, 1)));
		CHECK(cylinder->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!cylinder->IsValidScale(Vec3(1, 1, 2)));
		CHECK(cylinder->MakeScaleValid(Vec3::sZero()).IsClose(Vec3::sReplicate(ScaleHelpers::cMinScale), cMinScaleToleranceSq));
		CHECK(cylinder->MakeScaleValid(Vec3(-1.0e-10f, 1, 1.0e-10f)) == Vec3(-ScaleHelpers::cMinScale, 1, ScaleHelpers::cMinScale));
		CHECK(cylinder->MakeScaleValid(Vec3(2, 5, -4)) == Vec3(3, 5, -3));

		Ref<Shape> tapered_cylinder = TaperedCylinderShapeSettings(0.5f, 2.0f, 3.0f).Create().Get();
		CHECK(!tapered_cylinder->IsValidScale(Vec3::sZero()));
		CHECK(!tapered_cylinder->IsValidScale(Vec3(0, 1, 0)));
		CHECK(!tapered_cylinder->IsValidScale(Vec3(1, 0, 1)));
		CHECK(tapered_cylinder->IsValidScale(Vec3(2, 2, 2)));
		CHECK(tapered_cylinder->IsValidScale(Vec3(-1, 1, -1)));
		CHECK(!tapered_cylinder->IsValidScale(Vec3(2, 1, 1)));
		CHECK(tapered_cylinder->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!tapered_cylinder->IsValidScale(Vec3(1, 1, 2)));
		CHECK(tapered_cylinder->MakeScaleValid(Vec3::sZero()).IsClose(Vec3::sReplicate(ScaleHelpers::cMinScale), cMinScaleToleranceSq));
		CHECK(tapered_cylinder->MakeScaleValid(Vec3(-1.0e-10f, 1, 1.0e-10f)) == Vec3(-ScaleHelpers::cMinScale, 1, ScaleHelpers::cMinScale));
		CHECK(tapered_cylinder->MakeScaleValid(Vec3(2, 5, -4)) == Vec3(3, 5, -3));

		Ref<Shape> triangle = new TriangleShape(Vec3(1, 2, 3), Vec3(4, 5, 6), Vec3(7, 8, 9));
		CHECK(!triangle->IsValidScale(Vec3::sZero()));
		CHECK(!triangle->IsValidScale(Vec3::sAxisX()));
		CHECK(!triangle->IsValidScale(Vec3::sAxisY()));
		CHECK(!triangle->IsValidScale(Vec3::sAxisZ()));
		CHECK(triangle->IsValidScale(Vec3(2, 2, 2)));
		CHECK(triangle->IsValidScale(Vec3(-1, 1, -1)));
		CHECK(triangle->IsValidScale(Vec3(2, 1, 1)));
		CHECK(triangle->IsValidScale(Vec3(1, 2, 1)));
		CHECK(triangle->IsValidScale(Vec3(1, 1, 2)));
		CHECK(triangle->MakeScaleValid(Vec3::sZero()).IsClose(Vec3::sReplicate(ScaleHelpers::cMinScale), cMinScaleToleranceSq));
		CHECK(triangle->MakeScaleValid(Vec3(2, 5, -4)) == Vec3(2, 5, -4));

		Ref<Shape> triangle2 = new TriangleShape(Vec3(1, 2, 3), Vec3(4, 5, 6), Vec3(7, 8, 9), 0.01f); // With convex radius
		CHECK(!triangle2->IsValidScale(Vec3::sZero()));
		CHECK(!triangle2->IsValidScale(Vec3::sAxisX()));
		CHECK(!triangle2->IsValidScale(Vec3::sAxisY()));
		CHECK(!triangle2->IsValidScale(Vec3::sAxisZ()));
		CHECK(triangle2->IsValidScale(Vec3(2, 2, 2)));
		CHECK(triangle2->IsValidScale(Vec3(-1, 1, -1)));
		CHECK(!triangle2->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!triangle2->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!triangle2->IsValidScale(Vec3(1, 1, 2)));
		CHECK(triangle2->MakeScaleValid(Vec3::sZero()).IsClose(Vec3::sReplicate(ScaleHelpers::cMinScale), cMinScaleToleranceSq));
		CHECK(triangle2->MakeScaleValid(Vec3(2, 6, -4)) == Vec3(4, 4, -4));

		Ref<Shape> scaled = new ScaledShape(sphere, Vec3(1, 2, 1));
		CHECK(!scaled->IsValidScale(Vec3::sZero()));
		CHECK(!scaled->IsValidScale(Vec3(1, 1, 1)));
		CHECK(scaled->IsValidScale(Vec3(1, 0.5f, 1)));
		CHECK(scaled->IsValidScale(Vec3(-1, 0.5f, 1)));
		CHECK(!scaled->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!scaled->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!scaled->IsValidScale(Vec3(1, 1, 2)));
		CHECK(scaled->MakeScaleValid(Vec3(3, 3, 3)) == Vec3(4, 2, 4));
		CHECK(scaled->MakeScaleValid(Vec3(4, 2, 4)) == Vec3(4, 2, 4));

		Ref<Shape> scaled2 = new ScaledShape(scaled, Vec3(1, 0.5f, 1));
		CHECK(!scaled2->IsValidScale(Vec3::sZero()));
		CHECK(scaled2->IsValidScale(Vec3(2, 2, 2)));
		CHECK(scaled2->IsValidScale(Vec3(-1, 1, -1)));
		CHECK(!scaled2->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!scaled2->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!scaled2->IsValidScale(Vec3(1, 1, 2)));
		CHECK(scaled2->MakeScaleValid(Vec3(3, 3, 3)) == Vec3(3, 3, 3));
		CHECK(scaled2->MakeScaleValid(Vec3(5, 2, 5)) == Vec3(4, 4, 4));

		// Test a compound with shapes that can only be scaled uniformly
		StaticCompoundShapeSettings compound_settings;
		compound_settings.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisX(), 0.1f * JPH_PI), sphere);
		compound_settings.AddShape(Vec3(4, 5, 6), Quat::sRotation(Vec3::sAxisY(), 0.1f * JPH_PI), capsule);
		Ref<Shape> compound = compound_settings.Create().Get();
		CHECK(!compound->IsValidScale(Vec3::sZero()));
		CHECK(compound->IsValidScale(Vec3(1, 1, 1)));
		CHECK(compound->IsValidScale(Vec3(2, 2, 2)));
		CHECK(!compound->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!compound->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!compound->IsValidScale(Vec3(1, 1, 2)));

		// Test compound containing a triangle shape that can be scaled in any way
		StaticCompoundShapeSettings compound_settings2;
		compound_settings2.AddShape(Vec3(1, 2, 3), Quat::sIdentity(), triangle);
		compound_settings2.AddShape(Vec3(4, 5, 6), Quat::sIdentity(), new ScaledShape(triangle, Vec3(10, 11, 12)));
		Ref<Shape> compound2 = compound_settings2.Create().Get();
		CHECK(!compound2->IsValidScale(Vec3::sZero()));
		CHECK(compound2->IsValidScale(Vec3(1, 1, 1)));
		CHECK(compound2->IsValidScale(Vec3(2, 2, 2)));
		CHECK(compound2->IsValidScale(Vec3(2, 1, 1)));
		CHECK(compound2->IsValidScale(Vec3(1, 2, 1)));
		CHECK(compound2->IsValidScale(Vec3(1, 1, 2)));

		// Test rotations inside the compound of 90 degrees
		StaticCompoundShapeSettings compound_settings3;
		compound_settings3.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), -0.5f * JPH_PI), triangle);
		compound_settings3.AddShape(Vec3(4, 5, 6), Quat::sRotation(Vec3::sAxisZ(), 0.5f * JPH_PI), new ScaledShape(triangle, Vec3(10, 11, 12)));
		Ref<Shape> compound3 = compound_settings3.Create().Get();
		CHECK(!compound3->IsValidScale(Vec3::sZero()));
		CHECK(compound3->IsValidScale(Vec3(1, 1, 1)));
		CHECK(compound3->IsValidScale(Vec3(2, 2, 2)));
		CHECK(compound3->IsValidScale(Vec3(2, 1, 1)));
		CHECK(compound3->IsValidScale(Vec3(1, 2, 1)));
		CHECK(compound3->IsValidScale(Vec3(1, 1, 2)));

		// Test non-90 degree rotations, this would cause shearing so is not allowed (we can't express that by passing a diagonal scale vector)
		StaticCompoundShapeSettings compound_settings4;
		compound_settings4.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), 0.25f * JPH_PI), triangle);
		compound_settings4.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), -0.25f * JPH_PI), triangle);
		Ref<Shape> compound4 = compound_settings4.Create().Get();
		CHECK(!compound4->IsValidScale(Vec3::sZero()));
		CHECK(compound4->IsValidScale(Vec3(1, 1, 1)));
		CHECK(compound4->IsValidScale(Vec3(2, 2, 2)));
		CHECK(!compound4->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!compound4->IsValidScale(Vec3(1, 2, 1)));
		CHECK(compound4->IsValidScale(Vec3(1, 1, 2))); // We're rotation around Z, so non-uniform in the Z direction is ok

		// Test a mutable compound with shapes that can only be scaled uniformly
		MutableCompoundShapeSettings mutable_compound_settings;
		mutable_compound_settings.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisX(), 0.1f * JPH_PI), sphere);
		mutable_compound_settings.AddShape(Vec3(4, 5, 6), Quat::sRotation(Vec3::sAxisY(), 0.1f * JPH_PI), capsule);
		Ref<Shape> mutable_compound = mutable_compound_settings.Create().Get();
		CHECK(!mutable_compound->IsValidScale(Vec3::sZero()));
		CHECK(mutable_compound->IsValidScale(Vec3(1, 1, 1)));
		CHECK(mutable_compound->IsValidScale(Vec3(2, 2, 2)));
		CHECK(!mutable_compound->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!mutable_compound->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!mutable_compound->IsValidScale(Vec3(1, 1, 2)));

		// Test mutable compound containing a triangle shape that can be scaled in any way
		MutableCompoundShapeSettings mutable_compound_settings2;
		mutable_compound_settings2.AddShape(Vec3(1, 2, 3), Quat::sIdentity(), triangle);
		mutable_compound_settings2.AddShape(Vec3(4, 5, 6), Quat::sIdentity(), new ScaledShape(triangle, Vec3(10, 11, 12)));
		Ref<Shape> mutable_compound2 = mutable_compound_settings2.Create().Get();
		CHECK(!mutable_compound2->IsValidScale(Vec3::sZero()));
		CHECK(mutable_compound2->IsValidScale(Vec3(1, 1, 1)));
		CHECK(mutable_compound2->IsValidScale(Vec3(2, 2, 2)));
		CHECK(mutable_compound2->IsValidScale(Vec3(2, 1, 1)));
		CHECK(mutable_compound2->IsValidScale(Vec3(1, 2, 1)));
		CHECK(mutable_compound2->IsValidScale(Vec3(1, 1, 2)));

		// Test rotations inside the mutable compound of 90 degrees
		MutableCompoundShapeSettings mutable_compound_settings3;
		mutable_compound_settings3.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), -0.5f * JPH_PI), triangle);
		mutable_compound_settings3.AddShape(Vec3(4, 5, 6), Quat::sRotation(Vec3::sAxisZ(), 0.5f * JPH_PI), new ScaledShape(triangle, Vec3(10, 11, 12)));
		Ref<Shape> mutable_compound3 = mutable_compound_settings3.Create().Get();
		CHECK(!mutable_compound3->IsValidScale(Vec3::sZero()));
		CHECK(mutable_compound3->IsValidScale(Vec3(1, 1, 1)));
		CHECK(mutable_compound3->IsValidScale(Vec3(2, 2, 2)));
		CHECK(mutable_compound3->IsValidScale(Vec3(2, 1, 1)));
		CHECK(mutable_compound3->IsValidScale(Vec3(1, 2, 1)));
		CHECK(mutable_compound3->IsValidScale(Vec3(1, 1, 2)));

		// Test non-90 degree rotations, this would cause shearing so is not allowed (we can't express that by passing a diagonal scale vector)
		MutableCompoundShapeSettings mutable_compound_settings4;
		mutable_compound_settings4.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), 0.25f * JPH_PI), triangle);
		mutable_compound_settings4.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), -0.25f * JPH_PI), triangle);
		Ref<Shape> mutable_compound4 = mutable_compound_settings4.Create().Get();
		CHECK(!mutable_compound4->IsValidScale(Vec3::sZero()));
		CHECK(mutable_compound4->IsValidScale(Vec3(1, 1, 1)));
		CHECK(mutable_compound4->IsValidScale(Vec3(2, 2, 2)));
		CHECK(!mutable_compound4->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!mutable_compound4->IsValidScale(Vec3(1, 2, 1)));
		CHECK(mutable_compound4->IsValidScale(Vec3(1, 1, 2))); // We're rotation around Z, so non-uniform in the Z direction is ok

		// Test a cylinder rotated by 90 degrees around Z rotating Y to X, meaning that Y and Z should be scaled uniformly
		MutableCompoundShapeSettings mutable_compound_settings5;
		mutable_compound_settings5.AddShape(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), -0.5f * JPH_PI), new CylinderShape(1.0f, 0.5f));
		Ref<Shape> mutable_compound5 = mutable_compound_settings5.Create().Get();
		CHECK(mutable_compound5->IsValidScale(Vec3::sReplicate(2)));
		CHECK(mutable_compound5->IsValidScale(Vec3(1, 2, 2)));
		CHECK(mutable_compound5->IsValidScale(Vec3(1, 2, -2)));
		CHECK(!mutable_compound5->IsValidScale(Vec3(2, 1, 2)));
		CHECK(!mutable_compound5->IsValidScale(Vec3(2, 2, 1)));
		CHECK(mutable_compound5->MakeScaleValid(Vec3::sReplicate(2)).IsClose(Vec3::sReplicate(2)));
		CHECK(mutable_compound5->MakeScaleValid(Vec3::sReplicate(-2)).IsClose(Vec3::sReplicate(-2)));
		CHECK(mutable_compound5->MakeScaleValid(Vec3(1, 2, 2)).IsClose(Vec3(1, 2, 2)));
		CHECK(mutable_compound5->MakeScaleValid(Vec3(1, 2, -2)).IsClose(Vec3(1, 2, -2)));
		CHECK(mutable_compound5->MakeScaleValid(Vec3(2, 1, 2)).IsClose(Vec3::sReplicate(5.0f / 3.0f))); // Not the best solution, but we don't have logic to average over YZ only
		CHECK(mutable_compound5->MakeScaleValid(Vec3(2, 2, 1)).IsClose(Vec3::sReplicate(5.0f / 3.0f))); // Not the best solution, but we don't have logic to average over YZ only

		// Test a rotated translated shape that can only be scaled uniformly
		RotatedTranslatedShapeSettings rt_settings(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisX(), 0.1f * JPH_PI), sphere);
		Ref<Shape> rt_shape = rt_settings.Create().Get();
		CHECK(!rt_shape->IsValidScale(Vec3::sZero()));
		CHECK(rt_shape->IsValidScale(Vec3(1, 1, 1)));
		CHECK(rt_shape->IsValidScale(Vec3(2, 2, 2)));
		CHECK(!rt_shape->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!rt_shape->IsValidScale(Vec3(1, 2, 1)));
		CHECK(!rt_shape->IsValidScale(Vec3(1, 1, 2)));

		// Test rotated translated shape containing a triangle shape that can be scaled in any way
		RotatedTranslatedShapeSettings rt_settings2(Vec3(4, 5, 6), Quat::sIdentity(), new ScaledShape(triangle, Vec3(10, 11, 12)));
		Ref<Shape> rt_shape2 = rt_settings2.Create().Get();
		CHECK(!rt_shape2->IsValidScale(Vec3::sZero()));
		CHECK(rt_shape2->IsValidScale(Vec3(1, 1, 1)));
		CHECK(rt_shape2->IsValidScale(Vec3(2, 2, 2)));
		CHECK(rt_shape2->IsValidScale(Vec3(2, 1, 1)));
		CHECK(rt_shape2->IsValidScale(Vec3(1, 2, 1)));
		CHECK(rt_shape2->IsValidScale(Vec3(1, 1, 2)));

		// Test rotations inside the rotated translated of 90 degrees
		RotatedTranslatedShapeSettings rt_settings3(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), -0.5f * JPH_PI), triangle);
		Ref<Shape> rt_shape3 = rt_settings3.Create().Get();
		CHECK(!rt_shape3->IsValidScale(Vec3::sZero()));
		CHECK(rt_shape3->IsValidScale(Vec3(1, 1, 1)));
		CHECK(rt_shape3->IsValidScale(Vec3(2, 2, 2)));
		CHECK(rt_shape3->IsValidScale(Vec3(2, 1, 1)));
		CHECK(rt_shape3->IsValidScale(Vec3(1, 2, 1)));
		CHECK(rt_shape3->IsValidScale(Vec3(1, 1, 2)));

		// Test non-90 degree rotations, this would cause shearing so is not allowed (we can't express that by passing a diagonal scale vector)
		RotatedTranslatedShapeSettings rt_settings4(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), 0.25f * JPH_PI), triangle);
		Ref<Shape> rt_shape4 = rt_settings4.Create().Get();
		CHECK(!rt_shape4->IsValidScale(Vec3::sZero()));
		CHECK(rt_shape4->IsValidScale(Vec3(1, 1, 1)));
		CHECK(rt_shape4->IsValidScale(Vec3(2, 2, 2)));
		CHECK(!rt_shape4->IsValidScale(Vec3(2, 1, 1)));
		CHECK(!rt_shape4->IsValidScale(Vec3(1, 2, 1)));
		CHECK(rt_shape4->IsValidScale(Vec3(1, 1, 2))); // We're rotation around Z, so non-uniform in the Z direction is ok

		// Test a cylinder rotated by 90 degrees around Z rotating Y to X, meaning that Y and Z should be scaled uniformly
		RotatedTranslatedShapeSettings rt_settings5(Vec3(1, 2, 3), Quat::sRotation(Vec3::sAxisZ(), -0.5f * JPH_PI), new CylinderShape(1.0f, 0.5f));
		Ref<Shape> rt_shape5 = rt_settings5.Create().Get();
		CHECK(rt_shape5->IsValidScale(Vec3::sReplicate(2)));
		CHECK(rt_shape5->IsValidScale(Vec3(1, 2, 2)));
		CHECK(rt_shape5->IsValidScale(Vec3(1, 2, -2)));
		CHECK(!rt_shape5->IsValidScale(Vec3(2, 1, 2)));
		CHECK(!rt_shape5->IsValidScale(Vec3(2, 2, 1)));
		CHECK(rt_shape5->MakeScaleValid(Vec3::sReplicate(2)).IsClose(Vec3::sReplicate(2)));
		CHECK(rt_shape5->MakeScaleValid(Vec3::sReplicate(-2)).IsClose(Vec3::sReplicate(-2)));
		CHECK(rt_shape5->MakeScaleValid(Vec3(1, 2, 2)).IsClose(Vec3(1, 2, 2)));
		CHECK(rt_shape5->MakeScaleValid(Vec3(1, 2, -2)).IsClose(Vec3(1, 2, -2)));
		CHECK(rt_shape5->MakeScaleValid(Vec3(2, 1, 2)).IsClose(Vec3(2, 1.5f, 1.5f))); // YZ will be averaged here
		CHECK(rt_shape5->MakeScaleValid(Vec3(2, 2, 1)).IsClose(Vec3(2, 1.5f, 1.5f))); // YZ will be averaged here
	}

	// Test embedded shape
	TEST_CASE("TestEmbeddedShape")
	{
		{
			// Test shape constructed on stack, where shape construction succeeds
			ConvexHullShapeSettings settings;
			settings.mPoints.push_back(Vec3(0, 0, 0));
			settings.mPoints.push_back(Vec3(1, 0, 0));
			settings.mPoints.push_back(Vec3(0, 1, 0));
			settings.mPoints.push_back(Vec3(0, 0, 1));
			Shape::ShapeResult result;
			ConvexHullShape shape(settings, result);
			shape.SetEmbedded();
			CHECK(result.IsValid());
			result.Clear(); // Release the reference from the result

			// Test CollidePoint for this shape
			AllHitCollisionCollector<CollidePointCollector> collector;
			shape.CollidePoint(Vec3::sReplicate(-0.1f) - shape.GetCenterOfMass(), SubShapeIDCreator(), collector);
			CHECK(collector.mHits.empty());
			shape.CollidePoint(Vec3::sReplicate(0.1f) - shape.GetCenterOfMass(), SubShapeIDCreator(), collector);
			CHECK(collector.mHits.size() == 1);
		}

		{
			// Test shape constructed on stack, where shape construction fails
			ConvexHullShapeSettings settings;
			Shape::ShapeResult result;
			ConvexHullShape shape(settings, result);
			shape.SetEmbedded();
			CHECK(!result.IsValid());
		}
	}

	// Test re-creating shape using the same settings object
	TEST_CASE("TestClearCachedResult")
	{
		// Create a sphere and check radius
		SphereShapeSettings sphere_settings(1.0f);
		RefConst<SphereShape> sphere1 = StaticCast<SphereShape>(sphere_settings.Create().Get());
		CHECK(sphere1->GetRadius() == 1.0f);

		// Modify radius and check that creating the shape again returns the cached result
		sphere_settings.mRadius = 2.0f;
		RefConst<SphereShape> sphere2 = StaticCast<SphereShape>(sphere_settings.Create().Get());
		CHECK(sphere2 == sphere1);

		sphere_settings.ClearCachedResult();
		RefConst<SphereShape> sphere3 = StaticCast<SphereShape>(sphere_settings.Create().Get());
		CHECK(sphere3->GetRadius() == 2.0f);
	}

	// Test submerged volume calculation
	TEST_CASE("TestGetSubmergedVolume")
	{
		Ref<BoxShape> box = new BoxShape(Vec3(1, 2, 3));
		Vec3 scale(2, -3, 4);
		Mat44 translation = Mat44::sTranslation(Vec3(0, 6, 0)); // Translate so we're on the y = 0 plane

		// Plane pointing positive Y
		// Entirely above the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, -0.001f, 0), Vec3::sAxisY()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 0.0f);
		}

		// Entirely below the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 12.001f, 0), Vec3::sAxisY()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 6, 0));
		}

		// Halfway through
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 6.0f, 0), Vec3::sAxisY()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 6.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 3, 0));
		}

		// Plane pointing negative Y
		// Entirely above the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(-4, 12.001f, 0), -Vec3::sAxisY()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 0.0f);
		}

		// Entirely below the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, -0.001f, 0), -Vec3::sAxisY()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 6, 0));
		}

		// Halfway through
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 6.0f, 0), -Vec3::sAxisY()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 6.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 9, 0));
		}

		// Plane pointing positive X
		// Entirely above the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(-2.001f, 0, 0), Vec3::sAxisX()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 0.0f);
		}

		// Entirely below the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(2.001f, 0, 0), Vec3::sAxisX()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 6, 0));
		}

		// Halfway through
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 0, 0), Vec3::sAxisX()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 2.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(-1, 6, 0));
		}

		// Plane pointing negative X
		// Entirely above the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(2.001f, 0, 0), -Vec3::sAxisX()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 0.0f);
		}

		// Entirely below the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(-2.001f, 0, 0), -Vec3::sAxisX()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 6, 0));
		}

		// Halfway through
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 0, 0), -Vec3::sAxisX()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 2.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(1, 6, 0));
		}

		// Plane pointing positive Z
		// Entirely above the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 0, -12.001f), Vec3::sAxisZ()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 0.0f);
		}

		// Entirely below the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 0, 12.001f), Vec3::sAxisZ()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 6, 0));
		}

		// Halfway through
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 0, 0), Vec3::sAxisZ()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 12.0f * 12.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 6, -6));
		}

		// Plane pointing negative Z
		// Entirely above the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 0, 12.001f), -Vec3::sAxisZ()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 0.0f);
		}

		// Entirely below the plane
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 0, -12.001f), -Vec3::sAxisZ()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 6, 0));
		}

		// Halfway through
		{
			float total_volume, submerged_volume;
			Vec3 center_of_buoyancy;
			box->GetSubmergedVolume(translation, scale, Plane::sFromPointAndNormal(Vec3(0, 0, 0), -Vec3::sAxisZ()), total_volume, submerged_volume, center_of_buoyancy JPH_IF_DEBUG_RENDERER(, RVec3::sZero()));
			CHECK_APPROX_EQUAL(total_volume, 4.0f * 12.0f * 24.0f);
			CHECK_APPROX_EQUAL(submerged_volume, 4.0f * 12.0f * 12.0f);
			CHECK_APPROX_EQUAL(center_of_buoyancy, Vec3(0, 6, 6));
		}
	}

	// Test setting user data on shapes
	TEST_CASE("TestShapeUserData")
	{
		const float cRadius = 2.0f;

		// Create a sphere with user data
		SphereShapeSettings sphere_settings(cRadius);
		sphere_settings.mUserData = 0x1234567887654321;
		Ref<Shape> sphere = sphere_settings.Create().Get();
		CHECK(sphere->GetUserData() == 0x1234567887654321);

		// Change the user data
		sphere->SetUserData(0x5678123443218765);
		CHECK(sphere->GetUserData() == 0x5678123443218765);

		stringstream data;

		// Write sphere to a binary stream
		{
			StreamOutWrapper stream_out(data);
			sphere->SaveBinaryState(stream_out);
		}

		// Destroy the sphere
		sphere = nullptr;

		// Read sphere from binary stream
		{
			StreamInWrapper stream_in(data);
			sphere = Shape::sRestoreFromBinaryState(stream_in).Get();
		}

		// Check that the sphere and its user data was preserved
		CHECK(sphere->GetType() == EShapeType::Convex);
		CHECK(sphere->GetSubType() == EShapeSubType::Sphere);
		CHECK(sphere->GetUserData() == 0x5678123443218765);
		CHECK(StaticCast<SphereShape>(sphere)->GetRadius() == cRadius);
	}

	// Test setting user data on shapes
	TEST_CASE("TestIsValidSubShapeID")
	{
		MutableCompoundShapeSettings shape1_settings;
		RefConst<CompoundShape> shape1 = StaticCast<CompoundShape>(shape1_settings.Create().Get());

		MutableCompoundShapeSettings shape2_settings;
		shape2_settings.AddShape(Vec3::sZero(), Quat::sIdentity(), new SphereShape(1.0f));
		shape2_settings.AddShape(Vec3::sZero(), Quat::sIdentity(), new SphereShape(1.0f));
		shape2_settings.AddShape(Vec3::sZero(), Quat::sIdentity(), new SphereShape(1.0f));
		RefConst<CompoundShape> shape2 = StaticCast<CompoundShape>(shape2_settings.Create().Get());

		// Get sub shape IDs of shape 2 and test if they're valid
		SubShapeID sub_shape1 = shape2->GetSubShapeIDFromIndex(0, SubShapeIDCreator()).GetID();
		CHECK(shape2->IsSubShapeIDValid(sub_shape1));
		SubShapeID sub_shape2 = shape2->GetSubShapeIDFromIndex(1, SubShapeIDCreator()).GetID();
		CHECK(shape2->IsSubShapeIDValid(sub_shape2));
		SubShapeID sub_shape3 = shape2->GetSubShapeIDFromIndex(2, SubShapeIDCreator()).GetID();
		CHECK(shape2->IsSubShapeIDValid(sub_shape3));
		SubShapeID sub_shape4 = shape2->GetSubShapeIDFromIndex(3, SubShapeIDCreator()).GetID(); // This one doesn't exist
		CHECK(!shape2->IsSubShapeIDValid(sub_shape4));

		// Shape 1 has no parts so these sub shape ID's should not be valid
		CHECK(!shape1->IsSubShapeIDValid(sub_shape1));
		CHECK(!shape1->IsSubShapeIDValid(sub_shape2));
		CHECK(!shape1->IsSubShapeIDValid(sub_shape3));
		CHECK(!shape1->IsSubShapeIDValid(sub_shape4));
	}

	// Test that an error is reported when we run out of sub shape bits
	TEST_CASE("TestOutOfSubShapeIDBits")
	{
		static constexpr uint32 cHeightFieldSamples = 1024;
		static constexpr int cNumBitsPerCompound = 4;

		// Create a heightfield
		float *samples = new float [cHeightFieldSamples * cHeightFieldSamples];
		memset(samples, 0, cHeightFieldSamples * cHeightFieldSamples * sizeof(float));
		RefConst<Shape> previous_shape = HeightFieldShapeSettings(samples, Vec3::sZero(), Vec3::sOne(), cHeightFieldSamples).Create().Get();
		delete [] samples;

		// Calculate the amount of bits needed to address all triangles in the heightfield
		uint num_bits = 32 - CountLeadingZeros((cHeightFieldSamples - 1) * (cHeightFieldSamples - 1) * 2);

		for (;;)
		{
			// Check that the total sub shape ID bits up to this point is correct
			CHECK(previous_shape->GetSubShapeIDBitsRecursive() == num_bits);

			// Create a compound with a number of sub shapes
			StaticCompoundShapeSettings compound_settings;
			compound_settings.SetEmbedded();
			for (int i = 0; i < (1 << cNumBitsPerCompound) ; ++i)
				compound_settings.AddShape(Vec3((float)i, 0, 0), Quat::sIdentity(), previous_shape);
			Shape::ShapeResult result = compound_settings.Create();
			num_bits += cNumBitsPerCompound;

			if (num_bits < SubShapeID::MaxBits)
			{
				// Creation should have succeeded
				CHECK(result.IsValid());
				previous_shape = result.Get();
			}
			else
			{
				// Creation should have failed because we ran out of bits
				CHECK(!result.IsValid());
				break;
			}
		}
	}

	TEST_CASE("TestEmptyMutableCompound")
	{
		// Create empty shape
		Ref<MutableCompoundShape> mutable_compound = new MutableCompoundShape();

		// A non-identity rotation
		Quat rotation = Quat::sRotation(Vec3::sReplicate(1.0f / Sqrt(3.0f)), 0.1f * JPH_PI);

		// Check that local bounding box is a single point
		AABox bounds1 = mutable_compound->GetLocalBounds();
		CHECK(bounds1 == AABox(Vec3::sZero(), Vec3::sZero()));

		// Check that get world space bounds returns a single point
		Vec3 vec3_pos(100, 200, 300);
		AABox bounds2 = mutable_compound->GetWorldSpaceBounds(Mat44::sRotationTranslation(rotation, vec3_pos), Vec3(1, 2, 3));
		CHECK(bounds2 == AABox(vec3_pos, vec3_pos));

		// Check that get world space bounds returns a single point for double precision parameters
		AABox bounds3 = mutable_compound->GetWorldSpaceBounds(DMat44::sRotationTranslation(rotation, DVec3(vec3_pos)), Vec3(1, 2, 3));
		CHECK(bounds3 == AABox(vec3_pos, vec3_pos));

		// Add a shape
		mutable_compound->AddShape(Vec3::sZero(), Quat::sIdentity(), new BoxShape(Vec3::sReplicate(1.0f)));
		AABox bounds4 = mutable_compound->GetLocalBounds();
		CHECK(bounds4 == AABox(Vec3::sReplicate(-1.0f), Vec3::sReplicate(1.0f)));

		// Remove it again
		mutable_compound->RemoveShape(0);

		// Check that the bounding box has zero size again
		AABox bounds5 = mutable_compound->GetLocalBounds();
		CHECK(bounds5 == AABox(Vec3::sZero(), Vec3::sZero()));
	}

	TEST_CASE("TestSaveMeshShape")
	{
		// Create an n x n grid of triangles
		const int n = 10;
		const float s = 0.1f;
		TriangleList triangles;
		for (int z = 0; z < n; ++z)
			for (int x = 0; x < n; ++x)
			{
				float fx = s * x - s * n / 2, fz = s * z - s * n / 2;
				triangles.push_back(Triangle(Vec3(fx, 0, fz), Vec3(fx, 0, fz + s), Vec3(fx + s, 0, fz + s)));
				triangles.push_back(Triangle(Vec3(fx, 0, fz), Vec3(fx + s, 0, fz + s), Vec3(fx + s, 0, fz)));
			}
		MeshShapeSettings mesh_settings(triangles);
		mesh_settings.SetEmbedded();
		RefConst<Shape> shape = mesh_settings.Create().Get();

		// Calculate expected bounds
		AABox expected_bounds;
		for (const Triangle &t : triangles)
			for (const Float3 &v : t.mV)
				expected_bounds.Encapsulate(Vec3(v));

		stringstream stream;

		{
			// Write mesh to stream
			StreamOutWrapper wrapper(stream);
			shape->SaveBinaryState(wrapper);
		}

		{
			// Read back mesh
			StreamInWrapper iwrapper(stream);
			Shape::ShapeResult result = Shape::sRestoreFromBinaryState(iwrapper);
			CHECK(result.IsValid());
			RefConst<MeshShape> mesh_shape = StaticCast<MeshShape>(result.Get());

			// Test if it contains the same amount of triangles
			Shape::Stats stats = mesh_shape->GetStats();
			CHECK(stats.mNumTriangles == triangles.size());

			// Check bounding box
			CHECK(mesh_shape->GetLocalBounds() == expected_bounds);

			// Check if we can hit it with a ray
			RayCastResult hit;
			RayCast ray(Vec3(0.5f * s, 1, 0.25f * s), Vec3(0, -2, 0)); // Hit in the center of a triangle
			CHECK(mesh_shape->CastRay(ray, SubShapeIDCreator(), hit));
			CHECK(hit.mFraction == 0.5f);
			CHECK(mesh_shape->GetSurfaceNormal(hit.mSubShapeID2, ray.GetPointOnRay(hit.mFraction)) == Vec3::sAxisY());
		}
	}

	TEST_CASE("TestMeshShapePerTriangleUserData")
	{
		UnitTestRandom random;

		// Create regular grid of triangles
		TriangleList triangles[2];
		for (int x = 0; x < 20; ++x)
			for (int z = 0; z < 20; ++z)
			{
				float x1 = 10.0f * x;
				float z1 = 10.0f * z;
				float x2 = x1 + 10.0f;
				float z2 = z1 + 10.0f;

				Float3 v1 = Float3(x1, 0, z1);
				Float3 v2 = Float3(x2, 0, z1);
				Float3 v3 = Float3(x1, 0, z2);
				Float3 v4 = Float3(x2, 0, z2);

				uint32 user_data = (x << 16) + z;
				triangles[random() & 1].push_back(Triangle(v1, v3, v4, 0, user_data));
				triangles[random() & 1].push_back(Triangle(v1, v4, v2, 0, user_data | 0x80000000));
			}

		// Create a compound with 2 meshes
		StaticCompoundShapeSettings compound_settings;
		compound_settings.SetEmbedded();
		for (TriangleList &t : triangles)
		{
			// Shuffle the triangles
			std::shuffle(t.begin(), t.end(), random);

			// Create mesh
			MeshShapeSettings mesh_settings(t);
			mesh_settings.mPerTriangleUserData = true;
			compound_settings.AddShape(Vec3::sZero(), Quat::sIdentity(), mesh_settings.Create().Get());
		}
		RefConst<Shape> compound = compound_settings.Create().Get();

		// Collide the compound with a box to get all triangles back
		RefConst<Shape> box = new BoxShape(Vec3::sReplicate(100.0f));
		AllHitCollisionCollector<CollideShapeCollector> collector;
		CollideShapeSettings settings;
		settings.mCollectFacesMode = ECollectFacesMode::CollectFaces;
		CollisionDispatch::sCollideShapeVsShape(box, compound, Vec3::sOne(), Vec3::sOne(), Mat44::sTranslation(Vec3(100.0f, 0, 100.0f)), Mat44::sIdentity(), SubShapeIDCreator(), SubShapeIDCreator(), settings, collector);
		CHECK(collector.mHits.size() == triangles[0].size() + triangles[1].size());
		for (const CollideShapeResult &r : collector.mHits)
		{
			// Get average vertex
			Vec3 avg = Vec3::sZero();
			for (const Vec3 &v : r.mShape2Face)
				avg += v;

			// Calculate the expected user data
			avg = avg / 30.0f;
			uint x = uint(avg.GetX());
			uint z = uint(avg.GetZ());
			uint32 expected_user_data = (x << 16) + z;
			if (avg.GetX() - float(x) > 0.5f)
				expected_user_data |= 0x80000000;

			// Get the leaf shape (mesh shape in this case)
			SubShapeID remainder;
			const Shape *shape = compound->GetLeafShape(r.mSubShapeID2, remainder);
			JPH_ASSERT(shape->GetType() == EShapeType::Mesh);

			// Get user data from the triangle that was hit
			uint32 user_data = static_cast<const MeshShape *>(shape)->GetTriangleUserData(remainder);

			CHECK(user_data == expected_user_data);
		}
	}

	TEST_CASE("TestBoxShape")
	{
		{
			// Check half extents must be positive
			BoxShapeSettings box_settings(Vec3(-1, 1, 1));
			CHECK(box_settings.Create().HasError());
		}

		{
			// Check convex radius must be positive
			BoxShapeSettings box_settings(Vec3::sReplicate(1.0f), -1.0f);
			CHECK(box_settings.Create().HasError());
		}

		{
			// Create zero sized box
			BoxShapeSettings box_settings(Vec3::sZero(), 1.0f);
			RefConst<BoxShape> box = StaticCast<BoxShape>(box_settings.Create().Get());

			// Create another box by using a different constructor
			RefConst<BoxShape> box2 = new BoxShape(Vec3::sZero(), 1.0f);

			// Check convex radius is adjusted to zero
			CHECK(box->GetConvexRadius() == 0.0f);
			CHECK(box2->GetConvexRadius() == 0.0f);

			// Check that it successfully rests on a floor
			PhysicsTestContext c;
			c.CreateFloor();

			// Override speculative contact distance and penetration slop to 0 so that we land exactly at (0, 0, 0)
			PhysicsSettings settings;
			settings.mSpeculativeContactDistance = 0.0f;
			settings.mPenetrationSlop = 0.0f;
			c.GetSystem()->SetPhysicsSettings(settings);

			// Create bodies and check it lands on the floor
			BodyCreationSettings bcs;
			bcs.SetShape(box);
			bcs.mOverrideMassProperties = EOverrideMassProperties::MassAndInertiaProvided;
			bcs.mMassPropertiesOverride.mMass = 1.0f;
			bcs.mMassPropertiesOverride.mInertia = Mat44::sIdentity();
			bcs.mPosition = RVec3(0, 1, 0);
			bcs.mObjectLayer = Layers::MOVING;
			Body &body1 = c.CreateBody(bcs, EActivation::Activate);
			bcs.mPosition = RVec3(1, 1, 0);
			bcs.SetShape(box2);
			Body &body2 = c.CreateBody(bcs, EActivation::Activate);
			c.Simulate(1.0f);
			CHECK_APPROX_EQUAL(body1.GetPosition(), RVec3::sZero());
			CHECK_APPROX_EQUAL(body2.GetPosition(), RVec3(1, 0, 0));
		}
	}

	TEST_CASE("TestCylinderShape")
	{
		{
			// Check half height must be positive
			CylinderShapeSettings cylinder_settings(-1.0f, 1.0f, 1.0f);
			CHECK(cylinder_settings.Create().HasError());
		}

		{
			// Check radius must be positive
			CylinderShapeSettings cylinder_settings(1.0f, -1.0f, 1.0f);
			CHECK(cylinder_settings.Create().HasError());
		}

		{
			// Check convex radius must be positive
			CylinderShapeSettings cylinder_settings(1.0f, 1.0f, -1.0f);
			CHECK(cylinder_settings.Create().HasError());
		}

		{
			// Create zero sized cylinder
			CylinderShapeSettings cylinder_settings(0.0f, 0.0f, 1.0f);
			RefConst<CylinderShape> cylinder = StaticCast<CylinderShape>(cylinder_settings.Create().Get());

			// Create another cylinder by using a different constructor
			RefConst<CylinderShape> cylinder2 = new CylinderShape(0.0f, 0.0f, 1.0f);

			// Check convex radius is adjusted to zero
			CHECK(cylinder->GetConvexRadius() == 0.0f);
			CHECK(cylinder2->GetConvexRadius() == 0.0f);

			// Check that it successfully rests on a floor
			PhysicsTestContext c;
			c.CreateFloor();

			// Override speculative contact distance and penetration slop to 0 so that we land exactly at (0, 0, 0)
			PhysicsSettings settings;
			settings.mSpeculativeContactDistance = 0.0f;
			settings.mPenetrationSlop = 0.0f;
			c.GetSystem()->SetPhysicsSettings(settings);

			// Create bodies and check it lands on the floor
			BodyCreationSettings bcs;
			bcs.SetShape(cylinder);
			bcs.mOverrideMassProperties = EOverrideMassProperties::MassAndInertiaProvided;
			bcs.mMassPropertiesOverride.mMass = 1.0f;
			bcs.mMassPropertiesOverride.mInertia = Mat44::sIdentity();
			bcs.mPosition = RVec3(0, 1, 0);
			bcs.mObjectLayer = Layers::MOVING;
			Body &body1 = c.CreateBody(bcs, EActivation::Activate);
			bcs.mPosition = RVec3(1, 1, 0);
			bcs.SetShape(cylinder2);
			Body &body2 = c.CreateBody(bcs, EActivation::Activate);
			c.Simulate(1.0f);
			CHECK_APPROX_EQUAL(body1.GetPosition(), RVec3::sZero());
			CHECK_APPROX_EQUAL(body2.GetPosition(), RVec3(1, 0, 0));
		}
	}

	TEST_CASE("TestTaperedCylinderShape")
	{
		{
			// Check half height must be positive
			TaperedCylinderShapeSettings cylinder_settings(-1.0f, 1.0f, 0.1f, 1.0f); // Top != bottom or else we'll be creating a CylinderShape instead
			CHECK(cylinder_settings.Create().HasError());
		}

		{
			// Check top radius must be positive
			TaperedCylinderShapeSettings cylinder_settings(1.0f, -1.0f, 0.1f, 1.0f); // Top != bottom or else we'll be creating a CylinderShape instead
			CHECK(cylinder_settings.Create().HasError());
		}

		{
			// Check bottom radius must be positive
			TaperedCylinderShapeSettings cylinder_settings(1.0f, 1.0f, -0.1f, 1.0f); // Top != bottom or else we'll be creating a CylinderShape instead
			CHECK(cylinder_settings.Create().HasError());
		}

		{
			// Check convex radius must be positive
			TaperedCylinderShapeSettings cylinder_settings(1.0f, 1.0f, 0.1f, -1.0f); // Top != bottom or else we'll be creating a CylinderShape instead
			CHECK(cylinder_settings.Create().HasError());
		}

		{
			// Create zero sized cylinder
			TaperedCylinderShapeSettings cylinder_settings(1.0e-12f, 0.0f, 1.0e-12f, 1.0f); // Top != bottom or else we'll be creating a CylinderShape instead
			RefConst<TaperedCylinderShape> cylinder = StaticCast<TaperedCylinderShape>(cylinder_settings.Create().Get());

			// Check convex radius is adjusted to zero
			CHECK(cylinder->GetConvexRadius() == 0.0f);

			// Check that it successfully rests on a floor
			PhysicsTestContext c;
			c.CreateFloor();

			// Override speculative contact distance and penetration slop to 0 so that we land exactly at (0, 0, 0)
			PhysicsSettings settings;
			settings.mSpeculativeContactDistance = 0.0f;
			settings.mPenetrationSlop = 0.0f;
			c.GetSystem()->SetPhysicsSettings(settings);

			// Create bodies and check it lands on the floor
			BodyCreationSettings bcs;
			bcs.SetShape(cylinder);
			bcs.mOverrideMassProperties = EOverrideMassProperties::MassAndInertiaProvided;
			bcs.mMassPropertiesOverride.mMass = 1.0f;
			bcs.mMassPropertiesOverride.mInertia = Mat44::sIdentity();
			bcs.mPosition = RVec3(0, 1, 0);
			bcs.mObjectLayer = Layers::MOVING;
			Body &body1 = c.CreateBody(bcs, EActivation::Activate);
			c.Simulate(1.0f);
			CHECK_APPROX_EQUAL(body1.GetPosition(), RVec3::sZero());
		}
	}

	// Test that the support function of a triangle with convex radius doesn't count the convex radius twice
	TEST_CASE("TestTriangleShapeConvexRadius")
	{
		const float cRadius = 0.03f;
		const Vec3 cUp = Vec3::sAxisY();

		// Triangle in the XZ plane
		RefConst<TriangleShape> triangle = StaticCast<TriangleShape>(TriangleShapeSettings(Vec3(-1, 0, -1), Vec3(1, 0, -1), Vec3(0, 0, 1), cRadius).Create().Get());
		CHECK(triangle->GetLocalBounds().mMax.GetY() == cRadius);

		for (float scale : { 1.0f, 2.0f, -2.0f })
		{
			Vec3 scale3 = Vec3::sReplicate(scale);
			float scaled_radius = abs(scale) * cRadius;

			ConvexShape::SupportBuffer buffer;

			// Including the convex radius: support point should include the radius and convex radius should be 0
			const ConvexShape::Support *support = triangle->GetSupportFunction(ConvexShape::ESupportMode::IncludeConvexRadius, buffer, scale3);
			CHECK(support->GetConvexRadius() == 0.0f);
			CHECK_APPROX_EQUAL(support->GetSupport(cUp).Dot(cUp), scaled_radius);

			// Excluding the convex radius: support point should not include the radius and convex radius should be returned separately
			support = triangle->GetSupportFunction(ConvexShape::ESupportMode::ExcludeConvexRadius, buffer, scale3);
			CHECK_APPROX_EQUAL(support->GetConvexRadius(), scaled_radius);
			CHECK_APPROX_EQUAL(support->GetSupport(cUp).Dot(cUp), 0.0f);

			// Default: support point + convex radius should match the shape
			support = triangle->GetSupportFunction(ConvexShape::ESupportMode::Default, buffer, scale3);
			CHECK_APPROX_EQUAL(support->GetSupport(cUp).Dot(cUp) + support->GetConvexRadius(), scaled_radius);
		}

		// Collide against a horizontal plane at height inPlaneY (solid below)
		auto collide_vs_plane = [&triangle](float inPlaneY, CollideShapeResult &outHit) {
			RefConst<Shape> plane = new PlaneShape(Plane(Vec3::sAxisY(), -inPlaneY));
			CollideShapeSettings settings;
			ClosestHitCollisionCollector<CollideShapeCollector> collector;
			CollisionDispatch::sCollideShapeVsShape(triangle, plane, Vec3::sOne(), Vec3::sOne(), Mat44::sIdentity(), Mat44::sIdentity(), SubShapeIDCreator(), SubShapeIDCreator(), settings, collector);
			if (collector.HadHit())
				outHit = collector.mHit;
			return collector.HadHit();
		};

		CollideShapeResult hit;

		// Plane is 0.03 below the inflated triangle, should not collide
		CHECK(!collide_vs_plane(-0.06f, hit));

		// Plane is 0.01 above the lowest point of the inflated triangle
		CHECK(collide_vs_plane(-0.02f, hit));
		CHECK_APPROX_EQUAL(hit.mPenetrationDepth, 0.01f);
		CHECK_APPROX_EQUAL(hit.mContactPointOn1.GetY(), -cRadius);
		CHECK_APPROX_EQUAL(hit.mContactPointOn2.GetY(), -0.02f);
	}

	// Test that a RotatedTranslatedShape correctly passes the scale to its inner shape when colliding with soft body vertices
	TEST_CASE("TestRotatedTranslatedShapeCollideSoftBodyVertices")
	{
		const int cCollidingShapeIndex = 7;

		// Box rotated 90 degrees around Y, scaled non-uniformly so that it is 4 units wide along X
		RefConst<Shape> box = new BoxShape(Vec3::sOne(), 0.0f);
		RefConst<Shape> rt = new RotatedTranslatedShape(Vec3::sZero(), Quat::sRotation(Vec3::sAxisY(), 0.5f * JPH_PI), box);
		const Vec3 cScale(2, 1, 1);
		AABox bounds = rt->GetWorldSpaceBounds(Mat44::sIdentity(), cScale);
		CHECK_APPROX_EQUAL(bounds.mMin, Vec3(-2, -1, -1));
		CHECK_APPROX_EQUAL(bounds.mMax, Vec3(2, 1, 1));

		// Vertex inside the scaled shape, 0.5 from the +X face
		SoftBodyVertex v;
		v.mPreviousPosition = v.mPosition = Vec3(1.5f, 0, 0);
		v.mVelocity = Vec3::sZero();
		v.mInvMass = 1.0f;
		v.ResetCollision();
		rt->CollideSoftBodyVertices(Mat44::sIdentity(), cScale, CollideSoftBodyVertexIterator(&v), 1, cCollidingShapeIndex);
		CHECK(v.mCollidingShapeIndex == cCollidingShapeIndex);
		CHECK_APPROX_EQUAL(v.mLargestPenetration, 0.5f);
		CHECK_APPROX_EQUAL(v.mCollisionPlane.GetNormal(), Vec3::sAxisX());
	}

	// Test that the supporting face of a capsule reaches as far as the capsule does in the direction of the face
	TEST_CASE("TestCapsuleShapeSupportingFace")
	{
		const float cRadius = 0.1f;

		// A regular capsule and a capsule with a cylinder that is shorter than cCapsuleProjectionSlop
		for (float half_height : { 0.3f, 0.005f })
		{
			CAPTURE(half_height);
			RefConst<CapsuleShape> shape = new CapsuleShape(half_height, cRadius);

			// Go from a direction along the axis of the capsule to a direction perpendicular to it
			for (int angle = 0; angle <= 90; angle += 5)
			{
				CAPTURE(angle);
				Vec3 direction(Sin(DegreesToRadians(float(angle))), Cos(DegreesToRadians(float(angle))), 0);
				Shape::SupportingFace face;
				shape->GetSupportingFace(SubShapeID(), direction, Vec3::sOne(), Mat44::sIdentity(), face);

				// Along the axis there is only 1 point so no face, perpendicular to the axis the face is the side of the cylinder
				if (angle == 0)
					CHECK(face.empty());
				else if (angle == 90)
					CHECK(face.size() == 2);

				// If there is a face, it should reach as far as the capsule does
				if (!face.empty())
				{
					float capsule_max = half_height * abs(direction.GetY()) + cRadius;
					float face_max = -FLT_MAX;
					for (Vec3 v : face)
						face_max = max(face_max, -v.Dot(direction));
					CHECK_APPROX_EQUAL(face_max, capsule_max, 1.0e-5f);
				}
			}
		}
	}

	// Let a capsule intersect with the floor. Its contact points should be as deep as the capsule is and the penetration should be resolved until the penetration slop.
	static void sTestCapsulePenetratingFloor(float inHalfHeight, float inRadius, float inAngle, bool inFloorIsPlane)
	{
		CAPTURE(inHalfHeight);
		CAPTURE(inAngle);
		CAPTURE(inFloorIsPlane);

		const float cPenetration = 0.08f;

		PhysicsTestContext c;
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);

		// Create floor with its surface at Y = 0
		Body &floor = inFloorIsPlane? c.CreateBody(BodyCreationSettings(new PlaneShape(Plane(Vec3::sAxisY(), 0.0f)), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING), EActivation::DontActivate) : c.CreateFloor();

		// Create capsule with its axis at inAngle from the floor normal and its lowest point cPenetration below the floor, don't allow it to rotate so that it keeps this angle
		float center_to_lowest_point = inHalfHeight * Cos(inAngle) + inRadius;
		BodyCreationSettings capsule_settings(new CapsuleShape(inHalfHeight, inRadius), RVec3(0, center_to_lowest_point - cPenetration, 0), Quat::sRotation(Vec3::sAxisZ(), inAngle), EMotionType::Dynamic, Layers::MOVING);
		capsule_settings.mAllowedDOFs = EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY | EAllowedDOFs::TranslationZ;
		Body &capsule = c.CreateBody(capsule_settings, EActivation::Activate);
		CHECK(floor.GetID() < capsule.GetID());

		// Simulate a step and check the contact that was added
		c.SimulateSingleStep();
		int index = listener.Find(LoggingContactListener::EType::Add, floor.GetID(), capsule.GetID());
		CHECK(index >= 0);
		if (index >= 0)
		{
			const ContactManifold &manifold = listener.GetEntry(size_t(index)).mManifold;
			CHECK_APPROX_EQUAL(manifold.mWorldSpaceNormal, Vec3::sAxisY(), 1.0e-5f); // Normal should move body 2 (the capsule) out of collision
			CHECK_APPROX_EQUAL(manifold.mPenetrationDepth, cPenetration, 1.0e-5f);

			// The deepest contact point should be as deep as the penetration depth
			float max_penetration = -FLT_MAX;
			for (ContactPoints::size_type i = 0; i < manifold.mRelativeContactPointsOn1.size(); ++i)
				max_penetration = max(max_penetration, (manifold.mRelativeContactPointsOn1[i] - manifold.mRelativeContactPointsOn2[i]).Dot(manifold.mWorldSpaceNormal));
			CHECK_APPROX_EQUAL(max_penetration, cPenetration, 1.0e-5f);
		}

		// Simulate and test that the penetration is resolved until the penetration slop
		c.Simulate(1.0f);
		float lowest_point = float(capsule.GetPosition().GetY()) - center_to_lowest_point;
		CHECK_APPROX_EQUAL(lowest_point, -c.GetSystem()->GetPhysicsSettings().mPenetrationSlop, 1.0e-3f);
	}

	// Test that a capsule that intersects with a box / plane is pushed out, also when it has a very short cylinder and is resting on one of its ends
	TEST_CASE("TestCapsuleShapePenetratingFloor")
	{
		for (bool floor_is_plane : { false, true })
			for (float angle : { 10.0f, 45.0f, 90.0f }) // From resting on its end to lying on its side
			{
				// A capsule with a cylinder that is shorter than cCapsuleProjectionSlop
				sTestCapsulePenetratingFloor(0.005f, 0.1f, DegreesToRadians(angle), floor_is_plane);

				// A regular capsule
				sTestCapsulePenetratingFloor(0.3f, 0.1f, DegreesToRadians(angle), floor_is_plane);
			}
	}

	// Repro for #2262: a short upright capsule/tapered capsule/cylinder on a large static box must not produce far contact points
	TEST_CASE("TestShortCapsuleOnBoxManifold")
	{
		// Specific cases from issue #2262 plus tapered capsule, cylinder, and tapered cylinder variants
		struct Case
		{
			RefConst<Shape>	mShape;
			Quat			mRotation;
		};

		const Case cases[] = {
			{ new CapsuleShape(0.0031f, 0.0088f), Quat::sIdentity() },
			{ new CapsuleShape(0.009f, 0.009f), Quat::sIdentity() },
			{ new CapsuleShape(0.0031f, 0.0088f), Quat::sRotation(Vec3(1, 0, -1).Normalized(), 1.0e-4f) },
			{ TaperedCapsuleShapeSettings(0.0031f, 0.0088f, 0.007f).Create().Get(), Quat::sIdentity() },
			{ new CylinderShape(0.0031f, 0.0088f, 0.001f), Quat::sRotation(Vec3::sAxisZ(), 0.49f * JPH_PI) },
			{ TaperedCylinderShapeSettings(0.02f, 0.002f, 0.02f, 0.001f).Create().Get(), Quat::sRotation(Vec3::sAxisZ(), 0.25f * JPH_PI) },
		};

		constexpr float cTolerance = 1.0e-3f;

		for (const Case &tc : cases)
		{
			PhysicsTestContext c;
			LoggingContactListener listener;
			c.GetSystem()->SetContactListener(&listener);

			Body &floor = c.CreateFloor(); // 200 x 2 x 200 box at (0, -1, 0), top face at y = 0
			Body &body = c.CreateBody(BodyCreationSettings(tc.mShape, RVec3(0, 0, 0), tc.mRotation, EMotionType::Dynamic, Layers::MOVING), EActivation::Activate);

			// Contact points must lie within the bounds of the body before the step (the floor is much larger so this is the tightest bound)
			AABox bounds = body.GetWorldSpaceBounds();
			bounds.ExpandBy(Vec3::sReplicate(cTolerance));

			c.SimulateSingleStep();

			int index = listener.Find(LoggingContactListener::EType::Add, floor.GetID(), body.GetID());
			CHECK(index >= 0);
			if (index >= 0)
			{
				const ContactManifold &manifold = listener.GetEntry(size_t(index)).mManifold;
				CHECK(manifold.mRelativeContactPointsOn1.size() >= 1);
				for (ContactPoints::size_type i = 0; i < manifold.mRelativeContactPointsOn1.size(); ++i)
				{
					RVec3 p1 = manifold.GetWorldSpaceContactPointOn1(i);
					RVec3 p2 = manifold.GetWorldSpaceContactPointOn2(i);
					CAPTURE(p1);
					CAPTURE(p2);
					CAPTURE(manifold.mWorldSpaceNormal);
					CHECK(abs(p1.GetY()) < cTolerance); // On the top face of the floor
					CHECK(bounds.Contains(Vec3(p1)));
					CHECK(bounds.Contains(Vec3(p2)));
				}
			}
		}
	}

	// Checks that GetTrianglesStart / Next returns a closed, outward facing mesh with all vertices on the surface of the shape.
	// inDistanceToSurface receives the vertex in shape space (i.e. not relative to the center of mass) and should return 0 if the vertex is on the surface.
	// The volume of the mesh must be in the range [inMinVolume, inMaxVolume].
	template <class F>
	static void sCheckClosedTriangleMesh(const Shape *inShape, uint inExpectedNumTriangles, float inMinVolume, float inMaxVolume, const F &inDistanceToSurface)
	{
		Vec3 com = inShape->GetCenterOfMass();

		Shape::GetTrianglesContext context;
		inShape->GetTrianglesStart(context, AABox::sBiggest(), Vec3::sZero(), Quat::sIdentity(), Vec3::sOne());

		Array<Vec3> unique_vertices;
		Array<std::pair<int, int>> edges;
		uint num_triangles = 0;
		float volume = 0.0f;
		for (;;)
		{
			constexpr int cMaxTriangles = Shape::cGetTrianglesMinTrianglesRequested;
			Float3 vertices[cMaxTriangles * 3];
			int count = inShape->GetTrianglesNext(context, cMaxTriangles, vertices);
			if (count == 0)
				break;
			num_triangles += count;

			for (int t = 0; t < count; ++t)
			{
				int idx[3];
				Vec3 v[3];
				for (int i = 0; i < 3; ++i)
				{
					// Check that the vertex is on the surface
					v[i] = Vec3(vertices[3 * t + i]);
					CHECK(abs(inDistanceToSurface(v[i] + com)) < 1.0e-5f);

					// Find unique vertex index
					idx[i] = -1;
					for (int j = 0; j < (int)unique_vertices.size(); ++j)
						if (unique_vertices[j].IsClose(v[i], 1.0e-10f))
						{
							idx[i] = j;
							break;
						}
					if (idx[i] == -1)
					{
						idx[i] = (int)unique_vertices.size();
						unique_vertices.push_back(v[i]);
					}
				}

				// Check that the triangle is not degenerate and facing outwards
				Vec3 normal = (v[1] - v[0]).Cross(v[2] - v[0]);
				CHECK(normal.Length() > 1.0e-4f);
				CHECK(normal.Dot(v[0] + v[1] + v[2]) > 0.0f);

				// Accumulate volume (divergence theorem)
				volume += v[0].Dot(v[1].Cross(v[2])) / 6.0f;

				for (int i = 0; i < 3; ++i)
					edges.push_back({ idx[i], idx[(i + 1) % 3] });
			}
		}
		CHECK(num_triangles == inExpectedNumTriangles);

		// Check that the mesh is closed: every edge is used exactly once in each direction
		QuickSort(edges.begin(), edges.end());
		for (size_t i = 0; i < edges.size(); ++i)
		{
			CHECK((i == 0 || edges[i] != edges[i - 1]));
			CHECK(std::binary_search(edges.begin(), edges.end(), std::pair<int, int>(edges[i].second, edges[i].first)));
		}

		// Check the volume of the mesh
		CHECK(volume >= inMinVolume);
		CHECK(volume <= inMaxVolume);
	}

	TEST_CASE("TestConvexShapeGetTriangles")
	{
		const float cRadius = 2.0f;
		const float cHalfHeight = 1.5f;

		// The meshes of curved shapes are inscribed in the shape so their volume is slightly smaller
		const float cMinVolumeFraction = 0.89f;

		{
			RefConst<Shape> sphere = new SphereShape(cRadius);
			float v = sphere->GetVolume();
			sCheckClosedTriangleMesh(sphere, 128, cMinVolumeFraction * v, v, [cRadius](Vec3Arg inV) { return inV.Length() - cRadius; });
		}

		{
			const Vec3 cHalfExtent(1.0f, 2.0f, 3.0f);
			RefConst<Shape> box = new BoxShape(cHalfExtent);
			float v = box->GetVolume();
			sCheckClosedTriangleMesh(box, 12, 0.9999f * v, 1.0001f * v, [cHalfExtent](Vec3Arg inV) { return (inV.Abs() - cHalfExtent).ReduceMax(); });
		}

		{
			RefConst<Shape> cylinder = new CylinderShape(cHalfHeight, cRadius);
			float v = cylinder->GetVolume();
			sCheckClosedTriangleMesh(cylinder, 32, cMinVolumeFraction * v, v, [cHalfHeight, cRadius](Vec3Arg inV) { return max(abs(inV.GetY()) - cHalfHeight, Vec3(inV.GetX(), 0, inV.GetZ()).Length() - cRadius); });
		}

		{
			RefConst<Shape> capsule = new CapsuleShape(cHalfHeight, cRadius);
			float v = capsule->GetVolume();
			sCheckClosedTriangleMesh(capsule, 160, cMinVolumeFraction * v, v, [cHalfHeight, cRadius](Vec3Arg inV) { return (inV - Vec3(0, Clamp(inV.GetY(), -cHalfHeight, cHalfHeight), 0)).Length() - cRadius; });
		}

		for (float top_radius : { 1.0f, 2.0f })
		{
			float bottom_radius = 3.0f - top_radius;

			{
				RefConst<Shape> tapered_cylinder = TaperedCylinderShapeSettings(cHalfHeight, top_radius, bottom_radius).Create().Get();
				float v = tapered_cylinder->GetVolume();
				sCheckClosedTriangleMesh(tapered_cylinder, 28, cMinVolumeFraction * v, v, [cHalfHeight, top_radius, bottom_radius](Vec3Arg inV) {
					float fraction = (inV.GetY() + cHalfHeight) / (2.0f * cHalfHeight);
					float radius = bottom_radius + fraction * (top_radius - bottom_radius);
					return max(abs(inV.GetY()) - cHalfHeight, Vec3(inV.GetX(), 0, inV.GetZ()).Length() - radius);
				});
			}

			{
				RefConst<Shape> tapered_capsule = TaperedCapsuleShapeSettings(cHalfHeight, top_radius, bottom_radius).Create().Get();

				float v = tapered_capsule->GetVolume();

				// The vertices are the support points of the shape, so they lie on either the top or the bottom sphere
				sCheckClosedTriangleMesh(tapered_capsule, 128, cMinVolumeFraction * v, v, [cHalfHeight, top_radius, bottom_radius](Vec3Arg inV) {
					return min((inV - Vec3(0, cHalfHeight, 0)).Length() - top_radius, (inV - Vec3(0, -cHalfHeight, 0)).Length() - bottom_radius);
				});
			}
		}
	}

	TEST_CASE("TestTaperedCapsuleVolume")
	{
		// With equal radii, the volume should equal that of a capsule
		RefConst<Shape> tapered_capsule = TaperedCapsuleShapeSettings(1.5f, 2.0f, 2.0000002f).Create().Get(); // Avoid automatic conversion to capsule
		CHECK(tapered_capsule->GetSubType() == EShapeSubType::TaperedCapsule);
		CapsuleShape capsule(1.5f, 2.0f);
		capsule.SetEmbedded();
		CHECK(capsule.GetSubType() == EShapeSubType::Capsule);
		CHECK_APPROX_EQUAL(tapered_capsule->GetVolume(), capsule.GetVolume(), 1.0e-4f);

		// Swapping top and bottom radius should not change the volume
		float v1 = TaperedCapsuleShapeSettings(1.5f, 1.0f, 2.0f).Create().Get()->GetVolume();
		float v2 = TaperedCapsuleShapeSettings(1.5f, 2.0f, 1.0f).Create().Get()->GetVolume();
		CHECK_APPROX_EQUAL(v1, v2, 1.0e-4f);

		// The volume should be between the volume of the two spheres plus the cone between their centers and the volume of the bounding box
		float lower_bound = 4.0f / 3.0f * JPH_PI * (Cubed(1.0f) + Cubed(2.0f)) / 2.0f + JPH_PI / 3.0f * 3.0f * (Square(1.0f) + 1.0f * 2.0f + Square(2.0f));
		CHECK(v1 > lower_bound);
		CHECK(v1 < TaperedCapsuleShapeSettings(1.5f, 1.0f, 2.0f).Create().Get()->GetLocalBounds().GetVolume());
	}

	TEST_CASE("TestTaperedCapsuleMassProperties")
	{
		constexpr float cDensity = 500.0f;

		// With nearly equal radii, the mass properties should equal that of a capsule
		{
			TaperedCapsuleShapeSettings settings(1.5f, 2.0f, 2.0000002f); // Avoid automatic conversion to capsule
			settings.SetDensity(cDensity);
			RefConst<Shape> tapered_capsule = settings.Create().Get();
			CHECK(tapered_capsule->GetSubType() == EShapeSubType::TaperedCapsule);
			CHECK_APPROX_EQUAL(tapered_capsule->GetCenterOfMass(), Vec3::sZero(), 1.0e-5f);

			CapsuleShape capsule(1.5f, 2.0f);
			capsule.SetEmbedded();
			capsule.SetDensity(cDensity);
			MassProperties expected = capsule.GetMassProperties();
			MassProperties actual = tapered_capsule->GetMassProperties();
			CHECK_APPROX_EQUAL(actual.mMass / expected.mMass, 1.0f, 1.0e-5f);
			CHECK_APPROX_EQUAL(actual.mInertia * (1.0f / expected.mInertia(0, 0)), expected.mInertia * (1.0f / expected.mInertia(0, 0)), 1.0e-5f);
		}

		// Compare with numerical integration, slicing the shape in discs
		struct Test { float mHalfHeight, mTopRadius, mBottomRadius; };
		for (const Test &t : { Test { 1.5f, 1.0f, 2.0f }, Test { 1.5f, 2.0f, 1.0f }, Test { 0.51f, 1.0f, 2.0f }, Test { 4.0f, 0.1f, 1.0f }, Test { 0.02f, 0.01f, 0.03f } })
		{
			// Between bottom_y and top_y the shape is a cone, outside of that it's a sphere
			double h = t.mHalfHeight, tr = t.mTopRadius, br = t.mBottomRadius;
			double sin_alpha = (br - tr) / (2.0 * h), cos_alpha = sqrt(1.0 - sin_alpha * sin_alpha);
			double top_y = h + sin_alpha * tr, bottom_y = -h + sin_alpha * br;

			constexpr int cNumSlices = 10000;
			double min_y = -h - br, dy = (h + tr - min_y) / cNumSlices;
			double volume = 0.0, first = 0.0, second = 0.0, fourth = 0.0;
			for (int i = 0; i < cNumSlices; ++i)
			{
				double y = min_y + (i + 0.5) * dy;
				double r_sq;
				if (y > top_y)
					r_sq = tr * tr - (y - h) * (y - h);
				else if (y < bottom_y)
					r_sq = br * br - (y + h) * (y + h);
				else
				{
					double fraction = (y - bottom_y) / (top_y - bottom_y);
					double r = cos_alpha * (br + fraction * (tr - br));
					r_sq = r * r;
				}
				double disc = double(JPH_PI) * r_sq * dy;
				volume += disc;
				first += disc * y;
				second += disc * y * y;
				fourth += disc * r_sq;
			}
			double center_of_mass = first / volume;
			double inertia_y = cDensity * fourth / 2.0;
			double inertia_x = inertia_y / 2.0 + cDensity * (second - volume * center_of_mass * center_of_mass);

			TaperedCapsuleShapeSettings settings(t.mHalfHeight, t.mTopRadius, t.mBottomRadius);
			settings.SetDensity(cDensity);
			RefConst<Shape> shape = settings.Create().Get();
			CHECK(shape->GetSubType() == EShapeSubType::TaperedCapsule);
			CHECK_APPROX_EQUAL(shape->GetCenterOfMass() / t.mHalfHeight, Vec3(0, float(center_of_mass / h), 0), 1.0e-4f);

			// Changing the center of mass should not move the shape
			AABox bounds = shape->GetLocalBounds();
			CHECK_APPROX_EQUAL((bounds.mMin + shape->GetCenterOfMass()).GetY(), -t.mHalfHeight - t.mBottomRadius);
			CHECK_APPROX_EQUAL((bounds.mMax + shape->GetCenterOfMass()).GetY(), t.mHalfHeight + t.mTopRadius);

			MassProperties p = shape->GetMassProperties();
			CHECK_APPROX_EQUAL(p.mMass / float(cDensity * volume), 1.0f, 1.0e-4f);
			CHECK_APPROX_EQUAL(p.mInertia(0, 0) / float(inertia_x), 1.0f, 1.0e-4f);
			CHECK_APPROX_EQUAL(p.mInertia(1, 1) / float(inertia_y), 1.0f, 1.0e-4f);
			CHECK(p.mInertia == Mat44::sScale(Vec3(p.mInertia(0, 0), p.mInertia(1, 1), p.mInertia(0, 0))));
		}
	}

	TEST_CASE("TestTriangleShapeNegativeScale")
	{
		const Vec3 cV1(-1, 0, -1), cV2(0, 0, 1), cV3(1, 0, -1);
		const Vec3 cNormal = (cV2 - cV1).Cross(cV3 - cV1).Normalized();
		const float cRadius = 0.1f;

		// Bounds of an inside out triangle should include the convex radius
		RefConst<Shape> rounded_triangle = new TriangleShape(cV1, cV2, cV3, cRadius);
		for (Vec3 scale : { Vec3::sReplicate(2.0f), Vec3::sReplicate(-2.0f), Vec3(2, -2, 2), Vec3(-2, 2, 2) })
		{
			AABox bounds = rounded_triangle->GetWorldSpaceBounds(Mat44::sIdentity(), scale);
			CHECK(bounds.IsValid());
			CHECK_APPROX_EQUAL(bounds.GetSize(), Vec3(4.0f + 4.0f * cRadius, 4.0f * cRadius, 4.0f + 4.0f * cRadius));
		}

		// Winding order of the triangle should flip when the shape is scaled inside out
		RefConst<Shape> triangle = new TriangleShape(cV1, cV2, cV3);
		for (Vec3 scale : { Vec3(1, 1, 1), Vec3(-1, 1, 1), Vec3(1, -1, 1), Vec3(-1, -1, 1), Vec3(-1, -1, -1) })
		{
			Shape::GetTrianglesContext context;
			triangle->GetTrianglesStart(context, AABox::sBiggest(), Vec3::sZero(), Quat::sIdentity(), scale);
			Float3 vertices[3 * Shape::cGetTrianglesMinTrianglesRequested];
			CHECK(triangle->GetTrianglesNext(context, Shape::cGetTrianglesMinTrianglesRequested, vertices) == 1);
			Vec3 v1(vertices[0]), v2(vertices[1]), v3(vertices[2]);
			CHECK_APPROX_EQUAL((v2 - v1).Cross(v3 - v1).Normalized(), (cNormal / scale).Normalized());
		}
	}

	// Test that the face that a plane returns covers the entire shape that collides with it, also when that shape is scaled
	TEST_CASE("TestPlaneSupportingFaceScaledShape")
	{
		RefConst<Shape> plane = new PlaneShape(Plane(Vec3::sAxisY(), 0.0f));
		RefConst<Shape> box = new BoxShape(Vec3::sReplicate(0.5f));
		const Vec3 cScale(20, 1, 20);
		const float cMinSize = Vec3(10, 0, 10).Length();

		auto check_face = [cMinSize](const CollideShapeResult::Face &inFace) {
			CHECK(inFace.size() == 4);
			if (inFace.size() == 4)
			{
				// Radius of the circle that fits in the face should be big enough
				CHECK(0.5f * (inFace[1] - inFace[0]).Length() >= cMinSize);
				CHECK(0.5f * (inFace[2] - inFace[1]).Length() >= cMinSize);
			}
		};

		CollideShapeSettings collide_settings;
		collide_settings.mCollectFacesMode = ECollectFacesMode::CollectFaces;
		ClosestHitCollisionCollector<CollideShapeCollector> collide_collector;
		CollisionDispatch::sCollideShapeVsShape(box, plane, cScale, Vec3::sOne(), Mat44::sTranslation(Vec3(0, 0.4f, 0)), Mat44::sIdentity(), SubShapeIDCreator(), SubShapeIDCreator(), collide_settings, collide_collector);
		CHECK(collide_collector.HadHit());
		check_face(collide_collector.mHit.mShape2Face);

		ShapeCastSettings cast_settings;
		cast_settings.mCollectFacesMode = ECollectFacesMode::CollectFaces;
		ClosestHitCollisionCollector<CastShapeCollector> cast_collector;
		ShapeCast shape_cast(box, cScale, Mat44::sTranslation(Vec3(0, 2, 0)), Vec3(0, -4, 0));
		CollisionDispatch::sCastShapeVsShapeLocalSpace(shape_cast, cast_settings, plane, Vec3::sOne(), ShapeFilter(), Mat44::sIdentity(), SubShapeIDCreator(), SubShapeIDCreator(), cast_collector);
		CHECK(cast_collector.HadHit());
		check_face(cast_collector.mHit.mShape2Face);
	}

	TEST_CASE("TestEmptyMutableCompoundInCompound")
	{
		// An empty compound doesn't need any sub shape ID bits
		Ref<MutableCompoundShape> empty = new MutableCompoundShape();
		CHECK(empty->GetSubShapeIDBitsRecursive() == 0);

		// It should be possible to use it in another compound
		StaticCompoundShapeSettings settings;
		settings.AddShape(Vec3::sZero(), Quat::sIdentity(), empty);
		settings.AddShape(Vec3(1, 0, 0), Quat::sIdentity(), new SphereShape(1.0f));
		Shape::ShapeResult result = settings.Create();
		CHECK(result.IsValid());
		if (result.IsValid())
			CHECK(result.Get()->GetSubShapeIDBitsRecursive() == 1);
	}

	TEST_CASE("TestMeshShapeInvalidVertexIndex")
	{
		VertexList vertices { Float3(0, 0, 0), Float3(0, 0, 1), Float3(1, 0, 0) };
		IndexedTriangleList triangles { IndexedTriangle(0, 1, 2, 0), IndexedTriangle(0, 1, 500000000, 0) };

		// Test the constructor which sanitizes the triangles
		{
			MeshShapeSettings settings(vertices, triangles);
			Shape::ShapeResult result = settings.Create();
			CHECK(result.HasError());
			if (result.HasError())
				CHECK(result.GetError().find("beyond vertex list") != String::npos);
		}

		// Test filling in the settings without sanitizing
		{
			MeshShapeSettings settings;
			settings.mTriangleVertices = vertices;
			settings.mIndexedTriangles = triangles;
			Shape::ShapeResult result = settings.Create();
			CHECK(result.HasError());
			if (result.HasError())
				CHECK(result.GetError().find("beyond vertex list") != String::npos);
		}
	}

	TEST_CASE("TestScaleShapeZeroComponent")
	{
		// Scaling by zero is not possible, also not when only a single component is zero
		RefConst<Shape> shape = new BoxShape(Vec3(1, 2, 3));
		for (Vec3 scale : { Vec3::sZero(), Vec3(0, 1, 1), Vec3(1, 0, 1), Vec3(1, 1, 0) })
			CHECK(shape->ScaleShape(scale).HasError());
		CHECK(shape->ScaleShape(Vec3(1, -1, 1)).IsValid());
	}

	TEST_CASE("TestStaticCompoundSingleSubShapeUserData")
	{
		// A static compound with a single transformed sub shape reduces to a RotatedTranslatedShape, this should keep the user data
		StaticCompoundShapeSettings settings;
		settings.mUserData = 0x1234567887654321;
		settings.AddShape(Vec3(1, 2, 3), Quat::sIdentity(), new SphereShape(1.0f));
		Ref<Shape> shape = settings.Create().Get();
		CHECK(shape->GetSubType() == EShapeSubType::RotatedTranslated);
		CHECK(shape->GetUserData() == 0x1234567887654321);
	}
}
