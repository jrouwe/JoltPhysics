// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2022 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/StateRecorder.h>

JPH_NAMESPACE_BEGIN

/// Constraint part to an AxisConstraintPart but both bodies have an independent axis on which the force is applied.
///
/// Constraint equation:
///
/// \f[C = (x_1 + r_1 - f_1) . n_1 + r (x_2 + r_2 - f_2) \cdot n_2\f]
///
/// Calculating the Jacobian:
///
/// \f[dC/dt = (v_1 + w_1 \times r_1) \cdot n_1 + (x_1 + r_1 - f_1) \cdot d n_1/dt + r (v_2 + w_2 \times r_2) \cdot n_2 + r (x_2 + r_2 - f_2) \cdot d n_2/dt\f]
///
/// Assuming that d n1/dt and d n2/dt are small this becomes:
///
/// \f[(v_1 + w_1 \times r_1) \cdot n_1 + r (v_2 + w_2 \times r_2) \cdot n_2\f]
/// \f[= v_1 \cdot n_1 + r_1 \times n_1 \cdot w_1 + r v_2 \cdot n_2 + r r_2 \times n_2 \cdot w_2\f]
///
/// Jacobian:
///
/// \f[J = \begin{bmatrix}n_1 & r_1 \times n_1 & r n_2 & r r_2 \times n_2\end{bmatrix}\f]
///
/// Effective mass:
///
/// \f[K = m_1^{-1} + r_1 \times n_1 I_1^{-1} r_1 \times n_1 + r^2 m_2^{-1} + r^2 r_2 \times n_2 I_2^{-1} r_2 \times n_2\f]
///
/// Used terms (here and below, everything in world space):\n
/// n1 = (x1 + r1 - f1) / |x1 + r1 - f1|, axis along which the force is applied for body 1\n
/// n2 = (x2 + r2 - f2) / |x2 + r2 - f2|, axis along which the force is applied for body 2\n
/// r = ratio how forces are applied between bodies.\n
/// x1, x2 = center of mass for the bodies.\n
/// v = [v1, w1, v2, w2].\n
/// v1, v2 = linear velocity of body 1 and 2.\n
/// w1, w2 = angular velocity of body 1 and 2.\n
/// M = mass matrix, a diagonal matrix of the mass and inertia with diagonal [m1, I1, m2, I2].\n
/// \f$K^{-1} = \left( J M^{-1} J^T \right)^{-1}\f$ = effective mass.\n
/// b = velocity bias.\n
class IndependentAxisConstraintPart
{
	/// Internal helper function to update velocities of bodies after Lagrange multiplier is calculated
	JPH_INLINE void				ApplyVelocityStep(BodyState *ioState1, BodyState *ioState2, Vec3Arg inR1, Vec3Arg inN1, Vec3Arg inR2, Vec3Arg inN2, float inRatio, float inLambda) const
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
			{
				Vec3 impulse = inLambda * inN1;
				ioState1->mLinearVelocity += ioState1->GetInvMass() * impulse;
				ioState1->mAngularVelocity += ioState1->mInvInertia * inR1.Cross(impulse);
			}
			if (BodyState::sIsDynamic(ioState2))
			{
				Vec3 impulse = (inRatio * inLambda) * inN2;
				ioState2->mLinearVelocity += ioState2->GetInvMass() * impulse;
				ioState2->mAngularVelocity += ioState2->mInvInertia * inR2.Cross(impulse);
			}
		}
	}

