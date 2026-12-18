#include "Rendering.hpp"

#include <memory>
#include <limits>
#include <cstdlib>

GLenum toGL(ImageSettings::Filter f)
{
	switch (f)
	{
		case ImageSettings::Filter::Nearest: return GL_NEAREST;
		case ImageSettings::Filter::Linear: return GL_LINEAR;
		case ImageSettings::Filter::NearestMipmapNearest: return GL_NEAREST_MIPMAP_NEAREST;
		case ImageSettings::Filter::LinearMipmapNearest: return GL_LINEAR_MIPMAP_NEAREST;
		case ImageSettings::Filter::NearestMipmapLinear: return GL_NEAREST_MIPMAP_LINEAR;
		case ImageSettings::Filter::LinearMipmapLinear: return GL_LINEAR_MIPMAP_LINEAR;
	}
	return GL_LINEAR;
}

GLenum toGLNoMip(ImageSettings::Filter f)
{
	switch (f)
	{
		case ImageSettings::Filter::NearestMipmapNearest:
		case ImageSettings::Filter::NearestMipmapLinear:
		case ImageSettings::Filter::Nearest:
			return GL_NEAREST;

		case ImageSettings::Filter::LinearMipmapNearest:
		case ImageSettings::Filter::LinearMipmapLinear:
		case ImageSettings::Filter::Linear:
			return GL_LINEAR;
	}
	return GL_LINEAR;
}

GLenum toGL(ImageSettings::WrapMode w)
{
	switch (w)
	{
		case ImageSettings::WrapMode::Repeat: return GL_REPEAT;
		case ImageSettings::WrapMode::ClampToEdge: return GL_CLAMP_TO_EDGE;
		case ImageSettings::WrapMode::ClampToBorder: return GL_CLAMP_TO_BORDER;
		case ImageSettings::WrapMode::MirroredRepeat: return GL_MIRRORED_REPEAT;
	}
	return GL_REPEAT;
}

GLenum toGL(ImageSettings::CompareMode m)
{
	switch (m)
	{
		case ImageSettings::CompareMode::None: return GL_NONE;
		case ImageSettings::CompareMode::CompareRefToTexture: return GL_COMPARE_REF_TO_TEXTURE;
	}
	return GL_NONE;
}

GLenum toGL(ImageSettings::CompareFunc f)
{
	switch (f)
	{
		case ImageSettings::CompareFunc::LessEqual: return GL_LEQUAL;
		case ImageSettings::CompareFunc::GreaterEqual: return GL_GEQUAL;
		case ImageSettings::CompareFunc::Less: return GL_LESS;
		case ImageSettings::CompareFunc::Greater: return GL_GREATER;
		case ImageSettings::CompareFunc::Equal: return GL_EQUAL;
		case ImageSettings::CompareFunc::NotEqual: return GL_NOTEQUAL;
		case ImageSettings::CompareFunc::Always: return GL_ALWAYS;
		case ImageSettings::CompareFunc::Never: return GL_NEVER;
	}
	return GL_LEQUAL;
}

void APIImage::setupObject(Surface* surface, ImageSettings settings)
{
	SCOPE("Rendering::OpenGL::Image::setupObject");

	if (!surface)
	{
		spdlog::critical("Surface is null");
		std::exit(1);
	}

	if (surface->width == 0 || surface->height == 0 ||
		surface->pixels.size() !=
			static_cast<std::size_t>(surface->width) * surface->height)
	{
		spdlog::critical("Surface has invalid dimensions or pixel data");
		std::exit(1);
	}

	glGenTextures(1, &textureID);
	glGenSamplers(1, &samplerID);

	glBindTexture(GL_TEXTURE_2D, textureID);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	glTexImage2D(
		GL_TEXTURE_2D,
		0,
		GL_RGBA8,
		static_cast<GLsizei>(surface->width),
		static_cast<GLsizei>(surface->height),
		0,
		GL_RGBA,
		GL_UNSIGNED_BYTE,
		surface->pixels.data()
	);

	if (settings.useMip)
	{
		useMip = true;
		glGenerateMipmap(GL_TEXTURE_2D);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, settings.baseLevel);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, settings.maxLevel);

		glSamplerParameteri(samplerID, GL_TEXTURE_MIN_FILTER, toGL(settings.minFilter));
	}
	else
	{
		glSamplerParameteri(samplerID, GL_TEXTURE_MIN_FILTER, toGLNoMip(settings.minFilter));
	}

	if (settings.useLOD)
	{
		glSamplerParameterf(samplerID, GL_TEXTURE_MIN_LOD, settings.minLOD);
		glSamplerParameterf(samplerID, GL_TEXTURE_MAX_LOD, settings.maxLOD);
		glSamplerParameterf(samplerID, GL_TEXTURE_LOD_BIAS, settings.lodBias);
	}

	glSamplerParameteri(samplerID, GL_TEXTURE_MAG_FILTER, toGLNoMip(settings.magFilter));
	glSamplerParameteri(samplerID, GL_TEXTURE_WRAP_S, toGL(settings.wrapS));
	glSamplerParameteri(samplerID, GL_TEXTURE_WRAP_T, toGL(settings.wrapT));
	glSamplerParameteri(samplerID, GL_TEXTURE_WRAP_R, toGL(settings.wrapR));
	glSamplerParameteri(samplerID, GL_TEXTURE_COMPARE_MODE, toGL(settings.compareMode));
	glSamplerParameteri(samplerID, GL_TEXTURE_COMPARE_FUNC, toGL(settings.compareFunc));

	glSamplerParameterf(samplerID, GL_TEXTURE_MAX_ANISOTROPY_EXT, settings.maxAnisotropy);
	glSamplerParameterfv(samplerID, GL_TEXTURE_BORDER_COLOR, settings.borderColor);

	imageSizes = glm::vec2(surface->width, surface->height);
}

