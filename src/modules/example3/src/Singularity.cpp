#include "BigObjects.hpp"

using namespace BigObjects;
using namespace Rendering;

const Bigint Singularity::near = Bigint(0.1);
const Bigint Singularity::far = Bigint("1000000000000000000000000000");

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

Bigint Singularity::calculateDistanceSquared(const BigVec3 &subtractedPos) const {
	return subtractedPos.x * subtractedPos.x +
		   subtractedPos.y * subtractedPos.y +
		   subtractedPos.z * subtractedPos.z;
}

void Singularity::Draw(RenderTarget *win, Camera &cam) {
	BigVec3 tempLocalPosition = cam.convertToLocal(getTruePos());
	Bigint distanceSquared = calculateDistanceSquared(tempLocalPosition);

	glm::vec3 newPos;

	Bigint distance = distanceSquared.sqrt();

	Bigint transform;

	if (distance > Bigint(10000))
	{
		transform = distance * Bigint(0.1f) + Bigint(0.1f);
		newPos = (tempLocalPosition / transform).toFloatVec3();
	}
	else
	{
		transform = Bigint(1);
		newPos = tempLocalPosition.toFloatVec3();
	}

	glm::mat4 matrix(1.0f);
	matrix = glm::translate(matrix, newPos);
	matrix = glm::rotate(matrix, rotation.x, glm::vec3(1, 0, 0));
	matrix = glm::rotate(matrix, rotation.y, glm::vec3(0, 1, 0));
	matrix = glm::rotate(matrix, rotation.z, glm::vec3(0, 0, 1));

	float passedTransform = transform.toFloat();
	if (std::isinf(passedTransform))
	{
		passedTransform = 0;
	}

	Bigint passedNear;
	Bigint passedFar;
	float clampedNear, clampedFar;

	if (distance < Bigint(100000))
	{
		passedNear = near;
		passedFar = Bigint(100000);
		clampedNear = 0.0f;
		clampedFar = 0.5f;
	}
	else if (distance < Bigint(10000000000))
	{
		passedNear = Bigint(100000);
		passedFar = Bigint(10000000000);
		clampedNear = 0.5f;
		clampedFar = 0.7f;
	}
	else
	{
		passedNear = Bigint(10000000000);
		passedFar = far;
		clampedNear = 0.7f;
		clampedFar = 0.999999f;
	}

	float mappedDepth;
	float floatTransform = transform.toFloat();

	glm::mat4 uModel;

	bool isInf = std::isinf(floatTransform);
	bool check = floatTransform != 0 && !isInf;

	float floatPassedNear = passedNear.toFloat();
	float floatPassedFar = passedFar.toFloat();

	for (auto &m : meshes)
	{
		glm::vec3 &posOffset = std::get<0>(m);
		glm::vec3 &rotOffset = std::get<1>(m);
		glm::vec3 &sclOffset = std::get<2>(m);
		Mesh *mesh = std::get<3>(m);

		if (check)
		{
			uModel = glm::translate(matrix, posOffset / floatTransform);
			uModel = glm::rotate(uModel, rotOffset.x, glm::vec3(1, 0, 0));
			uModel = glm::rotate(uModel, rotOffset.y, glm::vec3(0, 1, 0));
			uModel = glm::rotate(uModel, rotOffset.z, glm::vec3(0, 0, 1));
			uModel = glm::scale(uModel, sclOffset / floatTransform);
		}
		else
		{
			uModel = matrix;
		}

		if (isInf)
		{
			mappedDepth = glm::clamp(((Bigint(glm::length(glm::vec3(uModel[3]))) * transform - passedNear) / (passedFar - passedNear)).toFloat() * (clampedFar - clampedNear) + clampedNear, clampedNear, clampedFar);
		}
		else
		{
			mappedDepth = glm::clamp(((glm::length(glm::vec3(uModel[3])) * floatTransform - floatPassedNear) / (floatPassedFar - floatPassedNear)) * (clampedFar - clampedNear) + clampedNear, clampedNear, clampedFar);
		}

		auto uView = cam.getViewMatrix();
		auto uProj = cam.getProjectionMatrix(win->getRes());

		pms.ubo[0]->write(0, sizeof(glm::mat4), &uModel);
		pms.ubo[1]->write(0, sizeof(glm::mat4), &uView);
		pms.ubo[2]->write(0, sizeof(glm::mat4), &uProj);
		pms.ubo[3]->write(0, sizeof(float), &mappedDepth);

		draw(win, mesh, &pms);
	}
}