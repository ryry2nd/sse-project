#include "Rendering.hpp"

#include <engine/Rendering/Rendering.hpp>

#include "../internal/DrawAgnostic.hpp"
#include "engine/Rendering/FrameBuffer.hpp"

inline GLenum convertMeshType(InternalParams::MeshTypes meshType) {
	switch (meshType)
	{
		case InternalParams::MeshTypes::Points:     return GL_POINTS;
		case InternalParams::MeshTypes::Lines:      return GL_LINES;
		case InternalParams::MeshTypes::Triangles:  return GL_TRIANGLES;
	}
}

#define MESH_CLAMP(mesh, params) \
    (GLsizei)((params.idxCount == 0 || params.idxCount > mesh->getInd() - params.idxFirst) \
    ? mesh->getInd() - params.idxFirst : params.idxCount)
#define MESH_START(mesh, params) (void*)(params.idxFirst * sizeof(uint32_t))

#define DRAW_CALL(mesh, params) \
{ \
	if (!mesh) \
	{ \
		glDrawArrays( \
			convertMeshType(params.meshType), \
			params.idxFirst, params.idxCount \
		); \
	} \
	else \
	{ \
		if (params.instanceCount) \
			glDrawElementsInstanced( \
				convertMeshType(params.meshType), \
				MESH_CLAMP(mesh, params), \
				GL_UNSIGNED_INT, \
				MESH_START(mesh, params), \
				params.instanceCount \
			); \
		else \
			glDrawElements( \
				convertMeshType(params.meshType), \
				MESH_CLAMP(mesh, params), \
				GL_UNSIGNED_INT, \
				MESH_START(mesh, params) \
			); \
	} \
}

#define loadBuffer(buffs, type) \
{ \
	if (!buffs.empty()) \
		for (auto &[binding, buf] : buffs) \
		{ \
			if (!buf) continue; \
			auto glbuf = static_cast<APIBuff*>(buf); \
			GLuint unit = (GLuint)(binding); \
			glBindBufferBase(type, unit, glbuf->getID()); \
		} \
}

#define setImages(images) \
{ \
    if (!images.empty()) \
        for (auto &[binding, img] : images) \
        { \
            if (!img) continue; \
            auto *glimg = static_cast<APIImage*>(img); \
            GLuint unit = (GLuint)(binding); \
            glActiveTexture(GL_TEXTURE0 + unit); \
            glBindTexture(GL_TEXTURE_2D, glimg->getID()); \
            glBindSampler(unit, glimg->getSID()); \
        } \
}

#define setRWImages(images) \
{ \
    if (!images.empty()) \
        for (auto &[binding, img] : images) \
        { \
            if (!img) continue; \
            auto *glimg = static_cast<APIImage*>(img); \
            GLuint unit = static_cast<GLuint>(binding); \
            glBindImageTexture( \
                unit, glimg->getID(), 0, GL_FALSE, 0, \
                GL_READ_WRITE, GL_RGBA8 \
            ); \
        } \
}

