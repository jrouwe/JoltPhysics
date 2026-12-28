// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Tests/Test.h>
#include <Jolt/Physics/Body/BodyID.h>

class SoftBodyVsKinematicTest : public Test
{
public:
	JPH_DECLARE_RTTI_VIRTUAL(JPH_NO_EXPORT, SoftBodyVsKinematicTest)

	// Description of the test
	virtual const char *GetDescription() const override
	{
		return "Drops a soft body in an open box that moves kinematically.\n"
				"The box moves up and down and rocks sideways. The soft body should stay inside.";
	}

	// See: Test
	virtual void		Initialize() override;
	virtual void		PrePhysicsUpdate(const PreUpdateParams &inParams) override;
	virtual void		GetInitialCamera(CameraState &ioState) const override;
	virtual void		SaveState(StateRecorder &inStream) const override;
	virtual void		RestoreState(StateRecorder &inStream) override;

private:
	BodyID				mBoxID;
	float				mTime = 0.0f;
};
