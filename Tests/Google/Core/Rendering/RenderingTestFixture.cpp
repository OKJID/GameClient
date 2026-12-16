/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "RenderingTestFixture.h"
#include <cstdlib>
#include <filesystem>
#include <string>
#include <stb_image_write.h>
#ifdef SAGE_USE_SDL3
#include <SDL3/SDL.h>
#endif

#include "WW3D2/Renderer.h"
#include "WW3D2/camera.h"
#include "WW3D2/scene.h"
#include "WW3D2/surfaceclass.h"
#include "WW3D2/texture.h"
#include "WW3D2/ww3d.h"
#include "WWMath/wwmath.h"

#ifdef RTS_ZEROHOUR
static const char ImageFolder[] = "z_RenderTest";
#else
static const char ImageFolder[] = "g_RenderTest";
#endif

CameraClass *RenderingTest::s_camera = nullptr;
#ifdef SAGE_USE_SDL3
extern SDL_Window *TheSDL3Window;
SDL_Window *RenderingTest::s_window = nullptr;
#else
HWND RenderingTest::s_window = nullptr;
#endif

namespace
{
// GenOnline @feature bobtista 15/12/2026 bgfx delivers screenshot pixels from a later frame, so the capture waits for them.
struct PendingPixels
{
	bool done = false;
	unsigned int width = 0;
	unsigned int height = 0;
	std::vector<unsigned char> bgra;
};

void receivePixels(void *context, unsigned int width, unsigned int height, const unsigned char *bgra)
{
	PendingPixels *pending = static_cast<PendingPixels *>(context);
	pending->done = true;
	if (bgra != nullptr)
	{
		pending->width = width;
		pending->height = height;
		pending->bgra.assign(bgra, bgra + static_cast<size_t>(width) * height * 4);
	}
}
} // namespace

void RenderingTest::SetUpTestSuite()
{
	// Borderless, so that the window is as large as the back buffer.
#ifdef SAGE_USE_SDL3
	// GenOnline @feature bobtista 15/12/2026 A hidden SDL window keeps the bgfx swapchain off screen.
	ASSERT_TRUE(SDL_Init(SDL_INIT_VIDEO));
	s_window = SDL_CreateWindow("RenderingTest", Width, Height, SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS);
	TheSDL3Window = s_window;
#else
	s_window = CreateWindowA("STATIC", "RenderingTest", WS_POPUP, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandle(nullptr), nullptr);
#endif
	ASSERT_NE(s_window, nullptr);
	WWMath::Init();
	// GenOnline @feature bobtista 15/12/2026 The bgfx post effects tint the scene, so the tests turn them off.
#ifdef _WIN32
	_putenv_s("GGC_BGFX_NO_POSTFX", "1");
#else
	setenv("GGC_BGFX_NO_POSTFX", "1", 1);
#endif
	ASSERT_EQ(WW3D::Init(reinterpret_cast<HWND>(s_window)), WW3D_ERROR_OK);
	// GenOnline @bugfix bobtista 15/12/2026 Bias the screen UVs only on the fixed function pipeline, as W3DDisplay does.
	WW3D::Set_Screen_UV_Bias(!Renderer::Has_Shader_Pipeline());
	// Thumbnails need an asset manager.
	WW3D::Set_Thumbnail_Enabled(false);
	ASSERT_EQ(WW3D::Set_Render_Device(0, Width, Height, 32, TRUE), WW3D_ERROR_OK);
	// capture() reads 32-bit pixels.
	const WW3DFormat format = Renderer::Get_Back_Buffer_Format();
	ASSERT_TRUE(format == WW3D_FORMAT_X8R8G8B8 || format == WW3D_FORMAT_A8R8G8B8);

	s_camera = NEW_REF(CameraClass, ());
	Matrix3D transform;
	transform.Look_At(Vector3(0.0f, -12.0f, 6.0f), Vector3(0.0f, 0.0f, 0.0f), 0.0f);
	s_camera->Set_Transform(transform);
	s_camera->Set_View_Plane(DEG_TO_RADF(50.0f), DEG_TO_RADF(50.0f));
	s_camera->Set_Clip_Planes(1.0f, 100.0f);

	std::filesystem::create_directory(ImageFolder);
}

void RenderingTest::TearDownTestSuite()
{
	REF_PTR_RELEASE(s_camera);
	WW3D::Shutdown();
	WWMath::Shutdown();
#ifdef SAGE_USE_SDL3
	SDL_DestroyWindow(s_window);
	TheSDL3Window = nullptr;
	SDL_Quit();
#else
	DestroyWindow(s_window);
#endif
	s_window = nullptr;
}

