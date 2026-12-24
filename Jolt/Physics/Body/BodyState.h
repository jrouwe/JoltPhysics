// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Math/SymMat33.h>

JPH_NAMESPACE_BEGIN

/// Cached inverse mass and world space inverse inertia tensor of a Body
class BodyMassState
{
public:
	/// Takes a translation vector inV and returns a vector where the components that are not allowed by mLinearDOFsMask are set to 0
	JPH_INLINE Vec3	LockTranslation(Vec3Arg inV) const							{ return Vec3::sAnd(inV, Vec3::sLoadFloat3Unsafe(mLinearDOFsMask)); }

	/// Return a body that cannot move
	static inline BodyMassState	sFixed()										{ BodyMassState state; state.mLinearDOFsMask = { 0, 0, 0 }; state.mInvMass = 0.0f; state.mInvInertia = SymMat33::sZero(); return state; }

	Float3			mLinearDOFsMask;											///< Mask for linear degrees of freedom (0 = locked, 0xffffffff = free)
	float			mInvMass;													///< Inverse mass of the body (0 if infinite mass)
	SymMat33		mInvInertia;												///< Inverse inertia tensor in world space (0 if infinite mass)
};

/// Current (cached) velocity of a Body
class BodyVelocityState
{
public:
	/// Velocity of a point (relative to the center of mass)
	Vec3			GetPointVelocityCOM(Vec3Arg inPointRelativeToCOM) const		{ return mLinearVelocity + mAngularVelocity.Cross(inPointRelativeToCOM); }

	/// Get the velocity of a body given its state. Bodies without a state (inState == nullptr, see Body::GetBodyStateInternal) don't move.
	static Vec3		sGetLinearVelocity(const BodyVelocityState *inState)		{ return inState != nullptr? inState->mLinearVelocity : Vec3::sZero(); }
	static Vec3		sGetAngularVelocity(const BodyVelocityState *inState)		{ return inState != nullptr? inState->mAngularVelocity : Vec3::sZero(); }

	Vec3			mLinearVelocity;											///< World space linear velocity of the center of mass (m / s)
	Vec3			mAngularVelocity;											///< World space angular velocity (rad / s)
};

/// Position and rotation delta for a Body
class BodyPositionState
{
public:
	void			AddRotationStep(Vec3Arg inAngularVelocityTimesDeltaTime)
	{
		// This used to use the equation: d/dt R(t) = 1/2 * w(t) * R(t) so that R(t + dt) = R(t) + 1/2 * w(t) * R(t) * dt
		// See: Appendix B of An Introduction to Physically Based Modeling: Rigid Body Simulation II-Nonpenetration Constraints
		// URL: https://www.cs.cmu.edu/~baraff/sigcourse/notesd2.pdf
		// But this is a first order approximation and does not work well for kinematic ragdolls that are driven to a new
		// pose if the poses differ enough. So now we split w(t) * dt into an axis and angle part and create a quaternion with it.
		// Note that the resulting quaternion is normalized since otherwise numerical drift will eventually make the rotation non-normalized.
		// Slowly rotating bodies must keep rotating, so only steps of at most 1.0e-15 radians are skipped. Above that length the squared length is so far
		// above FLT_MIN that squared components that are denormal (or flushed to zero) are negligible and the axis is accurately normalized.
		// Note that mRotation is single precision: for a general orientation, rounding dominates the result of steps of about 1.0e-7 radians and smaller.
		float len = inAngularVelocityTimesDeltaTime.Length();
		if (len > 1.0e-15f)
		{
			mDeltaRotation = Quat::sRotation(inAngularVelocityTimesDeltaTime / len, len) * mDeltaRotation;
			JPH_ASSERT(!mDeltaRotation.IsNaN());
		}
	}

	Vec3			mDeltaPosition;												///< Change in center of mass position
	Quat			mDeltaRotation;												///< Change in orientation
};

/// State of a body, internally used during the simulation step to have a compact representation of the relevant properties
class BodyState : public BodyMassState, public BodyVelocityState, public BodyPositionState
{
};

JPH_NAMESPACE_END
