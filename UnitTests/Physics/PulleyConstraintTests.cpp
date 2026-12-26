// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include <Jolt/Physics/Constraints/PulleyConstraint.h>
#include "Layers.h"

TEST_SUITE("PulleyConstraintTests")
{
	// Test a pulley between a static and a dynamic body
	TEST_CASE("TestPulleyStaticVsDynamic")
	{
		for (int static_body = 0; static_body < 2; ++static_body)
		{
			// Memory for the constraint, filled with NaNs to check that the constraint doesn't use uninitialized memory
			alignas(PulleyConstraint) uint8 buffer[sizeof(PulleyConstraint)];
			memset(buffer, 0xff, sizeof(buffer));

			PhysicsTestContext c;

			const RVec3 cPosition1(0, 0, 0);
			const RVec3 cPosition2(10, 0, 0);
			Body &body1 = c.CreateSphere(cPosition1, 0.5f, static_body == 0? EMotionType::Static : EMotionType::Dynamic, EMotionQuality::Discrete, static_body == 0? Layers::NON_MOVING : Layers::MOVING, EActivation::DontActivate);
			Body &body2 = c.CreateSphere(cPosition2, 0.5f, static_body == 1? EMotionType::Static : EMotionType::Dynamic, EMotionQuality::Discrete, static_body == 1? Layers::NON_MOVING : Layers::MOVING, EActivation::DontActivate);

			// The rope has its initial length as maximum length
			PulleyConstraintSettings settings;
			settings.mBodyPoint1 = cPosition1;
			settings.mFixedPoint1 = cPosition1 + Vec3(0, 5, 0);
			settings.mBodyPoint2 = cPosition2;
			settings.mFixedPoint2 = cPosition2 + Vec3(0, 5, 0);
			PulleyConstraint *constraint = new (buffer) PulleyConstraint(body1, body2, settings);
			constraint->SetEmbedded();
			c.GetSystem()->AddConstraint(constraint);

			// The dynamic body should keep hanging at its initial position
			c.GetBodyInterface().ActivateBody(static_body == 0? body2.GetID() : body1.GetID());
			c.Simulate(1.0f);
			CHECK_APPROX_EQUAL(body1.GetPosition(), cPosition1, 1.0e-2f);
			CHECK_APPROX_EQUAL(body2.GetPosition(), cPosition2, 1.0e-2f);

			c.GetSystem()->RemoveConstraint(constraint);
			constraint->~PulleyConstraint();
		}
	}

	// Test a pulley between a kinematic and a dynamic body
	TEST_CASE("TestPulleyKinematicVsDynamic")
	{
		for (int kinematic_body = 0; kinematic_body < 2; ++kinematic_body)
		{
			PhysicsTestContext c;

			// The kinematic body is much lighter than the dynamic body, if its mass is (incorrectly) used then the solver will not converge
			const RVec3 cKinematicPosition(0, 0, 0);
			const RVec3 cDynamicPosition(10, 0, 0);
			Body &kinematic = c.CreateSphere(cKinematicPosition, 0.1f, EMotionType::Kinematic, EMotionQuality::Discrete, Layers::MOVING);
			Body &dynamic = c.CreateSphere(cDynamicPosition, 0.5f, EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING);

			// Attach the rope away from the center of mass of the kinematic body so that its rotation pulls on the rope too
			const Vec3 cKinematicOffset(1, 0, 0);
			const RVec3 cKinematicAttachment = cKinematicPosition + cKinematicOffset;

			// The rope has its initial length as maximum length
			const Vec3 cFixedPointOffset(0, 5, 0);
			const float cRatio = 2.0f;
			PulleyConstraintSettings settings;
			settings.mBodyPoint1 = kinematic_body == 0? cKinematicAttachment : cDynamicPosition;
			settings.mFixedPoint1 = settings.mBodyPoint1 + cFixedPointOffset;
			settings.mBodyPoint2 = kinematic_body == 0? cDynamicPosition : cKinematicAttachment;
			settings.mFixedPoint2 = settings.mBodyPoint2 + cFixedPointOffset;
			settings.mRatio = cRatio;
			c.CreateConstraint<PulleyConstraint>(kinematic_body == 0? kinematic : dynamic, kinematic_body == 0? dynamic : kinematic, settings);

			// Both the linear and the angular velocity move the attachment point down
			const Vec3 cLinearVelocity(0, -0.5f, 0);
			const Vec3 cAngularVelocity(0, 0, -1.0f);
			kinematic.SetLinearVelocity(cLinearVelocity);
			kinematic.SetAngularVelocity(cAngularVelocity);
			const Vec3 cAttachmentVelocity = cLinearVelocity + cAngularVelocity.Cross(cKinematicOffset);
			CHECK_APPROX_EQUAL(cAttachmentVelocity, Vec3(0, -1.5f, 0));

			c.SimulateSingleStep();

			// The kinematic body should not be affected by the constraint
			CHECK(kinematic.GetLinearVelocity() == cLinearVelocity);
			CHECK(kinematic.GetAngularVelocity() == cAngularVelocity);

			// The rope length is length1 + ratio * length2 and should stay constant, so the dynamic body is pulled up
			Vec3 expected_velocity = -cAttachmentVelocity * (kinematic_body == 0? 1.0f / cRatio : cRatio);
			CHECK_APPROX_EQUAL(dynamic.GetLinearVelocity(), expected_velocity, 1.0e-4f);
			CHECK_APPROX_EQUAL(dynamic.GetAngularVelocity(), Vec3::sZero(), 1.0e-4f);
		}
	}
}
