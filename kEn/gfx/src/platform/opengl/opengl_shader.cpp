#include "opengl_shader.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <regex>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <kEn/core/assert.hpp>
#include <kEn/core/log.hpp>
#include <kEn/core/profile.hpp>
#include <kEn/renderer/shader.hpp>
#include <kEn/util/utf8_path.hpp>
#include <kEn/util/virtual_file_system.hpp>

#include "glsl_preprocessor.hpp"

namespace kEn {

namespace {

constexpr const char* shader_stage_name(GLenum type) {
  switch (type) {
    case GL_VERTEX_SHADER:
      return "VERTEX";
    case GL_FRAGMENT_SHADER:
      return "FRAGMENT";
    case GL_GEOMETRY_SHADER:
      return "GEOMETRY";
    case GL_TESS_CONTROL_SHADER:
      return "TESS_CONTROL";
    case GL_TESS_EVALUATION_SHADER:
      return "TESS_EVALUATION";
    case GL_COMPUTE_SHADER:
      return "COMPUTE";
    default:
      return "UNKNOWN";
  }
}

std::string annotate_glsl_log(std::string_view raw, const std::vector<std::string>& map) {
  std::stringstream in((std::string(raw)));
  std::string line;
  std::ostringstream out;

  const std::regex nvidia(R"(^\s*(\d+)\((\d+)\)\s*:\s*(.*)$)");  // 2(15): error ...
  const std::regex mesa(R"(^\s*(\d+):(\d+):\s*(.*)$)");          // 2:15: error ...
  while (std::getline(in, line)) {
    std::smatch m;
    if (std::regex_match(line, m, nvidia) || std::regex_match(line, m, mesa)) {
      const auto id  = static_cast<size_t>(std::stoul(m[1].str()));
      const auto ln  = m[2].str();
      const auto msg = m[3].str();
      if (id < map.size()) {
        out << map[id] << ":" << ln << ": " << msg << "\n";
      } else {
        out << line << "\n";
      }
    } else {
      out << line << "\n";
    }
  }
  return out.str();
}

}  // namespace

namespace {

UniformType uniform_type_of(GLint type) {
  switch (static_cast<GLenum>(type)) {
    case GL_BOOL:
      return UniformType::Bool;
    case GL_INT:
      return UniformType::Int;
    case GL_UNSIGNED_INT:
      return UniformType::UInt;
    case GL_FLOAT:
      return UniformType::Float;
    case GL_FLOAT_VEC2:
      return UniformType::Vec2;
    case GL_FLOAT_VEC3:
      return UniformType::Vec3;
    case GL_FLOAT_VEC4:
      return UniformType::Vec4;
    case GL_FLOAT_MAT3:
      return UniformType::Mat3;
    case GL_FLOAT_MAT4:
      return UniformType::Mat4;
    default:
      return UniformType::Other;
  }
}

template <std::size_t N>
std::array<GLint, N> resource_properties(GLuint program, GLenum interface, GLuint index,
                                         const std::array<GLenum, N>& properties) {
  std::array<GLint, N> values{};
  glGetProgramResourceiv(program, interface, index, static_cast<GLsizei>(N), properties.data(), static_cast<GLsizei>(N),
                         nullptr, values.data());
  return values;
}

}  // namespace

GLuint OpenglShader::create_shader(std::string_view src, GLenum type, std::string_view debug_name,
                                   std::vector<std::string>* source_id_map) {
  const GLuint shader = glCreateShader(type);
  if (shader == 0) {
    KEN_CORE_ERROR("Shader construction failed! stage={} file={}", shader_stage_name(type), debug_name);
    return 0;
  }

  // Create and compile shader
  const GLchar* source = src.data();
  const auto len       = static_cast<GLint>(src.size());
  glShaderSource(shader, 1, &source, &len);
  glCompileShader(shader);

  // Verify compilation status
  GLint status = 0;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
  if (status == GL_FALSE) {
    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);

    std::vector<GLchar> info(static_cast<size_t>(length));

    glGetShaderInfoLog(shader, length, &length, info.data());

    glDeleteShader(shader);

    std::string log = info.data();
    if (source_id_map && !source_id_map->empty()) {
      log = annotate_glsl_log(log, *source_id_map);

      std::ostringstream mapping;
      for (size_t i = 0; i < source_id_map->size(); ++i) {
        mapping << "  " << i << ": " << (*source_id_map)[i] << "\n";
      }
      KEN_CORE_ERROR("GLSL source-id map:\n{}", mapping.str());
    }

    KEN_CORE_ERROR("GLSL compile failed: stage={} file={}\n{}", shader_stage_name(type), debug_name, log);
    KEN_CORE_ASSERT(false, "Shader compilation failed!");

    return 0;
  }

  return shader;
}

