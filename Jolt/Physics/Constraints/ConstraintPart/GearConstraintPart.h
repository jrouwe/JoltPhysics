// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/StateRecorder.h>

JPH_NAMESPACE_BEGIN

/// Constraint that constrains two rotations using a gear (rotating in opposite direction)
///
/// Constraint equation:
///
/// C = Rotation1(t) + r Rotation2(t)
///
/// Derivative:
///
/// d/dt C = 0
/// <=> w1 . a + r w2 . b = 0
///
/// Jacobian:
///
/// \f[J = \begin{bmatrix}0 & a^T & 0 & r b^T\end{bmatrix}\f]
///
/// Used terms (here and below, everything in world space):\n
/// a = axis around which body 1 rotates (normalized).\n
/// b = axis along which body 2 slides (normalized).\n
/// Rotation1(t) = rotation around a of body 1.\n
/// Rotation2(t) = rotation around b of body 2.\n
/// r = ratio between rotation for body 1 and 2.\n
/// v = [v1, w1, v2, w2].\n
/// v1, v2 = linear velocity of body 1 and 2.\n
/// w1, w2 = angular velocity of body 1 and 2.\n
/// M = mass matrix, a diagonal matrix of the mass and inertia with diagonal [m1, I1, m2, I2].\n
/// \f$K^{-1} = \left( J M^{-1} J^T \right)^{-1}\f$ = effective mass.\n
class GearConstraintPart
{
	/// Internal helper function to update velocities of bodies after Lagrange multiplier is calculated
	JPH_INLINE void				ApplyVelocityStep(BodyState *ioState1, Vec3Arg inWorldSpaceHingeAxis1, BodyState *ioState2, Vec3Arg inWorldSpaceHingeAxis2, float inRatio, float inLambda) const
	{
		// Apply impulse if delta is not zero
		if (inLambda != 0.0f)
		{
			// Calculate velocity change due to constraint
			//
			// Impulse:
			// P = J^T lambda
			//
			// Euler velocity integration:
			// v' = v + M^-1 P
			if (BodyState::sIsDynamic(ioState1))
				ioState1->mAngularVelocity += ioState1->mInvInertia * (inLambda * inWorldSpaceHingeAxis1);
			if (BodyState::sIsDynamic(ioState2))
				ioState2->mAngularVelocity += ioState2->mInvInertia * (inRatio * inLambda * inWorldSpaceHingeAxis2);
		}
	}

public:
	/// Calculate properties used during the functions below
	/// @param inBody1 The first body that this constraint is attached to
	/// @param inBody2 The second body that this constraint is attached to
	/// @param inWorldSpaceHingeAxis1 The axis around which body 1 rotates
	/// @param inWorldSpaceHingeAxis2 The axis around which body 2 rotates
	/// @param inRatio The ratio between rotation and translation
	inline void					CalculateConstraintProperties(const Body &inBody1, Vec3Arg inWorldSpaceHingeAxis1, const Body &inBody2, Vec3Arg inWorldSpaceHingeAxis2, float inRatio)
	{
		JPH_ASSERT(inWorldSpaceHingeAxis1.IsNormalized(1.0e-4f));
		JPH_ASSERT(inWorldSpaceHingeAxis2.IsNormalized(1.0e-4f));

		// Calculate: I1^-1 a
		Vec3 invi1_a = inBody1.IsDynamic()? inBody1.GetMotionProperties()->MultiplyWorldSpaceInverseInertiaByVector(inBody1.GetRotation(), inWorldSpaceHingeAxis1) : Vec3::sZero();

		// Calculate: r * I2^-1 b
		Vec3 ratio_invi2_b = inBody2.IsDynamic()? inRatio * inBody2.GetMotionProperties()->MultiplyWorldSpaceInverseInertiaByVector(inBody2.GetRotation(), inWorldSpaceHingeAxis2) : Vec3::sZero();

		// K^-1 = 1 / (J M^-1 J^T) = 1 / (a^T I1^-1 a + r^2 * b^T I2^-1 b)
		float inv_effective_mass = inWorldSpaceHingeAxis1.Dot(invi1_a) + inWorldSpaceHingeAxis2.Dot(ratio_invi2_b) * inRatio;
		if (inv_effective_mass < FLT_MIN)
			Deactivate();
		else
			mEffectiveMass = 1.0f / inv_effective_mass;
	}

