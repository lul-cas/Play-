#include <algorithm>
#include <cassert>
#include <cstring>
#include <map>
#include <optional>
#include <tuple>
#include <vector>
#include <GLES3/gl3.h>

extern "C"
{
	void emscripten_glActiveTexture(GLenum);
	void emscripten_glBindBuffer(GLenum, GLuint);
	void emscripten_glBindBufferBase(GLenum, GLuint, GLuint);
	void emscripten_glBindFramebuffer(GLenum, GLuint);
	void emscripten_glBindTexture(GLenum, GLuint);
	void emscripten_glBindVertexArray(GLuint);
	void emscripten_glBlendColor(GLfloat, GLfloat, GLfloat, GLfloat);
	void emscripten_glBlendEquationSeparate(GLenum, GLenum);
	void emscripten_glBlendFuncSeparate(GLenum, GLenum, GLenum, GLenum);
	void emscripten_glBufferData(GLenum, GLsizeiptr, const void*, GLenum);
	void emscripten_glColorMask(GLboolean, GLboolean, GLboolean, GLboolean);
	void emscripten_glDeleteBuffers(GLsizei, const GLuint*);
	void emscripten_glDeleteFramebuffers(GLsizei, const GLuint*);
	void emscripten_glDeleteProgram(GLuint);
	void emscripten_glDeleteRenderbuffers(GLsizei, const GLuint*);
	void emscripten_glDeleteTextures(GLsizei, const GLuint*);
	void emscripten_glDeleteVertexArrays(GLsizei, const GLuint*);
	void emscripten_glDepthFunc(GLenum);
	void emscripten_glDepthMask(GLboolean);
	void emscripten_glDisable(GLenum);
	void emscripten_glDrawBuffers(GLsizei, const GLenum*);
	void emscripten_glEnable(GLenum);
	void emscripten_glFramebufferRenderbuffer(GLenum, GLenum, GLenum, GLuint);
	void emscripten_glScissor(GLint, GLint, GLsizei, GLsizei);
	void emscripten_glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
	void emscripten_glTexParameteri(GLenum, GLenum, GLint);
	void emscripten_glTexStorage2D(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
	void emscripten_glTexSubImage2D(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*);
	void emscripten_glUseProgram(GLuint);
	void emscripten_glViewport(GLint, GLint, GLsizei, GLsizei);
}

namespace
{
	template <typename... Types>
	using State = std::optional<std::tuple<Types...>>;

	State<GLfloat, GLfloat, GLfloat, GLfloat> g_blendColor;
	State<GLenum, GLenum> g_blendEquation;
	State<GLenum, GLenum, GLenum, GLenum> g_blendFunc;
	State<GLboolean, GLboolean, GLboolean, GLboolean> g_colorMask;
	State<GLenum> g_depthFunc;
	State<GLboolean> g_depthMask;
	State<GLint, GLint, GLsizei, GLsizei> g_scissor;
	State<GLint, GLint, GLsizei, GLsizei> g_viewport;
	State<GLuint> g_program;
	State<GLuint> g_vertexArray;
	State<GLuint> g_arrayBuffer;
	State<GLuint> g_drawFramebuffer;
	State<GLuint> g_readFramebuffer;
	std::map<GLenum, bool> g_capabilities;

	constexpr GLuint MAX_TEXTURE_UNITS = 2;
	GLuint g_textureUnit = 0;
	GLuint g_activeTextureUnit = 0;
	GLuint g_textures[MAX_TEXTURE_UNITS] = {};
	std::vector<std::map<GLenum, GLint>> g_textureParameters;

	constexpr GLuint MAX_UNIFORM_BUFFERS = 2;
	GLuint g_selectedUniformBuffer = 0;
	GLuint g_boundUniformBuffer = 0;
	GLuint g_uniformBuffers[MAX_UNIFORM_BUFFERS] = {};
	std::map<GLuint, std::vector<uint8_t>> g_uniformBufferContents;

	std::map<GLuint, GLuint> g_depthRenderbuffers;

	template <typename... Types>
	bool Update(State<Types...>& state, Types... values)
	{
		auto newState = std::make_tuple(values...);
		if(state == newState) return false;
		state = newState;
		return true;
	}

	void ActivateTextureUnit()
	{
		if(g_activeTextureUnit == g_textureUnit) return;
		g_activeTextureUnit = g_textureUnit;
		emscripten_glActiveTexture(GL_TEXTURE0 + g_textureUnit);
	}

	void ForgetIfDeleted(State<GLuint>& state, GLuint name)
	{
		if(state == std::make_tuple(name)) state.reset();
	}
}

extern "C"
{
	void glActiveTexture(GLenum texture)
	{
		GLuint unit = texture - GL_TEXTURE0;
		assert(unit < MAX_TEXTURE_UNITS);
		g_textureUnit = unit;
	}

	void glBindTexture(GLenum target, GLuint texture)
	{
		assert(target == GL_TEXTURE_2D);
		if(g_textures[g_textureUnit] == texture) return;
		g_textures[g_textureUnit] = texture;
		ActivateTextureUnit();
		emscripten_glBindTexture(target, texture);
	}

	void glTexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void* pixels)
	{
		ActivateTextureUnit();
		emscripten_glTexImage2D(target, level, internalFormat, width, height, border, format, type, pixels);
	}

	void glTexStorage2D(GLenum target, GLsizei levels, GLenum internalFormat, GLsizei width, GLsizei height)
	{
		ActivateTextureUnit();
		emscripten_glTexStorage2D(target, levels, internalFormat, width, height);
	}

	void glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, const void* pixels)
	{
		ActivateTextureUnit();
		emscripten_glTexSubImage2D(target, level, x, y, width, height, format, type, pixels);
	}

	void glTexParameteri(GLenum target, GLenum name, GLint value)
	{
		if(name == GL_TEXTURE_SWIZZLE_R) return;
		auto texture = g_textures[g_textureUnit];
		if(texture == 0) return;
		if(g_textureParameters.size() <= texture) g_textureParameters.resize(texture + 1);
		auto [parameter, inserted] = g_textureParameters[texture].try_emplace(name, value);
		if(!inserted && (parameter->second == value)) return;
		parameter->second = value;
		ActivateTextureUnit();
		emscripten_glTexParameteri(target, name, value);
	}

	void glDeleteTextures(GLsizei count, const GLuint* textures)
	{
		for(GLsizei i = 0; i < count; i++)
		{
			std::replace(std::begin(g_textures), std::end(g_textures), textures[i], 0U);
			if(textures[i] < g_textureParameters.size()) g_textureParameters[textures[i]].clear();
		}
		emscripten_glDeleteTextures(count, textures);
	}

	void glBindBuffer(GLenum target, GLuint buffer)
	{
		if(target == GL_UNIFORM_BUFFER)
		{
			g_selectedUniformBuffer = buffer;
			return;
		}
		assert(target == GL_ARRAY_BUFFER);
		if(Update(g_arrayBuffer, buffer)) emscripten_glBindBuffer(target, buffer);
	}

	void glBindBufferBase(GLenum target, GLuint index, GLuint buffer)
	{
		assert(target == GL_UNIFORM_BUFFER);
		assert(index < MAX_UNIFORM_BUFFERS);
		g_selectedUniformBuffer = buffer;
		if(g_uniformBuffers[index] == buffer) return;
		g_uniformBuffers[index] = buffer;
		g_boundUniformBuffer = buffer;
		emscripten_glBindBufferBase(target, index, buffer);
	}

	void glBufferData(GLenum target, GLsizeiptr size, const void* data, GLenum usage)
	{
		if(target == GL_UNIFORM_BUFFER)
		{
			auto& contents = g_uniformBufferContents[g_selectedUniformBuffer];
			if(data)
			{
				if((contents.size() == size) && !memcmp(contents.data(), data, size)) return;
				auto bytes = reinterpret_cast<const uint8_t*>(data);
				contents.assign(bytes, bytes + size);
			}
			else
			{
				contents.clear();
			}
			if(g_boundUniformBuffer != g_selectedUniformBuffer)
			{
				g_boundUniformBuffer = g_selectedUniformBuffer;
				emscripten_glBindBuffer(target, g_boundUniformBuffer);
			}
		}
		emscripten_glBufferData(target, size, data, usage);
	}

	void glDeleteBuffers(GLsizei count, const GLuint* buffers)
	{
		for(GLsizei i = 0; i < count; i++)
		{
			ForgetIfDeleted(g_arrayBuffer, buffers[i]);
			std::replace(std::begin(g_uniformBuffers), std::end(g_uniformBuffers), buffers[i], 0U);
			if(g_selectedUniformBuffer == buffers[i]) g_selectedUniformBuffer = 0;
			if(g_boundUniformBuffer == buffers[i]) g_boundUniformBuffer = 0;
			g_uniformBufferContents.erase(buffers[i]);
		}
		emscripten_glDeleteBuffers(count, buffers);
	}

	void glBindVertexArray(GLuint vertexArray)
	{
		if(Update(g_vertexArray, vertexArray)) emscripten_glBindVertexArray(vertexArray);
	}

	void glDeleteVertexArrays(GLsizei count, const GLuint* vertexArrays)
	{
		for(GLsizei i = 0; i < count; i++) ForgetIfDeleted(g_vertexArray, vertexArrays[i]);
		emscripten_glDeleteVertexArrays(count, vertexArrays);
	}

	void glUseProgram(GLuint program)
	{
		if(Update(g_program, program)) emscripten_glUseProgram(program);
	}

	void glDeleteProgram(GLuint program)
	{
		ForgetIfDeleted(g_program, program);
		emscripten_glDeleteProgram(program);
	}

	void glBindFramebuffer(GLenum target, GLuint framebuffer)
	{
		bool changed = false;
		if(target != GL_READ_FRAMEBUFFER) changed |= Update(g_drawFramebuffer, framebuffer);
		if(target != GL_DRAW_FRAMEBUFFER) changed |= Update(g_readFramebuffer, framebuffer);
		if(changed) emscripten_glBindFramebuffer(target, framebuffer);
	}

	void glDeleteFramebuffers(GLsizei count, const GLuint* framebuffers)
	{
		for(GLsizei i = 0; i < count; i++)
		{
			ForgetIfDeleted(g_drawFramebuffer, framebuffers[i]);
			ForgetIfDeleted(g_readFramebuffer, framebuffers[i]);
			g_depthRenderbuffers.erase(framebuffers[i]);
		}
		emscripten_glDeleteFramebuffers(count, framebuffers);
	}

	void glFramebufferRenderbuffer(GLenum target, GLenum attachment, GLenum renderbufferTarget, GLuint renderbuffer)
	{
		if((attachment == GL_DEPTH_ATTACHMENT) && g_drawFramebuffer)
		{
			auto& current = g_depthRenderbuffers[std::get<0>(*g_drawFramebuffer)];
			if(current == renderbuffer) return;
			current = renderbuffer;
		}
		emscripten_glFramebufferRenderbuffer(target, attachment, renderbufferTarget, renderbuffer);
	}

	void glDeleteRenderbuffers(GLsizei count, const GLuint* renderbuffers)
	{
		for(GLsizei i = 0; i < count; i++)
		{
			for(auto& [framebuffer, renderbuffer] : g_depthRenderbuffers)
			{
				if(renderbuffer == renderbuffers[i]) renderbuffer = 0;
			}
		}
		emscripten_glDeleteRenderbuffers(count, renderbuffers);
	}

	void glDrawBuffers(GLsizei count, const GLenum* buffers)
	{
		if((count == 1) && (buffers[0] == GL_COLOR_ATTACHMENT0)) return;
		emscripten_glDrawBuffers(count, buffers);
	}

	void glEnable(GLenum capability)
	{
		auto [current, inserted] = g_capabilities.try_emplace(capability, true);
		if(!inserted && current->second) return;
		current->second = true;
		emscripten_glEnable(capability);
	}

	void glDisable(GLenum capability)
	{
		auto [current, inserted] = g_capabilities.try_emplace(capability, false);
		if(!inserted && !current->second) return;
		current->second = false;
		emscripten_glDisable(capability);
	}

	void glBlendColor(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha)
	{
		if(Update(g_blendColor, red, green, blue, alpha)) emscripten_glBlendColor(red, green, blue, alpha);
	}

	void glBlendEquationSeparate(GLenum color, GLenum alpha)
	{
		if(Update(g_blendEquation, color, alpha)) emscripten_glBlendEquationSeparate(color, alpha);
	}

	void glBlendFuncSeparate(GLenum srcColor, GLenum dstColor, GLenum srcAlpha, GLenum dstAlpha)
	{
		if(Update(g_blendFunc, srcColor, dstColor, srcAlpha, dstAlpha)) emscripten_glBlendFuncSeparate(srcColor, dstColor, srcAlpha, dstAlpha);
	}

	void glColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha)
	{
		if(Update(g_colorMask, red, green, blue, alpha)) emscripten_glColorMask(red, green, blue, alpha);
	}

	void glDepthFunc(GLenum function)
	{
		if(Update(g_depthFunc, function)) emscripten_glDepthFunc(function);
	}

	void glDepthMask(GLboolean mask)
	{
		if(Update(g_depthMask, mask)) emscripten_glDepthMask(mask);
	}

	void glScissor(GLint x, GLint y, GLsizei width, GLsizei height)
	{
		if(Update(g_scissor, x, y, width, height)) emscripten_glScissor(x, y, width, height);
	}

	void glViewport(GLint x, GLint y, GLsizei width, GLsizei height)
	{
		if(Update(g_viewport, x, y, width, height)) emscripten_glViewport(x, y, width, height);
	}
}
