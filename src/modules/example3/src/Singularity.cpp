#include "BigObjects.hpp"
#include <engine/Engine.hpp>

using namespace BigObjects;
using namespace Rendering;

Singularity::Singularity(Mesh *mesh, Image *img, Shader *shader) {
	meshes.push_back(std::make_tuple(glm::vec3(0), glm::vec3(0), glm::vec3(1.0f), mesh));
	pms.shader = shader;
	pms.images[0] = img;
	pms.ubo[0] = createBuff(Buff::Type::Uniform, Buff::Frequency::Dynamic, sizeof(glm::mat4), nullptr);
	pms.ubo[1] = createBuff(Buff::Type::Uniform, Buff::Frequency::Dynamic, sizeof(glm::mat4), nullptr);
	pms.ubo[2] = createBuff(Buff::Type::Uniform, Buff::Frequency::Dynamic, sizeof(glm::mat4), nullptr);
	pms.ubo[3] = createBuff(Buff::Type::Uniform, Buff::Frequency::Dynamic, sizeof(float), nullptr);
}

Singularity::~Singularity() {
	for (int i = 0; i < 5; i++) {
		removeBuff(pms.ubo[i]);
	}
}

void Singularity::Update(RenderTarget *win) {
	rotation.y += win->getDeltaTime() / 2;
}

inline Bigint calculateDistanceSquared(const BigVec3 &subtractedPos) {
	return subtractedPos.x * subtractedPos.x +
		subtractedPos.y * subtractedPos.y +
		subtractedPos.z * subtractedPos.z;
}

void Singularity::Draw(RenderTarget *win, Camera &cam) {
	const static Bigint universe = Bigint("880000000000000000000000000");
	BigVec3 tempLocalPosition = cam.convertToLocal(getTruePos());

	if (!exceedsUniverse && (bigAbs(tempLocalPosition.x) > universe ||
		bigAbs(tempLocalPosition.y) > universe ||
		bigAbs(tempLocalPosition.z) > universe))
		return;

	Bigint distanceSquared = calculateDistanceSquared(tempLocalPosition);

	glm::vec3 newPos;

	float floatTransform;

	if (distanceSquared > Bigint(10000 * 10000))
	{
		// Engine::Logging::info("{}", distanceSquared.str());
		// return;
		Bigint distance = distanceSquared.sqrt();
		Bigint transform = distance * Bigint(0.1f) + Bigint(0.1f);
		newPos = (tempLocalPosition / transform).toFloatVec3();
		floatTransform = transform.toFloat();

		if (std::isinf(floatTransform) || floatTransform < 0.00001f)
			return;
	}
	else
	{
		floatTransform = 1;
		newPos = tempLocalPosition.toFloatVec3();
	}

	glm::mat4 baseMatrix(1.0f);
	baseMatrix = glm::translate(baseMatrix, newPos);
	baseMatrix = glm::rotate(baseMatrix, rotation.x, glm::vec3(1, 0, 0));
	baseMatrix = glm::rotate(baseMatrix, rotation.y, glm::vec3(0, 1, 0));
	baseMatrix = glm::rotate(baseMatrix, rotation.z, glm::vec3(0, 0, 1));

	Bigint passedNear;
	Bigint passedFar;
	float clampedNear, clampedFar;

	if (distanceSquared < Bigint(100000LL * 100000LL))
	{
		passedNear = Bigint(0.1);
		passedFar = Bigint(100000);
		clampedNear = 0.0f;
		clampedFar = 0.5f;
	}
	else if (distanceSquared < Bigint(10000000000) * Bigint(10000000000))
	{
		passedNear = Bigint(100000);
		passedFar = Bigint(10000000000);
		clampedNear = 0.5f;
		clampedFar = 0.7f;
	}
	else
	{
		passedNear = Bigint(10000000000);
		passedFar = Bigint("1000000000000000000000000000");
		clampedNear = 0.7f;
		clampedFar = 0.999999f;
	}

	for (auto &m : meshes)
	{
		glm::vec3 posOffset = std::get<0>(m);
		glm::vec3 rotOffset = std::get<1>(m);
		glm::vec3 sclOffset = std::get<2>(m);
		Mesh *mesh = std::get<3>(m);

		glm::mat4 uModel = glm::translate(baseMatrix, posOffset / floatTransform);
		uModel = glm::rotate(uModel, rotOffset.x, glm::vec3(1, 0, 0));
		uModel = glm::rotate(uModel, rotOffset.y, glm::vec3(0, 1, 0));
		uModel = glm::rotate(uModel, rotOffset.z, glm::vec3(0, 0, 1));
		uModel = glm::scale(uModel, sclOffset / floatTransform);

		float mappedDepth = glm::clamp((((Bigint(glm::length(glm::vec3(uModel[3])) * floatTransform) - passedNear) / (passedFar - passedNear)) * (clampedFar - clampedNear) + clampedNear).toFloat(), clampedNear, clampedFar);

		auto uView = cam.getViewMatrix();
		auto uProj = cam.getProjectionMatrix(win->getRes());

		pms.ubo[0]->write(0, sizeof(glm::mat4), &uModel);
		pms.ubo[1]->write(0, sizeof(glm::mat4), &uView);
		pms.ubo[2]->write(0, sizeof(glm::mat4), &uProj);
		pms.ubo[3]->write(0, sizeof(float), &mappedDepth);

		draw(win, mesh, &pms);
	}
}
