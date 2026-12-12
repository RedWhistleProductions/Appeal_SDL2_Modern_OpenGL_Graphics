#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <windows.h>
#include "../.deps/imgui/imgui_internal.h"
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error("Failed: " #x);                                 \
  } while (0)
template <class T> T Fn(HMODULE p, const char *name) {
  auto fn = GetProcAddress(p, name);
  CHECK(fn);
  return reinterpret_cast<T>(fn);
}
std::vector<unsigned char> Read() {
  std::vector<unsigned char> v(256 * 256 * 4);
  glReadBuffer(GL_COLOR_ATTACHMENT0);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  glReadPixels(0, 0, 256, 256, GL_RGBA, GL_UNSIGNED_BYTE, v.data());
  CHECK(glGetError() == GL_NO_ERROR);
  return v;
}
double Center(const std::vector<unsigned char> &v) {
  double sum = 0, count = 0;
  for (int y = 0; y < 256; ++y)
    for (int x = 0; x < 256; ++x) {
      auto i = (y * 256 + x) * 4;
      if (v[i + 1] > v[i] * 2 && v[i + 1] > v[i + 2] * 2 && v[i + 1] > 40) {
        sum += x;
        ++count;
      }
    }
  if (count <= 800)
    std::cerr << "Actor green pixels: " << count << " (expected >800)\n";
  CHECK(count > 800);
  return sum / count;
}
int main(int argc, char **argv) try {
  CHECK(argc >= 3);
  auto p = LoadLibraryA(argv[1]);
  CHECK(p);
  Fn<void (*)()>(p, "Constructor")();
  Fn<void (*)(std::string)>(p, "Set_Paths")(argv[2]);
  Fn<void (*)(std::string, std::string, int, int)>(p, "Add_Window")(
      "Main", "Appeal skeletal animation check", 256, 256);
  Fn<void (*)(std::string, float, float, float, float, float, float)>(
      p, "Set_Ortho")("Main", -2, 2, -2, 2, -10, 10);
  Fn<void (*)(std::string, float, float, float)>(p, "Set_Camera_Location")(
      "Main", 0, 0, 0);
  // Read a retained FBO, never a compositor-dependent front buffer or an
  // undefined back buffer after SwapWindow. Render leaves this target bound.
  auto gen = reinterpret_cast<PFNGLGENFRAMEBUFFERSPROC>(SDL_GL_GetProcAddress("glGenFramebuffers"));
  auto bind = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(SDL_GL_GetProcAddress("glBindFramebuffer"));
  auto attach = reinterpret_cast<PFNGLFRAMEBUFFERTEXTURE2DPROC>(SDL_GL_GetProcAddress("glFramebufferTexture2D"));
  auto status = reinterpret_cast<PFNGLCHECKFRAMEBUFFERSTATUSPROC>(SDL_GL_GetProcAddress("glCheckFramebufferStatus"));
  auto destroy = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(SDL_GL_GetProcAddress("glDeleteFramebuffers"));
  CHECK(gen && bind && attach && status && destroy);
  GLuint fbo=0, color=0, depth=0; gen(1,&fbo); bind(GL_FRAMEBUFFER,fbo);
  glGenTextures(1,&color); glBindTexture(GL_TEXTURE_2D,color);
  glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,256,256,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
  attach(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,color,0);
  glGenTextures(1,&depth); glBindTexture(GL_TEXTURE_2D,depth);
  glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,256,256,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
  attach(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depth,0);
  glDrawBuffer(GL_COLOR_ATTACHMENT0);
  CHECK(status(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
  auto load = Fn<bool (*)(std::string, std::string)>(p, "Load_Actor");
  CHECK(load("Test", "Fixture.glb"));
  auto play =
      Fn<bool (*)(std::string, std::string, double)>(p, "Play_Actor_Clip");
  auto step = Fn<void (*)(std::string, double)>(p, "Step_Actor");
  auto render = Fn<void (*)()>(p, "Render");
  render();
  auto initial = Read();
  double start = Center(initial);
  CHECK(play("Test", "Move", 0));
  step("Test", 1);
  render();
  auto moved = Read();
  double end = Center(moved);
  // 50% normalized root/hand weights: one unit hand motion gives 0.5 units = 32
  // pixels.
  CHECK(std::abs((end - start) - 32) < 2);
  Fn<void (*)(std::string, std::string, float)>(p, "Set_Actor_Morph")(
      "Test", "Wide", 1);
  render();
  auto morph = Read();
  CHECK(std::abs((Center(morph) - end) - 12.8) < 2);
  auto material=Fn<void(*)(std::string,int,std::string,float,float,float)>(p,"Actor_Material");
  const unsigned char blue[]={0,0,255,255};CHECK(Fn<bool(*)(const char*,int,int,int,const unsigned char*)>(p,"Video_Upload")("Blue",1,1,4,blue));
  material("Test",0,"Blue",1,1,1);render();auto textured=Read();size_t blueCount=0;for(size_t i=0;i<textured.size();i+=4)if(textured[i+2]>40&&textured[i]<10&&textured[i+1]<10)++blueCount;CHECK(blueCount>800);
  material("Test",0,"",.1f,.9f,.2f);render();CHECK(Read()==morph);
  CHECK(play("Test", "Turn", 1));
  render();
  CHECK(std::abs(Center(Read()) - Center(morph)) < 2);
  step("Test", .5);
  render();
  CHECK(Read() != morph);
  // Customization profile round trip and transactional rejection.
  auto profile = std::string(argv[2]) + "/custom.profile";
  auto save = Fn<void (*)(std::string, std::string)>(p, "Save_Actor_Profile"),
       restore =
           Fn<void (*)(std::string, std::string)>(p, "Load_Actor_Profile");
  save("Test", profile);
  render();
  auto customized = Read();
  Fn<void (*)(std::string, std::string, float)>(p, "Set_Actor_Morph")(
      "Test", "Wide", 0);
  restore("Test", profile);
  render();
  CHECK(Read() == customized);
  {
    std::ofstream invalid(profile);
    invalid << "Appeal_Actor_Profile 1 \"Fixture.glb\"\nMorph \"Wide\" "
               "0\nUnknown\n";
  }
  bool rejected = false;
  try {
    restore("Test", profile);
  } catch (...) {
    rejected = true;
  }
  CHECK(rejected);
  render();
  CHECK(Read() == customized);
  rejected = false;
  try {
    load("Test", "Missing.glb");
  } catch (...) {
    rejected = true;
  }
  CHECK(rejected);
  render();
  CHECK(Read() == customized);
  // Independent actor players: seeking one never changes the other.
  CHECK(load("Other", "Fixture.glb"));
  auto info = Fn<std::string (*)(std::string, std::string)>(p, "Actor_Info");
  CHECK(info("Other", "Clip").empty());
  Fn<void (*)(std::string)>(p, "Free_Asset")("Other");
  // Both starter humanoid rigs can load, animate, morph and release in the real
  // renderer.
  for (const auto &base : {"Male_Base.glb", "Female_Base.glb"}) {
    CHECK(load("Human", base));
    play("Human", "Wave", 0);
    step("Human", .5);
    Fn<void (*)(std::string, std::string, float)>(p, "Set_Actor_Morph")(
        "Human", "Shoulder_Width", .7f);
    render();
    CHECK(glGetError() == GL_NO_ERROR);
    Fn<void (*)(std::string)>(p, "Free_Asset")("Human");
  }
  // Attachment follows the animated node and cannot form cycles.
  CHECK(load("Tool", "Fixture.glb"));
  Fn<void (*)(std::string, float, float, float)>(p, "Set_Scale")("Tool", .2f,
                                                                 .2f, .2f);
  Fn<void (*)(std::string, int, std::string, float, float, float)>(
      p, "Actor_Material")("Tool", 0, "", 1, 0, 0);
  Fn<void (*)(std::string, std::string, std::string)>(p, "Attach_Actor")(
      "Test", "Tool", "Hand");
  rejected = false;
  try {
    Fn<void (*)(std::string, std::string, std::string)>(p, "Attach_Actor")(
        "Tool", "Test", "Hand");
  } catch (...) {
    rejected = true;
  }
  CHECK(rejected);
  play("Test", "Move", 0);
  render();
  auto attached = Read();
  step("Test", 1);
  render();
  CHECK(Read() != attached);
  Fn<void (*)(std::string, std::string)>(p, "Detach_Actor")("Test", "Tool");
  Fn<void (*)(std::string)>(p, "Free_Asset")("Tool");
  // Wardrobe changes are atomic across slots, including a late invalid row.
  auto materials=Fn<bool (*)(std::string,std::string)>(p,"Actor_Materials");
  CHECK(info("Test","Model")=="Fixture.glb");
  render(); auto beforeMaterials=Read();
  CHECK(!materials("Test","0 \"Blue\" 1 1 1\n99 \"\" 1 1 1"));
  render(); CHECK(Read()==beforeMaterials);
  CHECK(materials("Test","0 \"Blue\" 1 1 1"));
  render(); auto wardrobePixels=Read();
  size_t wardrobeBlue=0;
  for(size_t i=0;i<wardrobePixels.size();i+=4)
    if(wardrobePixels[i+2]>40 && wardrobePixels[i]<10 && wardrobePixels[i+1]<10) ++wardrobeBlue;
  CHECK(wardrobeBlue>800);
  CHECK(!Fn<bool (*)(std::string,std::string)>(p,"Try_Load_Texture")("Blue","Missing.png"));
  render(); CHECK(Read()==wardrobePixels);
  CHECK(!materials("Test","0 \"Missing\" 1 1 1"));
  render(); CHECK(Read()==wardrobePixels);
  CHECK(!materials("Test","0 \"\" 1 0 0\n0 \"\" 0 1 0"));
  render(); CHECK(Read()==wardrobePixels);
  material("Test",0,"",.1f,.9f,.2f);
  std::cout << "ACTOR_MATERIAL_SET_ATOMIC_RENDER_PASSED\n";
  // Queue the real Dear ImGui editor in its regular frame lifecycle.
  Fn<void (*)(bool)>(p, "Set_GUI_Visible")(true);
  Fn<void (*)(std::string)>(p, "GUI_Begin")("Actor Customization");
  Fn<void (*)(std::string)>(p, "GUI_Actor_Editor")("Test");
  Fn<void (*)()>(p, "GUI_End_Window")();
  render();
  CHECK(glGetError() == GL_NO_ERROR);
  // Check rendered content height, rather than just successful script execution.
  // Omitting the frame reset reproduces the accumulating duplicate controls.
  auto beginFrame = Fn<void (*)()>(p, "GUI_Begin_Frame");
  auto beginWindow = Fn<void (*)(std::string)>(p, "GUI_Begin_Window");
  auto editor = Fn<void (*)(std::string)>(p, "GUI_Actor_Editor");
  auto endWindow = Fn<void (*)()>(p, "GUI_End_Window");
  auto context = Fn<ImGuiContext *(*)()>(p, "_ZN5ImGui17GetCurrentContextEv");
  auto panelHeight = [&]() {
    for (auto *window : context()->Windows)
      if (std::string(window->Name) == "Actor Customization")
        return window->ContentSize.y;
    throw std::runtime_error("Actor customization window missing");
  };
  auto panelFrame = [&](bool reset) {
    if (reset) beginFrame();
    beginWindow("Actor Customization"); editor("Test"); endWindow(); render();
  };
  for (int frame=0; frame<4; ++frame) panelFrame(true);
  const float singlePanel = panelHeight();
  CHECK(singlePanel > 100);
  for (int frame=0; frame<4; ++frame) panelFrame(false);
  CHECK(panelHeight() > singlePanel * 2);
  for (int frame=0; frame<20; ++frame) {
    panelFrame(true);
    // ImGui computes content size from the preceding frame.
    if (frame>1) CHECK(std::abs(panelHeight()-singlePanel)<1);
  }
  std::cout << "ACTOR_GUI_FRAME_DUPLICATION_REGRESSION_PASSED\n";
  if (argc > 3) {
    auto pixels = Read();
    std::ofstream out(argv[3], std::ios::binary);
    out << "P6\n256 256\n255\n";
    for (int y = 255; y >= 0; --y)
      for (int x = 0; x < 256; ++x)
        out.write(
            reinterpret_cast<const char *>(pixels.data() + (y * 256 + x) * 4),
            3);
  }
  bind(GL_FRAMEBUFFER,0); destroy(1,&fbo); glDeleteTextures(1,&color); glDeleteTextures(1,&depth);
  Fn<void (*)()>(p, "Close_All")();
  Fn<void (*)()>(p, "Destructor")();
  FreeLibrary(p);
  std::cout << "ACTOR_GPU_RENDER_TESTS_PASSED\n";
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
