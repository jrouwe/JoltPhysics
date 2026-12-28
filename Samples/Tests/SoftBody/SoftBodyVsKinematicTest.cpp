// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <Samples.h>

#include <Tests/SoftBody/SoftBodyVsKinematicTest.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/SoftBody/SoftBodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/StateRecorder.h>
#include <Utils/SoftBodyCreator.h>
#include <Layers.h>

JPH_IMPLEMENT_RTTI_VIRTUAL(SoftBodyVsKinematicTest)
{
	JPH_ADD_BASE_CLASS(SoftBodyVsKinematicTest, Test)
}

static const RVec3 cBoxPosition(0, 5.0f, 0);

void SoftBodyVsKinematicTest::Initialize()
{
	// Floor
	CreateFloor();

	// Create a hollow box without a lid, the origin is at the center of the top surface of the bottom plate
	constexpr float cHalfWidth = 4.0f; // Half of the width of the inside of the box
	constexpr float cHalfHeight = 2.0f; // Half of the height of the walls
	constexpr float cHalfThickness = 0.25f; // Half of the thickness of the walls
	constexpr float cWallOffset = cHalfWidth + cHalfThickness;
	constexpr float cHalfOuterWidth = cHalfWidth + 2.0f * cHalfThickness;
	Ref<Shape> bottom = new BoxShape(Vec3(cHalfOuterWidth, cHalfThickness, cHalfOuterWidth));
	Ref<Shape> wall = new BoxShape(Vec3(cHalfThickness, cHalfHeight, cWallOffset));
	Ref<StaticCompoundShapeSettings> box = new StaticCompoundShapeSettings;
	box->AddShape(Vec3(0, -cHalfThickness, 0), Quat::sIdentity(), bottom);
	for (int i = 0; i < 4; ++i)
	{
		// All walls use the same shape, rotated in steps of 90 degrees. Each wall is shifted sideways by half its thickness so that it covers one corner and the walls don't overlap.
		Quat rotation = Quat::sRotation(Vec3::sAxisY(), 0.5f * JPH_PI * i);
		box->AddShape(rotation * Vec3(cWallOffset, cHalfHeight, cHalfThickness), rotation, wall);
	}
	mBoxID = mBodyInterface->CreateAndAddBody(BodyCreationSettings(box, cBoxPosition, Quat::sIdentity(), EMotionType::Kinematic, Layers::MOVING), EActivation::Activate);

	// Drop a soft body sphere in the box
	SoftBodyCreationSettings sphere(SoftBodyCreator::CreateSphere(2.0f), cBoxPosition + Vec3(0, 8.0f, 0), Quat::sIdentity(), Layers::MOVING);
	sphere.mPressure = 2000.0f;
	mBodyInterface->CreateAndAddSoftBody(sphere, EActivation::Activate);
}

void SoftBodyVsKinematicTest::PrePhysicsUpdate(const PreUpdateParams &inParams)
{
	// Increment time
	mTime += inParams.mDeltaTime;

	// Move up and down and rock sideways, use different frequencies so that the combined motion varies
	RVec3 position = cBoxPosition + Vec3(0, 2.0f * Sin(2.0f * mTime), 0);
	Quat rotation = Quat::sRotation(Vec3::sAxisZ(), DegreesToRadians(20.0f) * Sin(1.5f * mTime));
	mBodyInterface->MoveKinematic(mBoxID, position, rotation, inParams.mDeltaTime);
}

void SoftBodyVsKinematicTest::GetInitialCamera(CameraState &ioState) const
{
	// Look down into the box
	RVec3 cam_tgt = cBoxPosition;
	ioState.mPos = RVec3(8, 20, 18);
	ioState.mForward = Vec3(cam_tgt - ioState.mPos).Normalized();
}

void SoftBodyVsKinematicTest::SaveState(StateRecorder &inStream) const
{
	inStream.Write(mTime);
}

void SoftBodyVsKinematicTest::RestoreState(StateRecorder &inStream)
{
	inStream.Read(mTime);
}