void OpenglShader::link_shader() const {
  glLinkProgram(renderer_id_);

  GLint status = 0;
  glGetProgramiv(renderer_id_, GL_LINK_STATUS, &status);
  if (status == GL_FALSE) {
    GLint length = 0;
    glGetProgramiv(renderer_id_, GL_INFO_LOG_LENGTH, &length);

    std::vector<GLchar> info(static_cast<size_t>(length));
    glGetProgramInfoLog(renderer_id_, length, &length, info.data());

    glDeleteProgram(renderer_id_);

    KEN_CORE_ERROR("GLSL link failed: program='{}'\n{}", name_, info.data());
    KEN_CORE_ASSERT(false, "Shader program linking failed!");
  }

#ifdef KEN_DEBUG_BUILD
  glValidateProgram(renderer_id_);

  status = 0;
  glGetProgramiv(renderer_id_, GL_VALIDATE_STATUS, &status);
  if (status == GL_FALSE) {
    GLint length = 0;
    glGetProgramiv(renderer_id_, GL_INFO_LOG_LENGTH, &length);

    std::vector<GLchar> info(static_cast<size_t>(length));
    glGetProgramInfoLog(renderer_id_, length, &length, info.data());

    glDeleteProgram(renderer_id_);

    KEN_CORE_ERROR("GLSL validation failed: program='{}'\n{}", name_, info.data());
    KEN_CORE_ASSERT(false, "Shader program validation failed!");
  }
#endif
}

void OpenglShader::create_program(std::string_view vertex_src, std::string_view fragment_src) {
  const std::string vlabel = name_ + " (vertex)";
  const std::string flabel = name_ + " (fragment)";

  const GLuint vertex_shader = create_shader(vertex_src, GL_VERTEX_SHADER, vlabel);
  if (vertex_shader == 0) {
    return;
  }

  const GLuint fragment_shader = create_shader(fragment_src, GL_FRAGMENT_SHADER, flabel);
  if (fragment_shader == 0) {
    glDeleteShader(vertex_shader);
    return;
  }

  renderer_id_ = glCreateProgram();

  glAttachShader(renderer_id_, vertex_shader);
  glAttachShader(renderer_id_, fragment_shader);

  link_shader();

  glDetachShader(renderer_id_, vertex_shader);
  glDetachShader(renderer_id_, fragment_shader);

  glDeleteShader(vertex_shader);
  glDeleteShader(fragment_shader);
}

OpenglShader::OpenglShader(const VirtualFileSystem& files, const std::filesystem::path& path, ShaderConfig config)
    : renderer_id_(0), name_(util::path_to_utf8(path.stem())) {
  std::vector<StageFile> stages = {{.type = GL_VERTEX_SHADER, .extension = ".vert"},
                                   {.type = GL_FRAGMENT_SHADER, .extension = ".frag"}};
  if (config.stages.test(ShaderStage::Geometry)) {
    stages.push_back({.type = GL_GEOMETRY_SHADER, .extension = ".geom"});
  }
  if (config.stages.test(ShaderStage::TessControl)) {
    stages.push_back({.type = GL_TESS_CONTROL_SHADER, .extension = ".tesc"});
  }
  if (config.stages.test(ShaderStage::TessEvaluation)) {
    stages.push_back({.type = GL_TESS_EVALUATION_SHADER, .extension = ".tese"});
  }
  load_program(files, path, stages);
}

OpenglShader::OpenglShader(const VirtualFileSystem& files, const std::filesystem::path& path, ComputeTag /*tag*/)
    : renderer_id_(0), name_(util::path_to_utf8(path.stem())) {
  constexpr StageFile kStage = {.type = GL_COMPUTE_SHADER, .extension = ".comp"};
  load_program(files, path, {&kStage, 1});
}

void OpenglShader::load_program(const VirtualFileSystem& files, const std::filesystem::path& path,
                                std::span<const StageFile> stages) {
  KEN_PROFILE_FUNCTION();
  std::vector<GLuint> compiled;
  const auto fail = [&compiled](const std::string& message) {
    std::ranges::for_each(compiled, glDeleteShader);
    throw std::runtime_error(message);
  };

  for (const auto& [type, extension] : stages) {
    std::filesystem::path stage_path = std::filesystem::path(kShaderDirectory) / path;
    stage_path.replace_extension(extension);
    const std::string stage_name = util::path_to_utf8(stage_path);

    const auto file = files.find(stage_path);
    if (!file) {
      KEN_CORE_ERROR("Shader file not found: {}", stage_name);
      fail("Shader file not found: " + stage_name);
    }

    PreprocessedGlsl glsl = preprocess_glsl(files, *file);
    const GLuint shader   = create_shader(glsl.source, type, stage_name, &glsl.file_names);
    if (shader == 0) {
      fail("Unable to compile shader " + stage_name);
    }
    compiled.push_back(shader);
  }

  renderer_id_ = glCreateProgram();
  for (const GLuint shader : compiled) {
    glAttachShader(renderer_id_, shader);
  }
  link_shader();
  for (const GLuint shader : compiled) {
    glDetachShader(renderer_id_, shader);
    glDeleteShader(shader);
  }
}

