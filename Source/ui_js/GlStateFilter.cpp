#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <map>
#include <new>
#include <optional>
#include <tuple>
#include <vector>
#include <GLES3/gl3.h>

extern "C"
{
	void emscripten_glActiveTexture(GLenum);
	void emscripten_glBindBuffer(GLenum, GLuint);
	void emscripten_glBindBufferRange(GLenum, GLuint, GLuint, GLintptr, GLsizeiptr);
	void emscripten_glBindFramebuffer(GLenum, GLuint);
	void emscripten_glBindTexture(GLenum, GLuint);
	void emscripten_glBindVertexArray(GLuint);
	void emscripten_glBlendColor(GLfloat, GLfloat, GLfloat, GLfloat);
	void emscripten_glBlendEquationSeparate(GLenum, GLenum);
	void emscripten_glBlendFuncSeparate(GLenum, GLenum, GLenum, GLenum);
	void emscripten_glBlitFramebuffer(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
	void emscripten_glBufferData(GLenum, GLsizeiptr, const void*, GLenum);
	GLenum emscripten_glCheckFramebufferStatus(GLenum);
	void emscripten_glClear(GLbitfield);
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
	void emscripten_glDrawArrays(GLenum, GLint, GLsizei);
	void emscripten_glDrawBuffers(GLsizei, const GLenum*);
	void emscripten_glEnable(GLenum);
	void emscripten_glEnableVertexAttribArray(GLuint);
	void emscripten_glFramebufferRenderbuffer(GLenum, GLenum, GLenum, GLuint);
	void emscripten_glFramebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint);
	void emscripten_glGenBuffers(GLsizei, GLuint*);
	void emscripten_glReadPixels(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*);
	void emscripten_glScissor(GLint, GLint, GLsizei, GLsizei);
	void emscripten_glTexImage2D(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
	void emscripten_glTexParameteri(GLenum, GLenum, GLint);
	void emscripten_glTexStorage2D(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
	void emscripten_glTexSubImage2D(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*);
	void emscripten_glUniform1i(GLint, GLint);
	void emscripten_glUniform2f(GLint, GLfloat, GLfloat);
	void emscripten_glUniform2i(GLint, GLint, GLint);
	void emscripten_glUseProgram(GLuint);
	void emscripten_glVertexAttribIPointer(GLuint, GLint, GLenum, GLsizei, const void*);
	void emscripten_glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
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
	State<GLuint> g_drawFramebuffer;
	State<GLuint> g_readFramebuffer;
	std::map<GLenum, bool> g_capabilities;

	struct TEXTURE_BINDINGS
	{
		static constexpr GLuint MAX_UNITS = 2;

		GLuint unit = 0;
		std::array<GLuint, MAX_UNITS> textures = {};
	};

	TEXTURE_BINDINGS g_selectedTextures;
	TEXTURE_BINDINGS g_queuedTextures;
	std::vector<std::map<GLenum, GLint>> g_textureParameters;

	GLuint g_arrayBuffer = 0;
	GLuint g_boundArrayBuffer = 0;

	struct UNIFORM_BLOCK
	{
		std::vector<uint8_t> contents;
		bool queued = false;
	};

	constexpr GLuint MAX_UNIFORM_BUFFERS = 2;
	constexpr size_t UNIFORM_BLOCK_ALIGNMENT = 256;
	GLuint g_selectedUniformBuffer = 0;
	std::array<GLuint, MAX_UNIFORM_BUFFERS> g_uniformBuffers = {};
	std::array<GLuint, MAX_UNIFORM_BUFFERS> g_queuedUniformBuffers = {};
	std::map<GLuint, UNIFORM_BLOCK> g_uniformBlocks;

	struct COMMAND
	{
		void (*execute)(const void*);
		alignas(4) std::array<uint8_t, 20> arguments;
	};

	struct DRAW
	{
		GLenum mode;
		GLint first;
		GLsizei count;
	};

	constexpr size_t MAX_QUEUED_VERTEX_BYTES = 0x40000;
	std::vector<COMMAND> g_commands;
	std::vector<uint8_t> g_vertices;
	std::vector<uint8_t> g_uniforms;
	GLuint g_vertexStreamBuffer = 0;
	GLuint g_uniformStreamBuffer = 0;
	size_t g_drawnVertexOffset = 0;

	std::map<GLuint, GLuint> g_depthRenderbuffers;

	template <typename... Types>
	bool Update(State<Types...>& state, Types... values)
	{
		auto newState = std::make_tuple(values...);
		if(state == newState) return false;
		state = newState;
		return true;
	}

	template <auto Function, typename... Types>
	void Queue(Types... values)
	{
		using Arguments = std::tuple<Types...>;
		static_assert(sizeof(Arguments) <= sizeof(COMMAND::arguments));
		auto& command = g_commands.emplace_back();
		command.execute = [](const void* arguments) { std::apply(Function, *reinterpret_cast<const Arguments*>(arguments)); };
		new(command.arguments.data()) Arguments(values...);
	}

	void ExecuteDraw(const void* arguments)
	{
		auto draw = reinterpret_cast<const DRAW*>(arguments);
		emscripten_glDrawArrays(draw->mode, draw->first, draw->count);
	}

	void QueueDraw(const DRAW& draw)
	{
		bool isList = (draw.mode == GL_POINTS) || (draw.mode == GL_LINES) || (draw.mode == GL_TRIANGLES);
		if(isList && !g_commands.empty() && (g_commands.back().execute == &ExecuteDraw))
		{
			auto previous = reinterpret_cast<DRAW*>(g_commands.back().arguments.data());
			if((previous->mode == draw.mode) && ((previous->first + previous->count) == draw.first))
			{
				previous->count += draw.count;
				return;
			}
		}
		auto& command = g_commands.emplace_back();
		command.execute = &ExecuteDraw;
		new(command.arguments.data()) DRAW(draw);
	}

	void BindArrayBuffer(GLuint buffer)
	{
		if(g_boundArrayBuffer == buffer) return;
		g_boundArrayBuffer = buffer;
		emscripten_glBindBuffer(GL_ARRAY_BUFFER, buffer);
	}

	void ExecuteQueue()
	{
		if(!g_vertices.empty())
		{
			BindArrayBuffer(g_vertexStreamBuffer);
			emscripten_glBufferData(GL_ARRAY_BUFFER, g_vertices.size(), g_vertices.data(), GL_STREAM_DRAW);
			g_vertices.clear();
		}
		if(!g_uniforms.empty())
		{
			emscripten_glBindBuffer(GL_UNIFORM_BUFFER, g_uniformStreamBuffer);
			emscripten_glBufferData(GL_UNIFORM_BUFFER, g_uniforms.size(), g_uniforms.data(), GL_STREAM_DRAW);
			g_uniforms.clear();
			for(auto& [buffer, block] : g_uniformBlocks) block.queued = false;
		}
		for(const auto& command : g_commands) command.execute(command.arguments.data());
		g_commands.clear();
	}

	void QueueTextureUnit(GLuint unit)
	{
		if(g_queuedTextures.unit == unit) return;
		g_queuedTextures.unit = unit;
		Queue<emscripten_glActiveTexture>(static_cast<GLenum>(GL_TEXTURE0 + unit));
	}

	void QueueTexture(GLuint unit)
	{
		auto texture = g_selectedTextures.textures[unit];
		if(g_queuedTextures.textures[unit] == texture) return;
		QueueTextureUnit(unit);
		g_queuedTextures.textures[unit] = texture;
		Queue<emscripten_glBindTexture>(static_cast<GLenum>(GL_TEXTURE_2D), texture);
	}

	void QueueTextures()
	{
		auto firstUnit = g_queuedTextures.unit;
		for(GLuint i = 0; i < TEXTURE_BINDINGS::MAX_UNITS; i++) QueueTexture((firstUnit + i) % TEXTURE_BINDINGS::MAX_UNITS);
	}

	void QueueSelectedTexture()
	{
		QueueTexture(g_selectedTextures.unit);
		QueueTextureUnit(g_selectedTextures.unit);
	}

	void QueueUniformBlocks()
	{
		for(GLuint index = 0; index < MAX_UNIFORM_BUFFERS; index++)
		{
			auto buffer = g_uniformBuffers[index];
			auto& block = g_uniformBlocks[buffer];
			if(block.contents.empty()) continue;
			if(block.queued && (g_queuedUniformBuffers[index] == buffer)) continue;
			if(g_uniformStreamBuffer == 0) emscripten_glGenBuffers(1, &g_uniformStreamBuffer);
			size_t offset = g_uniforms.size();
			size_t size = block.contents.size();
			g_uniforms.insert(g_uniforms.end(), block.contents.begin(), block.contents.end());
			g_uniforms.resize((g_uniforms.size() + UNIFORM_BLOCK_ALIGNMENT - 1) & ~(UNIFORM_BLOCK_ALIGNMENT - 1));
			Queue<emscripten_glBindBufferRange>(static_cast<GLenum>(GL_UNIFORM_BUFFER), index, g_uniformStreamBuffer, static_cast<GLintptr>(offset), static_cast<GLsizeiptr>(size));
			block.queued = true;
			g_queuedUniformBuffers[index] = buffer;
		}
	}

	void ForgetIfDeleted(State<GLuint>& state, GLuint name)
	{
		if(state == std::make_tuple(name)) state.reset();
	}
}

extern "C"
{
	void glFlush()
	{
		ExecuteQueue();
	}

	void glActiveTexture(GLenum texture)
	{
		GLuint unit = texture - GL_TEXTURE0;
		assert(unit < TEXTURE_BINDINGS::MAX_UNITS);
		g_selectedTextures.unit = unit;
	}

	void glBindTexture(GLenum target, GLuint texture)
	{
		assert(target == GL_TEXTURE_2D);
		g_selectedTextures.textures[g_selectedTextures.unit] = texture;
	}

	void glTexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void* pixels)
	{
		QueueSelectedTexture();
		ExecuteQueue();
		emscripten_glTexImage2D(target, level, internalFormat, width, height, border, format, type, pixels);
	}

	void glTexStorage2D(GLenum target, GLsizei levels, GLenum internalFormat, GLsizei width, GLsizei height)
	{
		QueueSelectedTexture();
		ExecuteQueue();
		emscripten_glTexStorage2D(target, levels, internalFormat, width, height);
	}

	void glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, const void* pixels)
	{
		QueueSelectedTexture();
		ExecuteQueue();
		emscripten_glTexSubImage2D(target, level, x, y, width, height, format, type, pixels);
	}

	void glTexParameteri(GLenum target, GLenum name, GLint value)
	{
		if(name == GL_TEXTURE_SWIZZLE_R) return;
		auto texture = g_selectedTextures.textures[g_selectedTextures.unit];
		if(texture == 0) return;
		if(g_textureParameters.size() <= texture) g_textureParameters.resize(texture + 1);
		auto [parameter, inserted] = g_textureParameters[texture].try_emplace(name, value);
		if(!inserted && (parameter->second == value)) return;
		parameter->second = value;
		QueueSelectedTexture();
		Queue<emscripten_glTexParameteri>(target, name, value);
	}

	void glDeleteTextures(GLsizei count, const GLuint* textures)
	{
		ExecuteQueue();
		for(GLsizei i = 0; i < count; i++)
		{
			for(auto bindings : {&g_selectedTextures, &g_queuedTextures})
			{
				std::replace(bindings->textures.begin(), bindings->textures.end(), textures[i], 0U);
			}
			if(textures[i] < g_textureParameters.size()) g_textureParameters[textures[i]].clear();
		}
		emscripten_glDeleteTextures(count, textures);
	}

	void glBindBuffer(GLenum target, GLuint buffer)
	{
		assert((target == GL_ARRAY_BUFFER) || (target == GL_UNIFORM_BUFFER));
		auto& selectedBuffer = (target == GL_UNIFORM_BUFFER) ? g_selectedUniformBuffer : g_arrayBuffer;
		selectedBuffer = buffer;
	}

	void glBindBufferBase(GLenum target, GLuint index, GLuint buffer)
	{
		assert(target == GL_UNIFORM_BUFFER);
		assert(index < MAX_UNIFORM_BUFFERS);
		g_selectedUniformBuffer = buffer;
		g_uniformBuffers[index] = buffer;
	}

	void glBufferData(GLenum target, GLsizeiptr size, const void* data, GLenum usage)
	{
		auto bytes = reinterpret_cast<const uint8_t*>(data);
		if(target == GL_UNIFORM_BUFFER)
		{
			if(!data) return;
			auto& block = g_uniformBlocks[g_selectedUniformBuffer];
			if((block.contents.size() == size) && !memcmp(block.contents.data(), data, size)) return;
			block.contents.assign(bytes, bytes + size);
			block.queued = false;
		}
		else if(usage == GL_STREAM_DRAW)
		{
			assert((g_vertexStreamBuffer == 0) || (g_vertexStreamBuffer == g_arrayBuffer));
			if(g_vertices.size() >= MAX_QUEUED_VERTEX_BYTES) ExecuteQueue();
			g_vertexStreamBuffer = g_arrayBuffer;
			g_drawnVertexOffset = g_vertices.size();
			g_vertices.insert(g_vertices.end(), bytes, bytes + size);
		}
		else
		{
			BindArrayBuffer(g_arrayBuffer);
			emscripten_glBufferData(target, size, data, usage);
		}
	}

	void glDeleteBuffers(GLsizei count, const GLuint* buffers)
	{
		ExecuteQueue();
		for(GLsizei i = 0; i < count; i++)
		{
			for(auto buffer : {&g_arrayBuffer, &g_boundArrayBuffer, &g_vertexStreamBuffer, &g_selectedUniformBuffer})
			{
				if(*buffer == buffers[i]) *buffer = 0;
			}
			std::replace(g_uniformBuffers.begin(), g_uniformBuffers.end(), buffers[i], 0U);
			g_uniformBlocks.erase(buffers[i]);
		}
		emscripten_glDeleteBuffers(count, buffers);
	}

	void glDrawArrays(GLenum mode, GLint first, GLsizei count)
	{
		QueueTextures();
		QueueUniformBlocks();
		if(g_arrayBuffer == g_vertexStreamBuffer)
		{
			size_t size = g_vertices.size() - g_drawnVertexOffset;
			assert((first == 0) && ((size % count) == 0));
			first = g_drawnVertexOffset / (size / count);
		}
		QueueDraw({mode, first, count});
	}

	void glClear(GLbitfield mask)
	{
		ExecuteQueue();
		emscripten_glClear(mask);
	}

	void glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void* pixels)
	{
		ExecuteQueue();
		emscripten_glReadPixels(x, y, width, height, format, type, pixels);
	}

	void glBlitFramebuffer(GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter)
	{
		ExecuteQueue();
		emscripten_glBlitFramebuffer(srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter);
	}

	void glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum textureTarget, GLuint texture, GLint level)
	{
		ExecuteQueue();
		emscripten_glFramebufferTexture2D(target, attachment, textureTarget, texture, level);
	}

	GLenum glCheckFramebufferStatus(GLenum target)
	{
		ExecuteQueue();
		return emscripten_glCheckFramebufferStatus(target);
	}

	void glUniform1i(GLint location, GLint value)
	{
		ExecuteQueue();
		emscripten_glUniform1i(location, value);
	}

	void glUniform2f(GLint location, GLfloat x, GLfloat y)
	{
		ExecuteQueue();
		emscripten_glUniform2f(location, x, y);
	}

	void glUniform2i(GLint location, GLint x, GLint y)
	{
		ExecuteQueue();
		emscripten_glUniform2i(location, x, y);
	}

	void glEnableVertexAttribArray(GLuint index)
	{
		ExecuteQueue();
		emscripten_glEnableVertexAttribArray(index);
	}

	void glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* pointer)
	{
		ExecuteQueue();
		BindArrayBuffer(g_arrayBuffer);
		emscripten_glVertexAttribPointer(index, size, type, normalized, stride, pointer);
	}

	void glVertexAttribIPointer(GLuint index, GLint size, GLenum type, GLsizei stride, const void* pointer)
	{
		ExecuteQueue();
		BindArrayBuffer(g_arrayBuffer);
		emscripten_glVertexAttribIPointer(index, size, type, stride, pointer);
	}

	void glBindVertexArray(GLuint vertexArray)
	{
		if(Update(g_vertexArray, vertexArray)) Queue<emscripten_glBindVertexArray>(vertexArray);
	}

	void glDeleteVertexArrays(GLsizei count, const GLuint* vertexArrays)
	{
		ExecuteQueue();
		for(GLsizei i = 0; i < count; i++) ForgetIfDeleted(g_vertexArray, vertexArrays[i]);
		emscripten_glDeleteVertexArrays(count, vertexArrays);
	}

	void glUseProgram(GLuint program)
	{
		if(Update(g_program, program)) Queue<emscripten_glUseProgram>(program);
	}

	void glDeleteProgram(GLuint program)
	{
		ExecuteQueue();
		ForgetIfDeleted(g_program, program);
		emscripten_glDeleteProgram(program);
	}

	void glBindFramebuffer(GLenum target, GLuint framebuffer)
	{
		bool changed = false;
		if(target != GL_READ_FRAMEBUFFER) changed |= Update(g_drawFramebuffer, framebuffer);
		if(target != GL_DRAW_FRAMEBUFFER) changed |= Update(g_readFramebuffer, framebuffer);
		if(changed) Queue<emscripten_glBindFramebuffer>(target, framebuffer);
	}

	void glDeleteFramebuffers(GLsizei count, const GLuint* framebuffers)
	{
		ExecuteQueue();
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
		Queue<emscripten_glFramebufferRenderbuffer>(target, attachment, renderbufferTarget, renderbuffer);
	}

	void glDeleteRenderbuffers(GLsizei count, const GLuint* renderbuffers)
	{
		ExecuteQueue();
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
		ExecuteQueue();
		emscripten_glDrawBuffers(count, buffers);
	}

	void glEnable(GLenum capability)
	{
		auto [current, inserted] = g_capabilities.try_emplace(capability, true);
		if(!inserted && current->second) return;
		current->second = true;
		Queue<emscripten_glEnable>(capability);
	}

	void glDisable(GLenum capability)
	{
		auto [current, inserted] = g_capabilities.try_emplace(capability, false);
		if(!inserted && !current->second) return;
		current->second = false;
		Queue<emscripten_glDisable>(capability);
	}

	void glBlendColor(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha)
	{
		if(Update(g_blendColor, red, green, blue, alpha)) Queue<emscripten_glBlendColor>(red, green, blue, alpha);
	}

	void glBlendEquationSeparate(GLenum color, GLenum alpha)
	{
		if(Update(g_blendEquation, color, alpha)) Queue<emscripten_glBlendEquationSeparate>(color, alpha);
	}

	void glBlendFuncSeparate(GLenum srcColor, GLenum dstColor, GLenum srcAlpha, GLenum dstAlpha)
	{
		if(Update(g_blendFunc, srcColor, dstColor, srcAlpha, dstAlpha)) Queue<emscripten_glBlendFuncSeparate>(srcColor, dstColor, srcAlpha, dstAlpha);
	}

	void glColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha)
	{
		if(Update(g_colorMask, red, green, blue, alpha)) Queue<emscripten_glColorMask>(red, green, blue, alpha);
	}

	void glDepthFunc(GLenum function)
	{
		if(Update(g_depthFunc, function)) Queue<emscripten_glDepthFunc>(function);
	}

	void glDepthMask(GLboolean mask)
	{
		if(Update(g_depthMask, mask)) Queue<emscripten_glDepthMask>(mask);
	}

	void glScissor(GLint x, GLint y, GLsizei width, GLsizei height)
	{
		if(Update(g_scissor, x, y, width, height)) Queue<emscripten_glScissor>(x, y, width, height);
	}

	void glViewport(GLint x, GLint y, GLsizei width, GLsizei height)
	{
		if(Update(g_viewport, x, y, width, height)) Queue<emscripten_glViewport>(x, y, width, height);
	}
}
