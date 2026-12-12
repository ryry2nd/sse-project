#include <engine/Engine.hpp>
#include <glm/glm.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <string>
#include <random>

#include <SDL3/SDL_events.h>

#include <ExApi.hpp>
#include <Meshes.hpp>
#include <MathTest.hpp>
#include <FooTest.hpp>
#include <Object.hpp>
#include <SuperFloat.hpp>

using namespace Engine;
using namespace Engine::Rendering;
using namespace Engine::Helper;
using namespace Engine::Logging;
using namespace Engine::Input;

using namespace ObjectSpace;

namespace Ex3 {
std::string MODULE_PATH_PARENT;
std::string MODULE_ID_PARENT;
std::string MODULE_PATH;
std::string MODULE_ID;

#define res ExApi::res
#define ratio ExApi::ratio

JitFunction exitModule;
JitFunction setLoader;
Engine::Rendering::Window *win = nullptr;
Engine::Rendering::FrameBuffer *fbo = nullptr;
Engine::Rendering::Font *font = nullptr;

static Object debugMat;
static Object fboMat;
static Object fpsMat;

static CameraStruct cam;
static Buff *camBuff;

glm::vec3 camPos;
glm::vec3 camRot;

#define SPEED 10.0f
#define SPRINT 100.0f

#include <boost/multiprecision/cpp_int.hpp>


void setup3() {
	win->setMode(Window::WindowMode::WindowedMouseMode);
	camPos = glm::vec3(0.0f, 0.0f, 3.0f);
	camRot = glm::vec3(0.0f, 0.0f, 0.0f);

	cam.proj = cameraGetProj(res);
	cam.view = cameraGetView(camPos, camRot);

	auto test = boost::multiprecision::cpp_int(2);

	test <<= 1000;

	info("The cpp int is {}", test.str());


	Shader *debugVectorShader = createShader((MODULE_PATH_PARENT + "/shaders/debugVector").c_str());
	Shader *tex2dShader = createShader((MODULE_PATH_PARENT + "/shaders/tex2d").c_str());

	std::vector<Vert> vertsflat;
	std::vector<Ind> indsflat;

	camBuff = createBuff(Buff::Type::Uniform, Buff::Frequency::Dynamic, sizeof(CameraStruct), &cam);

	debugMat.mat[0].shader = debugVectorShader;
	debugMat.mat[0].meshType = InternalParams::MeshTypes::Lines;
	debugMat.mat[0].idxCount = 6;
	debugMat.mat[0].ubo[0] = camBuff;
	debugMat.mesh[0] = nullptr;

	std::vector<Vert> vertsfbo;
	std::vector<Ind> indsfbo;

	auto build2DFace = Module::getFunction("com.ryan.std", "build2DFace");

	Module::runFunction<void>("com.ryan.std", build2DFace, &vertsfbo, &indsfbo, glm::vec2(1, 1), glm::vec3(0, 0, 1), glm::vec2(0, 1), glm::vec2(1, 0));

	Mesh *fboMesh = createMesh(vertsfbo.data(), vertsfbo.size(), indsfbo.data(), indsfbo.size());

	vertsfbo.clear();
	indsfbo.clear();

	Module::runFunction<void>("com.ryan.std", build2DFace, &vertsfbo, &indsfbo, glm::vec2(1, 1), glm::vec3(0, 0, 1), glm::vec2(0, 0), glm::vec2(1, 1));

	Mesh *flatMesh = createMesh(vertsfbo.data(), vertsfbo.size(), indsfbo.data(), indsfbo.size());

	glm::mat4 fboMpv = fboMPV(res);
	Buff *fboBuff = createBuff(Rendering::Buff::Type::Uniform, Rendering::Buff::Frequency::Dynamic, sizeof(glm::mat4), &fboMpv);
	fboMat.mat[0].shader = tex2dShader;
	fboMat.mat[0].ubo[0] = fboBuff;
	fboMat.mat[0].images[0] = fbo->getColorImage();
	fboMat.mat[0].settings |= Material::EnableClear;
	fboMat.mesh[0] = fboMesh;
}

void loop3() {
	win->update();
	win->clearBackground();
	fbo->update();
	fbo->clearBackground();

	// float deltaTime = win->getDeltaTime();

	// win->setBackgroundColor({117.0f / 255.0f, 201.0f / 255.0f, 241.0f / 255.0f, 1.0f});

	// static auto start = RenderTarget::getCurrTime();

	// auto end = RenderTarget::getCurrTime();

	// if (end - start > 100) {
	// 	float fps = win->getFPS();
	// 	Surface fpstexsurf;
	// 	font->RenderText(std::format("{:.2f}", fps).c_str(), glm::vec4(1.0f, 1.0f, 1.0f, 1.0f), &fpstexsurf);
	// 	Image *fpsimg = fpsMat.mat[0].images[0];
	// 	fpsimg->clearTransparent();
	// 	fpsimg->updateImage(&fpstexsurf);

	// 	#define fpsScale 40
	// 	glm::mat4 fpsMpv = fboMPV(res, {0, res.y - fpsScale, 0.5}, {(fpsimg->getWidth() / fpsimg->getHeight()) * fpsScale, fpsScale});
	// 	fpsMat.mat[0].ubo[0]->write(0, sizeof(glm::mat4), &fpsMpv);

	// 	start = RenderTarget::getCurrTime();
	// }


	// int numKeys;
	// const bool *keystates = Rendering::Window::getKeystates(numKeys);

	// float speed;
	// if (keystates[SDL_SCANCODE_LSHIFT]) {
	// 	speed = SPRINT;
	// }
	// else {
	// 	speed = SPEED;
	// }

	// // movement
	// if (keystates[SDL_SCANCODE_W])
	// {
	// 	camPos += -(getForwardVector(camRot) * deltaTime * speed);
	// }
	// if (keystates[SDL_SCANCODE_S])
	// {
	// 	camPos += (getForwardVector(camRot) * deltaTime * speed);
	// }

	// if (keystates[SDL_SCANCODE_D])
	// {
	// 	camPos += -(getRightVector(camRot) * deltaTime * speed);
	// }
	// if (keystates[SDL_SCANCODE_A])
	// {
	// 	camPos += (getRightVector(camRot) * deltaTime * speed);
	// }

	// if (keystates[SDL_SCANCODE_SPACE])
	// {
	// 	camPos += (getDownVector(camRot) * deltaTime * speed);
	// }
	// if (keystates[SDL_SCANCODE_LCTRL])
	// {
	// 	camPos += -(getDownVector(camRot) * deltaTime * speed);
	// }

	// cam.view = cameraGetView(camPos, camRot);
	// camBuff->write(0, sizeof(CameraStruct), &cam);

	debugMat.draw(fbo);
	// for (Chunk & c : chunks) {
	// 	c.draw(fbo);
	// }
	fboMat.draw(win);
	// fpsMat.draw(win);
	win->swapBuffer();
}

void event3(Event *event) {
	auto type = event->type;
	auto dt = win->getDeltaTime();
	if (type == EventType::KeyDown) {
		auto key = event->key;
		if (key == SDLK_ESCAPE) {
			Module::runFunction<void>("com.ryan.example", exitModule);
			return;
		}
	}
	// if (type == EventType::MouseMove)
	// 	rotateCamera(dt, &camRot, {event->mouse.xrel, event->mouse.yrel}, 0.1f);
}

void shutdown3() {
	// removeBuff(camBuff);
	// debugMat.clear();
	// fboMat.clear();
	// fpsMat.clear();
}

extern "C" void setup() {
	MODULE_ID = Engine::Module::getCurrentRunning();
	MODULE_PATH = Engine::Module::idToPath(MODULE_ID.c_str());

	const char* path = Module::runFunction<const char*>(
		"com.ryan.example",
		Module::getFunction("com.ryan.example", "get_path")
	);

	const char* id = Module::runFunction<const char*>(
		"com.ryan.example",
		Module::getFunction("com.ryan.example", "get_id")
	);

	MODULE_PATH_PARENT = path ? path : "";
	MODULE_ID_PARENT = id ? id : "";

	exitModule = Module::getFunction("com.ryan.example", "exitModule");
	setLoader  = Module::getFunction("com.ryan.example", "setLoader");

	win = Module::runFunction<Window*>("com.ryan.example", Module::getFunction("com.ryan.example", "getWin"));
	fbo = Module::runFunction<FrameBuffer*>("com.ryan.example", Module::getFunction("com.ryan.example", "getFbo"));
	font = Module::runFunction<Font*>("com.ryan.example", Module::getFunction("com.ryan.example", "getFont"));

	ExApi::Loader e;
	e.setup = (void *)&setup3;
	e.loop = (void *)&loop3;
	e.event = (void *)&event3;
	e.shutdown = (void *)&shutdown3;

	Module::runFunction<void>("com.ryan.example", setLoader, 3, e);
}
}