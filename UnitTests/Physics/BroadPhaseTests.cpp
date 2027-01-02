// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseBruteForce.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseQuadTree.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/AABoxCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Body/BodyManager.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Geometry/OrientedBox.h>
#include <Jolt/Math/FindRoot.h>
#include <Jolt/Core/QuickSort.h>
#include "Layers.h"

TEST_SUITE("BroadPhaseTests")
{
	TEST_CASE("TestBroadPhaseOptimize")
	{
		BPLayerInterfaceImpl broad_phase_layer_interface;

		// Create body manager
		BodyManager body_manager;
		body_manager.Init(1, 0, broad_phase_layer_interface);

		// Create quad tree
		BroadPhaseQuadTree broadphase;
		broadphase.Init(&body_manager, broad_phase_layer_interface);

		// Create a box
		BodyCreationSettings settings(new BoxShape(Vec3::sOne()), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING);
		Body &body = *body_manager.AllocateBody(settings);
		body_manager.AddBody(&body);

		// Add it to the broadphase
		BodyID id = body.GetID();
		BroadPhase::AddState add_state = broadphase.AddBodiesPrepare(&id, 1);
		broadphase.AddBodiesFinalize(&id, 1, add_state);

		// Test that we hit the box at its current location and not where we're going to move it to
		AllHitCollisionCollector<RayCastBodyCollector> collector;
		broadphase.CastRay({ RVec3(0, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.size() == 1);
		CHECK(collector.mHits[0].mBodyID == id);
		CHECK_APPROX_EQUAL(collector.mHits[0].mFraction, 0.5f);
		collector.Reset();
		broadphase.CastRay({ RVec3(2, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());
		broadphase.CastRay({ RVec3(4, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());

		// Move the body
		body.SetPositionAndRotationInternal(RVec3(2, 0, 0), Quat::sIdentity());
		broadphase.NotifyBodiesAABBChanged(&id, 1, true);

		// Test that we hit the box at its previous and current location
		broadphase.CastRay({ RVec3(0, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.size() == 1);
		CHECK(collector.mHits[0].mBodyID == id);
		CHECK_APPROX_EQUAL(collector.mHits[0].mFraction, 0.5f);
		collector.Reset();
		broadphase.CastRay({ RVec3(2, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.size() == 1);
		CHECK(collector.mHits[0].mBodyID == id);
		CHECK_APPROX_EQUAL(collector.mHits[0].mFraction, 0.5f);
		collector.Reset();
		broadphase.CastRay({ RVec3(4, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());

		// Optimize the broadphase
		broadphase.Optimize();

		// Test that we hit the box only at the new location
		broadphase.CastRay({ RVec3(0, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());
		broadphase.CastRay({ RVec3(2, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.size() == 1);
		CHECK(collector.mHits[0].mBodyID == id);
		CHECK_APPROX_EQUAL(collector.mHits[0].mFraction, 0.5f);
		collector.Reset();
		broadphase.CastRay({ RVec3(4, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());

		// Move the body again (so that for the next optimize we'll have to discard a tree)
		body.SetPositionAndRotationInternal(RVec3(4, 0, 0), Quat::sIdentity());
		broadphase.NotifyBodiesAABBChanged(&id, 1, true);

		// Test that we hit the box at its previous and current location
		broadphase.CastRay({ RVec3(0, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());
		broadphase.CastRay({ RVec3(2, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.size() == 1);
		CHECK(collector.mHits[0].mBodyID == id);
		CHECK_APPROX_EQUAL(collector.mHits[0].mFraction, 0.5f);
		collector.Reset();
		broadphase.CastRay({ RVec3(4, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.size() == 1);
		CHECK(collector.mHits[0].mBodyID == id);
		CHECK_APPROX_EQUAL(collector.mHits[0].mFraction, 0.5f);
		collector.Reset();

		// Optimize the broadphase (this will internally have to discard a tree)
		broadphase.Optimize();

		// Test that we hit the box only at the new location
		broadphase.CastRay({ RVec3(0, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());
		broadphase.CastRay({ RVec3(2, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());
		broadphase.CastRay({ RVec3(4, 2, 0), Vec3(0, -2, 0) }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.size() == 1);
		CHECK(collector.mHits[0].mBodyID == id);
		CHECK_APPROX_EQUAL(collector.mHits[0].mFraction, 0.5f);
		collector.Reset();
	}

#ifdef JPH_DOUBLE_PRECISION
	static constexpr float cLargeCoordinatesRadius = 0.05f;

	using LargeCoordinatesTest = function<void(const BroadPhase &inBroadPhase, RVec3Arg inCenter, UnitTestRandom &ioRandom)>;

	/// Repeatedly places a small sphere (radius cLargeCoordinatesRadius) at a random location far from the origin and calls inTest
	static void sTestLargeCoordinates(BroadPhase &ioBroadPhase, const LargeCoordinatesTest &inTest)
	{
		BPLayerInterfaceImpl broad_phase_layer_interface;

		BodyManager body_manager;
		body_manager.Init(1, 0, broad_phase_layer_interface);
		ioBroadPhase.Init(&body_manager, broad_phase_layer_interface);

		// Create a small sphere
		BodyCreationSettings settings(new SphereShape(cLargeCoordinatesRadius), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING);
		Body &body = *body_manager.AllocateBody(settings);
		body_manager.AddBody(&body);
		BodyID id = body.GetID();
		BroadPhase::AddState add_state = ioBroadPhase.AddBodiesPrepare(&id, 1);
		ioBroadPhase.AddBodiesFinalize(&id, 1, add_state);

		UnitTestRandom random;
		for (int i = 0; i < 2000; ++i)
		{
			// Move the sphere to a random location at earth radius, float spacing is up to 0.5 m here
			RVec3 center = 6378137.0 * RVec3(Vec3::sRandom(random)) + RVec3(Vec3::sRandom(random));
			body.SetPositionAndRotationInternal(center, Quat::sIdentity());
			ioBroadPhase.NotifyBodiesAABBChanged(&id, 1, true);

			// Ensure that the bounds in the tree fit tightly around the body
			ioBroadPhase.Optimize();

			inTest(ioBroadPhase, center, random);
		}
	}

	/// Run test for all broad phase implementations
	static void sTestLargeCoordinates(const LargeCoordinatesTest &inTest)
	{
		BroadPhaseQuadTree quad_tree;
		sTestLargeCoordinates(quad_tree, inTest);

		BroadPhaseBruteForce brute_force;
		sTestLargeCoordinates(brute_force, inTest);
	}

	/// Get a random point in a sphere, stays away from the surface to avoid hits that depend on rounding
	static RVec3 sRandomPointInSphere(RVec3Arg inCenter, float inRadius, UnitTestRandom &ioRandom)
	{
		uniform_real_distribution<float> fraction(0.0f, 0.9f);
		return inCenter + fraction(ioRandom) * inRadius * Vec3::sRandom(ioRandom);
	}

	/// Create a random ray that hits a sphere, returns the fraction where the ray enters the sphere calculated in double precision
	static double sRandomRayThroughSphere(RVec3Arg inCenter, float inRadius, UnitTestRandom &ioRandom, RRayCast &outRay)
	{
		uniform_real_distribution<float> zero_to_one(0.0f, 1.0f);
		Vec3 direction = (0.5f + 9.5f * zero_to_one(ioRandom)) * Vec3::sRandom(ioRandom);
		outRay = RRayCast(sRandomPointInSphere(inCenter, inRadius, ioRandom) - zero_to_one(ioRandom) * direction, direction);

		DVec3 center_to_origin = outRay.mOrigin - inCenter;
		DVec3 d(direction);
		double fraction1, fraction2;
		CHECK(FindRoot(d.Dot(d), 2.0 * center_to_origin.Dot(d), center_to_origin.Dot(center_to_origin) - Square(double(inRadius)), fraction1, fraction2) == 2);
		return max(0.0, min(fraction1, fraction2)); // 0 if the ray starts inside the sphere
	}

	TEST_CASE("TestCastRayLargeCoordinates")
	{
		int num_misses = 0, num_too_far = 0;
		sTestLargeCoordinates([&num_misses, &num_too_far](const BroadPhase &inBroadPhase, RVec3Arg inCenter, UnitTestRandom &ioRandom) {
			RRayCast ray;
			double fraction = sRandomRayThroughSphere(inCenter, cLargeCoordinatesRadius, ioRandom, ray);

			AllHitCollisionCollector<RayCastBodyCollector> collector;
			inBroadPhase.CastRay(ray, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
			if (collector.mHits.empty())
				++num_misses;
			else if (collector.mHits[0].mFraction > fraction + 1.0e-6)
				++num_too_far;
		});
		CHECK(num_misses == 0);
		CHECK(num_too_far == 0);
	}

	TEST_CASE("TestCastAABoxLargeCoordinates")
	{
		constexpr float cCastRadius = 0.07f;
		SphereShape cast_shape(cCastRadius);
		cast_shape.SetEmbedded();

		int num_misses = 0, num_too_far = 0;
		sTestLargeCoordinates([&](const BroadPhase &inBroadPhase, RVec3Arg inCenter, UnitTestRandom &ioRandom) {
			// Casting a sphere against a sphere is the same as casting a ray against a sphere with the combined radius
			RRayCast ray;
			double fraction = sRandomRayThroughSphere(inCenter, cLargeCoordinatesRadius + cCastRadius, ioRandom, ray);
			AABox box = cast_shape.GetWorldSpaceBounds(RMat44::sTranslation(ray.mOrigin), Vec3::sOne());

			AllHitCollisionCollector<CastShapeBodyCollector> collector;
			inBroadPhase.CastAABox({ box, ray.mDirection }, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
			if (collector.mHits.empty())
				++num_misses;
			else if (collector.mHits[0].mFraction > fraction + 1.0e-6)
				++num_too_far;
		});
		CHECK(num_misses == 0);
		CHECK(num_too_far == 0);
	}

	TEST_CASE("TestCollideSphereLargeCoordinates")
	{
		int num_misses = 0;
		sTestLargeCoordinates([&num_misses](const BroadPhase &inBroadPhase, RVec3Arg inCenter, UnitTestRandom &ioRandom) {
			// Use various radii, whether rounding causes a miss depends on the size of the sphere relative to the float spacing
			float radius = uniform_real_distribution<float>(0.05f, 1.0f)(ioRandom);
			RVec3 position = sRandomPointInSphere(inCenter, cLargeCoordinatesRadius + radius, ioRandom);

			AllHitCollisionCollector<CollideShapeBodyCollector> collector;
			inBroadPhase.CollideSphere(position, radius, collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
			if (collector.mHits.empty())
				++num_misses;
		});
		CHECK(num_misses == 0);
	}

	TEST_CASE("TestCollidePointLargeCoordinates")
	{
		int num_misses = 0;
		sTestLargeCoordinates([&num_misses](const BroadPhase &inBroadPhase, RVec3Arg inCenter, UnitTestRandom &ioRandom) {
			AllHitCollisionCollector<CollideShapeBodyCollector> collector;
			inBroadPhase.CollidePoint(sRandomPointInSphere(inCenter, cLargeCoordinatesRadius, ioRandom), collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
			if (collector.mHits.empty())
				++num_misses;
		});
		CHECK(num_misses == 0);
	}

	TEST_CASE("TestCollideOrientedBoxLargeCoordinates")
	{
		int num_misses = 0;
		sTestLargeCoordinates([&num_misses](const BroadPhase &inBroadPhase, RVec3Arg inCenter, UnitTestRandom &ioRandom) {
			// OrientedBox is single precision, so pick a single precision position close to the sphere and size the box so that the center of the sphere is just inside it
			Vec3 position(inCenter);
			Quat rotation = Quat::sRandom(ioRandom);
			Vec3 half_extents = (rotation.Conjugated() * Vec3(inCenter - RVec3(position))).Abs() + Vec3::sReplicate(0.01f);

			AllHitCollisionCollector<CollideShapeBodyCollector> collector;
			inBroadPhase.CollideOrientedBox(OrientedBox(Mat44::sRotationTranslation(rotation, position), half_extents), collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
			if (collector.mHits.empty())
				++num_misses;
		});
		CHECK(num_misses == 0);
	}
#endif // JPH_DOUBLE_PRECISION

	TEST_CASE("TestOptimizeDeepQuadTree")
	{
		constexpr int cNumGroups = 24;
		constexpr int cNumBodies = 3 * cNumGroups;

		BPLayerInterfaceImpl broad_phase_layer_interface;
		BodyManager body_manager;
		body_manager.Init(cNumBodies, 0, broad_phase_layer_interface);
		BroadPhaseQuadTree broadphase;
		broadphase.Init(&body_manager, broad_phase_layer_interface);

		// Successively smaller groups of boxes along the three axes produce a deep tree.
		BodyIDVector body_ids;
		RefConst<Shape> shape = new BoxShape(Vec3::sReplicate(0.5f));
		float distance = 1.0e6f;
		for (int i = 0; i < cNumGroups; ++i)
		{
			for (uint axis = 0; axis < 3; ++axis)
			{
				RVec3 position = RVec3::sZero();
				position.SetComponent(axis, distance);
				Body &body = *body_manager.AllocateBody(BodyCreationSettings(shape, position, Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING));
				body_manager.AddBody(&body);
				body_ids.push_back(body.GetID());
			}
			distance /= 2.1f;
		}

		// Add the bodies one by one so that the deep tree is built by Optimize
		for (BodyID id : body_ids)
		{
			BroadPhase::AddState add_state = broadphase.AddBodiesPrepare(&id, 1);
			broadphase.AddBodiesFinalize(&id, 1, add_state);
		}

		broadphase.Optimize();

		// Every body should still be reachable exactly once after the rebuild.
		AllHitCollisionCollector<CollideShapeBodyCollector> collector;
		broadphase.CollideAABox(AABox::sBiggest(), collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		QuickSort(collector.mHits.begin(), collector.mHits.end());
		QuickSort(body_ids.begin(), body_ids.end());
		CHECK(collector.mHits == body_ids);

		broadphase.RemoveBodies(body_ids.data(), cNumBodies);
	}

	TEST_CASE("TestAddBodiesAbortDeepQuadTree")
	{
		constexpr int cNumGroups = 50;
		constexpr int cNumBodies = 3 * cNumGroups;

		BPLayerInterfaceImpl broad_phase_layer_interface;
		BodyManager body_manager;
		body_manager.Init(cNumBodies, 0, broad_phase_layer_interface);
		BroadPhaseQuadTree broadphase;
		broadphase.Init(&body_manager, broad_phase_layer_interface);

		// Same as above, but on the negative axes so that the group with the most bodies is the last child of every node.
		// This means that the siblings on every level stay on the stack while aborting.
		BodyIDVector body_ids;
		RefConst<Shape> shape = new BoxShape(Vec3::sReplicate(0.5f));
		float distance = 1.0e10f;
		for (int i = 0; i < cNumGroups; ++i)
		{
			for (uint axis = 0; axis < 3; ++axis)
			{
				RVec3 position = RVec3::sZero();
				position.SetComponent(axis, -distance);
				Body &body = *body_manager.AllocateBody(BodyCreationSettings(shape, position, Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING));
				body_manager.AddBody(&body);
				body_ids.push_back(body.GetID());
			}
			distance /= 2.1f;
		}

		// Note that AddBodiesPrepare can shuffle body_ids
		BroadPhase::AddState add_state = broadphase.AddBodiesPrepare(body_ids.data(), cNumBodies);
		broadphase.AddBodiesAbort(body_ids.data(), cNumBodies, add_state);

		// No bodies should have been added
		AllHitCollisionCollector<CollideShapeBodyCollector> collector;
		broadphase.CollideAABox(AABox::sBiggest(), collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.empty());
		for (const BodyID &id : body_ids)
			CHECK(!body_manager.GetBody(id).IsInBroadPhase());

		// It should be possible to add the bodies after aborting.
		// Note that we don't query the deep tree as that triggers a performance warning that is only reported once and that TestAddSingleBodies checks for.
		add_state = broadphase.AddBodiesPrepare(body_ids.data(), cNumBodies);
		broadphase.AddBodiesFinalize(body_ids.data(), cNumBodies, add_state);
		for (const BodyID &id : body_ids)
			CHECK(body_manager.GetBody(id).IsInBroadPhase());

		broadphase.RemoveBodies(body_ids.data(), cNumBodies);
	}

	// Test that adding / removing batches of bodies doesn't leak nodes when the broadphase is empty every time it is updated
	TEST_CASE("TestAddRemoveBatchesEmptyTree")
	{
		constexpr int cNumBodies = 16;

		BPLayerInterfaceImpl broad_phase_layer_interface;
		BodyManager body_manager;
		body_manager.Init(cNumBodies, 0, broad_phase_layer_interface);
		BroadPhaseQuadTree broadphase;
		broadphase.Init(&body_manager, broad_phase_layer_interface);

		// Create bodies
		BodyIDVector body_ids;
		RefConst<Shape> shape = new BoxShape(Vec3::sOne());
		for (int i = 0; i < cNumBodies; ++i)
		{
			Body &body = *body_manager.AllocateBody(BodyCreationSettings(shape, RVec3(4.0f * float(i), 0, 0), Quat::sIdentity(), EMotionType::Static, Layers::NON_MOVING));
			body_manager.AddBody(&body);
			body_ids.push_back(body.GetID());
		}

		// Note that we abort when we run out of nodes
		for (int i = 0; i < 1000; ++i)
		{
			// Add and remove a batch
			BroadPhase::AddState add_state = broadphase.AddBodiesPrepare(body_ids.data(), cNumBodies);
			broadphase.AddBodiesFinalize(body_ids.data(), cNumBodies, add_state);
			broadphase.RemoveBodies(body_ids.data(), cNumBodies);

			// Update in the same way as PhysicsSystem::Update does
			broadphase.FrameSync();
			broadphase.LockModifications();
			BroadPhase::UpdateState update_state = broadphase.UpdatePrepare();
			broadphase.UpdateFinalize(update_state);
			broadphase.UnlockModifications();
		}

		// Tree should still work
		BroadPhase::AddState add_state = broadphase.AddBodiesPrepare(body_ids.data(), cNumBodies);
		broadphase.AddBodiesFinalize(body_ids.data(), cNumBodies, add_state);
		AllHitCollisionCollector<CollideShapeBodyCollector> collector;
		broadphase.CollideAABox(AABox(Vec3::sReplicate(-1000.0f), Vec3::sReplicate(1000.0f)), collector, BroadPhaseLayerFilter(), ObjectLayerFilter());
		CHECK(collector.mHits.size() == cNumBodies);
		broadphase.RemoveBodies(body_ids.data(), cNumBodies);
	}
}
