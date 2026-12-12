/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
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

#if defined(GGC_RENDER_BACKEND_BGFX)

#include "surfaceclass.h"
#include "texture.h"
#include "textureloader.h"
#include "bitmaphandler.h"
#include "WWMath/vector2i.h"
#include "WWMath/vector3.h"
#include "colorspace.h"
#include "WWLib/bound.h"
#include <cstring>

void Convert_Pixel(Vector3 &rgb, const SurfaceClass::SurfaceDescription &sd, const unsigned char * pixel);
void Convert_Pixel(unsigned char * pixel,const SurfaceClass::SurfaceDescription &sd, const Vector3 &rgb);

namespace
{
	bool Is_Block_Compressed_Format(WW3DFormat format)
	{
		return format == WW3D_FORMAT_DXT1 ||
			format == WW3D_FORMAT_DXT2 ||
			format == WW3D_FORMAT_DXT3 ||
			format == WW3D_FORMAT_DXT4 ||
			format == WW3D_FORMAT_DXT5;
	}

	bool Can_Store_CPU_Surface_Data(unsigned width, unsigned height, WW3DFormat format)
	{
		return width != 0 &&
			height != 0 &&
			format != WW3D_FORMAT_UNKNOWN &&
			!Is_Block_Compressed_Format(format) &&
			::Get_Bytes_Per_Pixel(format) != 0;
	}

	int Clamp_Coord(int value, unsigned limit)
	{
		if (value < 0)
		{
			return 0;
		}
		if (value > int(limit))
		{
			return int(limit);
		}
		return value;
	}
}

SurfaceClass::SurfaceClass(unsigned width, unsigned height, WW3DFormat format):
	D3DSurface(nullptr),
	SurfaceFormat(format),
	CPULockActive(false),
	TextureOwner(nullptr),
	TextureOwnerLevel(0)
{
	WWASSERT(width);
	WWASSERT(height);
	Allocate_CPU_Surface(width, height, format);
}

SurfaceClass::SurfaceClass(const char *filename):
	D3DSurface(nullptr),
	SurfaceFormat(WW3D_FORMAT_UNKNOWN),
	CPULockActive(false),
	TextureOwner(nullptr),
	TextureOwnerLevel(0)
{
	ImageData.Format = WW3D_FORMAT_UNKNOWN;
	ImageData.Width = 0;
	ImageData.Height = 0;
	ImageData.Pitch = 0;
	const bool loaded = TextureLoader::Load_Surface_Image_Immediate(filename, WW3D_FORMAT_UNKNOWN, false, ImageData);
	WWASSERT_PRINT(loaded, "SurfaceClass(filename): CPU surface image load failed");
	if (loaded)
	{
		SurfaceFormat = ImageData.Format;
	}
}

SurfaceClass::SurfaceClass(IDirect3DSurface8 *d3d_surface)	:
	D3DSurface(nullptr),
	SurfaceFormat(WW3D_FORMAT_UNKNOWN),
	CPULockActive(false),
	TextureOwner(nullptr),
	TextureOwnerLevel(0)
{
	ImageData.Format = WW3D_FORMAT_UNKNOWN;
	ImageData.Width = 0;
	ImageData.Height = 0;
	ImageData.Pitch = 0;
	WWASSERT_PRINT(d3d_surface == nullptr, "SurfaceClass(IDirect3DSurface8*): bgfx has no D3D surfaces");
}

SurfaceClass::SurfaceClass(const SurfaceImageData &image):
	D3DSurface(nullptr),
	SurfaceFormat(image.Format),
	CPULockActive(false),
	TextureOwner(nullptr),
	TextureOwnerLevel(0)
{
	WWASSERT(Can_Store_CPU_Surface_Data(image.Width, image.Height, image.Format));
	const unsigned row_size = image.Width * ::Get_Bytes_Per_Pixel(image.Format);
	WWASSERT(image.Pitch >= row_size);
	WWASSERT(image.Data.size() >= size_t(image.Pitch) * image.Height);

	ImageData.Format = image.Format;
	ImageData.Width = image.Width;
	ImageData.Height = image.Height;
	ImageData.Pitch = row_size;
	ImageData.Data.resize(size_t(row_size) * image.Height);
	for (unsigned row = 0; row < image.Height; ++row)
	{
		memcpy(&ImageData.Data[row * row_size], &image.Data[row * image.Pitch], row_size);
	}
}

