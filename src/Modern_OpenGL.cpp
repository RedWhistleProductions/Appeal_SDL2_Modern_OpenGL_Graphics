#include "Modern_OpenGL.h"
#ifdef __ANDROID__
#include "Actor.h"
#endif
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace {
// Attribute and uniform names follow SDL2_GL_Test's shader interface.
const char *Default_Vertex = R"GLSL(#version 330 core
in vec3 LVertexPos3D;
in vec2 texCoord;
in vec3 a_Normal;
in vec4 a_Color;
in vec4 a_Joints;
in vec4 a_Weights;
uniform bool u_Skinned;
uniform mat4 u_Bones[60];
uniform mat4 u_MVP;
uniform mat4 u_ModelView;
out vec2 v_TexCoord;
out vec3 v_Normal;
out vec4 v_Color;
void main() {
    mat4 skin=mat4(1.0);
    if(u_Skinned) skin=a_Weights.x*u_Bones[int(a_Joints.x)]+a_Weights.y*u_Bones[int(a_Joints.y)]+a_Weights.z*u_Bones[int(a_Joints.z)]+a_Weights.w*u_Bones[int(a_Joints.w)];
    gl_Position=u_MVP*skin*vec4(LVertexPos3D,1.0);
    v_TexCoord=texCoord;
    v_Normal=transpose(inverse(mat3(u_ModelView*skin)))*a_Normal;
    v_Color=a_Color;
}
)GLSL";
const char *Default_Fragment = R"GLSL(#version 330 core
in vec2 v_TexCoord;
in vec3 v_Normal;
in vec4 v_Color;
uniform sampler2D u_Texture;
uniform bool u_Textured;
uniform bool u_Lit;
out vec4 LFragment;
void main() {
    vec4 color=v_Color;
    if(u_Textured) color*=texture(u_Texture,v_TexCoord);
    if(u_Lit) {
        vec3 normal=normalize(v_Normal);
        float diffuse=max(dot(normal,normalize(vec3(2.5,4.0,4.0))),0.0);
        color.rgb*=vec3(0.28,0.28,0.30)+vec3(0.86,0.86,0.78)*diffuse;
    }
    LFragment=color;
}
)GLSL";
std::string Read(const std::filesystem::path &File) {
  std::ifstream stream(File, std::ios::binary);
  if (!stream)
    throw std::runtime_error("Cannot read shader: " + File.string());
  return {std::istreambuf_iterator<char>(stream),
          std::istreambuf_iterator<char>()};
}
} // namespace
Modern_OpenGL::Mat4 Modern_OpenGL::Unit() {
  return {{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}};
}
Modern_OpenGL::Mat4 Modern_OpenGL::Multiply(const Mat4 &a, const Mat4 &b) {
  Mat4 result{};
  for (int col = 0; col < 4; ++col)
    for (int row = 0; row < 4; ++row)
      for (int k = 0; k < 4; ++k)
        result.Data[col * 4 + row] += a.Data[k * 4 + row] * b.Data[col * 4 + k];
  return result;
}
Modern_OpenGL::Mat4 &Modern_OpenGL::Selected() {
  return Selected_Matrix == Matrix::Projection ? Projection : Model_View;
}
void Modern_OpenGL::Apply(const Mat4 &m) {
  Selected() = Multiply(Selected(), m);
}
Modern_OpenGL::Modern_OpenGL() : Projection(Unit()), Model_View(Unit()) {
#define LOAD(Name)                                                             \
  GL.Name =                                                                    \
      reinterpret_cast<decltype(GL.Name)>(SDL_GL_GetProcAddress("gl" #Name));  \
  if (!GL.Name)                                                                \
    throw std::runtime_error("OpenGL 3.3 entry point unavailable: gl" #Name);
  LOAD(CreateShader)
  LOAD(ShaderSource)
  LOAD(CompileShader) LOAD(GetShaderiv) LOAD(GetShaderInfoLog)
      LOAD(DeleteShader) LOAD(CreateProgram) LOAD(AttachShader)
          LOAD(BindAttribLocation) LOAD(LinkProgram) LOAD(GetProgramiv)
              LOAD(GetProgramInfoLog) LOAD(DeleteProgram) LOAD(UseProgram)
                  LOAD(GetUniformLocation) LOAD(Uniform1i)
                      LOAD(UniformMatrix4fv) LOAD(GenVertexArrays)
                          LOAD(BindVertexArray) LOAD(DeleteVertexArrays)
                              LOAD(GenBuffers) LOAD(BindBuffer) LOAD(BufferData)
                                  LOAD(DeleteBuffers)
                                      LOAD(EnableVertexAttribArray)
                                          LOAD(VertexAttribPointer)
                                              LOAD(ActiveTexture)
#undef LOAD
      // Compile before allocating buffers so failed construction owns no GPU
      // objects.
      Programs.emplace("", Link(Default_Vertex, Default_Fragment, "default"));
  GL.GenVertexArrays(1, &VAO);
  GL.GenBuffers(1, &VBO);
  GL.GenBuffers(1, &EBO);
  GL.BindVertexArray(VAO);
  GL.BindBuffer(GL_ARRAY_BUFFER, VBO);
  GL.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
  const int sizes[] = {3, 2, 3, 4, 4, 4};
  const size_t offsets[] = {
      offsetof(Vertex_Data, Position), offsetof(Vertex_Data, TexCoord),
      offsetof(Vertex_Data, Normal), offsetof(Vertex_Data, Color), offsetof(Vertex_Data, Joints), offsetof(Vertex_Data, Weights)};
  for (unsigned i = 0; i < 6; ++i) {
    GL.EnableVertexAttribArray(i);
    GL.VertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(Vertex_Data),
                           reinterpret_cast<void *>(offsets[i]));
  }
  GL.BindVertexArray(0);
}
Modern_OpenGL::~Modern_OpenGL() {
#ifdef __ANDROID__
  for(auto &entry:Actor_Cache){
    auto &b=entry.second;GL.DeleteBuffers(1,&b.vbo);GL.DeleteBuffers(1,&b.ebo);GL.DeleteVertexArrays(1,&b.vao);
  }
  Actor_Cache.clear();Cached_Bytes=0;
#endif
  for (auto &p : Programs)
    if (p.second.ID)
      GL.DeleteProgram(p.second.ID);
  if (EBO)
    GL.DeleteBuffers(1, &EBO);
  if (VBO)
    GL.DeleteBuffers(1, &VBO);
  if (VAO)
    GL.DeleteVertexArrays(1, &VAO);
}
GLuint Modern_OpenGL::Compile(GLenum type, const std::string &source,
                              const std::string &name) {
  GLuint id = GL.CreateShader(type);
#ifdef __ANDROID__
  std::string adapted=source;
  if(adapted.rfind("#version 330",0)==0){
    auto newline=adapted.find('\n');
    adapted="#version 300 es\nprecision highp float;\nprecision highp int;\n"+
      (newline==std::string::npos?std::string():adapted.substr(newline+1));
  }
  const char *text=adapted.c_str();
#else
  const char *text = source.c_str();
#endif
  GL.ShaderSource(id, 1, &text, nullptr);
  GL.CompileShader(id);
  GLint success = 0;
  GL.GetShaderiv(id, GL_COMPILE_STATUS, &success);
  if (!success) {
    GLint size = 0;
    GL.GetShaderiv(id, GL_INFO_LOG_LENGTH, &size);
    std::string log(size > 0 ? size : 1, '\0');
    GL.GetShaderInfoLog(id, int(log.size()), nullptr, log.data());
    GL.DeleteShader(id);
    throw std::runtime_error("Shader compilation failed (" + name +
                             "): " + log);
  }
  return id;
}
Modern_OpenGL::Program Modern_OpenGL::Link(const std::string &vertex,
                                           const std::string &fragment,
                                           const std::string &name) {
  GLuint vs = 0, fs = 0, id = 0;
  try {
    vs = Compile(GL_VERTEX_SHADER, vertex, name + " vertex");
    fs = Compile(GL_FRAGMENT_SHADER, fragment, name + " fragment");
    id = GL.CreateProgram();
    GL.AttachShader(id, vs);
    GL.AttachShader(id, fs);
    const char *names[] = {"LVertexPos3D", "texCoord", "a_Normal", "a_Color", "a_Joints", "a_Weights"};
    for (unsigned i = 0; i < 6; ++i)
      GL.BindAttribLocation(id, i, names[i]);
    GL.LinkProgram(id);
    GLint success = 0;
    GL.GetProgramiv(id, GL_LINK_STATUS, &success);
    if (!success) {
      GLint size = 0;
      GL.GetProgramiv(id, GL_INFO_LOG_LENGTH, &size);
      std::string log(size > 0 ? size : 1, '\0');
      GL.GetProgramInfoLog(id, int(log.size()), nullptr, log.data());
      throw std::runtime_error("Shader link failed (" + name + "): " + log);
    }
    GL.DeleteShader(vs);
    GL.DeleteShader(fs);
    return {id, {}};
  } catch (...) {
    if (vs)
      GL.DeleteShader(vs);
    if (fs)
      GL.DeleteShader(fs);
    if (id)
      GL.DeleteProgram(id);
    throw;
  }
}
Modern_OpenGL::Program &Modern_OpenGL::Get_Program(const std::string &file) {
  auto found = Programs.find(file);
  if (found != Programs.end())
    return found->second;
  std::filesystem::path config(file);
  std::istringstream lines(Read(config));
  std::string line, vertex, fragment;
  std::vector<std::string> uniformNames;
  while (std::getline(lines, line)) {
    std::istringstream input(line);
    std::string command;
    input >> command;
    if (command.empty() || command.rfind("//", 0) == 0 || command[0] == '#')
      continue;
    if (command == "Init_Shader") {
      std::string stage, name, path;
      input >> stage >> std::quoted(name) >> std::quoted(path);
      if (path.empty())
        throw std::runtime_error("Invalid Init_Shader in " + file);
      auto source = Read(config.parent_path() / path);
      if (stage == "GL_VERTEX_SHADER")
        vertex = source;
      else if (stage == "GL_FRAGMENT_SHADER")
        fragment = source;
      else
        throw std::runtime_error("Unsupported shader stage in " + file);
    } else if (command == "Set_GL_Version") {
      int major = 0, minor = 0;
      input >> major >> minor;
      GLint actualMajor = 0, actualMinor = 0;
      glGetIntegerv(GL_MAJOR_VERSION, &actualMajor);
      glGetIntegerv(GL_MINOR_VERSION, &actualMinor);
#ifdef __ANDROID__
      // A 3.3 core shader config can be compiled as GLSL ES 300; actual
      // shader compilation still rejects unsupported desktop shader syntax.
      if(major==3 && minor==3 && actualMajor>=3){major=3;minor=0;}
#endif
      if (major > actualMajor || (major == actualMajor && minor > actualMinor))
        throw std::runtime_error("Shader requires a newer OpenGL context: " +
                                 file);
    } else if (command == "Set_Attribute_Data") {
      std::string name, type;
      int index = -1, size = 0;
      input >> name >> index >> size >> std::quoted(type);
      const char *names[] = {"LVertexPos3D", "texCoord", "a_Normal", "a_Color", "a_Joints", "a_Weights"};
      const int sizes[] = {3, 2, 3, 4, 4, 4};
      if (index < 0 || index > 3 || name != names[index] ||
          size != sizes[index] || type != "GLfloat")
        throw std::runtime_error(
            "Shader attribute does not match the Appeal vertex layout: " +
            file);
    } else if (command == "Get_Uniform_Location") {
      std::string name;
      input >> std::quoted(name);
      if (name.empty())
        throw std::runtime_error("Missing uniform name in " + file);
      uniformNames.push_back(name);
    } else if (command == "Done")
      break;
    else if (command != "Build")
      throw std::runtime_error("Unknown shader configuration command: " +
                               command);
  }
  if (vertex.empty() || fragment.empty())
    throw std::runtime_error(
        "Shader config requires vertex and fragment stages: " + file);
  auto &program =
      Programs.emplace(file, Link(vertex, fragment, file)).first->second;
  for (const auto &name : uniformNames)
    Uniform(program, name);
  return program;
}
GLint Modern_OpenGL::Uniform(Program &p, const std::string &name) {
  auto i = p.Uniforms.find(name);
  if (i != p.Uniforms.end())
    return i->second;
  return p.Uniforms.emplace(name, GL.GetUniformLocation(p.ID, name.c_str()))
      .first->second;
}
void Modern_OpenGL::Validate_Shader(const std::string &file) {
  Get_Program(file);
}
void Modern_OpenGL::Invalidate_Shader(const std::string &file) {
  auto i = Programs.find(file);
  if (i != Programs.end() && !file.empty()) {
    GL.DeleteProgram(i->second.ID);
    Programs.erase(i);
  }
}
void Modern_OpenGL::Matrix_Mode(Matrix which) { Selected_Matrix = which; }
void Modern_OpenGL::Identity() { Selected() = Unit(); }
void Modern_OpenGL::Ortho(double l, double r, double b, double t, double n,
                          double f) {
  Mat4 m{};
  m.Data[0] = float(2 / (r - l));
  m.Data[5] = float(2 / (t - b));
  m.Data[10] = float(-2 / (f - n));
  m.Data[12] = float(-(r + l) / (r - l));
  m.Data[13] = float(-(t + b) / (t - b));
  m.Data[14] = float(-(f + n) / (f - n));
  m.Data[15] = 1;
  Apply(m);
}
void Modern_OpenGL::Frustum(double l, double r, double b, double t, double n,
                            double f) {
  Mat4 m{};
  m.Data[0] = float(2 * n / (r - l));
  m.Data[5] = float(2 * n / (t - b));
  m.Data[8] = float((r + l) / (r - l));
  m.Data[9] = float((t + b) / (t - b));
  m.Data[10] = float(-(f + n) / (f - n));
  m.Data[11] = -1;
  m.Data[14] = float(-2 * f * n / (f - n));
  Apply(m);
}
void Modern_OpenGL::Translate(float x, float y, float z) {
  Mat4 m = Unit();
  m.Data[12] = x;
  m.Data[13] = y;
  m.Data[14] = z;
  Apply(m);
}
void Modern_OpenGL::Scale(float x, float y, float z) {
  Mat4 m = Unit();
  m.Data[0] = x;
  m.Data[5] = y;
  m.Data[10] = z;
  Apply(m);
}
void Modern_OpenGL::Rotate(float degrees, float x, float y, float z) {
  float len = std::sqrt(x * x + y * y + z * z);
  if (len == 0)
    return;
  x /= len;
  y /= len;
  z /= len;
  float a = degrees * 3.14159265358979323846f / 180, c = std::cos(a),
        s = std::sin(a), v = 1 - c;
  Mat4 m = Unit();
  m.Data[0] = x * x * v + c;
  m.Data[4] = x * y * v - z * s;
  m.Data[8] = x * z * v + y * s;
  m.Data[1] = y * x * v + z * s;
  m.Data[5] = y * y * v + c;
  m.Data[9] = y * z * v - x * s;
  m.Data[2] = z * x * v - y * s;
  m.Data[6] = z * y * v + x * s;
  m.Data[10] = z * z * v + c;
  Apply(m);
}
void Modern_OpenGL::Push() {
  (Selected_Matrix == Matrix::Projection ? Projection_Stack : Model_View_Stack)
      .push_back(Selected());
}
void Modern_OpenGL::Pop() {
  auto &stack = Selected_Matrix == Matrix::Projection ? Projection_Stack
                                                      : Model_View_Stack;
  if (stack.empty())
    throw std::runtime_error("Renderer matrix stack underflow");
  Selected() = stack.back();
  stack.pop_back();
}
void Modern_OpenGL::Color(float r, float g, float b, float a) {
  Current.Color[0] = r;
  Current.Color[1] = g;
  Current.Color[2] = b;
  Current.Color[3] = a;
}
void Modern_OpenGL::Color_Bytes(unsigned char r, unsigned char g,
                                unsigned char b, unsigned char a) {
  Color(r / 255.f, g / 255.f, b / 255.f, a / 255.f);
}
void Modern_OpenGL::Normal(float x, float y, float z) {
  Current.Normal[0] = x;
  Current.Normal[1] = y;
  Current.Normal[2] = z;
}
void Modern_OpenGL::UV(float u, float v) {
  Current.TexCoord[0] = u;
  Current.TexCoord[1] = v;
}
void Modern_OpenGL::Vertex(float x, float y, float z) {
  if (!Building)
    throw std::runtime_error("Vertex outside renderer batch");
  Current.Position[0] = x;
  Current.Position[1] = y;
  Current.Position[2] = z;
  Vertices.push_back(Current);
}
void Modern_OpenGL::Begin(Primitive mode) {
  if (Building)
    throw std::runtime_error("Nested renderer batch");
  Building = true;
  Mode = mode;
  Vertices.clear();
  Indices.clear();
}
void Modern_OpenGL::End() {
  if (!Building)
    throw std::runtime_error("No renderer batch");
  Building = false;
  if (Vertices.empty())
    return;
  const size_t group = Mode == Primitive::Quads       ? 4
                       : Mode == Primitive::Triangles ? 3
                                                      : 2;
  if (Vertices.size() % group)
    throw std::runtime_error("Incomplete renderer primitive");
  if (Mode == Primitive::Quads) {
    for (unsigned i = 0; i < Vertices.size(); i += 4)
      for (unsigned j : {0u, 1u, 2u, 0u, 2u, 3u})
        Indices.push_back(i + j);
  } else {
    for (unsigned i = 0; i < Vertices.size(); ++i)
      Indices.push_back(i);
  }
  auto &program = Get_Program(Selected_Shader);
  GL.UseProgram(program.ID);
  GL.ActiveTexture(GL_TEXTURE0);
  Mat4 mvp = Multiply(Projection, Model_View);
  GL.UniformMatrix4fv(Uniform(program, "u_MVP"), 1, GL_FALSE, mvp.Data.data());
  GL.UniformMatrix4fv(Uniform(program, "u_ModelView"), 1, GL_FALSE,
                      Model_View.Data.data());
  GL.Uniform1i(Uniform(program, "u_Texture"), 0);
  GL.Uniform1i(Uniform(program, "u_Textured"), Textured);
  GL.Uniform1i(Uniform(program, "u_Lit"), Lit);
  if(Skin_Palette.size()>60)throw std::runtime_error("Skin palette exceeds renderer limit");
  GL.Uniform1i(Uniform(program,"u_Skinned"),!Skin_Palette.empty());
  if(!Skin_Palette.empty())GL.UniformMatrix4fv(Uniform(program,"u_Bones[0]"),GLsizei(Skin_Palette.size()),GL_FALSE,Skin_Palette[0].Data.data());
  GL.BindVertexArray(VAO);
  GL.BindBuffer(GL_ARRAY_BUFFER, VBO);
  GL.BufferData(GL_ARRAY_BUFFER, Vertices.size() * sizeof(Vertex_Data),
                Vertices.data(), GL_STREAM_DRAW);
  GL.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
  GL.BufferData(GL_ELEMENT_ARRAY_BUFFER, Indices.size() * sizeof(unsigned),
                Indices.data(), GL_STREAM_DRAW);
  glDrawElements(Mode == Primitive::Lines ? GL_LINES : GL_TRIANGLES,
                 GLsizei(Indices.size()), GL_UNSIGNED_INT, nullptr);
  GL.BindVertexArray(0);
  GL.UseProgram(0);
}
#ifdef __ANDROID__
bool Modern_OpenGL::Draw_Cached_Actor(const Bananas3D::Primitive &primitive,
     const std::shared_ptr<cgltf_data> &owner,bool skin){
  if(primitive.vertices.empty()||primitive.indices.empty())return true;
  auto found=Actor_Cache.find(&primitive);
  if(found!=Actor_Cache.end()&&found->second.owner.expired()){
    auto &b=found->second;GL.DeleteBuffers(1,&b.vbo);GL.DeleteBuffers(1,&b.ebo);
    GL.DeleteVertexArrays(1,&b.vao);Cached_Bytes-=b.bytes;Actor_Cache.erase(found);
    found=Actor_Cache.end();
  }
  if(found==Actor_Cache.end()){
    for(auto it=Actor_Cache.begin();it!=Actor_Cache.end();){
      if(it->second.owner.expired()){
        auto &b=it->second;GL.DeleteBuffers(1,&b.vbo);GL.DeleteBuffers(1,&b.ebo);
        GL.DeleteVertexArrays(1,&b.vao);Cached_Bytes-=b.bytes;it=Actor_Cache.erase(it);
      }else ++it;
    }
    const size_t requested=primitive.vertices.size()*sizeof(Vertex_Data)+primitive.indices.size()*sizeof(unsigned);
    // Device graphics memory is not the same as compressed asset size.
    // Keep a bounded GPU cache; exceptionally large geometry can stream.
    if(requested>256ULL*1024*1024||Cached_Bytes+requested>256ULL*1024*1024)return false;
    std::vector<Vertex_Data> packed;packed.reserve(primitive.vertices.size());
    for(const auto &v:primitive.vertices){
      Vertex_Data item{};
      std::copy(v.position.begin(),v.position.end(),item.Position);
      std::copy(v.uv.begin(),v.uv.end(),item.TexCoord);
      std::copy(v.normal.begin(),v.normal.end(),item.Normal);
      if(skin){
        std::copy(v.joints.begin(),v.joints.end(),item.Joints);
        std::copy(v.weights.begin(),v.weights.end(),item.Weights);
      }else item.Weights[0]=1;
      packed.push_back(item);
    }
    Cached_Actor_Batch b{};b.owner=owner;b.bytes=requested;b.count=GLsizei(primitive.indices.size());
    GL.GenVertexArrays(1,&b.vao);GL.GenBuffers(1,&b.vbo);GL.GenBuffers(1,&b.ebo);
    GL.BindVertexArray(b.vao);
    GL.BindBuffer(GL_ARRAY_BUFFER,b.vbo);
    GL.BufferData(GL_ARRAY_BUFFER,packed.size()*sizeof(Vertex_Data),packed.data(),GL_STATIC_DRAW);
    GL.BindBuffer(GL_ELEMENT_ARRAY_BUFFER,b.ebo);
    GL.BufferData(GL_ELEMENT_ARRAY_BUFFER,primitive.indices.size()*sizeof(unsigned),primitive.indices.data(),GL_STATIC_DRAW);
    const int sizes[]={3,2,3,4,4,4};
    const size_t offsets[]={offsetof(Vertex_Data,Position),offsetof(Vertex_Data,TexCoord),offsetof(Vertex_Data,Normal),offsetof(Vertex_Data,Color),offsetof(Vertex_Data,Joints),offsetof(Vertex_Data,Weights)};
    for(unsigned i=0;i<6;++i)if(i!=3){
      GL.EnableVertexAttribArray(i);
      GL.VertexAttribPointer(i,sizes[i],GL_FLOAT,GL_FALSE,sizeof(Vertex_Data),reinterpret_cast<void*>(offsets[i]));
    }
    GL.BindVertexArray(0);
    if(glGetError()!=GL_NO_ERROR){
      GL.DeleteBuffers(1,&b.vbo);GL.DeleteBuffers(1,&b.ebo);GL.DeleteVertexArrays(1,&b.vao);
      throw std::runtime_error("Failed to create Android indexed actor cache");
    }
    Cached_Bytes+=requested;
    found=Actor_Cache.emplace(&primitive,std::move(b)).first;
  }
  auto &program=Get_Program(Selected_Shader);
  GL.UseProgram(program.ID);GL.ActiveTexture(GL_TEXTURE0);
  Mat4 mvp=Multiply(Projection,Model_View);
  GL.UniformMatrix4fv(Uniform(program,"u_MVP"),1,GL_FALSE,mvp.Data.data());
  GL.UniformMatrix4fv(Uniform(program,"u_ModelView"),1,GL_FALSE,Model_View.Data.data());
  GL.Uniform1i(Uniform(program,"u_Texture"),0);
  GL.Uniform1i(Uniform(program,"u_Textured"),Textured);
  GL.Uniform1i(Uniform(program,"u_Lit"),Lit);
  if(Skin_Palette.size()>60)throw std::runtime_error("Skin palette exceeds renderer limit");
  GL.Uniform1i(Uniform(program,"u_Skinned"),!Skin_Palette.empty());
  if(!Skin_Palette.empty())GL.UniformMatrix4fv(Uniform(program,"u_Bones[0]"),GLsizei(Skin_Palette.size()),GL_FALSE,Skin_Palette[0].Data.data());
  GL.BindVertexArray(found->second.vao);
  glVertexAttrib4f(3,Current.Color[0],Current.Color[1],Current.Color[2],Current.Color[3]);
  glDrawElements(GL_TRIANGLES,found->second.count,GL_UNSIGNED_INT,nullptr);
  GL.BindVertexArray(0);GL.UseProgram(0);
  return true;
}
#endif
