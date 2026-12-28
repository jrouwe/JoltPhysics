// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include "NoAddressOf.h"
#include <Jolt/Core/Result.h>

TEST_SUITE("ResultTest")
{
	TEST_CASE("TestResultSelfAssignment")
	{
		// Note that we assign through a reference to avoid compiler warnings about self assignment
		Result<String> valid;
		valid.Set("This is a result that is long enough to be allocated on the heap");
		Result<String> &valid_ref = valid;
		valid = valid_ref;
		CHECK(valid.IsValid());
		CHECK(valid.Get() == "This is a result that is long enough to be allocated on the heap");
		valid = std::move(valid_ref);
		CHECK(valid.IsValid());
		CHECK(valid.Get() == "This is a result that is long enough to be allocated on the heap");

		Result<String> error;
		error.SetError("This is an error that is long enough to be allocated on the heap");
		Result<String> &error_ref = error;
		error = error_ref;
		CHECK(error.HasError());
		CHECK(error.GetError() == "This is an error that is long enough to be allocated on the heap");
		error = std::move(error_ref);
		CHECK(error.HasError());
		CHECK(error.GetError() == "This is an error that is long enough to be allocated on the heap");
	}

	TEST_CASE("TestNoAddressOf")
	{
		const NoAddressOf value(1);

		Result<NoAddressOf> result;
		result.Set(value);
		CHECK(result.Get().mValue == 1);
		result.Set(NoAddressOf(2));
		CHECK(result.Get().mValue == 2);

		// Copy / move constructor
		Result<NoAddressOf> result2(result);
		CHECK(result2.Get().mValue == 2);
		Result<NoAddressOf> result3(std::move(result2));
		CHECK(result3.Get().mValue == 2);

		// Copy / move assignment
		Result<NoAddressOf> result4;
		result4.SetError("Error");
		result4 = result;
		CHECK(result4.Get().mValue == 2);
		result.Set(value);
		result4 = std::move(result);
		CHECK(result4.Get().mValue == 1);
	}
}
