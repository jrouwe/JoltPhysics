// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Core/Factory.h>
#include <Jolt/ObjectStream/ObjectStreamTextIn.h>
#include <Jolt/ObjectStream/ObjectStreamTextOut.h>
#include <Jolt/ObjectStream/SerializableObject.h>
#include <Jolt/ObjectStream/TypeDeclarations.h>

enum TestEnum
{
	A,
	B,
	C
};

class TestSerializableBase : public RefTarget<TestSerializableBase>
{
	JPH_DECLARE_SERIALIZABLE_VIRTUAL_BASE(JPH_NO_EXPORT, TestSerializableBase)

public:
	virtual						~TestSerializableBase() = default;

	uint8						mUInt8 = 0;
	uint16						mUInt16 = 0;
	int							mInt = 0;
	uint32						mUInt32 = 0;
	uint64						mUInt64 = 0;
	float						mFloat = 0;
	double						mDouble = 0;
	bool						mBool = false;
	Float3						mFloat3 = { };
	Float4						mFloat4 = { };
	Double3						mDouble3 = { };
	Quat						mQuat = Quat::sIdentity();
	Vec3						mVec3 = Vec3::sZero();
	DVec3						mDVec3 = DVec3::sZero();
	Vec4						mVec4 = Vec4::sZero();
	UVec4						mUVec4 = UVec4::sZero();
	Mat44						mMat44 = Mat44::sIdentity();
	DMat44						mDMat44 = DMat44::sIdentity();
	JPH::String					mString;
};

class TestSerializableBase2
{
	JPH_DECLARE_SERIALIZABLE_VIRTUAL_BASE(JPH_NO_EXPORT, TestSerializableBase2)

public:
	virtual						~TestSerializableBase2() = default;

	uint32						mBase2 = 0;
};

class TestSerializable : public TestSerializableBase, public TestSerializableBase2
{
	JPH_DECLARE_SERIALIZABLE_VIRTUAL(JPH_NO_EXPORT, TestSerializable)

public:
	TestEnum					mEnum = A;
	Array<int>					mIntVector;
	StaticArray<bool, 10>		mBoolVector;
	float						mFloatVector[3] = { 0, 0, 0 };
	Array<float>				mArrayOfVector[3];
	Array<Array<int>>			mVectorOfVector;
	TestSerializable *			mPointer = nullptr;
	Ref<TestSerializable>		mReference;
	RefConst<TestSerializable>	mReferenceConst;
};

JPH_IMPLEMENT_SERIALIZABLE_VIRTUAL(TestSerializableBase)
{
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mUInt8)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mUInt16)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mInt)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mUInt32)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mUInt64)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mFloat)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mDouble)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mBool)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mFloat3)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mFloat4)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mDouble3)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mQuat)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mVec3)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mDVec3)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mVec4)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mUVec4)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mMat44)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mDMat44)
	JPH_ADD_ATTRIBUTE(TestSerializableBase, mString)
}

JPH_IMPLEMENT_SERIALIZABLE_VIRTUAL(TestSerializableBase2)
{
	JPH_ADD_ATTRIBUTE(TestSerializableBase2, mBase2)
}

JPH_IMPLEMENT_SERIALIZABLE_VIRTUAL(TestSerializable)
{
	JPH_ADD_BASE_CLASS(TestSerializable, TestSerializableBase)
	JPH_ADD_BASE_CLASS(TestSerializable, TestSerializableBase2)

	JPH_ADD_ENUM_ATTRIBUTE(TestSerializable, mEnum)
	JPH_ADD_ATTRIBUTE(TestSerializable, mIntVector)
	JPH_ADD_ATTRIBUTE(TestSerializable, mBoolVector)
	JPH_ADD_ATTRIBUTE(TestSerializable, mFloatVector)
	JPH_ADD_ATTRIBUTE(TestSerializable, mArrayOfVector)
	JPH_ADD_ATTRIBUTE(TestSerializable, mVectorOfVector)
	JPH_ADD_ATTRIBUTE(TestSerializable, mPointer)
	JPH_ADD_ATTRIBUTE(TestSerializable, mReference)
	JPH_ADD_ATTRIBUTE(TestSerializable, mReferenceConst)
}

/// Class that has references that are not null by default
class TestSerializableDefaultRef : public RefTarget<TestSerializableDefaultRef>
{
	JPH_DECLARE_SERIALIZABLE_NON_VIRTUAL(JPH_NO_EXPORT, TestSerializableDefaultRef)

public:
	inline static TestSerializable *sDefault = nullptr;

