// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Math/SymMat33.h>

TEST_SUITE("SymMat33Tests")
{
	// Symmetric matrix with a different value for each unique element: a = 1, b = 2, c = 3, d = 4, e = 5, f = 6
	static Mat44 sCreateMat44()
	{
		return Mat44(Vec4(1, 4, 5, 0), Vec4(4, 2, 6, 0), Vec4(5, 6, 3, 0), Vec4(0, 0, 0, 1));
	}

	TEST_CASE("TestSymMat33Zero")
	{
		SymMat33 zero = SymMat33::sZero();
		CHECK(Mat44(zero) == Mat44(Vec4::sZero(), Vec4::sZero(), Vec4::sZero(), Vec4(0, 0, 0, 1)));
		CHECK(zero * Vec3(1, 2, 3) == Vec3::sZero());
	}

	TEST_CASE("TestSymMat33Identity")
	{
		SymMat33 identity = SymMat33::sIdentity();
		CHECK(Mat44(identity) == Mat44::sIdentity());
		CHECK(identity * Vec3(1, 2, 3) == Vec3(1, 2, 3));
	}

	TEST_CASE("TestSymMat33Equals")
	{
		SymMat33 a(1, 2, 3, 4, 5, 6);
		SymMat33 b(1, 2, 3, 4, 5, 7);
		CHECK(a != b);
		SymMat33 c(1, 2, 3, 4, 5, 6);
		CHECK(a == c);
	}

	TEST_CASE("TestSymMat33Construct")
	{
		// Construct from elements, diagonal first
		CHECK(Mat44(SymMat33(1, 2, 3, 4, 5, 6)) == sCreateMat44());

		// Construct from Mat44
		CHECK(Mat44(SymMat33(sCreateMat44())) == sCreateMat44());
	}

	TEST_CASE("TestSymMat33ConstructIgnoresTranslation")
	{
		// Only the upper left 3x3 part should be used
		Mat44 mat = sCreateMat44();
		mat.SetTranslation(Vec3(7, 8, 9));
		CHECK(Mat44(SymMat33(mat)) == sCreateMat44());
	}

	TEST_CASE("TestSymMat33Add")
	{
		CHECK(SymMat33(1, 2, 3, 4, 5, 6) + SymMat33(10, 20, 30, 40, 50, 60) == SymMat33(11, 22, 33, 44, 55, 66));

		SymMat33 mat(1, 2, 3, 4, 5, 6);
		SymMat33 &result = mat += SymMat33(10, 20, 30, 40, 50, 60);
		CHECK(&result == &mat);
		CHECK(mat == SymMat33(11, 22, 33, 44, 55, 66));
	}

	TEST_CASE("TestSymMat33MultiplyFloat")
	{
		SymMat33 mat(1, 2, 3, 4, 5, 6);
		SymMat33 result = mat * 4.0f;
		CHECK(result == SymMat33(4, 8, 12, 16, 20, 24));

		SymMat33 &result2 = mat *= 2.0f;
		CHECK(&result2 == &mat);
		CHECK(mat == SymMat33(2, 4, 6, 8, 10, 12));
	}

	TEST_CASE("TestSymMat33MultiplyVec3")
	{
		// Surround the matrix with other values to detect reading outside of the matrix
		SymMat33 matrices[] = { SymMat33(100, 200, 300, 400, 500, 600), SymMat33(1, 2, 3, 4, 5, 6), SymMat33(700, 800, 900, 1000, 1100, 1200) };
		const SymMat33 &mat = matrices[1];

		// The unit axes should return the columns of the matrix
		CHECK(mat * Vec3::sAxisX() == Vec3(1, 4, 5));
		CHECK(mat * Vec3::sAxisY() == Vec3(4, 2, 6));
		CHECK(mat * Vec3::sAxisZ() == Vec3(5, 6, 3));

		CHECK(mat * Vec3(1, 2, 3) == Vec3(24, 26, 26));
		CHECK(mat * Vec3(-1, 2, -3) == Vec3(-8, -18, -2));
	}

	TEST_CASE("TestSymMat33MultiplyVec3Random")
	{
		// Compare with Mat44 for random matrices
		UnitTestRandom random;
		uniform_real_distribution<float> element(-10.0f, 10.0f);
		for (int i = 0; i < 1000; ++i)
		{
			float a = element(random), b = element(random), c = element(random), d = element(random), e = element(random), f = element(random);
			Mat44 mat44(Vec4(a, d, e, 0), Vec4(d, b, f, 0), Vec4(e, f, c, 0), Vec4(0, 0, 0, 1));

			float x = element(random), y = element(random), z = element(random);
			Vec3 v(x, y, z);

			Vec3 expected = mat44.Multiply3x3(v);
			CHECK_APPROX_EQUAL(SymMat33(a, b, c, d, e, f) * v, expected, 1.0e-3f);
			CHECK_APPROX_EQUAL(SymMat33(mat44) * v, expected, 1.0e-3f);
		}
	}

	TEST_CASE("TestSymMat33SetInversed")
	{
		SymMat33 mat(1, 2, 3, 4, 5, 6);
		SymMat33 inv = SymMat33::sZero();
		CHECK(inv.SetInversed(mat));
		CHECK_APPROX_EQUAL(Mat44(mat) * Mat44(inv), Mat44::sIdentity(), 1.0e-5f);

		// Invert in place
		SymMat33 self_inversed = mat;
		CHECK(self_inversed.SetInversed(self_inversed));
		CHECK(self_inversed == inv);

		// Singular matrix, should leave the result untouched
		SymMat33 singular(0, 1, 2, 0, 0, 1);
		CHECK(!inv.SetInversed(singular));
		CHECK(inv == self_inversed);
	}

	TEST_CASE("TestSymMat33SetInversedRandom")
	{
		UnitTestRandom random;
		uniform_real_distribution<float> diagonal(5.0f, 10.0f);
		uniform_real_distribution<float> off_diagonal(-2.0f, 2.0f);
		for (int i = 0; i < 1000; ++i)
		{
			// Diagonally dominant so that the matrix is well conditioned
			float a = diagonal(random), b = diagonal(random), c = diagonal(random);
			float d = off_diagonal(random), e = off_diagonal(random), f = off_diagonal(random);
			SymMat33 mat(a, b, c, d, e, f);

			// Surround the result with other values to detect writing outside of the matrix
			SymMat33 guard(1, 2, 3, 4, 5, 6);
			SymMat33 results[] = { guard, SymMat33::sZero(), guard };
			CHECK(results[1].SetInversed(mat));
			CHECK(results[0] == guard);
			CHECK(results[2] == guard);
			CHECK_APPROX_EQUAL(Mat44(mat) * Mat44(results[1]), Mat44::sIdentity(), 1.0e-5f);
		}
	}
}
