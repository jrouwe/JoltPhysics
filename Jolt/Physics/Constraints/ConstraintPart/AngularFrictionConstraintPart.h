// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Physics/Body/BodyState.h>
#include <Jolt/Physics/Body/MotionType.h>

JPH_NAMESPACE_BEGIN

/// This is a copy of AngleConstraintPart, specialized to handle contact constraints. See the documentation of AngleConstraintPart for more documentation behind the math.
template <EMotionType Type1, EMotionType Type2>
class AngularFrictionConstraintPart
{
public:
	static inline float	sGetEffectiveMass(const BodyMassState *inMass1, const BodyMassState *inMass2, Vec3Arg inWorldSpaceAxis)
	{
		float inv_effective_mass = 0.0f;
		if constexpr (Type1 == EMotionType::Dynamic && Type2 == EMotionType::Dynamic)
			inv_effective_mass = inWorldSpaceAxis.Dot(inMass1->mInvInertia * inWorldSpaceAxis + inMass2->mInvInertia * inWorldSpaceAxis);
		else if constexpr (Type1 == EMotionType::Dynamic)
			inv_effective_mass = inWorldSpaceAxis.Dot(inMass1->mInvInertia * inWorldSpaceAxis);
		else if constexpr (Type2 == EMotionType::Dynamic)
			inv_effective_mass = inWorldSpaceAxis.Dot(inMass2->mInvInertia * inWorldSpaceAxis);
		else
			JPH_ASSERT(false); // Static vs static is nonsensical!

		// If the inverse effective mass is nearly zero, the impulse can't affect the bodies so we return 0 to disable the constraint.
		return inv_effective_mass >= FLT_MIN? 1.0f / inv_effective_mass : 0.0f;
	}

	static inline float	sGetMinusJV(const BodyVelocityState *inVelocity1, const BodyVelocityState *inVelocity2, Vec3Arg inWorldSpaceAxis)
	{
		float jv;
		if constexpr (Type1 != EMotionType::Static && Type2 != EMotionType::Static)
			jv = inWorldSpaceAxis.Dot(inVelocity1->mAngularVelocity - inVelocity2->mAngularVelocity);
		else if constexpr (Type1 != EMotionType::Static)
			jv = inWorldSpaceAxis.Dot(inVelocity1->mAngularVelocity);
		else if constexpr (Type2 != EMotionType::Static)
			jv = -inWorldSpaceAxis.Dot(inVelocity2->mAngularVelocity);
		else
			JPH_ASSERT(false); // Static vs static is nonsensical!
		return jv;
	}

	static inline void	sApplyImpulse(BodyVelocityState *ioVelocity1, const BodyMassState *inMass1, BodyVelocityState *ioVelocity2, const BodyMassState *inMass2, float inLambda, Vec3Arg inWorldSpaceAxis)
	{
		Vec3 angular_impulse = inLambda * inWorldSpaceAxis;
		if constexpr (Type1 == EMotionType::Dynamic)
			ioVelocity1->mAngularVelocity -= inMass1->mInvInertia * angular_impulse;
		if constexpr (Type2 == EMotionType::Dynamic)
			ioVelocity2->mAngularVelocity += inMass2->mInvInertia * angular_impulse;
	}
};

JPH_NAMESPACE_END
