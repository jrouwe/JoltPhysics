// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/EstimateCollisionResponse.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Constraints/ConstraintPart/ContactConstraintPart.h>
#include <Jolt/Physics/Constraints/ConstraintPart/AngularFrictionConstraintPart.h>

JPH_NAMESPACE_BEGIN

void EstimateCollisionResponse(const Body &inBody1, const Body &inBody2, const ContactManifold &inManifold, CollisionEstimationResult &outResult, const ContactSettings &inContactSettings, float inMinVelocityForRestitution, uint inNumIterations)
{
	ContactPoints::size_type num_points = inManifold.mRelativeContactPointsOn1.size();
	JPH_ASSERT(num_points == inManifold.mRelativeContactPointsOn2.size());

	// Calculate friction directions
	Vec3 tangent1 = inManifold.mWorldSpaceNormal.GetNormalizedPerpendicular();
	Vec3 tangent2 = inManifold.mWorldSpaceNormal.Cross(tangent1);

	// Get body velocities
	BodyVelocityState velocity1 = inBody1.GetVelocityStateInternal();
	BodyVelocityState velocity2 = inBody2.GetVelocityStateInternal();

	if (inContactSettings.mIsSensor)
	{
		// Sensors don't have a collision response
		outResult.mLinearVelocity1 = velocity1.mLinearVelocity;
		outResult.mAngularVelocity1 = velocity1.mAngularVelocity;
		outResult.mLinearVelocity2 = velocity2.mLinearVelocity;
		outResult.mAngularVelocity2 = velocity2.mAngularVelocity;
		outResult.mFrictionPoint = Vec3::sZero();
		outResult.mFrictionImpulse = Vec3::sZero();
		outResult.mAngularFrictionImpulse = 0.0f;
		outResult.mContactImpulse.resize(num_points);
		for (uint c = 0; c < num_points; ++c)
			outResult.mContactImpulse[c] = 0.0f;
		return;
	}

	// Get inverse mass and inertia
	BodyMassState mass1 = inBody1.GetMassStateInternal(inContactSettings.mInvMassScale1, inContactSettings.mInvInertiaScale1);
	BodyMassState mass2 = inBody2.GetMassStateInternal(inContactSettings.mInvMassScale2, inContactSettings.mInvInertiaScale2);

	// Get center of masses relative to the base offset
	Vec3 com1 = Vec3(inBody1.GetCenterOfMassPosition() - inManifold.mBaseOffset);
	Vec3 com2 = Vec3(inBody2.GetCenterOfMassPosition() - inManifold.mBaseOffset);

	// Bodies that are not dynamic have zero inverse mass and inertia so we can always use the dynamic vs dynamic version
	using ContactPart = ContactConstraintPart<EMotionType::Dynamic, EMotionType::Dynamic>;
	using AngularFrictionPart = AngularFrictionConstraintPart<EMotionType::Dynamic, EMotionType::Dynamic>;

	// Initialize the constraint properties
	struct Contact
	{
		Vec3		mR1;
		Vec3		mR2;
		float		mEffectiveMass;
		float		mBias;
		float		mDistanceToFrictionCenter;
		float		mNonPenetrationLambda;
	};
	Contact contact_constraints[ContactPoints::Capacity];
	Vec3 friction_point1 = Vec3::sZero(), friction_point2 = Vec3::sZero();
	for (uint c = 0; c < num_points; ++c)
	{
		Contact &contact = contact_constraints[c];
		contact.mNonPenetrationLambda = 0.0f;

		Vec3 p1 = inManifold.mRelativeContactPointsOn1[c];
		Vec3 p2 = inManifold.mRelativeContactPointsOn2[c];

		// Calculate friction lever arm points per body so that the friction lever arm is not perturbed
		// by the normal-direction separation of a speculative contact
		friction_point1 += p1;
		friction_point2 += p2;

		// Calculate contact point relative to com
		contact.mR1 = p1 - com1;
		contact.mR2 = p2 - com2;

		// Handle elastic collisions
		contact.mBias = 0.0f;
		if (inContactSettings.mCombinedRestitution > 0.0f)
		{
			// Calculate velocity of contact point
			Vec3 relative_velocity = velocity2.GetPointVelocityCOM(contact.mR2) - velocity1.GetPointVelocityCOM(contact.mR1);
			float normal_velocity = relative_velocity.Dot(inManifold.mWorldSpaceNormal);

			// If it is big enough, apply restitution
			if (normal_velocity < -inMinVelocityForRestitution)
				contact.mBias = inContactSettings.mCombinedRestitution * normal_velocity;
		}

		// Initialize contact constraint
		contact.mEffectiveMass = ContactPart::sGetEffectiveMass(&mass1, &mass2, contact.mR1, contact.mR2, inManifold.mWorldSpaceNormal);
	}

	// Calculate distance to friction center for each point
	float num_points_f = float(num_points);
	friction_point1 /= num_points_f;
	friction_point2 /= num_points_f;
	for (uint c = 0; c < num_points; ++c)
	{
		Contact &contact = contact_constraints[c];
		Vec3 delta = inManifold.mRelativeContactPointsOn1[c] - friction_point1;
		contact.mDistanceToFrictionCenter = (delta - delta.Dot(inManifold.mWorldSpaceNormal) * inManifold.mWorldSpaceNormal).Length();
	}
	outResult.mFrictionPoint = 0.5f * (friction_point1 + friction_point2);

	// Initialize friction constraints
	Vec3 friction_r1 = friction_point1 - com1;
	Vec3 friction_r2 = friction_point2 - com2;
	float friction1_effective_mass = 0.0f;
	float friction2_effective_mass = 0.0f;
	float surface_velocity1 = 0.0f;
	float surface_velocity2 = 0.0f;
	float angular_surface_velocity = 0.0f;
	float angular_friction_effective_mass = 0.0f;
	if (inContactSettings.mCombinedFriction > 0.0f)
	{
		// Get surface velocity relative to tangents
		Vec3 ws_surface_velocity = inContactSettings.mRelativeLinearSurfaceVelocity + inContactSettings.mRelativeAngularSurfaceVelocity.Cross(friction_r1);
		surface_velocity1 = tangent1.Dot(ws_surface_velocity);
		surface_velocity2 = tangent2.Dot(ws_surface_velocity);

		friction1_effective_mass = ContactPart::sGetEffectiveMass(&mass1, &mass2, friction_r1, friction_r2, tangent1);
		friction2_effective_mass = ContactPart::sGetEffectiveMass(&mass1, &mass2, friction_r1, friction_r2, tangent2);

		if (num_points > 1)
		{
			angular_surface_velocity = inContactSettings.mRelativeAngularSurfaceVelocity.Dot(inManifold.mWorldSpaceNormal);
			angular_friction_effective_mass = AngularFrictionPart::sGetEffectiveMass(&mass1, &mass2, inManifold.mWorldSpaceNormal);
		}
	}

	// If there's only 1 contact point, we only need 1 iteration
	int num_iterations = inContactSettings.mCombinedFriction <= 0.0f && num_points == 1? 1 : inNumIterations;

	// Solve iteratively
	float angular_friction_lambda = 0.0f;
	float friction1_lambda = 0.0f;
	float friction2_lambda = 0.0f;
	for (int iteration = 0; iteration < num_iterations; ++iteration)
	{
		// Solve friction constraints first
		if (inContactSettings.mCombinedFriction > 0.0f)
		{
			// Calculate max impulse that can be applied
			float max_linear_lambda = 0.0f, max_angular_lambda = 0.0f;
			for (uint c = 0; c < num_points; ++c)
			{
				const Contact &contact = contact_constraints[c];
				float lambda = contact.mNonPenetrationLambda;
				max_linear_lambda += lambda;
				max_angular_lambda += contact.mDistanceToFrictionCenter * lambda;
			}
			max_linear_lambda *= inContactSettings.mCombinedFriction;
			max_angular_lambda *= inContactSettings.mCombinedFriction;

			// Calculate impulse to stop motion in tangential direction
			float lambda1 = friction1_lambda + ContactPart::sGetImpulse(&velocity1, &velocity2, friction_r1, friction_r2, friction1_effective_mass, tangent1, surface_velocity1);
			float lambda2 = friction2_lambda + ContactPart::sGetImpulse(&velocity1, &velocity2, friction_r1, friction_r2, friction2_effective_mass, tangent2, surface_velocity2);

			// If the total lambda that we will apply is too large, scale it back
			float total_lambda_sq = Square(lambda1) + Square(lambda2);
			if (total_lambda_sq > Square(max_linear_lambda) + FLT_MIN) // ensure total_lambda_sq > FLT_MIN to avoid division by zero in MulRSqrtApproximate
			{
				float scale = MulRSqrtApproximate(max_linear_lambda, total_lambda_sq);
				lambda1 *= scale;
				lambda2 *= scale;
			}

			// Apply the friction impulse
			ContactPart::sApplyImpulse(&velocity1, &mass1, &velocity2, &mass2, friction_r1, friction_r2, lambda1 - friction1_lambda, tangent1);
			ContactPart::sApplyImpulse(&velocity1, &mass1, &velocity2, &mass2, friction_r1, friction_r2, lambda2 - friction2_lambda, tangent2);
			friction1_lambda = lambda1;
			friction2_lambda = lambda2;

			// Apply angular friction
			if (num_points > 1)
			{
				float lambda = angular_friction_lambda + angular_friction_effective_mass * (AngularFrictionPart::sGetMinusJV(&velocity1, &velocity2, inManifold.mWorldSpaceNormal) - angular_surface_velocity);
				lambda = Clamp(lambda, -max_angular_lambda, max_angular_lambda);
				AngularFrictionPart::sApplyImpulse(&velocity1, &mass1, &velocity2, &mass2, lambda - angular_friction_lambda, inManifold.mWorldSpaceNormal);
				angular_friction_lambda = lambda;
			}
		}

		// Solve contact constraints last
		for (uint c = 0; c < num_points; ++c)
		{
			Contact &contact = contact_constraints[c];

			float lambda = contact.mNonPenetrationLambda + ContactPart::sGetImpulse(&velocity1, &velocity2, contact.mR1, contact.mR2, contact.mEffectiveMass, inManifold.mWorldSpaceNormal, contact.mBias);
			lambda = max(lambda, 0.0f); // Contact constraints can only push and not pull
			ContactPart::sApplyImpulse(&velocity1, &mass1, &velocity2, &mass2, contact.mR1, contact.mR2, lambda - contact.mNonPenetrationLambda, inManifold.mWorldSpaceNormal);
			contact.mNonPenetrationLambda = lambda;
		}
	}

	// Store velocities
	outResult.mLinearVelocity1 = velocity1.mLinearVelocity;
	outResult.mAngularVelocity1 = velocity1.mAngularVelocity;
	outResult.mLinearVelocity2 = velocity2.mLinearVelocity;
	outResult.mAngularVelocity2 = velocity2.mAngularVelocity;

	// Store impulses
	outResult.mContactImpulse.resize(num_points);
	for (uint c = 0; c < num_points; ++c)
		outResult.mContactImpulse[c] = contact_constraints[c].mNonPenetrationLambda;
	outResult.mFrictionImpulse = friction1_lambda * tangent1 + friction2_lambda * tangent2;
	outResult.mAngularFrictionImpulse = angular_friction_lambda;
}

JPH_NAMESPACE_END
