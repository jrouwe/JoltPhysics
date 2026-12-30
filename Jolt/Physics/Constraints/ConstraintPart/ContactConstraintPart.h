// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Physics/Body/BodyState.h>
#include <Jolt/Physics/Body/MotionType.h>

JPH_NAMESPACE_BEGIN

/// This is a copy of AxisConstraintPart, specialized to handle contact constraints. See the documentation of AxisConstraintPart for more documentation behind the math.
template <EMotionType Type1, EMotionType Type2>
class ContactConstraintPart
{
public:
	static inline float		sGetEffectiveMass(const BodyMassState *inMass1, const BodyMassState *inMass2, Vec3Arg inR1, Vec3Arg inR2, Vec3Arg inWorldSpaceAxis)
	{
		// Calculate inverse effective mass: K = J M^-1 J^T
		float inv_effective_mass;

		if constexpr (Type1 == EMotionType::Dynamic)
		{
			Vec3 r1_cross_axis = inR1.Cross(inWorldSpaceAxis);
			Vec3 inv_i1_r1_cross_axis = inMass1->mInvInertia * r1_cross_axis;
			inv_effective_mass = inMass1->GetInvMassScalar() + inv_i1_r1_cross_axis.Dot(r1_cross_axis);
		}
		else
			inv_effective_mass = 0.0f;

		if constexpr (Type2 == EMotionType::Dynamic)
		{
			Vec3 r2_cross_axis = inR2.Cross(inWorldSpaceAxis);
			Vec3 inv_i2_r2_cross_axis = inMass2->mInvInertia * r2_cross_axis;
			inv_effective_mass += inMass2->GetInvMassScalar() + inv_i2_r2_cross_axis.Dot(r2_cross_axis);
		}

		// If the inverse effective mass is nearly zero, the impulse can't affect the bodies so we return 0 to disable the constraint.
		return inv_effective_mass >= FLT_MIN? 1.0f / inv_effective_mass : 0.0f;
	}

	static inline float		sGetMinusJV(const BodyVelocityState *inVelocity1, const BodyVelocityState *inVelocity2, Vec3Arg inR1, Vec3Arg inR2, Vec3Arg inWorldSpaceAxis)
	{
		// Calculate jacobian multiplied by linear velocity
		Vec3 acc;
		if constexpr (Type1 != EMotionType::Static && Type2 != EMotionType::Static)
			acc = inWorldSpaceAxis * (inVelocity1->mLinearVelocity - inVelocity2->mLinearVelocity);
		else if constexpr (Type1 != EMotionType::Static)
			acc = inWorldSpaceAxis * inVelocity1->mLinearVelocity;
		else if constexpr (Type2 != EMotionType::Static)
			acc = -inWorldSpaceAxis * inVelocity2->mLinearVelocity;
		else
			JPH_ASSERT(false); // Static vs static is nonsensical!

		if constexpr (Type1 != EMotionType::Static)
			acc += inR1.Cross(inWorldSpaceAxis) * inVelocity1->mAngularVelocity;
		if constexpr (Type2 != EMotionType::Static)
			acc -= inR2.Cross(inWorldSpaceAxis) * inVelocity2->mAngularVelocity;

		return acc.ReduceSum();
	}

	static inline float		sGetImpulse(const BodyVelocityState *inVelocity1, const BodyVelocityState *inVelocity2, Vec3Arg inR1, Vec3Arg inR2, float inEffectiveMass, Vec3Arg inWorldSpaceAxis, float inBias = 0.0f)
	{
		float jv = sGetMinusJV(inVelocity1, inVelocity2, inR1, inR2, inWorldSpaceAxis);
		return inEffectiveMass * (jv - inBias);
	}

	static inline void		sApplyImpulse(BodyVelocityState *ioVelocity1, const BodyMassState *inMass1, BodyVelocityState *ioVelocity2, const BodyMassState *inMass2, Vec3Arg inR1, Vec3Arg inR2, float inLambda, Vec3Arg inWorldSpaceAxis)
	{
		Vec3 impulse = inLambda * inWorldSpaceAxis;
		if constexpr (Type1 == EMotionType::Dynamic)
		{
			ioVelocity1->mLinearVelocity -= inMass1->GetInvMass() * impulse;
			ioVelocity1->mAngularVelocity -= inMass1->mInvInertia * inR1.Cross(impulse);
		}
		if constexpr (Type2 == EMotionType::Dynamic)
		{
			ioVelocity2->mLinearVelocity += inMass2->GetInvMass() * impulse;
			ioVelocity2->mAngularVelocity += inMass2->mInvInertia * inR2.Cross(impulse);
		}
	}
};

JPH_NAMESPACE_END