	TestSerializable *			mPointer = sDefault;
	Ref<TestSerializable>		mReference = sDefault;
	RefConst<TestSerializable>	mReferenceConst = sDefault;
};

JPH_IMPLEMENT_SERIALIZABLE_NON_VIRTUAL(TestSerializableDefaultRef)
{
	JPH_ADD_ATTRIBUTE(TestSerializableDefaultRef, mPointer)
	JPH_ADD_ATTRIBUTE(TestSerializableDefaultRef, mReference)
	JPH_ADD_ATTRIBUTE(TestSerializableDefaultRef, mReferenceConst)
}

TEST_SUITE("ObjectStreamTest")
{
	static TestSerializable *CreateTestObject()
	{
		TestSerializable *test = new TestSerializable();
		test->mUInt8 = 0xff;
		test->mUInt16 = 0xffff;
		test->mInt = -1;
		test->mUInt32 = 0xf1f2f3f4;
		test->mUInt64 = 0xf5f6f7f8f9fafbfc;
		test->mFloat = 0.12345f;
		test->mDouble = DBL_EPSILON;
		test->mBool = true;
		test->mFloat3 = Float3(9, 10, 11);
		test->mFloat4 = Float4(11, 9, 10, 12);
		test->mDouble3 = Double3(10, 11, 12);
		test->mVec3 = Vec3(6, 7, 8);
		test->mDVec3 = DVec3(7, 8, 9);
		test->mVec4 = Vec4(9, 10, 11, 12);
		test->mUVec4 = UVec4(12, 11, 9, 10);
		test->mQuat = Quat::sRotation(Vec3::sAxisX(), 0.1234f);
		test->mMat44 = Mat44::sRotationTranslation(Quat::sRotation(Vec3::sAxisY(), 0.4567f), Vec3(13, 14, 15));
		test->mDMat44 = DMat44::sRotationTranslation(Quat::sRotation(Vec3::sAxisY(), 0.789f), DVec3(20, 21, 22));
		test->mString = "\"test string\"";
		test->mEnum = B;
		test->mIntVector = { 1, 2, 3, 4, 5 };
		test->mBoolVector.push_back(true);
		test->mBoolVector.push_back(false);
		test->mBoolVector.push_back(true);
		test->mFloatVector[0] = 1.0f;
		test->mFloatVector[1] = 2.0f;
		test->mFloatVector[2] = 3.0f;
		test->mArrayOfVector[0] = { 1, 2, 3 };
		test->mArrayOfVector[1] = { 4, 5 };
		test->mArrayOfVector[2] = { 6, 7, 8, 9 };
		test->mVectorOfVector = { { 10, 11 }, { 12, 13, 14 }, { 15, 16, 17, 18 }};
		test->mBase2 = 0x9876;

		TestSerializable *test2 = new TestSerializable();
		test2->mFloat = 4.5f;
		test->mPointer = test2;
		test->mReference = test2;
		test->mReferenceConst = test2;

		return test;
	}

	static void CompareObjects(TestSerializable *inInput, TestSerializable *inOutput)
	{
		CHECK(inInput->mUInt8 == inOutput->mUInt8);
		CHECK(int(inInput->mUInt16) == int(inOutput->mUInt16));
		CHECK(inInput->mInt == inOutput->mInt);
		CHECK(inInput->mUInt32 == inOutput->mUInt32);
		CHECK(inInput->mUInt64 == inOutput->mUInt64);
		CHECK(inInput->mFloat == inOutput->mFloat);
		CHECK(inInput->mDouble == inOutput->mDouble);
		CHECK(inInput->mBool == inOutput->mBool);
		CHECK(inInput->mFloat3 == inOutput->mFloat3);
		CHECK(inInput->mFloat4 == inOutput->mFloat4);
		CHECK(inInput->mDouble3 == inOutput->mDouble3);
		CHECK(inInput->mQuat == inOutput->mQuat);
		CHECK(inInput->mVec3 == inOutput->mVec3);
		CHECK(inInput->mDVec3 == inOutput->mDVec3);
		CHECK(inInput->mVec4 == inOutput->mVec4);
		CHECK(inInput->mUVec4 == inOutput->mUVec4);
		CHECK(inInput->mMat44 == inOutput->mMat44);
		CHECK(inInput->mDMat44 == inOutput->mDMat44);
		CHECK(inInput->mString == inOutput->mString);
		CHECK(inInput->mEnum == inOutput->mEnum);
		CHECK(inInput->mIntVector == inOutput->mIntVector);
		CHECK(inInput->mBoolVector == inOutput->mBoolVector);

		for (uint32 i = 0; i < size(inInput->mFloatVector); ++i)
			CHECK(inInput->mFloatVector[i] == inOutput->mFloatVector[i]);

		for (uint32 i = 0; i < size(inInput->mArrayOfVector); ++i)
			CHECK(inInput->mArrayOfVector[i] == inOutput->mArrayOfVector[i]);

		CHECK(inInput->mVectorOfVector == inOutput->mVectorOfVector);

		CHECK(inOutput->mPointer == inOutput->mReference);
		CHECK(inOutput->mPointer == inOutput->mReferenceConst);

		if (inInput->mPointer == nullptr)
			CHECK(inOutput->mPointer == nullptr);
		else
		{
			CHECK(inInput->mPointer != inOutput->mPointer);
			CompareObjects(inInput->mPointer, inOutput->mPointer);
			CHECK(inOutput->mReference->GetRefCount() == uint32(2));
			CHECK(inOutput->mReferenceConst->GetRefCount() == uint32(2));
		}

		CHECK(inInput->mBase2 == inOutput->mBase2);
	}

	TEST_CASE("TestObjectStreamLoadSaveText")
	{
		Factory::sInstance->Register(JPH_RTTI(TestSerializable));

		TestSerializable *test = CreateTestObject();

		stringstream stream;
		CHECK(ObjectStreamOut::sWriteObject(stream, ObjectStreamOut::EStreamType::Text, *test));

		TestSerializable *test_out = nullptr;
		CHECK(ObjectStreamIn::sReadObject(stream, test_out));
		if (test_out == nullptr)
			return;

		// Check that DynamicCast returns the right offsets
		CHECK(DynamicCast<TestSerializable>(test_out) == test_out);
		CHECK(DynamicCast<TestSerializableBase>(test_out) == static_cast<TestSerializableBase *>(test_out));
		CHECK(DynamicCast<TestSerializableBase2>(test_out) == static_cast<TestSerializableBase2 *>(test_out));

		CompareObjects(test, test_out);

		delete test;
		delete test_out;
	}

	TEST_CASE("TestObjectStreamLoadSaveBinary")
	{
		Factory::sInstance->Register(JPH_RTTI(TestSerializable));

		TestSerializable *test = CreateTestObject();

		stringstream stream;
		CHECK(ObjectStreamOut::sWriteObject(stream, ObjectStreamOut::EStreamType::Binary, *test));

		TestSerializable *test_out = nullptr;
		CHECK(ObjectStreamIn::sReadObject(stream, test_out));
		if (test_out == nullptr)
			return;

		CompareObjects(test, test_out);

		delete test;
		delete test_out;
	}

	TEST_CASE("TestObjectStreamSkipUnknownNestedArray")
	{
		Factory::sInstance->Register(JPH_RTTI(TestSerializable));

		TestSerializable *test = CreateTestObject();

		for (const char *attribute : { "mVectorOfVector", "mArrayOfVector" })
		{
			stringstream stream;
			CHECK(ObjectStreamOut::sWriteObject(stream, ObjectStreamOut::EStreamType::Text, *test));

			// Rename the attribute in the class declaration so that it is not recognized when reading
			std::string data = stream.str();
			size_t pos = data.find(attribute);
			CHECK(pos != std::string::npos);
			if (pos == std::string::npos)
				return;
			data[pos] = 'x';
			stringstream modified_stream(data);

			TestSerializable *test_out = nullptr;
			CHECK(ObjectStreamIn::sReadObject(modified_stream, test_out));
			CHECK(test_out != nullptr);
			if (test_out == nullptr)
				return;

			// Restore the attribute that was skipped, everything else should be the same
			if (attribute[1] == 'V')
			{
				CHECK(test_out->mVectorOfVector.empty());
				test_out->mVectorOfVector = test->mVectorOfVector;
			}
			else
			{
				for (uint32 i = 0; i < size(test->mArrayOfVector); ++i)
				{
					CHECK(test_out->mArrayOfVector[i].empty());
					test_out->mArrayOfVector[i] = test->mArrayOfVector[i];
				}
			}
			CompareObjects(test, test_out);

			delete test_out;
		}

		delete test;
	}

	TEST_CASE("TestObjectStreamNullOverwritesDefault")
	{
		Factory::sInstance->Register(JPH_RTTI(TestSerializable));
		Factory::sInstance->Register(JPH_RTTI(TestSerializableDefaultRef));

		// Write an object that contains only null pointers
		TestSerializableDefaultRef test;
		CHECK(test.mReference == nullptr);
		stringstream stream;
		CHECK(ObjectStreamOut::sWriteObject(stream, ObjectStreamOut::EStreamType::Binary, test));

		// Write an object that refers to another object
		Ref<TestSerializable> other = new TestSerializable;
		test.mReference = other;
		test.mReferenceConst = other;
		stringstream stream2;
		CHECK(ObjectStreamOut::sWriteObject(stream2, ObjectStreamOut::EStreamType::Binary, test));

		// From now on the default value is not null
		Ref<TestSerializable> default_object = new TestSerializable;
		TestSerializableDefaultRef::sDefault = default_object;

		// Null should overwrite the default
		Ref<TestSerializableDefaultRef> test_out;
		CHECK(ObjectStreamIn::sReadObject(stream, test_out));
		CHECK(test_out != nullptr);
		if (test_out == nullptr)
			return;
		CHECK(test_out->mPointer == nullptr);
		CHECK(test_out->mReference == nullptr);
		CHECK(test_out->mReferenceConst == nullptr);
		CHECK(default_object->GetRefCount() == 1);

		// The reference to the default object should be released when it is replaced by another object
		CHECK(ObjectStreamIn::sReadObject(stream2, test_out));
		CHECK(test_out != nullptr);
		if (test_out == nullptr)
			return;
		CHECK(test_out->mPointer == nullptr);
		CHECK(test_out->mReference != default_object);
		CHECK(test_out->mReference != nullptr);
		CHECK(test_out->mReferenceConst == test_out->mReference);
		CHECK(default_object->GetRefCount() == 1);

		TestSerializableDefaultRef::sDefault = nullptr;
	}

	TEST_CASE("TestObjectStreamTruncated")
	{
		Factory::sInstance->Register(JPH_RTTI(TestSerializable));

		// Create objects that are stored in the order test1, test2, test3
		Ref<TestSerializable> test1 = new TestSerializable;
		Ref<TestSerializable> test2 = new TestSerializable;
		Ref<TestSerializable> test3 = new TestSerializable;
		test1->mReference = test2;
		test2->mPointer = test3;
		test3->mReference = test2;

		stringstream stream;
		CHECK(ObjectStreamOut::sWriteObject(stream, ObjectStreamOut::EStreamType::Binary, *test1));
		test3->mReference = nullptr; // Break circular reference

		// Remove the last 4 bytes so that the last attribute of test3 can't be read
		std::string data = stream.str();
		data.resize(data.size() - 4);
		stringstream truncated_stream(data);

		// The 1st and 2nd object should load, the 3rd one should be removed
		Ref<TestSerializable> test_out;
		{
			ExpectTrace expect_trace("Setting incorrect pointer to class of type TestSerializable to nullptr", 1);
			CHECK(ObjectStreamIn::sReadObject(truncated_stream, test_out));
		}
		CHECK(test_out != nullptr);
		if (test_out == nullptr)
			return;
		CHECK(test_out->mReference != nullptr);
		if (test_out->mReference == nullptr)
			return;
		CHECK(test_out->mReference->mPointer == nullptr);

		// The 3rd object should not have added a reference to the 2nd object
		CHECK(test_out->mReference->GetRefCount() == 1);
	}

	TEST_CASE("TestObjectStreamStrings")
	{
		Factory::sInstance->Register(JPH_RTTI(TestSerializable));

		// Test a large string and one that contains zeros
		String long_string;
		for (int i = 0; i < 1024 * 1024; ++i)
			long_string.push_back(char('a' + (i % 26)));
		String zero_string("a\0b\0", 4);

		for (const String &s : { zero_string, long_string })
			for (ObjectStream::EStreamType type : { ObjectStream::EStreamType::Binary, ObjectStream::EStreamType::Text })
			{
				Ref<TestSerializable> test = new TestSerializable;
				test->mString = s;

				stringstream stream;
				CHECK(ObjectStreamOut::sWriteObject(stream, type, *test));

				Ref<TestSerializable> test_out;
				CHECK(ObjectStreamIn::sReadObject(stream, test_out));
				CHECK(test_out != nullptr);
				if (test_out == nullptr)
					return;
				bool equal = test_out->mString == s; // Avoid printing the string
				CHECK(equal);
			}
	}
}
