#pragma once
#include <SDL2/SDL.h>
#ifdef __ANDROID__
#include <GLES3/gl3.h>
#else
#include <SDL2/SDL_opengl.h>
#endif
#include <array>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#ifdef __ANDROID__
#include <memory>
struct cgltf_data;
namespace Bananas3D {struct Primitive;}
#endif

// Core-profile renderer. Matrix/vertex state lives on the CPU, never in
// OpenGL's removed fixed-function pipeline. GPU resources belong to one SDL GL
// context.
class Modern_OpenGL {
public:
  enum class Matrix { Projection, Model_View };
  enum class Primitive { Triangles, Quads, Lines };
  struct Mat4 {
    std::array<float, 16> Data;
  };
  Modern_OpenGL();
  ~Modern_OpenGL();
  Modern_OpenGL(const Modern_OpenGL &) = delete;
  Modern_OpenGL &operator=(const Modern_OpenGL &) = delete;
  void Matrix_Mode(Matrix Which);
  void Identity();
  void Ortho(double Left, double Right, double Bottom, double Top, double Near,
             double Far);
  void Frustum(double Left, double Right, double Bottom, double Top,
               double Near, double Far);
  void Translate(float X, float Y, float Z);
  void Scale(float X, float Y, float Z);
  void Rotate(float Degrees, float X, float Y, float Z);
  void Push();
  void Pop();
  void Color(float R, float G, float B, float A);
  void Color_Bytes(unsigned char R, unsigned char G, unsigned char B,
                   unsigned char A);
  void Normal(float X, float Y, float Z);
  void UV(float U, float V);
  void Vertex(float X, float Y, float Z = 0);
  void Begin(Primitive Mode);
  void End();
  void Skin(const std::vector<Mat4> &palette) { Skin_Palette=palette; }
#ifdef __ANDROID__
  bool Draw_Cached_Actor(const Bananas3D::Primitive&, const std::shared_ptr<cgltf_data>&,bool skin);
#endif
  void Weights(const std::array<float,4> &joints,const std::array<float,4> &weights) { std::copy(joints.begin(),joints.end(),Current.Joints);std::copy(weights.begin(),weights.end(),Current.Weights); }
  void Transform(const Mat4 &matrix) { Apply(matrix); }
  void Lighting(bool Enabled) { Lit = Enabled; }
  void Texturing(bool Enabled) { Textured = Enabled; }
  void Shader_File(const std::string &File) { Selected_Shader = File; }
  void Validate_Shader(const std::string &File);
  void Invalidate_Shader(const std::string &File);

private:
  struct API {
#define GL_FUNCTION(Type, Name) Type Name = nullptr;
    GL_FUNCTION(PFNGLCREATESHADERPROC, CreateShader)
    GL_FUNCTION(PFNGLSHADERSOURCEPROC, ShaderSource)
    GL_FUNCTION(PFNGLCOMPILESHADERPROC, CompileShader)
    GL_FUNCTION(PFNGLGETSHADERIVPROC, GetShaderiv)
    GL_FUNCTION(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog)
    GL_FUNCTION(PFNGLDELETESHADERPROC, DeleteShader)
    GL_FUNCTION(PFNGLCREATEPROGRAMPROC, CreateProgram)
    GL_FUNCTION(PFNGLATTACHSHADERPROC, AttachShader)
    GL_FUNCTION(PFNGLBINDATTRIBLOCATIONPROC, BindAttribLocation)
    GL_FUNCTION(PFNGLLINKPROGRAMPROC, LinkProgram)
    GL_FUNCTION(PFNGLGETPROGRAMIVPROC, GetProgramiv)
    GL_FUNCTION(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog)
    GL_FUNCTION(PFNGLDELETEPROGRAMPROC, DeleteProgram)
    GL_FUNCTION(PFNGLUSEPROGRAMPROC, UseProgram)
    GL_FUNCTION(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation)
    GL_FUNCTION(PFNGLUNIFORM1IPROC, Uniform1i)
    GL_FUNCTION(PFNGLUNIFORMMATRIX4FVPROC, UniformMatrix4fv)
    GL_FUNCTION(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays)
    GL_FUNCTION(PFNGLBINDVERTEXARRAYPROC, BindVertexArray)
    GL_FUNCTION(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays)
    GL_FUNCTION(PFNGLGENBUFFERSPROC, GenBuffers)
    GL_FUNCTION(PFNGLBINDBUFFERPROC, BindBuffer)
    GL_FUNCTION(PFNGLBUFFERDATAPROC, BufferData)
    GL_FUNCTION(PFNGLDELETEBUFFERSPROC, DeleteBuffers)
    GL_FUNCTION(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray)
    GL_FUNCTION(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer)
    GL_FUNCTION(PFNGLACTIVETEXTUREPROC, ActiveTexture)
#undef GL_FUNCTION
  } GL;
  struct Program {
    GLuint ID = 0;
    std::map<std::string, GLint> Uniforms;
  };
  struct Vertex_Data {
    float Position[3], TexCoord[2], Normal[3], Color[4], Joints[4], Weights[4];
  };
  std::map<std::string, Program> Programs;
#ifdef __ANDROID__
  struct Cached_Actor_Batch {GLuint vao=0,vbo=0,ebo=0;GLsizei count=0;size_t bytes=0;std::weak_ptr<cgltf_data> owner;};
  std::map<const Bananas3D::Primitive*,Cached_Actor_Batch> Actor_Cache;
  size_t Cached_Bytes=0;
#endif
  GLuint VAO = 0, VBO = 0, EBO = 0;
  Mat4 Projection, Model_View;
  Matrix Selected_Matrix = Matrix::Model_View;
  std::vector<Mat4> Projection_Stack, Model_View_Stack;
  std::vector<Vertex_Data> Vertices;
  std::vector<unsigned> Indices;
  Vertex_Data Current = {{0, 0, 0}, {0, 0}, {0, 0, 1}, {1, 1, 1, 1}, {0,0,0,0}, {0,0,0,0}};
  Primitive Mode = Primitive::Triangles;
  bool Lit = false, Textured = false, Building = false;
  std::string Selected_Shader;
  std::vector<Mat4> Skin_Palette;
  static Mat4 Unit();
  static Mat4 Multiply(const Mat4 &A, const Mat4 &B);
  Mat4 &Selected();
  void Apply(const Mat4 &Matrix);
  GLuint Compile(GLenum Type, const std::string &Source,
                 const std::string &Name);
  Program Link(const std::string &Vertex, const std::string &Fragment,
               const std::string &Name);
  Program &Get_Program(const std::string &File);
  GLint Uniform(Program &Program, const std::string &Name);
};
