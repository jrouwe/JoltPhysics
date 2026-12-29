// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "NoAddressOf.h"
#include <Jolt/Core/FixedSizeFreeList.h>

TEST_SUITE("FixedSizeFreeListTest")
{
	TEST_CASE("TestNoAddressOf")
	{
		using FreeList = FixedSizeFreeList<NoAddressOf>;

		FreeList list;
		list.Init(2, 2);

		// Construct objects in a new page
		uint32 o1 = list.ConstructObject(1);
		uint32 o2 = list.ConstructObject(2);
		CHECK(list.Get(o1).mValue == 1);
		CHECK(list.Get(o2).mValue == 2);

		// The list is full
		CHECK(list.ConstructObject(3) == uint32(FreeList::cInvalidObjectIndex));

		// Construct an object by reusing a freed object
		list.DestructObject(o1);
		uint32 o3 = list.ConstructObject(3);
		CHECK(o3 == o1);
		CHECK(list.Get(o2).mValue == 2);
		CHECK(list.Get(o3).mValue == 3);

		// Destruct the objects in a batch
		FreeList::Batch batch;
		list.AddObjectToBatch(batch, o2);
		list.AddObjectToBatch(batch, o3);
		list.DestructObjectBatch(batch);
	}
}