public:
	/// Calculate properties used during the functions below
	/// @param inBody1 The first body that this constraint is attached to
	/// @param inBody2 The second body that this constraint is attached to
	/// @param inR1 The position on which the constraint operates on body 1 relative to COM
	/// @param inN1 The world space normal in which the constraint operates for body 1
	/// @param inR2 The position on which the constraint operates on body 1 relative to COM
	/// @param inN2 The world space normal in which the constraint operates for body 2
	/// @param inRatio The ratio how forces are applied between bodies
	inline void					CalculateConstraintProperties(const Body &inBody1, const Body &inBody2, Vec3Arg inR1, Vec3Arg inN1, Vec3Arg inR2, Vec3Arg inN2, float inRatio)
	{
		JPH_ASSERT(inN1.IsNormalized(1.0e-4f) && inN2.IsNormalized(1.0e-4f));

		float inv_effective_mass = 0.0f;

		if (inBody1.IsDynamic())
		{
			const MotionProperties *mp1 = inBody1.GetMotionProperties();

			Vec3 r1_x_n1 = inR1.Cross(inN1);
			inv_effective_mass = mp1->GetInverseMass() + mp1->MultiplyWorldSpaceInverseInertiaByVector(inBody1.GetRotation(), r1_x_n1).Dot(r1_x_n1);
		}

		if (inBody2.IsDynamic())
		{
			const MotionProperties *mp2 = inBody2.GetMotionProperties();

			Vec3 ratio_r2_x_n2 = inRatio * inR2.Cross(inN2);
			inv_effective_mass += Square(inRatio) * mp2->GetInverseMass() + mp2->MultiplyWorldSpaceInverseInertiaByVector(inBody2.GetRotation(), ratio_r2_x_n2).Dot(ratio_r2_x_n2);
		}

		// Calculate inverse effective mass: K = J M^-1 J^T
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
	/// @param ioState1 State of body 1, its velocity is updated (nullptr if the body is static or sleeping)
	/// @param ioState2 State of body 2, its velocity is updated (nullptr if the body is static or sleeping)
	/// @param inR1 The position on which the constraint operates on body 1 relative to COM for the current rotation of body 1
	/// @param inN1 The world space normal in which the constraint operates for body 1 for the current position and rotation of body 1
	/// @param inR2 The position on which the constraint operates on body 2 relative to COM for the current rotation of body 2
	/// @param inN2 The world space normal in which the constraint operates for body 2 for the current position and rotation of body 2
	/// @param inRatio The ratio how forces are applied between bodies
	/// @param inWarmStartImpulseRatio Ratio of new step to old time step (dt_new / dt_old) for scaling the lagrange multiplier of the previous frame
	inline void					WarmStart(BodyState *ioState1, BodyState *ioState2, Vec3Arg inR1, Vec3Arg inN1, Vec3Arg inR2, Vec3Arg inN2, float inRatio, float inWarmStartImpulseRatio)
	{
		mTotalLambda *= inWarmStartImpulseRatio;
		ApplyVelocityStep(ioState1, ioState2, inR1, inN1, inR2, inN2, inRatio, mTotalLambda);
	}

	/// Iteratively update the velocity constraint. Makes sure d/dt C(...) = 0, where C is the constraint equation.
	/// @param ioState1 State of body 1, its velocity is updated (nullptr if the body is static or sleeping)
	/// @param ioState2 State of body 2, its velocity is updated (nullptr if the body is static or sleeping)
	/// @param inR1 The position on which the constraint operates on body 1 relative to COM for the current rotation of body 1
	/// @param inN1 The world space normal in which the constraint operates for body 1 for the current position and rotation of body 1
	/// @param inR2 The position on which the constraint operates on body 2 relative to COM for the current rotation of body 2
	/// @param inN2 The world space normal in which the constraint operates for body 2 for the current position and rotation of body 2
	/// @param inRatio The ratio how forces are applied between bodies
	/// @param inMinLambda Minimum angular impulse to apply (N m s)
	/// @param inMaxLambda Maximum angular impulse to apply (N m s)
	inline void					SolveVelocityConstraint(BodyState *ioState1, BodyState *ioState2, Vec3Arg inR1, Vec3Arg inN1, Vec3Arg inR2, Vec3Arg inN2, float inRatio, float inMinLambda, float inMaxLambda)
	{
		// Lagrange multiplier is:
		//
		// lambda = -K^-1 (J v + b)
		float lambda = -mEffectiveMass * (inN1.Dot(BodyState::sGetLinearVelocity(ioState1)) + inR1.Cross(inN1).Dot(BodyState::sGetAngularVelocity(ioState1)) + inRatio * (inN2.Dot(BodyState::sGetLinearVelocity(ioState2)) + inR2.Cross(inN2).Dot(BodyState::sGetAngularVelocity(ioState2))));
		float new_lambda = Clamp(mTotalLambda + lambda, inMinLambda, inMaxLambda); // Clamp impulse
		lambda = new_lambda - mTotalLambda; // Lambda potentially got clamped, calculate the new impulse to apply
		mTotalLambda = new_lambda; // Store accumulated impulse

		ApplyVelocityStep(ioState1, ioState2, inR1, inN1, inR2, inN2, inRatio, lambda);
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