OpenglShader::OpenglShader(std::string_view name, std::string_view vertex_src, std::string_view fragment_src)
    : renderer_id_(0), name_(std::move(name)) {
  create_program(vertex_src, fragment_src);
}

OpenglShader::~OpenglShader() { glDeleteProgram(renderer_id_); }

// <Uniforms>
GLint OpenglShader::uniform_location(std::string_view name) const {
  auto& [location, was_logged] = cached_location(name);
  if (location == -1 && !was_logged) {
    KEN_CORE_WARN("Unable to find uniform '{0}' in shader '{1}'", name, name_);
    was_logged = true;
  }
  return location;
}

OpenglShader::CachedLocation& OpenglShader::cached_location(std::string_view name) const {
  const auto it = uniform_locations_.find(name);
  if (it != uniform_locations_.end()) {
    return it->second;
  }

  std::string key(name);
  const GLint location = glGetUniformLocation(renderer_id_, key.c_str());
  return uniform_locations_.emplace(std::move(key), CachedLocation{.location = location}).first->second;
}

std::optional<std::uint32_t> OpenglShader::texture_slot(std::string_view sampler) const {
  const GLint location = cached_location(sampler).location;
  if (location == -1) {
    return std::nullopt;
  }
  GLint slot = 0;
  glGetUniformiv(renderer_id_, location, &slot);
  return static_cast<std::uint32_t>(slot);
}

std::optional<UniformBlockLayout> OpenglShader::uniform_block(std::string_view block_name) const {
  const std::string name(block_name);
  const GLuint block = glGetProgramResourceIndex(renderer_id_, GL_UNIFORM_BLOCK, name.c_str());
  if (block == GL_INVALID_INDEX) {
    return std::nullopt;
  }

  const auto [size, count] =
      resource_properties<2>(renderer_id_, GL_UNIFORM_BLOCK, block, {GL_BUFFER_DATA_SIZE, GL_NUM_ACTIVE_VARIABLES});
  UniformBlockLayout layout{.size = static_cast<std::size_t>(size), .members = {}};
  layout.members.reserve(static_cast<std::size_t>(count));

  std::vector<GLint> variables(static_cast<std::size_t>(count));
  constexpr GLenum kVariables = GL_ACTIVE_VARIABLES;
  glGetProgramResourceiv(renderer_id_, GL_UNIFORM_BLOCK, block, 1, &kVariables, count, nullptr, variables.data());

  for (const GLint variable : variables) {
    const auto index = static_cast<GLuint>(variable);
    const auto [type, offset, stride, name_len] =
        resource_properties<4>(renderer_id_, GL_UNIFORM, index, {GL_TYPE, GL_OFFSET, GL_MATRIX_STRIDE, GL_NAME_LENGTH});

    std::string member(static_cast<std::size_t>(name_len), '\0');
    glGetProgramResourceName(renderer_id_, GL_UNIFORM, index, name_len, nullptr, member.data());
    member.pop_back();  // the terminating zero
    layout.members.push_back({.name          = std::move(member),
                              .type          = uniform_type_of(type),
                              .offset        = static_cast<std::size_t>(offset),
                              .matrix_stride = static_cast<std::size_t>(stride)});
  }
  return layout;
}

void OpenglShader::bind_uniform_block(std::string_view block_name, ShaderStage /*stage*/, std::uint32_t binding) const {
  const std::string tmp(block_name);
  const GLuint block_index = glGetUniformBlockIndex(renderer_id_, tmp.c_str());
  if (block_index == GL_INVALID_INDEX) {
    KEN_CORE_WARN("Unable to find uniform block '{0}' in shader '{1}'", block_name, name_);
    return;
  }

  uniform_block_bindings_[block_index] = binding;
  glUniformBlockBinding(renderer_id_, block_index, binding);
  KEN_CORE_DEBUG("Adding new uniform block '{0}' (index: {1}) in shader '{2}' to binding: {3}", block_name, block_index,
                 name_, binding);
}

std::optional<std::uint32_t> OpenglShader::uniform_block_binding(std::string_view block_name,
                                                                 ShaderStage /*stage*/) const {
  const std::string tmp(block_name);
  const GLuint block_index = glGetUniformBlockIndex(renderer_id_, tmp.c_str());
  if (block_index == GL_INVALID_INDEX) {
    return std::nullopt;
  }

  const auto it = uniform_block_bindings_.find(block_index);
  if (it == uniform_block_bindings_.end()) {
    return std::nullopt;
  }

  return it->second;
}

// </Uniforms>

}  // namespace kEn
