// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2021 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <Jolt/Jolt.h>

#include <Jolt/Core/LinearCurve.h>
#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#include <Jolt/ObjectStream/TypeDeclarations.h>

JPH_NAMESPACE_BEGIN

JPH_IMPLEMENT_SERIALIZABLE_NON_VIRTUAL(LinearCurve::Point)
{
	JPH_ADD_ATTRIBUTE(Point, mX)
	JPH_ADD_ATTRIBUTE(Point, mY)
}

JPH_IMPLEMENT_SERIALIZABLE_NON_VIRTUAL(LinearCurve)
{
	JPH_ADD_ATTRIBUTE(LinearCurve, mPoints)
}

float LinearCurve::GetValue(float inX) const
{
	if (mPoints.empty())
		return 0.0f;

	Points::const_iterator i2 = std::lower_bound(mPoints.begin(), mPoints.end(), inX, [](const Point &inPoint, float inValue) { return inPoint.mX < inValue; });

	if (i2 == mPoints.begin())
		return mPoints.front().mY;
	else if (i2 == mPoints.end())
		return mPoints.back().mY;

	Points::const_iterator i1 = i2 - 1;
	float y = i1->mY + (inX - i1->mX) * (i2->mY - i1->mY) / (i2->mX - i1->mX);

	// Round off can place the interpolated value slightly outside of the range spanned by the two points (e.g. below 0 when the curve goes to 0), so clamp it
	return Clamp(y, min(i1->mY, i2->mY), max(i1->mY, i2->mY));
}

void LinearCurve::SaveBinaryState(StreamOut &inStream) const
{
	inStream.Write(mPoints);
}

void LinearCurve::RestoreBinaryState(StreamIn &inStream)
{
	inStream.Read(mPoints);
}

JPH_NAMESPACE_END
