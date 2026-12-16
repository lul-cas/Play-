#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>
#include <map>
#include <set>
#include <tuple>
#include <vector>
#include <GLES3/gl3.h>

extern "C"
{
	void emscripten_glActiveTexture(GLenum);
	void emscripten_glAttachShader(GLuint, GLuint);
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
	void emscripten_glShaderSource(GLuint, GLsizei, const GLchar* const*, const GLint*);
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
	constexpr GLuint MAX_TEXTURE_UNITS = 2;
	constexpr GLuint MAX_UNIFORM_BUFFERS = 2;
	constexpr GLuint MAX_CAPABILITIES = 3;
	constexpr size_t UNIFORM_BLOCK_ALIGNMENT = 256;
	constexpr size_t MAX_QUEUED_VERTEX_BYTES = 0x100000;
	constexpr size_t MAX_BATCH_SEARCH = 32;
	constexpr size_t VERTEX_POSITION_SIZE = 12;

	constexpr std::array<GLenum, MAX_CAPABILITIES> CAPABILITIES = {GL_BLEND, GL_DEPTH_TEST, GL_SCISSOR_TEST};

	struct UNIFORM_RANGE
	{
		uint32_t offset = 0;
		uint32_t size = 0;

		auto GetValues() const
		{
			return std::tie(offset, size);
		}
	};

	struct TARGET
	{
		GLuint framebuffer = 0;
		std::array<GLint, 4> viewport = {};
		std::array<GLint, 4> scissor = {};

		auto GetValues() const
		{
			return std::tie(framebuffer, viewport, scissor);
		}
	};

	struct STATE
	{
		GLuint program = 0;
		std::array<GLuint, MAX_TEXTURE_UNITS> textures = {};
		std::array<UNIFORM_RANGE, MAX_UNIFORM_BUFFERS> uniforms = {};
		std::array<bool, MAX_CAPABILITIES> capabilities = {};
		std::array<GLenum, 4> blendFunc = {GL_ONE, GL_ZERO, GL_ONE, GL_ZERO};
		std::array<GLenum, 2> blendEquation = {GL_FUNC_ADD, GL_FUNC_ADD};
		std::array<GLfloat, 4> blendColor = {};
		std::array<GLboolean, 4> colorMask = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
		GLenum depthFunc = GL_LESS;
		GLboolean depthMask = GL_TRUE;
		GLuint vertexArray = 0;
		TARGET target;

		auto GetValues() const
		{
			return std::tie(program, textures, uniforms, capabilities, blendFunc, blendEquation, blendColor, colorMask, depthFunc, depthMask, vertexArray, target);
		}

		bool BlendEnabled() const
		{
			return capabilities[0];
		}

		bool KeepsNearest() const
		{
			return capabilities[1] && ((depthFunc == GL_GEQUAL) || (depthFunc == GL_GREATER));
		}
	};

	template <typename Type>
	auto operator==(const Type& left, const Type& right) -> decltype(left.GetValues() == right.GetValues())
	{
		return left.GetValues() == right.GetValues();
	}

	struct VERTEX_RANGE
	{
		uint32_t offset;
		uint32_t size;
		int32_t next;
	};

	struct BATCH
	{
		STATE state;
		GLenum mode;
		GLsizei count;
		int32_t firstRange;
		int32_t lastRange;
		bool opaque;
		bool additive;
		bool overOpaque;
	};

	STATE g_selected;
	STATE g_applied;
	GLuint g_selectedUnit = 0;
	GLuint g_appliedUnit = 0;
	GLuint g_selectedArrayBuffer = 0;
	GLuint g_appliedArrayBuffer = 0;
	GLuint g_selectedReadFramebuffer = 0;
	GLuint g_appliedReadFramebuffer = 0;

	std::vector<std::map<GLenum, GLint>> g_textureParameters;
	std::map<GLuint, GLuint> g_depthRenderbuffers;
	std::set<GLuint> g_discardingShaders;
	std::set<GLuint> g_discardingPrograms;

	GLuint g_selectedUniformBuffer = 0;
	std::array<GLuint, MAX_UNIFORM_BUFFERS> g_uniformBuffers = {};
	std::map<GLuint, std::vector<uint8_t>> g_uniformContents;

	std::vector<BATCH> g_batches;
	std::vector<VERTEX_RANGE> g_vertexRanges;
	std::vector<uint8_t> g_vertices;
	std::vector<uint8_t> g_orderedVertices;
	std::vector<uint8_t> g_uniforms;
	std::map<std::vector<uint8_t>, UNIFORM_RANGE> g_queuedUniforms;
	GLuint g_vertexStreamBuffer = 0;
	GLuint g_uniformStreamBuffer = 0;
	VERTEX_RANGE g_vertexRange = {};
	VERTEX_RANGE g_opaqueRange = {};
	TARGET g_opaqueTarget;

	template <typename Type, typename Function>
	void Apply(Type& applied, const Type& selected, const Function& function)
	{
		if(applied == selected) return;
		applied = selected;
		function();
	}

	void ApplyTextureUnit(GLuint unit)
	{
		Apply(g_appliedUnit, unit, [&]() { emscripten_glActiveTexture(GL_TEXTURE0 + unit); });
	}

	void ApplyArrayBuffer(GLuint buffer)
	{
		Apply(g_appliedArrayBuffer, buffer, [&]() { emscripten_glBindBuffer(GL_ARRAY_BUFFER, buffer); });
	}

	void ApplyState(const STATE& state)
	{
		const auto& target = state.target;
		Apply(g_applied.target.framebuffer, target.framebuffer, [&]() { emscripten_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target.framebuffer); });
		Apply(g_applied.target.viewport, target.viewport, [&]() { std::apply(emscripten_glViewport, target.viewport); });
		Apply(g_applied.target.scissor, target.scissor, [&]() { std::apply(emscripten_glScissor, target.scissor); });
		Apply(g_applied.program, state.program, [&]() { emscripten_glUseProgram(state.program); });
		auto firstUnit = g_appliedUnit;
		for(GLuint i = 0; i < MAX_TEXTURE_UNITS; i++)
		{
			GLuint unit = (firstUnit + i) % MAX_TEXTURE_UNITS;
			Apply(g_applied.textures[unit], state.textures[unit], [&]() {
				ApplyTextureUnit(unit);
				emscripten_glBindTexture(GL_TEXTURE_2D, state.textures[unit]);
			});
		}
		for(GLuint i = 0; i < MAX_UNIFORM_BUFFERS; i++)
		{
			const auto& range = state.uniforms[i];
			if(range.size == 0) continue;
			Apply(g_applied.uniforms[i], range, [&]() { emscripten_glBindBufferRange(GL_UNIFORM_BUFFER, i, g_uniformStreamBuffer, range.offset, range.size); });
		}
		for(GLuint i = 0; i < MAX_CAPABILITIES; i++)
		{
			Apply(g_applied.capabilities[i], state.capabilities[i], [&]() {
				state.capabilities[i] ? emscripten_glEnable(CAPABILITIES[i]) : emscripten_glDisable(CAPABILITIES[i]);
			});
		}
		Apply(g_applied.blendFunc, state.blendFunc, [&]() { std::apply(emscripten_glBlendFuncSeparate, state.blendFunc); });
		Apply(g_applied.blendEquation, state.blendEquation, [&]() { std::apply(emscripten_glBlendEquationSeparate, state.blendEquation); });
		Apply(g_applied.blendColor, state.blendColor, [&]() { std::apply(emscripten_glBlendColor, state.blendColor); });
		Apply(g_applied.colorMask, state.colorMask, [&]() { std::apply(emscripten_glColorMask, state.colorMask); });
		Apply(g_applied.depthFunc, state.depthFunc, [&]() { emscripten_glDepthFunc(state.depthFunc); });
		Apply(g_applied.depthMask, state.depthMask, [&]() { emscripten_glDepthMask(state.depthMask); });
		Apply(g_applied.vertexArray, state.vertexArray, [&]() { emscripten_glBindVertexArray(state.vertexArray); });
	}

	void DrawQueue()
	{
		if(g_batches.empty()) return;
		g_orderedVertices.clear();
		for(const auto& batch : g_batches)
		{
			for(auto index = batch.firstRange; index != -1; index = g_vertexRanges[index].next)
			{
				auto begin = g_vertices.begin() + g_vertexRanges[index].offset;
				g_orderedVertices.insert(g_orderedVertices.end(), begin, begin + g_vertexRanges[index].size);
			}
		}
		ApplyArrayBuffer(g_vertexStreamBuffer);
		emscripten_glBufferData(GL_ARRAY_BUFFER, g_orderedVertices.size(), g_orderedVertices.data(), GL_STREAM_DRAW);
		if(!g_uniforms.empty())
		{
			emscripten_glBindBuffer(GL_UNIFORM_BUFFER, g_uniformStreamBuffer);
			emscripten_glBufferData(GL_UNIFORM_BUFFER, g_uniforms.size(), g_uniforms.data(), GL_STREAM_DRAW);
		}
		GLint first = 0;
		for(const auto& batch : g_batches)
		{
			ApplyState(batch.state);
			emscripten_glDrawArrays(batch.mode, first, batch.count);
			first += batch.count;
		}
		g_batches.clear();
		g_vertexRanges.clear();
		g_vertices.clear();
		g_uniforms.clear();
		g_queuedUniforms.clear();
		g_opaqueRange = {};
	}

	void Synchronize()
	{
		DrawQueue();
		ApplyState(g_selected);
		ApplyTextureUnit(g_selectedUnit);
		Apply(g_appliedReadFramebuffer, g_selectedReadFramebuffer, [&]() { emscripten_glBindFramebuffer(GL_READ_FRAMEBUFFER, g_selectedReadFramebuffer); });
	}

	UNIFORM_RANGE QueueUniforms(const std::vector<uint8_t>& contents)
	{
		auto [queued, inserted] = g_queuedUniforms.try_emplace(contents);
		if(inserted)
		{
			if(g_uniformStreamBuffer == 0) emscripten_glGenBuffers(1, &g_uniformStreamBuffer);
			queued->second = {static_cast<uint32_t>(g_uniforms.size()), static_cast<uint32_t>(contents.size())};
			g_uniforms.insert(g_uniforms.end(), contents.begin(), contents.end());
			g_uniforms.resize((g_uniforms.size() + UNIFORM_BLOCK_ALIGNMENT - 1) & ~(UNIFORM_BLOCK_ALIGNMENT - 1));
		}
		return queued->second;
	}

	bool IsOpaque(const STATE& state)
	{
		static const std::array<GLenum, 4> replace = {GL_ONE, GL_ZERO, GL_ONE, GL_ZERO};
		static const std::array<GLenum, 2> add = {GL_FUNC_ADD, GL_FUNC_ADD};
		static const std::array<GLboolean, 4> all = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
		bool replaces = !state.BlendEnabled() || ((state.blendFunc == replace) && (state.blendEquation == add));
		return replaces && (state.colorMask == all) && state.depthMask && state.KeepsNearest() && !g_discardingPrograms.count(state.program);
	}

	bool IsAdditive(const STATE& state)
	{
		static const std::array<GLenum, 2> add = {GL_FUNC_ADD, GL_FUNC_ADD};
		auto source = state.blendFunc[0];
		bool dependsOnColor = (source == GL_DST_COLOR) || (source == GL_ONE_MINUS_DST_COLOR) || (source == GL_SRC_ALPHA_SATURATE);
		return state.BlendEnabled() && (state.blendEquation == add) && (state.blendFunc[1] == GL_ONE) && !dependsOnColor && !state.colorMask[3] && !state.depthMask;
	}

	bool HasOpaquePositions(const TARGET& target, const VERTEX_RANGE& range, size_t vertexSize)
	{
		if((range.size != g_opaqueRange.size) || !(target == g_opaqueTarget)) return false;
		for(size_t offset = 0; offset < range.size; offset += vertexSize)
		{
			if(memcmp(g_vertices.data() + range.offset + offset, g_vertices.data() + g_opaqueRange.offset + offset, VERTEX_POSITION_SIZE)) return false;
		}
		return true;
	}

	bool CanDrawBefore(const BATCH& batch, const BATCH& previous)
	{
		if(!previous.additive || !(batch.state.target == previous.state.target)) return false;
		return batch.additive || (batch.opaque && previous.overOpaque);
	}

	void QueueDraw(GLenum mode, GLsizei count)
	{
		auto state = g_selected;
		for(GLuint i = 0; i < MAX_UNIFORM_BUFFERS; i++)
		{
			state.uniforms[i] = QueueUniforms(g_uniformContents[g_uniformBuffers[i]]);
		}

		BATCH batch = {state, mode, count};
		batch.opaque = IsOpaque(state);
		batch.additive = IsAdditive(state);
		batch.overOpaque = batch.additive && state.KeepsNearest() && HasOpaquePositions(state.target, g_vertexRange, g_vertexRange.size / count);
		if(batch.opaque)
		{
			g_opaqueRange = g_vertexRange;
			g_opaqueTarget = state.target;
		}

		int32_t range = g_vertexRanges.size();
		g_vertexRanges.push_back(g_vertexRange);
		bool isList = (mode == GL_POINTS) || (mode == GL_LINES) || (mode == GL_TRIANGLES);
		size_t searchCount = isList ? std::min(g_batches.size(), MAX_BATCH_SEARCH) : 0;
		for(size_t i = 0; i < searchCount; i++)
		{
			auto& previous = g_batches[g_batches.size() - 1 - i];
			if((previous.mode == mode) && (previous.state == state))
			{
				g_vertexRanges[previous.lastRange].next = range;
				previous.lastRange = range;
				previous.count += count;
				previous.overOpaque &= batch.overOpaque;
				return;
			}
			if(!CanDrawBefore(batch, previous)) break;
		}
		batch.firstRange = range;
		batch.lastRange = range;
		g_batches.push_back(batch);
	}

	void Forget(GLuint& name, GLuint deletedName)
	{
		if(name == deletedName) name = 0;
	}
}

