// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include "Layers.h"

TEST_SUITE("SwingTwistConstraintTests")
{
	// Test that a swing position motor reaches its target when the twist is not driven by a motor
	TEST_CASE("TestSwingMotorWithFreeTwist")
	{
		for (float twist : { 0.0f, 90.0f, 170.0f })
		{
			PhysicsTestContext c;
			c.ZeroGravity();
			Body& body = c.CreateBox(RVec3::sZero(), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(0.5f));

			// Constraint space is equal to world space
			SwingTwistConstraintSettings settings;
			settings.mTwistAxis1 = settings.mTwistAxis2 = Vec3::sAxisX();
			settings.mPlaneAxis1 = settings.mPlaneAxis2 = Vec3::sAxisZ();
			settings.mTwistMinAngle = -JPH_PI;
			settings.mTwistMaxAngle = JPH_PI;
			settings.mNormalHalfConeAngle = settings.mPlaneHalfConeAngle = JPH_PI;
			settings.mSwingMotorSettings = MotorSettings(2.0f, 1.0f);
			SwingTwistConstraint& constraint = c.CreateConstraint<SwingTwistConstraint>(Body::sFixedToWorld, body, settings);

			// Start with only twist
			c.GetBodyInterface().SetRotation(body.GetID(), Quat::sRotation(Vec3::sAxisX(), DegreesToRadians(twist)), EActivation::Activate);

			// Drive swing
			Quat target = Quat::sRotation(Vec3::sAxisZ(), DegreesToRadians(45.0f));
			constraint.SetTargetOrientationCS(target);
			constraint.SetSwingMotorState(EMotorState::Position);

			// The twist axis should move to the target in a straight line
			float max_deviation = 0.0f;
			for (int i = 0; i < 120; ++i)
			{
				c.SimulateSingleStep();
				max_deviation = max(max_deviation, abs(body.GetRotation().RotateAxisX().GetZ()));
			}
			INFO("twist: ", twist);
			CHECK(max_deviation < 0.02f);
			CHECK_APPROX_EQUAL(body.GetRotation().RotateAxisX(), target.RotateAxisX(), 0.02f);
		}
	}

	// Test that a twist position motor reaches its target when the swing is not driven by a motor
	TEST_CASE("TestTwistMotorWithFreeSwing")
	{
		for (float swing : { 0.0f, 90.0f, 170.0f })
		{
			PhysicsTestContext c;
			c.ZeroGravity();
			Body& body = c.CreateBox(RVec3::sZero(), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(0.5f));

			// Constraint space is equal to world space
			SwingTwistConstraintSettings settings;
			settings.mTwistAxis1 = settings.mTwistAxis2 = Vec3::sAxisX();
			settings.mPlaneAxis1 = settings.mPlaneAxis2 = Vec3::sAxisZ();
			settings.mTwistMinAngle = -JPH_PI;
			settings.mTwistMaxAngle = JPH_PI;
			settings.mNormalHalfConeAngle = settings.mPlaneHalfConeAngle = JPH_PI;
			settings.mTwistMotorSettings = MotorSettings(2.0f, 1.0f);
			SwingTwistConstraint& constraint = c.CreateConstraint<SwingTwistConstraint>(Body::sFixedToWorld, body, settings);

			// Start with only swing
			Quat initial_swing = Quat::sRotation(Vec3::sAxisZ(), DegreesToRadians(swing));
			c.GetBodyInterface().SetRotation(body.GetID(), initial_swing, EActivation::Activate);

			// Drive twist
			Quat target = Quat::sRotation(Vec3::sAxisX(), DegreesToRadians(45.0f));
			constraint.SetTargetOrientationCS(target);
			constraint.SetTwistMotorState(EMotorState::Position);

			// The body should only rotate around its twist axis, so the twist axis should not move
			float max_deviation = 0.0f;
			for (int i = 0; i < 120; ++i)
			{
				c.SimulateSingleStep();
				max_deviation = max(max_deviation, (body.GetRotation().RotateAxisX() - initial_swing.RotateAxisX()).Length());
			}
			INFO("swing: ", swing);
			CHECK(max_deviation < 0.02f);

			// Swing should be unchanged and twist should have reached the target
			CHECK_APPROX_EQUAL(body.GetRotation().RotateAxisY(), (initial_swing * target).RotateAxisY(), 0.02f);
		}
	}
}
