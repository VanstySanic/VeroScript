// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// Present to a desktop window using the selected SDL3 graphics driver.
int main()
{
	VS::Platform::Service platform = VS::Platform::Service::Create("sdl3");
	VS::Graphics::Service graphics = VS::Graphics::Service::Create("sdl3");
	VS::Graphics::Device device = graphics.CreateDevice("");
	VS::Platform::Window window = platform.CreateWindowForGraphics("VeroScript Graphics", 800, 500, true, device.GetDriver());
	VS::Graphics::Surface surface = device.CreateSurface(window);
	bool running = true;
	while (running)
	{
		VS::Platform::Event input = platform.WaitEvent(16);
		if (input.Type == VS::Platform::EventType::Quit || (input.WindowId == window.GetId() && input.Type == VS::Platform::EventType::CloseRequested))
		{
			running = false;
		}
		if (running)
		{
			device.Present(surface, 0.12, 0.20, 0.32, 1.0);
		}
	}
	device.WaitIdle();
	surface.Close();
	window.Close();
	device.Close();
	platform.CollectRetired();
	return 0;
}
