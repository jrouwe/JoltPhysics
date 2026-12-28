// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "NoAddressOf.h"
#include <Jolt/Core/LockFreeHashMap.h>

TEST_SUITE("LockFreeHashMapTest")
{
	TEST_CASE("TestNoAddressOf")
	{
		using Map = LockFreeHashMap<NoAddressOf, NoAddressOf>;

		LFHMAllocator allocator;
		allocator.Init(1024);
		LFHMAllocatorContext context(allocator, 256);

		Map map(allocator);
		map.Init(4);

		// Insert more elements than there are buckets
		for (int i = 0; i < 10; ++i)
		{
			NoAddressOf key(i);
			Map::KeyValue *kv = map.Create(context, key, key.GetHash(), 0, -i);
			CHECK(kv != nullptr);
			if (kv == nullptr)
				break;
			CHECK(kv->GetKey() == key);
			CHECK(kv->GetValue().mValue == -i);
		}

		// Find them again
		for (int i = 0; i < 10; ++i)
		{
			NoAddressOf key(i);
			const Map::KeyValue *kv = map.Find(key, key.GetHash());
			CHECK(kv != nullptr);
			if (kv == nullptr)
				break;
			CHECK(kv->GetValue().mValue == -i);
		}

		// Find a key that doesn't exist
		NoAddressOf key(10);
		CHECK(map.Find(key, key.GetHash()) == nullptr);
	}
}
