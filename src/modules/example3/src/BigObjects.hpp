#pragma once

#include "CustomMath.hpp"
#include <engine/Engine.hpp>
#include <glm/glm.hpp>
#include <vector>

using namespace Engine;

namespace BigObjects
{
	struct BaseObject
	{
		BigVec3 position;
		glm::vec3 rotation;

		BaseObject() : position(BigVec3()), rotation(glm::vec3(0.0f)) {}
		BaseObject(const BigVec3 &pos, const glm::vec3 &rot) : position(pos), rotation(rot) {}
		~BaseObject();

		// makes the other object the parent to the current object
		void makeParent(BaseObject &other);
		// gets the exact position in the world instead of relative
		BigVec3 getTruePos();
		BaseObject *parent = nullptr;
		std::vector<BaseObject *> children;
		void removeParent();
	};

	#define CAMERA_FOV 90.0f
	#define MOUSE_SENSITIVITY 0.1f
	#define NEAR 0.00001f
	#define FAR 100000.0f

	class Camera : public BaseObject
	{
	public:
		float fov = CAMERA_FOV; // if this number isn't 90 then you got a small wiener (or your zooming in which is chill but only if your zooming in)
		float mouse_sensitivity = MOUSE_SENSITIVITY;
		Camera() : BaseObject() {}
		Camera(BigVec3 &pos, glm::vec3 &rot) : BaseObject(pos, rot) {}
		// takes the cameras rotation into account
		glm::mat4 getViewMatrix() const;
		// do the thing with the projection, but like pass in near and far
		glm::mat4 getProjectionMatrix(glm::vec2 res) const;
		// does all of them projections but in 2d
		glm::mat4 getProjectionMatrix2d(glm::vec2 res) const;
		// it gets the vector right in front
		glm::vec3 getForwardVector() const;
		// it gets the vector to the right
		glm::vec3 getRightVector() const;
		// it gets the vector down
		glm::vec3 getDownVector() const;
		// converts the regular position into the local position relative to the camera
		BigVec3 convertToLocal(const BigVec3 &otherPosition) const;
		// rotates the camera by the event motion
		void rotateCamera(glm::vec2 motion, float deltaTime);
		// the two clip distances
		float near = NEAR;
		float far = FAR;

	private:
		// it gets all them rotation craziness
		glm::mat4 getRotationMatrix() const;
	};

	struct Drawable
	{
		virtual void Draw(Rendering::RenderTarget *, Camera &) = 0;
		virtual void Update(Rendering::RenderTarget *) = 0;
	};

	class Singularity : public Drawable, public BaseObject
	{
	public:
		// run before you setup any object
		Singularity(Rendering::Mesh *, Rendering::Image *, Rendering::Shader *);
		~Singularity();

		// pos, rot, scale, mesh
		std::vector<std::tuple<glm::vec3, glm::vec3, glm::vec3, Rendering::Mesh *>> meshes;

		Rendering::DrawParams pms;

		void Update(Rendering::RenderTarget *) override;
		void Draw(Rendering::RenderTarget *win, Camera &) override;

	private:
		Bigint calculateInverseSquareLaw(const BigVec3 &subtractedPos, const Bigint &intensity) const;
		Bigint calculateDistanceSquared(const BigVec3 &subtractedPos) const;

		const static Bigint near;
		const static Bigint far;
	};
}