SurfaceClass::~SurfaceClass()
{
	if (TextureOwner != nullptr)
	{
		TextureOwner->Release_Ref();
		TextureOwner = nullptr;
	}
}

void SurfaceClass::Allocate_CPU_Surface(unsigned width, unsigned height, WW3DFormat format)
{
	ImageData.Format = format;
	ImageData.Width = width;
	ImageData.Height = height;
	ImageData.Pitch = 0;
	ImageData.Data.clear();
	if (!Can_Store_CPU_Surface_Data(width, height, format))
	{
		WWASSERT_PRINT(false, "SurfaceClass: bgfx CPU surfaces cannot store this format");
		return;
	}
	ImageData.Pitch = width * ::Get_Bytes_Per_Pixel(format);
	ImageData.Data.assign(size_t(ImageData.Pitch) * height, 0);
}

void SurfaceClass::Attach_Texture_Level_Owner(TextureClass *texture, unsigned level)
{
	if (TextureOwner != texture)
	{
		if (TextureOwner != nullptr)
		{
			TextureOwner->Release_Ref();
		}
		TextureOwner = texture;
		if (TextureOwner != nullptr)
		{
			TextureOwner->Add_Ref();
		}
	}
	TextureOwnerLevel = level;
}

void SurfaceClass::Get_Description(SurfaceDescription &surface_desc)
{
	surface_desc.Format = ImageData.Format;
	surface_desc.Width = ImageData.Width;
	surface_desc.Height = ImageData.Height;
}

unsigned int SurfaceClass::Get_Bytes_Per_Pixel()
{
	return ::Get_Bytes_Per_Pixel(ImageData.Format);
}

SurfaceClass::LockedSurfacePtr SurfaceClass::Lock(int *pitch)
{
	if (ImageData.Data.empty())
	{
		*pitch = 0;
		return nullptr;
	}
	*pitch = ImageData.Pitch;
	CPULockActive = true;
	return static_cast<LockedSurfacePtr>(&ImageData.Data[0]);
}

SurfaceClass::LockedSurfacePtr SurfaceClass::Lock(int *pitch, const Vector2i &min, const Vector2i &max)
{
	if (ImageData.Data.empty())
	{
		*pitch = 0;
		return nullptr;
	}
	*pitch = ImageData.Pitch;
	CPULockActive = true;
	return static_cast<LockedSurfacePtr>(&ImageData.Data[0] + min.J * ImageData.Pitch + min.I * ::Get_Bytes_Per_Pixel(ImageData.Format));
}

void SurfaceClass::Unlock()
{
	if (!CPULockActive)
	{
		return;
	}
	CPULockActive = false;
	if (TextureOwner != nullptr)
	{
		TextureOwner->Update_Surface_Level_From_Surface(TextureOwnerLevel, ImageData);
	}
}

void SurfaceClass::Clear()
{
	if (ImageData.Data.empty())
	{
		return;
	}
	int pitch;
	Lock(&pitch);
	memset(&ImageData.Data[0], 0, ImageData.Data.size());
	Unlock();
}

void SurfaceClass::Copy(const unsigned char *other)
{
	if (ImageData.Data.empty())
	{
		return;
	}
	Copy(other, ImageData.Width * ::Get_Bytes_Per_Pixel(ImageData.Format));
}

void SurfaceClass::Copy(const unsigned char *other, unsigned pitch)
{
	if (ImageData.Data.empty() || other == nullptr)
	{
		return;
	}
	const unsigned row_size = ImageData.Width * ::Get_Bytes_Per_Pixel(ImageData.Format);
	int lock_pitch;
	unsigned char *mem = static_cast<unsigned char *>(Lock(&lock_pitch));
	for (unsigned i = 0; i < ImageData.Height; i++)
	{
		memcpy(mem, &other[i * pitch], row_size);
		mem += lock_pitch;
	}
	Unlock();
}

