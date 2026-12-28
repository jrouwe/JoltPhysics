// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2024 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "NoAddressOf.h"

#include <Jolt/Core/UnorderedMap.h>

TEST_SUITE("UnorderedMapTest")
{
	TEST_CASE("TestUnorderedMap")
	{
		UnorderedMap<int, int> map;
		map.reserve(10);

		// Insert some entries
		CHECK(map.insert({ 1, 2 }).first->first == 1);
		CHECK(map.insert({ 3, 4 }).second);
		CHECK(!map.insert({ 3, 5 }).second);
		CHECK(map.size() == 2);
		CHECK(map.find(1)->second == 2);
		CHECK(map.find(3)->second == 4);
		CHECK(map.find(5) == map.end());

		// Use operator []
		map[5] = 6;
		CHECK(map.size() == 3);
		CHECK(map.find(5)->second == 6);
		map[5] = 7;
		CHECK(map.size() == 3);
		CHECK(map.find(5)->second == 7);

		// Validate all elements are visited by a visitor
		int count = 0;
		bool visited[10] = { false };
		for (UnorderedMap<int, int>::const_iterator i = map.begin(); i != map.end(); ++i)
		{
			visited[i->first] = true;
			++count;
		}
		CHECK(count == 3);
		CHECK(visited[1]);
		CHECK(visited[3]);
		CHECK(visited[5]);
		for (UnorderedMap<int, int>::iterator i = map.begin(); i != map.end(); ++i)
		{
			visited[i->first] = false;
			--count;
		}
		CHECK(count == 0);
		CHECK(!visited[1]);
		CHECK(!visited[3]);
		CHECK(!visited[5]);

		// Copy the map
		UnorderedMap<int, int> map2;
		map2 = map;
		CHECK(map2.find(1)->second == 2);
		CHECK(map2.find(3)->second == 4);
		CHECK(map2.find(5)->second == 7);
		CHECK(map2.find(7) == map2.end());

		// Try emplace
		map.try_emplace(7, 8);
		CHECK(map.size() == 4);
		CHECK(map.find(7)->second == 8);

		// Swap
		UnorderedMap<int, int> map3;
		map3.swap(map);
		CHECK(map3.find(1)->second == 2);
		CHECK(map3.find(3)->second == 4);
		CHECK(map3.find(5)->second == 7);
		CHECK(map3.find(7)->second == 8);
		CHECK(map3.find(9) == map3.end());
		CHECK(map.empty());

		// Move construct
		UnorderedMap<int, int> map4(std::move(map3));
		CHECK(map4.find(1)->second == 2);
		CHECK(map4.find(3)->second == 4);
		CHECK(map4.find(5)->second == 7);
		CHECK(map4.find(7)->second == 8);
		CHECK(map4.find(9) == map4.end());
		CHECK(map3.empty());
	}

	TEST_CASE("TestUnorderedMapGrow")
	{
		UnorderedMap<int, int> map;
		for (int i = 0; i < 10000; ++i)
			CHECK(map.try_emplace(i, ~i).second);

		CHECK(map.size() == 10000);

		for (int i = 0; i < 10000; ++i)
			CHECK(map.find(i)->second == ~i);

		CHECK(map.find(10001) == map.end());

		for (int i = 0; i < 5000; ++i)
			CHECK(map.erase(i) == 1);

		CHECK(map.size() == 5000);

		for (int i = 0; i < 5000; ++i)
			CHECK(map.find(i) == map.end());

		for (int i = 5000; i < 10000; ++i)
			CHECK(map.find(i)->second == ~i);

		CHECK(map.find(10001) == map.end());

		for (int i = 0; i < 5000; ++i)
			CHECK(map.try_emplace(i, i + 1).second);

		CHECK(!map.try_emplace(0, 0).second);

		CHECK(map.size() == 10000);

		for (int i = 0; i < 5000; ++i)
			CHECK(map.find(i)->second == i + 1);

		for (int i = 5000; i < 10000; ++i)
			CHECK(map.find(i)->second == ~i);

		CHECK(map.find(10001) == map.end());
	}

	TEST_CASE("TestUnorderedMapInsertAfterCopy")
	{
		// 14 elements is the maximum amount that fits in a table with 16 buckets
		UnorderedMap<int, int> map;
		for (int i = 0; i < 14; ++i)
			CHECK(map.try_emplace(i, ~i).second);
		CHECK(map.bucket_count() == 16);

		// Copy the map through both the copy constructor and the assignment operator
		UnorderedMap<int, int> copies[] { map, { } };
		copies[1] = map;

		for (UnorderedMap<int, int> &copy : copies)
		{
			CHECK(copy.size() == 14);
			CHECK(copy.bucket_count() == 16);

			// Inserting in the copy should make it grow, if it doesn't then the table can fill up completely which results in infinite loops in find / insert
			CHECK(copy.try_emplace(14, ~14).second);
			CHECK(copy.bucket_count() == 32);
			if (copy.bucket_count() != 32)
				return;

			for (int i = 15; i < 100; ++i)
				CHECK(copy.try_emplace(i, ~i).second);
			CHECK(copy.size() == 100);
			for (int i = 0; i < 100; ++i)
				CHECK(copy.find(i)->second == ~i);
			CHECK(copy.find(100) == copy.end());
		}

		CHECK(map.size() == 14);
	}

	TEST_CASE("TestNoAddressOf")
	{
		// Insert enough elements to grow the table
		UnorderedMap<NoAddressOf, NoAddressOf> map;
		for (int i = 0; i < 100; ++i)
		{
			const NoAddressOf key(i);
			if (i % 3 == 0)
				CHECK(map.insert({ key, NoAddressOf(-i) }).second);
			else if (i % 3 == 1)
				CHECK(map.try_emplace(key, -i).second);
			else
				CHECK(map.try_emplace(NoAddressOf(i), -i).second);
		}

		// Remove half of the elements
		for (int i = 0; i < 100; i += 2)
			CHECK(map.erase(NoAddressOf(i)) == 1);
		map.rehash(0);

		// Copy the map and check the contents
		UnorderedMap<NoAddressOf, NoAddressOf> map2(map);
		CHECK(map2.size() == 50);
		for (int i = 0; i < 100; ++i)
		{
			auto it = map2.find(NoAddressOf(i));
			if (i % 2 == 0)
				CHECK(it == map2.end());
			else
				CHECK(it->second.mValue == -i);
		}
	}
}
