// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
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
}