void SurfaceClass::Copy(const Vector2i &min, const Vector2i &max, const unsigned char *other)
{
	if (ImageData.Data.empty())
	{
		return;
	}
	const unsigned size = ::Get_Bytes_Per_Pixel(ImageData.Format);
	int pitch;
	unsigned char *mem = static_cast<unsigned char *>(Lock(&pitch, min, max));
	const int dx = max.I - min.I;
	for (int i = min.J; i < max.J; i++)
	{
		memcpy(mem, &other[(i * ImageData.Width + min.I) * size], size * dx);
		mem += pitch;
	}
	Unlock();
}

unsigned char *SurfaceClass::CreateCopy(int *width,int *height,int*size,bool flip)
{
	if (ImageData.Data.empty())
	{
		*width = 0;
		*height = 0;
		*size = 0;
		return nullptr;
	}
	const unsigned mysize = ::Get_Bytes_Per_Pixel(ImageData.Format);
	*width = ImageData.Width;
	*height = ImageData.Height;
	*size = mysize;

	unsigned char *other = W3DNEWARRAY unsigned char [ImageData.Height * ImageData.Width * mysize];
	const unsigned char *mem = &ImageData.Data[0];
	for (unsigned i = 0; i < ImageData.Height; i++)
	{
		if (flip)
		{
			memcpy(&other[(ImageData.Height - i - 1) * ImageData.Width * mysize], mem, mysize * ImageData.Width);
		}
		else
		{
			memcpy(&other[i * ImageData.Width * mysize], mem, mysize * ImageData.Width);
		}
		mem += ImageData.Pitch;
	}
	return other;
}

void SurfaceClass::Copy(
	unsigned int dstx, unsigned int dsty,
	unsigned int srcx, unsigned int srcy,
	unsigned int width, unsigned int height,
	const SurfaceClass *other)
{
	WWASSERT(other);
	WWASSERT(width);
	WWASSERT(height);

	if (ImageData.Data.empty() || other->ImageData.Data.empty())
	{
		return;
	}

	const SurfaceImageData &src = other->ImageData;
	const int src_right = Clamp_Coord(int(srcx + width), src.Width);
	const int src_bottom = Clamp_Coord(int(srcy + height), src.Height);
	const int dst_right = Clamp_Coord(int(dstx + width), ImageData.Width);
	const int dst_bottom = Clamp_Coord(int(dsty + height), ImageData.Height);
	int copy_width = src_right - int(srcx);
	int copy_height = src_bottom - int(srcy);
	if (dst_right - int(dstx) < copy_width)
	{
		copy_width = dst_right - int(dstx);
	}
	if (dst_bottom - int(dsty) < copy_height)
	{
		copy_height = dst_bottom - int(dsty);
	}
	if (copy_width <= 0 || copy_height <= 0)
	{
		return;
	}

	const unsigned dst_bpp = ::Get_Bytes_Per_Pixel(ImageData.Format);
	const unsigned src_bpp = ::Get_Bytes_Per_Pixel(src.Format);
	int pitch;
	unsigned char *dst_bits = static_cast<unsigned char *>(Lock(&pitch));
	unsigned char *dst_ptr = dst_bits + dsty * pitch + dstx * dst_bpp;
	const unsigned char *src_ptr = &src.Data[0] + srcy * src.Pitch + srcx * src_bpp;
	if (ImageData.Format == src.Format)
	{
		for (int row = 0; row < copy_height; ++row)
		{
			memmove(dst_ptr + row * pitch, src_ptr + row * src.Pitch, copy_width * dst_bpp);
		}
	}
	else
	{
		BitmapHandlerClass::Copy_Image(
			dst_ptr,
			copy_width,
			copy_height,
			pitch,
			ImageData.Format,
			const_cast<unsigned char *>(src_ptr),
			copy_width,
			copy_height,
			src.Pitch,
			src.Format,
			nullptr,
			0,
			false);
	}
	Unlock();
}

