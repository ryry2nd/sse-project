#include <engine/Engine.hpp>
#include <glm/glm.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <string>

#include <ExApi.hpp>
#include <Meshes.hpp>
#include <MathTest.hpp>
#include <FooTest.hpp>
#include <Object.hpp>
#include "CustomMath.hpp"
#include "BigObjects.hpp"

using namespace Engine;
using namespace Engine::Rendering;
using namespace Engine::Helper;
using namespace Engine::Logging;
using namespace Engine::Input;

using namespace ObjectSpace;
using namespace BigObjects;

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

static Object fboMat;
static Object fpsMat;

static Camera cam;

static Shader *bigShader;
static Image *bigImage;
static Mesh *bigMesh;

std::vector<std::unique_ptr<BigObjects::Singularity>> bigObjects;

const static Bigint SPEED = 10.0f;
static Bigint sprint = 100.0f;

Surface *icon;


void setup3() {
	sprint = 100.0f;
	win->setMode(Window::WindowMode::WindowedMouseMode);

	Shader *tex2dShader = createShader((MODULE_PATH_PARENT + "/shaders/tex2d").c_str());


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

	glm::mat4 fpsMpv = fboMPV(res, {0, res.y - 100, 0.5}, {100, 100});
	Buff *fpsBuff = createBuff(Rendering::Buff::Type::Uniform, Rendering::Buff::Frequency::Dynamic, sizeof(glm::mat4), &fpsMpv);
	Image *fpsimg = createImage(ImageSettings::tex());
	fpsMat.mat[0].shader = tex2dShader;
	fpsMat.mat[0].ubo[0] = fpsBuff;
	fpsMat.mat[0].images[0] = fpsimg;
	fpsMat.mat[0].settings |= Material::EnableClear;
	fpsMat.mesh[0] = flatMesh;

	bigShader = createShader((MODULE_PATH + "/shaders/bigObject").c_str());
	bigImage = createImage(icon);
	bigMesh = createMesh(Objects::cubeVertices, Objects::vertCount, Objects::cubeIndices, Objects::indexCount);
	cam = Camera();

	Bigint pos = Bigint::getHoweverManyDigits(0);
	cam.position.x += pos;
	cam.position.z -= Bigint(10);
	cam.rotation.y += 180;

	std::unique_ptr<BigObjects::Singularity> tmp;

	tmp = std::make_unique<BigObjects::Singularity>(bigMesh, bigImage, bigShader);
	tmp->position.x += pos;
	bigObjects.push_back(std::move(tmp));

	tmp = std::make_unique<BigObjects::Singularity>(bigMesh, bigImage, bigShader);
	tmp->position.x -= Bigint(10);
	tmp->position.x += pos;
	bigObjects.push_back(std::move(tmp));

	tmp = std::make_unique<BigObjects::Singularity>(bigMesh, bigImage, bigShader);
	tmp->position.x += Bigint(10);
	tmp->position.x += pos;
	bigObjects.push_back(std::move(tmp));

	tmp = std::make_unique<BigObjects::Singularity>(bigMesh, bigImage, bigShader);
	tmp->position.x -= Bigint("150000000000");
	tmp->position.x += pos;
	std::get<2>(tmp->meshes[0]) = glm::vec3(1392700000.0f);
	bigObjects.push_back(std::move(tmp));

	tmp = std::make_unique<BigObjects::Singularity>(bigMesh, bigImage, bigShader);
	tmp->position.y -= Bigint("6378000");
	tmp->position.x += pos;
	std::get<2>(tmp->meshes[0]) = glm::vec3(12742000.0f);
	bigObjects.push_back(std::move(tmp));

	int size = 11;
	for (int i = 0; i < size; i++) {
		auto lineObject = std::make_unique<BigObjects::Singularity>(bigMesh, bigImage, bigShader);
		lineObject->position.z = lineObject->position.z + Bigint(10 * (i+1));
		lineObject->position.x = lineObject->position.x + pos;
		bigObjects.push_back(std::move(lineObject));
	}
}

void loop3() {
	win->update();
	win->clearBackground();
	fbo->update();
	fbo->clearBackground();

	float deltaTime = win->getDeltaTime();

	// win->setBackgroundColor({117.0f / 255.0f, 201.0f / 255.0f, 241.0f / 255.0f, 1.0f});

	static auto start = RenderTarget::getCurrTime();

	auto end = RenderTarget::getCurrTime();

	if (end - start > 100) {
		float fps = win->getFPS();
		Surface fpstexsurf;
		font->RenderText(std::format("{:.2f}", fps).c_str(), glm::vec4(1.0f, 1.0f, 1.0f, 1.0f), &fpstexsurf);
		Image *fpsimg = fpsMat.mat[0].images[0];
		fpsimg->clearTransparent();
		fpsimg->updateImage(&fpstexsurf);

		#define fpsScale 40
		glm::mat4 fpsMpv = fboMPV(res, {0, res.y - fpsScale, 0.5}, {(fpsimg->getWidth() / fpsimg->getHeight()) * fpsScale, fpsScale});
		fpsMat.mat[0].ubo[0]->write(0, sizeof(glm::mat4), &fpsMpv);

		start = RenderTarget::getCurrTime();
	}


	int numKeys;
	const bool *keystates = Rendering::Window::getKeystates(numKeys);

	Bigint speed;
	if (keystates[KEY_SCANCODE_LSHIFT]) {
		speed = sprint;
	}
	else {
		speed = SPEED;
	}

	// movement
	BigVec3 forward = BigVec3(cam.getForwardVector() * deltaTime) * speed;
	BigVec3 right   = BigVec3(cam.getRightVector() * deltaTime) * speed;
	BigVec3 down    = BigVec3(cam.getDownVector() * deltaTime) * speed;

	if (keystates[KEY_SCANCODE_W])
		cam.position -= forward;

	if (keystates[KEY_SCANCODE_S])
		cam.position += forward;

	if (keystates[KEY_SCANCODE_D])
		cam.position -= right;

	if (keystates[KEY_SCANCODE_A])
		cam.position += right;

	if (keystates[KEY_SCANCODE_SPACE])
		cam.position += down;

	if (keystates[KEY_SCANCODE_LCTRL])
		cam.position -= down;

	for (auto & c : bigObjects) {
		c->Update(win);
	}
	for (auto & c : bigObjects) {
		c->Draw(fbo, cam);
	}
	fboMat.draw(win);
	fpsMat.draw(win);
	win->swapBuffer();
}

void event3(Event *event) {
	auto type = event->type;
	auto dt = win->getDeltaTime();
	if (type == EventType::KeyDown) {
		auto key = event->key;
		if (key == KEY_EVENT_ESCAPE) {
			Module::runFunction<void>("com.ryan.example", exitModule);
			return;
		}
		if (key == KEY_EVENT_Z)
			sprint *= 10;
		if (key == KEY_EVENT_X)
			sprint /= 10;
	}
	if (type == EventType::MouseMove)
		cam.rotateCamera({event->mouse.xrel, event->mouse.yrel}, dt);
}

void shutdown3() {
	fboMat.clear();
	bigObjects.clear();
	removeShader(bigShader);
	removeImage(bigImage);
	removeMesh(bigMesh);
	fpsMat.clear();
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
	icon = Module::runFunction<Surface*>("com.ryan.example", Module::getFunction("com.ryan.example", "get_icon"));

	ExApi::Loader e;
	e.setup = (void *)&setup3;
	e.loop = (void *)&loop3;
	e.event = (void *)&event3;
	e.shutdown = (void *)&shutdown3;

	Module::runFunction<void>("com.ryan.example", setLoader, 3, e);
}
}
