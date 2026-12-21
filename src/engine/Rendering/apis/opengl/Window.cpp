#include "Rendering.hpp"

#include <SDL3/SDL_video.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_init.h>

#define MAJOR_VERSION 4
#define MINOR_VERSION 6

APIWindow::APIWindow(glm::vec2 res, const char *name, Uint32 flags, Uint32 aa, Uint8 mode, int vsync)
{
	SCOPE("Rendering::OpenGL::Window::create");
	window = static_cast<SDL_Window *>(_create_window(res, name, flags | SDL_WINDOW_OPENGL, aa, mode));
	// this does what it says
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, MAJOR_VERSION);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, MINOR_VERSION);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

	spdlog::info("Setting OpenGl version to {}.{}", MAJOR_VERSION, MINOR_VERSION);

	#ifdef DEBUG
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
	#endif

	// this makes the opengl content
	glContext = SDL_GL_CreateContext(window);
	if (!glContext)
	{
		spdlog::critical("SDL_GL_CreateContext Error: {}", SDL_GetError());
		SDL_DestroyWindow(window);
		SDL_Quit();
		std::exit(1);
	}

	if (!gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress))
	{
		spdlog::critical("Failed to initialize GLAD");
		SDL_GL_DestroyContext(glContext);
		SDL_DestroyWindow(window);
		SDL_Quit();
		std::exit(1);
	}

	#ifdef TRACY
	TracyGpuContext;
	#endif

	#ifdef DEBUG
	glEnable(GL_DEBUG_OUTPUT);
	glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);

	glDebugMessageCallback(
		[](GLenum source, GLenum type, GLuint id, GLenum severity,
		GLsizei length, const GLchar* message, const void* userParam)
		{
			spdlog::critical("OPENGL DEBUG [{}]: {}", id, message);
			std::exit(1);
		},
		nullptr
	);

	#endif

	glViewport(0, 0, res.x, res.y);
	SDL_GL_SetSwapInterval(vsync);
	// this turns on all the cool opengl settings that probably should be the default
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_MULTISAMPLE);
	glEnable(GL_STENCIL_TEST);
	glEnable(GL_PROGRAM_POINT_SIZE);
	glDepthFunc(GL_LESS); // or GL_LEQUAL
	glDepthMask(GL_TRUE); // enable writing to depth buffer
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
}

void APIWindow::setBackgroundColor(glm::vec4 color) {
	SCOPE("Rendering::OpenGL::Window::setBackgroundColor");
	glClearColor(color.r, color.g, color.b, color.a);
}

void APIWindow::clearBackground()
{
	SCOPE("Rendering::OpenGL::Window::clearBackground");
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

#ifdef TRACY
#include <tracy/TracyOpenGL.hpp>
#define GPUCOLLECT TracyGpuCollect;
#else
#define GPUCOLLECT
#endif


void APIWindow::swapBuffer()
{
	GPUCOLLECT;
	{
	SCOPE("Rendering::OpenGL::Window::swapBuffer");
	SDL_GL_SwapWindow(window);
	}
}

void APIWindow::updateScreenRes()
{
	SCOPE("Rendering::OpenGL::Window::updateRes");
	int width, height;
	SDL_GetWindowSize(window, &width, &height);
	res = glm::vec2(width, height);
	glViewport(0, 0, res.x, res.y);
}

void APIWindow::setWindow() {
	SCOPE("Rendering::OpenGL::Window::setWindow");
	SDL_GL_MakeCurrent(window, glContext);
}

void APIWindow::setMode(Uint8 mode) {
	_setMode(window, mode);
}

void APIWindow::setIcon(Surface *surf) {
	_setIcon(window, surf);
}

APIWindow::~APIWindow()
{
	SCOPE("Rendering::OpenGL::Window::delete");
	SDL_GL_DestroyContext(glContext);
	_destroyWindow(window);
}

extern "C" API_EXPORT std::unique_ptr<Window> _createWindow(glm::vec2 res, const char *name, Uint32 flags, Uint32 aa, Uint8 mode, int vsync) {
    return std::make_unique<APIWindow>(res, name, flags, aa, mode, vsync);
}
