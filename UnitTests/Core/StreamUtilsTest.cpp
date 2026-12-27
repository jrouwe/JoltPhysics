// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include "UnitTestFramework.h"
#include <Jolt/Physics/Collision/PhysicsMaterialSimple.h>
#include <Jolt/Core/StreamUtils.h>
#include <Jolt/Core/StreamWrapper.h>

TEST_SUITE("StreamUtilsTest")
{
	TEST_CASE("TestRestoreTruncatedObjectReference")
	{
		// Reading a reference from a truncated stream should result in an error and not in a null reference
		stringstream data;
		StreamInWrapper stream_in(data);
		StreamUtils::IDToObjectMap<PhysicsMaterial> map;
		Result<Ref<PhysicsMaterial>> result = StreamUtils::RestoreObjectReference<PhysicsMaterial>(stream_in, map);
		CHECK(result.HasError());
		CHECK(map.empty());
	}

	TEST_CASE("TestSaveRestoreObjectReference")
	{
		Ref<PhysicsMaterial> material = new PhysicsMaterialSimple("Test", Color::sRed);

		// Save null, a new object and an existing object
		stringstream data;
		StreamOutWrapper stream_out(data);
		StreamUtils::ObjectToIDMap<PhysicsMaterial> to_id;
		StreamUtils::SaveObjectReference<PhysicsMaterial>(stream_out, nullptr, &to_id);
		StreamUtils::SaveObjectReference<PhysicsMaterial>(stream_out, material, &to_id);
		StreamUtils::SaveObjectReference<PhysicsMaterial>(stream_out, material, &to_id);

		// Restore the same objects
		StreamInWrapper stream_in(data);
		StreamUtils::IDToObjectMap<PhysicsMaterial> to_object;
		Result<Ref<PhysicsMaterial>> result = StreamUtils::RestoreObjectReference<PhysicsMaterial>(stream_in, to_object);
		CHECK(result.IsValid());
		CHECK(result.Get() == nullptr);
		result = StreamUtils::RestoreObjectReference<PhysicsMaterial>(stream_in, to_object);
		CHECK(result.IsValid());
		Ref<PhysicsMaterial> material_out = result.Get();
		CHECK(strcmp(material_out->GetDebugName(), "Test") == 0);
		result = StreamUtils::RestoreObjectReference<PhysicsMaterial>(stream_in, to_object);
		CHECK(result.IsValid());
		CHECK(result.Get() == material_out);
	}
}
