// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Core/Reference.h>

TEST_SUITE("ReferenceTest")
{
	/// Node in a linked list where every node holds the only reference to the next node
	template <template <class> class RefType>
	class ListNode : public RefTarget<ListNode<RefType>>
	{
	public:
		explicit			ListNode(int &ioNumAlive) : mNumAlive(ioNumAlive)	{ ++mNumAlive; }
							~ListNode()											{ --mNumAlive; }

		int &				mNumAlive;
		RefType<ListNode>	mNext;
	};

	/// Create a linked list with 3 nodes
	template <template <class> class RefType>
	static RefType<ListNode<RefType>> sCreateList(int &ioNumAlive)
	{
		ListNode<RefType> *node1 = new ListNode<RefType>(ioNumAlive);
		RefType<ListNode<RefType>> list = node1;
		ListNode<RefType> *node2 = new ListNode<RefType>(ioNumAlive);
		node1->mNext = node2;
		ListNode<RefType> *node3 = new ListNode<RefType>(ioNumAlive);
		node2->mNext = node3;
		return list;
	}

	template <template <class> class RefType>
	static void sTestAssignFromOwnedObject()
	{
		using Node = ListNode<RefType>;

		// Copy assignment, note that the source reference is destructed when the first node is released
		{
			int num_alive = 0;
			RefType<Node> list = sCreateList<RefType>(num_alive);
			CHECK(num_alive == 3);
			list = list->mNext;
			CHECK(num_alive == 2);
			list = list->mNext;
			CHECK(num_alive == 1);
			list = list->mNext;
			CHECK(num_alive == 0);
			CHECK(list == nullptr);
		}

		// Assignment from pointer
		{
			int num_alive = 0;
			RefType<Node> list = sCreateList<RefType>(num_alive);
			list = list->mNext.GetPtr();
			CHECK(num_alive == 2);
			list = list->mNext.GetPtr();
			CHECK(num_alive == 1);
			list = list->mNext.GetPtr();
			CHECK(num_alive == 0);
			CHECK(list == nullptr);
		}

		// Move assignment
		{
			int num_alive = 0;
			RefType<Node> list = sCreateList<RefType>(num_alive);
			list = std::move(const_cast<Node *>(list.GetPtr())->mNext);
			CHECK(num_alive == 2);
			list = std::move(const_cast<Node *>(list.GetPtr())->mNext);
			CHECK(num_alive == 1);
			list = std::move(const_cast<Node *>(list.GetPtr())->mNext);
			CHECK(num_alive == 0);
			CHECK(list == nullptr);
		}
	}

	TEST_CASE("TestRefAssignFromOwnedObject")
	{
		sTestAssignFromOwnedObject<Ref>();
	}

	TEST_CASE("TestRefConstAssignFromOwnedObject")
	{
		sTestAssignFromOwnedObject<RefConst>();
	}
}
