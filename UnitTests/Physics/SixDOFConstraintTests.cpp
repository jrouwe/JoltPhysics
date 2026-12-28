// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include "Layers.h"

TEST_SUITE("SixDOFConstraintTests")
{
	// Test if the 6DOF constraint can be used to create a spring
	TEST_CASE("TestSixDOFSpring")
	{
		// Configuration of the spring
		const float cFrequency = 2.0f;
		const float cDamping = 0.1f;

		// Test all permutations of axis
		for (uint spring_axis = 0b001; spring_axis <= 0b111; ++spring_axis)
		{
			// Test all spring modes
			for (int mode = 0; mode < 2; ++mode)
			{
				const RVec3 cInitialPosition(10.0f * (spring_axis & 1), 8.0f * (spring_axis & 2), 6.0f * (spring_axis & 4));

				// Create a sphere
				PhysicsTestContext context;
				context.ZeroGravity();
				Body& body = context.CreateSphere(cInitialPosition, 0.5f, EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING);
				body.GetMotionProperties()->SetLinearDamping(0.0f);

				// Calculate stiffness and damping of spring
				float m = 1.0f / body.GetMotionProperties()->GetInverseMass();
				float omega = 2.0f * JPH_PI * cFrequency;
				float k = m * Square(omega);
				float c = 2.0f * m * cDamping * omega;

				// Create spring
				SixDOFConstraintSettings constraint;
				constraint.mPosition2 = cInitialPosition;
				for (int axis = 0; axis < 3; ++axis)
				{
					// Check if this axis is supposed to be a spring
					if (((1 << axis) & spring_axis) != 0)
					{
						if (mode == 0)
						{
							// First iteration use stiffness and damping
							constraint.mLimitsSpringSettings[axis].mMode = ESpringMode::StiffnessAndDamping;
							constraint.mLimitsSpringSettings[axis].mStiffness = k;
							constraint.mLimitsSpringSettings[axis].mDamping = c;
						}
						else
						{
							// Second iteration use frequency and damping
							constraint.mLimitsSpringSettings[axis].mMode = ESpringMode::FrequencyAndDamping;
							constraint.mLimitsSpringSettings[axis].mFrequency = cFrequency;
							constraint.mLimitsSpringSettings[axis].mDamping = cDamping;
						}
						constraint.mLimitMin[axis] = constraint.mLimitMax[axis] = 0.0f;
					}
				}
				context.CreateConstraint<SixDOFConstraint>(Body::sFixedToWorld, body, constraint);

				// Simulate spring
				RVec3 x = cInitialPosition;
				Vec3 v = Vec3::sZero();
				float dt = context.GetDeltaTime();
				for (int i = 0; i < 120; ++i)
				{
					// Using the equations from page 32 of Soft Constraints: Reinventing The Spring - Erin Catto - GDC 2011 for an implicit euler spring damper
					for (int axis = 0; axis < 3; ++axis)
						if (((1 << axis) & spring_axis) != 0) // Only update velocity for axis where there is a spring
							v.SetComponent(axis, (v[axis] - dt * k / m * float(x[axis])) / (1.0f + dt * c / m + Square(dt) * k / m));
					x += v * dt;

					// Run physics simulation
					context.SimulateSingleStep();

					// Test if simulation matches prediction
					CHECK_APPROX_EQUAL(x, body.GetPosition(), 1.0e-5_r);
				}
			}
		}
	}

	// Test that a velocity motor with damping-only SpringSettings acts as a soft, mass-normalized
	// acceleration-mode drive: a = -damping * v_err. Velocity follows v_new = (v_old + dt * c * v_target) / (1 + dt * c)
	// independently of body mass/inertia. Exercises both translational and rotational motor paths and both spring modes
	TEST_CASE("TestSixDOFMotorVelocityAcceleration")
	{
		const float cDamping = 4.0f;
		const float cTargetVelocity = 5.0f;

		// Cover all translation and rotation motor axes
		for (int axis = 0; axis < 6; ++axis)
		{
			const bool is_rotation = axis >= 3;

			// Run against two sphere sizes; identical motion curves prove mass/inertia independence
			for (float radius : { 0.5f, 1.0f })
			{
				PhysicsTestContext context;
				context.ZeroGravity();
				Body &body = context.CreateSphere(RVec3::sZero(), radius, EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING);
				body.GetMotionProperties()->SetLinearDamping(0.0f);
				body.GetMotionProperties()->SetAngularDamping(0.0f);

				SixDOFConstraintSettings settings;
				settings.mPosition1 = settings.mPosition2 = RVec3::sZero();
				settings.mMotorSettings[axis].mSpringSettings = SpringSettings(ESpringMode::MassNormalizedStiffnessAndDamping, 0.0f, cDamping);
				SixDOFConstraint &constraint = context.CreateConstraint<SixDOFConstraint>(Body::sFixedToWorld, body, settings);
				constraint.SetMotorState((SixDOFConstraintSettings::EAxis)axis, EMotorState::PositionAndVelocity);
				Vec3 target = Vec3::sZero();
				target.SetComponent(axis % 3, cTargetVelocity);
				if (is_rotation)
					constraint.SetTargetAngularVelocityCS(target);
				else
					constraint.SetTargetVelocityCS(target);

				// Predicted velocity. Implicit Euler soft-constraint form from 'Soft Constraints: Reinventing
				// The Spring' - Erin Catto - GDC 2011 (page 32), k = 0 limit, mass-normalized damping c:
				// v_new = (v_old + dt * c * v_target) / (1 + dt * c)
				float v = 0.0f;
				float dt = context.GetDeltaTime();
				for (int i = 0; i < 120; ++i)
				{
					v = (v + dt * cDamping * cTargetVelocity) / (1.0f + dt * cDamping);
					context.SimulateSingleStep();
					Vec3 expected = Vec3::sZero();
					expected.SetComponent(axis % 3, v);
					Vec3 actual = is_rotation? body.GetAngularVelocity() : body.GetLinearVelocity();
					CHECK_APPROX_EQUAL(expected, actual, 1.0e-5f);
				}
			}
		}
	}

	// Test combination of locked rotation axis with a 6DOF constraint
	TEST_CASE("TestSixDOFLockedRotation")
	{
		PhysicsTestContext context;
		BodyInterface &bi = context.GetBodyInterface();
		PhysicsSystem *system = context.GetSystem();

		RefConst<Shape> box_shape = new BoxShape(Vec3::sReplicate(1.0f));

		// Static 'anchor' body
		BodyCreationSettings settings1(box_shape, RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING);
		Body &body1 = *bi.CreateBody(settings1);
		bi.AddBody(body1.GetID(), EActivation::Activate);

		// Dynamic body that cannot rotate around X and Y
		const RVec3 position2(3, 0, 0);
		const Quat rotation2 = Quat::sIdentity();
		BodyCreationSettings settings2(box_shape, position2, rotation2, EMotionType::Dynamic, Layers::MOVING);
		settings2.mAllowedDOFs = EAllowedDOFs::RotationZ | EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY | EAllowedDOFs::TranslationZ;
		Body &body2 = *bi.CreateBody(settings2);
		bi.AddBody(body2.GetID(), EActivation::Activate);

		// Lock all 6 axis with a 6DOF constraint
		SixDOFConstraintSettings six_dof;
		six_dof.MakeFixedAxis(SixDOFConstraintSettings::EAxis::TranslationX);
		six_dof.MakeFixedAxis(SixDOFConstraintSettings::EAxis::TranslationY);
		six_dof.MakeFixedAxis(SixDOFConstraintSettings::EAxis::TranslationZ);
		six_dof.MakeFixedAxis(SixDOFConstraintSettings::EAxis::RotationX);
		six_dof.MakeFixedAxis(SixDOFConstraintSettings::EAxis::RotationY);
		six_dof.MakeFixedAxis(SixDOFConstraintSettings::EAxis::RotationZ);
		system->AddConstraint(six_dof.Create(body1, body2));

		context.Simulate(1.0f);

		// Check that body didn't rotate
		CHECK_APPROX_EQUAL(body2.GetPosition(), position2, 5.0e-3f);
		CHECK_APPROX_EQUAL(body2.GetRotation(), rotation2, 5.0e-3f);
	}

	// Tests saving and restoring spring settings of a 6DOF constraint
	TEST_CASE("TestSixDOFLimitsSpringSettings")
	{
		using EAxis = SixDOFConstraint::EAxis;

		PhysicsTestContext context;
		Body &body = context.CreateSphere(RVec3::sZero(), 0.5f, EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING);

		SixDOFConstraintSettings settings;
		for (EAxis axis : { EAxis::TranslationX, EAxis::TranslationY, EAxis::TranslationZ })
			settings.SetLimitedAxis(axis, -1.0f, 1.0f);
		settings.mLimitsSpringSettings[EAxis::TranslationX] = SpringSettings(ESpringMode::FrequencyAndDamping, 2.0f, 0.5f);
		settings.mLimitsSpringSettings[EAxis::TranslationY] = SpringSettings(ESpringMode::StiffnessAndDamping, 100.0f, 10.0f);
		SixDOFConstraint &constraint = context.CreateConstraint<SixDOFConstraint>(Body::sFixedToWorld, body, settings);
		constraint.SetLimitsSpringSettings(EAxis::TranslationZ, SpringSettings(ESpringMode::MassNormalizedStiffnessAndDamping, 25.0f, 4.0f));

		// Recreate the constraint with its current spring settings
		Ref<ConstraintSettings> saved = constraint.GetConstraintSettings();
		SixDOFConstraint &copy = context.CreateConstraint<SixDOFConstraint>(Body::sFixedToWorld, body, *StaticCast<SixDOFConstraintSettings>(saved));
		for (EAxis axis : { EAxis::TranslationX, EAxis::TranslationY, EAxis::TranslationZ })
		{
			const SpringSettings &original = constraint.GetLimitsSpringSettings(axis);
			const SpringSettings &restored = copy.GetLimitsSpringSettings(axis);
			CHECK(restored.mMode == original.mMode);
			CHECK(restored.mFrequency == original.mFrequency);
			CHECK(restored.mDamping == original.mDamping);
		}
	}

	// Test a constraint that fixes the translation at an offset from the constraint position
	TEST_CASE("TestSixDOFFixedTranslationWithOffset")
	{
		PhysicsTestContext c;
		c.ZeroGravity();

		// Body 1 rotates around Z
		Body &body1 = c.CreateBox(RVec3::sZero(), Quat::sIdentity(), EMotionType::Kinematic, EMotionQuality::Discrete, Layers::NON_MOVING, Vec3::sReplicate(0.1f));
		body1.SetAngularVelocity(Vec3(0, 0, 1));

		// Body 2 is fixed at an offset of (2, 0, 0) in the space of body 1
		const Vec3 cOffset(2, 0, 0);
		Body &body2 = c.CreateBox(RVec3(cOffset), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(0.1f));
		body2.GetMotionProperties()->SetLinearDamping(0.0f);
		SixDOFConstraintSettings settings;
		settings.mSpace = EConstraintSpace::LocalToBodyCOM;
		for (int i = 0; i < 3; ++i)
			settings.mLimitMin[i] = settings.mLimitMax[i] = cOffset[i];
		c.CreateConstraint<SixDOFConstraint>(body1, body2, settings);

		// Body 2 should get the velocity of the point on body 1 that it is attached to
		c.SimulateSingleStep();
		CHECK_APPROX_EQUAL(body2.GetLinearVelocity(), Vec3(0, 0, 1).Cross(cOffset), 1.0e-4f);

		// Body 2 should keep following body 1
		c.Simulate(1.0f);
		CHECK_APPROX_EQUAL(body2.GetPosition(), body1.GetPosition() + body1.GetRotation() * cOffset, 0.01f);
	}

	// Test that friction works on an axis that was fixed at the time that the constraint was created
	TEST_CASE("TestSixDOFFrictionAfterFreeingAxis")
	{
		PhysicsTestContext c;
		c.ZeroGravity();
		Body &body = c.CreateBox(RVec3::sZero(), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(0.5f));
		body.GetMotionProperties()->SetLinearDamping(0.0f);
		body.GetMotionProperties()->SetAngularDamping(0.0f);

		// Everything fixed, but with friction
		SixDOFConstraintSettings settings;
		for (int i = 0; i < SixDOFConstraintSettings::EAxis::Num; ++i)
		{
			settings.MakeFixedAxis(SixDOFConstraintSettings::EAxis(i));
			settings.mMaxFriction[i] = 1.0e6f;
		}
		SixDOFConstraint &constraint = c.CreateConstraint<SixDOFConstraint>(Body::sFixedToWorld, body, settings);

		// Free up translation X and rotation X
		constraint.SetTranslationLimits(Vec3(-FLT_MAX, 0, 0), Vec3(FLT_MAX, 0, 0));
		constraint.SetRotationLimits(Vec3(-JPH_PI, 0, 0), Vec3(JPH_PI, 0, 0));

		// The friction is high enough to stop the body immediately
		body.SetLinearVelocity(Vec3(1, 0, 0));
		body.SetAngularVelocity(Vec3(1, 0, 0));
		c.SimulateSingleStep();
		CHECK_APPROX_EQUAL(body.GetLinearVelocity(), Vec3::sZero(), 1.0e-4f);
		CHECK_APPROX_EQUAL(body.GetAngularVelocity(), Vec3::sZero(), 1.0e-4f);
	}

	// Test that a body that is pushed into a corner of the pyramid shaped swing limits comes to rest in that corner
	TEST_CASE("TestSixDOFPyramidSwingLimitCorner")
	{
		const float cTwistLimit = DegreesToRadians(10.0f);
		const float cSwingYLimit = DegreesToRadians(30.0f);
		const float cSwingZLimit = DegreesToRadians(45.0f);

		// Test all corners of the pyramid
		for (float sign_y : { -1.0f, 1.0f })
			for (float sign_z : { -1.0f, 1.0f })
			{
				PhysicsTestContext context;
				context.ZeroGravity();

				// Create a limb that is attached at one of its ends
				const Vec3 cHalfExtent(0.2f, 0.05f, 0.05f);
				Body &body = context.CreateBox(RVec3(cHalfExtent.GetX(), 0, 0), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, cHalfExtent);
				body.GetMotionProperties()->SetLinearDamping(0.0f);
				body.GetMotionProperties()->SetAngularDamping(0.0f);

				SixDOFConstraintSettings settings;
				settings.mSwingType = ESwingType::Pyramid;
				settings.MakeFixedAxis(SixDOFConstraintSettings::EAxis::TranslationX);
				settings.MakeFixedAxis(SixDOFConstraintSettings::EAxis::TranslationY);
				settings.MakeFixedAxis(SixDOFConstraintSettings::EAxis::TranslationZ);
				settings.SetLimitedAxis(SixDOFConstraintSettings::EAxis::RotationX, -cTwistLimit, cTwistLimit);
				settings.SetLimitedAxis(SixDOFConstraintSettings::EAxis::RotationY, -cSwingYLimit, cSwingYLimit);
				settings.SetLimitedAxis(SixDOFConstraintSettings::EAxis::RotationZ, -cSwingZLimit, cSwingZLimit);
				context.CreateConstraint<SixDOFConstraint>(Body::sFixedToWorld, body, settings);

				// Push the body into the corner with a constant torque
				const Vec3 cTorque(0, 20.0f * sign_y, 10.0f * sign_z);
				for (int step = 0; step < 300; ++step)
				{
					context.GetBodyInterface().AddTorque(body.GetID(), cTorque);
					context.SimulateSingleStep();
				}

				// Check that the body is in the corner
				Quat swing, twist;
				body.GetRotation().GetSwingTwist(swing, twist);
				CHECK_APPROX_EQUAL(2.0f * ATan(swing.GetY() / swing.GetW()), sign_y * cSwingYLimit, 1.0e-3f);
				CHECK_APPROX_EQUAL(2.0f * ATan(swing.GetZ() / swing.GetW()), sign_z * cSwingZLimit, 1.0e-3f);

				// Check that the body is at rest
				CHECK_APPROX_EQUAL(body.GetAngularVelocity(), Vec3::sZero(), 1.0e-3f);
			}
	}
}
