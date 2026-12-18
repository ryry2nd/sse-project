#include "Rendering.hpp"

#define ENTRY_POINT "main"

void compileShader(std::vector<Uint32> data, GLuint shader)
{
	glShaderBinary(
		1,
		&shader,
		GL_SHADER_BINARY_FORMAT_SPIR_V_ARB,
		data.data(),
		data.size() * sizeof(Uint32)
	);

	glSpecializeShaderARB(
		shader,
		ENTRY_POINT,
		0,
		nullptr,
		nullptr
	);

	GLint success = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
	if (!success) {
		char log[1024];
		glGetShaderInfoLog(shader, 1024, nullptr, log);
		spdlog::critical("SPIR-V shader failed: {}", log);
		std::exit(1);
	}
}

APIShader::APIShader(const char *path, bool isCompute) RUN_IN_STATIC_THREAD
{
	SCOPE("Rendering::OpenGL::Shader::create");
	this->bisCompute = isCompute;

	id = glCreateProgram();
	if (isCompute) {
		auto compRaw = getRawCompute(path);

		GLuint compute = glCreateShader(GL_COMPUTE_SHADER);

		// ---- load binary files ----
		compileShader(compRaw, compute);

		// ---- link program ----

		glAttachShader(id, compute);
		glLinkProgram(id);

		// Delete shaders; linked into program now and no longer needed
		glDeleteShader(compute);
	}
	else {
		auto [vertRaw, fragRaw] = getRaw(path);

		GLuint vertex = glCreateShader(GL_VERTEX_SHADER);
		GLuint fragment = glCreateShader(GL_FRAGMENT_SHADER);

		// ---- load binary files ----
		compileShader(vertRaw, vertex);
		compileShader(fragRaw, fragment);

		// ---- link program ----

		glAttachShader(id, vertex);
		glAttachShader(id, fragment);
		glLinkProgram(id);

		// Delete shaders; linked into program now and no longer needed
		glDeleteShader(vertex);
		glDeleteShader(fragment);
	}
} END_STATIC_THREAD

APIShader::~APIShader() RUN_IN_STATIC_THREAD
{
	SCOPE("Rendering::OpenGL::Shader::destroy");
	if (id != 0)
		glDeleteProgram(id);
} END_STATIC_THREAD

extern "C" API_EXPORT std::unique_ptr<Shader> createShader(const char *path, bool isCompute) {
    return std::make_unique<APIShader>(path, isCompute);
}