extern "C"
{
	void glFlush()
	{
		Synchronize();
	}

	void glActiveTexture(GLenum texture)
	{
		g_selectedUnit = texture - GL_TEXTURE0;
		assert(g_selectedUnit < MAX_TEXTURE_UNITS);
	}

	void glBindTexture(GLenum target, GLuint texture)
	{
		assert(target == GL_TEXTURE_2D);
		g_selected.textures[g_selectedUnit] = texture;
	}

	void glTexImage2D(GLenum target, GLint level, GLint internalFormat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void* pixels)
	{
		Synchronize();
		emscripten_glTexImage2D(target, level, internalFormat, width, height, border, format, type, pixels);
	}

	void glTexStorage2D(GLenum target, GLsizei levels, GLenum internalFormat, GLsizei width, GLsizei height)
	{
		Synchronize();
		emscripten_glTexStorage2D(target, levels, internalFormat, width, height);
	}

	void glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, const void* pixels)
	{
		Synchronize();
		emscripten_glTexSubImage2D(target, level, x, y, width, height, format, type, pixels);
	}

	void glTexParameteri(GLenum target, GLenum name, GLint value)
	{
		if(name == GL_TEXTURE_SWIZZLE_R) return;
		auto texture = g_selected.textures[g_selectedUnit];
		if(texture == 0) return;
		if(g_textureParameters.size() <= texture) g_textureParameters.resize(texture + 1);
		auto [parameter, inserted] = g_textureParameters[texture].try_emplace(name, value);
		if(!inserted && (parameter->second == value)) return;
		parameter->second = value;
		Synchronize();
		emscripten_glTexParameteri(target, name, value);
	}

	void glDeleteTextures(GLsizei count, const GLuint* textures)
	{
		DrawQueue();
		for(GLsizei i = 0; i < count; i++)
		{
			for(auto& texture : g_selected.textures) Forget(texture, textures[i]);
			for(auto& texture : g_applied.textures) Forget(texture, textures[i]);
			if(textures[i] < g_textureParameters.size()) g_textureParameters[textures[i]].clear();
		}
		emscripten_glDeleteTextures(count, textures);
	}

	void glBindBuffer(GLenum target, GLuint buffer)
	{
		assert((target == GL_ARRAY_BUFFER) || (target == GL_UNIFORM_BUFFER));
		auto& selectedBuffer = (target == GL_UNIFORM_BUFFER) ? g_selectedUniformBuffer : g_selectedArrayBuffer;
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
			auto& contents = g_uniformContents[g_selectedUniformBuffer];
			bytes ? contents.assign(bytes, bytes + size) : contents.assign(size, 0);
		}
		else if(usage == GL_STREAM_DRAW)
		{
			assert((g_vertexStreamBuffer == 0) || (g_vertexStreamBuffer == g_selectedArrayBuffer));
			if(g_vertices.size() >= MAX_QUEUED_VERTEX_BYTES) DrawQueue();
			g_vertexStreamBuffer = g_selectedArrayBuffer;
			g_vertexRange = {static_cast<uint32_t>(g_vertices.size()), static_cast<uint32_t>(size), -1};
			g_vertices.insert(g_vertices.end(), bytes, bytes + size);
		}
		else
		{
			ApplyArrayBuffer(g_selectedArrayBuffer);
			emscripten_glBufferData(target, size, data, usage);
		}
	}

	void glDeleteBuffers(GLsizei count, const GLuint* buffers)
	{
		DrawQueue();
		for(GLsizei i = 0; i < count; i++)
		{
			for(auto buffer : {&g_selectedArrayBuffer, &g_appliedArrayBuffer, &g_vertexStreamBuffer, &g_selectedUniformBuffer}) Forget(*buffer, buffers[i]);
			for(auto& buffer : g_uniformBuffers) Forget(buffer, buffers[i]);
			g_uniformContents.erase(buffers[i]);
		}
		emscripten_glDeleteBuffers(count, buffers);
	}

	void glDrawArrays(GLenum mode, GLint first, GLsizei count)
	{
		if(g_selectedArrayBuffer == g_vertexStreamBuffer)
		{
			assert((first == 0) && ((g_vertexRange.size % count) == 0));
			QueueDraw(mode, count);
		}
		else
		{
			Synchronize();
			emscripten_glDrawArrays(mode, first, count);
		}
	}

	void glClear(GLbitfield mask)
	{
		Synchronize();
		emscripten_glClear(mask);
	}

	void glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void* pixels)
	{
		Synchronize();
		emscripten_glReadPixels(x, y, width, height, format, type, pixels);
	}

	void glBlitFramebuffer(GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter)
	{
		Synchronize();
		emscripten_glBlitFramebuffer(srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter);
	}

	GLenum glCheckFramebufferStatus(GLenum target)
	{
		Synchronize();
		return emscripten_glCheckFramebufferStatus(target);
	}

	void glUniform1i(GLint location, GLint value)
	{
		Synchronize();
		emscripten_glUniform1i(location, value);
	}

	void glUniform2f(GLint location, GLfloat x, GLfloat y)
	{
		Synchronize();
		emscripten_glUniform2f(location, x, y);
	}

	void glUniform2i(GLint location, GLint x, GLint y)
	{
		Synchronize();
		emscripten_glUniform2i(location, x, y);
	}

	void glEnableVertexAttribArray(GLuint index)
	{
		Synchronize();
		emscripten_glEnableVertexAttribArray(index);
	}

	void glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void* pointer)
	{
		Synchronize();
		ApplyArrayBuffer(g_selectedArrayBuffer);
		emscripten_glVertexAttribPointer(index, size, type, normalized, stride, pointer);
	}

	void glVertexAttribIPointer(GLuint index, GLint size, GLenum type, GLsizei stride, const void* pointer)
	{
		Synchronize();
		ApplyArrayBuffer(g_selectedArrayBuffer);
		emscripten_glVertexAttribIPointer(index, size, type, stride, pointer);
	}

	void glBindVertexArray(GLuint vertexArray)
	{
		g_selected.vertexArray = vertexArray;
	}

	void glDeleteVertexArrays(GLsizei count, const GLuint* vertexArrays)
	{
		DrawQueue();
		for(GLsizei i = 0; i < count; i++)
		{
			Forget(g_selected.vertexArray, vertexArrays[i]);
			Forget(g_applied.vertexArray, vertexArrays[i]);
		}
		emscripten_glDeleteVertexArrays(count, vertexArrays);
	}

	void glShaderSource(GLuint shader, GLsizei count, const GLchar* const* sources, const GLint* lengths)
	{
		bool discards = std::any_of(sources, sources + count, [](const GLchar* source) { return strstr(source, "discard") != nullptr; });
		discards ? (void)g_discardingShaders.insert(shader) : (void)g_discardingShaders.erase(shader);
		emscripten_glShaderSource(shader, count, sources, lengths);
	}

	void glAttachShader(GLuint program, GLuint shader)
	{
		if(g_discardingShaders.count(shader)) g_discardingPrograms.insert(program);
		emscripten_glAttachShader(program, shader);
	}

	void glUseProgram(GLuint program)
	{
		g_selected.program = program;
	}

	void glDeleteProgram(GLuint program)
	{
		DrawQueue();
		Forget(g_selected.program, program);
		Forget(g_applied.program, program);
		g_discardingPrograms.erase(program);
		emscripten_glDeleteProgram(program);
	}

	void glBindFramebuffer(GLenum target, GLuint framebuffer)
	{
		if(target != GL_READ_FRAMEBUFFER) g_selected.target.framebuffer = framebuffer;
		if(target != GL_DRAW_FRAMEBUFFER) g_selectedReadFramebuffer = framebuffer;
	}

	void glDeleteFramebuffers(GLsizei count, const GLuint* framebuffers)
	{
		DrawQueue();
		for(GLsizei i = 0; i < count; i++)
		{
			for(auto framebuffer : {&g_selected.target.framebuffer, &g_applied.target.framebuffer, &g_selectedReadFramebuffer, &g_appliedReadFramebuffer}) Forget(*framebuffer, framebuffers[i]);
			g_depthRenderbuffers.erase(framebuffers[i]);
		}
		emscripten_glDeleteFramebuffers(count, framebuffers);
	}

	void glFramebufferTexture2D(GLenum target, GLenum attachment, GLenum textureTarget, GLuint texture, GLint level)
	{
		Synchronize();
		emscripten_glFramebufferTexture2D(target, attachment, textureTarget, texture, level);
	}

	void glFramebufferRenderbuffer(GLenum target, GLenum attachment, GLenum renderbufferTarget, GLuint renderbuffer)
	{
		if(attachment == GL_DEPTH_ATTACHMENT)
		{
			auto& current = g_depthRenderbuffers[g_selected.target.framebuffer];
			if(current == renderbuffer) return;
			current = renderbuffer;
		}
		Synchronize();
		emscripten_glFramebufferRenderbuffer(target, attachment, renderbufferTarget, renderbuffer);
	}

	void glDeleteRenderbuffers(GLsizei count, const GLuint* renderbuffers)
	{
		DrawQueue();
		for(GLsizei i = 0; i < count; i++)
		{
			for(auto& [framebuffer, renderbuffer] : g_depthRenderbuffers) Forget(renderbuffer, renderbuffers[i]);
		}
		emscripten_glDeleteRenderbuffers(count, renderbuffers);
	}

	void glDrawBuffers(GLsizei count, const GLenum* buffers)
	{
		if((count == 1) && (buffers[0] == GL_COLOR_ATTACHMENT0)) return;
		Synchronize();
		emscripten_glDrawBuffers(count, buffers);
	}

	void glEnable(GLenum capability)
	{
		auto index = std::find(CAPABILITIES.begin(), CAPABILITIES.end(), capability) - CAPABILITIES.begin();
		assert(index < MAX_CAPABILITIES);
		g_selected.capabilities[index] = true;
	}

	void glDisable(GLenum capability)
	{
		auto index = std::find(CAPABILITIES.begin(), CAPABILITIES.end(), capability) - CAPABILITIES.begin();
		assert(index < MAX_CAPABILITIES);
		g_selected.capabilities[index] = false;
	}

	void glBlendColor(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha)
	{
		g_selected.blendColor = {red, green, blue, alpha};
	}

	void glBlendEquationSeparate(GLenum color, GLenum alpha)
	{
		g_selected.blendEquation = {color, alpha};
	}

	void glBlendFuncSeparate(GLenum srcColor, GLenum dstColor, GLenum srcAlpha, GLenum dstAlpha)
	{
		g_selected.blendFunc = {srcColor, dstColor, srcAlpha, dstAlpha};
	}

	void glColorMask(GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha)
	{
		g_selected.colorMask = {red, green, blue, alpha};
	}

	void glDepthFunc(GLenum function)
	{
		g_selected.depthFunc = function;
	}

	void glDepthMask(GLboolean mask)
	{
		g_selected.depthMask = mask;
	}

	void glScissor(GLint x, GLint y, GLsizei width, GLsizei height)
	{
		g_selected.target.scissor = {x, y, width, height};
	}

	void glViewport(GLint x, GLint y, GLsizei width, GLsizei height)
	{
		g_selected.target.viewport = {x, y, width, height};
	}
}
