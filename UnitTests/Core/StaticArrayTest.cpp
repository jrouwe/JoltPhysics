// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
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
}
