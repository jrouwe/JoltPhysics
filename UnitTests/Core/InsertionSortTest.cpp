// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"

#include <Jolt/Core/InsertionSort.h>

JPH_SUPPRESS_WARNINGS_STD_BEGIN
#include <memory>
JPH_SUPPRESS_WARNINGS_STD_END

TEST_SUITE("InsertionSortTest")
{
	TEST_CASE("TestOrderedArray")
	{
		Array<int> array;
		for (int i = 0; i < 10; i++)
			array.push_back(i);

		InsertionSort(array.begin(), array.end());

		for (int i = 0; i < 10; i++)
			CHECK(array[i] == i);
	}

	TEST_CASE("TestOrderedArrayComparator")
	{
		Array<int> array;
		for (int i = 0; i < 100; i++)
			array.push_back(i);

		InsertionSort(array.begin(), array.end(), greater<int> {});

		for (int i = 0; i < 100; i++)
			CHECK(array[i] == 99 - i);
	}

	TEST_CASE("TestReversedArray")
	{
		Array<int> array;
		for (int i = 0; i < 10; i++)
			array.push_back(9 - i);

		InsertionSort(array.begin(), array.end());

		for (int i = 0; i < 10; i++)
			CHECK(array[i] == i);
	}

	TEST_CASE("TestRandomArray")
	{
		UnitTestRandom random;

		Array<UnitTestRandom::result_type> array;
		for (int i = 0; i < 100; i++)
		{
			UnitTestRandom::result_type value = random();

			// Insert value at beginning
			array.insert(array.begin(), value);

			// Insert value at end
			array.push_back(value);
		}

		InsertionSort(array.begin(), array.end());

		for (Array<int>::size_type i = 0; i < array.size() - 2; i += 2)
		{
			// We inserted the same value twice so these elements should be the same
			CHECK(array[i] == array[i + 1]);

			// The next element should be bigger or equal
			CHECK(array[i] <= array[i + 2]);
		}
	}

	TEST_CASE("TestEmptyArray")
	{
		Array<int> array;
		InsertionSort(array.begin(), array.end());
		CHECK(array.empty());
	}

	TEST_CASE("Test1ElementArray")
	{
		Array<int> array { 1 };
		InsertionSort(array.begin(), array.end());
		CHECK(array[0] == 1);
	}

	TEST_CASE("Test2ElementArray")
	{
		Array<int> array { 2, 1 };
		InsertionSort(array.begin(), array.end());
		CHECK(array[0] == 1);
		CHECK(array[1] == 2);
	}

	TEST_CASE("TestMoveOnlyElements")
	{
		// Elements that can only be moved
		Array<std::unique_ptr<int>> array;
		for (int i : { 3, 5, 1, 4, 2 })
			array.push_back(std::make_unique<int>(i));
		InsertionSort(array.begin(), array.end(), [](const std::unique_ptr<int> &inLHS, const std::unique_ptr<int> &inRHS) { return *inLHS < *inRHS; });
		for (int i = 0; i < 5; ++i)
			CHECK(*array[i] == i + 1);
	}
}
