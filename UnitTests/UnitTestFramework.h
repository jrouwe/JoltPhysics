// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <Jolt/Jolt.h>
#include <Jolt/Core/Atomics.h>
#include <Jolt/Math/DVec3.h>
#include <Jolt/Math/Float2.h>

// Disable common warnings
JPH_SUPPRESS_WARNINGS
JPH_MSVC_SUPPRESS_WARNING(4746) // volatile access of 'X' is subject to / volatile : <iso | ms> setting; consider using __iso_volatile_load / store intrinsic functions
JPH_CLANG_SUPPRESS_WARNING("-Wheader-hygiene")
JPH_CLANG_SUPPRESS_UNIQUE_OBJECT_DUPLICATION_WARNING
#ifdef JPH_DOUBLE_PRECISION
JPH_CLANG_SUPPRESS_WARNING("-Wdouble-promotion")
#endif // JPH_DOUBLE_PRECISION

JPH_SUPPRESS_WARNINGS_STD_BEGIN
#include <cstdarg>
#include <cstdio>
#include "doctest.h"
JPH_SUPPRESS_WARNINGS_STD_END

using namespace JPH;
using namespace JPH::literals;
using namespace std;

inline void CHECK_APPROX_EQUAL(float inLHS, float inRHS, float inTolerance = 1.0e-6f)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	float diff = abs(inRHS - inLHS);
	CAPTURE(diff);
	CHECK(diff <= inTolerance);
}

inline void CHECK_APPROX_EQUAL(double inLHS, double inRHS, double inTolerance = 1.0e-6)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	double diff = abs(inRHS - inLHS);
	CAPTURE(diff);
	CHECK(diff <= inTolerance);
}

inline void CHECK_APPROX_EQUAL(Vec3Arg inLHS, Vec3Arg inRHS, float inTolerance = 1.0e-6f)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	float diff = (inLHS - inRHS).Length();
	CAPTURE(diff);
	CAPTURE(inTolerance);
	CHECK(diff <= inTolerance);
}

inline void CHECK_APPROX_EQUAL(Vec4Arg inLHS, Vec4Arg inRHS, float inTolerance = 1.0e-6f)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	float diff = (inLHS - inRHS).Length();
	CAPTURE(diff);
	CAPTURE(inTolerance);
	CHECK(diff <= inTolerance);
}

inline void CHECK_APPROX_EQUAL(Mat44Arg inLHS, Mat44Arg inRHS, float inTolerance = 1.0e-6f)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	CHECK(inLHS.IsClose(inRHS, inTolerance * inTolerance));
}

inline void CHECK_APPROX_EQUAL(DMat44Arg inLHS, DMat44Arg inRHS, float inTolerance = 1.0e-6f)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	CHECK(inLHS.IsClose(inRHS, inTolerance * inTolerance));
}

inline void CHECK_APPROX_EQUAL(QuatArg inLHS, QuatArg inRHS, float inTolerance = 1.0e-6f)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	bool close = inLHS.IsClose(inRHS, inTolerance * inTolerance) || inLHS.IsClose(-inRHS, inTolerance * inTolerance);
	CHECK(close);
}

inline void CHECK_APPROX_EQUAL(DVec3Arg inLHS, DVec3Arg inRHS, double inTolerance = 1.0e-6)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	CHECK(inLHS.IsClose(inRHS, inTolerance * inTolerance));
}

inline void CHECK_APPROX_EQUAL(const Float2 &inLHS, const Float2 &inRHS, float inTolerance = 1.0e-6f)
{
	CAPTURE(inLHS);
	CAPTURE(inRHS);
	Float2 vdiff(inLHS.x - inRHS.x, inLHS.y - inRHS.y);
	float diff = sqrt(Square(vdiff.x) + Square(vdiff.y));
	CAPTURE(diff);
	CHECK(diff <= inTolerance);
}

// Define the exact random number generator we want to use across platforms for consistency (default_random_engine's implementation is platform specific)
using UnitTestRandom = mt19937;

// Stack based object that tests for a trace and prevents it from being printed. Other traces are forwarded to the previous trace function.
class ExpectTrace
{
public:
	/// Expect inCount traces that contain the text inText
								ExpectTrace(const char *inText, int inCount) :
		mCount(inCount)
	{
		CHECK(sText == nullptr); // Cannot be nested
		sText = inText;
		sNumReceived = 0;

		sPrevTrace = Trace;
		Trace = sTrace;
	}

	/// Verifies that the expected number of traces were triggered
								~ExpectTrace()
	{
		Trace = sPrevTrace;
		sText = nullptr;
		CHECK(sNumReceived == mCount);
	}

	/// Number of matching traces received so far
	int							GetNumReceived() const					{ return sNumReceived; }

private:
	static void					sTrace(const char *inFMT, ...)
	{
		// Format the message
		va_list list;
		va_start(list, inFMT);
		char buffer[1024];
		vsnprintf(buffer, sizeof(buffer), inFMT, list);
		va_end(list);

		if (strstr(buffer, sText) != nullptr)
			++sNumReceived;
		else
			sPrevTrace("%s", buffer);
	}

	// Text that we're looking for
	inline static const char *	sText = nullptr;

	// Number of times the text was found
	inline static atomic<int>	sNumReceived { 0 };

	// Previous trace function
	inline static TraceFunction	sPrevTrace = nullptr;

	// Number of traces that are expected
	int							mCount;
};

#ifdef JPH_ENABLE_ASSERTS

// Stack based object that tests for an assert
class ExpectAssert
{
public:
	/// Expect inCount asserts
	explicit					ExpectAssert(int inCount)
	{
		CHECK(sCount == 0);
		sCount = inCount;

		mPrevAssertFailed = AssertFailed;
		AssertFailed = [](const char*, const char*, const char*, uint)
		{
			--sCount;
			return false;
		};
	}

	/// Verifies that the expected number of asserts were triggered
								~ExpectAssert()
	{
		AssertFailed = mPrevAssertFailed;
		CHECK(sCount == 0);
	}

private:
	// Keeps track of number of asserts that are expected
	inline static atomic<int>	sCount { 0 };

	// Previous assert function
	AssertFailedFunction		mPrevAssertFailed;
};

#endif // JPH_ENABLE_ASSERTS
