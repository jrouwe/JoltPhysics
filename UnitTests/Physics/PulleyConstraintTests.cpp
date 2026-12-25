// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include <Jolt/Physics/Constraints/PulleyConstraint.h>
#include "Layers.h"

JPH_SUPPRESS_WARNINGS_STD_BEGIN
#include <cstring>
JPH_SUPPRESS_WARNINGS_STD_END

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
}
