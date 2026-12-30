// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/StateRecorder.h>

JPH_NAMESPACE_BEGIN

/// Constraint that constrains a rotation to a translation
///
/// Constraint equation:
///
/// C = Theta(t) - r d(t)
///
/// Derivative:
///
/// d/dt C = 0
/// <=> w1 . a - r v2 . b = 0
///
/// Jacobian:
///
/// \f[J = \begin{bmatrix}0 & a^T & -r b^T & 0\end{bmatrix}\f]
///
/// Used terms (here and below, everything in world space):\n
/// a = axis around which body 1 rotates (normalized).\n
/// b = axis along which body 2 slides (normalized).\n
/// Theta(t) = rotation around a of body 1.\n
/// d(t) = distance body 2 slides.\n
/// r = ratio between rotation and translation.\n
/// v = [v1, w1, v2, w2].\n
/// v1, v2 = linear velocity of body 1 and 2.\n
/// w1, w2 = angular velocity of body 1 and 2.\n
/// M = mass matrix, a diagonal matrix of the mass and inertia with diagonal [m1, I1, m2, I2].\n
/// \f$K^{-1} = \left( J M^{-1} J^T \right)^{-1}\f$ = effective mass.\n
class RackAndPinionConstraintPart
{
	/// Internal helper function to update velocities of bodies after Lagrange multiplier is calculated
	JPH_INLINE void				ApplyVelocityStep(BodyState *ioState1, Vec3Arg inWorldSpaceHingeAxis, BodyState *ioState2, Vec3Arg inWorldSpaceSliderAxis, float inRatio, float inLambda) const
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
				ioState1->mAngularVelocity += ioState1->mInvInertia * (inLambda * inWorldSpaceHingeAxis);
			if (BodyState::sIsDynamic(ioState2))
				ioState2->mLinearVelocity -= ioState2->GetInvMass() * (inRatio * inLambda * inWorldSpaceSliderAxis);
		}
	}

public:
	/// Calculate properties used during the functions below
	/// @param inBody1 The first body that this constraint is attached to
	/// @param inBody2 The second body that this constraint is attached to
	/// @param inWorldSpaceHingeAxis The axis around which body 1 rotates
	/// @param inWorldSpaceSliderAxis The axis along which body 2 slides
	/// @param inRatio The ratio between rotation and translation
	inline void					CalculateConstraintProperties(const Body &inBody1, Vec3Arg inWorldSpaceHingeAxis, const Body &inBody2, Vec3Arg inWorldSpaceSliderAxis, float inRatio)
	{
		JPH_ASSERT(inWorldSpaceHingeAxis.IsNormalized(1.0e-4f));
		JPH_ASSERT(inWorldSpaceSliderAxis.IsNormalized(1.0e-4f));

		// Calculate: I1^-1 a
		Vec3 invi1_a = inBody1.IsDynamic()? inBody1.GetMotionProperties()->MultiplyWorldSpaceInverseInertiaByVector(inBody1.GetRotation(), inWorldSpaceHingeAxis) : Vec3::sZero();

		// Calculate: r/m2
		float ratio_inv_m2 = inBody2.IsDynamic()? inRatio * inBody2.GetMotionProperties()->GetInverseMass() : 0.0f;

		// K^-1 = 1 / (J M^-1 J^T) = 1 / (a^T I1^-1 a + 1/m2 * r^2 * b . b)
		float inv_effective_mass = inWorldSpaceHingeAxis.Dot(invi1_a) + ratio_inv_m2 * inRatio;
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
	/// @param inWorldSpaceHingeAxis The axis around which body 1 rotates for the current rotation of body 1
	/// @param inWorldSpaceSliderAxis The axis along which body 2 slides for the current rotation of body 2
	/// @param inRatio The ratio between rotation and translation
	/// @param inWarmStartImpulseRatio Ratio of new step to old time step (dt_new / dt_old) for scaling the lagrange multiplier of the previous frame
	inline void					WarmStart(BodyState *ioState1, Vec3Arg inWorldSpaceHingeAxis, BodyState *ioState2, Vec3Arg inWorldSpaceSliderAxis, float inRatio, float inWarmStartImpulseRatio)
	{
		mTotalLambda *= inWarmStartImpulseRatio;
		ApplyVelocityStep(ioState1, inWorldSpaceHingeAxis, ioState2, inWorldSpaceSliderAxis, inRatio, mTotalLambda);
	}

	/// Iteratively update the velocity constraint. Makes sure d/dt C(...) = 0, where C is the constraint equation.
	/// @param ioState1 State of body 1 (which must be dynamic), its velocity is updated
	/// @param ioState2 State of body 2 (which must be dynamic), its velocity is updated
	/// @param inWorldSpaceHingeAxis The axis around which body 1 rotates for the current rotation of body 1
	/// @param inWorldSpaceSliderAxis The axis along which body 2 slides for the current rotation of body 2
	/// @param inRatio The ratio between rotation and translation
	inline void					SolveVelocityConstraint(BodyState *ioState1, Vec3Arg inWorldSpaceHingeAxis, BodyState *ioState2, Vec3Arg inWorldSpaceSliderAxis, float inRatio)
	{
		// Lagrange multiplier is:
		//
		// lambda = -K^-1 (J v + b)
		float lambda = mEffectiveMass * (inRatio * inWorldSpaceSliderAxis.Dot(BodyVelocityState::sGetLinearVelocity(ioState2)) - inWorldSpaceHingeAxis.Dot(BodyVelocityState::sGetAngularVelocity(ioState1)));
		mTotalLambda += lambda; // Store accumulated impulse

		ApplyVelocityStep(ioState1, inWorldSpaceHingeAxis, ioState2, inWorldSpaceSliderAxis, inRatio, lambda);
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
