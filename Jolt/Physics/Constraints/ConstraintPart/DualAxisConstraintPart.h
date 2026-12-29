// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/StateRecorder.h>
#include <Jolt/Math/Vector.h>
#include <Jolt/Math/Matrix.h>

JPH_NAMESPACE_BEGIN

/**
	Constrains movement on 2 axis

	@see "Constraints Derivation for Rigid Body Simulation in 3D" - Daniel Chappuis, section 2.3.1

	Constraint equation (eq 51):

	\f[C = \begin{bmatrix} (p_2 - p_1) \cdot n_1 \\ (p_2 - p_1) \cdot n_2\end{bmatrix}\f]

	Jacobian (transposed) (eq 55):

	\f[J^T = \begin{bmatrix}
	-n_1					& -n_2					\\
	-(r_1 + u) \times n_1	& -(r_1 + u) \times n_2	\\
	n_1						& n_2					\\
	r_2 \times n_1			& r_2 \times n_2
	\end{bmatrix}\f]

	Used terms (here and below, everything in world space):\n
	n1, n2 = constraint axis (normalized).\n
	p1, p2 = constraint points.\n
	r1 = p1 - x1.\n
	r2 = p2 - x2.\n
	u = x2 + r2 - x1 - r1 = p2 - p1.\n
	x1, x2 = center of mass for the bodies.\n
	v = [v1, w1, v2, w2].\n
	v1, v2 = linear velocity of body 1 and 2.\n
	w1, w2 = angular velocity of body 1 and 2.\n
	M = mass matrix, a diagonal matrix of the mass and inertia with diagonal [m1, I1, m2, I2].\n
	\f$K^{-1} = \left( J M^{-1} J^T \right)^{-1}\f$ = effective mass.\n
	b = velocity bias.\n
**/
class DualAxisConstraintPart
{
public:
	using Vec2 = Vector<2>;
	using Mat22 = Matrix<2, 2>;

private:
	/// Internal helper function to update velocities of bodies after Lagrange multiplier is calculated
	JPH_INLINE void				ApplyVelocityStep(BodyState *ioState1, BodyState *ioState2, Vec3Arg inR1PlusU, Vec3Arg inR2, Vec3Arg inN1, Vec3Arg inN2, const Vec2 &inLambda) const
	{
		// Apply impulse if delta is not zero
		if (!inLambda.IsZero())
		{
			// Calculate velocity change due to constraint
			//
			// Impulse:
			// P = J^T lambda
			//
			// Euler velocity integration:
			// v' = v + M^-1 P
			Vec3 impulse = inN1 * inLambda[0] + inN2 * inLambda[1];
			if (BodyState::sIsDynamic(ioState1))
			{
				ioState1->mLinearVelocity -= ioState1->GetInvMass() * impulse;
				ioState1->mAngularVelocity -= ioState1->mInvInertia * inR1PlusU.Cross(impulse);
			}
			if (BodyState::sIsDynamic(ioState2))
			{
				ioState2->mLinearVelocity += ioState2->GetInvMass() * impulse;
				ioState2->mAngularVelocity += ioState2->mInvInertia * inR2.Cross(impulse);
			}
		}
	}

