// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Core/TempAllocator.h>

TEST_SUITE("TempAllocatorTest")
{
	TEST_CASE("TestTempAllocatorCanAllocate")
	{
		TempAllocatorImpl allocator(1024);
		CHECK(allocator.CanAllocate(1024));
		CHECK(!allocator.CanAllocate(1025));

		// Aligning this size should not overflow
		CHECK(!allocator.CanAllocate(0xffffffffU));

		void *block = allocator.Allocate(1);
		CHECK(allocator.CanAllocate(1024 - max(JPH_VECTOR_ALIGNMENT, JPH_RVECTOR_ALIGNMENT)));
		CHECK(!allocator.CanAllocate(1024));
		allocator.Free(block, 1);
		CHECK(allocator.IsEmpty());
	}
}
