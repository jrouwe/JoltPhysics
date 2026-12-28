// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

/// A class that doesn't allow taking its address with operator &.
/// Classes like Microsoft's ComPtr overload this operator with a version that has side effects (it releases the object),
/// so containers should use std::addressof or pointer arithmetic instead. A container that uses operator & on this class will not compile.
class NoAddressOf
{
public:
	explicit			NoAddressOf(int inValue) : mValue(inValue)				{ }

	void				operator & () const = delete;

	bool				operator == (const NoAddressOf &inRHS) const			{ return mValue == inRHS.mValue; }
	bool				operator != (const NoAddressOf &inRHS) const			{ return mValue != inRHS.mValue; }

	uint64				GetHash() const											{ return Hash<int> { } (mValue); }

	int					mValue;
};