void SurfaceClass::Stretch_Copy(
	unsigned int dstx, unsigned int dsty, unsigned int dstwidth, unsigned int dstheight,
	unsigned int srcx, unsigned int srcy, unsigned int srcwidth, unsigned int srcheight,
	const SurfaceClass *other)
{
	WWASSERT(other);

	if (ImageData.Data.empty() || other->ImageData.Data.empty())
	{
		return;
	}
	if (dstx + dstwidth > ImageData.Width || dsty + dstheight > ImageData.Height ||
		srcx + srcwidth > other->ImageData.Width || srcy + srcheight > other->ImageData.Height ||
		dstwidth == 0 || dstheight == 0 || srcwidth == 0 || srcheight == 0)
	{
		return;
	}

	const SurfaceImageData &src = other->ImageData;
	const unsigned dst_bpp = ::Get_Bytes_Per_Pixel(ImageData.Format);
	const unsigned src_bpp = ::Get_Bytes_Per_Pixel(src.Format);
	int pitch;
	unsigned char *dst_bits = static_cast<unsigned char *>(Lock(&pitch));
	BitmapHandlerClass::Copy_Image(
		dst_bits + dsty * pitch + dstx * dst_bpp,
		dstwidth,
		dstheight,
		pitch,
		ImageData.Format,
		const_cast<unsigned char *>(&src.Data[0] + srcy * src.Pitch + srcx * src_bpp),
		srcwidth,
		srcheight,
		src.Pitch,
		src.Format,
		nullptr,
		0,
		false);
	Unlock();
}

void SurfaceClass::FindBB(Vector2i *min,Vector2i*max)
{
	if (ImageData.Data.empty())
	{
		return;
	}
	SurfaceDescription sd;
	Get_Description(sd);

	WWASSERT(Has_Alpha(sd.Format));

	int alphabits=Alpha_Bits(sd.Format);
	int mask=0;
	switch (alphabits)
	{
	case 1: mask=1;
		break;
	case 4: mask=0xf;
		break;
	case 8: mask=0xff;
		break;
	}

	int x,y;
	unsigned int size=::Get_Bytes_Per_Pixel(sd.Format);
	Vector2i realmin=*max;
	Vector2i realmax=*min;

	for (y = min->J; y < max->J; y++)
	{
		for (x = min->I; x < max->I; x++)
		{
			const unsigned char *alpha=&ImageData.Data[0]+y*ImageData.Pitch+x*size;
			unsigned char myalpha=alpha[size-1];
			myalpha=(myalpha>>(8-alphabits)) & mask;
			if (myalpha)
			{
				realmin.I = MIN(realmin.I, x);
				realmax.I = MAX(realmax.I, x);
				realmin.J = MIN(realmin.J, y);
				realmax.J = MAX(realmax.J, y);
			}
		}
	}

	*max=realmax;
	*min=realmin;
}

bool SurfaceClass::Is_Transparent_Column(unsigned int column)
{
	if (ImageData.Data.empty())
	{
		return true;
	}
	SurfaceDescription sd;
	Get_Description(sd);

	WWASSERT(column<sd.Width);
	WWASSERT(Has_Alpha(sd.Format));

	int alphabits=Alpha_Bits(sd.Format);
	int mask=0;
	switch (alphabits)
	{
	case 1: mask=1;
		break;
	case 4: mask=0xf;
		break;
	case 8: mask=0xff;
		break;
	}

	unsigned int size=::Get_Bytes_Per_Pixel(sd.Format);

	for (int y = 0; y < (int) sd.Height; y++)
	{
		const unsigned char *alpha=&ImageData.Data[0]+y*ImageData.Pitch+column*size;
		unsigned char myalpha=alpha[size-1];
		myalpha=(myalpha>>(8-alphabits)) & mask;
		if (myalpha)
		{
			return false;
		}
	}

	return true;
}

