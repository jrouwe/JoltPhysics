// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2023 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include "Layers.h"

TEST_SUITE("HingeConstraintTests")
{
	// Test if the hinge constraint can be used to create a spring
	TEST_CASE("TestHingeSpring")
	{
		// Configuration of the spring
		const float cInitialAngle = DegreesToRadians(100.0f);
		const float cFrequency = 2.0f;
		const float cDamping = 0.1f;

		for (int mode = 0; mode < 2; ++mode)
		{
			// Create a sphere
			PhysicsTestContext context;
			Body &body = context.CreateBody(new SphereShapeSettings(0.5f), RVec3::sZero(), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, EActivation::Activate);
			body.GetMotionProperties()->SetAngularDamping(0.0f);
			body.SetAllowSleeping(false);

			// Calculate stiffness and damping of spring
			float inertia = body.GetMotionProperties()->GetInverseInertiaForRotation(Mat44::sIdentity()).Inversed3x3().GetAxisY().Length();
			float omega = 2.0f * JPH_PI * cFrequency;
			float k = inertia * Square(omega);
			float c = 2.0f * inertia * cDamping * omega;

			// Create spring
			HingeConstraintSettings constraint;
			if (mode == 0)
			{
				// First iteration use stiffness and damping
				constraint.mLimitsSpringSettings.mMode = ESpringMode::StiffnessAndDamping;
				constraint.mLimitsSpringSettings.mStiffness = k;
				constraint.mLimitsSpringSettings.mDamping = c;
			}
			else
			{
				// Second iteration use frequency and damping
				constraint.mLimitsSpringSettings.mMode = ESpringMode::FrequencyAndDamping;
				constraint.mLimitsSpringSettings.mFrequency = cFrequency;
				constraint.mLimitsSpringSettings.mDamping = cDamping;
			}
			constraint.mLimitsMin = constraint.mLimitsMax = 0.0f;
			context.CreateConstraint<HingeConstraint>(Body::sFixedToWorld, body, constraint);

			// Rotate the body to the initial angle
			context.GetBodyInterface().SetRotation(body.GetID(), Quat::sRotation(Vec3::sAxisY(), cInitialAngle), EActivation::Activate);

			// Simulate angular spring
			float angle = cInitialAngle;
			float angular_v = 0.0f;
			uint num_sub_steps = context.GetSystem()->GetPhysicsSettings().mNumSolverSubSteps;
			float dt = context.GetDeltaTime() / num_sub_steps;
			for (int i = 0; i < 120; ++i)
			{
				// Using the equations from page 32 of Soft Constraints: Reinventing The Spring - Erin Catto - GDC 2011 for an implicit euler spring damper
				for (uint s = 0; s < num_sub_steps; ++s)
				{
					angular_v = (angular_v - dt * k / inertia * angle) / (1.0f + dt * c / inertia + Square(dt) * k / inertia);
					angle += angular_v * dt;
				}

				// Run physics simulation
				context.SimulateSingleStep();

				// Decompose body rotation
				Vec3 actual_axis;
				float actual_angle;
				body.GetRotation().GetAxisAngle(actual_axis, actual_angle);
				if (actual_axis.GetY() < 0.0f)
					actual_angle = -actual_angle;

				// Test if simulation matches prediction
				CHECK_APPROX_EQUAL(angle, actual_angle, DegreesToRadians(0.1f));
				CHECK_APPROX_EQUAL(actual_axis.GetX(), 0);
				CHECK_APPROX_EQUAL(actual_axis.GetZ(), 0);
			}
		}
	}

	// Test that a position motor doesn't try to take the shortest path to its target when that path is blocked by the limits
	TEST_CASE("TestHingeMotorWithLimits")
	{
		const float cLimit = DegreesToRadians(170.0f);
		const float cAngle = DegreesToRadians(160.0f);

		for (float sign : { -1.0f, 1.0f })
		{
			PhysicsTestContext c;
			c.ZeroGravity();
			Body &body = c.CreateBox(RVec3::sZero(), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(0.5f));

			HingeConstraintSettings settings;
			settings.mLimitsMin = -cLimit;
			settings.mLimitsMax = cLimit;
			settings.mMotorSettings = MotorSettings(2.0f, 1.0f);
			HingeConstraint &constraint = c.CreateConstraint<HingeConstraint>(Body::sFixedToWorld, body, settings);

			// Start close to one limit and target an angle close to the other limit
			c.GetBodyInterface().SetRotation(body.GetID(), Quat::sRotation(settings.mHingeAxis1, -sign * cAngle), EActivation::Activate);
			CHECK_APPROX_EQUAL(constraint.GetCurrentAngle(), -sign * cAngle, 1.0e-3f);
			constraint.SetTargetAngle(sign * cAngle);
			constraint.SetMotorState(EMotorState::Position);

			c.Simulate(5.0f);
			CHECK_APPROX_EQUAL(constraint.GetCurrentAngle(), sign * cAngle, 0.01f);
		}
	}

	// Test that a position motor moves back into the allowed range when the hinge overshoots a limit and the angle wraps around at +/- PI
	TEST_CASE("TestHingeMotorOvershootLimits")
	{
		struct Test
		{
			float	mLimitsMin;
			float	mLimitsMax;
			float	mLimitsFrequency;
			float	mStartAngle;
			float	mStartVelocity;
			float	mTargetAngle;
		};

		const Test tests[] = {
			{ 0.0f,		180.0f,	0.0f,	180.5f,	0.0f,	90.0f },	// Start outside the limits
			{ 0.0f,		180.0f,	0.0f,	179.0f,	20.0f,	90.0f },	// Overshoot because of velocity
			{ -90.0f,	180.0f,	0.0f,	180.5f,	0.0f,	0.0f },		// Shortest path to target is blocked
			{ 0.0f,		175.0f,	5.0f,	170.0f,	20.0f,	90.0f },	// Overshoot of soft limits
		};

		for (const Test &t : tests)
			for (float sign : { -1.0f, 1.0f })
			{
				INFO("limits: ", t.mLimitsMin, ", ", t.mLimitsMax, " start: ", t.mStartAngle, " sign: ", sign);

				PhysicsTestContext c;
				c.ZeroGravity();
				Body &body = c.CreateBox(RVec3::sZero(), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(0.5f));

				// Mirror the test when sign is negative
				HingeConstraintSettings settings;
				settings.mLimitsMin = DegreesToRadians(sign > 0.0f? t.mLimitsMin : -t.mLimitsMax);
				settings.mLimitsMax = DegreesToRadians(sign > 0.0f? t.mLimitsMax : -t.mLimitsMin);
				settings.mLimitsSpringSettings.mFrequency = t.mLimitsFrequency;
				settings.mLimitsSpringSettings.mDamping = 1.0f;
				settings.mMotorSettings = MotorSettings(2.0f, 1.0f);
				HingeConstraint &constraint = c.CreateConstraint<HingeConstraint>(Body::sFixedToWorld, body, settings);

				c.GetBodyInterface().SetRotation(body.GetID(), Quat::sRotation(settings.mHingeAxis1, sign * DegreesToRadians(t.mStartAngle)), EActivation::Activate);
				body.SetAngularVelocity(sign * t.mStartVelocity * settings.mHingeAxis1);
				constraint.SetTargetAngle(sign * DegreesToRadians(t.mTargetAngle));
				constraint.SetMotorState(EMotorState::Position);

				c.Simulate(5.0f);
				CHECK_APPROX_EQUAL(constraint.GetCurrentAngle(), sign * DegreesToRadians(t.mTargetAngle), 0.01f);
			}
	}
}
