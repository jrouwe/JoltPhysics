// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

JPH_NAMESPACE_BEGIN

/// This function performs Gaussian elimination with partial pivoting and back substitution to solve a matrix equation.
/// A must be an NxN matrix and B must be an NxM matrix forming the equation A * x = B
/// on output B will contain x and A will be destroyed.
///
/// This code can be used for example to compute the inverse of a matrix.
/// Set A to the matrix to invert, set B to identity and let GaussianElimination solve
/// the equation, on return B will be the inverse of A. And A is destroyed.
///
/// Based on Numerical Recipes in C paragraph 2.1 (pivoting) and 2.2 (Gaussian elimination with backsubstitution)
template <class MatrixA, class MatrixB>
bool GaussianElimination(MatrixA &ioA, MatrixB &ioB, float inTolerance = 1.0e-16f)
{
	// Get problem dimensions
	const uint n = ioA.GetCols();
	const uint m = ioB.GetCols();

	// Check matrix requirement
	JPH_ASSERT(ioA.GetRows() == n);
	JPH_ASSERT(ioB.GetRows() == n);

	// Forward elimination, reduce A to upper triangular form
	for (uint i = 0; i < n; ++i)
	{
		// Determine pivot element: the largest element in column i on or below the diagonal
		uint pivot_row = i;
		float largest_element = abs(ioA(i, i));
		for (uint j = i + 1; j < n; ++j)
		{
			float element = abs(ioA(j, i));
			if (element > largest_element)
			{
				largest_element = element;
				pivot_row = j;
			}
		}

		// If the whole column is zero the matrix is singular
		if (largest_element < inTolerance)
			return false;

		// Exchange rows when needed so that the pivot element is at ioA(i, i)
		if (pivot_row != i)
		{
			for (uint j = i; j < n; ++j)
				std::swap(ioA(pivot_row, j), ioA(i, j));
			for (uint j = 0; j < m; ++j)
				std::swap(ioB(pivot_row, j), ioB(i, j));
		}

		// Eliminate column i from the rows below the pivot
		float pivot = ioA(i, i);
		for (uint j = i + 1; j < n; ++j)
		{
			float factor = ioA(j, i) / pivot;
			for (uint k = i + 1; k < n; ++k)
				ioA(j, k) -= factor * ioA(i, k);
			for (uint k = 0; k < m; ++k)
				ioB(j, k) -= factor * ioB(i, k);
			ioA(j, i) = 0.0f;
		}
	}

	// Back substitution, solve the upper triangular system from the last row up
	for (uint i = n; i-- > 0; )
	{
		float diagonal_element = ioA(i, i);
		for (uint k = 0; k < m; ++k)
		{
			float sum = ioB(i, k);
			for (uint j = i + 1; j < n; ++j)
				sum -= ioA(i, j) * ioB(j, k);
			ioB(i, k) = sum / diagonal_element;
		}
	}

	// Success
	return true;
}

JPH_NAMESPACE_END