APIImage::APIImage(Surface* surface, ImageSettings settings) RUN_IN_STATIC_THREAD
{
	SCOPE("Rendering::OpenGL::Image::create");

	setupObject(surface, settings);
} END_STATIC_THREAD

APIImage::APIImage(glm::vec2 size, ImageSettings settings) RUN_IN_STATIC_THREAD
{
	SCOPE("Rendering::OpenGL::Image::create");

	if (size.x <= 0 || size.y <= 0 ||
		size.x > static_cast<float>(std::numeric_limits<Uint32>::max()) ||
		size.y > static_cast<float>(std::numeric_limits<Uint32>::max()))
	{
		spdlog::critical("Invalid blank image dimensions");
		std::exit(1);
	}

	Surface blank(
		static_cast<Uint32>(size.x),
		static_cast<Uint32>(size.y)
	);

	Surface::fillSurf(&blank, Pixel{0, 0, 0, 0});
	setupObject(&blank, settings);
} END_STATIC_THREAD

APIImage::~APIImage() RUN_IN_STATIC_THREAD
{
	SCOPE("Rendering::OpenGL::Image::destroy");

	if (textureID != 0)
		glDeleteTextures(1, &textureID);

	if (samplerID != 0)
		glDeleteSamplers(1, &samplerID);
} END_STATIC_THREAD

void APIImage::clearTransparent() RUN_IN_STATIC_THREAD
{
	SCOPE("Rendering::OpenGL::Image::clearTransparent");

	if (textureID == 0)
		return;

	const GLubyte clearColor[4] = {0, 0, 0, 0};
	glClearTexImage(textureID, 0, GL_RGBA, GL_UNSIGNED_BYTE, clearColor);

	if (useMip)
		glGenerateTextureMipmap(textureID);

	const GLenum err = glGetError();
	if (err != GL_NO_ERROR)
		spdlog::error("clearTransparent GL error: 0x{:x}", err);
} END_STATIC_THREAD

void APIImage::updateImage(const Surface* surface) RUN_IN_STATIC_THREAD
{
	SCOPE("Rendering::OpenGL::Image::update");

	if (!surface || textureID == 0)
		return;

	if (surface->width == 0 || surface->height == 0 ||
		surface->pixels.size() !=
			static_cast<std::size_t>(surface->width) * surface->height)
	{
		spdlog::error("Cannot update image: invalid surface dimensions or pixel data");
		return;
	}

	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, textureID);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

	if (surface->width != static_cast<Uint32>(imageSizes.x) ||
		surface->height != static_cast<Uint32>(imageSizes.y))
	{
		glTexImage2D(
			GL_TEXTURE_2D,
			0,
			GL_RGBA8,
			static_cast<GLsizei>(surface->width),
			static_cast<GLsizei>(surface->height),
			0,
			GL_RGBA,
			GL_UNSIGNED_BYTE,
			surface->pixels.data()
		);

		imageSizes = glm::vec2(surface->width, surface->height);
	}
	else
	{
		glTexSubImage2D(
			GL_TEXTURE_2D,
			0,
			0,
			0,
			static_cast<GLsizei>(surface->width),
			static_cast<GLsizei>(surface->height),
			GL_RGBA,
			GL_UNSIGNED_BYTE,
			surface->pixels.data()
		);
	}

	if (useMip)
		glGenerateMipmap(GL_TEXTURE_2D);
} END_STATIC_THREAD

APIImage::APIImage(GLuint existingTexture, glm::vec2 size)
{
	SCOPE("Rendering::OpenGL::Image::create");

	if (existingTexture == 0)
	{
		spdlog::error("GlImage: trying to wrap invalid texture (0)");
		std::exit(1);
	}

	textureID = existingTexture;
	imageSizes = size;
}

extern "C" API_EXPORT std::unique_ptr<Image> createImageFromSurface(
	Surface* surface, ImageSettings settings)
{
	return std::make_unique<APIImage>(surface, settings);
}

extern "C" API_EXPORT std::unique_ptr<Image> createImageFromSize(
	glm::vec2 size, ImageSettings settings)
{
	return std::make_unique<APIImage>(size, settings);
}
