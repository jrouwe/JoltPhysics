// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Geometry/Indexify.h>

TEST_SUITE("IndexifyTests")
{
	TEST_CASE("TestIndexifyWeldDistance")
	{
		constexpr float cWeldDistance = 0.1f;
		constexpr uint cNumPoints = 2000;
		constexpr uint cNumCopies = 6;

		UnitTestRandom random;
		uniform_real_distribution<float> position(0.0f, 20.0f);

		// Create random points that are far enough apart so that they will never be welded
		Array<Vec3> points;
		while (points.size() < cNumPoints)
		{
			Vec3 p(position(random), position(random), position(random));
			bool too_close = false;
			for (Vec3 q : points)
				if ((p - q).LengthSq() < Square(3.0f * cWeldDistance))
				{
					too_close = true;
					break;
				}
			if (!too_close)
				points.push_back(p);
		}

		// Create triangles where every point is used multiple times.
		// Each time it is used it is at a slightly different position, but the copies are never further than the weld distance apart.
		Array<uint> indices;
		for (uint c = 0; c < cNumCopies; ++c)
		{
			Array<uint> permutation;
			for (uint i = 0; i < cNumPoints; ++i)
				permutation.push_back(i);
			std::shuffle(permutation.begin(), permutation.end(), random);
			indices.insert(indices.end(), permutation.begin(), permutation.end());
		}
		uniform_real_distribution<float> offset(0.0f, 0.49f * cWeldDistance);
		TriangleList triangles;
		for (uint i = 0; i + 2 < (uint)indices.size(); i += 3)
			if (indices[i] != indices[i + 1] && indices[i] != indices[i + 2] && indices[i + 1] != indices[i + 2])
			{
				Vec3 v[3];
				for (uint j = 0; j < 3; ++j)
					v[j] = points[indices[i + j]] + offset(random) * Vec3::sRandom(random);
				triangles.push_back(Triangle(v[0], v[1], v[2]));
			}

		VertexList vertices;
		IndexedTriangleList indexed_triangles;
		Indexify(triangles, vertices, indexed_triangles, cWeldDistance);

		// All copies should have been welded together
		CHECK(vertices.size() == cNumPoints);
		CHECK(indexed_triangles.size() == triangles.size());

		// Check that the triangles are still the same
		for (size_t t = 0; t < indexed_triangles.size(); ++t)
			for (uint j = 0; j < 3; ++j)
				CHECK_APPROX_EQUAL(Vec3(vertices[indexed_triangles[t].mIdx[j]]), Vec3(triangles[t].mV[j]), cWeldDistance);
	}
}
