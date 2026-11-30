// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#pragma once

#include <Window/ApplicationWindow.h>

/// Main window when running in a web browser, renders to a HTML canvas
class ApplicationWindowWeb : public ApplicationWindow
{
public:
	/// Initialize the window
	virtual void					Initialize(const char *inTitle) override;

	/// Enter the main loop and keep rendering frames until the application quits
	virtual void					MainLoop(RenderCallback inRenderCallback) override;

	/// CSS selector of the canvas that we render to
	const char *					GetCanvasSelector() const			{ return "#canvas"; }

	/// Ratio between canvas pixels and CSS pixels
	double							GetDevicePixelRatio() const			{ return mDevicePixelRatio; }

private:
	/// Resize the canvas to match its size on the page
	void							UpdateCanvasSize();

	double							mDevicePixelRatio = 1.0;
};