extern "C" API_EXPORT void draw(RenderTarget *target, Mesh* mesh, DrawParams* pms, size_t size) RUN_IN_STATIC_THREAD {
	SCOPE("Rendering::OpenGl::Draw");
	InternalParams params;
	combineParams(params, pms, size);

	bool isWindowTarget = false;

	APIWindow* glwin = dynamic_cast<APIWindow*>(target);
	APIFrameBuffer* glFBO = dynamic_cast<APIFrameBuffer*>(target);
	APIShader *glshdr = static_cast<APIShader*>(params.shader);
	APIMesh *glmesh = static_cast<APIMesh*>(mesh);

	if (glwin) {
		isWindowTarget = true;
		glwin->setWindow();
	}
	else if (!glFBO){
		spdlog::error("Target is neither a window or an fbo");
		return;
	}

	if (!params.shader) {
		spdlog::error("Shader program not found");
		return;
	}

	if (params.shader->isCompute()) {
		spdlog::error("Shader given is a compute shader. Please do not put compute shaders into draw calls");
		return;
	}

	glUseProgram(glshdr->getID());

	static GLuint defaultVAO = 0;

	if (!defaultVAO)
		glGenVertexArrays(1, &defaultVAO);

	glBindVertexArray(mesh ? glmesh->getVAO() : defaultVAO);


	// -------------------------
	// 1. TEXTURES
	// -------------------------
	{
	GPUTRACE("Rendering::OpenGl::Draw::Images");
	setImages(params.images);
	}

	{
	GPUTRACE("Rendering::OpenGl::Draw::RWImages");
	setRWImages(params.rwimages);
	}


	// -------------------------
	// 2. BUFFERS Global
	// -------------------------
	{
	GPUTRACE("Rendering::OpenGl::Draw::Buff");
	loadBuffer(params.ubo, GL_UNIFORM_BUFFER);
	loadBuffer(params.ssbo, GL_SHADER_STORAGE_BUFFER);
	}


	{
	GPUTRACE("Rendering::OpenGl::Draw::Settings");
	if (params.settings & InternalParams::EnableClear)
		glEnable(GL_BLEND);
	else
		glDisable(GL_BLEND);

	if (params.settings & InternalParams::DisableCulling)
		glDisable(GL_CULL_FACE);
	else
		glEnable(GL_CULL_FACE);

	if (params.settings & InternalParams::DisableDepth)
		glDisable(GL_DEPTH_TEST);
	else
		glEnable(GL_DEPTH_TEST);
	}



	// -------------------------
	// 4. RENDER TO SCREEN
	// -------------------------

	if (isWindowTarget) {
		GPUTRACE("Rendering::OpenGl::Draw::Screen");
		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glwin->updateScreenRes();
	}

	// -------------------------
	// 3. Render To FBO
	// -------------------------

	else {
		GPUTRACE("Rendering::OpenGl::Draw::FBO");
		glBindFramebuffer(GL_FRAMEBUFFER, glFBO->getID());
		glFBO->updateRes();
	}

	{
	GPUTRACE("Rendering::OpenGl::Draw::FinalCall");
	DRAW_CALL(glmesh, params);

	GLenum err = glGetError();
	if (err != GL_NO_ERROR)
		spdlog::error("draw GL error 0x{:x}", err);

	glBindVertexArray(0);
	}
} END_STATIC_THREAD

extern "C" API_EXPORT void computeCall(ComputeParams *params) RUN_IN_STATIC_THREAD {
	SCOPE("Rendering::OpenGl::ComputeCall");

	bool renderScreen;
	bool renderFBO;
	FrameBuffer *fbo;

	if (!params->shader->isCompute()) {
		spdlog::error("Shader given is not a compute shader. Please do not put regular shaders into compute calls");
		return;
	}

	auto *glshdr = static_cast<APIShader*>(params->shader);

	glUseProgram(glshdr->getID());

	// -------------------------
	// 1. TEXTURES
	// -------------------------
	setRWImages(params->images);

	// -------------------------
	// 2. BUFFERS Global
	// -------------------------
	loadBuffer(params->ubo, GL_UNIFORM_BUFFER);
	loadBuffer(params->ssbo, GL_SHADER_STORAGE_BUFFER);

	glm::vec3 groups = params->groups;

	glDispatchCompute(groups.x, groups.y, groups.z);

	GLenum err = glGetError();
	if (err != GL_NO_ERROR)
		spdlog::error("compute GL error 0x{:x}", err);

	typedef ComputeParams::Outputs Outputs;

	Uint32 barrier = 0;

	if (params->output & Outputs::SSBO)
		barrier |= GL_BUFFER_UPDATE_BARRIER_BIT;
	if(params->output & Outputs::IMAGE)
		barrier |= GL_TEXTURE_FETCH_BARRIER_BIT;

	glMemoryBarrier(barrier);
} END_STATIC_THREAD