void RenderingTest::SetUp()
{
	ASSERT_EQ(WW3D::Begin_Render(true, true, Vector3(0.0f, 0.0f, 0.0f)), WW3D_ERROR_OK);
	m_rendering = true;
}

void RenderingTest::TearDown()
{
	if (m_rendering)
	{
		WW3D::End_Render(false);
	}
}

void RenderingTest::clear(unsigned int color)
{
	const Vector3 rgb((color >> 16 & 0xFF) / 255.0f, (color >> 8 & 0xFF) / 255.0f, (color & 0xFF) / 255.0f);
	Renderer::Clear(true, false, rgb);
}

void RenderingTest::render(std::initializer_list<RenderObjClass *> objects)
{
	SimpleSceneClass *scene = NEW_REF(SimpleSceneClass, ());
	scene->Set_Ambient_Light(Vector3(1.0f, 1.0f, 1.0f));
	for (RenderObjClass *object : objects)
	{
		scene->Add_Render_Object(object);
	}
	EXPECT_EQ(WW3D::Render(scene, s_camera), WW3D_ERROR_OK);
	REF_PTR_RELEASE(scene);
}

TextureClass *RenderingTest::createTexture(int width, int height, const std::function<unsigned int(int x, int y)> &color)
{
	SurfaceClass *surface = NEW_REF(SurfaceClass, (width, height, WW3D_FORMAT_A8R8G8B8));
	int pitch = 0;
	unsigned char *bits = static_cast<unsigned char *>(surface->Lock(&pitch));
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			reinterpret_cast<unsigned int *>(bits + y * pitch)[x] = color(x, y);
		}
	}
	surface->Unlock();
	TextureClass *texture = NEW_REF(TextureClass, (surface, MIP_LEVELS_1));
	REF_PTR_RELEASE(surface);
	return texture;
}

void RenderingTest::capture()
{
	ASSERT_TRUE(m_rendering);
	const std::string imageName = (std::filesystem::path(ImageFolder) / ::testing::UnitTest::GetInstance()->current_test_info()->name()).string() + "_" + std::to_string(m_captures++) + ".png";
	// GenOnline @feature bobtista 15/12/2026 D3D copies the back buffer after the frame. bgfx asks for the frame's pixels
	// before it ends and delivers them a few frames later.
	PendingPixels pending;
	const bool requested = Renderer::Request_Screen_Shot_Pixels(receivePixels, &pending);
	WW3D::End_Render(false);
	m_rendering = false;
	std::vector<unsigned char> bgra;
	int pitch = Width * 4;
	if (requested)
	{
		for (int frame = 0; frame < 8 && !pending.done; ++frame)
		{
			ASSERT_EQ(WW3D::Begin_Render(false, false, Vector3(0.0f, 0.0f, 0.0f)), WW3D_ERROR_OK);
			WW3D::End_Render(false);
		}
		ASSERT_TRUE(pending.done) << "bgfx did not deliver the screenshot";
		ASSERT_EQ(pending.width, static_cast<unsigned int>(Width));
		ASSERT_EQ(pending.height, static_cast<unsigned int>(Height));
		bgra.swap(pending.bgra);
	}
	else
	{
		RenderImage image;
		ASSERT_TRUE(Renderer::Capture_Back_Buffer_Image(0, image));
		ASSERT_EQ(image.Width, static_cast<unsigned int>(Width));
		ASSERT_EQ(image.Height, static_cast<unsigned int>(Height));
		pitch = image.Pitch;
		bgra.swap(image.Bytes);
	}
	std::vector<unsigned char> rgb;
	rgb.reserve(Width * Height * 3);
	for (int y = 0; y < Height; ++y)
	{
		const unsigned int *row = reinterpret_cast<const unsigned int *>(bgra.data() + static_cast<size_t>(y) * pitch);
		for (int x = 0; x < Width; ++x)
		{
			const unsigned int color = row[x] & 0x00ffffff;
			m_pixels[y * Width + x] = color;
			rgb.push_back(static_cast<unsigned char>(color >> 16));
			rgb.push_back(static_cast<unsigned char>(color >> 8));
			rgb.push_back(static_cast<unsigned char>(color));
		}
	}
	EXPECT_NE(stbi_write_png(imageName.c_str(), Width, Height, 3, rgb.data(), Width * 3), 0) << imageName;
	ASSERT_EQ(WW3D::Begin_Render(true, true, Vector3(0.0f, 0.0f, 0.0f)), WW3D_ERROR_OK);
	m_rendering = true;
}
