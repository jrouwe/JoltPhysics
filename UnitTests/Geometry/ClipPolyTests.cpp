// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Geometry/ClipPoly.h>

TEST_SUITE("ClipPolyTests")
{
	using Polygon = StaticArray<Vec3, 32>;

	// Square of 2 x 2 in the XZ plane at Y = 0
	static Polygon sGetSquare()
	{
		Polygon square;
		square.push_back(Vec3(-1, 0, -1));
		square.push_back(Vec3(1, 0, -1));
		square.push_back(Vec3(1, 0, 1));
		square.push_back(Vec3(-1, 0, 1));
		return square;
	}

	// Check that the clipped result consists of 2 points: inPoint1 and inPoint2 (in any order)
	static void sCheckPoints(const Polygon &inClipped, Vec3Arg inPoint1, Vec3Arg inPoint2)
	{
		CHECK(inClipped.size() == 2);
		if (inClipped.size() != 2)
			return;
		CHECK(((inClipped[0].IsClose(inPoint1) && inClipped[1].IsClose(inPoint2)) || (inClipped[0].IsClose(inPoint2) && inClipped[1].IsClose(inPoint1))));
	}

	TEST_CASE("TestClipPolyVsEdge")
	{
		// Horizontal edge above the square, projected along -Y. The square is cut along the X axis and the result is clamped to the edge.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-0.5f, 0.5f, 0), Vec3(0.5f, 0.5f, 0), Vec3(0, -2, 0), clipped);
		sCheckPoints(clipped, Vec3(-0.5f, 0, 0), Vec3(0.5f, 0, 0));
	}

	TEST_CASE("TestClipPolyVsEdgeStickOutMinusX")
	{
		// Horizontal edge above the square, sticking out in -X, projected along -Y. The square is cut along the X axis and the result is clamped to the edge.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-1.5f, 0.5f, 0), Vec3(0.5f, 0.5f, 0), Vec3(0, -2, 0), clipped);
		sCheckPoints(clipped, Vec3(-1, 0, 0), Vec3(0.5f, 0, 0));
	}

	TEST_CASE("TestClipPolyVsEdgeStickOutPlusX")
	{
		// Horizontal edge above the square, sticking out in +X, projected along -Y. The square is cut along the X axis and the result is clamped to the edge.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-0.5f, 0.5f, 0), Vec3(1.5f, 0.5f, 0), Vec3(0, -2, 0), clipped);
		sCheckPoints(clipped, Vec3(-0.5f, 0, 0), Vec3(1, 0, 0));
	}

	TEST_CASE("TestClipPolyVsEdgeStickOutBothSides")
	{
		// Horizontal edge above the square, sticking out on both sides, projected along -Y. The result is the cut through the square, no clamping takes place.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-1.5f, 0.5f, 0), Vec3(1.5f, 0.5f, 0), Vec3(0, -2, 0), clipped);
		sCheckPoints(clipped, Vec3(-1, 0, 0), Vec3(1, 0, 0));
	}

	TEST_CASE("TestClipPolyVsEdgeNotOverlapping")
	{
		// Horizontal edge not overlapping the square, projected along -Y. The square is cut along the X axis, but the cut doesn't overlap with the edge.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-2.5f, 0.5f, 0), Vec3(-1.5f, 0.5f, 0), Vec3(0, -2, 0), clipped);
		CHECK(clipped.empty());

		ClipPolyVsEdge(sGetSquare(), Vec3(2.5f, 0.5f, 0), Vec3(1.5f, 0.5f, 0), Vec3(0, -2, 0), clipped);
		CHECK(clipped.empty());
	}

	TEST_CASE("TestClipPolyVsEdgeMissingPolygon")
	{
		// Horizontal edge next to the square, projected along -Y. The plane through the edge and the projection direction doesn't intersect the square.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-0.5f, 0.5f, 2), Vec3(0.5f, 0.5f, 2), Vec3(0, -2, 0), clipped);
		CHECK(clipped.empty());
	}

	TEST_CASE("TestClipPolyVsEdgeTouching")
	{
		// Horizontal edge that touches the square from the outside, projected along -Y. This should return no point (this decision was made because otherwise it would return a line segment of 2 coinciding points)
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-2, 0.5f, 0), Vec3(-1, 0.5f, 0), Vec3(0, -2, 0), clipped);
		CHECK(clipped.empty());

		clipped.clear();
		ClipPolyVsEdge(sGetSquare(), Vec3(2, 0.5f, 0), Vec3(1, 0.5f, 0), Vec3(0, -2, 0), clipped);
		CHECK(clipped.empty());

		// Horizontal edge inside the square that ends exactly on its boundary
		clipped.clear();
		ClipPolyVsEdge(sGetSquare(), Vec3(-1, 0.5f, 0), Vec3(0, 0.5f, 0), Vec3(0, -2, 0), clipped);
		sCheckPoints(clipped, Vec3(-1, 0, 0), Vec3(0, 0, 0));
	}

	TEST_CASE("TestClipPolyVsEdgeObliqueProjection")
	{
		// Horizontal edge above the square, projected along a direction that is not parallel to the polygon normal.
		// Projecting the edge along the projection direction moves it by 0.25 in X.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-0.5f, 0.5f, 0), Vec3(0.5f, 0.5f, 0), Vec3(1, -2, 0), clipped);
		sCheckPoints(clipped, Vec3(-0.25f, 0, 0), Vec3(0.75f, 0, 0));

		// Same, but now the projected edge sticks out of the square in +X
		clipped.clear();
		ClipPolyVsEdge(sGetSquare(), Vec3(0, 0.5f, 0), Vec3(1.5f, 0.5f, 0), Vec3(1, -2, 0), clipped);
		sCheckPoints(clipped, Vec3(0.25f, 0, 0), Vec3(1, 0, 0));
	}

	TEST_CASE("TestClipPolyVsEdgeObliqueProjectionSideways")
	{
		// Horizontal edge above the square, projected along a direction that is tilted perpendicular to the edge.
		// The edge, the projection direction and the polygon normal are not coplanar, projecting the edge along the projection direction moves it by 0.25 in Z.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(-0.5f, 0.5f, 0), Vec3(0.5f, 0.5f, 0), Vec3(0, -2, 1), clipped);
		sCheckPoints(clipped, Vec3(-0.5f, 0, 0.25f), Vec3(0.5f, 0, 0.25f));

		// Same, but now the projected edge sticks out of the square in +X so that one of the points is not clamped to the edge
		clipped.clear();
		ClipPolyVsEdge(sGetSquare(), Vec3(0, 0.5f, 0), Vec3(1.5f, 0.5f, 0), Vec3(0, -2, 1), clipped);
		sCheckPoints(clipped, Vec3(0, 0, 0.25f), Vec3(1, 0, 0.25f));
	}

	TEST_CASE("TestClipPolyVsEdgeParallelToProjectionDirection")
	{
		// Edge that is (nearly) parallel to the projection direction projects onto a single point, the clipping plane is not defined in this case.
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(1.0e-7f, 0.5f, -1.0e-7f), Vec3(1.0e-7f, 1.0f, -1.0e-7f), Vec3(2.0e-11f, -2, -2.0e-11f), clipped);
		CHECK(clipped.empty());

		// Exactly parallel
		ClipPolyVsEdge(sGetSquare(), Vec3(0, 0.5f, 0), Vec3(0, 1.0f, 0), Vec3(0, -2, 0), clipped);
		CHECK(clipped.empty());
	}

	TEST_CASE("TestClipPolyVsEdgeParallelToProjectionDirectionTiltedPolygon")
	{
		// Edge that is nearly parallel to the projection direction and that pierces the polygon, but this time the polygon is tilted with respect to the projection direction.
		// The projection of the edge along the projection direction is a tiny segment around (0.25, 0, 0), so all returned points should be close to that.
		// The plane through the edge and the projection direction is determined by the small deviation of the edge in Z, so it cuts the square along the Z axis at X = 0.25.
		Vec3 projection_direction(1, -2, 0);
		Vec3 edge_vertex1(0, 0.5f, 0);
		Vec3 edge_vertex2 = edge_vertex1 + 0.5f * projection_direction + Vec3(0, 0, 1.0e-5f);
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), edge_vertex1, edge_vertex2, projection_direction, clipped);
		for (Vec3 v : clipped)
			CHECK(v.IsClose(Vec3(0.25f, 0, 0), Square(1.0e-3f)));
	}

	TEST_CASE("TestClipPolyVsEdgePerpendicularToPolygon")
	{
		// Edge that is perpendicular to the polygon, but not parallel to the projection direction.
		// Projected along the projection direction, the edge runs from (0.25, 0, 0) to (0.5, 0, 0).
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(0, 0.5f, 0), Vec3(0, 1.0f, 0), Vec3(1, -2, 0), clipped);
		sCheckPoints(clipped, Vec3(0.25f, 0, 0), Vec3(0.5f, 0, 0));
	}

	TEST_CASE("TestClipPolyVsEdgePolygonParallelToProjectionDirection")
	{
		// The square is (nearly) parallel to the projection direction, so the edge cannot be projected onto it.
		// The edge pierces the square, so the plane through the edge and the projection direction does cut the square (along the X axis).
		Polygon clipped;
		ClipPolyVsEdge(sGetSquare(), Vec3(0, 0.5f, 0), Vec3(0, -0.5f, 0), Vec3(2, 2.0e-7f, 0), clipped);
		CHECK(clipped.empty());

		// Exactly parallel
		ClipPolyVsEdge(sGetSquare(), Vec3(0, 0.5f, 0), Vec3(0, -0.5f, 0), Vec3(2, 0, 0), clipped);
		CHECK(clipped.empty());
	}
}
