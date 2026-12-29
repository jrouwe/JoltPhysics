// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Jolt/Math/SymMat33.h>
#include <Jolt/Physics/Body/MotionType.h>

JPH_NAMESPACE_BEGIN

/// Cached inverse mass and world space inverse inertia tensor of a Body
class BodyMassState
{
public:
	/// Get the inverse mass of the body (0 if infinite mass), 0 for axis that are locked
	JPH_INLINE Vec3	GetInvMass() const											{ return Vec3::sLoadFloat3Unsafe(mInvMass); }

	/// Get a scalar version of the inverse mass, only returns 0 if the body has infinite mass or all translation axis are locked
	JPH_INLINE float GetInvMassScalar() const									{ return GetInvMass().ReduceMax(); }

	/// Return a body that cannot move
	static inline BodyMassState	sFixed()										{ BodyMassState state; state.mInvMass = { 0.0f, 0.0f, 0.0f }; state.mInvInertia = SymMat33::sZero(); return state; }

	inline BodyMassState Scaled(float inInvMassScale, float inInvInertiaScale) const
	{
		BodyMassState state;
		for (int i = 0; i < 3; ++i)
			state.mInvMass[i] = mInvMass[i] * inInvMassScale;
		state.mInvInertia = mInvInertia * inInvInertiaScale;
		return state;
	}

	Float3			mInvMass;													///< Inverse mass of the body (0 if infinite mass), 0 for axis that are locked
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

	/// Transform a vector based on the delta position and rotation of the body state. Bodies without a state (inState == nullptr, see Body::GetBodyStateInternal) don't transform.
	static Vec3		sApplyDeltaTransform(const BodyPositionState *inState, Vec3Arg inV) { return inState != nullptr? inState->mDeltaPosition + inState->mDeltaRotation * inV : inV; }
	static Vec3		sApplyDeltaRotation(const BodyPositionState *inState, Vec3Arg inV) { return inState != nullptr? inState->mDeltaRotation * inV : inV; }
	static Quat		sApplyDeltaRotation(const BodyPositionState *inState, QuatArg inQ) { return inState != nullptr? inState->mDeltaRotation * inQ : inQ; }

	/// Update the lever arms of a constraint that acts on a point that is attached to body 2 based on the delta position and rotation of both bodies.
	/// @param inState1 State of body 1 (can be nullptr)
	/// @param inState2 State of body 2 (can be nullptr)
	/// @param ioR1PlusU Vector from the center of mass of body 1 to the constraint point on body 2 (r1 + u = x2 + r2 - x1)
	/// @param ioR2 Vector from the center of mass of body 2 to the constraint point on body 2 (r2)
	static void		sApplyDeltaToLeverArms(const BodyPositionState *inState1, const BodyPositionState *inState2, Vec3 &ioR1PlusU, Vec3 &ioR2)
	{
		if (inState1 != nullptr)
			ioR1PlusU -= inState1->mDeltaPosition;
		if (inState2 != nullptr)
		{
			Vec3 r2 = inState2->mDeltaRotation * ioR2;
			ioR1PlusU += inState2->mDeltaPosition + (r2 - ioR2);
			ioR2 = r2;
		}
	}

	Vec3			mDeltaPosition;												///< Change in center of mass position
	Quat			mDeltaRotation;												///< Change in orientation
};

/// State of a body, internally used during the simulation step to have a compact representation of the relevant properties
class BodyState : public BodyMassState, public BodyVelocityState, public BodyPositionState
{
public:
	/// Check the type of the body
	static bool		sIsKinematic(const BodyState *inState)						{ return inState != nullptr && inState->mMotionType == EMotionType::Kinematic; }
	static bool		sIsDynamic(const BodyState *inState)						{ return inState != nullptr && inState->mMotionType == EMotionType::Dynamic; }

	EMotionType		mMotionType;												///< Motion type of the body
};

JPH_NAMESPACE_END