	/// Deactivate this constraint
	inline void					Deactivate()
	{
		mEffectiveMass = 0.0f;
		mTotalLambda = 0.0f;
	}

	/// Check if constraint is active
	inline bool					IsActive() const
	{
		return mEffectiveMass != 0.0f;
	}

	/// Must be called from the WarmStartVelocityConstraint call to apply the previous frame's impulses
	/// @param ioState1 State of body 1 (which must be dynamic), its velocity is updated
	/// @param ioState2 State of body 2 (which must be dynamic), its velocity is updated
	/// @param inWorldSpaceHingeAxis1 The axis around which body 1 rotates for the current rotation of body 1
	/// @param inWorldSpaceHingeAxis2 The axis around which body 2 rotates for the current rotation of body 2
	/// @param inRatio The ratio between rotation and translation
	/// @param inWarmStartImpulseRatio Ratio of new step to old time step (dt_new / dt_old) for scaling the lagrange multiplier of the previous frame
	inline void					WarmStart(BodyState *ioState1, Vec3Arg inWorldSpaceHingeAxis1, BodyState *ioState2, Vec3Arg inWorldSpaceHingeAxis2, float inRatio, float inWarmStartImpulseRatio)
	{
		mTotalLambda *= inWarmStartImpulseRatio;
		ApplyVelocityStep(ioState1, inWorldSpaceHingeAxis1, ioState2, inWorldSpaceHingeAxis2, inRatio, mTotalLambda);
	}

	/// Iteratively update the velocity constraint. Makes sure d/dt C(...) = 0, where C is the constraint equation.
	/// @param ioState1 State of body 1 (which must be dynamic), its velocity is updated
	/// @param ioState2 State of body 2 (which must be dynamic), its velocity is updated
	/// @param inWorldSpaceHingeAxis1 The axis around which body 1 rotates for the current rotation of body 1
	/// @param inWorldSpaceHingeAxis2 The axis around which body 2 rotates for the current rotation of body 2
	/// @param inRatio The ratio between rotation and translation
	inline void					SolveVelocityConstraint(BodyState *ioState1, Vec3Arg inWorldSpaceHingeAxis1, BodyState *ioState2, Vec3Arg inWorldSpaceHingeAxis2, float inRatio)
	{
		// Lagrange multiplier is:
		//
		// lambda = -K^-1 (J v + b)
		float lambda = -mEffectiveMass * (inWorldSpaceHingeAxis1.Dot(BodyVelocityState::sGetAngularVelocity(ioState1)) + inRatio * inWorldSpaceHingeAxis2.Dot(BodyVelocityState::sGetAngularVelocity(ioState2)));
		mTotalLambda += lambda; // Store accumulated impulse

		ApplyVelocityStep(ioState1, inWorldSpaceHingeAxis1, ioState2, inWorldSpaceHingeAxis2, inRatio, lambda);
	}

	/// Return lagrange multiplier
	float						GetTotalLambda() const
	{
		return mTotalLambda;
	}

	/// Save state of this constraint part
	void						SaveState(StateRecorder &inStream) const
	{
		inStream.Write(mTotalLambda);
	}

	/// Restore state of this constraint part
	void						RestoreState(StateRecorder &inStream)
	{
		inStream.Read(mTotalLambda);
	}

private:
	float						mEffectiveMass = 0.0f;
	float						mTotalLambda = 0.0f;
};

JPH_NAMESPACE_END
