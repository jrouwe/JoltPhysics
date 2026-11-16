// Jolt Physics Library (https://github.com/jrouwe/JoltPhysics)
// SPDX-FileCopyrightText: 2026 Jorrit Rouwe
// SPDX-License-Identifier: MIT

#include <TestFramework.h>

#include <Window/ApplicationWindowWeb.h>

JPH_SUPPRESS_WARNINGS_STD_BEGIN
#include <emscripten.h>
#include <emscripten/html5.h>
JPH_SUPPRESS_WARNINGS_STD_END

// Suspend the WASM code until the browser is ready to render the next frame (requires JSPI or ASYNCIFY)
EM_ASYNC_JS(void, sWaitForAnimationFrame, (), {
	await new Promise(resolve => requestAnimationFrame(resolve));
});

void ApplicationWindowWeb::Initialize(const char *inTitle)
{
	emscripten_set_window_title(inTitle);

	UpdateCanvasSize();
}

void ApplicationWindowWeb::UpdateCanvasSize()
{
	// Get the size of the canvas on the page
	double css_width, css_height;
	if (emscripten_get_element_css_size(GetCanvasSelector(), &css_width, &css_height) != EMSCRIPTEN_RESULT_SUCCESS)
		return;
	mDevicePixelRatio = emscripten_get_device_pixel_ratio();

	// Render at the native resolution of the screen
	int width = max(int(css_width * mDevicePixelRatio), 1);
	int height = max(int(css_height * mDevicePixelRatio), 1);
	if (width != mWindowWidth || height != mWindowHeight)
	{
		emscripten_set_canvas_element_size(GetCanvasSelector(), width, height);
		OnWindowResized(width, height);
	}
}

void ApplicationWindowWeb::MainLoop(RenderCallback inRenderCallback)
{
	// Note that we don't use emscripten_set_main_loop because we want the application to keep its regular structure (Application::Run returns when the application quits).
	// Instead we suspend the WASM code every frame to give control back to the browser.
	for (;;)
	{
		sWaitForAnimationFrame();

		UpdateCanvasSize();

		if (!inRenderCallback())
			return;
	}
}
