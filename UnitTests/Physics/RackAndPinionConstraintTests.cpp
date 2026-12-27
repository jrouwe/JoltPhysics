// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include <Jolt/Physics/Constraints/RackAndPinionConstraint.h>
#include "Layers.h"

TEST_SUITE("RackAndPinionConstraintTests")
{
	// Test a rack and pinion where one of the bodies is not dynamic
	TEST_CASE("TestRackAndPinionNonDynamicBody")
	{
		const float cRatio = 2.0f; // Pinion rotation = ratio * rack translation

		for (EMotionType motion_type : { EMotionType::Kinematic, EMotionType::Static })
			for (bool rack_is_dynamic : { false, true })
			{
				PhysicsTestContext c;
				c.ZeroGravity();
				EMotionType pinion_type = rack_is_dynamic? motion_type : EMotionType::Dynamic;
				EMotionType rack_type = rack_is_dynamic? EMotionType::Dynamic : motion_type;
				Body &pinion = c.CreateBox(RVec3::sZero(), Quat::sIdentity(), pinion_type, EMotionQuality::Discrete, rack_is_dynamic? Layers::NON_MOVING : Layers::MOVING, Vec3::sReplicate(0.5f));
				Body &rack = c.CreateBox(RVec3(0, 5, 0), Quat::sIdentity(), rack_type, EMotionQuality::Discrete, rack_is_dynamic? Layers::MOVING : Layers::NON_MOVING, Vec3::sReplicate(0.5f));

				RackAndPinionConstraintSettings settings;
				settings.mHingeAxis = Vec3::sAxisZ();
				settings.mSliderAxis = Vec3::sAxisX();
				settings.mRatio = cRatio;
				c.CreateConstraint<RackAndPinionConstraint>(pinion, rack, settings);

				// The non-dynamic body determines the velocity
				float velocity = motion_type == EMotionType::Kinematic? 1.0f : 0.0f;
				if (rack_is_dynamic)
				{
					if (motion_type == EMotionType::Kinematic)
						pinion.SetAngularVelocity(Vec3(0, 0, velocity));
					rack.SetLinearVelocity(Vec3(3, 0, 0));
				}
				else
				{
					if (motion_type == EMotionType::Kinematic)
						rack.SetLinearVelocity(Vec3(velocity, 0, 0));
					pinion.SetAngularVelocity(Vec3(0, 0, 3));
				}
				c.Simulate(0.5f);
				CHECK_APPROX_EQUAL(pinion.GetAngularVelocity(), Vec3(0, 0, rack_is_dynamic? velocity : cRatio * velocity), 1.0e-4f);
				CHECK_APPROX_EQUAL(rack.GetLinearVelocity(), Vec3(rack_is_dynamic? velocity / cRatio : velocity, 0, 0), 1.0e-4f);
			}
	}
}
