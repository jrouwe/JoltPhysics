// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Math/Matrix.h>
#include <Jolt/Math/GaussianElimination.h>

TEST_SUITE("GaussianEliminationTests")
{
	// Calculate the residual |A * X - B| relative to the magnitude of the terms involved
	template <uint N, uint M>
	static float sRelativeResidual(const Matrix<N, N> &inA, const Matrix<N, M> &inX, const Matrix<N, M> &inB)
	{
		float max_residual = 0.0f, max_term = 0.0f;
		for (uint r = 0; r < N; ++r)
			for (uint c = 0; c < M; ++c)
			{
				float sum = 0.0f, abs_sum = abs(inB(r, c));
				for (uint k = 0; k < N; ++k)
				{
					sum += inA(r, k) * inX(k, c);
					abs_sum += abs(inA(r, k) * inX(k, c));
				}
				max_residual = max(max_residual, abs(sum - inB(r, c)));
				max_term = max(max_term, abs_sum);
			}
		return max_term > 0.0f? max_residual / max_term : max_residual;
	}

	// Solve random systems and check that the solution satisfies the equation
	template <uint N, uint M>
	static void sTestRandom(UnitTestRandom &ioRandom)
	{
		uniform_real_distribution<float> value(-10.0f, 10.0f);

		for (int iteration = 0; iteration < 100; ++iteration)
		{
			Matrix<N, N> a;
			Matrix<N, M> b;
			for (uint r = 0; r < N; ++r)
			{
				for (uint c = 0; c < N; ++c)
					a(r, c) = value(ioRandom);
				for (uint c = 0; c < M; ++c)
					b(r, c) = value(ioRandom);
			}

			Matrix<N, N> a_copy = a;
			Matrix<N, M> x = b;
			CHECK(GaussianElimination(a_copy, x));
			CHECK(sRelativeResidual(a, x, b) < 1.0e-5f);
		}
	}

	TEST_CASE("TestGaussianEliminationRandom")
	{
		UnitTestRandom random(1234);
		sTestRandom<1, 1>(random);
		sTestRandom<2, 1>(random);
		sTestRandom<2, 3>(random);
		sTestRandom<3, 1>(random);
		sTestRandom<3, 5>(random);
		sTestRandom<4, 4>(random);
		sTestRandom<5, 1>(random);
		sTestRandom<6, 2>(random);
		sTestRandom<8, 8>(random);
	}

	TEST_CASE("TestGaussianEliminationPermutation")
	{
		// Matrix with zeros on the diagonal so that the solver must swap rows
		// All values are powers of 2 so the result should be exact
		Matrix<4, 4> a = Matrix<4, 4>::sZero();
		a(0, 2) = 2.0f;
		a(1, 0) = 4.0f;
		a(2, 3) = 0.5f;
		a(3, 1) = 8.0f;

		Matrix<4, 4> expected = Matrix<4, 4>::sZero();
		expected(2, 0) = 0.5f;
		expected(0, 1) = 0.25f;
		expected(3, 2) = 2.0f;
		expected(1, 3) = 0.125f;

		// Solve with identity on the right hand side to get the inverse
		Matrix<4, 4> a_copy = a;
		Matrix<4, 4> inverse = Matrix<4, 4>::sIdentity();
		CHECK(GaussianElimination(a_copy, inverse));
		CHECK(inverse == expected);

		// Also go through Matrix::SetInversed
		Matrix<4, 4> inverse2;
		CHECK(inverse2.SetInversed(a));
		CHECK(inverse2 == expected);
	}

	TEST_CASE("TestGaussianEliminationSmallDiagonal")
	{
		// Without pivoting the tiny element at (0, 0) would be used as pivot and the result would be inaccurate
		Matrix<2, 2> a;
		a(0, 0) = 1.0e-8f;	a(0, 1) = 1.0f;
		a(1, 0) = 1.0f;		a(1, 1) = 1.0f;
		Matrix<2, 1> b;
		b(0, 0) = 1.0f;
		b(1, 0) = 2.0f;

		// The exact solution is x = [1 / (1 - 1e-8), (1 - 2e-8) / (1 - 1e-8)] ~ [1, 1]
		Matrix<2, 2> a_copy = a;
		Matrix<2, 1> x = b;
		CHECK(GaussianElimination(a_copy, x));
		CHECK_APPROX_EQUAL(x(0, 0), 1.0f, 1.0e-6f);
		CHECK_APPROX_EQUAL(x(1, 0), 1.0f, 1.0e-6f);
	}

	TEST_CASE("TestGaussianEliminationHilbert")
	{
		// The 5x5 Hilbert matrix is ill conditioned but has an exact integer inverse
		// See: https://en.wikipedia.org/wiki/Hilbert_matrix
		Matrix<5, 5> a;
		for (uint r = 0; r < 5; ++r)
			for (uint c = 0; c < 5; ++c)
				a(r, c) = 1.0f / float(r + c + 1);

		const float expected[5][5] = {
			{ 25.0f, -300.0f, 1050.0f, -1400.0f, 630.0f },
			{ -300.0f, 4800.0f, -18900.0f, 26880.0f, -12600.0f },
			{ 1050.0f, -18900.0f, 79380.0f, -117600.0f, 56700.0f },
			{ -1400.0f, 26880.0f, -117600.0f, 179200.0f, -88200.0f },
			{ 630.0f, -12600.0f, 56700.0f, -88200.0f, 44100.0f }
		};

		Matrix<5, 5> a_copy = a;
		Matrix<5, 5> inverse = Matrix<5, 5>::sIdentity();
		CHECK(GaussianElimination(a_copy, inverse));
		for (uint r = 0; r < 5; ++r)
			for (uint c = 0; c < 5; ++c)
				CHECK(abs(inverse(r, c) - expected[r][c]) < 2.0e-3f * abs(expected[r][c]));
	}

	TEST_CASE("TestGaussianEliminationSingular")
	{
		// Zero matrix
		{
			Matrix<3, 3> a = Matrix<3, 3>::sZero();
			Matrix<3, 1> b = Matrix<3, 1>::sZero();
			CHECK(!GaussianElimination(a, b));
		}

		// Zero column
		{
			Matrix<3, 3> a = Matrix<3, 3>::sIdentity();
			a(1, 1) = 0.0f;
			Matrix<3, 3> b = Matrix<3, 3>::sIdentity();
			CHECK(!GaussianElimination(a, b));
		}

		// Zero row
		{
			Matrix<3, 3> a;
			a(0, 0) = 1.0f;		a(0, 1) = 2.0f;		a(0, 2) = 3.0f;
			a(1, 0) = 0.0f;		a(1, 1) = 0.0f;		a(1, 2) = 0.0f;
			a(2, 0) = 4.0f;		a(2, 1) = 5.0f;		a(2, 2) = 6.0f;
			Matrix<3, 3> b = Matrix<3, 3>::sIdentity();
			CHECK(!GaussianElimination(a, b));
		}

		// Linearly dependent rows (all values exact so elimination produces exact zeros)
		{
			Matrix<3, 3> a;
			a(0, 0) = 1.0f;		a(0, 1) = 2.0f;		a(0, 2) = 3.0f;
			a(1, 0) = 2.0f;		a(1, 1) = 4.0f;		a(1, 2) = 6.0f;
			a(2, 0) = 1.0f;		a(2, 1) = 0.0f;		a(2, 2) = 1.0f;
			Matrix<3, 3> b = Matrix<3, 3>::sIdentity();
			CHECK(!GaussianElimination(a, b));
		}

		// Third row is the sum of the first two
		{
			Matrix<4, 4> a;
			a(0, 0) = 1.0f;		a(0, 1) = 0.0f;		a(0, 2) = 2.0f;		a(0, 3) = 1.0f;
			a(1, 0) = 0.0f;		a(1, 1) = 1.0f;		a(1, 2) = 1.0f;		a(1, 3) = 2.0f;
			a(2, 0) = 1.0f;		a(2, 1) = 1.0f;		a(2, 2) = 3.0f;		a(2, 3) = 3.0f;
			a(3, 0) = 2.0f;		a(3, 1) = 0.0f;		a(3, 2) = 1.0f;		a(3, 3) = 0.0f;
			Matrix<4, 1> b = Matrix<4, 1>::sZero();
			CHECK(!GaussianElimination(a, b));
		}
	}

	TEST_CASE("TestGaussianEliminationTolerance")
	{
		Matrix<2, 2> a = Matrix<2, 2>::sIdentity();
		a(1, 1) = 1.0e-3f;

		// With the default tolerance the matrix is invertible
		{
			Matrix<2, 2> a_copy = a;
			Matrix<2, 2> b = Matrix<2, 2>::sIdentity();
			CHECK(GaussianElimination(a_copy, b));
			CHECK_APPROX_EQUAL(b(0, 0), 1.0f);
			CHECK_APPROX_EQUAL(b(1, 1), 1000.0f, 1.0e-3f);
		}

		// With a larger tolerance the matrix is considered singular
		{
			Matrix<2, 2> a_copy = a;
			Matrix<2, 2> b = Matrix<2, 2>::sIdentity();
			CHECK(!GaussianElimination(a_copy, b, 1.0e-2f));
		}
	}
}
