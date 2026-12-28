// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "NoAddressOf.h"
#include <Jolt/Core/StaticArray.h>

TEST_SUITE("StaticArrayTest")
{
	// A class that has a pointer to itself, so it cannot be moved by copying its memory
	class SelfReference
	{
	public:
		explicit			SelfReference(int inValue) : mValue(inValue) { mThis = this; }
							SelfReference(const SelfReference &inRHS) : mValue(inRHS.mValue) { mThis = this; }
							~SelfReference()					{ CHECK(mThis == this); mThis = nullptr; }

		int					Get() const							{ CHECK(mThis == this); return mValue; }

	private:
		const SelfReference *mThis;
		int					mValue;
	};

	TEST_CASE("TestEraseNonTriviallyCopyable")
	{
		StaticArray<SelfReference, 8> array;
		for (int i = 0; i < 6; ++i)
			array.emplace_back(i);

		// Erase single element
		array.erase(array.begin() + 1);
		CHECK(array.size() == 5);
		CHECK(array[0].Get() == 0);
		for (int i = 1; i < 5; ++i)
			CHECK(array[i].Get() == i + 1);

		// Erase multiple elements
		array.erase(array.begin() + 1, array.begin() + 3);
		CHECK(array.size() == 3);
		CHECK(array[0].Get() == 0);
		CHECK(array[1].Get() == 4);
		CHECK(array[2].Get() == 5);

		// Erase nothing
		array.erase(array.begin(), array.begin());
		CHECK(array.size() == 3);

		// Erase the last element
		array.erase(array.begin() + 2);
		CHECK(array.size() == 2);
		CHECK(array[1].Get() == 4);
	}

	TEST_CASE("TestEraseTriviallyCopyable")
	{
		StaticArray<int, 8> array { 0, 1, 2, 3, 4, 5 };
		array.erase(array.begin() + 1);
		CHECK(array == StaticArray<int, 8> { 0, 2, 3, 4, 5 });
		array.erase(array.begin() + 1, array.begin() + 3);
		CHECK(array == StaticArray<int, 8> { 0, 4, 5 });
	}

	TEST_CASE("TestNoAddressOf")
	{
		using TestArray = StaticArray<NoAddressOf, 4>;

		TestArray arr({ NoAddressOf(1) });
		arr.push_back(NoAddressOf(2));
		arr.emplace_back(3);
		CHECK(arr == TestArray({ NoAddressOf(1), NoAddressOf(2), NoAddressOf(3) }));

		TestArray arr2(arr);
		CHECK(arr2 == arr);
		arr2.erase(arr2.begin());
		CHECK(arr2 == TestArray({ NoAddressOf(2), NoAddressOf(3) }));
		arr2 = arr;
		CHECK(arr2 == arr);
		arr2.erase(arr2.begin(), arr2.begin() + 2);
		CHECK(arr2 == TestArray({ NoAddressOf(3) }));

		// Assign from an array with a different capacity
		StaticArray<NoAddressOf, 2> arr3({ NoAddressOf(4), NoAddressOf(5) });
		arr2 = arr3;
		CHECK(arr2 == TestArray({ NoAddressOf(4), NoAddressOf(5) }));
	}
}