	/// Internal helper function to calculate the lagrange multiplier
	inline void					CalculateLagrangeMultiplier(const BodyState *inState1, const BodyState *inState2, Vec3Arg inR1PlusU, Vec3Arg inR2, Vec3Arg inN1, Vec3Arg inN2, Vec2 &outLambda) const
	{
		// Calculate lagrange multiplier:
		//
		// lambda = -K^-1 (J v + b)
		Vec3 delta_lin = BodyState::sGetLinearVelocity(inState1) - BodyState::sGetLinearVelocity(inState2);
		Vec3 ang1 = BodyState::sGetAngularVelocity(inState1), ang2 = BodyState::sGetAngularVelocity(inState2);
		Vec2 jv;
		jv[0] = inN1.Dot(delta_lin) + inR1PlusU.Cross(inN1).Dot(ang1) - inR2.Cross(inN1).Dot(ang2);
		jv[1] = inN2.Dot(delta_lin) + inR1PlusU.Cross(inN2).Dot(ang1) - inR2.Cross(inN2).Dot(ang2);
		outLambda = mEffectiveMass * jv;
	}

public:
	/// Calculate properties used during the functions below
	/// All input vectors are in world space
	inline void					CalculateConstraintProperties(const Body &inBody1, Mat44Arg inRotation1, Vec3Arg inR1PlusU, const Body &inBody2, Mat44Arg inRotation2, Vec3Arg inR2, Vec3Arg inN1, Vec3Arg inN2)
	{
		JPH_ASSERT(inN1.IsNormalized(1.0e-5f));
		JPH_ASSERT(inN2.IsNormalized(1.0e-5f));

		// Calculate effective mass: K^-1 = (J M^-1 J^T)^-1, eq 59
		Mat22 inv_effective_mass;
		if (inBody1.IsDynamic())
		{
			const MotionProperties *mp1 = inBody1.GetMotionProperties();
			Mat44 inv_i1 = mp1->GetInverseInertiaForRotation(inRotation1);
			Vec3 r1_plus_u_x_n1 = inR1PlusU.Cross(inN1);
			Vec3 r1_plus_u_x_n2 = inR1PlusU.Cross(inN2);
			Vec3 invi1_r1_plus_u_x_n1 = inv_i1.Multiply3x3(r1_plus_u_x_n1);
			Vec3 invi1_r1_plus_u_x_n2 = inv_i1.Multiply3x3(r1_plus_u_x_n2);

			inv_effective_mass(0, 0) = mp1->GetInverseMass() + r1_plus_u_x_n1.Dot(invi1_r1_plus_u_x_n1);
			inv_effective_mass(0, 1) = r1_plus_u_x_n1.Dot(invi1_r1_plus_u_x_n2);
			inv_effective_mass(1, 0) = r1_plus_u_x_n2.Dot(invi1_r1_plus_u_x_n1);
			inv_effective_mass(1, 1) = mp1->GetInverseMass() + r1_plus_u_x_n2.Dot(invi1_r1_plus_u_x_n2);
		}
		else
			inv_effective_mass = Mat22::sZero();

		if (inBody2.IsDynamic())
		{
			const MotionProperties *mp2 = inBody2.GetMotionProperties();
			Mat44 inv_i2 = mp2->GetInverseInertiaForRotation(inRotation2);
			Vec3 r2_x_n1 = inR2.Cross(inN1);
			Vec3 r2_x_n2 = inR2.Cross(inN2);
			Vec3 invi2_r2_x_n1 = inv_i2.Multiply3x3(r2_x_n1);
			Vec3 invi2_r2_x_n2 = inv_i2.Multiply3x3(r2_x_n2);

			inv_effective_mass(0, 0) += mp2->GetInverseMass() + r2_x_n1.Dot(invi2_r2_x_n1);
			inv_effective_mass(0, 1) += r2_x_n1.Dot(invi2_r2_x_n2);
			inv_effective_mass(1, 0) += r2_x_n2.Dot(invi2_r2_x_n1);
			inv_effective_mass(1, 1) += mp2->GetInverseMass() + r2_x_n2.Dot(invi2_r2_x_n2);
		}

		if (!mEffectiveMass.SetInversed(inv_effective_mass))
			Deactivate();
	}

	/// Deactivate this constraint
	inline void					Deactivate()
	{
		mEffectiveMass.SetZero();
		mTotalLambda.SetZero();
	}

	/// Check if constraint is active
	inline bool					IsActive() const
	{
		return !mEffectiveMass.IsZero();
	}

	/// Must be called from the WarmStartVelocityConstraint call to apply the previous frame's impulses
	/// All input vectors are in world space and should be calculated for the current position and rotation of the bodies
	inline void					WarmStart(BodyState *ioState1, BodyState *ioState2, Vec3Arg inR1PlusU, Vec3Arg inR2, Vec3Arg inN1, Vec3Arg inN2, float inWarmStartImpulseRatio)
	{
		mTotalLambda *= inWarmStartImpulseRatio;
		ApplyVelocityStep(ioState1, ioState2, inR1PlusU, inR2, inN1, inN2, mTotalLambda);
	}

	/// Iteratively update the velocity constraint. Makes sure d/dt C(...) = 0, where C is the constraint equation.
	/// All input vectors are in world space and should be calculated for the current position and rotation of the bodies
	inline void					SolveVelocityConstraint(BodyState *ioState1, BodyState *ioState2, Vec3Arg inR1PlusU, Vec3Arg inR2, Vec3Arg inN1, Vec3Arg inN2)
	{
		Vec2 lambda;
		CalculateLagrangeMultiplier(ioState1, ioState2, inR1PlusU, inR2, inN1, inN2, lambda);

		// Store accumulated lambda
		mTotalLambda += lambda;

		ApplyVelocityStep(ioState1, ioState2, inR1PlusU, inR2, inN1, inN2, lambda);
	}

	/// Override total lagrange multiplier, can be used to set the initial value for warm starting
	inline void					SetTotalLambda(const Vec2 &inLambda)
	{
		mTotalLambda = inLambda;
	}

	/// Return lagrange multiplier
	inline const Vec2 &			GetTotalLambda() const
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
	Mat22						mEffectiveMass;
	Vec2						mTotalLambda { Vec2::sZero() };
};

JPH_NAMESPACE_END
