// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include "Layers.h"
#include "LoggingContactListener.h"
#include "LoggingBodyActivationListener.h"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>

TEST_SUITE("MotionQualityLinearCastTests")
{
	static const float cBoxExtent = 0.5f;
	static const float cFrequency = 60.0f;
	static const Vec3 cVelocity(2.0f * cFrequency, 0, 0); // High enough velocity to step 2 meters in a single simulation step
	static const RVec3 cPos1(-1, 0, 0);
	static const RVec3 cPos2(1, 0, 0);

	// Two boxes colliding in the center, each has enough velocity to tunnel though in 1 step
	TEST_CASE("TestDiscreteBoxVsDiscreteBox")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);

		Body &box1 = c.CreateBox(cPos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box1.SetLinearVelocity(cVelocity);

		// Test that the inner radius of the box makes sense (used internally by linear cast)
		CHECK_APPROX_EQUAL(box1.GetShape()->GetInnerRadius(), cBoxExtent);

		Body &box2 = c.CreateBox(cPos2, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box2.SetLinearVelocity(-cVelocity);

		c.SimulateSingleStep();

		// No collisions should be reported and the bodies should have moved according to their velocity (tunneling through each other)
		CHECK(listener.GetEntryCount() == 0);
		CHECK_APPROX_EQUAL(box1.GetPosition(), cPos1 + cVelocity / cFrequency);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), cVelocity);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), cPos2 - cVelocity / cFrequency);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), -cVelocity);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
	}

	TEST_CASE("TestLinearCastMirroredBox")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		// Mirror the longest axis. Using its signed scale would make the linear cast threshold larger than the entire step.
		Ref<ScaledShapeSettings> shape = new ScaledShapeSettings(new BoxShapeSettings(Vec3::sReplicate(cBoxExtent)), Vec3(0.5f, -8, 1));
		Body &box = c.CreateBody(shape, cPos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, EActivation::Activate);
		CHECK_APPROX_EQUAL(box.GetShape()->GetInnerRadius(), 0.5f * cBoxExtent);
		box.SetLinearVelocity(cVelocity);

		// The box should stop at the wall instead of tunneling through it
		const float cWallHalfThickness = 0.1f;
		c.CreateBox(RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, EMotionQuality::Discrete, Layers::NON_MOVING, Vec3(cWallHalfThickness, 5, 1));
		c.SimulateSingleStep();

		CHECK_APPROX_EQUAL(box.GetPosition(), RVec3(-cWallHalfThickness - 0.5f * cBoxExtent, 0, 0), c.GetSystem()->GetPhysicsSettings().mPenetrationSlop);
	}

	// Two boxes colliding in the center, each has enough velocity to step over the other in 1 step, restitution = 1
	TEST_CASE("TestLinearCastBoxVsLinearCastBoxElastic")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		const float cPenetrationSlop = c.GetSystem()->GetPhysicsSettings().mPenetrationSlop;

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);

		Body &box1 = c.CreateBox(cPos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box1.SetLinearVelocity(cVelocity);
		box1.SetRestitution(1.0f);

		Body &box2 = c.CreateBox(cPos2, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box2.SetLinearVelocity(-cVelocity);
		box2.SetRestitution(1.0f);

		c.SimulateSingleStep();

		// The bodies should have collided and the velocities reversed
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Add, box1.GetID(), box2.GetID()));
		CHECK_APPROX_EQUAL(box1.GetPosition(), RVec3(-cBoxExtent, 0, 0), cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), -cVelocity, 1.0e-5f);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), RVec3(cBoxExtent, 0, 0), cPenetrationSlop);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), cVelocity, 1.0e-5f);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());

		listener.Clear();
		c.SimulateSingleStep();

		// In the second step the bodies should have moved away, but since they were initially overlapping we should have a contact persist callback
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Persist, box1.GetID(), box2.GetID()));
		CHECK_APPROX_EQUAL(box1.GetPosition(), RVec3(-cBoxExtent, 0, 0) - cVelocity / cFrequency, cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), -cVelocity, 1.0e-5f);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), RVec3(cBoxExtent, 0, 0) + cVelocity / cFrequency, cPenetrationSlop);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), cVelocity, 1.0e-5f);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());

		listener.Clear();
		c.SimulateSingleStep();

		// In the third step the bodies have separated and a contact remove callback should have been received
		CHECK(listener.GetEntryCount() == 1);
		CHECK(listener.Contains(LoggingContactListener::EType::Remove, box1.GetID(), box2.GetID()));
		CHECK_APPROX_EQUAL(box1.GetPosition(), RVec3(-cBoxExtent, 0, 0) - 2.0f * cVelocity / cFrequency, cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), -cVelocity, 1.0e-5f);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), RVec3(cBoxExtent, 0, 0) + 2.0f * cVelocity / cFrequency, cPenetrationSlop);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), cVelocity, 1.0e-5f);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
	}

	// Two boxes colliding in the center, each has enough velocity to step over the other in 1 step, restitution = 0
	TEST_CASE("TestLinearCastBoxVsLinearCastBoxInelastic")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		const float cPenetrationSlop = c.GetSystem()->GetPhysicsSettings().mPenetrationSlop;

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);

		Body &box1 = c.CreateBox(cPos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box1.SetLinearVelocity(cVelocity);

		Body &box2 = c.CreateBox(cPos2, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box2.SetLinearVelocity(-cVelocity);

		c.SimulateSingleStep();

		// The bodies should have collided and both are stopped
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Add, box1.GetID(), box2.GetID()));
		CHECK_APPROX_EQUAL(box1.GetPosition(), RVec3(-cBoxExtent, 0, 0), cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), Vec3::sZero(), 1.0e-5f);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), RVec3(cBoxExtent, 0, 0), cPenetrationSlop);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), Vec3::sZero(), 1.0e-5f);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());

		// The bodies should persist to contact as they are not moving
		for (int i = 0; i < 10; ++i)
		{
			listener.Clear();
			c.SimulateSingleStep();

			if (i == 0)
			{
				// Only in the first step we will receive a validate callback since after this step the contact cache will be used
				CHECK(listener.GetEntryCount() == 2);
				CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
			}
			else
				CHECK(listener.GetEntryCount() == 1);
			CHECK(listener.Contains(LoggingContactListener::EType::Persist, box1.GetID(), box2.GetID()));
			CHECK_APPROX_EQUAL(box1.GetPosition(), RVec3(-cBoxExtent, 0, 0), cPenetrationSlop);
			CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), Vec3::sZero(), 1.0e-5f);
			CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
			CHECK_APPROX_EQUAL(box2.GetPosition(), RVec3(cBoxExtent, 0, 0), cPenetrationSlop);
			CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), Vec3::sZero(), 1.0e-5f);
			CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
		}
	}

	// Two boxes colliding in the center, linear cast vs inactive linear cast
	TEST_CASE("TestLinearCastBoxVsInactiveLinearCastBox")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		const float cPenetrationSlop = c.GetSystem()->GetPhysicsSettings().mPenetrationSlop;

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);
		LoggingBodyActivationListener activation;
		c.GetSystem()->SetBodyActivationListener(&activation);

		Body &box1 = c.CreateBox(cPos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box1.SetLinearVelocity(cVelocity);

		Body &box2 = c.CreateBox(cPos2, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent), EActivation::DontActivate);
		CHECK(!box2.IsActive());

		c.SimulateSingleStep();

		// The bodies should have collided and body 2 should be activated, have velocity, but not moved in this step
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Add, box1.GetID(), box2.GetID()));
		Vec3 new_velocity = 0.5f * cVelocity;
		CHECK_APPROX_EQUAL(box1.GetPosition(), cPos2 - Vec3(2.0f * cBoxExtent, 0, 0), cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), cPos2);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
		CHECK(box2.IsActive());
		CHECK(activation.Contains(LoggingBodyActivationListener::EType::Activated, box2.GetID()));

		listener.Clear();
		c.SimulateSingleStep();

		// In the next step body 2 should have started to move
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Persist, box1.GetID(), box2.GetID()));
		CHECK_APPROX_EQUAL(box1.GetPosition(), cPos2 - Vec3(2.0f * cBoxExtent, 0, 0) + new_velocity / cFrequency, cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), cPos2 + new_velocity / cFrequency);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
	}

	// Two boxes colliding in the center, linear cast vs inactive discrete
	TEST_CASE("TestLinearCastBoxVsInactiveDiscreteBox")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		const float cPenetrationSlop = c.GetSystem()->GetPhysicsSettings().mPenetrationSlop;

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);
		LoggingBodyActivationListener activation;
		c.GetSystem()->SetBodyActivationListener(&activation);

		Body &box1 = c.CreateBox(cPos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box1.SetLinearVelocity(cVelocity);

		Body &box2 = c.CreateBox(cPos2, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(cBoxExtent), EActivation::DontActivate);
		CHECK(!box2.IsActive());

		c.SimulateSingleStep();

		// The bodies should have collided and body 2 should be activated, have velocity, but not moved in this step
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Add, box1.GetID(), box2.GetID()));
		Vec3 new_velocity = 0.5f * cVelocity;
		CHECK_APPROX_EQUAL(box1.GetPosition(), cPos2 - Vec3(2.0f * cBoxExtent, 0, 0), cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), cPos2);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
		CHECK(box2.IsActive());
		CHECK(activation.Contains(LoggingBodyActivationListener::EType::Activated, box2.GetID()));

		listener.Clear();
		c.SimulateSingleStep();

		// In the next step body 2 should have started to move
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Persist, box1.GetID(), box2.GetID()));
		CHECK_APPROX_EQUAL(box1.GetPosition(), cPos2 - Vec3(2.0f * cBoxExtent, 0, 0) + new_velocity / cFrequency, cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), cPos2 + new_velocity / cFrequency);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
	}

	// Two boxes colliding under an angle, linear cast vs inactive discrete
	TEST_CASE("TestLinearCastBoxVsInactiveDiscreteBoxAngled")
	{
		const Vec3 cAngledOffset1(1, 0, -2);
		const Vec3 cAngledVelocity = -cFrequency * 2 * cAngledOffset1;

		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		const float cPenetrationSlop = c.GetSystem()->GetPhysicsSettings().mPenetrationSlop;

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);
		LoggingBodyActivationListener activation;
		c.GetSystem()->SetBodyActivationListener(&activation);

		// Make sure box1 exactly hits the face of box2 in the center
		RVec3 pos1 = RVec3(2.0f * cBoxExtent, 0, 0) + cAngledOffset1;
		Body &box1 = c.CreateBox(pos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box1.SetLinearVelocity(cAngledVelocity);
		box1.SetRestitution(1.0f);
		box1.SetFriction(0.0f);

		Body &box2 = c.CreateBox(RVec3::sZero(), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(cBoxExtent), EActivation::DontActivate);
		box2.SetRestitution(1.0f);
		box2.SetFriction(0.0f);
		CHECK(!box2.IsActive());

		c.SimulateSingleStep();

		// The bodies should have collided and body 2 should be activated, have inherited the x velocity of body 1, but not moved in this step. Body 1 should have lost all of its velocity in x direction.
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Add, box1.GetID(), box2.GetID()));
		Vec3 new_velocity1 = Vec3(0, 0, cAngledVelocity.GetZ());
		Vec3 new_velocity2 = Vec3(cAngledVelocity.GetX(), 0, 0);
		CHECK_APPROX_EQUAL(box1.GetPosition(), RVec3(2.0f * cBoxExtent, 0, 0), 2.3f * cPenetrationSlop); // We're moving 2x as fast in the z direction and the slop is allowed in x direction: sqrt(1^2 + 2^2) ~ 2.3
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), new_velocity1, 1.0e-4f);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero(), 2.0e-4f);
		CHECK_APPROX_EQUAL(box2.GetPosition(), RVec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), new_velocity2, 1.0e-4f);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero(), 2.0e-4f);
		CHECK(box2.IsActive());
		CHECK(activation.Contains(LoggingBodyActivationListener::EType::Activated, box2.GetID()));
	}

	// Two boxes colliding in the center, linear cast vs fast moving discrete, should tunnel through because all discrete bodies are moved before linear cast bodies are tested
	TEST_CASE("TestLinearCastBoxVsFastDiscreteBox")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);

		Body &box1 = c.CreateBox(cPos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box1.SetLinearVelocity(cVelocity);

		Body &box2 = c.CreateBox(cPos2, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box2.SetLinearVelocity(-cVelocity);

		c.SimulateSingleStep();

		// No collisions should be reported and the bodies should have moved according to their velocity (tunneling through each other)
		CHECK(listener.GetEntryCount() == 0);
		CHECK_APPROX_EQUAL(box1.GetPosition(), cPos1 + cVelocity / cFrequency);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), cVelocity);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), cPos2 - cVelocity / cFrequency);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), -cVelocity);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
	}

	// Two boxes colliding in the center, linear cast vs moving discrete, discrete is slow enough not to tunnel through linear cast body
	TEST_CASE("TestLinearCastBoxVsSlowDiscreteBox")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		const float cPenetrationSlop = c.GetSystem()->GetPhysicsSettings().mPenetrationSlop;

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);

		Body &box1 = c.CreateBox(cPos1, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box1.SetLinearVelocity(cVelocity);

		// In 1 step it should move -0.1 meter on the X axis
		const Vec3 cBox2Velocity = Vec3(-0.1f * cFrequency, 0, 0);

		Body &box2 = c.CreateBox(cPos2, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box2.SetLinearVelocity(cBox2Velocity);

		c.SimulateSingleStep();

		// The bodies should have collided and body 2 should have moved according to its discrete step
		CHECK(listener.GetEntryCount() == 2);
		CHECK(listener.Contains(LoggingContactListener::EType::Validate, box1.GetID(), box2.GetID()));
		CHECK(listener.Contains(LoggingContactListener::EType::Add, box1.GetID(), box2.GetID()));
		RVec3 new_pos2 = cPos2 + cBox2Velocity / cFrequency;
		Vec3 new_velocity = 0.5f * (cVelocity + cBox2Velocity);
		CHECK_APPROX_EQUAL(box1.GetPosition(), new_pos2 - Vec3(2.0f * cBoxExtent, 0, 0), cPenetrationSlop);
		CHECK_APPROX_EQUAL(box1.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box1.GetAngularVelocity(), Vec3::sZero());
		CHECK_APPROX_EQUAL(box2.GetPosition(), new_pos2);
		CHECK_APPROX_EQUAL(box2.GetLinearVelocity(), new_velocity);
		CHECK_APPROX_EQUAL(box2.GetAngularVelocity(), Vec3::sZero());
	}

	// Many linear cast boxes hitting inactive boxes, so that these are activated in more than one batch while the CCD contacts are resolved, then one of them is hit again
	TEST_CASE("TestLinearCastBoxesVsManyInactiveDiscreteBoxes")
	{
		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		// Register listener
		LoggingContactListener listener;
		c.GetSystem()->SetContactListener(&listener);

		// More inactive boxes than are activated in one batch (64), each hit halfway through the step
		constexpr int cNumBoxes = 65;
		Array<Body *> inactive;
		for (int i = 0; i < cNumBoxes; ++i)
		{
			Vec3 offset(0, 0, 2.0f * i);

			Body &box1 = c.CreateBox(cPos1 + offset, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
			box1.SetLinearVelocity(cVelocity);

			Body &box2 = c.CreateBox(cPos2 + offset, Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3::sReplicate(cBoxExtent), EActivation::DontActivate);
			CHECK(!box2.IsActive());
			inactive.push_back(&box2);
		}

		// A linear cast box that hits the first of them from the other side later in the step, when it has already been activated
		Body &box3 = c.CreateBox(cPos2 + Vec3(2.5f, 0, 0), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, Vec3::sReplicate(cBoxExtent));
		box3.SetLinearVelocity(-cVelocity);

		c.SimulateSingleStep();

		// All boxes have been activated and the last one hit the first box, which has no CCD body
		for (const Body *box2 : inactive)
			CHECK(box2->IsActive());
		CHECK(listener.Contains(LoggingContactListener::EType::Add, box3.GetID(), inactive[0]->GetID()));
		Vec3 new_velocity = -0.25f * cVelocity;
		CHECK_APPROX_EQUAL(box3.GetLinearVelocity(), new_velocity, 1.0e-5f);
		CHECK_APPROX_EQUAL(inactive[0]->GetLinearVelocity(), new_velocity, 1.0e-5f);
	}

	// A box that lands flat on two static bodies with level tops hits both at the same fraction.
	// Which of the two is taken as the hit must not depend on the order in which they were added to
	// the physics system, as long as their body IDs are the same.
	TEST_CASE("TestLinearCastHitIndependentOfBodyAddOrder")
	{
		struct Result
		{
			RVec3	mPosition;
			Quat	mRotation;
			Vec3	mLinearVelocity;
			Vec3	mAngularVelocity;
		};

		auto simulate = [](bool inFloorFirst) {
			const BodyID cFloorID(0), cStripID(1), cBoxID(2);

			PhysicsTestContext c(1.0f / cFrequency, 1);
			BodyInterface &bi = c.GetBodyInterface();

			// A large floor and a narrow strip lying in it, both with their top at Y = 0
			BodyCreationSettings floor(new BoxShape(Vec3(100.0f, 1.0f, 100.0f)), RVec3(0, -1, 0), Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING);
			BodyCreationSettings strip(new BoxShape(Vec3(8.0f, 1.0f, 0.5f)), RVec3(0, -1, 0.5_r), Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING);
			if (inFloorFirst)
			{
				bi.AddBody(bi.CreateBodyWithID(cFloorID, floor)->GetID(), EActivation::DontActivate);
				bi.AddBody(bi.CreateBodyWithID(cStripID, strip)->GetID(), EActivation::DontActivate);
			}
			else
			{
				bi.AddBody(bi.CreateBodyWithID(cStripID, strip)->GetID(), EActivation::DontActivate);
				bi.AddBody(bi.CreateBodyWithID(cFloorID, floor)->GetID(), EActivation::DontActivate);
			}

			// A flat box that lies across the edge of the strip, moving down fast enough to be cast
			BodyCreationSettings box(new BoxShape(Vec3(1.0f, 0.1f, 0.3f)), RVec3(0, 3.75_r, 1), Quat::sRotation(Vec3::sAxisY(), 0.6f), EMotionType::Dynamic, Layers::MOVING);
			box.mMotionQuality = EMotionQuality::LinearCast;
			box.mLinearVelocity = Vec3(0, -9.0f, 0);
			Body &body = *bi.CreateBodyWithID(cBoxID, box);
			bi.AddBody(body.GetID(), EActivation::Activate);

			c.Simulate(2.0f);

			return Result { body.GetPosition(), body.GetRotation(), body.GetLinearVelocity(), body.GetAngularVelocity() };
		};

		Result floor_first = simulate(true);
		Result strip_first = simulate(false);

		// The box has landed
		CHECK(floor_first.mPosition.GetY() < 0.2_r);

		// The results must be bitwise identical
		CHECK(floor_first.mPosition == strip_first.mPosition);
		CHECK(floor_first.mRotation == strip_first.mRotation);
		CHECK(floor_first.mLinearVelocity == strip_first.mLinearVelocity);
		CHECK(floor_first.mAngularVelocity == strip_first.mAngularVelocity);
	}

#ifdef JPH_DOUBLE_PRECISION
	// Test that a small fast moving sphere doesn't tunnel through another small sphere far from the origin due to rounding of the bounding boxes
	TEST_CASE("TestLinearCastLargeCoordinates")
	{
		constexpr float cRadius = 0.05f;
		constexpr float cSpeed = 200.0f; // Moves 3.3 m per step

		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();
		BodyInterface &bi = c.GetBodyInterface();
		BodyID target_id = c.CreateSphere(RVec3::sZero(), cRadius, EMotionType::Static, EMotionQuality::Discrete, Layers::NON_MOVING, EActivation::DontActivate).GetID();
		Body &body = c.CreateSphere(RVec3(10, 0, 0), cRadius, EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING, EActivation::Activate);
		body.GetMotionProperties()->SetLinearDamping(0.0f);

		UnitTestRandom random;
		uniform_real_distribution<float> zero_to_one(0.0f, 1.0f);

		int num_misses = 0;
		for (int i = 0; i < 2000; ++i)
		{
			// Draw the random numbers in separate statements so that the order is the same for all compilers
			Vec3 center_direction = Vec3::sRandom(random);
			Vec3 center_offset = Vec3::sRandom(random);
			Vec3 direction = Vec3::sRandom(random);
			Vec3 aim_direction = Vec3::sRandom(random);
			float aim_distance = cRadius * zero_to_one(random); // Half of the combined radius, so that we don't test grazing hits
			float distance = 1.0f + 1.5f * zero_to_one(random); // Start separated but close enough to hit within one step

			// Place the target at a random location at earth radius, float spacing is up to 0.5 m here
			RVec3 center = 6378137.0 * RVec3(center_direction) + RVec3(center_offset);
			bi.SetPosition(target_id, center, EActivation::DontActivate);

			// Shoot the sphere at the target
			Vec3 velocity = cSpeed * direction;
			bi.SetPositionRotationAndVelocity(body.GetID(), center + aim_distance * aim_direction - distance * direction, Quat::sIdentity(), velocity, Vec3::sZero());
			bi.ActivateBody(body.GetID());

			// Make sure the bounds in the broad phase fit tightly
			c.GetSystem()->OptimizeBroadPhase();

			c.SimulateSingleStep();

			// If the velocity didn't change we tunneled through the target
			if (body.GetLinearVelocity().IsClose(velocity, 1.0e-2f))
				++num_misses;
		}
		CHECK(num_misses == 0);
	}
#endif // JPH_DOUBLE_PRECISION

	// Test a fast body hitting a body with motion quality linear cast that is moving too slow to require a cast
	TEST_CASE("TestLinearCastVsLinearCastBelowThreshold")
	{
		const float cRadius = 0.5f;

		for (float slow_step : { 0.35f, -0.35f })
		{
			PhysicsTestContext c(1.0f / cFrequency, 1);
			c.ZeroGravity();

			Body &fast = c.CreateSphere(RVec3::sZero(), cRadius, EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING);
			fast.SetLinearVelocity(cVelocity);

			Body &slow = c.CreateSphere(RVec3(2, 0, 0), cRadius, EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING);
			slow.SetLinearVelocity(Vec3(slow_step * cFrequency, 0, 0));

			// The slow sphere should not use CCD
			CHECK(slow_step < c.GetSystem()->GetPhysicsSettings().mLinearCastThreshold * StaticCast<SphereShape>(slow.GetShape())->GetInnerRadius());

			c.SimulateSingleStep();

			// The fast body should have hit the slow body
			CHECK(fast.GetLinearVelocity().GetX() < 0.6f * cVelocity.GetX());

			// The slow body moves before the cast is done so reached its end position
			CHECK_APPROX_EQUAL(slow.GetPosition(), RVec3(2 + Real(slow_step), 0, 0), 1.0e-5f);

			// The fast body should have stopped at the surface of the slow body
			float distance = float(slow.GetPosition().GetX() - fast.GetPosition().GetX());
			CHECK_APPROX_EQUAL(distance, 2.0f * cRadius - c.GetSystem()->GetPhysicsSettings().mPenetrationSlop, 1.0e-3f);
		}
	}

	// Test that the lever arms are calculated at the time of impact when two linear cast bodies collide
	TEST_CASE("TestLinearCastVsLinearCastNoAngularVelocity")
	{
		const float cRadius = 0.5f;

		PhysicsTestContext c(1.0f / cFrequency, 1);
		c.ZeroGravity();

		// Two spheres that move perpendicular to each other and collide halfway the step at sphere1 = (-1, 0, 0) and sphere2 = (0, 0, 0)
		Body &sphere1 = c.CreateSphere(RVec3(-2, 0, 0), cRadius, EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING);
		sphere1.SetLinearVelocity(Vec3(2.0f * cFrequency, 0, 0));
		sphere1.SetFriction(0.0f);
		Body &sphere2 = c.CreateSphere(RVec3(0, 0, -1), cRadius, EMotionType::Dynamic, EMotionQuality::LinearCast, Layers::MOVING);
		sphere2.SetLinearVelocity(Vec3(0, 0, 2.0f * cFrequency));
		sphere2.SetFriction(0.0f);

		// Contact listener that validates that a contact impulse through the center of the spheres doesn't result in an angular impulse
		class Listener : public ContactListener
		{
		public:
			virtual void	OnContactAdded(const Body &inBody1, const Body &inBody2, const ContactManifold &inManifold, ContactSettings &ioSettings) override
			{
				ioSettings.mReportContactSolved = true;
			}

			virtual void	OnContactSolved(const Body &inBody1, const Body &inBody2, const SolvedContactManifold &inManifold) override
			{
				++mNumSolved;
				CHECK(inManifold.mLinearImpulse.Length() > 1.0f);
				CHECK_APPROX_EQUAL(inManifold.mAngularImpulse1, Vec3::sZero(), 1.0e-4f);
				CHECK_APPROX_EQUAL(inManifold.mAngularImpulse2, Vec3::sZero(), 1.0e-4f);
			}

			atomic<int>		mNumSolved = 0;
		};
		Listener listener;
		c.GetSystem()->SetContactListener(&listener);

		c.SimulateSingleStep();

		// The impulse is along the X axis, both bodies should share their X velocity now
		CHECK(listener.mNumSolved == 1);
		CHECK_APPROX_EQUAL(sphere1.GetLinearVelocity(), Vec3(cFrequency, 0, 0), 1.0e-2f);
		CHECK_APPROX_EQUAL(sphere2.GetLinearVelocity(), Vec3(cFrequency, 0, 2.0f * cFrequency), 1.0e-2f);

		// There is no friction so the spheres should not start to rotate
		CHECK_APPROX_EQUAL(sphere1.GetAngularVelocity(), Vec3::sZero(), 1.0e-4f);
		CHECK_APPROX_EQUAL(sphere2.GetAngularVelocity(), Vec3::sZero(), 1.0e-4f);
	}
}
