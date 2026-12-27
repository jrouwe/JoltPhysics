// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2022 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "PhysicsTestContext.h"
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/Physics/Vehicle/MotorcycleController.h>
#include <Jolt/Physics/Vehicle/TrackedVehicleController.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/StateRecorderImpl.h>
#include <Jolt/Core/StreamWrapper.h>
#include "Layers.h"

TEST_SUITE("WheeledVehicleTests")
{
	enum
	{
		FL_WHEEL,
		FR_WHEEL,
		BL_WHEEL,
		BR_WHEEL
	};

	// Simplified vehicle settings
	struct VehicleSettings
	{
		RVec3		mPosition { 0, 2, 0 };
		bool		mUseCastSphere = true;
		float		mWheelRadius = 0.3f;
		float		mWheelWidth = 0.1f;
		float		mHalfVehicleLength = 2.0f;
		float		mHalfVehicleWidth = 0.9f;
		float		mHalfVehicleHeight = 0.2f;
		float		mWheelOffsetHorizontal = 1.4f;
		float		mWheelOffsetVertical = 0.18f;
		float		mSuspensionMinLength = 0.3f;
		float		mSuspensionMaxLength = 0.5f;
		float		mMaxSteeringAngle = DegreesToRadians(30);
		bool		mFourWheelDrive = false;
		float		mFrontBackLimitedSlipRatio = 1.4f;
		float		mLeftRightLimitedSlipRatio = 1.4f;
		bool		mAntiRollbar = true;
		float		mAntiRollBarStiffness = 55000.0f;
		float		mSpringStiffness = 0.0f;			// If not 0, the suspension springs are given as stiffness and damping
		float		mSpringDamping = 0.0f;
		const LinearCurve *mLongitudinalFriction = nullptr;	// If set, replaces the longitudinal friction curve of every wheel
	};

	// Helper function to create a vehicle
	static VehicleConstraint *AddVehicle(PhysicsTestContext &inContext, VehicleSettings &inSettings)
	{
		// Create vehicle body
		RefConst<Shape> car_shape = OffsetCenterOfMassShapeSettings(Vec3(0, -inSettings.mHalfVehicleHeight, 0), new BoxShape(Vec3(inSettings.mHalfVehicleWidth, inSettings.mHalfVehicleHeight, inSettings.mHalfVehicleLength))).Create().Get();
		BodyCreationSettings car_body_settings(car_shape, inSettings.mPosition, Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);
		car_body_settings.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
		car_body_settings.mMassPropertiesOverride.mMass = 1500.0f;
		Body *car_body = inContext.GetBodyInterface().CreateBody(car_body_settings);
		inContext.GetBodyInterface().AddBody(car_body->GetID(), EActivation::Activate);

		// Create vehicle constraint
		VehicleConstraintSettings vehicle;
		vehicle.mDrawConstraintSize = 0.1f;
		vehicle.mMaxPitchRollAngle = DegreesToRadians(60.0f);

		// Wheels
		WheelSettingsWV *fl = new WheelSettingsWV;
		fl->mPosition = Vec3(inSettings.mHalfVehicleWidth, -inSettings.mWheelOffsetVertical, inSettings.mWheelOffsetHorizontal);
		fl->mMaxSteerAngle = inSettings.mMaxSteeringAngle;
		fl->mMaxHandBrakeTorque = 0.0f; // Front wheel doesn't have hand brake

		WheelSettingsWV *fr = new WheelSettingsWV;
		fr->mPosition = Vec3(-inSettings.mHalfVehicleWidth, -inSettings.mWheelOffsetVertical, inSettings.mWheelOffsetHorizontal);
		fr->mMaxSteerAngle = inSettings.mMaxSteeringAngle;
		fr->mMaxHandBrakeTorque = 0.0f; // Front wheel doesn't have hand brake

		WheelSettingsWV *bl = new WheelSettingsWV;
		bl->mPosition = Vec3(inSettings.mHalfVehicleWidth, -inSettings.mWheelOffsetVertical, -inSettings.mWheelOffsetHorizontal);
		bl->mMaxSteerAngle = 0.0f;

		WheelSettingsWV *br = new WheelSettingsWV;
		br->mPosition = Vec3(-inSettings.mHalfVehicleWidth, -inSettings.mWheelOffsetVertical, -inSettings.mWheelOffsetHorizontal);
		br->mMaxSteerAngle = 0.0f;

		vehicle.mWheels.resize(4);
		vehicle.mWheels[FL_WHEEL] = fl;
		vehicle.mWheels[FR_WHEEL] = fr;
		vehicle.mWheels[BL_WHEEL] = bl;
		vehicle.mWheels[BR_WHEEL] = br;

		for (WheelSettings *w : vehicle.mWheels)
		{
			w->mRadius = inSettings.mWheelRadius;
			w->mWidth = inSettings.mWheelWidth;
			w->mSuspensionMinLength = inSettings.mSuspensionMinLength;
			w->mSuspensionMaxLength = inSettings.mSuspensionMaxLength;
			if (inSettings.mSpringStiffness > 0.0f)
				w->mSuspensionSpring = SpringSettings(ESpringMode::StiffnessAndDamping, inSettings.mSpringStiffness, inSettings.mSpringDamping);
			if (inSettings.mLongitudinalFriction != nullptr)
				static_cast<WheelSettingsWV *>(w)->mLongitudinalFriction = *inSettings.mLongitudinalFriction;
		}

		WheeledVehicleControllerSettings *controller = new WheeledVehicleControllerSettings;
		vehicle.mController = controller;

		// Differential
		controller->mDifferentials.resize(inSettings.mFourWheelDrive? 2 : 1);
		controller->mDifferentials[0].mLeftWheel = FL_WHEEL;
		controller->mDifferentials[0].mRightWheel = FR_WHEEL;
		controller->mDifferentials[0].mLimitedSlipRatio = inSettings.mLeftRightLimitedSlipRatio;
		controller->mDifferentialLimitedSlipRatio = inSettings.mFrontBackLimitedSlipRatio;
		if (inSettings.mFourWheelDrive)
		{
			controller->mDifferentials[1].mLeftWheel = BL_WHEEL;
			controller->mDifferentials[1].mRightWheel = BR_WHEEL;
			controller->mDifferentials[1].mLimitedSlipRatio = inSettings.mLeftRightLimitedSlipRatio;

			// Split engine torque
			controller->mDifferentials[0].mEngineTorqueRatio = controller->mDifferentials[1].mEngineTorqueRatio = 0.5f;
		}

		// Anti rollbars
		if (inSettings.mAntiRollbar)
		{
			vehicle.mAntiRollBars.resize(2);
			vehicle.mAntiRollBars[0].mLeftWheel = FL_WHEEL;
			vehicle.mAntiRollBars[0].mRightWheel = FR_WHEEL;
			vehicle.mAntiRollBars[1].mLeftWheel = BL_WHEEL;
			vehicle.mAntiRollBars[1].mRightWheel = BR_WHEEL;
			for (VehicleAntiRollBar &r : vehicle.mAntiRollBars)
				r.mStiffness = inSettings.mAntiRollBarStiffness;
		}

		// Create the constraint
		VehicleConstraint *constraint = new VehicleConstraint(*car_body, vehicle);

		// Create collision tester
		RefConst<VehicleCollisionTester> tester;
		if (inSettings.mUseCastSphere)
			tester = new VehicleCollisionTesterCastSphere(Layers::MOVING, 0.5f * inSettings.mWheelWidth);
		else
			tester = new VehicleCollisionTesterRay(Layers::MOVING);
		constraint->SetVehicleCollisionTester(tester);

		// Add to the world
		inContext.GetSystem()->AddConstraint(constraint);
		inContext.GetSystem()->AddStepListener(constraint);
		return constraint;
	}

	static void CheckOnGround(VehicleConstraint *inConstraint, const VehicleSettings &inSettings, const BodyID &inGroundID)
	{
		// Between min and max suspension length
		RVec3 pos = inConstraint->GetVehicleBody()->GetPosition();
		CHECK(pos.GetY() > inSettings.mSuspensionMinLength + inSettings.mWheelOffsetVertical + inSettings.mHalfVehicleHeight);
		CHECK(pos.GetY() < inSettings.mSuspensionMaxLength + inSettings.mWheelOffsetVertical + inSettings.mHalfVehicleHeight);

		// Wheels touching ground
		for (const Wheel *w : inConstraint->GetWheels())
			CHECK(w->GetContactBodyID() == inGroundID);
	}

	TEST_CASE("TestBasicWheeledVehicle")
	{
		PhysicsTestContext c;
		BodyID floor_id = c.CreateFloor().GetID();

		VehicleSettings settings;
		VehicleConstraint *constraint = AddVehicle(c, settings);
		Body *body = constraint->GetVehicleBody();
		WheeledVehicleController *controller = static_cast<WheeledVehicleController *>(constraint->GetController());

		// Should start at specified position
		CHECK_APPROX_EQUAL(body->GetPosition(), settings.mPosition);

		// After 1 step we should not be at ground yet
		c.SimulateSingleStep();
		for (const Wheel *w : constraint->GetWheels())
			CHECK(w->GetContactBodyID().IsInvalid());
		CHECK(controller->GetTransmission().GetCurrentGear() == 0);

		// After 1 second we should be on ground but not moving horizontally
		c.Simulate(1.0f);
		CheckOnGround(constraint, settings, floor_id);
		RVec3 pos1 = body->GetPosition();
		CHECK_APPROX_EQUAL(pos1.GetX(), 0); // Not moving horizontally
		CHECK_APPROX_EQUAL(pos1.GetZ(), 0);
		CHECK(controller->GetTransmission().GetCurrentGear() == 0);

		// Start driving forward
		controller->SetDriverInput(1.0f, 0.0f, 0.0f, 0.0f);
		c.GetBodyInterface().ActivateBody(body->GetID());
		c.Simulate(2.0f);
		CheckOnGround(constraint, settings, floor_id);
		RVec3 pos2 = body->GetPosition();
		CHECK_APPROX_EQUAL(pos2.GetX(), 0, 1.0e-2_r); // Not moving left/right
		CHECK(pos2.GetZ() > pos1.GetZ() + 1.0f); // Moving in Z direction
		Vec3 vel = body->GetLinearVelocity();
		CHECK_APPROX_EQUAL(vel.GetX(), 0, 2.0e-2f); // Not moving left/right
		CHECK(vel.GetZ() > 1.0f); // Moving in Z direction
		CHECK(controller->GetTransmission().GetCurrentGear() > 0);

		// Brake
		controller->SetDriverInput(0.0f, 0.0f, 1.0f, 0.0f);
		c.GetBodyInterface().ActivateBody(body->GetID());
		c.Simulate(5.0f);
		CheckOnGround(constraint, settings, floor_id);
		CHECK(!body->IsActive()); // Car should have gone to sleep
		RVec3 pos3 = body->GetPosition();
		CHECK_APPROX_EQUAL(pos3.GetX(), 0, 2.0e-2_r); // Not moving left/right
		CHECK(pos3.GetZ() > pos2.GetZ() + 1.0f); // Moving in Z direction while braking
		vel = body->GetLinearVelocity();
		CHECK_APPROX_EQUAL(vel, Vec3::sZero(), 1.0e-3f); // Not moving

		// Start driving backwards
		controller->SetDriverInput(-1.0f, 0.0f, 0.0f, 0.0f);
		c.GetBodyInterface().ActivateBody(body->GetID());
		c.Simulate(2.0f);
		CheckOnGround(constraint, settings, floor_id);
		RVec3 pos4 = body->GetPosition();
		CHECK_APPROX_EQUAL(pos4.GetX(), 0, 3.0e-2_r); // Not moving left/right
		CHECK(pos4.GetZ() < pos3.GetZ() - 1.0f); // Moving in -Z direction
		vel = body->GetLinearVelocity();
		CHECK_APPROX_EQUAL(vel.GetX(), 0, 5.0e-2f); // Not moving left/right
		CHECK(vel.GetZ() < -1.0f); // Moving in -Z direction
		CHECK(controller->GetTransmission().GetCurrentGear() < 0);

		// Brake
		controller->SetDriverInput(0.0f, 0.0f, 1.0f, 0.0f);
		c.GetBodyInterface().ActivateBody(body->GetID());
		c.Simulate(5.0f);
		CheckOnGround(constraint, settings, floor_id);
		CHECK(!body->IsActive()); // Car should have gone to sleep
		RVec3 pos5 = body->GetPosition();
		CHECK_APPROX_EQUAL(pos5.GetX(), 0, 7.0e-2_r); // Not moving left/right
		CHECK(pos5.GetZ() < pos4.GetZ() - 1.0f); // Moving in -Z direction while braking
		vel = body->GetLinearVelocity();
		CHECK_APPROX_EQUAL(vel, Vec3::sZero(), 1.0e-3f); // Not moving

		// Turn right
		controller->SetDriverInput(1.0f, 1.0f, 0.0f, 0.0f);
		c.GetBodyInterface().ActivateBody(body->GetID());
		c.Simulate(2.0f);
		CheckOnGround(constraint, settings, floor_id);
		Vec3 omega = body->GetAngularVelocity();
		CHECK(omega.GetY() < -0.4f); // Rotating right
		CHECK(controller->GetTransmission().GetCurrentGear() > 0);

		// Hand brake
		controller->SetDriverInput(0.0f, 0.0f, 0.0f, 1.0f);
		c.GetBodyInterface().ActivateBody(body->GetID());
		c.Simulate(7.0f);
		CheckOnGround(constraint, settings, floor_id);
		CHECK(!body->IsActive()); // Car should have gone to sleep
		vel = body->GetLinearVelocity();
		CHECK_APPROX_EQUAL(vel, Vec3::sZero(), 1.0e-3f); // Not moving

		// Turn left
		controller->SetDriverInput(1.0f, -1.0f, 0.0f, 0.0f);
		c.GetBodyInterface().ActivateBody(body->GetID());
		c.Simulate(2.0f);
		CheckOnGround(constraint, settings, floor_id);
		omega = body->GetAngularVelocity();
		CHECK(omega.GetY() > 0.4f); // Rotating left
		CHECK(controller->GetTransmission().GetCurrentGear() > 0);
	}

	TEST_CASE("TestLSDifferential")
	{
		struct Test
		{
			RVec3	mBlockPosition;		// Location of the box under the vehicle
			bool	mFourWheelDrive;	// 4WD or not
			float	mFBLSRatio;			// Limited slip ratio front-back
			float	mLRLSRatio;			// Limited slip ratio left-right
			bool	mFLHasContactPre;	// Which wheels should be in contact with the ground prior to the test
			bool	mFRHasContactPre;
			bool	mBLHasContactPre;
			bool	mBRHasContactPre;
			bool	mShouldMove;		// If the vehicle should be able to drive off the block
		};

		Test tests[] = {
			// Block Position,			4WD,	FBSlip,		LRSlip		FLPre,	FRPre,	BLPre,	BRPre,	ShouldMove
			{ RVec3(1, 0.5f, 0),		true,	FLT_MAX,	FLT_MAX,	false,	true,	false,	true,	false	},		// Block left, no limited slip -> vehicle can't move
			{ RVec3(1, 0.5f, 0),		true,	1.4f,		FLT_MAX,	false,	true,	false,	true,	false	},		// Block left, only FB limited slip -> vehicle can't move
			{ RVec3(1, 0.5f, 0),		true,	1.4f,		1.4f,		false,	true,	false,	true,	true	},		// Block left, limited slip -> vehicle drives off
			{ RVec3(-1, 0.5f, 0),		true,	FLT_MAX,	FLT_MAX,	true,	false,	true,	false,	false	},		// Block right, no limited slip -> vehicle can't move
			{ RVec3(-1, 0.5f, 0),		true,	1.4f,		FLT_MAX,	true,	false,	true,	false,	false	},		// Block right, only FB limited slip -> vehicle can't move
			{ RVec3(-1, 0.5f, 0),		true,	1.4f,		1.4f,		true,	false,	true,	false,	true	},		// Block right, limited slip -> vehicle drives off
			{ RVec3(0, 0.5f, 1.5f),		true,	FLT_MAX,	FLT_MAX,	false,	false,	true,	true,	false	},		// Block front, no limited slip -> vehicle can't move
			{ RVec3(0, 0.5f, 1.5f),		true,	1.4f,		FLT_MAX,	false,	false,	true,	true,	true	},		// Block front, only FB limited slip -> vehicle drives off
			{ RVec3(0, 0.5f, 1.5f),		true,	1.4f,		1.4f,		false,	false,	true,	true,	true	},		// Block front, limited slip -> vehicle drives off
			{ RVec3(0, 0.5f, 1.5f),		false,	1.4f,		1.4f,		false,	false,	true,	true,	false	},		// Block front, limited slip, 2WD -> vehicle can't move
			{ RVec3(0, 0.5f, -1.5f),	true,	FLT_MAX,	FLT_MAX,	true,	true,	false,	false,	false	},		// Block back, no limited slip -> vehicle can't move
			{ RVec3(0, 0.5f, -1.5f),	true,	1.4f,		FLT_MAX,	true,	true,	false,	false,	true	},		// Block back, only FB limited slip -> vehicle drives off
			{ RVec3(0, 0.5f, -1.5f),	true,	1.4f,		1.4f,		true,	true,	false,	false,	true	},		// Block back, limited slip -> vehicle drives off
			{ RVec3(0, 0.5f, -1.5f),	false,	1.4f,		1.4f,		true,	true,	false,	false,	true	},		// Block back, limited slip, 2WD -> vehicle drives off
		};

		for (Test &t : tests)
		{
			PhysicsTestContext c;
			BodyID floor_id = c.CreateFloor().GetID();

			// Box under left side of the vehicle, left wheels won't be touching the ground
			Body &box = c.CreateBox(t.mBlockPosition, Quat::sIdentity(), EMotionType::Static, EMotionQuality::Discrete, Layers::NON_MOVING, Vec3::sReplicate(0.5f));
			box.SetFriction(1.0f);

			// Create vehicle
			VehicleSettings settings;
			settings.mFourWheelDrive = t.mFourWheelDrive;
			settings.mFrontBackLimitedSlipRatio = t.mFBLSRatio;
			settings.mLeftRightLimitedSlipRatio = t.mLRLSRatio;

			VehicleConstraint *constraint = AddVehicle(c, settings);
			Body *body = constraint->GetVehicleBody();
			WheeledVehicleController *controller = static_cast<WheeledVehicleController *>(constraint->GetController());

			// Give the wheels extra grip
			controller->SetTireMaxImpulseCallback(
				[](uint, float &outLongitudinalImpulse, float &outLateralImpulse, float inSuspensionImpulse, float inLongitudinalFriction, float inLateralFriction, float, float, float)
				{
					outLongitudinalImpulse = 10.0f * inLongitudinalFriction * inSuspensionImpulse;
					outLateralImpulse = inLateralFriction * inSuspensionImpulse;
				});

			// Simulate till vehicle rests on block
			bool vehicle_on_floor = false;
			for (float time = 0; time < 2.0f; time += c.GetDeltaTime())
			{
				c.SimulateSingleStep();

				// Check pre condition
				if ((constraint->GetWheel(FL_WHEEL)->GetContactBodyID() == (t.mFLHasContactPre? floor_id : BodyID()))
					&& (constraint->GetWheel(FR_WHEEL)->GetContactBodyID() == (t.mFRHasContactPre? floor_id : BodyID()))
					&& (constraint->GetWheel(BL_WHEEL)->GetContactBodyID() == (t.mBLHasContactPre? floor_id : BodyID()))
					&& (constraint->GetWheel(BR_WHEEL)->GetContactBodyID() == (t.mBRHasContactPre? floor_id : BodyID())))
				{
					vehicle_on_floor = true;
					break;
				}
			}
			CHECK(vehicle_on_floor);
			CHECK_APPROX_EQUAL(body->GetPosition().GetZ(), 0, 0.03_r);

			// Start driving
			controller->SetDriverInput(1.0f, 0, 0, 0);
			c.GetBodyInterface().ActivateBody(body->GetID());
			c.Simulate(2.0f);

			// Check if vehicle had traction
			if (t.mShouldMove)
				CHECK(body->GetPosition().GetZ() > 0.5f);
			else
				CHECK_APPROX_EQUAL(body->GetPosition().GetZ(), 0, 0.06_r);
		}
	}

	// A friction curve that falls to 0 must give a friction of 0 there, not NaN: the default friction combine function takes the square root of it
	TEST_CASE("TestFrictionCurveFallingToZero")
	{
		// The tires have no grip at a slip of 1. With these points, the linear interpolation between the last two points evaluated at x = 1 gives -1.2e-7 when not clamped.
		LinearCurve friction;
		friction.AddPoint(0.0f, 0.0f);
		friction.AddPoint(0.03f, 1.25f);
		friction.AddPoint(1.0f, 0.0f);

		// Test with the wheels locked by the brakes and with the wheels free to rotate, as the brake impulse and the friction impulse are limited in different ways
		for (float brake : { 1.0f, 0.0f })
		{
			CAPTURE(brake);

			PhysicsTestContext c;
			BodyID floor_id = c.CreateFloor().GetID();

			VehicleSettings settings;
			settings.mLongitudinalFriction = &friction;
			VehicleConstraint *constraint = AddVehicle(c, settings);
			Body *body = constraint->GetVehicleBody();
			WheeledVehicleController *controller = static_cast<WheeledVehicleController *>(constraint->GetController());

			// Let the vehicle settle on the ground
			c.Simulate(1.0f);
			CheckOnGround(constraint, settings, floor_id);

			// Slide forward with wheels that don't rotate: the longitudinal slip is exactly 1, so the tires have no grip and cannot make the wheels rotate
			CHECK(constraint->GetWheels().size() == 4);
			for (Wheel *w : constraint->GetWheels())
				w->SetAngularVelocity(0.0f);
			constraint->ResetWarmStart(); // Forget the impulses of the settling phase, warm starting can leave a tiny angular velocity on the wheels
			c.GetBodyInterface().SetLinearVelocity(body->GetID(), Vec3(0, 0, 10));
			controller->SetDriverInput(0.0f, 0.0f, brake, 0.0f);
			for (int i = 0; i < 30; ++i)
			{
				c.SimulateSingleStep();
				for (const Wheel *w : constraint->GetWheels())
				{
					const WheelWV *wv = static_cast<const WheelWV *>(w);
					CHECK(wv->GetContactBodyID() == floor_id);
					CHECK(wv->GetAngularVelocity() == 0.0f);
					CHECK(wv->mLongitudinalSlip == 1.0f);
					CHECK(wv->mCombinedLongitudinalFriction == 0.0f);
				}
			}

			// Without grip the wheels cannot slow the vehicle down, only the linear damping of the body does: 10 * (1 - 0.05 / 60)^30 = 9.753 m/s
			CHECK(body->GetLinearVelocity().GetZ() > 9.7f);
		}
	}

	// When the suspension spring of a wheel is specified by frequency and damping, its stiffness follows from the effective mass of the vehicle at the suspension force point.
	// That effective mass is a property of the rigid body, so it cannot depend on where the origin of the vehicle's shape is placed relative to its center of mass.
	TEST_CASE("TestSuspensionIndependentOfShapeOrigin")
	{
		const float cHalfWidth = 0.9f, cHalfHeight = 0.2f, cHalfLength = 2.0f;
		const float cWheelX = 0.9f, cWheelY = -0.18f, cWheelZ = 1.4f;
		const float cSuspensionMinLength = 0.3f, cSuspensionMaxLength = 0.5f;
		const RVec3 cCenterOfMassPosition(0, 1, 0);

		// Create a vehicle whose shape origin lies at inShapeOrigin relative to its center of mass, everything else is the same
		auto create_vehicle = [&](PhysicsTestContext &inContext, Vec3Arg inShapeOrigin, bool inEnableSuspensionForcePoint)
		{
			RefConst<Shape> box = new BoxShape(Vec3(cHalfWidth, cHalfHeight, cHalfLength));
			RefConst<Shape> car_shape = inShapeOrigin.IsNearZero()? box : RotatedTranslatedShapeSettings(-inShapeOrigin, Quat::sIdentity(), box).Create().Get();
			CHECK_APPROX_EQUAL(car_shape->GetCenterOfMass(), -inShapeOrigin);
			BodyCreationSettings car_body_settings(car_shape, cCenterOfMassPosition + inShapeOrigin, Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);
			car_body_settings.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
			car_body_settings.mMassPropertiesOverride.mMass = 1500.0f;
			Body *car_body = inContext.GetBodyInterface().CreateBody(car_body_settings);
			inContext.GetBodyInterface().AddBody(car_body->GetID(), EActivation::Activate);
			CHECK(car_body->IsActive());

			VehicleConstraintSettings vehicle;
			vehicle.mWheels.resize(4);
			vehicle.mWheels[FL_WHEEL] = new WheelSettingsWV;
			vehicle.mWheels[FL_WHEEL]->mPosition = Vec3(cWheelX, cWheelY, cWheelZ);
			vehicle.mWheels[FR_WHEEL] = new WheelSettingsWV;
			vehicle.mWheels[FR_WHEEL]->mPosition = Vec3(-cWheelX, cWheelY, cWheelZ);
			vehicle.mWheels[BL_WHEEL] = new WheelSettingsWV;
			vehicle.mWheels[BL_WHEEL]->mPosition = Vec3(cWheelX, cWheelY, -cWheelZ);
			vehicle.mWheels[BR_WHEEL] = new WheelSettingsWV;
			vehicle.mWheels[BR_WHEEL]->mPosition = Vec3(-cWheelX, cWheelY, -cWheelZ);
			for (WheelSettings *w : vehicle.mWheels)
			{
				w->mPosition -= inShapeOrigin; // Wheel positions are relative to the shape origin
				w->mSuspensionMinLength = cSuspensionMinLength;
				w->mSuspensionMaxLength = cSuspensionMaxLength;
				w->mSuspensionSpring = SpringSettings(ESpringMode::FrequencyAndDamping, 1.5f, 0.5f);
				w->mEnableSuspensionForcePoint = inEnableSuspensionForcePoint;
				w->mSuspensionForcePoint = w->mPosition + w->mSuspensionDirection * cSuspensionMaxLength + Vec3(0, 0, 0.2f); // A different lever arm than the default force point
			}
			WheeledVehicleControllerSettings *controller = new WheeledVehicleControllerSettings;
			controller->mDifferentials.resize(1);
			controller->mDifferentials[0].mLeftWheel = FL_WHEEL;
			controller->mDifferentials[0].mRightWheel = FR_WHEEL;
			vehicle.mController = controller;

			VehicleConstraint *constraint = new VehicleConstraint(*car_body, vehicle);
			constraint->SetVehicleCollisionTester(new VehicleCollisionTesterRay(Layers::MOVING));
			inContext.GetSystem()->AddConstraint(constraint);
			inContext.GetSystem()->AddStepListener(constraint);
			return constraint;
		};

		for (bool enable_suspension_force_point : { false, true })
		{
			// The reference vehicle has its shape origin at the center of mass, after 3 seconds it has gone to sleep on its suspension, within its limits
			PhysicsTestContext c_ref;
			BodyID floor_ref = c_ref.CreateFloor().GetID();
			VehicleConstraint *ref = create_vehicle(c_ref, Vec3::sZero(), enable_suspension_force_point);
			c_ref.Simulate(3.0f);
			CHECK(!ref->GetVehicleBody()->IsActive());
			for (const Wheel *w : ref->GetWheels())
			{
				CHECK(w->GetContactBodyID() == floor_ref);
				CHECK(w->GetSuspensionLength() > cSuspensionMinLength + 0.01f);
				CHECK(w->GetSuspensionLength() < cSuspensionMaxLength - 0.01f);
			}

			// The same vehicle with its shape origin ahead of, behind, beside and above the center of mass
			for (Vec3 shape_origin : { Vec3(0, 0, 0.5f), Vec3(0, 0, -0.5f), Vec3(0.3f, 0, 0), Vec3(0.3f, 0.1f, -0.5f) })
			{
				PhysicsTestContext c;
				BodyID floor = c.CreateFloor().GetID();
				VehicleConstraint *test = create_vehicle(c, shape_origin, enable_suspension_force_point);
				c.Simulate(3.0f);
				CHECK(!test->GetVehicleBody()->IsActive());

				// The suspension is compressed the same
				for (uint w = 0; w < 4; ++w)
				{
					CHECK(test->GetWheel(w)->GetContactBodyID() == floor);
					CHECK_APPROX_EQUAL(test->GetWheel(w)->GetSuspensionLength(), ref->GetWheel(w)->GetSuspensionLength(), 1.0e-3f);
				}

				// The bodies are in the same pose
				CHECK_APPROX_EQUAL(test->GetVehicleBody()->GetCenterOfMassPosition(), ref->GetVehicleBody()->GetCenterOfMassPosition(), 1.0e-3_r);
				CHECK_APPROX_EQUAL(test->GetVehicleBody()->GetRotation(), ref->GetVehicleBody()->GetRotation(), 1.0e-3f);
			}
		}
	}

	TEST_CASE("TestAntiRollBarStiffness")
	{
		// Applies a constant roll torque to the body and compares the forces on the two front wheels with their suspension lengths
		auto check_axle = [](float inAntiRollBarStiffness, float inMass)
		{
			PhysicsTestContext c;
			c.CreateFloor();

			constexpr float cSpringStiffness = 30000.0f;

			VehicleSettings settings;
			settings.mAntiRollBarStiffness = inAntiRollBarStiffness;
			settings.mSpringStiffness = cSpringStiffness;
			settings.mSpringDamping = 4000.0f;
			VehicleConstraint *constraint = AddVehicle(c, settings);
			Body *body = constraint->GetVehicleBody();
			body->GetMotionProperties()->ScaleToMass(inMass);

			for (int i = 0; i < 600; ++i)
			{
				c.GetBodyInterface().AddTorque(body->GetID(), body->GetRotation() * Vec3(0, 0, 1000.0f));
				c.SimulateSingleStep();
			}
			float delta_time = c.GetDeltaTime();

			// The car must have come to rest with all wheels in the working range of the suspension, otherwise the difference says nothing
			CHECK(body->GetLinearVelocity().Length() < 0.01f);
			CHECK(body->GetAngularVelocity().Length() < 0.01f);
			for (const Wheel *w : constraint->GetWheels())
			{
				CHECK(w->HasContact());
				CHECK(w->GetSuspensionLength() > settings.mSuspensionMinLength);
				CHECK(w->GetSuspensionLength() < settings.mSuspensionMaxLength);
			}

			// Each spring pushes k times its compression and the bar adds k_bar times the difference in compression to one wheel and subtracts it from the other,
			// so the difference in force contains k_bar twice.
			for (auto &w : { std::pair { FL_WHEEL, FR_WHEEL }, std::pair { BL_WHEEL, BR_WHEEL } })
			{
				const Wheel *l = constraint->GetWheel(w.first);
				const Wheel *r = constraint->GetWheel(w.second);
				float length_difference = r->GetSuspensionLength() - l->GetSuspensionLength();
				float force_difference = (l->GetSuspensionLambda() - r->GetSuspensionLambda()) / delta_time;
				CHECK(abs(length_difference) > 0.003f);
				float calculated_stiffness = force_difference / length_difference;
				float expected_stiffness = cSpringStiffness + 2.0f * inAntiRollBarStiffness;
				CHECK_APPROX_EQUAL(calculated_stiffness, expected_stiffness, 1.0e-3f * expected_stiffness);
			}
		};

		for (float mass : { 1000.0f, 2000.0f })
			for (float bar_stiffness : { 0.0f, 30000.0f })
				check_axle(bar_stiffness, mass);
	}

	// Test removing (but not destroying) a body that the wheels are touching when the wheels don't check collision every step
	TEST_CASE("TestRemoveBodyUnderWheels")
	{
		PhysicsTestContext c;
		BodyInterface &bi = c.GetBodyInterface();
		Body &floor = c.CreateFloor();

		// Create a dynamic platform on the floor
		BodyID platform_id = c.CreateBox(RVec3(0, 0.5f, 0), Quat::sIdentity(), EMotionType::Dynamic, EMotionQuality::Discrete, Layers::MOVING, Vec3(5.0f, 0.5f, 5.0f)).GetID();

		// Create a vehicle on the platform
		VehicleSettings settings;
		settings.mPosition = RVec3(0, 2, 0);
		VehicleConstraint *constraint = AddVehicle(c, settings);
		constraint->SetNumStepsBetweenCollisionTestActive(4);
		constraint->GetVehicleBody()->SetAllowSleeping(false);
		c.Simulate(1.0f);
		for (const Wheel *w : constraint->GetWheels())
			CHECK(w->GetContactBodyID() == platform_id);

		// Remove the platform
		bi.RemoveBody(platform_id);
		CHECK(!bi.IsActive(platform_id));

		// The wheels should no longer touch the platform and the platform should not be activated
		c.SimulateSingleStep();
		for (const Wheel *w : constraint->GetWheels())
			CHECK(!w->HasContact());
		CHECK(!bi.IsActive(platform_id));

		// The vehicle should fall and land on the floor
		c.Simulate(1.0f);
		CHECK(constraint->GetVehicleBody()->GetPosition().GetY() < 1.5_r);
		for (const Wheel *w : constraint->GetWheels())
			CHECK(w->GetContactBodyID() == floor.GetID());
		CHECK(!bi.IsActive(platform_id));

		bi.DestroyBody(platform_id);
	}

	// Save settings to a binary stream, restore them and check that the restored settings are the same
	static Ref<VehicleConstraintSettings> sSaveRestoreSettings(const VehicleConstraintSettings &inSettings)
	{
		stringstream data;
		StreamOutWrapper stream_out(data);
		inSettings.SaveBinaryState(stream_out);

		StreamInWrapper stream_in(data);
		ConstraintSettings::ConstraintResult result = ConstraintSettings::sRestoreFromBinaryState(stream_in);
		CHECK(result.IsValid());
		Ref<VehicleConstraintSettings> restored = DynamicCast<VehicleConstraintSettings>(result.Get().GetPtr());
		CHECK(restored != nullptr);

		// Saving the restored settings should result in the same data
		stringstream data2;
		StreamOutWrapper stream_out2(data2);
		restored->SaveBinaryState(stream_out2);
		CHECK(data.str() == data2.str());

		return restored;
	}

	// Test saving / restoring the settings of a wheeled vehicle
	TEST_CASE("TestWheeledVehicleSettingsSaveRestore")
	{
		PhysicsTestContext c;
		VehicleSettings vehicle_settings;
		VehicleConstraint *constraint = AddVehicle(c, vehicle_settings);
		Ref<ConstraintSettings> settings = constraint->GetConstraintSettings();
		Ref<VehicleConstraintSettings> restored = sSaveRestoreSettings(*StaticCast<VehicleConstraintSettings>(settings));

		CHECK(IsType(restored->mController, JPH_RTTI(WheeledVehicleControllerSettings)));
		CHECK(restored->mAntiRollBars.size() == 2);
		CHECK(restored->mWheels.size() == 4);
		for (uint i = 0; i < 4; ++i)
		{
			CHECK(IsType(restored->mWheels[i], JPH_RTTI(WheelSettingsWV)));
			const WheelSettingsWV *expected = static_cast<const WheelSettingsWV *>(constraint->GetWheel(i)->GetSettings());
			const WheelSettingsWV *actual = StaticCast<WheelSettingsWV>(restored->mWheels[i]);
			CHECK(actual->mPosition == expected->mPosition);
			CHECK(actual->mRadius == expected->mRadius);
			CHECK(actual->mMaxSteerAngle == expected->mMaxSteerAngle);
			CHECK(actual->mMaxHandBrakeTorque == expected->mMaxHandBrakeTorque);
		}
	}

	// Test saving / restoring the settings of a tracked vehicle
	TEST_CASE("TestTrackedVehicleSettingsSaveRestore")
	{
		Ref<VehicleConstraintSettings> settings = new VehicleConstraintSettings;
		TrackedVehicleControllerSettings *controller = new TrackedVehicleControllerSettings;
		settings->mController = controller;
		for (uint i = 0; i < 4; ++i)
		{
			WheelSettingsTV *w = new WheelSettingsTV;
			w->mPosition = Vec3(i & 1? 1.0f : -1.0f, 0, i & 2? 1.0f : -1.0f);
			w->mLongitudinalFriction = 1.0f + float(i);
			w->mLateralFriction = 5.0f + float(i);
			settings->mWheels.push_back(w);
			controller->mTracks[i & 1].mWheels.push_back(i);
		}

		Ref<VehicleConstraintSettings> restored = sSaveRestoreSettings(*settings);

		CHECK(IsType(restored->mController, JPH_RTTI(TrackedVehicleControllerSettings)));
		const TrackedVehicleControllerSettings *restored_controller = StaticCast<TrackedVehicleControllerSettings>(restored->mController);
		for (uint t = 0; t < 2; ++t)
			CHECK(restored_controller->mTracks[t].mWheels == controller->mTracks[t].mWheels);
		CHECK(restored->mWheels.size() == 4);
		for (uint i = 0; i < 4; ++i)
		{
			CHECK(IsType(restored->mWheels[i], JPH_RTTI(WheelSettingsTV)));
			const WheelSettingsTV *w = StaticCast<WheelSettingsTV>(restored->mWheels[i]);
			CHECK(w->mPosition == settings->mWheels[i]->mPosition);
			CHECK(w->mLongitudinalFriction == 1.0f + float(i));
			CHECK(w->mLateralFriction == 5.0f + float(i));
		}
	}

	// Test that a motorcycle that uses the integral term of the lean spring simulates identically after restoring its state
	TEST_CASE("TestMotorcycleSaveRestoreState")
	{
		PhysicsTestContext c;
		c.CreateFloor();

		// Create body
		RefConst<Shape> shape = OffsetCenterOfMassShapeSettings(Vec3(0, -0.3f, 0), new BoxShape(Vec3(0.2f, 0.3f, 0.4f))).Create().Get();
		BodyCreationSettings body_settings(shape, RVec3(0, 1.0f, 0), Quat::sIdentity(), EMotionType::Dynamic, Layers::MOVING);
		body_settings.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
		body_settings.mMassPropertiesOverride.mMass = 240.0f;
		body_settings.mAllowSleeping = false;
		Body *body = c.GetBodyInterface().CreateBody(body_settings);
		c.GetBodyInterface().AddBody(body->GetID(), EActivation::Activate);

		// Create motorcycle
		VehicleConstraintSettings vehicle;
		for (int i = 0; i < 2; ++i)
		{
			WheelSettingsWV *w = new WheelSettingsWV;
			w->mPosition = Vec3(0, -0.27f, i == 0? 0.75f : -0.75f);
			w->mMaxSteerAngle = i == 0? DegreesToRadians(30) : 0.0f;
			w->mRadius = 0.31f;
			w->mWidth = 0.05f;
			vehicle.mWheels.push_back(w);
		}
		MotorcycleControllerSettings *controller_settings = new MotorcycleControllerSettings;
		controller_settings->mLeanSpringIntegrationCoefficient = 1000.0f;
		controller_settings->mDifferentials.resize(1);
		controller_settings->mDifferentials[0].mLeftWheel = -1;
		controller_settings->mDifferentials[0].mRightWheel = 1;
		vehicle.mController = controller_settings;
		VehicleConstraint *constraint = new VehicleConstraint(*body, vehicle);
		constraint->SetVehicleCollisionTester(new VehicleCollisionTesterRay(Layers::MOVING));
		c.GetSystem()->AddConstraint(constraint);
		c.GetSystem()->AddStepListener(constraint);

		// Drive while steering so that the lean angle error is integrated
		static_cast<MotorcycleController *>(constraint->GetController())->SetDriverInput(1.0f, 0.5f, 0.0f, 0.0f);
		c.Simulate(1.0f);
		for (const Wheel *w : constraint->GetWheels())
			CHECK(w->HasContact());

		StateRecorderImpl state;
		c.GetSystem()->SaveState(state);

		// Simulate and record the trajectory
		auto simulate_and_record = [&]() {
			Array<RVec3> positions;
			Array<Quat> rotations;
			for (int i = 0; i < 30; ++i)
			{
				c.SimulateSingleStep();
				positions.push_back(body->GetPosition());
				rotations.push_back(body->GetRotation());
			}
			return std::make_pair(positions, rotations);
		};
		auto expected = simulate_and_record();

		// Restore the state and simulate again, the result should be the same
		state.Rewind();
		CHECK(c.GetSystem()->RestoreState(state));
		auto actual = simulate_and_record();
		CHECK(expected.first == actual.first);
		CHECK(expected.second == actual.second);
	}
	
	// Test a vehicle that doesn't have any driven wheels (e.g. a trailer)
	TEST_CASE("TestVehicleWithoutDifferentials")
	{
		PhysicsTestContext c;
		Body &floor = c.CreateFloor();

		VehicleSettings settings;
		VehicleConstraint *constraint = AddVehicle(c, settings);
		WheeledVehicleController *controller = static_cast<WheeledVehicleController *>(constraint->GetController());
		controller->GetDifferentials().clear();

		// There are no driven wheels
		CHECK(controller->GetWheelSpeedAtClutch() == 0.0f);

		// Apply throttle, vehicle should not move
		controller->SetDriverInput(1.0f, 0.0f, 0.0f, 0.0f);
		c.Simulate(2.0f);
		CheckOnGround(constraint, settings, floor.GetID());
		CHECK_APPROX_EQUAL(constraint->GetVehicleBody()->GetPosition().GetZ(), 0.0_r, 1.0e-2_r);
	}
}
