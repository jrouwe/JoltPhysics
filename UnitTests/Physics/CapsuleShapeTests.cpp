// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>

TEST_SUITE("CapsuleShapeTests")
{
	TEST_CASE("TestConstruction")
	{
		{
			// Regular capsule
			CapsuleShapeSettings capsule_settings(2.0f, 1.0f);
			capsule_settings.SetDensity(1234);
			capsule_settings.mUserData = 5678;
			ShapeSettings::ShapeResult result = capsule_settings.Create();
			CHECK(result.IsValid());
			RefConst<Shape> shape = result.Get();
			CHECK(shape->GetSubType() == EShapeSubType::Capsule);
			const CapsuleShape *capsule = StaticCast<CapsuleShape>(shape);
			CHECK(capsule->GetRadius() == 1.0f);
			CHECK(capsule->GetHalfHeightOfCylinder() == 2.0f);
			CHECK(capsule->GetDensity() == 1234);
			CHECK(capsule->GetUserData() == 5678);
		}

		{
			// Zero height capsule turns into a sphere
			CapsuleShapeSettings capsule_settings(0.0f, 2.0f);
			capsule_settings.SetDensity(1234);
			capsule_settings.mUserData = 5678;
			ShapeSettings::ShapeResult result = capsule_settings.Create();
			CHECK(result.IsValid());
			CHECK(result.Get()->GetSubType() == EShapeSubType::Sphere);
			const SphereShape *sphere = StaticCast<SphereShape>(result.Get());
			CHECK(sphere->GetRadius() == 2.0f);
			CHECK(sphere->GetDensity() == 1234);
			CHECK(sphere->GetUserData() == 5678);
		}
	}
}