void SurfaceClass::Get_Pixel(Vector3 &rgb, int x, int y, LockedSurfacePtr pBits, int pitch)
{
	if (ImageData.Data.empty())
	{
		rgb.Set(0, 0, 0);
		return;
	}
	SurfaceDescription sd;
	Get_Description(sd);

	unsigned int bytesPerPixel = ::Get_Bytes_Per_Pixel(sd.Format);
	unsigned char* dst = static_cast<unsigned char *>(pBits) + y * pitch + x * bytesPerPixel;
	Convert_Pixel(rgb,sd,dst);
}

void SurfaceClass::Attach (IDirect3DSurface8 *surface)
{
	WWASSERT_PRINT(surface == nullptr, "SurfaceClass::Attach: bgfx has no D3D surfaces");
	Detach ();
}

void SurfaceClass::Detach ()
{
	D3DSurface = nullptr;
}

void SurfaceClass::Draw_Pixel(const unsigned int x, const unsigned int y, unsigned int color,
	unsigned int bytesPerPixel, LockedSurfacePtr pBits, int pitch)
{
	unsigned char* dst = static_cast<unsigned char*>(pBits) + y * pitch + x * bytesPerPixel;
	memcpy(dst, &color, bytesPerPixel);
}

void SurfaceClass::Draw_H_Line(const unsigned int y, const unsigned int x1, const unsigned int x2,
	unsigned int color, unsigned int bytesPerPixel, LockedSurfacePtr pBits, int pitch)
{
	unsigned char* row = static_cast<unsigned char*>(pBits) + y * pitch;

	for (unsigned int x = x1; x <= x2; ++x)
	{
		unsigned char* dst = row + x * bytesPerPixel;
		memcpy(dst, &color, bytesPerPixel);
	}
}

bool SurfaceClass::Is_Monochrome()
{
	if (ImageData.Data.empty())
	{
		return false;
	}
	unsigned int x,y;
	SurfaceDescription sd;
	Get_Description(sd);

	switch (sd.Format)
	{
		case WW3D_FORMAT_A8L8:
		case WW3D_FORMAT_A8:
		case WW3D_FORMAT_L8:
		case WW3D_FORMAT_A4L4:
			return true;
		case WW3D_FORMAT_UNKNOWN:
		case WW3D_FORMAT_A8P8:
		case WW3D_FORMAT_P8:
		case WW3D_FORMAT_U8V8:
		case WW3D_FORMAT_L6V5U5:
		case WW3D_FORMAT_X8L8V8U8:
			return false;
		default:
			break;
	}

	int size=::Get_Bytes_Per_Pixel(sd.Format);
	const unsigned char *bits=&ImageData.Data[0];

	Vector3 rgb;
	for (y=0; y<sd.Height; y++)
	{
		for (x=0; x<sd.Width; x++)
		{
			Convert_Pixel(rgb,sd,&bits[x*size]);
			if (rgb.X!=rgb.Y || rgb.X!=rgb.Z)
			{
				return false;
			}
		}
		bits+=ImageData.Pitch;
	}

	return true;
}

void SurfaceClass::Hue_Shift(const Vector3 &hsv_shift)
{
	if (ImageData.Data.empty())
	{
		return;
	}
	unsigned int x,y;
	SurfaceDescription sd;
	Get_Description(sd);
	int pitch,size;

	size=::Get_Bytes_Per_Pixel(sd.Format);
	unsigned char *bits=(unsigned char*) Lock(&pitch);

	Vector3 rgb;

	for (y=0; y<sd.Height; y++)
	{
		for (x=0; x<sd.Width; x++)
		{
			Convert_Pixel(rgb,sd,&bits[x*size]);
			Recolor(rgb,hsv_shift);
			rgb.X=Bound(rgb.X,0.0f,1.0f);
			rgb.Y=Bound(rgb.Y,0.0f,1.0f);
			rgb.Z=Bound(rgb.Z,0.0f,1.0f);
			Convert_Pixel(&bits[x*size],sd,rgb);
		}
		bits+=pitch;
	}

	Unlock();
}

#endif
