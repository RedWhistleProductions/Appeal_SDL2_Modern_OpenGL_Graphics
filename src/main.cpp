#include <string>
#include <cstdlib>
static std::string Appeal_Default_Resources() { const char *p=std::getenv("APPEAL_RESOURCE_FOLDER");return p&&*p?p:"./Resources"; }
#include "../../../../Modules/Appeal_Module_Graphics/src/Animations.h"
#include <chrono>
#include "imgui_internal.h"
#include <stdexcept>
#ifdef __MINGW32__
    #include "SDL2/SDL.h"
    #include "SDL2/SDL_image.h"
    #include "SDL2/SDL_ttf.h"
    #include "SDL2/SDL_opengl.h"
    #include "SDL2/SDL_syswm.h"
    #include <windows.h>
#endif

#ifdef __linux__
    #include <SDL2/SDL.h>
    #include <SDL2/SDL_image.h>
    #include <SDL2/SDL_ttf.h>
    #ifdef __ANDROID__
    #include <GLES3/gl3.h>
    #include <android/log.h>
    #else
    #include <SDL2/SDL_opengl.h>
    #endif
#endif

#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#include "Modern_OpenGL.h"
#ifdef __ANDROID__
#include "Android_Texture_Policy.h"
#include <cstring>
#endif
#include "Actor.h"
#include <memory>
#include <set>

#ifdef APPEAL_USE_ASSIMP
    #include <assimp/Importer.hpp>
    #include <assimp/postprocess.h>
    #include <assimp/scene.h>
#endif

#include <cmath>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <iomanip>
#include <climits>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// VAOs are context-local even when SDL shares textures and shader objects.
std::map<SDL_GLContext,std::unique_ptr<Modern_OpenGL>> Renderers;
Modern_OpenGL& Renderer()
{
    auto found=Renderers.find(SDL_GL_GetCurrentContext());
    if(found==Renderers.end()) throw std::runtime_error("No current modern OpenGL renderer");
    return *found->second;
}


const float Pi = 3.1415926535f;

float Degrees_To_Radians(float Degrees)
{
    return Degrees * Pi / 180.0f;
}

struct Vec3
{
    float X = 0.0f;
    float Y = 0.0f;
    float Z = 0.0f;
};

struct Vec2
{
    float X = 0.0f;
    float Y = 0.0f;
};

struct Window_State
{
    SDL_Window *Window = nullptr;
    SDL_GLContext GL_Context = nullptr;
    int Width = 0;
    int Height = 0;
    SDL_Color Clear_Color = {24, 28, 34, 255};
    int View_X = 0;
    int View_Y = 0;
    int View_W = 0;
    int View_H = 0;
    bool Custom_Viewport = false;
    GLuint Editor_Texture = 0, Editor_FBO = 0, Editor_Depth = 0;
#ifdef __ANDROID__
    GLuint Mobile_FBO=0,Mobile_Color=0,Mobile_Depth=0;
    int Mobile_Width=0,Mobile_Height=0;
    GLint Mobile_Default_FBO=0;
    bool Mobile_Target_Active=false;
#endif
    bool Perspective = true;
    float Fovy = 45.0f;
    float Near = 0.1f;
    float Far = 100.0f;
    float Ortho_Left = 0.0f;
    float Ortho_Right = 640.0f;
    float Ortho_Bottom = 360.0f;
    float Ortho_Top = 0.0f;
    Vec3 Camera_Location = {0.0f, 0.0f, -6.0f};
    Vec3 Camera_Orientation = {0.0f, 0.0f, 0.0f};
#ifdef __MINGW32__
    HICON Big_Icon = nullptr;
    HICON Small_Icon = nullptr;
#endif
};

struct Mesh_Triangle
{
    int A = 0;
    int B = 0;
    int C = 0;
    int Material = 0;
};

struct Mesh_Material
{
    std::string Texture_File;
    GLuint Texture_ID = 0;
    SDL_Color Diffuse = {120, 220, 170, 255};
};

struct Asset_State : public Bananas::Part
{
    std::string Actor_Status;
    std::array<char, 1024> Actor_Profile_Path{};
    std::shared_ptr<Bananas3D::Actor> Actor;
    std::map<int,std::string> Actor_Textures;
    std::vector<std::string> Actor_Owned_Textures;
    std::map<int,std::array<float,4>> Actor_Colors;
    struct Attachment { std::string Asset,Node; Bananas3D::Matrix Local=Bananas3D::Identity(); };
    std::vector<Attachment> Attachments;
    int Draw_Order = 0;
    bool Pixel_Rect = false;
    int Pixel_Width = 0, Pixel_Height = 0;
    std::string File;
    std::string Texture;
    std::string Shader;
    std::string Mesh;
    std::vector<Asset_State> Parts;
#ifdef __ANDROID__
    // Bounds apply only to ordinary top-level GLB actors, never attachments,
    // morphs, or custom geometry. Mutable skeletal poses use live palettes.
    std::vector<std::array<float,6>> Android_Primitive_Bounds;
    float Android_Static_Radius = -1;
    std::vector<std::array<float,4>> Android_Static_Primitive_Spheres;
    bool Android_Bounds_Valid = false;
#endif
    float Yaw = 0.0f;
    float Roll = 0.0f;
    float Scale_X = 1.0f;
    float Scale_Y = 1.0f;
    float Scale_Z = 1.0f;
};

struct Mesh_State
{
    std::string File;
    std::vector<Vec3> Vertices;
    std::vector<Vec3> Normals;
    std::vector<Vec2> UVs;
    std::vector<std::pair<int, int>> Edges;
    std::vector<Mesh_Triangle> Triangles;
    std::vector<Mesh_Material> Materials;
};

struct Texture_State
{
    std::string File;
    GLuint Texture = 0;
    int Width = 0;
    int Height = 0;
};

struct Font_State
{
    std::string File;
    int Size = 0;
    TTF_Font *Font = nullptr;
};

struct Text_Command
{
    std::string Font;
    std::string Text;
    float X = 0.0f;
    float Y = 0.0f;
    SDL_Color Color = {230, 236, 245, 255};
};

struct Rect_Command
{
    std::string Name;
    float X = 0.0f;
    float Y = 0.0f;
    float W = 0.0f;
    float H = 0.0f;
    SDL_Color Color = {255, 255, 255, 255};
};

struct GUI_Command
{
    std::string Kind;
    std::string Name;
    std::string Text;
    std::string Value_Text;
    std::string Extra_Text;
    std::string Tooltip_Text;
    int Min = 0;
    int Max = 0;
    int Value = 0;
    float Float_Min = 0.0f;
    float Float_Max = 0.0f;
    float Float_Value = 0.0f;
    float Float_Step = 0.0f;
    int Image_X = 0, Image_Y = 0, Image_W = 0, Image_H = 0, Image_Size = 0;
};

struct GUI_File_Picker_State
{
    std::string Root;
    std::string Start;
    std::string Current;
    std::string Selected;
    std::string Selected_Path;
    std::string Selected_Relative;
    bool Selected_Is_Directory = false;
    bool Changed = false;
    bool Initialized = false;
    int Selected_Index = -1;
};

struct GUI_Music_Picker_State
{
    GUI_File_Picker_State Picker;
    std::string Selected_Title;
    bool Recursive = false;
    struct Song { std::string Title, File; };
    std::vector<Song> Library;
    std::string Library_Root;
    bool Library_Ready = false;
};

struct Playlist_Item
{
    std::string Title;
    std::string File;
};

struct GUI_Playlist_State
{
    std::string File_Path;
    std::vector<Playlist_Item> Items;
    bool Changed = false;
    bool Loaded = false;
};

std::string Resources = (Appeal_Default_Resources()+"");
std::string Graphics_Path = (Appeal_Default_Resources()+"/Graphics/");
std::string Icon_Path = (Appeal_Default_Resources()+"/Graphics/Icons/");
std::string Texture_Path = (Appeal_Default_Resources()+"/Graphics/Textures/");
std::string Font_Path = (Appeal_Default_Resources()+"/Graphics/Fonts/");
std::string Shader_Path = (Appeal_Default_Resources()+"/Graphics/Shaders/");
std::string Mesh_Path = (Appeal_Default_Resources()+"/Graphics/Meshes/");
std::string Material_Path = (Appeal_Default_Resources()+"/Graphics/Materials/");
std::string GUI_Path = (Appeal_Default_Resources()+"/Graphics/GUI/");

std::map<std::string, Window_State> Windows;
std::map<std::string, Asset_State> Assets;
std::map<std::string, Texture_State> Textures;
std::map<std::string, Font_State> Fonts;
std::map<std::string, std::string> Shaders;
std::map<std::string, Mesh_State> Meshes;
std::vector<Text_Command> Text_Commands;
std::map<std::string, Rect_Command> Rect_Commands;
std::vector<GUI_Command> GUI_Commands;
std::map<std::string, bool> GUI_Clicked;
std::map<std::string, int> GUI_Slider_Values;
std::map<std::string, bool> GUI_Slider_Changed;
std::map<std::string, float> GUI_Float_Values;
std::map<std::string, bool> GUI_Float_Changed_Values;
struct Editor_Text_Style
{
    std::string File;
    int Size=13,R=230,G=230,B=230;
    ImFont *Font=nullptr;
};
std::map<std::string,Editor_Text_Style> Editor_Text_Styles;
bool Editor_Fonts_Dirty=false;
std::map<std::string, std::string> GUI_Text_Values;
std::map<std::string, bool> GUI_Text_Changed_Values;
std::map<std::string, int> GUI_Int_Values;
std::map<std::string, bool> GUI_Int_Changed_Values;
std::map<std::string, int> GUI_Selection_Values;
std::map<std::string, std::string> GUI_Selection_Text_Values;
std::map<std::string, bool> GUI_Selection_Changed_Values;
std::map<std::string, bool> GUI_Checkbox_Values;
std::map<std::string, bool> GUI_Checkbox_Changed_Values;
std::map<std::string, GUI_File_Picker_State> GUI_File_Pickers;
std::map<std::string, GUI_Music_Picker_State> GUI_Music_Pickers;
std::map<std::string, GUI_Playlist_State> GUI_Playlists;
std::map<std::string, bool> GUI_Window_Closed;
struct Window_Functions { std::string Close, Open; };
std::map<std::string, Window_Functions> GUI_Window_Functions;
void Run_Window_Function(const std::string &Name, bool Opening);

std::map<std::string, std::string> Music_Title_Cache;
std::map<std::string, std::string> GUI_Button_Functions;
std::map<std::string, std::string> GUI_Slider_Functions;
std::map<std::string, std::string> GUI_Checkbox_Functions;
std::map<std::string, std::string> GUI_Functions;
void (*Run_Function_Callback)(std::string Function) = nullptr;
void (*Run_Analog_Function_Callback)(std::string Function, int Value) = nullptr;
std::string Active_Asset;

std::string Focused_Window;
int Target_FPS = 60;
bool SDL_Ready = false;
bool IMG_Ready = false;
bool TTF_Ready = false;
bool ImGui_Ready = false;
SDL_Window* ImGui_Platform_Window = nullptr;
bool GUI_Visible = false;
bool GUI_Docking_Enabled = true;
bool GUI_Editor_Mode = false;
bool Editor_Layout_Checked = false;
bool Editor_Reset_Layout = false;
std::string Editor_Ini_Path;
std::string Editor_Last_Focus;
struct Viewport_Grid { int Columns=0, Rows=0, Source=-1; };
std::map<std::string, Viewport_Grid> Viewport_Grids;
struct Viewport_Input { int Drop_Cell=-1, Drop_Source=-2; int Z=-1,Yaw=45,Pitch=35,Orbit=0; int Held=0; int X=-1, Y=-1, Left=0, Right=0, Middle=0, Wheel=0, Hovered=0, Origin_X=0, Origin_Y=0, Width=0, Height=0; };
std::map<std::string, Viewport_Input> Viewport_Inputs;
#include "Editor_Voxels.h"
PFNGLGENFRAMEBUFFERSPROC Editor_Gen_FBO = nullptr;
PFNGLBINDFRAMEBUFFERPROC Editor_Bind_FBO = nullptr;
PFNGLFRAMEBUFFERTEXTURE2DPROC Editor_Attach_Texture = nullptr;
PFNGLCHECKFRAMEBUFFERSTATUSPROC Editor_Check_FBO = nullptr;
PFNGLDELETEFRAMEBUFFERSPROC Editor_Delete_FBO = nullptr;
PFNGLGENRENDERBUFFERSPROC Editor_Gen_Depth=nullptr;
PFNGLBINDRENDERBUFFERPROC Editor_Bind_Depth=nullptr;
PFNGLRENDERBUFFERSTORAGEPROC Editor_Depth_Storage=nullptr;
PFNGLFRAMEBUFFERRENDERBUFFERPROC Editor_Attach_Depth=nullptr;
PFNGLDELETERENDERBUFFERSPROC Editor_Delete_Depth=nullptr;
void Ensure_Editor_Target(Window_State &State)
{
    if(!Editor_Gen_FBO) {
        Editor_Gen_FBO = reinterpret_cast<PFNGLGENFRAMEBUFFERSPROC>(SDL_GL_GetProcAddress("glGenFramebuffers"));
        Editor_Bind_FBO = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(SDL_GL_GetProcAddress("glBindFramebuffer"));
        Editor_Attach_Texture = reinterpret_cast<PFNGLFRAMEBUFFERTEXTURE2DPROC>(SDL_GL_GetProcAddress("glFramebufferTexture2D"));
        Editor_Check_FBO = reinterpret_cast<PFNGLCHECKFRAMEBUFFERSTATUSPROC>(SDL_GL_GetProcAddress("glCheckFramebufferStatus"));
        Editor_Delete_FBO = reinterpret_cast<PFNGLDELETEFRAMEBUFFERSPROC>(SDL_GL_GetProcAddress("glDeleteFramebuffers"));
        Editor_Gen_Depth=reinterpret_cast<PFNGLGENRENDERBUFFERSPROC>(SDL_GL_GetProcAddress("glGenRenderbuffers"));
        Editor_Bind_Depth=reinterpret_cast<PFNGLBINDRENDERBUFFERPROC>(SDL_GL_GetProcAddress("glBindRenderbuffer"));
        Editor_Depth_Storage=reinterpret_cast<PFNGLRENDERBUFFERSTORAGEPROC>(SDL_GL_GetProcAddress("glRenderbufferStorage"));
        Editor_Attach_Depth=reinterpret_cast<PFNGLFRAMEBUFFERRENDERBUFFERPROC>(SDL_GL_GetProcAddress("glFramebufferRenderbuffer"));
        Editor_Delete_Depth=reinterpret_cast<PFNGLDELETERENDERBUFFERSPROC>(SDL_GL_GetProcAddress("glDeleteRenderbuffers"));
    }
    if(!Editor_Gen_FBO || !Editor_Bind_FBO || !Editor_Attach_Texture || !Editor_Check_FBO || !Editor_Delete_FBO || !Editor_Gen_Depth || !Editor_Bind_Depth || !Editor_Depth_Storage || !Editor_Attach_Depth || !Editor_Delete_Depth)
        throw std::runtime_error("Editor viewport requires OpenGL framebuffer support");
    if(!State.Editor_Texture) {
        glGenTextures(1, &State.Editor_Texture);
        glBindTexture(GL_TEXTURE_2D, State.Editor_Texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1400,800,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        Editor_Gen_FBO(1,&State.Editor_FBO);
        Editor_Bind_FBO(GL_FRAMEBUFFER,State.Editor_FBO);
        Editor_Attach_Texture(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,State.Editor_Texture,0);
        Editor_Gen_Depth(1,&State.Editor_Depth);
        Editor_Bind_Depth(GL_RENDERBUFFER,State.Editor_Depth);
        Editor_Depth_Storage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,1400,800);
        Editor_Attach_Depth(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,State.Editor_Depth);
        Editor_Bind_Depth(GL_RENDERBUFFER,0);
        if(Editor_Check_FBO(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Could not create the editor viewport framebuffer");
    }
    Editor_Bind_FBO(GL_FRAMEBUFFER,State.Editor_FBO);
}

bool DEBUG = false;

extern "C" void Delete_Window(std::string Name);

void Run_GUI_Function(const std::string &Name, int Value);
void Run_GUI_Digital_Function(const std::string &Name);
fs::path Canonical_Or_Absolute(fs::path Path);
void Destroy_Texture(Texture_State &State);
bool Make_Current_GL_Context();

std::string Directory_Name(std::string File)
{
    size_t Slash = File.find_last_of("/\\");
    if(Slash == std::string::npos)
    {
        return "";
    }
    return File.substr(0, Slash + 1);
}

std::string Normalize_Path(std::string Path)
{
    for(char &Character : Path)
    {
        if(Character == '\\') Character = '/';
    }
    return Path;
}

std::string Trim(std::string Text)
{
    size_t Start = 0;
    while(Start < Text.size() && std::isspace(static_cast<unsigned char>(Text[Start])))
    {
        ++Start;
    }

    size_t End = Text.size();
    while(End > Start && std::isspace(static_cast<unsigned char>(Text[End - 1])))
    {
        --End;
    }

    return Text.substr(Start, End - Start);
}

std::string Lower(std::string Text)
{
    std::transform(Text.begin(), Text.end(), Text.begin(), [](unsigned char Character)
    {
        return static_cast<char>(std::tolower(Character));
    });
    return Text;
}

std::string Extension_Of(std::string File)
{
    File = Normalize_Path(File);
    size_t Slash = File.find_last_of('/');
    size_t Dot = File.find_last_of('.');
    if(Dot == std::string::npos || (Slash != std::string::npos && Dot < Slash))
    {
        return "";
    }
    return Lower(File.substr(Dot));
}

#ifdef __ANDROID__
static int Android_Texture_Override=0;
static int Mobile_Render_Scale=100;
extern "C" void Set_Render_Scale(int percent) {
    if(percent<50||percent>100)throw std::runtime_error("Render scale must be 50-100 percent");
    Mobile_Render_Scale=percent;
}
extern "C" int Render_Scale(){return Mobile_Render_Scale;}
extern "C" void Set_Texture_Max_Size(int pixels) {
    if(pixels!=0&&(pixels<256||pixels>8192))throw std::runtime_error("Texture max size must be 0 (auto), or 256-8192");
    Android_Texture_Override=pixels;
}
extern "C" int Texture_Max_Size(){
    GLint hardware=0;
    if(SDL_GL_GetCurrentContext())glGetIntegerv(GL_MAX_TEXTURE_SIZE,&hardware);
    int requested=Android_Texture_Override;
    if(!requested){
        if(const char *env=std::getenv("APPEAL_ANDROID_TEXTURE_MAX")){
            try{int value=std::stoi(env);if(value>=256&&value<=8192)requested=value;}catch(...){}
        }
    }
    return AppealTexturePolicy::Cap(SDL_GetSystemRAM(),requested,hardware);
}
static void Read_Surface_RGBA(SDL_Surface *source,int x,int y,std::array<Uint8,4> &rgba){
    auto bytes=source->format->BytesPerPixel;
    const auto *pixel=static_cast<const Uint8*>(source->pixels)+size_t(y)*source->pitch+size_t(x)*bytes;
    Uint32 value=0;
    if(bytes==3){
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
        value=(Uint32(pixel[0])<<16)|(Uint32(pixel[1])<<8)|pixel[2];
#else
        value=pixel[0]|(Uint32(pixel[1])<<8)|(Uint32(pixel[2])<<16);
#endif
    }else std::memcpy(&value,pixel,bytes);
    SDL_GetRGBA(value,source->format,&rgba[0],&rgba[1],&rgba[2],&rgba[3]);
}
// Resize directly from the decoded image into the small final ABGR surface.
// Avoid converting the entire 8K decoded surface into a second 256 MiB buffer.
static SDL_Surface *Android_Scale_Surface(SDL_Surface *source,int width,int height){
    SDL_Surface *out=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ABGR8888);
    if(!out)return nullptr;
    bool sourceLock=SDL_MUSTLOCK(source),outLock=SDL_MUSTLOCK(out);
    if(sourceLock&&SDL_LockSurface(source)!=0){SDL_FreeSurface(out);return nullptr;}
    if(outLock&&SDL_LockSurface(out)!=0){if(sourceLock)SDL_UnlockSurface(source);SDL_FreeSurface(out);return nullptr;}
    for(int y=0;y<height;++y){
        float sy=std::max(0.f,(y+.5f)*source->h/height-.5f);
        int y0=std::min(source->h-1,int(sy)),y1=std::min(source->h-1,y0+1);
        float fy=sy-y0;auto *dst=static_cast<Uint8*>(out->pixels)+size_t(y)*out->pitch;
        for(int x=0;x<width;++x){
            float sx=std::max(0.f,(x+.5f)*source->w/width-.5f);
            int x0=std::min(source->w-1,int(sx)),x1=std::min(source->w-1,x0+1);
            float fx=sx-x0;std::array<Uint8,4>a,b,c,d;
            Read_Surface_RGBA(source,x0,y0,a);Read_Surface_RGBA(source,x1,y0,b);
            Read_Surface_RGBA(source,x0,y1,c);Read_Surface_RGBA(source,x1,y1,d);
            for(int k=0;k<4;++k)dst[x*4+k]=Uint8(std::clamp(int(std::lround((a[k]*(1-fx)+b[k]*fx)*(1-fy)+(c[k]*(1-fx)+d[k]*fx)*fy)),0,255));
        }
    }
    if(outLock)SDL_UnlockSurface(out);if(sourceLock)SDL_UnlockSurface(source);
    return out;
}
#endif


GLuint Create_GL_Texture_From_Surface(SDL_Surface *Loaded, int *Width = nullptr, int *Height = nullptr)
{
    if(!Loaded)return 0;
#ifdef __ANDROID__
    const int srcW=Loaded->w,srcH=Loaded->h,cap=Texture_Max_Size();
    auto fit=AppealTexturePolicy::Fit(srcW,srcH,cap);
    SDL_Surface *Surface=(fit.first!=srcW||fit.second!=srcH)
        ?Android_Scale_Surface(Loaded,fit.first,fit.second)
        :SDL_ConvertSurfaceFormat(Loaded,SDL_PIXELFORMAT_ABGR8888,0);
    if(Surface&& (Surface->w!=srcW||Surface->h!=srcH))
        __android_log_print(ANDROID_LOG_INFO,"AppealGLES","ANDROID_TEXTURE_SCALE %dx%d -> %dx%d cap=%d ramMB=%d",srcW,srcH,Surface->w,Surface->h,cap,SDL_GetSystemRAM());
#else
    SDL_Surface *Surface = SDL_ConvertSurfaceFormat(Loaded, SDL_PIXELFORMAT_ABGR8888, 0);
#endif
    SDL_FreeSurface(Loaded);
    if(Surface == nullptr)
    {
        if(DEBUG) std::cout << "Texture format conversion failed: " << SDL_GetError() << std::endl;
        return 0;
    }

    GLuint Texture = 0;
    glGenTextures(1, &Texture);
    glBindTexture(GL_TEXTURE_2D, Texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, Surface->w, Surface->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, Surface->pixels);

    if(Width != nullptr) *Width = Surface->w;
    if(Height != nullptr) *Height = Surface->h;
    SDL_FreeSurface(Surface);
    return Texture;
}

GLuint Load_GL_Texture_File(const std::string &File, int *Width = nullptr, int *Height = nullptr)
{
    SDL_Surface *Loaded = IMG_Load(File.c_str());
    if(Loaded == nullptr)
    {
        Loaded = SDL_LoadBMP(File.c_str());
    }

    if(Loaded == nullptr)
    {
        if(DEBUG) std::cout << "Texture did not load: " << File << std::endl
                  << "SDL_image Error: " << IMG_GetError() << std::endl
                  << "SDL Error: " << SDL_GetError() << std::endl;
        return 0;
    }

    return Create_GL_Texture_From_Surface(Loaded, Width, Height);
}

#ifdef APPEAL_USE_ASSIMP
GLuint Load_Assimp_Embedded_Texture(const aiScene *Scene, const aiString &Texture_Path)
{
    std::string Path = Texture_Path.C_Str();
    if(Path.size() < 2 || Path[0] != '*')
    {
        return 0;
    }

    int Texture_Index = -1;
    try
    {
        Texture_Index = std::stoi(Path.substr(1));
    }
    catch(...)
    {
        return 0;
    }

    if(Texture_Index < 0 || static_cast<unsigned int>(Texture_Index) >= Scene->mNumTextures)
    {
        return 0;
    }

    const aiTexture *Texture = Scene->mTextures[Texture_Index];
    if(Texture == nullptr)
    {
        return 0;
    }

    if(Texture->mHeight == 0)
    {
        SDL_RWops *RW = SDL_RWFromConstMem(Texture->pcData, Texture->mWidth);
        if(RW == nullptr)
        {
            return 0;
        }
        SDL_Surface *Surface = IMG_Load_RW(RW, 1);
        if(Surface == nullptr)
        {
            if(DEBUG) std::cout << "Embedded texture did not load: " << Path << std::endl
                      << "SDL_image Error: " << IMG_GetError() << std::endl;
            return 0;
        }
        return Create_GL_Texture_From_Surface(Surface);
    }

    SDL_Surface *Surface = SDL_CreateRGBSurfaceWithFormatFrom(
        Texture->pcData,
        Texture->mWidth,
        Texture->mHeight,
        32,
        Texture->mWidth * 4,
        SDL_PIXELFORMAT_ABGR8888
    );
    if(Surface == nullptr)
    {
        return 0;
    }

    SDL_Surface *Copy = SDL_ConvertSurfaceFormat(Surface, SDL_PIXELFORMAT_ABGR8888, 0);
    SDL_FreeSurface(Surface);
    if(Copy == nullptr)
    {
        return 0;
    }
    return Create_GL_Texture_From_Surface(Copy);
}
#endif

void Set_Viewport_Projection(const Window_State &Window)
{
    int View_W = Window.View_W > 0 ? Window.View_W : Window.Width;
    int View_H = Window.View_H > 0 ? Window.View_H : Window.Height;
    int View_X = Window.View_X;
    int View_Y = Window.View_Y;
    if(View_H <= 0) View_H = 1;

#ifdef __ANDROID__
    if(Window.Mobile_Target_Active)glViewport(0,0,Window.Mobile_Width,Window.Mobile_Height);
    else
#endif
    glViewport(View_X, View_Y, View_W, View_H);
    Renderer().Matrix_Mode(Modern_OpenGL::Matrix::Projection);
    Renderer().Identity();

    if(Window.Perspective)
    {
        double Aspect = static_cast<double>(View_W) / static_cast<double>(View_H);
        double Top = std::tan(Degrees_To_Radians(Window.Fovy) * 0.5) * Window.Near;
        double Bottom = -Top;
        double Right = Top * Aspect;
        double Left = -Right;
        Renderer().Frustum(Left, Right, Bottom, Top, Window.Near, Window.Far);
    }
    else
    {
        Renderer().Ortho(Window.Ortho_Left, Window.Ortho_Right, Window.Ortho_Bottom, Window.Ortho_Top, Window.Near, Window.Far);
    }
}

void Set_Model_View(const Window_State &Window)
{
    Renderer().Matrix_Mode(Modern_OpenGL::Matrix::Model_View);
    Renderer().Identity();
    Renderer().Rotate(-Window.Camera_Orientation.Z, 0.0f, 0.0f, 1.0f);
    Renderer().Rotate(-Window.Camera_Orientation.Y, 1.0f, 0.0f, 0.0f);
    Renderer().Rotate(-Window.Camera_Orientation.X, 0.0f, 1.0f, 0.0f);
    Renderer().Scale(1.0f, 1.0f, -1.0f);
    Renderer().Translate(-Window.Camera_Location.X, -Window.Camera_Location.Y, -Window.Camera_Location.Z);
}

void Set_2D_Projection(const Window_State &Window)
{
    Renderer().Matrix_Mode(Modern_OpenGL::Matrix::Projection);
    Renderer().Identity();
    Renderer().Ortho(0.0, Window.Width, Window.Height, 0.0, -1.0, 1.0);
    Renderer().Matrix_Mode(Modern_OpenGL::Matrix::Model_View);
    Renderer().Identity();
}

bool Ensure_SDL()
{
    if(SDL_Ready)
    {
        return true;
    }

    if(SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS) < 0)
    {
        if(DEBUG) std::cout << "SDL video could not initialize: " << SDL_GetError() << std::endl;
        return false;
    }

    SDL_Ready = true;

    int Image_Flags = IMG_INIT_JPG | IMG_INIT_PNG;
    int Image_Result = IMG_Init(Image_Flags);
    if((Image_Result & Image_Flags) != Image_Flags)
    {
        if(DEBUG) std::cout << "SDL_image partial initialization: " << IMG_GetError() << std::endl;
    }
    IMG_Ready = Image_Result != 0;

    if(TTF_Init() == 0)
    {
        TTF_Ready = true;
    }
    else
    {
        if(DEBUG) std::cout << "SDL_ttf could not initialize: " << TTF_GetError() << std::endl;
    }

    return true;
}

Window_State *Find_Window(std::string Name)
{
    auto It = Windows.find(Name);
    if(It == Windows.end())
    {
        if(DEBUG) std::cout << "Graphics window not found: " << Name << std::endl;
        return nullptr;
    }

    return &It->second;
}

bool Window_Exists(std::string Name)
{
    return Windows.find(Name) != Windows.end();
}

extern "C" int Window_Size(std::string Name, std::string Field)
{
    auto It = Windows.find(Name);
    if(It == Windows.end() || !It->second.Window) return 0;
    int W=0,H=0;
    if(Field=="Pixel_Width" || Field=="Pixel_Height") SDL_GL_GetDrawableSize(It->second.Window,&W,&H);
    else SDL_GetWindowSize(It->second.Window,&W,&H);
    if(Field=="Width" || Field=="Pixel_Width") return W;
    if(Field=="Height" || Field=="Pixel_Height") return H;
    return 0;
}

extern "C" bool Window_Open(std::string Name)
{
    return Window_Exists(Name);
}

#ifdef __ANDROID__
static void Mobile_Destroy_Target(Window_State &state){
    if(state.Mobile_Color)glDeleteRenderbuffers(1,&state.Mobile_Color);
    if(state.Mobile_Depth)glDeleteRenderbuffers(1,&state.Mobile_Depth);
    if(state.Mobile_FBO)glDeleteFramebuffers(1,&state.Mobile_FBO);
    state.Mobile_Color=state.Mobile_Depth=state.Mobile_FBO=0;
    state.Mobile_Width=state.Mobile_Height=0;
    state.Mobile_Target_Active=false;
}
static bool Mobile_Begin_Target(Window_State &state){
    if(Mobile_Render_Scale>=100||state.Custom_Viewport||!state.Perspective||GUI_Editor_Mode)return false;
    int w=std::max(1,state.Width*Mobile_Render_Scale/100);
    int h=std::max(1,state.Height*Mobile_Render_Scale/100);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING,&state.Mobile_Default_FBO);
    if(w!=state.Mobile_Width||h!=state.Mobile_Height||!state.Mobile_FBO){
        Mobile_Destroy_Target(state);
        glGenFramebuffers(1,&state.Mobile_FBO);glBindFramebuffer(GL_FRAMEBUFFER,state.Mobile_FBO);
        glGenRenderbuffers(1,&state.Mobile_Color);glBindRenderbuffer(GL_RENDERBUFFER,state.Mobile_Color);
        glRenderbufferStorage(GL_RENDERBUFFER,GL_RGBA8,w,h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,state.Mobile_Color);
        glGenRenderbuffers(1,&state.Mobile_Depth);glBindRenderbuffer(GL_RENDERBUFFER,state.Mobile_Depth);
        glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,w,h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,state.Mobile_Depth);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){
            glBindFramebuffer(GL_FRAMEBUFFER,state.Mobile_Default_FBO);
            Mobile_Destroy_Target(state);
            Mobile_Render_Scale=100;return false;
        }
        state.Mobile_Width=w;state.Mobile_Height=h;
        __android_log_print(ANDROID_LOG_INFO,"AppealGLES","ANDROID_RENDER_SCALE %dx%d -> %dx%d (%d%%)",state.Width,state.Height,w,h,Mobile_Render_Scale);
    }
    glBindFramebuffer(GL_FRAMEBUFFER,state.Mobile_FBO);
    state.Mobile_Target_Active=true;
    return true;
}
static void Mobile_End_Target(Window_State &state){
    if(!state.Mobile_Target_Active)return;
    // Blit actual lower-resolution scene only; ImGui, text and touch
    // controls remain the native drawable size and coordinate system.
    glBindFramebuffer(GL_READ_FRAMEBUFFER,state.Mobile_FBO);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,state.Mobile_Default_FBO);
    glBlitFramebuffer(0,0,state.Mobile_Width,state.Mobile_Height,0,0,state.Width,state.Height,GL_COLOR_BUFFER_BIT,GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER,state.Mobile_Default_FBO);
    state.Mobile_Target_Active=false;
    glViewport(0,0,state.Width,state.Height);
}
#endif
void Destroy_Window(Window_State &State)
{
#ifdef __MINGW32__
    if(State.Big_Icon != nullptr)
    {
        DestroyIcon(State.Big_Icon);
        State.Big_Icon = nullptr;
    }
    if(State.Small_Icon != nullptr)
    {
        DestroyIcon(State.Small_Icon);
        State.Small_Icon = nullptr;
    }
#endif

    if(State.GL_Context != nullptr)
    {
        SDL_GL_MakeCurrent(State.Window,State.GL_Context);
#ifdef __ANDROID__
        Mobile_Destroy_Target(State);
#endif
        if(State.Editor_Texture) glDeleteTextures(1,&State.Editor_Texture);
        if(State.Editor_Depth && Editor_Delete_Depth) Editor_Delete_Depth(1,&State.Editor_Depth);
        if(State.Editor_FBO && Editor_Delete_FBO) Editor_Delete_FBO(1,&State.Editor_FBO);
        State.Editor_Texture=0; State.Editor_FBO=0; State.Editor_Depth=0;
        Renderers.erase(State.GL_Context);
        SDL_GL_DeleteContext(State.GL_Context);
        State.GL_Context = nullptr;
    }

    if(State.Window != nullptr)
    {
        SDL_DestroyWindow(State.Window);
        State.Window = nullptr;
    }
}

Window_State *Render_Window()
{
    if(Windows.empty())
    {
        return nullptr;
    }

    if(Focused_Window != "")
    {
        Window_State *State = Find_Window(Focused_Window);
        if(State != nullptr) return State;
    }

    return &Windows.begin()->second;
}

Vec3 Rotate_Point(Vec3 Point, float Yaw, float Pitch, float Roll)
{
    float Yaw_Radians = Degrees_To_Radians(Yaw);
    float Pitch_Radians = Degrees_To_Radians(Pitch);
    float Roll_Radians = Degrees_To_Radians(Roll);

    float Cos_Yaw = std::cos(Yaw_Radians);
    float Sin_Yaw = std::sin(Yaw_Radians);
    float X1 = Point.X * Cos_Yaw + Point.Z * Sin_Yaw;
    float Z1 = -Point.X * Sin_Yaw + Point.Z * Cos_Yaw;
    Point.X = X1;
    Point.Z = Z1;

    float Cos_Pitch = std::cos(Pitch_Radians);
    float Sin_Pitch = std::sin(Pitch_Radians);
    float Y2 = Point.Y * Cos_Pitch - Point.Z * Sin_Pitch;
    float Z2 = Point.Y * Sin_Pitch + Point.Z * Cos_Pitch;
    Point.Y = Y2;
    Point.Z = Z2;

    float Cos_Roll = std::cos(Roll_Radians);
    float Sin_Roll = std::sin(Roll_Radians);
    float X3 = Point.X * Cos_Roll - Point.Y * Sin_Roll;
    float Y3 = Point.X * Sin_Roll + Point.Y * Cos_Roll;
    Point.X = X3;
    Point.Y = Y3;

    return Point;
}

bool Project_Point(const Window_State &Window, Vec3 Point, SDL_Point &Output)
{
    Point.X -= Window.Camera_Location.X;
    Point.Y -= Window.Camera_Location.Y;
    Point.Z -= Window.Camera_Location.Z;
    Point = Rotate_Point(Point, -Window.Camera_Orientation.X, -Window.Camera_Orientation.Y, -Window.Camera_Orientation.Z);

    int View_W = Window.View_W > 0 ? Window.View_W : Window.Width;
    int View_H = Window.View_H > 0 ? Window.View_H : Window.Height;
    int View_X = Window.View_X;
    int View_Y = Window.View_Y;

    if(Window.Perspective)
    {
        if(Point.Z <= Window.Near || Point.Z >= Window.Far)
        {
            return false;
        }

        float Focal_Length = (View_H * 0.5f) / std::tan(Degrees_To_Radians(Window.Fovy) * 0.5f);
        Output.x = View_X + static_cast<int>((View_W * 0.5f) + (Point.X * Focal_Length / Point.Z));
        Output.y = View_Y + static_cast<int>((View_H * 0.5f) - (Point.Y * Focal_Length / Point.Z));
        return true;
    }

    float Ortho_W = Window.Ortho_Right - Window.Ortho_Left;
    float Ortho_H = Window.Ortho_Bottom - Window.Ortho_Top;
    if(Ortho_W == 0.0f || Ortho_H == 0.0f) return false;

    Output.x = View_X + static_cast<int>(((Point.X - Window.Ortho_Left) / Ortho_W) * View_W);
    Output.y = View_Y + static_cast<int>(((Point.Y - Window.Ortho_Top) / Ortho_H) * View_H);
    return true;
}

Mesh_State Make_Cube_Mesh(std::string File)
{
    Mesh_State Mesh;
    Mesh.File = File;
    Mesh.Vertices = {
        {-1.0f, -1.0f, -1.0f}, {1.0f, -1.0f, -1.0f}, {1.0f, 1.0f, -1.0f}, {-1.0f, 1.0f, -1.0f},
        {-1.0f, -1.0f, 1.0f}, {1.0f, -1.0f, 1.0f}, {1.0f, 1.0f, 1.0f}, {-1.0f, 1.0f, 1.0f}
    };
    Mesh.Normals = {
        {-0.577f, -0.577f, -0.577f}, {0.577f, -0.577f, -0.577f}, {0.577f, 0.577f, -0.577f}, {-0.577f, 0.577f, -0.577f},
        {-0.577f, -0.577f, 0.577f}, {0.577f, -0.577f, 0.577f}, {0.577f, 0.577f, 0.577f}, {-0.577f, 0.577f, 0.577f}
    };
    Mesh.UVs = {
        {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
        {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}
    };
    Mesh.Edges = {
        {0, 1}, {1, 2}, {2, 3}, {3, 0},
        {4, 5}, {5, 6}, {6, 7}, {7, 4},
        {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };
    Mesh.Materials.push_back({"", 0, {120, 220, 170, 255}});
    Mesh.Triangles = {
        {0, 1, 2, 0}, {0, 2, 3, 0},
        {4, 6, 5, 0}, {4, 7, 6, 0},
        {0, 4, 5, 0}, {0, 5, 1, 0},
        {1, 5, 6, 0}, {1, 6, 2, 0},
        {2, 6, 7, 0}, {2, 7, 3, 0},
        {3, 7, 4, 0}, {3, 4, 0, 0}
    };
    return Mesh;
}

int Parse_Obj_Vertex_Index(const std::string &Token, int Vertex_Count)
{
    if(Token.empty())
    {
        return -1;
    }

    size_t Slash = Token.find('/');
    std::string Index_Text = Slash == std::string::npos ? Token : Token.substr(0, Slash);
    if(Index_Text.empty())
    {
        return -1;
    }

    int Index = 0;
    try
    {
        Index = std::stoi(Index_Text);
    }
    catch(...)
    {
        return -1;
    }

    if(Index > 0)
    {
        return Index - 1;
    }

    if(Index < 0)
    {
        return Vertex_Count + Index;
    }

    return -1;
}

Mesh_State Load_Mesh_File(std::string File)
{
    Mesh_State Mesh;
    Mesh.File = File;

#ifdef APPEAL_USE_ASSIMP
    Assimp::Importer Importer;
    const aiScene *Scene = Importer.ReadFile(
        File,
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_PreTransformVertices |
        aiProcess_GenNormals |
        aiProcess_SortByPType
    );

    if(Scene != nullptr && Scene->HasMeshes())
    {
        std::string Base_Directory = Directory_Name(File);
        if(Scene->HasMaterials())
        {
            for(unsigned int Material_Index = 0; Material_Index < Scene->mNumMaterials; ++Material_Index)
            {
                aiMaterial *Imported_Material = Scene->mMaterials[Material_Index];
                Mesh_Material Material;

                aiColor4D Diffuse;
                if(AI_SUCCESS == aiGetMaterialColor(Imported_Material, AI_MATKEY_COLOR_DIFFUSE, &Diffuse))
                {
                    Material.Diffuse = {
                        static_cast<Uint8>(std::max(0.0f, std::min(1.0f, Diffuse.r)) * 255.0f),
                        static_cast<Uint8>(std::max(0.0f, std::min(1.0f, Diffuse.g)) * 255.0f),
                        static_cast<Uint8>(std::max(0.0f, std::min(1.0f, Diffuse.b)) * 255.0f),
                        static_cast<Uint8>(std::max(0.0f, std::min(1.0f, Diffuse.a)) * 255.0f)
                    };
                }

                aiString Texture_Path;
                if(Imported_Material->GetTexture(aiTextureType_DIFFUSE, 0, &Texture_Path) == AI_SUCCESS ||
                   Imported_Material->GetTexture(aiTextureType_BASE_COLOR, 0, &Texture_Path) == AI_SUCCESS)
                {
                    std::string Texture_Name = Texture_Path.C_Str();
                    if(Texture_Name.size() > 0 && Texture_Name[0] == '*')
                    {
                        Material.Texture_File = Texture_Name;
                        Material.Texture_ID = Load_Assimp_Embedded_Texture(Scene, Texture_Path);
                    }
                    else
                    {
                        Material.Texture_File = Normalize_Path(Base_Directory + Texture_Name);
                        Material.Texture_ID = Load_GL_Texture_File(Material.Texture_File);
                    }
                }

                Mesh.Materials.push_back(Material);
            }
        }

        if(Mesh.Materials.empty())
        {
            Mesh.Materials.push_back({"", 0, {120, 220, 170, 255}});
        }

        for(unsigned int Mesh_Index = 0; Mesh_Index < Scene->mNumMeshes; ++Mesh_Index)
        {
            const aiMesh *Imported_Mesh = Scene->mMeshes[Mesh_Index];
            int Vertex_Offset = static_cast<int>(Mesh.Vertices.size());
            int Material_Index = Imported_Mesh->mMaterialIndex < Mesh.Materials.size() ? static_cast<int>(Imported_Mesh->mMaterialIndex) : 0;

            for(unsigned int Vertex_Index = 0; Vertex_Index < Imported_Mesh->mNumVertices; ++Vertex_Index)
            {
                const aiVector3D &Vertex = Imported_Mesh->mVertices[Vertex_Index];
                Mesh.Vertices.push_back({Vertex.x, Vertex.y, Vertex.z});

                if(Imported_Mesh->HasNormals())
                {
                    const aiVector3D &Normal = Imported_Mesh->mNormals[Vertex_Index];
                    Mesh.Normals.push_back({Normal.x, Normal.y, Normal.z});
                }
                else
                {
                    Mesh.Normals.push_back({0.0f, 1.0f, 0.0f});
                }

                if(Imported_Mesh->HasTextureCoords(0))
                {
                    const aiVector3D &UV = Imported_Mesh->mTextureCoords[0][Vertex_Index];
                    Mesh.UVs.push_back({UV.x, 1.0f - UV.y});
                }
                else
                {
                    Mesh.UVs.push_back({0.0f, 0.0f});
                }
            }

            for(unsigned int Face_Index = 0; Face_Index < Imported_Mesh->mNumFaces; ++Face_Index)
            {
                const aiFace &Face = Imported_Mesh->mFaces[Face_Index];
                if(Face.mNumIndices < 2) continue;

                for(unsigned int Index = 0; Index < Face.mNumIndices; ++Index)
                {
                    int A = Vertex_Offset + static_cast<int>(Face.mIndices[Index]);
                    int B = Vertex_Offset + static_cast<int>(Face.mIndices[(Index + 1) % Face.mNumIndices]);
                    Mesh.Edges.push_back({A, B});
                }

                if(Face.mNumIndices == 3)
                {
                    Mesh.Triangles.push_back({
                        Vertex_Offset + static_cast<int>(Face.mIndices[0]),
                        Vertex_Offset + static_cast<int>(Face.mIndices[1]),
                        Vertex_Offset + static_cast<int>(Face.mIndices[2]),
                        Material_Index
                    });
                }
            }
        }

        if(!Mesh.Vertices.empty() && (!Mesh.Edges.empty() || !Mesh.Triangles.empty()))
        {
            if(DEBUG)
            {
                std::cout << "Assimp loaded mesh: " << File
                          << " Vertices: " << Mesh.Vertices.size()
                          << " Edges: " << Mesh.Edges.size()
                          << " Triangles: " << Mesh.Triangles.size()
                          << std::endl;
            }
            return Mesh;
        }
    }
    else
    {
        if(DEBUG) std::cout << "Assimp did not load mesh: " << File << std::endl
                  << "Assimp Error: " << Importer.GetErrorString() << std::endl;
    }
#endif

    std::ifstream Input(File.c_str());
    if(!Input.is_open())
    {
        return Make_Cube_Mesh(File);
    }

    std::string Line;
    while(std::getline(Input, Line))
    {
        if(Line == "" || Line[0] == '#') continue;

        std::istringstream Stream(Line);
        std::string Type;
        Stream >> Type;

        if(Type == "v" || Type == "V")
        {
            Vec3 Vertex;
            Stream >> Vertex.X >> Vertex.Y >> Vertex.Z;
            Mesh.Vertices.push_back(Vertex);
            Mesh.Normals.push_back({0.0f, 1.0f, 0.0f});
            Mesh.UVs.push_back({0.0f, 0.0f});
        }
        else if(Type == "vn" || Type == "VN")
        {
            Vec3 Normal;
            Stream >> Normal.X >> Normal.Y >> Normal.Z;
            if(!Mesh.Normals.empty())
            {
                Mesh.Normals.back() = Normal;
            }
        }
        else if(Type == "vt" || Type == "VT")
        {
            Vec2 UV;
            Stream >> UV.X >> UV.Y;
            if(!Mesh.UVs.empty())
            {
                Mesh.UVs.back() = {UV.X, 1.0f - UV.Y};
            }
        }
        else if(Type == "e" || Type == "E")
        {
            int A, B;
            Stream >> A >> B;
            Mesh.Edges.push_back({A, B});
        }
        else if(Type == "f" || Type == "F")
        {
            std::vector<int> Face;
            std::string Token;
            while(Stream >> Token)
            {
                int Index = Parse_Obj_Vertex_Index(Token, static_cast<int>(Mesh.Vertices.size()));
                if(Index >= 0 && Index < static_cast<int>(Mesh.Vertices.size()))
                {
                    Face.push_back(Index);
                }
            }

            if(Face.size() >= 2)
            {
                for(size_t Index = 0; Index < Face.size(); ++Index)
                {
                    int A = Face[Index];
                    int B = Face[(Index + 1) % Face.size()];
                    Mesh.Edges.push_back({A, B});
                }
            }

            if(Face.size() >= 3)
            {
                if(Mesh.Materials.empty())
                {
                    Mesh.Materials.push_back({"", 0, {120, 220, 170, 255}});
                }
                for(size_t Index = 1; Index + 1 < Face.size(); ++Index)
                {
                    Mesh.Triangles.push_back({Face[0], Face[Index], Face[Index + 1], 0});
                }
            }
        }
    }

    if(Mesh.Vertices.empty() || (Mesh.Edges.empty() && Mesh.Triangles.empty()))
    {
        return Make_Cube_Mesh(File);
    }

    return Mesh;
}

std::string Load_Asset_Texture_File(std::string File)
{
    if(File == "" || !Ensure_SDL())
    {
        return "";
    }

    File = Normalize_Path(File);
    std::string Texture_Name = "B3D:" + File;
    Texture_State &State = Textures[Texture_Name];
    if(State.Texture != 0)
    {
        return Texture_Name;
    }

    if(!Make_Current_GL_Context())
    {
        if(DEBUG) std::cout << "B3D texture needs a window before loading: " << File << std::endl;
        return "";
    }

    Destroy_Texture(State);
    State.File = Texture_Path + File;
    State.Texture = Load_GL_Texture_File(State.File, &State.Width, &State.Height);
    if(State.Texture == 0)
    {
        Textures.erase(Texture_Name);
        return "";
    }

    return Texture_Name;
}

void Add_B3D_Part(Asset_State &Root, Asset_State &Part, std::string Asset_Name, std::string Part_Name)
{
    if(Part.Mesh == "" && Part.File != "")
    {
        std::string Mesh_Name = Asset_Name + "." + Part_Name;
        Meshes[Mesh_Name] = Load_Mesh_File(Mesh_Path + Part.File);
        Part.Mesh = Mesh_Name;
    }

    if(Part.Mesh != "" || !Part.Parts.empty())
    {
        Root.Parts.push_back(Part);
    }
}

Asset_State Load_B3D_Asset_File(std::string Asset_Name, std::string File)
{
    Asset_State Root;
    Root.File = File;

    std::ifstream Input((Mesh_Path + File).c_str());
    if(!Input.is_open())
    {
        if(DEBUG) std::cout << "B3D did not load: " << Mesh_Path + File << std::endl;
        return Root;
    }

    Asset_State Part;
    std::string Part_Name = "Part";
    bool In_Part = false;
    int Part_Count = 0;

    std::string Line;
    while(std::getline(Input, Line))
    {
        size_t Comment = Line.find('#');
        if(Comment != std::string::npos)
        {
            Line = Line.substr(0, Comment);
        }

        Line = Trim(Line);
        if(Line == "")
        {
            continue;
        }

        std::istringstream Stream(Line);
        std::string Command;
        Stream >> Command;
        Command = Lower(Command);

        Asset_State &Target = In_Part ? Part : Root;

        if(Command == "b3d" || Command == "version")
        {
            continue;
        }
        else if(Command == "part")
        {
            if(In_Part)
            {
                Add_B3D_Part(Root, Part, Asset_Name, Part_Name);
            }

            Part = Asset_State();
            In_Part = true;
            ++Part_Count;
            Stream >> Part_Name;
            if(Part_Name == "")
            {
                Part_Name = "Part_" + std::to_string(Part_Count);
            }
        }
        else if(Command == "end_part" || Command == "endpart")
        {
            if(In_Part)
            {
                Add_B3D_Part(Root, Part, Asset_Name, Part_Name);
                Part = Asset_State();
                In_Part = false;
            }
        }
        else if(Command == "mesh" || Command == "model")
        {
            Stream >> Target.File;
            Target.File = Normalize_Path(Target.File);
            if(!In_Part)
            {
                std::string Mesh_Name = Asset_Name;
                Meshes[Mesh_Name] = Load_Mesh_File(Mesh_Path + Target.File);
                Target.Mesh = Mesh_Name;
            }
        }
        else if(Command == "texture" || Command == "base_color")
        {
            std::string Texture_File;
            Stream >> Texture_File;
            Target.Texture = Load_Asset_Texture_File(Texture_File);
        }
        else if(Command == "shader")
        {
            Stream >> Target.Shader;
        }
        else if(Command == "location" || Command == "position")
        {
            Stream >> Target.X >> Target.Y >> Target.Z;
        }
        else if(Command == "orientation" || Command == "rotation")
        {
            Stream >> Target.Yaw >> Target.Pitch >> Target.Roll;
        }
        else if(Command == "scale")
        {
            Stream >> Target.Scale_X >> Target.Scale_Y >> Target.Scale_Z;
        }
    }

    if(In_Part)
    {
        Add_B3D_Part(Root, Part, Asset_Name, Part_Name);
    }

    return Root;
}

void Destroy_Texture(Texture_State &State)
{
    if(State.Texture != 0)
    {
        glDeleteTextures(1, &State.Texture);
        State.Texture = 0;
    }
}

void Destroy_Font(Font_State &State)
{
    if(State.Font != nullptr)
    {
        TTF_CloseFont(State.Font);
        State.Font = nullptr;
    }
}

bool Make_Current_GL_Context()
{
    for(auto &Item : Windows)
    {
        Window_State &State = Item.second;
        if(State.Window != nullptr && State.GL_Context != nullptr)
        {
            SDL_GL_MakeCurrent(State.Window, State.GL_Context);
            return true;
        }
    }

    return false;
}

void Destroy_GL_Resources()
{
    if(!Make_Current_GL_Context())
    {
        return;
    }

    for(auto &Item : Textures)
    {
        Destroy_Texture(Item.second);
    }
    Textures.clear();
    for(auto &Item : Assets) { Item.second.Animation_Player.reset(); Item.second.Pasted = false; }

    for(auto &Mesh_Item : Meshes)
    {
        for(Mesh_Material &Material : Mesh_Item.second.Materials)
        {
            if(Material.Texture_ID != 0)
            {
                glDeleteTextures(1, &Material.Texture_ID);
                Material.Texture_ID = 0;
            }
        }
    }
    Meshes.clear();
}

bool Ensure_ImGui(Window_State &Window)
{
    if(ImGui_Ready)
    {
        return true;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &IO = ImGui::GetIO();
    IO.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    IO.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();

    if(!ImGui_ImplSDL2_InitForOpenGL(Window.Window, Window.GL_Context))
    {
        if(DEBUG) std::cout << "Dear ImGui SDL2 backend could not initialize" << std::endl;
        return false;
    }

    #ifdef __ANDROID__
    if(!ImGui_ImplOpenGL3_Init("#version 300 es"))
#else
    if(!ImGui_ImplOpenGL3_Init("#version 330 core"))
#endif
    {
        if(DEBUG) std::cout << "Dear ImGui OpenGL backend could not initialize" << std::endl;
        ImGui_ImplSDL2_Shutdown();
        return false;
    }

    ImGui_Platform_Window = Window.Window;
    ImGui_Ready = true;
    return true;
}

bool GUI_Input_Enabled()
{
    const char *Focus = SDL_GetHint("APPEAL_INPUT_FOCUS");
    return GUI_Editor_Mode || Focus == nullptr || std::string(Focus) == "GUI";
}

void Apply_GUI_Input_Focus()
{
    if(!ImGui_Ready) return;
    auto &IO = ImGui::GetIO();
    const bool Enabled = GUI_Input_Enabled();
    if(IO.AppAcceptingEvents != Enabled)
    {
        IO.ClearEventsQueue();
        IO.ClearInputKeys();
        IO.ClearInputMouse();
        IO.SetAppAcceptingEvents(Enabled);
    }
    if(Enabled)
    {
        IO.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
        IO.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    }
    else
    {
        IO.ConfigFlags |= ImGuiConfigFlags_NoMouse;
        IO.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad);
    }
}

void Begin_ImGui_Frame(Window_State &Window)
{
    if(!Ensure_ImGui(Window)) return;
    Apply_GUI_Input_Focus();
    if(Editor_Fonts_Dirty)
    {
        // Atlas changes are deferred until the previous ImGui frame has ended.
        auto &IO=ImGui::GetIO();
        ImGui_ImplOpenGL3_DestroyFontsTexture();
        IO.FontDefault=nullptr;
        IO.Fonts->Clear();
        IO.FontDefault=IO.Fonts->AddFontDefault();
        for(auto &Entry:Editor_Text_Styles)
        {
            auto &Style=Entry.second;
            ImFontConfig Config;Config.SizePixels=static_cast<float>(Style.Size);
            Style.Font=Style.File.empty()?IO.Fonts->AddFontDefault(&Config):
                IO.Fonts->AddFontFromFileTTF(Style.File.c_str(),static_cast<float>(Style.Size));
            if(!Style.Font) Style.Font=IO.FontDefault;
        }
        IO.Fonts->Build();
        Editor_Fonts_Dirty=false;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    int Logical_W=0,Logical_H=0; SDL_GetWindowSize(Window.Window,&Logical_W,&Logical_H);
    auto& Frame_IO=ImGui::GetIO();
    Frame_IO.DisplaySize=ImVec2(float(Logical_W),float(Logical_H));
    if(Logical_W>0 && Logical_H>0) Frame_IO.DisplayFramebufferScale=ImVec2(float(Window.Width)/Logical_W,float(Window.Height)/Logical_H);
    ImGui::NewFrame();
    if(GUI_Editor_Mode && GUI_Visible && GUI_Input_Enabled() && ImGui::BeginMainMenuBar()) {
        if(ImGui::BeginMenu("Windows")) {
            for(auto &Entry : GUI_Window_Closed) {
                if(ImGui::MenuItem(Entry.first.c_str(),nullptr,!Entry.second)) {
                    Entry.second=!Entry.second;
                    Run_Window_Function(Entry.first,!Entry.second);
                }
            }
            ImGui::Separator();
            if(ImGui::MenuItem("Restore all windows")) {
                for(auto &Entry : GUI_Window_Closed) {
                    const bool Was_Closed=Entry.second;Entry.second=false;
                    if(Was_Closed) Run_Window_Function(Entry.first,true);
                }
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
    if(GUI_Visible && GUI_Input_Enabled() && GUI_Docking_Enabled)
    {
        const ImGuiID Dock = ImGui::DockSpaceOverViewport();
        if(GUI_Editor_Mode && (!Editor_Layout_Checked || Editor_Reset_Layout)) {
            auto *Node = ImGui::DockBuilderGetNode(Dock);
            const bool Has_Saved_Layout = Node && Node->IsSplitNode();
            if(Editor_Reset_Layout || !Has_Saved_Layout) {
                ImGui::DockBuilderRemoveNode(Dock);
                ImGui::DockBuilderAddNode(Dock, ImGuiDockNodeFlags_DockSpace);
                ImGui::DockBuilderSetNodeSize(Dock,ImGui::GetMainViewport()->WorkSize);
                ImGuiID Center=Dock, Left=0, Right=0;
                ImGui::DockBuilderSplitNode(Center,ImGuiDir_Left,0.15f,&Left,&Center);
                ImGui::DockBuilderSplitNode(Center,ImGuiDir_Right,0.34f,&Right,&Center);
                if(std::any_of(GUI_Commands.begin(),GUI_Commands.end(),[](const GUI_Command &C){return C.Kind=="Begin" && C.Name=="Tile Palette";})) {
                    ImGuiID Palette=0;
                    ImGui::DockBuilderSplitNode(Center,ImGuiDir_Down,0.36f,&Palette,&Center);
                    ImGui::DockBuilderDockWindow("Tile Palette",Palette);
                }
                ImGui::DockBuilderDockWindow("Components",Left);
                ImGui::DockBuilderDockWindow("Editing View",Center);
                ImGui::DockBuilderDockWindow("Editor Controls",Right);
                ImGui::DockBuilderDockWindow("Level selection",Left);
                ImGui::DockBuilderDockWindow("Music Library",Center);
                ImGui::DockBuilderDockWindow("Playlist Editor",Right);
                ImGui::DockBuilderFinish(Dock);
            }
            Editor_Layout_Checked = true; Editor_Reset_Layout = false;
        }
        if(GUI_Editor_Mode) {
            const char *Hint=SDL_GetHint("APPEAL_INPUT_FOCUS");
            const std::string Focus=Hint ? Hint : "GUI";
            if(Focus!=Editor_Last_Focus) {
                ImGui::SetWindowFocus(Focus=="GUI" ? "Editor Controls" : "Editing View");
                Editor_Last_Focus=Focus;
            }
        }
    }
}

void End_ImGui_Frame(Window_State &Window)
{
    if(!ImGui_Ready) return;

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void Draw_Text_Command(Window_State &Window, const Text_Command &Command)
{
    auto It = Fonts.find(Command.Font);
    if(It == Fonts.end() || It->second.Font == nullptr)
    {
        if(Fonts.empty())
        {
            if(DEBUG) std::cout << "Font not loaded: " << Command.Font << std::endl;
            return;
        }
        It = Fonts.begin();
        if(It->second.Font == nullptr)
        {
            if(DEBUG) std::cout << "Font not loaded: " << Command.Font << std::endl;
            return;
        }
    }

    SDL_Surface *Surface = TTF_RenderUTF8_Blended(It->second.Font, Command.Text.c_str(), Command.Color);
    if(Surface == nullptr)
    {
        if(DEBUG) std::cout << "Text surface could not be created: " << TTF_GetError() << std::endl;
        return;
    }

    SDL_Surface *Converted = SDL_ConvertSurfaceFormat(Surface, SDL_PIXELFORMAT_ABGR8888, 0);
    SDL_FreeSurface(Surface);
    if(Converted == nullptr)
    {
        if(DEBUG) std::cout << "Text texture conversion failed: " << SDL_GetError() << std::endl;
        return;
    }

    GLuint Texture = 0;
    glGenTextures(1, &Texture);
    glBindTexture(GL_TEXTURE_2D, Texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, Converted->w, Converted->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, Converted->pixels);

    float X = Command.X;
    float Y = Command.Y;
    float W = static_cast<float>(Converted->w);
    float H = static_cast<float>(Converted->h);
    SDL_FreeSurface(Converted);

    Renderer().Shader_File("");
    Renderer().Lighting(false);
    Renderer().Texturing(true);
    glBindTexture(GL_TEXTURE_2D, Texture);
    Renderer().Color(1.0f, 1.0f, 1.0f, 1.0f);
    Renderer().Begin(Modern_OpenGL::Primitive::Quads);
        Renderer().UV(0.0f, 0.0f); Renderer().Vertex(X, Y);
        Renderer().UV(1.0f, 0.0f); Renderer().Vertex(X + W, Y);
        Renderer().UV(1.0f, 1.0f); Renderer().Vertex(X + W, Y + H);
        Renderer().UV(0.0f, 1.0f); Renderer().Vertex(X, Y + H);
    Renderer().End();
    glDeleteTextures(1, &Texture);
}

void Ensure_GUI_Window(bool &In_Window)
{
    if(!In_Window)
    {
        ImGui::Begin("Appeal");
        In_Window = true;
    }
}

std::vector<std::string> Split_GUI_Items(const std::string &Items)
{
    std::vector<std::string> Result;
    std::stringstream Stream(Items);
    std::string Item;
    while(std::getline(Stream, Item, '|'))
    {
        if(!Item.empty())
        {
            Result.push_back(Item);
        }
    }
    return Result;
}

std::string Normalize_GUI_Path(std::string Path)
{
    std::replace(Path.begin(), Path.end(), '\\', '/');
    while(Path.find("//") != std::string::npos)
    {
        Path.replace(Path.find("//"), 2, "/");
    }
    if(Path.size() > 2 && Path.substr(0, 2) == "./")
    {
        Path = Path.substr(2);
    }
    if(Path.size() > 1 && Path.back() == '/')
    {
        Path.pop_back();
    }
    return Path;
}

std::string Trim_Text(std::string Text)
{
    const std::string Whitespace = " \t\r\n";
    size_t Start = Text.find_first_not_of(Whitespace);
    if(Start == std::string::npos) return "";
    size_t End = Text.find_last_not_of(Whitespace);
    return Text.substr(Start, End - Start + 1);
}

std::string Song_Name_From_File(std::string File)
{
    size_t Slash = File.find_last_of("/\\");
    if(Slash != std::string::npos)
    {
        File = File.substr(Slash + 1);
    }

    size_t Dot = File.find_last_of('.');
    if(Dot != std::string::npos)
    {
        File = File.substr(0, Dot);
    }

    return File;
}

std::string To_Lower_Text(std::string Text)
{
    std::transform(Text.begin(), Text.end(), Text.begin(), [](unsigned char Character)
    {
        return static_cast<char>(std::tolower(Character));
    });
    return Text;
}

bool Has_Audio_Extension(const fs::path &Path)
{
    std::string Extension = To_Lower_Text(Path.extension().string());
    return Extension == ".mp3"
        || Extension == ".ogg"
        || Extension == ".wav"
        || Extension == ".flac"
        || Extension == ".it"
        || Extension == ".mod"
        || Extension == ".xm";
}

std::string Read_MP3_Title(const fs::path &Path)
{
    std::ifstream Input(Path, std::ios::binary);
    if(!Input) return "";

    Input.seekg(0, std::ios::end);
    std::streamoff Size = Input.tellg();
    if(Size < 128) return "";

    Input.seekg(-128, std::ios::end);
    char Tag[128] = {};
    Input.read(Tag, sizeof(Tag));
    if(Input.gcount() != 128) return "";
    if(std::string(Tag, Tag + 3) != "TAG") return "";

    std::string Title(Tag + 3, 30);
    while(!Title.empty() && (Title.back() == '\0' || std::isspace(static_cast<unsigned char>(Title.back()))))
    {
        Title.pop_back();
    }
    return Trim_Text(Title);
}

std::string Read_OGG_Title(const fs::path &Path)
{
    std::ifstream Input(Path, std::ios::binary);
    if(!Input) return "";

    std::string Data((std::istreambuf_iterator<char>(Input)), std::istreambuf_iterator<char>());
    if(Data.empty()) return "";

    std::string Marker = "TITLE=";
    size_t Position = Data.find(Marker);
    if(Position == std::string::npos) return "";

    Position += Marker.size();
    std::string Title;
    while(Position < Data.size())
    {
        unsigned char Character = static_cast<unsigned char>(Data[Position]);
        if(Character == '\0' || Character == '\n' || Character == '\r') break;
        Title.push_back(static_cast<char>(Character));
        ++Position;
    }
    return Trim_Text(Title);
}

std::string Read_Music_Title(const fs::path &Path)
{
    fs::path Absolute = Canonical_Or_Absolute(Path);
    std::string Cache_Key = Normalize_GUI_Path(Absolute.generic_string());
    auto Cache_It = Music_Title_Cache.find(Cache_Key);
    if(Cache_It != Music_Title_Cache.end())
    {
        return Cache_It->second;
    }

    std::string Title;
    std::string Extension = To_Lower_Text(Path.extension().string());
    if(Extension == ".mp3")
    {
        Title = Read_MP3_Title(Path);
    }
    else if(Extension == ".ogg")
    {
        Title = Read_OGG_Title(Path);
    }

    if(Title.empty())
    {
        Title = Song_Name_From_File(Path.filename().generic_string());
    }

    Music_Title_Cache[Cache_Key] = Title;
    return Title;
}

fs::path Canonical_Or_Absolute(fs::path Path)
{
    try
    {
        return fs::weakly_canonical(Path);
    }
    catch(const std::exception &)
    {
        return fs::absolute(Path);
    }
}

fs::path Resolve_Resource_Path(const std::string &Path)
{
    fs::path Candidate(Path);
    if(Candidate.is_absolute())
    {
        return Canonical_Or_Absolute(Candidate);
    }

    if(Path == "Resources")
    {
        return Canonical_Or_Absolute(fs::path(Resources));
    }

    fs::path Resource_Root = Canonical_Or_Absolute(fs::path(Resources));
    fs::path Resource_Name = Resource_Root.filename();
    if(!Resource_Name.empty() && Path.rfind(Resource_Name.string() + "/", 0) == 0)
    {
        return Canonical_Or_Absolute(Resource_Root.parent_path() / Candidate);
    }

    return Canonical_Or_Absolute(Resource_Root / Candidate);
}

bool Path_Is_Inside(const fs::path &Root, const fs::path &Path)
{
    fs::path Root_Path = Canonical_Or_Absolute(Root);
    fs::path Target_Path = Canonical_Or_Absolute(Path);
    auto Root_It = Root_Path.begin();
    auto Target_It = Target_Path.begin();
    for(; Root_It != Root_Path.end(); ++Root_It, ++Target_It)
    {
        if(Target_It == Target_Path.end() || *Root_It != *Target_It)
        {
            return false;
        }
    }
    return true;
}

std::string Relative_Path_Text(const fs::path &Base, const fs::path &Path)
{
    try
    {
        return Normalize_GUI_Path(fs::relative(Canonical_Or_Absolute(Path), Canonical_Or_Absolute(Base)).generic_string());
    }
    catch(const std::exception &)
    {
        return Normalize_GUI_Path(Path.generic_string());
    }
}

fs::path Picker_Root_Path(const GUI_File_Picker_State &State)
{
    return Resolve_Resource_Path(State.Root.empty() ? "Resources" : State.Root);
}

fs::path Picker_Start_Path(const GUI_File_Picker_State &State)
{
    fs::path Root_Path = Picker_Root_Path(State);
    if(State.Start.empty() || State.Start == ".")
    {
        return Root_Path;
    }

    fs::path Start = Resolve_Resource_Path(State.Start);
    if(Path_Is_Inside(Root_Path, Start))
    {
        return Start;
    }
    return Root_Path;
}

fs::path Picker_Current_Path(const GUI_File_Picker_State &State)
{
    if(State.Current.empty() || State.Current == ".")
    {
        return Picker_Root_Path(State);
    }
    return Resolve_Resource_Path(State.Current);
}

void Set_File_Picker_Current(GUI_File_Picker_State &State, const fs::path &Path)
{
    fs::path Root_Path = Picker_Root_Path(State);
    fs::path Candidate = Canonical_Or_Absolute(Path);
    if(!fs::exists(Candidate) || !fs::is_directory(Candidate) || !Path_Is_Inside(Root_Path, Candidate))
    {
        Candidate = Root_Path;
    }

    State.Current = Candidate.generic_string();
    if(State.Current == ".")
    {
        State.Current = Normalize_GUI_Path(State.Root.empty() ? "Resources" : State.Root);
    }
    State.Selected.clear();
    State.Selected_Path.clear();
    State.Selected_Relative.clear();
    State.Selected_Is_Directory = false;
    State.Selected_Index = -1;
    State.Changed = true;
}

void Ensure_File_Picker_State(GUI_File_Picker_State &State, const std::string &Root, const std::string &Start)
{
    if(!State.Initialized || State.Root != Root || State.Start != Start)
    {
        State.Root = Root.empty() ? "Resources" : Root;
        State.Start = Start.empty() ? "." : Start;
        State.Initialized = true;
        State.Selected.clear();
        State.Selected_Path.clear();
        State.Selected_Relative.clear();
        State.Selected_Is_Directory = false;
        Set_File_Picker_Current(State, Picker_Start_Path(State));
    }
}

void Select_File_Picker_Item(GUI_File_Picker_State &State, const fs::path &Item_Path, const std::string &Display_Name, int Index)
{
    fs::path Root_Path = Picker_Root_Path(State);
    fs::path Start_Path = Picker_Start_Path(State);
    State.Selected = Display_Name;
    State.Selected_Index = Index;
    State.Selected_Is_Directory = fs::is_directory(Item_Path);
    State.Selected_Path = Relative_Path_Text(Root_Path.parent_path(), Item_Path);
    State.Selected_Relative = Relative_Path_Text(Start_Path, Item_Path);
    State.Changed = true;
}

void Select_File_Picker_Path(const std::string &Name, const std::string &Path)
{
    GUI_File_Picker_State &State = GUI_File_Pickers[Name];
    fs::path Root_Path = Picker_Root_Path(State);
    fs::path Item_Path = Resolve_Resource_Path(Path);
    if(!Path_Is_Inside(Root_Path, Item_Path) || !fs::exists(Item_Path))
    {
        return;
    }

    fs::path Parent_Path = Item_Path.parent_path();
    Set_File_Picker_Current(State, Parent_Path);
    State.Selected = fs::is_directory(Item_Path) ? Item_Path.filename().generic_string() + "/" : Item_Path.filename().generic_string();
    State.Selected_Is_Directory = fs::is_directory(Item_Path);
    State.Selected_Path = Relative_Path_Text(Root_Path.parent_path(), Item_Path);
    State.Selected_Relative = Relative_Path_Text(Picker_Start_Path(State), Item_Path);
    State.Selected_Index = -1;
    State.Changed = true;
}

bool Create_Game_Project_From_GUI(const std::string &Project_Name, const std::string &Picker_Name)
{
    std::string Name = Normalize_GUI_Path(Project_Name);
    if(Name.empty() || Name == "." || Name == ".." || Name.find('/') != std::string::npos)
    {
        return false;
    }

    try
    {
        fs::path Games_Folder = Resolve_Resource_Path("Appeal/Games");
        fs::path Game_Script = Games_Folder / (Name + ".Appeal");
        fs::path Game_Folder = Games_Folder / Name;
        fs::path Levels_Folder = Game_Folder / "Levels";

        if(fs::exists(Game_Folder) && !fs::is_directory(Game_Folder))
        {
            return false;
        }
        if(fs::exists(Game_Script) && fs::is_directory(Game_Script))
        {
            return false;
        }

        fs::create_directories(Levels_Folder);

        if(!fs::exists(Game_Script))
        {
            std::ofstream Output(Game_Script, std::ios::binary | std::ios::trunc);
            if(!Output)
            {
                return false;
            }
            Output << "Return\n";
        }

        GUI_Text_Values["Level_Game_Name"] = Name;
        GUI_Text_Changed_Values["Level_Game_Name"] = true;
        Select_File_Picker_Path(Picker_Name, "Appeal/Games/" + Name);
        Run_GUI_Digital_Function(Picker_Name);
        return true;
    }
    catch(const std::exception &)
    {
        return false;
    }
}

bool Create_Level_Project_From_GUI(const std::string &Game_Name, const std::string &Level_Name, const std::string &Picker_Name)
{
    std::string Game = Normalize_GUI_Path(Game_Name);
    std::string Level = Normalize_GUI_Path(Level_Name);
    if(Game.empty())
    {
        Game = Normalize_GUI_Path(GUI_File_Pickers["Game_File_Picker"].Selected_Relative);
    }
    if(Game.size() > 7 && Game.substr(Game.size() - 7) == ".Appeal")
    {
        Game = Game.substr(0, Game.size() - 7);
    }
    if(Game.empty() || Game == "." || Game == ".." || Game.find('/') != std::string::npos)
    {
        return false;
    }
    if(Level.empty() || Level == "." || Level == ".." || Level.find('/') != std::string::npos)
    {
        return false;
    }

    try
    {
        fs::path Levels_Folder = Resolve_Resource_Path("Appeal/Games/" + Game + "/Levels");
        fs::path Level_Script = Levels_Folder / (Level + ".Appeal");
        fs::path Level_Folder = Levels_Folder / Level;

        if(fs::exists(Level_Folder) && !fs::is_directory(Level_Folder))
        {
            return false;
        }
        if(fs::exists(Level_Script) && fs::is_directory(Level_Script))
        {
            return false;
        }

        fs::create_directories(Level_Folder);

        if(!fs::exists(Level_Script))
        {
            std::ofstream Output(Level_Script, std::ios::binary | std::ios::trunc);
            if(!Output)
            {
                return false;
            }
            Output << "Return\n";
        }

        GUI_File_Picker_State &State = GUI_File_Pickers[Picker_Name];
        Ensure_File_Picker_State(State, "Resources", "Appeal/Games/" + Game + "/Levels");
        Select_File_Picker_Path(Picker_Name, "Appeal/Games/" + Game + "/Levels/" + Level);
        return true;
    }
    catch(const std::exception &)
    {
        return false;
    }
}

void Draw_File_Picker(const GUI_Command &Command)
{
    GUI_File_Picker_State &State = GUI_File_Pickers[Command.Name];
    Ensure_File_Picker_State(State, Command.Value_Text, Command.Extra_Text);
    ImGui::PushID(Command.Name.c_str());

    fs::path Root_Path = Picker_Root_Path(State);
    fs::path Start_Path = Picker_Start_Path(State);
    fs::path Current_Path = Picker_Current_Path(State);
    if(!Path_Is_Inside(Root_Path, Current_Path))
    {
        Set_File_Picker_Current(State, Root_Path);
        Current_Path = Picker_Current_Path(State);
    }

    ImGui::SeparatorText(Command.Text.c_str());
    ImGui::Text("Current");
    ImGui::SameLine(90.0f);
    ImGui::TextUnformatted(State.Current.c_str());

    if(ImGui::SmallButton("Root"))
    {
        Set_File_Picker_Current(State, Root_Path);
        Current_Path = Picker_Current_Path(State);
        Run_GUI_Digital_Function(Command.Name);
    }
    ImGui::SameLine();
    if(ImGui::SmallButton("Start"))
    {
        Set_File_Picker_Current(State, Start_Path);
        Current_Path = Picker_Current_Path(State);
        Run_GUI_Digital_Function(Command.Name);
    }
    ImGui::SameLine();
    bool Can_Go_Back = Canonical_Or_Absolute(Current_Path) != Canonical_Or_Absolute(Root_Path);
    ImGui::BeginDisabled(!Can_Go_Back);
    if(ImGui::SmallButton("Back"))
    {
        Set_File_Picker_Current(State, Current_Path.parent_path());
        Current_Path = Picker_Current_Path(State);
        Run_GUI_Digital_Function(Command.Name);
    }
    ImGui::EndDisabled();

    bool Can_Open_Selected = State.Selected_Is_Directory && !State.Selected_Path.empty();
    ImGui::SameLine();
    ImGui::BeginDisabled(!Can_Open_Selected);
    if(ImGui::SmallButton("Open"))
    {
        Set_File_Picker_Current(State, Picker_Start_Path(State)/State.Selected_Relative);
        Current_Path = Picker_Current_Path(State);
        Run_GUI_Digital_Function(Command.Name);
    }
    ImGui::EndDisabled();

    ImGui::Text("Selected");
    ImGui::SameLine(90.0f);
    ImGui::TextUnformatted(State.Selected_Relative.empty() ? "(none)" : State.Selected_Relative.c_str());

    struct Entry
    {
        std::string Display;
        fs::path Path;
        bool Directory = false;
    };

    std::vector<Entry> Entries;
    try
    {
        std::error_code Iterator_Error;
        for(const fs::directory_entry &Item : fs::directory_iterator(Current_Path, fs::directory_options::skip_permission_denied, Iterator_Error))
        {
            std::error_code Status_Error;
            Entry New_Entry;
            New_Entry.Directory = Item.is_directory(Status_Error);
            if(Status_Error)
            {
                continue;
            }
            New_Entry.Display = Item.path().filename().generic_string();
            if(New_Entry.Directory)
            {
                New_Entry.Display += "/";
            }
            New_Entry.Path = Item.path();
            Entries.push_back(New_Entry);
        }
        if(Iterator_Error)
        {
            ImGui::TextUnformatted("Unable to read this folder.");
        }
    }
    catch(const std::exception &)
    {
        ImGui::TextUnformatted("Unable to read this folder.");
    }

    std::sort(Entries.begin(), Entries.end(), [](const Entry &Left, const Entry &Right)
    {
        if(Left.Directory != Right.Directory)
        {
            return Left.Directory && !Right.Directory;
        }
        return Left.Display < Right.Display;
    });

    float Available_Y = ImGui::GetContentRegionAvail().y;
    float List_Height = std::clamp(Available_Y - 40.0f, 180.0f, 480.0f);
    float Available_X = ImGui::GetContentRegionAvail().x;
    float List_Width = std::clamp(Available_X, 280.0f, 460.0f);
    ImVec2 List_Size(List_Width, List_Height);
    if(ImGui::BeginListBox(("##" + Command.Name + "_Files").c_str(), List_Size))
    {
        if(Can_Go_Back)
        {
            if(ImGui::Selectable("..", false))
            {
                Set_File_Picker_Current(State, Current_Path.parent_path());
                Run_GUI_Digital_Function(Command.Name);
            }
        }

        for(size_t Index = 0; Index < Entries.size(); ++Index)
        {
            const Entry &Item = Entries[Index];
            bool Selected = State.Selected_Index == static_cast<int>(Index) ||
                State.Selected_Path == Relative_Path_Text(Root_Path.parent_path(), Item.Path);
            if(ImGui::Selectable(Item.Display.c_str(), Selected))
            {
                Select_File_Picker_Item(State, Item.Path, Item.Display, static_cast<int>(Index));
                Run_GUI_Digital_Function(Command.Name);
            }
            if(Selected)
            {
                ImGui::SetItemDefaultFocus();
            }
            if(Item.Directory && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
            {
                Set_File_Picker_Current(State, Item.Path);
                Run_GUI_Digital_Function(Command.Name);
            }
        }
        ImGui::EndListBox();
    }
    ImGui::PopID();
}

void Draw_Music_Picker(const GUI_Command &Command)
{
    GUI_Music_Picker_State &Music_State = GUI_Music_Pickers[Command.Name];
    GUI_File_Picker_State &State = Music_State.Picker;
    Ensure_File_Picker_State(State, Command.Value_Text, Command.Extra_Text);
    ImGui::PushID(Command.Name.c_str());

    fs::path Root_Path = Picker_Root_Path(State);
    if(Music_State.Recursive)
    {
        if(!Music_State.Library_Ready || Music_State.Library_Root != Root_Path.generic_string())
        {
            Music_State.Library.clear();
            Music_State.Library_Root = Root_Path.generic_string();
            std::error_code Error;
            fs::recursive_directory_iterator It(Root_Path, fs::directory_options::skip_permission_denied, Error), End;
            while(It != End)
            {
                std::error_code Status;
                if(It->is_regular_file(Status) && Has_Audio_Extension(It->path()) && Path_Is_Inside(Root_Path, It->path()))
                    Music_State.Library.push_back({Read_Music_Title(It->path()), Relative_Path_Text(Root_Path, It->path())});
                It.increment(Error);
                if(Error) break;
            }
            std::sort(Music_State.Library.begin(), Music_State.Library.end(), [](const auto &A, const auto &B) { return A.File < B.File; });
            Music_State.Library_Ready = !Error;
        }
        ImGui::SeparatorText(Command.Text.c_str());
        ImGui::TextUnformatted("Drag a song into the playlist. Subfolders are included.");
        if(ImGui::Button("Rescan music")) Music_State.Library_Ready = false;
        ImGui::Text("%d songs", static_cast<int>(Music_State.Library.size()));
        if(ImGui::BeginListBox("##Library", ImVec2(-1, std::max(180.0f, ImGui::GetContentRegionAvail().y - 12))))
        {
            for(const auto &Song : Music_State.Library)
            {
                ImGui::PushID(Song.File.c_str());
                if(ImGui::Selectable((Song.Title + "  [" + Song.File + "]").c_str(), State.Selected_Path == Song.File))
                {
                    State.Selected_Path = Song.File;
                    Music_State.Selected_Title = Song.Title;
                    State.Changed = true;
                    Run_GUI_Digital_Function(Command.Name);
                }
                if(ImGui::BeginDragDropSource())
                {
                    const std::string Payload = Song.Title + "\n" + Song.File;
                    ImGui::SetDragDropPayload("MUSIC_FILE", Payload.c_str(), Payload.size() + 1);
                    ImGui::TextUnformatted(Song.Title.c_str());
                    ImGui::EndDragDropSource();
                }
                ImGui::PopID();
            }
            ImGui::EndListBox();
        }
        ImGui::PopID();
        return;
    }
    fs::path Start_Path = Picker_Start_Path(State);
    fs::path Current_Path = Picker_Current_Path(State);
    if(!Path_Is_Inside(Root_Path, Current_Path))
    {
        Set_File_Picker_Current(State, Root_Path);
        Current_Path = Picker_Current_Path(State);
        Music_State.Selected_Title.clear();
    }

    ImGui::SeparatorText(Command.Text.c_str());
    ImGui::Text("Current");
    ImGui::SameLine(90.0f);
    ImGui::TextUnformatted(State.Current.c_str());

    if(ImGui::SmallButton("Root"))
    {
        Set_File_Picker_Current(State, Root_Path);
        Current_Path = Picker_Current_Path(State);
        Music_State.Selected_Title.clear();
        Run_GUI_Digital_Function(Command.Name);
    }
    ImGui::SameLine();
    if(ImGui::SmallButton("Start"))
    {
        Set_File_Picker_Current(State, Start_Path);
        Current_Path = Picker_Current_Path(State);
        Music_State.Selected_Title.clear();
        Run_GUI_Digital_Function(Command.Name);
    }
    ImGui::SameLine();
    bool Can_Go_Back = Canonical_Or_Absolute(Current_Path) != Canonical_Or_Absolute(Root_Path);
    ImGui::BeginDisabled(!Can_Go_Back);
    if(ImGui::SmallButton("Back"))
    {
        Set_File_Picker_Current(State, Current_Path.parent_path());
        Current_Path = Picker_Current_Path(State);
        Music_State.Selected_Title.clear();
        Run_GUI_Digital_Function(Command.Name);
    }
    ImGui::EndDisabled();

    bool Can_Open_Selected = State.Selected_Is_Directory && !State.Selected_Path.empty();
    ImGui::SameLine();
    ImGui::BeginDisabled(!Can_Open_Selected);
    if(ImGui::SmallButton("Open"))
    {
        Set_File_Picker_Current(State, Picker_Start_Path(State)/State.Selected_Relative);
        Current_Path = Picker_Current_Path(State);
        Music_State.Selected_Title.clear();
        Run_GUI_Digital_Function(Command.Name);
    }
    ImGui::EndDisabled();

    ImGui::Text("Selected");
    ImGui::SameLine(90.0f);
    ImGui::TextUnformatted(State.Selected_Relative.empty() ? "(none)" : State.Selected_Relative.c_str());
    ImGui::Text("Title");
    ImGui::SameLine(90.0f);
    ImGui::TextUnformatted(Music_State.Selected_Title.empty() ? "(none)" : Music_State.Selected_Title.c_str());

    struct Entry
    {
        std::string Display;
        std::string Title;
        fs::path Path;
        bool Directory = false;
    };

    std::vector<Entry> Entries;
    try
    {
        std::error_code Iterator_Error;
        for(const fs::directory_entry &Item : fs::directory_iterator(Current_Path, fs::directory_options::skip_permission_denied, Iterator_Error))
        {
            std::error_code Status_Error;
            Entry New_Entry;
            New_Entry.Directory = Item.is_directory(Status_Error);
            if(Status_Error)
            {
                continue;
            }
            New_Entry.Path = Item.path();
            if(New_Entry.Directory)
            {
                New_Entry.Display = Item.path().filename().generic_string() + "/";
            }
            else if(Has_Audio_Extension(Item.path()))
            {
                New_Entry.Title = Read_Music_Title(Item.path());
                New_Entry.Display = New_Entry.Title;
            }
            else
            {
                continue;
            }
            Entries.push_back(New_Entry);
        }
        if(Iterator_Error)
        {
            ImGui::TextUnformatted("Unable to read this folder.");
        }
    }
    catch(const std::exception &)
    {
        ImGui::TextUnformatted("Unable to read this folder.");
    }

    std::sort(Entries.begin(), Entries.end(), [](const Entry &Left, const Entry &Right)
    {
        if(Left.Directory != Right.Directory)
        {
            return Left.Directory && !Right.Directory;
        }
        return Left.Display < Right.Display;
    });

    float Available_Y = ImGui::GetContentRegionAvail().y;
    float List_Height = std::clamp(Available_Y - 62.0f, 180.0f, 480.0f);
    float Available_X = ImGui::GetContentRegionAvail().x;
    float List_Width = std::clamp(Available_X, 280.0f, 460.0f);
    ImVec2 List_Size(List_Width, List_Height);
    if(ImGui::BeginListBox(("##" + Command.Name + "_Music").c_str(), List_Size))
    {
        if(Can_Go_Back)
        {
            if(ImGui::Selectable("..", false))
            {
                Set_File_Picker_Current(State, Current_Path.parent_path());
                Music_State.Selected_Title.clear();
                Run_GUI_Digital_Function(Command.Name);
            }
        }

        for(size_t Index = 0; Index < Entries.size(); ++Index)
        {
            const Entry &Item = Entries[Index];
            std::string Relative_Path = Relative_Path_Text(Root_Path.parent_path(), Item.Path);
            bool Selected = State.Selected_Index == static_cast<int>(Index) || State.Selected_Path == Relative_Path;
            if(ImGui::Selectable(Item.Display.c_str(), Selected))
            {
                Select_File_Picker_Item(State, Item.Path, Item.Display, static_cast<int>(Index));
                Music_State.Selected_Title = Item.Directory ? "" : Item.Title;
                Run_GUI_Digital_Function(Command.Name);
            }
            if(Selected)
            {
                ImGui::SetItemDefaultFocus();
            }
            if(Item.Directory && ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
            {
                Set_File_Picker_Current(State, Item.Path);
                Music_State.Selected_Title.clear();
                Run_GUI_Digital_Function(Command.Name);
            }

            if(!Item.Directory && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
            {
                std::string Payload = Item.Title + "\n" + Relative_Path;
                ImGui::SetDragDropPayload("MUSIC_FILE", Payload.c_str(), Payload.size() + 1);
                ImGui::TextUnformatted(Item.Title.c_str());
                ImGui::TextUnformatted(Relative_Path.c_str());
                ImGui::EndDragDropSource();
            }
        }
        ImGui::EndListBox();
    }
    ImGui::PopID();
}

bool Read_Playlist_Line(const std::string &Line_Text, std::string &Title, std::string &File)
{
    std::string Line = Trim_Text(Line_Text);
    if(Line.empty() || Line[0] == '#' || Line[0] == '/') return false;

    if(Line[0] == '"')
    {
        size_t End_Quote = Line.find('"', 1);
        if(End_Quote != std::string::npos)
        {
            Title = Trim_Text(Line.substr(1, End_Quote - 1));
            File = Trim_Text(Line.substr(End_Quote + 1));
            if(Title.empty() && !File.empty())
            {
                Title = Song_Name_From_File(File);
            }
            return !File.empty();
        }
    }

    std::istringstream Stream(Line);
    std::string First, Second;
    Stream >> First;
    Stream >> Second;
    if(First.empty()) return false;

    if(Second.empty())
    {
        File = First;
        Title = Song_Name_From_File(First);
    }
    else
    {
        Title = First;
        File = Second;
    }
    return true;
}

bool Load_Playlist_File(const std::string &File_Path, std::vector<Playlist_Item> &Items)
{
    Items.clear();
    if(File_Path.empty()) return false;

    fs::path Path = Resolve_Resource_Path(File_Path);
    if(!fs::exists(Path)) return false;

    std::ifstream Input(Path, std::ios::binary);
    if(!Input) return false;

    std::string Line;
    while(std::getline(Input, Line))
    {
        std::string Title;
        std::string File;
        if(Read_Playlist_Line(Line, Title, File))
        {
            Items.push_back({Title, Normalize_GUI_Path(File)});
        }
    }
    return true;
}

bool Save_Playlist_File(const std::string &File_Path, const std::vector<Playlist_Item> &Items)
{
    if(File_Path.empty()) return false;

    fs::path Path = Resolve_Resource_Path(File_Path);
    std::error_code Error;
    fs::create_directories(Path.parent_path(), Error);

    std::ofstream Output(Path, std::ios::binary | std::ios::trunc);
    if(!Output) return false;

    for(const Playlist_Item &Item : Items)
    {
        std::string Title = Item.Title;
        std::replace(Title.begin(), Title.end(), '"', '\'');
        Output << "\"" << Title << "\" " << Normalize_GUI_Path(Item.File) << "\n";
    }
    Output.flush();
    return static_cast<bool>(Output);
}

void Draw_Playlist(const GUI_Command &Command)
{
    GUI_Playlist_State &State = GUI_Playlists[Command.Name];
    std::string New_File_Path = Normalize_GUI_Path(Command.Extra_Text);
    if(State.File_Path != New_File_Path)
    {
        State.File_Path = New_File_Path;
        State.Loaded = false;
        State.Items.clear();
        State.Changed = true;
    }
    if(!State.Loaded)
    {
        Load_Playlist_File(State.File_Path, State.Items);
        State.Loaded = true;
        State.Changed = true;
    }

    ImGui::PushID(Command.Name.c_str());
    ImGui::SeparatorText(Command.Text.c_str());
    ImGui::Text("Playlist");
    ImGui::SameLine(90.0f);
    ImGui::TextUnformatted(State.File_Path.empty() ? "(none)" : State.File_Path.c_str());

    float Available_Y = ImGui::GetContentRegionAvail().y;
    float List_Height = std::clamp(Available_Y - 40.0f, 180.0f, 520.0f);
    float Available_X = ImGui::GetContentRegionAvail().x;
    float List_Width = std::clamp(Available_X, 280.0f, 540.0f);
    bool Changed = false;
    bool Save_Needed = false;
    int Remove_Index = -1;
    int Move_From = -1;
    int Move_To = -1;
    int Insert_Index = -1;
    Playlist_Item Insert_Item;
    std::string Playlist_Payload = "PLAYLIST_ITEM_" + Command.Name;

    if(ImGui::BeginListBox(("##" + Command.Name + "_Playlist").c_str(), ImVec2(List_Width, List_Height)))
    {
        for(size_t Index = 0; Index < State.Items.size(); ++Index)
        {
            ImGui::PushID(static_cast<int>(Index));
            const Playlist_Item &Item = State.Items[Index];
            // Give removal its own hit area before the full-width selectable.
            if(ImGui::SmallButton("X##Remove"))
                Remove_Index = static_cast<int>(Index);
            ImGui::SameLine();
            std::string Label = std::to_string(static_cast<int>(Index + 1)) + ". " + Item.Title;
            ImGui::Selectable(Label.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick);
            if(ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
            {
                int Source_Index = static_cast<int>(Index);
                ImGui::SetDragDropPayload(Playlist_Payload.c_str(), &Source_Index, sizeof(Source_Index));
                ImGui::TextUnformatted(Item.Title.c_str());
                ImGui::TextUnformatted(Item.File.c_str());
                ImGui::EndDragDropSource();
            }

            if(ImGui::BeginDragDropTarget())
            {
                if(const ImGuiPayload *Payload = ImGui::AcceptDragDropPayload(Playlist_Payload.c_str()))
                {
                    int Source_Index = *static_cast<const int *>(Payload->Data);
                    if(Source_Index >= 0 && Source_Index < static_cast<int>(State.Items.size()) && Source_Index != static_cast<int>(Index))
                    {
                        Move_From = Source_Index;
                        Move_To = static_cast<int>(Index);
                    }
                }
                if(const ImGuiPayload *Payload = ImGui::AcceptDragDropPayload("MUSIC_FILE"))
                {
                    const char *Data = static_cast<const char *>(Payload->Data);
                    std::string Payload_Text = Data != nullptr ? std::string(Data) : "";
                    size_t Split = Payload_Text.find('\n');
                    std::string Title = Split == std::string::npos ? Song_Name_From_File(Payload_Text) : Payload_Text.substr(0, Split);
                    std::string File = Split == std::string::npos ? Payload_Text : Payload_Text.substr(Split + 1);
                    if(!File.empty())
                    {
                        Insert_Index = static_cast<int>(Index);
                        Insert_Item = {Trim_Text(Title), Normalize_GUI_Path(File)};
                    }
                }
                ImGui::EndDragDropTarget();
            }

            ImGui::PopID();
        }

        ImGui::Selectable("Drop songs here to append##Append", false, 0, ImVec2(0, 40));
        if(ImGui::BeginDragDropTarget())
        {
            if(const ImGuiPayload *Payload = ImGui::AcceptDragDropPayload(Playlist_Payload.c_str()))
            {
                const int Source_Index = *static_cast<const int *>(Payload->Data);
                if(Source_Index >= 0 && Source_Index < static_cast<int>(State.Items.size()))
                {
                    Move_From = Source_Index;
                    Move_To = static_cast<int>(State.Items.size()) - 1;
                }
            }
            if(const ImGuiPayload *Payload = ImGui::AcceptDragDropPayload("MUSIC_FILE"))
            {
                const char *Data = static_cast<const char *>(Payload->Data);
                std::string Payload_Text = Data != nullptr ? std::string(Data) : "";
                size_t Split = Payload_Text.find('\n');
                std::string Title = Split == std::string::npos ? Song_Name_From_File(Payload_Text) : Payload_Text.substr(0, Split);
                std::string File = Split == std::string::npos ? Payload_Text : Payload_Text.substr(Split + 1);
                if(!File.empty())
                {
                    Insert_Index = static_cast<int>(State.Items.size());
                    Insert_Item = {Trim_Text(Title), Normalize_GUI_Path(File)};
                }
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::EndListBox();
    }

    if(Remove_Index >= 0 && Remove_Index < static_cast<int>(State.Items.size()))
    {
        State.Items.erase(State.Items.begin() + Remove_Index);
        Changed = true;
        Save_Needed = true;
    }
    if(Move_From >= 0 && Move_To >= 0 && Move_From < static_cast<int>(State.Items.size()) && Move_To < static_cast<int>(State.Items.size()) && Move_From != Move_To)
    {
        Playlist_Item Moving = State.Items[Move_From];
        State.Items.erase(State.Items.begin() + Move_From);
        State.Items.insert(State.Items.begin() + Move_To, Moving);
        Changed = true;
        Save_Needed = true;
    }
    if(Insert_Index >= 0 && Insert_Index <= static_cast<int>(State.Items.size()) && !Insert_Item.File.empty())
    {
        if(Insert_Item.Title.empty())
        {
            Insert_Item.Title = Song_Name_From_File(Insert_Item.File);
        }
        State.Items.insert(State.Items.begin() + Insert_Index, Insert_Item);
        Changed = true;
        Save_Needed = true;
    }

    if(Save_Needed && !State.File_Path.empty())
    {
        Save_Playlist_File(State.File_Path, State.Items);
    }
    if(Changed)
    {
        State.Changed = true;
        Run_GUI_Digital_Function(Command.Name);
    }

    ImGui::PopID();
}

void Run_GUI_Function(const std::string &Name, int Value)
{
    if(Run_Analog_Function_Callback != nullptr && GUI_Functions[Name] != "")
    {
        Run_Analog_Function_Callback(GUI_Functions[Name], Value);
    }
}

void Run_GUI_Digital_Function(const std::string &Name)
{
    if(Run_Function_Callback != nullptr && GUI_Functions[Name] != "")
    {
        Run_Function_Callback(GUI_Functions[Name]);
    }
}

void Run_Window_Function(const std::string &Name, bool Opening)
{
    const auto Found=GUI_Window_Functions.find(Name);
    if(Found==GUI_Window_Functions.end()) return;
    const std::string Function=Opening ? Found->second.Open : Found->second.Close;
    if(Run_Function_Callback && !Function.empty() && Function!="None") Run_Function_Callback(Function);
}

#include "Tile_Palette.h"
#include <cstdlib>


void Draw_Actor_Editor(std::string name);
void Draw_Character_Creator(const std::string&,const std::string&,const std::string&,Window_State&);
#include "../../../../Modules/Appeal_Module_Graphics/src/Storyboard_UI.h"

void Draw_GUI(Window_State &Window)
{
    if(!Ensure_ImGui(Window)) return;

    bool In_Window = false;
    bool Window_Contents = true;
    bool Constrain_Combo_Width = false;
    std::vector<bool> Group_Stack;
    std::vector<bool> Tree_Stack;
    std::vector<bool> Tab_Bar_Stack;
    std::vector<bool> Tab_Item_Stack;
    std::vector<bool> Menu_Bar_Stack;
    std::vector<bool> Menu_Stack;
    auto Context_Open = [&]()
    {
        for(bool Open : Tab_Item_Stack)
        {
            if(!Open)
            {
                return false;
            }
        }
        return true;
    };

    for(auto &Item : Viewport_Inputs) Item.second=Viewport_Input{};
    const auto Commands = GUI_Commands;
    for(const GUI_Command &Command : Commands)
    {
        if(Command.Kind == "Begin")
        {
            if(In_Window)
            {
                ImGui::End();
            }
            if(!GUI_Editor_Mode) {
                ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_Once);
                ImGui::SetNextWindowSize(ImVec2(420.0f, 240.0f), ImGuiCond_Once);
            }
            if(GUI_Editor_Mode && (Command.Name == "Playlist Editor" || Command.Name == "Music Library") && !ImGui::FindWindowByName(Command.Name.c_str()))
            {
                // New components also join editor layouts saved before they existed.
                const char *Host = Command.Name == "Playlist Editor" ? "Editor Controls" : "Editing View";
                if(auto *Window = ImGui::FindWindowByName(Host); Window && Window->DockId)
                    ImGui::SetNextWindowDockID(Window->DockId, ImGuiCond_FirstUseEver);
                ImGui::SetNextWindowSize(ImVec2(540, 650), ImGuiCond_FirstUseEver);
                ImGui::SetNextWindowPos(ImVec2(Command.Name == "Playlist Editor" ? 600.0f : 30.0f, 30), ImGuiCond_FirstUseEver);
            }
            if(GUI_Editor_Mode && Command.Name=="Tile Palette" && !ImGui::FindWindowByName("Tile Palette") && !ImGui::FindWindowSettingsByID(ImHashStr("Tile Palette"))) {
                if(auto *Host=ImGui::FindWindowByName("Editing View");Host && Host->DockId) {
                    ImGuiID bottom=0,top=0;
                    ImGui::DockBuilderSplitNode(Host->DockId,ImGuiDir_Down,0.36f,&bottom,&top);
                    ImGui::DockBuilderDockWindow("Editing View",top);
                    ImGui::DockBuilderDockWindow("Tile Palette",bottom);
                    ImGui::DockBuilderFinish(Host->DockId);
                    ImGui::SetNextWindowDockID(bottom,ImGuiCond_FirstUseEver);
                }
                ImGui::SetNextWindowSize(ImVec2(620,320),ImGuiCond_FirstUseEver);
            }
            bool Open=!GUI_Window_Closed[Command.Name];
            Window_Contents=false;
            In_Window=false;
            if(Open) {
                Window_Contents=ImGui::Begin(Command.Name.c_str(),&Open);
                In_Window=true;
                if(!Open) {
                    GUI_Window_Closed[Command.Name]=true;
                    Window_Contents=false;
                    Run_Window_Function(Command.Name,false);
                }
            } else ImGui::GetCurrentContext()->NextWindowData.ClearFlags();
        }
        else if(Command.Kind == "Next_Window_Scroll")
        {
            ImGui::SetNextWindowScroll(ImVec2(0.0f,float(Command.Value)));
        }
        else if(Command.Kind == "Begin_Fullscreen")
        {
            if(In_Window)
            {
                ImGui::End();
            }
            ImGuiViewport *Viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(Viewport->WorkPos, ImGuiCond_Always);
            ImGui::SetNextWindowSize(Viewport->WorkSize, ImGuiCond_Always);
            ImGui::SetNextWindowViewport(Viewport->ID);
            ImGuiWindowFlags Flags = ImGuiWindowFlags_NoCollapse
                                   | ImGuiWindowFlags_NoMove
                                   | ImGuiWindowFlags_NoResize
                                   | ImGuiWindowFlags_NoBringToFrontOnFocus;
            bool Open=!GUI_Window_Closed[Command.Name];
            In_Window=false;Window_Contents=false;
            if(Open) {
                Window_Contents=ImGui::Begin(Command.Name.c_str(),&Open,Flags);
                In_Window=true;
                if(!Open) { GUI_Window_Closed[Command.Name]=true;Window_Contents=false;Run_Window_Function(Command.Name,false); }
            } else ImGui::GetCurrentContext()->NextWindowData.ClearFlags();
        }
        else if(Command.Kind == "End_Window")
        {
            if(In_Window)
            {
                ImGui::End();
                In_Window = false;
            }
        }
        else if(!Window_Contents) { continue; }
        else if(Command.Kind == "Tab_Bar_Begin")
        {
            Ensure_GUI_Window(In_Window);
            Tab_Bar_Stack.push_back(ImGui::BeginTabBar(Command.Name.c_str()));
        }
        else if(Command.Kind == "Tab_Bar_End")
        {
            Ensure_GUI_Window(In_Window);
            if(!Tab_Bar_Stack.empty())
            {
                if(Tab_Bar_Stack.back())
                {
                    ImGui::EndTabBar();
                }
                Tab_Bar_Stack.pop_back();
            }
        }
        else if(Command.Kind == "Tab_Item_Begin")
        {
            Ensure_GUI_Window(In_Window);
            bool Parent_Open = Tab_Bar_Stack.empty() ? true : Tab_Bar_Stack.back();
            Tab_Item_Stack.push_back(Parent_Open && ImGui::BeginTabItem(Command.Text.c_str()));
        }
        else if(Command.Kind == "Tab_Item_End")
        {
            Ensure_GUI_Window(In_Window);
            if(!Tab_Item_Stack.empty())
            {
                if(Tab_Item_Stack.back())
                {
                    ImGui::EndTabItem();
                }
                Tab_Item_Stack.pop_back();
            }
        }
        else if(!Context_Open())
        {
            continue;
        }
        else if(Command.Kind == "Character_Creator") { Draw_Character_Creator(Command.Name,Command.Value_Text,Command.Extra_Text,Window); }
        else if(Command.Kind == "Actor_Editor") { Ensure_GUI_Window(In_Window);Draw_Actor_Editor(Command.Name); }
        else if(Command.Kind == "Storyboard")
        {
            Ensure_GUI_Window(In_Window);
            Storyboard_UI::Render(Command.Name);
        }
        else if(Command.Kind == "Text")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::TextUnformatted(Command.Text.c_str());
        }
        else if(Command.Kind == "Bullet_Text")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::BulletText("%s", Command.Text.c_str());
        }
        else if(Command.Kind == "Label_Text")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::LabelText(Command.Name.c_str(), "%s", Command.Text.c_str());
        }
        else if(Command.Kind == "Editor_Viewport")
        {
            Ensure_GUI_Window(In_Window);
            auto &Input=Viewport_Inputs[Command.Name]; Input=Viewport_Input{};
            Input.Held=ImGui::IsMouseDown(0)||ImGui::IsMouseDown(1)||ImGui::IsMouseDown(2);
            const float W=float(Command.Image_W), H=float(Command.Image_H);
            if(W>0 && H>0 && Window.Editor_Texture) {
                const ImVec2 Available=ImGui::GetContentRegionAvail();
                const float Scale=std::min(Available.x/W,Available.y/H);
                if(Scale>0) {
                    const ImVec2 Size(W*Scale,H*Scale);
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+(Available.x-Size.x)*0.5f);
                    ImGui::SetCursorPosY(ImGui::GetCursorPosY()+(Available.y-Size.y)*0.5f);
                    const ImVec2 Origin=ImGui::GetCursorScreenPos();
                    Input.Origin_X=int(Origin.x); Input.Origin_Y=int(Origin.y);
                    Input.Width=int(Size.x); Input.Height=int(Size.y);
                    ImGui::PushID(Command.Name.c_str());
                    ImGui::InvisibleButton("Canvas",Size,ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight|ImGuiButtonFlags_MouseButtonMiddle);
                    const ImVec2 UV0(float(Command.Image_X)/1400.0f,1.0f-float(Command.Image_Y)/800.0f);
                    const ImVec2 UV1(float(Command.Image_X+Command.Image_W)/1400.0f,1.0f-float(Command.Image_Y+Command.Image_H)/800.0f);
                    ImGui::GetWindowDrawList()->AddImage(static_cast<ImTextureID>(Window.Editor_Texture),Origin,ImVec2(Origin.x+Size.x,Origin.y+Size.y),UV0,UV1);
                    if(ImGui::IsItemHovered()) {
                        const auto &IO=ImGui::GetIO();
                        Input.Hovered=1;
                        Input.X=std::clamp(int((IO.MousePos.x-Origin.x)/Scale),0,Command.Image_W-1);
                        Input.Y=std::clamp(int((IO.MousePos.y-Origin.y)/Scale),0,Command.Image_H-1);
                        Input.Left=ImGui::IsMouseDown(ImGuiMouseButton_Left);
                        Input.Right=ImGui::IsMouseDown(ImGuiMouseButton_Right);
                        Input.Middle=ImGui::IsMouseDown(ImGuiMouseButton_Middle);
                        Input.Wheel=int(IO.MouseWheel);
                    }
                    auto Grid=Viewport_Grids.find(Command.Name);
                    if(Grid!=Viewport_Grids.end() && Grid->second.Columns>0 && Grid->second.Rows>0) {
                        const auto Mouse=ImGui::GetIO().MousePos;
                        const int Column=int((Mouse.x-Origin.x)/Size.x*Grid->second.Columns);
                        const int Row=int((Mouse.y-Origin.y)/Size.y*Grid->second.Rows);
                        const bool Inside=Mouse.x>=Origin.x && Mouse.y>=Origin.y && Mouse.x<Origin.x+Size.x && Mouse.y<Origin.y+Size.y;
                        if(Inside && ImGui::IsMouseClicked(0)) Grid->second.Source=Row*Grid->second.Columns+Column;
                        const std::string Payload="EDITOR_MAP_"+Command.Name;
                        if(ImGui::BeginDragDropSource()) {
                            ImGui::SetDragDropPayload(Payload.c_str(),&Grid->second.Source,sizeof(int));
                            ImGui::TextUnformatted("Move tile map");
                            ImGui::EndDragDropSource();
                        }
                        if(ImGui::BeginDragDropTargetCustom(ImRect(Origin,ImVec2(Origin.x+Size.x,Origin.y+Size.y)),ImGui::GetID("MapDrop"))) {
                            if(const auto *Drop=ImGui::AcceptDragDropPayload(Payload.c_str()); Drop && Inside && Drop->DataSize==sizeof(int)) {
                                Input.Drop_Cell=Row*Grid->second.Columns+Column;
                                Input.Drop_Source=*static_cast<const int*>(Drop->Data);
                            }
                            ImGui::EndDragDropTarget();
                        }
                    }
                    ImGui::PopID();
                }
            }
        }
        else if(Command.Kind == "Map_Preview")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::PushID(Command.Name.c_str());
            const float Side=std::max(1.0f,std::min(float(Command.Image_Size),ImGui::GetContentRegionAvail().x));
            const ImVec2 Origin=ImGui::GetCursorScreenPos();
            auto &Preview=Viewport_Inputs[Command.Name];
            Preview.Origin_X=int(Origin.x);Preview.Origin_Y=int(Origin.y);Preview.Width=int(Side);Preview.Height=int(Side);
            ImGui::InvisibleButton("Preview",ImVec2(Side,Side));
            const ImVec2 UV0(float(Command.Image_X)/1400,1-float(Command.Image_Y)/800);
            const ImVec2 UV1(float(Command.Image_X+Command.Image_W)/1400,1-float(Command.Image_Y+Command.Image_H)/800);
            ImGui::GetWindowDrawList()->AddImage(static_cast<ImTextureID>(Window.Editor_Texture),Origin,ImVec2(Origin.x+Side,Origin.y+Side),UV0,UV1);
            if(ImGui::BeginDragDropSource()) {
                const int Source=-1;
                const std::string Payload="EDITOR_MAP_"+Command.Value_Text;
                ImGui::SetDragDropPayload(Payload.c_str(),&Source,sizeof(Source));
                ImGui::TextUnformatted("Place saved tile map");
                ImGui::EndDragDropSource();
            }
            ImGui::PopID();
        }
        else if(Command.Kind == "Voxel_Viewport")
        {
            Ensure_GUI_Window(In_Window);
            Draw_Editor_Voxels(Command,Viewport_Inputs[Command.Name]);
        }
        else if(Command.Kind == "Image_Blend")
        {
            Ensure_GUI_Window(In_Window);
            const ImVec2 Origin = ImGui::GetCursorScreenPos();
            const ImVec2 Avail = ImGui::GetContentRegionAvail();
            const ImVec2 Size(std::max(1.0f,Avail.x), std::max(1.0f,Avail.y));
            const ImVec2 End(Origin.x+Size.x,Origin.y+Size.y);
            auto *Draw = ImGui::GetWindowDrawList();
            Draw->AddRectFilled(Origin,End,IM_COL32(0,0,0,255));
            auto Image = [&](const std::string &File,float Alpha){
                auto Found=Textures.find("Screen:"+Normalize_Path(File));
                if(Found!=Textures.end() && Alpha>0)
                    Draw->AddImage(static_cast<ImTextureID>(Found->second.Texture),Origin,End,
                        ImVec2(0,0),ImVec2(1,1),IM_COL32(255,255,255,int(255*Alpha)));
            };
            Image(Command.Value_Text,1.0f);
            Image(Command.Extra_Text,Command.Float_Value);
            ImGui::Dummy(Size);
        }
        else if(Command.Kind == "Tile_Palette")
        {
            Ensure_GUI_Window(In_Window);
            Draw_Tile_Palette(Command,Viewport_Inputs[Command.Name]);
        }
        else if(Command.Kind == "Image")
        {
            Ensure_GUI_Window(In_Window);
            const float Size = static_cast<float>(Command.Image_Size);
            ImGui::PushID(Command.Name.c_str());
            const ImVec2 Origin = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("Preview", ImVec2(Size, Size));
            auto *Draw = ImGui::GetWindowDrawList();
            for(int Y = 0; Y < Command.Image_Size; Y += 8)
                for(int X = 0; X < Command.Image_Size; X += 8)
                    Draw->AddRectFilled(ImVec2(Origin.x+X,Origin.y+Y),
                        ImVec2(Origin.x+std::min(X+8,Command.Image_Size),Origin.y+std::min(Y+8,Command.Image_Size)),
                        ((X/8+Y/8)%2) ? IM_COL32(100,100,100,255) : IM_COL32(160,160,160,255));
            const std::string File = Normalize_Path(Graphics_Path + "Sprites/" + Command.Value_Text);
            const std::string Key = "Animation:" + File;
            auto Found = Textures.find(Key);
            if(Found == Textures.end()) {
                Texture_State Sheet; Sheet.File = File;
                Sheet.Texture = Load_GL_Texture_File(File, &Sheet.Width, &Sheet.Height);
                if(Sheet.Texture) Found = Textures.emplace(Key, std::move(Sheet)).first;
            }
            if(Found != Textures.end()) {
                const auto &Sheet = Found->second;
                const int FW = Command.Image_X, FH = Command.Image_Y;
                const int Frame = Command.Image_W, Span = Command.Image_H;
                if(FW > 0 && FH > 0 && FW <= Sheet.Width && FH <= Sheet.Height && Frame >= 0 && Span > 0) {
                    const int Columns = Sheet.Width / FW;
                    const int Rows = Sheet.Height / FH;
                    const int Column = Frame % Columns, Row = Frame / Columns;
                    if(Row < Rows && Span <= Columns-Column) {
                        const ImVec2 UV0(float(Column*FW)/Sheet.Width, float(Row*FH)/Sheet.Height);
                        const ImVec2 UV1(float((Column+Span)*FW)/Sheet.Width, float((Row+1)*FH)/Sheet.Height);
                        Draw->AddImage(static_cast<ImTextureID>(Sheet.Texture), Origin, ImVec2(Origin.x+Size,Origin.y+Size), UV0, UV1);
                    }
                }
            }
            Draw->AddRect(Origin, ImVec2(Origin.x+Size,Origin.y+Size), IM_COL32(220,220,220,255));
            ImGui::PopID();
        }
        else if(Command.Kind == "Separator")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::Separator();
        }
        else if(Command.Kind == "Separator_Text")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::SeparatorText(Command.Text.c_str());
        }
        else if(Command.Kind == "Same_Line")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::SameLine();
        }
        else if(Command.Kind == "New_Line")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::NewLine();
        }
        else if(Command.Kind == "Spacing")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::Spacing();
        }
        else if(Command.Kind == "Indent")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::Indent(static_cast<float>(Command.Value));
        }
        else if(Command.Kind == "Unindent")
        {
            Ensure_GUI_Window(In_Window);
            ImGui::Unindent(static_cast<float>(Command.Value));
        }
        else if(Command.Kind == "Group_Begin")
        {
            Ensure_GUI_Window(In_Window);
            if(Command.Text != "")
            {
                ImGui::SeparatorText(Command.Text.c_str());
            }
            ImGui::BeginGroup();
            Group_Stack.push_back(true);
        }
        else if(Command.Kind == "Group_End")
        {
            Ensure_GUI_Window(In_Window);
            if(!Group_Stack.empty())
            {
                ImGui::EndGroup();
                Group_Stack.pop_back();
            }
        }
        else if(Command.Kind == "Button")
        {
            Ensure_GUI_Window(In_Window);
            if(ImGui::Button(Command.Text.c_str(), ImVec2(180.0f, 0.0f)))
            {
                GUI_Clicked[Command.Name] = true;
                if(Run_Function_Callback != nullptr && GUI_Button_Functions[Command.Name] != "")
                {
                    Run_Function_Callback(GUI_Button_Functions[Command.Name]);
                }
                Run_GUI_Digital_Function(Command.Name);
            }
        }
        else if(Command.Kind == "New_Game_Project_Button")
        {
            Ensure_GUI_Window(In_Window);
            if(ImGui::Button(Command.Text.c_str(), ImVec2(180.0f, 0.0f)))
            {
                GUI_Clicked[Command.Name] = true;
                Create_Game_Project_From_GUI(GUI_Text_Values[Command.Value_Text], Command.Extra_Text);
            }
        }
        else if(Command.Kind == "New_Level_Project_Button")
        {
            Ensure_GUI_Window(In_Window);
            if(ImGui::Button(Command.Text.c_str(), ImVec2(180.0f, 0.0f)))
            {
                GUI_Clicked[Command.Name] = true;
                Create_Level_Project_From_GUI(GUI_Text_Values[Command.Value_Text], GUI_Text_Values[Command.Extra_Text], Command.Tooltip_Text);
            }
        }
        else if(Command.Kind == "Small_Button")
        {
            Ensure_GUI_Window(In_Window);
            if(ImGui::SmallButton(Command.Text.c_str()))
            {
                GUI_Clicked[Command.Name] = true;
                Run_GUI_Digital_Function(Command.Name);
            }
        }
        else if(Command.Kind == "Slider_Int")
        {
            Ensure_GUI_Window(In_Window);
            int Value = GUI_Slider_Values[Command.Name];
            if(ImGui::SliderInt(Command.Text.c_str(), &Value, Command.Min, Command.Max))
            {
                GUI_Slider_Values[Command.Name] = Value;
                GUI_Slider_Changed[Command.Name] = true;
                if(Run_Analog_Function_Callback != nullptr && GUI_Slider_Functions[Command.Name] != "")
                {
                    Run_Analog_Function_Callback(GUI_Slider_Functions[Command.Name], Value);
                }
                Run_GUI_Function(Command.Name, Value);
            }
        }
        else if(Command.Kind == "Slider_Float")
        {
            Ensure_GUI_Window(In_Window);
            float Value = GUI_Float_Values[Command.Name];
            if(ImGui::SliderFloat(Command.Text.c_str(), &Value, Command.Float_Min, Command.Float_Max))
            {
                GUI_Float_Values[Command.Name] = Value;
                GUI_Float_Changed_Values[Command.Name] = true;
                Run_GUI_Function(Command.Name, static_cast<int>(Value * 1000.0f));
            }
        }
        else if(Command.Kind == "Drag_Int")
        {
            Ensure_GUI_Window(In_Window);
            int Value = GUI_Int_Values[Command.Name];
            if(ImGui::DragInt(Command.Text.c_str(), &Value, static_cast<float>(Command.Value), Command.Min, Command.Max))
            {
                GUI_Int_Values[Command.Name] = Value;
                GUI_Int_Changed_Values[Command.Name] = true;
                Run_GUI_Function(Command.Name, Value);
            }
        }
        else if(Command.Kind == "Drag_Float")
        {
            Ensure_GUI_Window(In_Window);
            float Value = GUI_Float_Values[Command.Name];
            if(ImGui::DragFloat(Command.Text.c_str(), &Value, Command.Float_Step, Command.Float_Min, Command.Float_Max))
            {
                GUI_Float_Values[Command.Name] = Value;
                GUI_Float_Changed_Values[Command.Name] = true;
                Run_GUI_Function(Command.Name, static_cast<int>(Value * 1000.0f));
            }
        }
        else if(Command.Kind == "Input_Text")
        {
            Ensure_GUI_Window(In_Window);
            char Buffer[256] = {};
            std::string Existing = GUI_Text_Values[Command.Name];
            std::snprintf(Buffer, sizeof(Buffer), "%s", Existing.c_str());
            if(ImGui::InputText(Command.Text.c_str(), Buffer, sizeof(Buffer)))
            {
                GUI_Text_Values[Command.Name] = Buffer;
                GUI_Text_Changed_Values[Command.Name] = true;
                Run_GUI_Digital_Function(Command.Name);
            }
        }
        else if(Command.Kind == "Input_Text_Multiline")
        {
            Ensure_GUI_Window(In_Window);
            std::string Existing = GUI_Text_Values[Command.Name];
            size_t Buffer_Size = std::max<size_t>(65536, Existing.size() + 4096);
            std::vector<char> Buffer(Buffer_Size, '\0');
            std::snprintf(Buffer.data(), Buffer.size(), "%s", Existing.c_str());
            ImVec2 Size(static_cast<float>(Command.Min), static_cast<float>(Command.Max));
            ImGuiInputTextFlags Flags = Command.Value == 1 ? ImGuiInputTextFlags_AllowTabInput : 0;
            Flags |= ImGuiInputTextFlags_CallbackResize;
            auto Resize = [](ImGuiInputTextCallbackData *Data)->int {
                if(Data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
                    auto *Buffer = static_cast<std::vector<char>*>(Data->UserData);
                    Buffer->resize(static_cast<size_t>(Data->BufTextLen)+1);
                    Data->Buf=Buffer->data();
                }
                return 0;
            };
            auto Style=Editor_Text_Styles.find(Command.Name);
            const bool Styled=Command.Value==1 && Style!=Editor_Text_Styles.end();
            if(Styled)
            {
                ImGui::PushFont(Style->second.Font?Style->second.Font:ImGui::GetIO().FontDefault);
                ImGui::PushStyleColor(ImGuiCol_Text,IM_COL32(Style->second.R,Style->second.G,Style->second.B,255));
            }
            if(ImGui::InputTextMultiline(Command.Text.c_str(), Buffer.data(), Buffer.size(), Size, Flags, Resize, &Buffer))
            {
                GUI_Text_Values[Command.Name] = Buffer.data();
                GUI_Text_Changed_Values[Command.Name] = true;
                Run_GUI_Digital_Function(Command.Name);
            }
            if(Styled) { ImGui::PopStyleColor();ImGui::PopFont(); }
        }
        else if(Command.Kind == "Input_Int")
        {
            Ensure_GUI_Window(In_Window);
            int Value = GUI_Int_Values[Command.Name];
            if(ImGui::InputInt(Command.Text.c_str(), &Value))
            {
                GUI_Int_Values[Command.Name] = Value;
                GUI_Int_Changed_Values[Command.Name] = true;
                Run_GUI_Function(Command.Name, Value);
            }
        }
        else if(Command.Kind == "Input_Float")
        {
            Ensure_GUI_Window(In_Window);
            float Value = GUI_Float_Values[Command.Name];
            if(ImGui::InputFloat(Command.Text.c_str(), &Value))
            {
                GUI_Float_Values[Command.Name] = Value;
                GUI_Float_Changed_Values[Command.Name] = true;
                Run_GUI_Function(Command.Name, static_cast<int>(Value * 1000.0f));
            }
        }
        else if(Command.Kind == "Checkbox")
        {
            Ensure_GUI_Window(In_Window);
            bool Value = GUI_Checkbox_Values[Command.Name];
            if(ImGui::Checkbox(Command.Text.c_str(), &Value))
            {
                GUI_Checkbox_Values[Command.Name] = Value;
                GUI_Checkbox_Changed_Values[Command.Name] = true;
                if(Run_Analog_Function_Callback != nullptr && GUI_Checkbox_Functions[Command.Name] != "")
                {
                    Run_Analog_Function_Callback(GUI_Checkbox_Functions[Command.Name], Value ? 1 : 0);
                }
                Run_GUI_Function(Command.Name, Value ? 1 : 0);
            }
        }
        else if(Command.Kind == "Radio_Button")
        {
            Ensure_GUI_Window(In_Window);
            int Value = GUI_Selection_Values[Command.Name];
            if(ImGui::RadioButton(Command.Text.c_str(), &Value, Command.Value))
            {
                GUI_Selection_Values[Command.Name] = Value;
                GUI_Selection_Changed_Values[Command.Name] = true;
                Run_GUI_Function(Command.Name, Value);
            }
        }
        else if(Command.Kind == "Item_Width")
        {
            Ensure_GUI_Window(In_Window);
            const float Width=Command.Value<0 ? std::max(32.0f,ImGui::GetContentRegionAvail().x+Command.Value) : float(Command.Value);
            ImGui::SetNextItemWidth(Width);
            Constrain_Combo_Width=true;
        }
        else if(Command.Kind == "Combo")
        {
            Ensure_GUI_Window(In_Window);
            std::vector<std::string> Items = Split_GUI_Items(Command.Value_Text);
            int Value = GUI_Selection_Values[Command.Name];
            if(Value >= 0 && static_cast<size_t>(Value) < Items.size())
            {
                GUI_Selection_Text_Values[Command.Name] = Items[Value];
            }
            const char *Preview = (Value >= 0 && static_cast<size_t>(Value) < Items.size()) ? Items[Value].c_str() : "";
            if(Constrain_Combo_Width) {
                const float Width=ImGui::CalcItemWidth();
                ImGui::SetNextWindowSizeConstraints(ImVec2(Width,0.0f),ImVec2(Width,FLT_MAX));
                Constrain_Combo_Width=false;
            }
            if(ImGui::BeginCombo(Command.Text.c_str(), Preview))
            {
                for(size_t Index = 0; Index < Items.size(); ++Index)
                {
                    bool Selected = Value == static_cast<int>(Index);
                    if(ImGui::Selectable(Items[Index].c_str(), Selected))
                    {
                        Value = static_cast<int>(Index);
                        GUI_Selection_Values[Command.Name] = Value;
                        GUI_Selection_Text_Values[Command.Name] = Items[Index];
                        GUI_Selection_Changed_Values[Command.Name] = true;
                        Run_GUI_Function(Command.Name, Value);
                    }
                    if(Selected)
                    {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
        }
        else if(Command.Kind == "List_Box")
        {
            Ensure_GUI_Window(In_Window);
            std::vector<std::string> Items = Split_GUI_Items(Command.Value_Text);
            int Value = GUI_Selection_Values[Command.Name];
            if(Value >= 0 && static_cast<size_t>(Value) < Items.size())
            {
                GUI_Selection_Text_Values[Command.Name] = Items[Value];
            }
            if(ImGui::BeginListBox(Command.Text.c_str()))
            {
                for(size_t Index = 0; Index < Items.size(); ++Index)
                {
                    bool Selected = Value == static_cast<int>(Index);
                    if(ImGui::Selectable(Items[Index].c_str(), Selected))
                    {
                        Value = static_cast<int>(Index);
                        GUI_Selection_Values[Command.Name] = Value;
                        GUI_Selection_Text_Values[Command.Name] = Items[Index];
                        GUI_Selection_Changed_Values[Command.Name] = true;
                        Run_GUI_Function(Command.Name, Value);
                    }
                }
                ImGui::EndListBox();
            }
        }
        else if(Command.Kind == "File_Picker")
        {
            Ensure_GUI_Window(In_Window);
            Draw_File_Picker(Command);
        }
        else if(Command.Kind == "Music_Picker")
        {
            Ensure_GUI_Window(In_Window);
            Draw_Music_Picker(Command);
        }
        else if(Command.Kind == "Playlist")
        {
            Ensure_GUI_Window(In_Window);
            Draw_Playlist(Command);
        }
        else if(Command.Kind == "Selectable")
        {
            Ensure_GUI_Window(In_Window);
            bool Selected = GUI_Checkbox_Values[Command.Name];
            if(ImGui::Selectable(Command.Text.c_str(), Selected))
            {
                GUI_Checkbox_Values[Command.Name] = !Selected;
                GUI_Checkbox_Changed_Values[Command.Name] = true;
                Run_GUI_Function(Command.Name, GUI_Checkbox_Values[Command.Name] ? 1 : 0);
            }
        }
        else if(Command.Kind == "Progress_Bar")
        {
            Ensure_GUI_Window(In_Window);
            float Fraction = std::clamp(Command.Float_Value, 0.0f, 1.0f);
            ImGui::ProgressBar(Fraction, ImVec2(-1.0f, 0.0f), Command.Text.empty() ? nullptr : Command.Text.c_str());
        }
        else if(Command.Kind == "Tooltip")
        {
            Ensure_GUI_Window(In_Window);
            if(ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", Command.Text.c_str());
            }
        }
        else if(Command.Kind == "Tree_Node")
        {
            Ensure_GUI_Window(In_Window);
            bool Open = ImGui::TreeNode(Command.Text.c_str());
            Tree_Stack.push_back(Open);
        }
        else if(Command.Kind == "Tree_End")
        {
            Ensure_GUI_Window(In_Window);
            if(!Tree_Stack.empty())
            {
                if(Tree_Stack.back())
                {
                    ImGui::TreePop();
                }
                Tree_Stack.pop_back();
            }
        }

        else if(Command.Kind == "Menu_Bar_Begin")
        {
            Ensure_GUI_Window(In_Window);
            Menu_Bar_Stack.push_back(ImGui::BeginMenuBar());
        }
        else if(Command.Kind == "Menu_Bar_End")
        {
            Ensure_GUI_Window(In_Window);
            if(!Menu_Bar_Stack.empty())
            {
                if(Menu_Bar_Stack.back())
                {
                    ImGui::EndMenuBar();
                }
                Menu_Bar_Stack.pop_back();
            }
        }
        else if(Command.Kind == "Menu_Begin")
        {
            Ensure_GUI_Window(In_Window);
            bool Parent_Open = Menu_Bar_Stack.empty() ? true : Menu_Bar_Stack.back();
            Menu_Stack.push_back(Parent_Open && ImGui::BeginMenu(Command.Text.c_str()));
        }
        else if(Command.Kind == "Menu_End")
        {
            Ensure_GUI_Window(In_Window);
            if(!Menu_Stack.empty())
            {
                if(Menu_Stack.back())
                {
                    ImGui::EndMenu();
                }
                Menu_Stack.pop_back();
            }
        }
        else if(Command.Kind == "Menu_Item")
        {
            Ensure_GUI_Window(In_Window);
            bool Parent_Open = Menu_Stack.empty() ? true : Menu_Stack.back();
            if(Parent_Open && ImGui::MenuItem(Command.Text.c_str()))
            {
                GUI_Clicked[Command.Name] = true;
                Run_GUI_Digital_Function(Command.Name);
            }
        }
    }

    while(!Tab_Item_Stack.empty())
    {
        if(Tab_Item_Stack.back()) ImGui::EndTabItem();
        Tab_Item_Stack.pop_back();
    }
    while(!Tab_Bar_Stack.empty())
    {
        if(Tab_Bar_Stack.back()) ImGui::EndTabBar();
        Tab_Bar_Stack.pop_back();
    }
    while(!Menu_Stack.empty())
    {
        if(Menu_Stack.back()) ImGui::EndMenu();
        Menu_Stack.pop_back();
    }
    while(!Menu_Bar_Stack.empty())
    {
        if(Menu_Bar_Stack.back()) ImGui::EndMenuBar();
        Menu_Bar_Stack.pop_back();
    }
    while(!Group_Stack.empty())
    {
        ImGui::EndGroup();
        Group_Stack.pop_back();
    }
    while(!Tree_Stack.empty())
    {
        if(Tree_Stack.back()) ImGui::TreePop();
        Tree_Stack.pop_back();
    }

    if(In_Window)
    {
        ImGui::End();
    }
}

void Draw_Mesh_Geometry(const Asset_State &Asset, const Mesh_State &Mesh)
{
    auto Shader=Shaders.find(Asset.Shader);
    Renderer().Shader_File(Shader==Shaders.end()?"":Shader->second);
    SDL_Color Line_Color = {245, 196, 66, 255};
    if(Asset.Shader != "" && Shaders.find(Asset.Shader) != Shaders.end())
    {
        Line_Color = {120, 220, 170, 255};
    }

    bool Wire_Only = Asset.Shader == "Wire";

    if(!Wire_Only && !Mesh.Triangles.empty())
    {
        Renderer().Lighting(true);
        glDisable(GL_BLEND);
    #ifndef __ANDROID__
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
#endif
        int Bound_Material = -1;
        bool Batch_Open=false;
        for(const Mesh_Triangle &Triangle : Mesh.Triangles)
        {
            int A = Triangle.A;
            int B = Triangle.B;
            int C = Triangle.C;
            if(A < 0 || B < 0 || C < 0) continue;
            if(static_cast<size_t>(A) >= Mesh.Vertices.size()) continue;
            if(static_cast<size_t>(B) >= Mesh.Vertices.size()) continue;
            if(static_cast<size_t>(C) >= Mesh.Vertices.size()) continue;

            int Material_Index = Triangle.Material;
            if(Material_Index < 0 || static_cast<size_t>(Material_Index) >= Mesh.Materials.size())
            {
                Material_Index = 0;
            }

            if(Bound_Material != Material_Index)
            {
                if(Batch_Open) Renderer().End();
                Bound_Material = Material_Index;
                const Mesh_Material &Material = Mesh.Materials[Material_Index];
                GLuint Texture_ID = Material.Texture_ID;
                auto Texture_It = Textures.find(Asset.Texture);
                if(Texture_It != Textures.end() && Texture_It->second.Texture != 0)
                {
                    Texture_ID = Texture_It->second.Texture;
                }

                if(Texture_ID != 0)
                {
                    Renderer().Texturing(true);
                    glBindTexture(GL_TEXTURE_2D, Texture_ID);
                    
                    Renderer().Color_Bytes(255, 255, 255, 255);
                }
                else
                {
                    Renderer().Texturing(false);
                    SDL_Color Diffuse = Material.Diffuse;
                    if(Diffuse.r < 8 && Diffuse.g < 8 && Diffuse.b < 8)
                    {
                        Diffuse = {120, 220, 170, 255};
                    }
                    Renderer().Color_Bytes(Diffuse.r, Diffuse.g, Diffuse.b, 255);
                }
                Renderer().Begin(Modern_OpenGL::Primitive::Triangles);
                Batch_Open=true;
            }

                int Indices[3] = {A, B, C};
                for(int Index : Indices)
                {
                    if(static_cast<size_t>(Index) < Mesh.Normals.size())
                    {
                        const Vec3 &Normal = Mesh.Normals[Index];
                        Renderer().Normal(Normal.X, Normal.Y, Normal.Z);
                    }
                    if(static_cast<size_t>(Index) < Mesh.UVs.size())
                    {
                        const Vec2 &UV = Mesh.UVs[Index];
                        Renderer().UV(UV.X, UV.Y);
                    }
                    const Vec3 &Vertex = Mesh.Vertices[Index];
                    Renderer().Vertex(Vertex.X, Vertex.Y, Vertex.Z);
                }
        }
        if(Batch_Open) Renderer().End();
    }
    else
    {
        glEnable(GL_BLEND);
        Renderer().Lighting(false);
        Renderer().Texturing(false);
        Renderer().Color_Bytes(Line_Color.r, Line_Color.g, Line_Color.b, Line_Color.a);
        Renderer().Begin(Modern_OpenGL::Primitive::Lines);
        for(const auto &Edge : Mesh.Edges)
        {
            if(Edge.first < 0 || Edge.second < 0) continue;
            if(static_cast<size_t>(Edge.first) >= Mesh.Vertices.size() || static_cast<size_t>(Edge.second) >= Mesh.Vertices.size()) continue;
            const Vec3 &A = Mesh.Vertices[Edge.first];
            const Vec3 &B = Mesh.Vertices[Edge.second];
            Renderer().Vertex(A.X, A.Y, A.Z);
            Renderer().Vertex(B.X, B.Y, B.Z);
        }
        Renderer().End();
    }
}



#ifdef __ANDROID__
// Radius about the local actor origin enclosing each primitive's transformed
// AABB. With normalized non-negative skin weights, a weighted blend of points
// lies inside the convex sphere enclosing every joint-transformed corner.
static float Android_Actor_Radius(Asset_State &asset)
{
    auto &actor=*asset.Actor;
    float maximum=0;
    for(size_t n=0;n<actor.primitives.size();++n){
        auto &primitive=actor.primitives[n];
        auto &b=asset.Android_Primitive_Bounds[n];
        auto palette=actor.Palette(primitive);
        for(auto &m:palette){
            for(int i=0;i<8;++i){
                const float x=b[(i&1)?3:0],y=b[(i&2)?4:1],z=b[(i&4)?5:2];
                const float tx=m[0]*x+m[4]*y+m[8]*z+m[12];
                const float ty=m[1]*x+m[5]*y+m[9]*z+m[13];
                const float tz=m[2]*x+m[6]*y+m[10]*z+m[14];
                maximum=std::max(maximum,tx*tx+ty*ty+tz*tz);
            }
        }
    }
    return std::sqrt(maximum)*1.02f+.10f;
}
static void Android_Prepare_Actor_Bounds(Asset_State &asset)
{
    auto &actor=*asset.Actor;
    for(auto &primitive:actor.primitives){
        if(primitive.vertices.empty()||!primitive.morphs.empty())return;
        auto q=primitive.vertices.front().position;
        std::array<float,6> b={q[0],q[1],q[2],q[0],q[1],q[2]};
        bool skin=actor.data->nodes[primitive.node].skin!=nullptr;
        for(auto &v:primitive.vertices){
            for(int i=0;i<3;++i){b[i]=std::min(b[i],v.position[i]);b[i+3]=std::max(b[i+3],v.position[i]);}
            if(skin){
                float w=0;for(float x:v.weights){if(x<0)return;w+=x;}
                if(std::abs(w-1)>0.002f)return;
            }
        }
        asset.Android_Primitive_Bounds.push_back(b);
    }
    if(actor.primitives.empty())return;
    asset.Android_Bounds_Valid=true;
    if(actor.data->animations_count==0&&actor.data->skins_count==0){
        asset.Android_Static_Radius=Android_Actor_Radius(asset);
        // Per-primitive local spheres avoid sending invisible furniture and
        // building components to low-end GPUs even when the building is visible.
        for(size_t n=0;n<actor.primitives.size();++n){
            auto &b=asset.Android_Primitive_Bounds[n];
            auto &m=actor.world[actor.primitives[n].node];
            const float x=(b[0]+b[3])*.5f,y=(b[1]+b[4])*.5f,z=(b[2]+b[5])*.5f;
            std::array<float,4> sphere={m[0]*x+m[4]*y+m[8]*z+m[12],m[1]*x+m[5]*y+m[9]*z+m[13],m[2]*x+m[6]*y+m[10]*z+m[14],0};
            float maximum=0;
            for(int i=0;i<8;++i){
                const float dx=b[(i&1)?3:0]-x,dy=b[(i&2)?4:1]-y,dz=b[(i&4)?5:2]-z;
                const float tx=m[0]*dx+m[4]*dy+m[8]*dz;
                const float ty=m[1]*dx+m[5]*dy+m[9]*dz;
                const float tz=m[2]*dx+m[6]*dy+m[10]*dz;
                maximum=std::max(maximum,tx*tx+ty*ty+tz*tz);
            }
            sphere[3]=std::sqrt(maximum)*1.02f+.05f;
            asset.Android_Static_Primitive_Spheres.push_back(sphere);
        }
    }
}
static bool Android_Sphere_Culled(const Window_State &window,Vec3 center,float radius)
{
    if(!window.Perspective)return false;
    // Exact same handedness and yaw/pitch/roll order as Set_Model_View.
    center={center.X-window.Camera_Location.X,center.Y-window.Camera_Location.Y,-(center.Z-window.Camera_Location.Z)};
    center=Rotate_Point(center,-window.Camera_Orientation.X,-window.Camera_Orientation.Y,-window.Camera_Orientation.Z);
    const float depth=-center.Z;
    const float h=std::tan(Degrees_To_Radians(window.Fovy)*.5f);
    const float w=h*float(window.View_W>0?window.View_W:window.Width)/float(std::max(1,window.View_H>0?window.View_H:window.Height));
    // Signed plane distances, with 5% margin to avoid edge popping. Do not
    // discard until the entire conservative sphere is outside a clip plane.
    radius=radius*1.05f+.05f;
    return depth+radius<window.Near||depth-radius>window.Far||
        std::abs(center.X)-w*depth>radius*std::sqrt(1+w*w)||
        std::abs(center.Y)-h*depth>radius*std::sqrt(1+h*h);
}
static bool Android_Actor_Culled(const Window_State &window,Asset_State &asset)
{
    if(!window.Perspective||!asset.Actor||!asset.Android_Bounds_Valid||
       !asset.Attachments.empty()||!asset.Parts.empty()||!asset.Mesh.empty()||
       !asset.Actor->proportions.empty()||!asset.Actor->morph.empty())return false;
    float radius=asset.Android_Static_Radius>=0?asset.Android_Static_Radius:Android_Actor_Radius(asset);
    radius*=std::max({std::abs(asset.Scale_X),std::abs(asset.Scale_Y),std::abs(asset.Scale_Z)});
    return Android_Sphere_Culled(window,{asset.X,asset.Y,asset.Z},radius);
}
static bool Android_Primitive_Culled(const Window_State &window,const Asset_State &asset,size_t index)
{
    if(index>=asset.Android_Static_Primitive_Spheres.size()||!asset.Actor->proportions.empty()||
       !asset.Actor->morph.empty()||!asset.Attachments.empty()||!asset.Parts.empty())return false;
    auto &sphere=asset.Android_Static_Primitive_Spheres[index];
    Vec3 c={sphere[0]*asset.Scale_X,sphere[1]*asset.Scale_Y,sphere[2]*asset.Scale_Z};
    // Model transform is Translate * Yaw * Pitch * Roll * Scale.
    c=Rotate_Point(c,0,0,asset.Roll);
    c=Rotate_Point(c,0,asset.Pitch,0);
    c=Rotate_Point(c,asset.Yaw,0,0);
    c.X+=asset.X;c.Y+=asset.Y;c.Z+=asset.Z;
    return Android_Sphere_Culled(window,c,sphere[3]*std::max({std::abs(asset.Scale_X),std::abs(asset.Scale_Y),std::abs(asset.Scale_Z)}));
}
#endif

void Draw_Actor(const Asset_State &asset,const Window_State &window,bool top_level){
    auto &actor=*asset.Actor;Renderer().Shader_File("");Renderer().Lighting(true);glDisable(GL_BLEND);
#ifndef __ANDROID__
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
#endif
#ifdef __ANDROID__
    size_t primitive_index=0;
#else
    (void)window;(void)top_level;
#endif
    for(const auto &primitive:actor.primitives){
#ifdef __ANDROID__
        const size_t index=primitive_index++;
        if(top_level&&Android_Primitive_Culled(window,asset,index))continue;
#endif
        if(primitive.wardrobe_group&&primitive.wardrobe_group!=actor.wardrobe_selected)continue;
        auto matrices=actor.Palette(primitive);std::vector<Modern_OpenGL::Mat4> palette;for(auto &m:matrices)palette.push_back({m});Renderer().Skin(palette);
        std::array<float,4> color{0.7f,0.8f,0.7f,1};
        if(primitive.material>=0){auto &m=actor.data->materials[primitive.material];std::copy_n(m.pbr_metallic_roughness.base_color_factor,4,color.data());}
        // Wardrobe textile baseColorFactor was authored in linear space.
        // This older actor shader consumes display-space tint; convert only
        // the new physical garment materials, never source body/skin or other actors.
        if(!actor.wardrobe_groups.empty()&&primitive.material>0)for(int i=0;i<3;++i)color[i]=std::pow(std::clamp(color[i],0.f,1.f),.55f);
        auto c=asset.Actor_Colors.find(primitive.material);if(c!=asset.Actor_Colors.end())color=c->second;
        Renderer().Color(color[0],color[1],color[2],color[3]);
        auto override=asset.Actor_Textures.find(primitive.material);auto texture=Textures.find(override==asset.Actor_Textures.end()?asset.Texture:override->second);
        bool textured=texture!=Textures.end()&&texture->second.Texture;Renderer().Texturing(textured);if(textured)glBindTexture(GL_TEXTURE_2D,texture->second.Texture);
        auto weights=actor.Morph_Weights(primitive);
#ifdef __ANDROID__
        // Static GLB geometry and non-morphing skeletal geometry use actual
        // indexed device buffers; transforms and animated skin palettes stay live.
        if(weights.empty() && Renderer().Draw_Cached_Actor(primitive,actor.data,actor.data->nodes[primitive.node].skin!=nullptr)){
            Renderer().Skin({});continue;
        }
#endif
        Renderer().Begin(Modern_OpenGL::Primitive::Triangles);
        std::vector<Bananas3D::Vertex> morphed;
        if(!weights.empty()){morphed.reserve(primitive.vertices.size());for(size_t i=0;i<primitive.vertices.size();++i)morphed.push_back(actor.Morphed(primitive,i,weights));}
        for(auto index:primitive.indices){auto v=weights.empty()?actor.Morphed(primitive,index,weights):morphed[index];Renderer().Weights(v.joints,v.weights);Renderer().Normal(v.normal[0],v.normal[1],v.normal[2]);Renderer().UV(v.uv[0],v.uv[1]);Renderer().Vertex(v.position[0],v.position[1],v.position[2]);}
        Renderer().End();Renderer().Skin({});
    }
}

void Draw_Mesh_Asset(Window_State &Window, const Asset_State &Asset,bool top_level=false)
{
    (void)Window;

    Renderer().Push();
    Renderer().Translate(Asset.X, Asset.Y, Asset.Z);
    Renderer().Rotate(Asset.Yaw, 0.0f, 1.0f, 0.0f);
    Renderer().Rotate(Asset.Pitch, 1.0f, 0.0f, 0.0f);
    Renderer().Rotate(Asset.Roll, 0.0f, 0.0f, 1.0f);
    Renderer().Scale(Asset.Scale_X, Asset.Scale_Y, Asset.Scale_Z);

    if(Asset.Actor)Draw_Actor(Asset,Window,top_level);
    auto Mesh_It = Meshes.find(Asset.Mesh);
    if(Mesh_It != Meshes.end())
    {
        Draw_Mesh_Geometry(Asset, Mesh_It->second);
    }

    if(Asset.Actor)for(const auto &attachment:Asset.Attachments){auto it=Assets.find(attachment.Asset);if(it==Assets.end())continue;
        Renderer().Push();Renderer().Transform({Asset.Actor->world[Asset.Actor->Node(attachment.Node)]});Renderer().Transform({attachment.Local});Draw_Mesh_Asset(Window,it->second);Renderer().Pop();}
    for(const Asset_State &Part : Asset.Parts)
    {
        Draw_Mesh_Asset(Window, Part);
    }

    Renderer().Pop();
}

extern "C" void Constructor()
{
    Ensure_SDL();
}

extern "C" void Destructor()
{
    Make_Current_GL_Context();

    if(ImGui_Ready)
    {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL2_Shutdown();
        Editor_Text_Styles.clear();Editor_Fonts_Dirty=false;
        ImGui::DestroyContext();
        ImGui_Ready = false;
        ImGui_Platform_Window = nullptr;
    }

    Destroy_GL_Resources();

    for(auto &Item : Fonts)
    {
        Destroy_Font(Item.second);
    }
    Fonts.clear();

    Text_Commands.clear();
    GUI_Commands.clear();
    GUI_File_Pickers.clear();
    GUI_Music_Pickers.clear();
    GUI_Playlists.clear();
    GUI_Window_Closed.clear();
    GUI_Window_Functions.clear();
    Viewport_Grids.clear();
    Music_Title_Cache.clear();

    for(auto &Item : Windows)
    {
        Destroy_Window(Item.second);
    }

    Windows.clear();

    if(SDL_Ready)
    {
        if(TTF_Ready)
        {
            TTF_Quit();
            TTF_Ready = false;
        }
        if(IMG_Ready)
        {
            IMG_Quit();
            IMG_Ready = false;
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
        SDL_Ready = false;
    }
}

extern "C" void Set_Paths(std::string Path_of_Resources)
{
    Resources = Path_of_Resources;
    Graphics_Path = Resources + "/Graphics/";
    Icon_Path = Graphics_Path + "Icons/";
    Texture_Path = Graphics_Path + "Textures/";
    Font_Path = Graphics_Path + "Fonts/";
    Shader_Path = Graphics_Path + "Shaders/";
    Mesh_Path = Graphics_Path + "Meshes/";
    Material_Path = Graphics_Path + "Materials/";
    GUI_Path = Graphics_Path + "GUI/";
}

extern "C" void Add_Window(std::string Name, std::string Title, int Width, int Height)
{
    if(!Ensure_SDL()) return;

    Delete_Window(Name);

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
#ifdef __ANDROID__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS,"LandscapeLeft LandscapeRight");
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    if(!Windows.empty()) Make_Current_GL_Context();
    SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, Windows.empty()?0:1);

    Window_State State;
    State.Width = Width;
    State.Height = Height;
    State.View_W = Width;
    State.View_H = Height;
    State.Window = SDL_CreateWindow(
        Title.c_str(),
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        Width,
        Height,
#ifdef __ANDROID__
        SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_ALLOW_HIGHDPI
#else
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL
#endif
    );

    if(State.Window == nullptr)
    {
        if(DEBUG) std::cout << "SDL window could not be created: " << SDL_GetError() << std::endl;
        return;
    }

    State.GL_Context = SDL_GL_CreateContext(State.Window);
    if(State.GL_Context == nullptr)
    {
        std::string Error=SDL_GetError();
        SDL_DestroyWindow(State.Window);
        throw std::runtime_error("Could not create OpenGL 3.3 core context: "+Error);
    }

    SDL_GL_MakeCurrent(State.Window, State.GL_Context);
    try {
        GLint Major=0,Minor=0,Profile=0;
        glGetIntegerv(GL_MAJOR_VERSION,&Major); glGetIntegerv(GL_MINOR_VERSION,&Minor);
#ifdef __ANDROID__
        if(Major<3)throw std::runtime_error("Modern Graphics requires OpenGL ES 3.0 or newer");
        GLint uniformVectors=0;glGetIntegerv(GL_MAX_VERTEX_UNIFORM_VECTORS,&uniformVectors);
        __android_log_print(ANDROID_LOG_INFO,"AppealGLES","MODERN_GLES_INIT vendor=%s renderer=%s version=%s vertexUniformVectors=%d",glGetString(GL_VENDOR),glGetString(GL_RENDERER),glGetString(GL_VERSION),uniformVectors);
        if(uniformVectors<252)throw std::runtime_error("Device has insufficient GLES vertex uniforms for current skeletal shader");
#else
        glGetIntegerv(GL_CONTEXT_PROFILE_MASK,&Profile);
        if(Major<3 || (Major==3 && Minor<3) || !(Profile&GL_CONTEXT_CORE_PROFILE_BIT))
            throw std::runtime_error("Modern Graphics requires an OpenGL 3.3 core context");
#endif
        Renderers.emplace(State.GL_Context,std::make_unique<Modern_OpenGL>());
    } catch(...) {SDL_GL_DeleteContext(State.GL_Context);SDL_DestroyWindow(State.Window);throw;}
    SDL_GL_SetSwapInterval(1);
    glEnable(GL_DEPTH_TEST);
    
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    Windows[Name] = State;
    Focused_Window = Name;

    if(!ImGui_Ready)
    {
        Ensure_ImGui(Windows[Name]);
    }
}

extern "C" void Add_Full_Screen_Window(std::string Name, int Monitor)
{
    if(!Ensure_SDL()) return;
    SDL_DisplayMode Mode;
    if(SDL_GetCurrentDisplayMode(Monitor, &Mode) != 0)
    {
        if(DEBUG) std::cout << "SDL display mode unavailable: " << SDL_GetError() << std::endl;
        Add_Window(Name, "Appeal", 1280, 720);
        return;
    }

    // SDL remembers this geometry when Alt+Enter returns to windowed mode.
    Add_Window(Name, "Appeal", std::min(1280, Mode.w * 3 / 4), std::min(800, Mode.h * 3 / 4));
    Window_State *State = Find_Window(Name);
    if(State != nullptr)
    {
        SDL_SetWindowFullscreen(State->Window, SDL_WINDOW_FULLSCREEN_DESKTOP);
        int Drawable_W = 0;
        int Drawable_H = 0;
        SDL_GL_GetDrawableSize(State->Window, &Drawable_W, &Drawable_H);
        if(Drawable_W > 0 && Drawable_H > 0)
        {
            State->Width = Drawable_W;
            State->Height = Drawable_H;
            State->View_X = 0;
            State->View_Y = 0;
            State->View_W = Drawable_W;
            State->View_H = Drawable_H;
            State->Custom_Viewport = false;
        }
    }
}

extern "C" bool Toggle_Fullscreen(std::string Name)
{
#ifdef __ANDROID__
    return Window_Open(Name); // SDL Android game surface remains fullscreen landscape.
#endif
    Window_State *State = Find_Window(Name);
    if(!State || !State->Window) return false;
    Uint32 Flags = SDL_GetWindowFlags(State->Window);
    Uint32 Mode = (Flags & SDL_WINDOW_FULLSCREEN) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP;
    if(SDL_SetWindowFullscreen(State->Window, Mode) != 0)
    {
        if(DEBUG) std::cout << "SDL fullscreen toggle failed: " << SDL_GetError() << std::endl;
        return false;
    }
    return true;
}

extern "C" void Set_Window_Title(std::string Name, std::string Title)
{
    Window_State *State = Find_Window(Name);
    if(State != nullptr) SDL_SetWindowTitle(State->Window, Title.c_str());
}

extern "C" void Delete_Window(std::string Name)
{
    auto It = Windows.find(Name);
    if(It == Windows.end()) return;

    if(Windows.size() == 1 && ImGui_Ready)
    {
        if(It->second.Window != nullptr && It->second.GL_Context != nullptr)
        {
            SDL_GL_MakeCurrent(It->second.Window, It->second.GL_Context);
        }
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL2_Shutdown();
        Editor_Text_Styles.clear();Editor_Fonts_Dirty=false;
        ImGui::DestroyContext();
        ImGui_Ready = false;
        ImGui_Platform_Window = nullptr;
    }

    if(Windows.size() == 1)
    {
        if(It->second.Window != nullptr && It->second.GL_Context != nullptr)
        {
            SDL_GL_MakeCurrent(It->second.Window, It->second.GL_Context);
        }
        Destroy_GL_Resources();
    }

    if(ImGui_Ready && ImGui_Platform_Window==It->second.Window && Windows.size()>1)
    {
        // The shared GUI context outlives its original native host window.
        auto Next=Windows.begin(); if(Next==It) ++Next;
        ImGui_ImplSDL2_Shutdown();
        if(!ImGui_ImplSDL2_InitForOpenGL(Next->second.Window,Next->second.GL_Context))
            throw std::runtime_error("Could not rebind the GUI to its remaining window");
        ImGui_Platform_Window=Next->second.Window;
    }
    Destroy_Window(It->second);
    Windows.erase(It);

    if(Focused_Window == Name)
    {
        Focused_Window = Windows.empty() ? "" : Windows.begin()->first;
    }
}

extern "C" void Close_All()
{
    std::vector<std::string> Names;
    for(const auto &Item : Windows)
    {
        Names.push_back(Item.first);
    }

    for(const std::string &Name : Names)
    {
        Delete_Window(Name);
    }
}

extern "C" void Show(std::string Name)
{
    Window_State *State = Find_Window(Name);
    if(State != nullptr) SDL_ShowWindow(State->Window);
}

extern "C" void Hide(std::string Name)
{
    Window_State *State = Find_Window(Name);
    if(State != nullptr) SDL_HideWindow(State->Window);
}

extern "C" void Set_Focus(std::string Name)
{
    Window_State *State = Find_Window(Name);
    if(State != nullptr)
    {
        Focused_Window = Name;
        SDL_RaiseWindow(State->Window);
    }
}

extern "C" void Set_Monitor(std::string Name, int Monitor)
{
    Window_State *State = Find_Window(Name);
    if(State == nullptr) return;

    SDL_Rect Bounds;
    if(SDL_GetDisplayBounds(Monitor, &Bounds) == 0)
    {
        SDL_SetWindowPosition(State->Window, Bounds.x + 64, Bounds.y + 64);
    }
}

extern "C" void Set_FPS(int Frames)
{
    if(Frames > 0) Target_FPS = Frames;
}

extern "C" void Set_Window_Icon(std::string Name, std::string File)
{
    if(!Ensure_SDL()) return;

    Window_State *State = Find_Window(Name);
    if(State == nullptr || State->Window == nullptr)
    {
        if(DEBUG) std::cout << "Window not found for icon: " << Name << std::endl;
        return;
    }

    std::string Full_File = Icon_Path + File;

#ifdef __MINGW32__
    SDL_SysWMinfo Window_Info;
    SDL_VERSION(&Window_Info.version);
    if(SDL_GetWindowWMInfo(State->Window, &Window_Info) == SDL_TRUE)
    {
        HICON Big_Icon = static_cast<HICON>(LoadImageA(nullptr, Full_File.c_str(), IMAGE_ICON, 32, 32, LR_LOADFROMFILE));
        HICON Small_Icon = static_cast<HICON>(LoadImageA(nullptr, Full_File.c_str(), IMAGE_ICON, 16, 16, LR_LOADFROMFILE));
        if(Big_Icon != nullptr || Small_Icon != nullptr)
        {
            if(State->Big_Icon != nullptr) DestroyIcon(State->Big_Icon);
            if(State->Small_Icon != nullptr) DestroyIcon(State->Small_Icon);

            State->Big_Icon = Big_Icon;
            State->Small_Icon = Small_Icon;

            HWND Window_Handle = Window_Info.info.win.window;
            if(State->Big_Icon != nullptr)
            {
                SendMessageA(Window_Handle, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(State->Big_Icon));
            }
            if(State->Small_Icon != nullptr)
            {
                SendMessageA(Window_Handle, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(State->Small_Icon));
            }
            return;
        }
    }
#endif

    SDL_Surface *Icon = IMG_Load(Full_File.c_str());
    if(Icon == nullptr)
    {
        Icon = SDL_LoadBMP(Full_File.c_str());
    }

    if(Icon == nullptr)
    {
        if(DEBUG) std::cout << "Window icon did not load: " << Full_File << std::endl
                  << "SDL_image Error: " << IMG_GetError() << std::endl
                  << "SDL Error: " << SDL_GetError() << std::endl;
        return;
    }

    SDL_SetWindowIcon(State->Window, Icon);
    SDL_FreeSurface(Icon);
}

extern "C" void Set_View_Port(std::string Window, int X, int Y, int W, int H)
{
    Window_State *State = Find_Window(Window);
    if(State == nullptr) return;

    State->View_X = X;
    State->View_Y = Y;
    State->View_W = W;
    State->View_H = H;
    State->Custom_Viewport = true;
}

extern "C" void Set_Perspective(std::string Window, float Fovy, float Near, float Far)
{
    Window_State *State = Find_Window(Window);
    if(State == nullptr) return;

    State->Perspective = true;
    State->Fovy = Fovy;
    State->Near = Near;
    State->Far = Far;
}

extern "C" void Set_Ortho(std::string Window, float Left, float Right, float Bottom, float Top, float Near, float Far)
{
    Window_State *State = Find_Window(Window);
    if(State == nullptr) return;

    State->Perspective = false;
    State->Ortho_Left = Left;
    State->Ortho_Right = Right;
    State->Ortho_Bottom = Bottom;
    State->Ortho_Top = Top;
    State->Near = Near;
    State->Far = Far;
}

extern "C" void Set_Camera_Location(std::string Window, float X, float Y, float Z)
{
    Window_State *State = Find_Window(Window);
    if(State == nullptr) return;

    State->Camera_Location = {X, Y, Z};
}

extern "C" void Set_Camera_Orientation(std::string Window, float Yaw, float Pitch, float Roll)
{
    Window_State *State = Find_Window(Window);
    if(State == nullptr) return;

    State->Camera_Orientation = {Yaw, Pitch, Roll};
}

extern "C" void Move_Camera(std::string Window, float X, float Y, float Z)
{
    Window_State *State = Find_Window(Window);
    if(State == nullptr) return;

    State->Camera_Location.X += X;
    State->Camera_Location.Y += Y;
    State->Camera_Location.Z += Z;
}

extern "C" void Rotate_Camera(std::string Window, float Yaw, float Pitch, float Roll)
{
    Window_State *State = Find_Window(Window);
    if(State == nullptr) return;

    State->Camera_Orientation.X += Yaw;
    State->Camera_Orientation.Y += Pitch;
    State->Camera_Orientation.Z += Roll;
}

extern "C" void Update_Camera(std::string Window)
{
    Find_Window(Window);
}

extern "C" void Load_Shader(std::string Name, std::string File)
{
    const std::string Path=Shader_Path+File;
    // Compile immediately when a window exists; otherwise defer until first use.
    if(Make_Current_GL_Context()) {
        for(auto& Pair:Renderers) {
            for(auto& Window:Windows) if(Window.second.GL_Context==Pair.first) {
                SDL_GL_MakeCurrent(Window.second.Window,Pair.first);
                Pair.second->Invalidate_Shader(Path);
                Pair.second->Validate_Shader(Path);
            }
        }
    }
    Shaders[Name] = Path;
}

// Video frames use the same named texture registry as file-loaded textures.
extern "C" bool Video_Upload(const char *Name,int Width,int Height,int Stride,const unsigned char *Pixels)
{
    if(!Name || !*Name || !Pixels || Width<=0 || Height<=0 || Width>8192 || Height>8192 || Stride<Width*4 || Stride%4!=0) return false;
    auto *Window=Render_Window();if(!Window || !Window->GL_Context) return false;
    SDL_GL_MakeCurrent(Window->Window,Window->GL_Context);
    auto &Texture=Textures[Name];
    if(!Texture.Texture) glGenTextures(1,&Texture.Texture);
    glBindTexture(GL_TEXTURE_2D,Texture.Texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    GLint Alignment=4,Row_Length=0;glGetIntegerv(GL_UNPACK_ALIGNMENT,&Alignment);glGetIntegerv(GL_UNPACK_ROW_LENGTH,&Row_Length);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,Stride/4);
    if(Texture.Width!=Width || Texture.Height!=Height) glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,Width,Height,0,GL_RGBA,GL_UNSIGNED_BYTE,Pixels);
    else glTexSubImage2D(GL_TEXTURE_2D,0,0,0,Width,Height,GL_RGBA,GL_UNSIGNED_BYTE,Pixels);
    glPixelStorei(GL_UNPACK_ALIGNMENT,Alignment);glPixelStorei(GL_UNPACK_ROW_LENGTH,Row_Length);
    Texture.Width=Width;Texture.Height=Height;return true;
}
extern "C" void Video_Draw(const char *Name,int X,int Y,int Width,int Height)
{
    if(!Name || Width<=0 || Height<=0) return;
    auto &Asset=Assets[std::string("VideoDraw.")+Name];Asset.Texture=Name;Asset.Pixel_Rect=true;
    Asset.Pixel_Width=Width;Asset.Pixel_Height=Height;Asset.Paste(X,Y,0);Asset.Draw_Order=100000;
}
extern "C" void Video_Release(const char *Name)
{
    if(!Name)return;
    Assets.erase(std::string("VideoDraw.")+Name);
    auto It=Textures.find(Name);if(It!=Textures.end()){Destroy_Texture(It->second);Textures.erase(It);}
}

extern "C" bool Try_Load_Texture(std::string Name, std::string File)
{
    if(!Ensure_SDL()) return false;

    Window_State *Window = Render_Window();
    if(Window == nullptr)
    {
        if(DEBUG) std::cout << "Load_Texture needs a window before loading: " << Name << std::endl;
        return false;
    }

    Texture_State State;
    State.File = Texture_Path + File;

    if(SDL_GL_MakeCurrent(Window->Window, Window->GL_Context)!=0) return false;
    State.Texture = Load_GL_Texture_File(State.File, &State.Width, &State.Height);
    if(State.Texture == 0)
    {
        return false;
    }
    auto existing=Textures.find(Name);
    if(existing!=Textures.end()) Destroy_Texture(existing->second);
    Textures[Name]=std::move(State);
    return true;
}
extern "C" void Load_Texture(std::string Name, std::string File)
{
    Try_Load_Texture(Name,File);
}

extern "C" void Load_Font(std::string Name, std::string File, int Size)
{
    if(!Ensure_SDL()) return;

    Font_State &State = Fonts[Name];
    Destroy_Font(State);
    State.File = Font_Path + File;
    State.Size = Size;
    State.Font = TTF_OpenFont(State.File.c_str(), Size);

    if(State.Font == nullptr)
    {
        if(DEBUG) std::cout << "Font did not load: " << State.File << std::endl
                  << "TTF Error: " << TTF_GetError() << std::endl;
    }
}

extern "C" void Load_Mesh(std::string Name, std::string File)
{
    Meshes[Name] = Load_Mesh_File(Mesh_Path + File);
}

extern "C" void Free_Texture(std::string Name);
extern "C" void Load_Asset(std::string Name, std::string File)
{
    for(const auto &key:Assets[Name].Actor_Owned_Textures)Free_Texture(key);
    Assets[Name].Actor_Owned_Textures.clear();Assets[Name].Actor_Textures.clear();Assets[Name].Actor_Colors.clear();
    Assets[Name].Actor.reset();Assets[Name].Attachments.clear();
    Assets[Name].File = File;
    if(Extension_Of(File) == ".b3d")
    {
        Assets[Name] = Load_B3D_Asset_File(Name, File);
    }
    else if(Meshes.find(Name) != Meshes.end())
    {
        Assets[Name].Mesh = Name;
    }
    else if(Meshes.find(File) != Meshes.end())
    {
        Assets[Name].Mesh = File;
    }
    else
    {
        Meshes[Name] = Load_Mesh_File(Mesh_Path + File);
        Assets[Name].Mesh = Name;
    }
}

extern "C" void Free_Texture(std::string Name)
{
    auto It = Textures.find(Name);
    if(It == Textures.end())
    {
        return;
    }

    if(Make_Current_GL_Context())
    {
        Destroy_Texture(It->second);
    }
    Textures.erase(It);
}

extern "C" void Free_Asset(std::string Name)
{
    auto found=Assets.find(Name);if(found!=Assets.end())for(const auto &key:found->second.Actor_Owned_Textures)Free_Texture(key);
    Assets.erase(Name);
    if(Active_Asset == Name)
    {
        Active_Asset = "";
    }
}


// Animation sheets are cached as whole textures; each asset owns its player.
extern "C" bool Load_Animation(std::string Name, std::string Animation, std::string File,
                                int Width, int Height, int First, int Count)
{
    if(Name.empty() || Animation.empty() || Width <= 0 || Height <= 0 || First < 0 || Count <= 0)
        return false;
    Window_State *Window = Render_Window();
    if(!Window || !Ensure_SDL()) return false;
    std::string Full_File = Normalize_Path(Graphics_Path + "Sprites/" + File);
    std::string Key = "Animation:" + Full_File;
    auto Existing = Textures.find(Key);
    bool New_Texture = Existing == Textures.end();
    Texture_State &Sheet = Textures[Key];
    if(!Sheet.Texture) {
        SDL_GL_MakeCurrent(Window->Window, Window->GL_Context);
        Sheet.File = Full_File;
        Sheet.Texture = Load_GL_Texture_File(Full_File, &Sheet.Width, &Sheet.Height);
        if(!Sheet.Texture) { Textures.erase(Key); return false; }
        glBindTexture(GL_TEXTURE_2D, Sheet.Texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    auto Found = Assets.find(Name);
    auto Player = Found == Assets.end() ? nullptr :
        std::dynamic_pointer_cast<Bananas::Animations_2D>(Found->second.Animation_Player);
    if(!Player) Player = std::make_shared<Bananas::Animations_2D>();
    if(!Player->Load(Animation, Key, Sheet.Width, Sheet.Height, Width, Height, First, Count)) {
        if(New_Texture) { Destroy_Texture(Sheet); Textures.erase(Key); }
        return false;
    }
    Assets[Name].Animation_Player = Player;
    return true;
}

Bananas::Animations* Find_Animations(const std::string& Name)
{
    auto It = Assets.find(Name);
    return It == Assets.end() ? nullptr : It->second.Animation_Player.get();
}
extern "C" bool Set_Animation(std::string Name, std::string Animation)
{
    auto Player = Find_Animations(Name);
    return Player && Player->Select(Animation);
}
extern "C" void Reset_Animation(std::string Name)
{
    auto Player = Find_Animations(Name);
    if(Player) Player->Reset();
}
extern "C" bool Set_Animation_FPS(std::string Name, std::string Animation, float FPS)
{
    auto Player = Find_Animations(Name);
    return Player && Player->Set_FPS(Animation, FPS);
}
extern "C" bool Set_Animation_Mode(std::string Name, std::string Animation, std::string Mode)
{
    auto Player = Find_Animations(Name);
    return Player && Player->Set_Mode(Animation, Mode);
}
extern "C" int Animation_Frame(std::string Name)
{
    auto Player = Find_Animations(Name);
    return Player ? Player->Frame_Index() : -1;
}
extern "C" std::string Current_Animation(std::string Name)
{
    auto Player = Find_Animations(Name);
    return Player ? Player->Current_Name() : "";
}
extern "C" void Rotate(std::string Name, float Turn, float Tilt, float Pitch)
{
    auto &Asset = Assets[Name];
    Asset.Rotate(Turn, Tilt, Pitch);
    Asset.Yaw = Turn;
    Asset.Roll = Tilt;
}
extern "C" void Set_Draw_Order(std::string Name, int Order)
{
    Assets[Name].Draw_Order = Order;
}

extern "C" void Paste_Rect(std::string Name,float Left,float Top,float Right,float Bottom)
{
    auto &Asset=Assets[Name];
    const int X=int(std::floor(Left)),Y=int(std::floor(Top));
    Asset.Pixel_Rect=true;
    Asset.Pixel_Width=std::max(0,int(std::floor(Right))-X);
    Asset.Pixel_Height=std::max(0,int(std::floor(Bottom))-Y);
    Asset.Paste(X,Y,0);
}

extern "C" void Paste(std::string Name, int X, int Y, int Z)
{
    Assets[Name].Pixel_Rect=false;
    Assets[Name].Paste(X, Y, Z);
}

extern "C" void Set_Texture(std::string Name, std::string Texture)
{
    Assets[Name].Animation_Player.reset();
    Assets[Name].Texture = Texture;
}

extern "C" void Set_Shader(std::string Name, std::string Shader)
{
    Assets[Name].Shader = Shader;
}

extern "C" void Set_Location(std::string Name, float X, float Y, float Z)
{
    Assets[Name].X = X;
    Assets[Name].Y = Y;
    Assets[Name].Z = Z;
}

extern "C" void Set_Orientation(std::string Name, float Yaw, float Pitch, float Roll)
{
    Assets[Name].Yaw = Yaw;
    Assets[Name].Pitch = Pitch;
    Assets[Name].Roll = Roll;
}

extern "C" void Set_Scale(std::string Name, float X, float Y, float Z)
{
    Assets[Name].Scale_X = X;
    Assets[Name].Scale_Y = Y;
    Assets[Name].Scale_Z = Z;
}

extern "C" void Move_Asset(std::string Name, float X, float Y, float Z)
{
    Assets[Name].X += X;
    Assets[Name].Y += Y;
    Assets[Name].Z += Z;
}

extern "C" void Rotate_Asset(std::string Name, float Yaw, float Pitch, float Roll)
{
    Assets[Name].Yaw += Yaw;
    Assets[Name].Pitch += Pitch;
    Assets[Name].Roll += Roll;
}

extern "C" void Set_Active_Asset(std::string Name)
{
    Active_Asset = Name;
}

extern "C" void Rotate_Active_Yaw_Input(int Value)
{
    if(Active_Asset == "" || Assets.find(Active_Asset) == Assets.end()) return;
    float Amount = static_cast<float>(Value) / 32768.0f;
    Assets[Active_Asset].Yaw += Amount * 3.0f;
}

extern "C" void Move_Active_Forward_Input(int Value)
{
    if(Active_Asset == "" || Assets.find(Active_Asset) == Assets.end()) return;
    float Amount = static_cast<float>(Value) / 32768.0f;
    Assets[Active_Asset].Z += -Amount * 0.08f;
}

extern "C" void Draw_Text(std::string Font, std::string Text, float X, float Y)
{
    Text_Commands.push_back({Font, Text, X, Y, {230, 236, 245, 255}});
}

extern "C" void Draw_Rect(std::string Name, float X, float Y, float W, float H, int R, int G, int B, int A)
{
    Rect_Commands[Name] = {Name, X, Y, W, H, {
        static_cast<Uint8>(std::clamp(R, 0, 255)),
        static_cast<Uint8>(std::clamp(G, 0, 255)),
        static_cast<Uint8>(std::clamp(B, 0, 255)),
        static_cast<Uint8>(std::clamp(A, 0, 255))
    }};
}

extern "C" void Set_GUI_Editor_Mode(bool Enabled)
{
    if(!Enabled && GUI_Editor_Mode && ImGui_Ready) {
        ImGui::SaveIniSettingsToDisk(Editor_Ini_Path.c_str());
        ImGui::GetIO().IniFilename="imgui.ini";
    }
    GUI_Editor_Mode=Enabled;
    Editor_Layout_Checked=false; Editor_Last_Focus.clear();
    if(Enabled && ImGui_Ready) {
        fs::create_directories(Graphics_Path+"GUI");
        Editor_Ini_Path=Graphics_Path+"GUI/Editor_Layout.ini";
        ImGui::GetIO().IniFilename=Editor_Ini_Path.c_str();
        ImGui::ClearIniSettings();
        std::ifstream Layout_File(Editor_Ini_Path,std::ios::binary);
        std::string Layout((std::istreambuf_iterator<char>(Layout_File)),{});
        const std::string Old="[Window][Tile Editor Controls]", New="[Window][Editor Controls]";
        size_t Position=0;
        while((Position=Layout.find(Old,Position))!=std::string::npos) { Layout.replace(Position,Old.size(),New); Position+=New.size(); }
        if(!Layout.empty()) ImGui::LoadIniSettingsFromMemory(Layout.data(),Layout.size());
    }
}
extern "C" void GUI_Reset_Editor_Layout()
{
    Editor_Reset_Layout=true;
    for(auto &Entry:GUI_Window_Closed) {
        const bool Was_Closed=Entry.second;Entry.second=false;
        if(Was_Closed) Run_Window_Function(Entry.first,true);
    }
}
extern "C" void GUI_Begin_Frame() { GUI_Commands.clear(); }
extern "C" void GUI_Set_Window_Open(std::string Name,bool Open)
{
    GUI_Window_Closed[Name]=!Open;
}
extern "C" void GUI_Set_Window_Functions(std::string Name,std::string Close,std::string Open)
{
    GUI_Window_Functions[Name]={Close,Open};
}
extern "C" void GUI_Begin_Window(std::string Name)
{
    if(GUI_Editor_Mode && Name=="Tile Editor Controls") Name="Editor Controls";
    GUI_Commands.push_back({"Begin",Name,Name});
}
extern "C" void GUI_Editor_Viewport(std::string Name,int X,int Y,int W,int H)
{
    GUI_Command Command; Command.Kind="Editor_Viewport"; Command.Name=Name;
    Command.Image_X=X; Command.Image_Y=Y; Command.Image_W=W; Command.Image_H=H;
    if(X<0 || Y<0 || W<=0 || H<=0 || W>1400-X || H>800-Y) return;
    GUI_Commands.push_back(std::move(Command));
}
extern "C" void GUI_Viewport_Grid(std::string Name,int Columns,int Rows)
{
    auto &Grid=Viewport_Grids[Name];Grid.Columns=Columns;Grid.Rows=Rows;
}
extern "C" void GUI_Map_Preview(std::string Name,std::string Target,int X,int Y,int W,int H,int Size)
{
    if(X<0 || Y<0 || W<=0 || H<=0 || X+W>1400 || Y+H>800 || Size<=0) return;
    GUI_Command Command;Command.Kind="Map_Preview";Command.Name=Name;Command.Value_Text=Target;
    Command.Image_X=X;Command.Image_Y=Y;Command.Image_W=W;Command.Image_H=H;Command.Image_Size=Size;
    GUI_Commands.push_back(std::move(Command));
}
extern "C" int GUI_Viewport_Value(std::string Name,std::string Field)
{
    const auto &V=Viewport_Inputs[Name];
    if(Field=="Held")return V.Held;
    if(Field=="Orbit")return V.Orbit;
    if(Field=="Z")return V.Z;
    if(Field=="Yaw")return V.Yaw;
    if(Field=="Pitch")return V.Pitch;
    if(Field=="Drop_Cell") return V.Drop_Cell;
    if(Field=="Drop_Source") return V.Drop_Source;
    if(Field=="X") return V.X;
    if(Field=="Y") return V.Y;
    if(Field=="Left") return V.Left;
    if(Field=="Right") return V.Right;
    if(Field=="Middle") return V.Middle;
    if(Field=="Wheel") return V.Wheel;
    if(Field=="Hovered") return V.Hovered;
    if(Field=="Origin_X") return V.Origin_X;
    if(Field=="Origin_Y") return V.Origin_Y;
    if(Field=="Width") return V.Width;
    if(Field=="Height") return V.Height;
    return 0;
}

// Analyze source pixels independently of a window or GL texture.
struct Sprite_Source_Info {
    fs::file_time_type Modified;
    int Width=0, Height=0;
    std::vector<unsigned char> Alpha;
};
std::map<std::string,Sprite_Source_Info> Sprite_Source_Cache;
extern "C" std::string Sprite_Info(std::string File,int FW,int FH,int Frame,int Span,std::string Field)
{
    const fs::path Path=fs::path(Graphics_Path)/"Sprites"/File;
    std::error_code Error;
    if(!fs::is_regular_file(Path,Error)) return Field=="Opaque" ? "-1" : "";
    if(Field=="Folder") {
        auto Parent=fs::path(File).parent_path().lexically_normal().generic_string();
        return Parent.empty() ? "Sprites" : "Sprites/"+Parent;
    }
    if(Field!="Opaque" && Field!="Empty" && Field!="Width" && Field!="Height") return "-1";
    if(!Ensure_SDL()) return "-1";
    const auto Modified=fs::last_write_time(Path,Error);
    if(Error) return "-1";
    const std::string Key=Path.lexically_normal().string();
    auto Found=Sprite_Source_Cache.find(Key);
    if(Found==Sprite_Source_Cache.end() || Found->second.Modified!=Modified) {
        SDL_Surface *Loaded=IMG_Load(Key.c_str());
        if(!Loaded) return "-1";
        SDL_Surface *RGBA=SDL_ConvertSurfaceFormat(Loaded,SDL_PIXELFORMAT_RGBA32,0);
        SDL_FreeSurface(Loaded);
        if(!RGBA) return "-1";
        Sprite_Source_Info Info; Info.Modified=Modified; Info.Width=RGBA->w; Info.Height=RGBA->h;
        Info.Alpha.resize(size_t(Info.Width)*Info.Height);
        for(int Y=0;Y<Info.Height;++Y) for(int X=0;X<Info.Width;++X)
            Info.Alpha[size_t(Y)*Info.Width+X]=static_cast<unsigned char*>(RGBA->pixels)[Y*RGBA->pitch+X*4+3];
        SDL_FreeSurface(RGBA);
        Found=Sprite_Source_Cache.insert_or_assign(Key,std::move(Info)).first;
    }
    const auto &Info=Found->second;
    if(Field=="Width") return std::to_string(Info.Width);
    if(Field=="Height") return std::to_string(Info.Height);
    if(FW<=0 || FH<=0 || Frame<0 || Span<=0) return "-1";
    if(FW>Info.Width || FH>Info.Height) return "-1";
    const int Columns=Info.Width/FW, Row=Frame/Columns, Column=Frame%Columns;
    if(Row>=Info.Height/FH || Span>Columns-Column) return "-1";
    if(Field=="Empty") {
        for(int Y=Row*FH;Y<(Row+1)*FH;++Y)for(int X=Column*FW;X<(Column+Span)*FW;++X)
            if(Info.Alpha[size_t(Y)*Info.Width+X]!=0)return "0";
        return "1";
    }
    for(int Y=Row*FH;Y<(Row+1)*FH;++Y) for(int X=Column*FW;X<(Column+Span)*FW;++X)
        if(Info.Alpha[size_t(Y)*Info.Width+X]!=255) return "0";
    return "1";
}

extern "C" void GUI_Begin(std::string Name)
{
    GUI_Commands.clear();
    GUI_Commands.push_back({"Begin", Name, Name});
}

extern "C" void GUI_Begin_Fullscreen(std::string Name)
{
    GUI_Commands.clear();
    GUI_Commands.push_back({"Begin_Fullscreen", Name, Name});
}

extern "C" void GUI_Tile_Palette(std::string Name,std::string Entries,int Size,bool Sheet,std::string Left,std::string Right)
{
    GUI_Command C;C.Kind="Tile_Palette";C.Name=Name;C.Value_Text=Entries;
    C.Image_Size=std::clamp(Size,24,128);C.Value=Sheet?1:0;C.Text=Left;C.Extra_Text=Right;
    GUI_Commands.push_back(std::move(C));
}

extern "C" void GUI_Image(std::string Name, std::string File, int X, int Y, int W, int H, int Size)
{
    if(Size <= 0 || Size > 4096) return;
    GUI_Command Command; Command.Kind = "Image"; Command.Name = Name; Command.Value_Text = File;
    Command.Image_X = X; Command.Image_Y = Y; Command.Image_W = W; Command.Image_H = H; Command.Image_Size = Size;
    GUI_Commands.push_back(std::move(Command));
}

extern "C" double Milliseconds() { return static_cast<double>(SDL_GetTicks64()); }

extern "C" bool GUI_Image_Blend(std::string Name, std::string First, std::string Second, float Blend)
{
    if(!First.empty()&&!fs::path(First).is_absolute())First=(fs::path(Resources)/First).generic_string();
    if(!Second.empty()&&!fs::path(Second).is_absolute())Second=(fs::path(Resources)/Second).generic_string();
    bool Ready=true;
    for(const auto &File : {First,Second})
    {
        if(File.empty()) { Ready=false; continue; }
        const std::string Path=Normalize_Path(File), Key="Screen:"+Path;
        if(Textures.find(Key)==Textures.end())
        {
            Texture_State Sheet;Sheet.File=Path;
            Sheet.Texture=Load_GL_Texture_File(Path,&Sheet.Width,&Sheet.Height);
            if(Sheet.Texture) Textures.emplace(Key,std::move(Sheet));
            else Ready=false;
        }
    }
    GUI_Command Command;Command.Kind="Image_Blend";Command.Name=Name;
    Command.Value_Text=First;Command.Extra_Text=Second;Command.Float_Value=std::clamp(Blend,0.0f,1.0f);
    GUI_Commands.push_back(std::move(Command));
    return Ready;
}
extern "C" void GUI_Set_Selection_Value(std::string Name, int Value)
{
    GUI_Selection_Values[Name] = Value;
    GUI_Selection_Text_Values.erase(Name);
    GUI_Selection_Changed_Values[Name] = false;
}

extern "C" void GUI_End_Window()
{
    GUI_Commands.push_back({"End_Window"});
}

extern "C" void GUI_Text(std::string Name, std::string Text)
{
    GUI_Commands.push_back({"Text", Name, Text});
}

extern "C" void GUI_Label_Text(std::string Name, std::string Text)
{
    GUI_Commands.push_back({"Label_Text", Name, Text});
}

extern "C" void GUI_Bullet_Text(std::string Name, std::string Text)
{
    GUI_Commands.push_back({"Bullet_Text", Name, Text});
}

extern "C" void GUI_Separator()
{
    GUI_Commands.push_back({"Separator"});
}

extern "C" void GUI_Separator_Text(std::string Text)
{
    GUI_Commands.push_back({"Separator_Text", "", Text});
}

extern "C" void GUI_Set_Next_Window_Scroll(int Y)
{
    GUI_Command Command; Command.Kind="Next_Window_Scroll"; Command.Value=Y;
    GUI_Commands.push_back(std::move(Command));
}
extern "C" void GUI_Set_Slider_Int_Value(std::string Name,int Value) { GUI_Slider_Values[Name]=Value; }

extern "C" void GUI_Set_Next_Item_Width(int Width)
{
    GUI_Command Command; Command.Kind="Item_Width"; Command.Value=Width;
    GUI_Commands.push_back(std::move(Command));
}

extern "C" void GUI_Same_Line()
{
    GUI_Commands.push_back({"Same_Line"});
}

extern "C" void GUI_New_Line()
{
    GUI_Commands.push_back({"New_Line"});
}

extern "C" void GUI_Spacing()
{
    GUI_Commands.push_back({"Spacing"});
}

extern "C" void GUI_Indent(int Pixels)
{
    GUI_Command Command;
    Command.Kind = "Indent";
    Command.Value = Pixels;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Unindent(int Pixels)
{
    GUI_Command Command;
    Command.Kind = "Unindent";
    Command.Value = Pixels;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Group_Begin(std::string Name)
{
    GUI_Commands.push_back({"Group_Begin", Name, Name});
}

extern "C" void GUI_Group_End()
{
    GUI_Commands.push_back({"Group_End"});
}

extern "C" void GUI_Button(std::string Name, std::string Text)
{
    GUI_Commands.push_back({"Button", Name, Text});
}

extern "C" void GUI_New_Game_Project_Button(std::string Name, std::string Text, std::string Name_Input, std::string Picker)
{
    GUI_Command Command;
    Command.Kind = "New_Game_Project_Button";
    Command.Name = Name;
    Command.Text = Text;
    Command.Value_Text = Name_Input;
    Command.Extra_Text = Picker;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_New_Level_Project_Button(std::string Name, std::string Text, std::string Game_Input, std::string Level_Input, std::string Picker)
{
    GUI_Command Command;
    Command.Kind = "New_Level_Project_Button";
    Command.Name = Name;
    Command.Text = Text;
    Command.Value_Text = Game_Input;
    Command.Extra_Text = Level_Input;
    Command.Tooltip_Text = Picker;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Small_Button(std::string Name, std::string Text)
{
    GUI_Commands.push_back({"Small_Button", Name, Text});
}

extern "C" void Set_GUI_Button_Function(std::string Name, std::string Function)
{
    GUI_Button_Functions[Name] = Function;
}

extern "C" void GUI_Slider_Int(std::string Name, std::string Text, int Value, int Min, int Max)
{
    if(GUI_Slider_Values.find(Name) == GUI_Slider_Values.end())
    {
        GUI_Slider_Values[Name] = Value;
    }
    GUI_Command Command;
    Command.Kind = "Slider_Int";
    Command.Name = Name;
    Command.Text = Text;
    Command.Min = Min;
    Command.Max = Max;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Slider_Float(std::string Name, std::string Text, float Value, float Min, float Max)
{
    if(GUI_Float_Values.find(Name) == GUI_Float_Values.end())
    {
        GUI_Float_Values[Name] = std::clamp(Value, Min, Max);
    }

    GUI_Command Command;
    Command.Kind = "Slider_Float";
    Command.Name = Name;
    Command.Text = Text;
    Command.Float_Min = Min;
    Command.Float_Max = Max;
    GUI_Commands.push_back(Command);
}

extern "C" float GUI_Float_Value(std::string Name)
{
    return GUI_Float_Values[Name];
}

extern "C" bool GUI_Float_Changed(std::string Name)
{
    bool Changed = GUI_Float_Changed_Values[Name];
    GUI_Float_Changed_Values[Name] = false;
    return Changed;
}

extern "C" void GUI_Drag_Int(std::string Name, std::string Text, int Value, int Min, int Max, int Speed)
{
    if(GUI_Int_Values.find(Name) == GUI_Int_Values.end())
    {
        GUI_Int_Values[Name] = std::clamp(Value, Min, Max);
    }

    GUI_Command Command;
    Command.Kind = "Drag_Int";
    Command.Name = Name;
    Command.Text = Text;
    Command.Value = Speed;
    Command.Min = Min;
    Command.Max = Max;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Drag_Float(std::string Name, std::string Text, float Value, float Min, float Max, float Speed)
{
    if(GUI_Float_Values.find(Name) == GUI_Float_Values.end())
    {
        GUI_Float_Values[Name] = std::clamp(Value, Min, Max);
    }

    GUI_Command Command;
    Command.Kind = "Drag_Float";
    Command.Name = Name;
    Command.Text = Text;
    Command.Float_Min = Min;
    Command.Float_Max = Max;
    Command.Float_Step = Speed;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Input_Text(std::string Name, std::string Text, std::string Value)
{
    if(GUI_Text_Values.find(Name) == GUI_Text_Values.end())
    {
        GUI_Text_Values[Name] = Value;
    }
    GUI_Commands.push_back({"Input_Text", Name, Text});
}

extern "C" void GUI_Input_Text_Multiline(std::string Name, std::string Text, std::string Value, int Width, int Height)
{
    if(GUI_Text_Values.find(Name) == GUI_Text_Values.end())
    {
        GUI_Text_Values[Name] = Value;
    }

    GUI_Command Command;
    Command.Kind = "Input_Text_Multiline";
    Command.Name = Name;
    Command.Text = Text;
    Command.Min = Width;
    Command.Max = Height;
    GUI_Commands.push_back(Command);
}

extern "C" bool GUI_Text_Editor_Style(std::string Name,std::string File,int Size,int R,int G,int B)
{
    if(!ImGui_Ready || Size<8 || Size>72 || R<0 || R>255 || G<0 || G>255 || B<0 || B>255) return false;
    if(!File.empty())
    {
        if(!fs::path(File).is_absolute() && !fs::exists(File)) File=Font_Path+File;
        TTF_Font *Check=TTF_Ready?TTF_OpenFont(File.c_str(),Size):nullptr;
        if(!Check) return false;
        TTF_CloseFont(Check);
    }
    auto &Style=Editor_Text_Styles[Name];
    if(!Style.Font || Style.File!=File || Style.Size!=Size) Editor_Fonts_Dirty=true;
    Style.File=File;Style.Size=Size;Style.R=R;Style.G=G;Style.B=B;
    return true;
}

extern "C" void GUI_Text_Editor(std::string Name,std::string Text,std::string Value)
{
    if(GUI_Text_Values.find(Name)==GUI_Text_Values.end()) GUI_Text_Values[Name]=Value;
    GUI_Command Command;Command.Kind="Input_Text_Multiline";Command.Name=Name;
    Command.Text="##"+Text;Command.Min=-1;Command.Max=-1;Command.Value=1;
    GUI_Commands.push_back(std::move(Command));
}

extern "C" void GUI_Set_Text_Value(std::string Name, std::string Value)
{
    GUI_Text_Values[Name] = Value;
    GUI_Text_Changed_Values[Name] = true;
}

extern "C" std::string GUI_Text_Value(std::string Name)
{
    return GUI_Text_Values[Name];
}

extern "C" bool GUI_Text_Changed(std::string Name)
{
    bool Changed = GUI_Text_Changed_Values[Name];
    GUI_Text_Changed_Values[Name] = false;
    return Changed;
}

extern "C" void GUI_Input_Int(std::string Name, std::string Text, int Value)
{
    if(GUI_Int_Values.find(Name) == GUI_Int_Values.end())
    {
        GUI_Int_Values[Name] = Value;
    }
    GUI_Commands.push_back({"Input_Int", Name, Text});
}

extern "C" void GUI_Input_Float(std::string Name, std::string Text, float Value)
{
    if(GUI_Float_Values.find(Name) == GUI_Float_Values.end())
    {
        GUI_Float_Values[Name] = Value;
    }
    GUI_Commands.push_back({"Input_Float", Name, Text});
}

extern "C" int GUI_Int_Value(std::string Name)
{
    return GUI_Int_Values[Name];
}

extern "C" bool GUI_Int_Changed(std::string Name)
{
    bool Changed = GUI_Int_Changed_Values[Name];
    GUI_Int_Changed_Values[Name] = false;
    return Changed;
}

extern "C" void Set_GUI_Slider_Int_Function(std::string Name, std::string Function)
{
    GUI_Slider_Functions[Name] = Function;
}

extern "C" void GUI_Checkbox(std::string Name, std::string Text, int Value)
{
    GUI_Checkbox_Values[Name] = Value != 0;
    GUI_Commands.push_back({"Checkbox", Name, Text});
}

extern "C" int GUI_Checkbox_Value(std::string Name)
{
    return GUI_Checkbox_Values[Name] ? 1 : 0;
}

extern "C" bool GUI_Checkbox_Changed(std::string Name)
{
    bool Changed = GUI_Checkbox_Changed_Values[Name];
    GUI_Checkbox_Changed_Values[Name] = false;
    return Changed;
}

extern "C" void Set_GUI_Checkbox_Function(std::string Name, std::string Function)
{
    GUI_Checkbox_Functions[Name] = Function;
}

extern "C" void GUI_Radio_Button(std::string Name, std::string Text, int Option)
{
    GUI_Command Command;
    Command.Kind = "Radio_Button";
    Command.Name = Name;
    Command.Text = Text;
    Command.Value = Option;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Combo(std::string Name, std::string Text, std::string Items, int Value)
{
    if(GUI_Selection_Values.find(Name) == GUI_Selection_Values.end())
    {
        GUI_Selection_Values[Name] = Value;
    }
    GUI_Command Command;
    Command.Kind = "Combo";
    Command.Name = Name;
    Command.Text = Text;
    Command.Value_Text = Items;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_List_Box(std::string Name, std::string Text, std::string Items, int Value)
{
    if(GUI_Selection_Values.find(Name) == GUI_Selection_Values.end())
    {
        GUI_Selection_Values[Name] = Value;
    }
    GUI_Command Command;
    Command.Kind = "List_Box";
    Command.Name = Name;
    Command.Text = Text;
    Command.Value_Text = Items;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_File_Picker(std::string Name, std::string Text, std::string Root, std::string Start)
{
    GUI_File_Picker_State &State = GUI_File_Pickers[Name];
    Ensure_File_Picker_State(State, Root, Start);

    GUI_Command Command;
    Command.Kind = "File_Picker";
    Command.Name = Name;
    Command.Text = Text;
    Command.Value_Text = Root;
    Command.Extra_Text = Start;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_File_Picker_Select(std::string Name, std::string Path)
{
    Select_File_Picker_Path(Name, Path);
}

extern "C" void GUI_File_Picker_Set_Start(std::string Name, std::string Start)
{
    GUI_File_Picker_State &State = GUI_File_Pickers[Name];
    std::string Root = State.Initialized ? State.Root : "Resources";
    Ensure_File_Picker_State(State, Root, Start);
}

extern "C" void GUI_Music_Picker_Recursive(std::string Name, bool Enabled)
{
    GUI_Music_Pickers[Name].Recursive = Enabled;
}

extern "C" bool GUI_Playlist_Save(std::string Name)
{
    const auto Found = GUI_Playlists.find(Name);
    return Found != GUI_Playlists.end() && Save_Playlist_File(Found->second.File_Path, Found->second.Items);
}

extern "C" void GUI_Music_Picker(std::string Name, std::string Text, std::string Root, std::string Start)
{
    GUI_Music_Picker_State &State = GUI_Music_Pickers[Name];
    Ensure_File_Picker_State(State.Picker, Root, Start);

    GUI_Command Command;
    Command.Kind = "Music_Picker";
    Command.Name = Name;
    Command.Text = Text;
    Command.Value_Text = Root;
    Command.Extra_Text = Start;
    GUI_Commands.push_back(Command);
}

extern "C" std::string GUI_Music_Picker_Selected_Title(std::string Name)
{
    return GUI_Music_Pickers[Name].Selected_Title;
}

extern "C" std::string GUI_Music_Picker_Selected_Path(std::string Name)
{
    return GUI_Music_Pickers[Name].Picker.Selected_Path;
}

extern "C" bool GUI_Music_Picker_Changed(std::string Name)
{
    bool Changed = GUI_Music_Pickers[Name].Picker.Changed;
    GUI_Music_Pickers[Name].Picker.Changed = false;
    return Changed;
}

extern "C" void GUI_Playlist(std::string Name, std::string Text, std::string File_Path)
{
    GUI_Playlist_State &State = GUI_Playlists[Name];
    std::string Normalized_File = Normalize_GUI_Path(File_Path);
    if(State.File_Path != Normalized_File)
    {
        State.File_Path = Normalized_File;
        State.Loaded = false;
        State.Changed = true;
    }

    GUI_Command Command;
    Command.Kind = "Playlist";
    Command.Name = Name;
    Command.Text = Text;
    Command.Extra_Text = File_Path;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Playlist_Load(std::string Name, std::string File_Path)
{
    GUI_Playlist_State &State = GUI_Playlists[Name];
    State.File_Path = Normalize_GUI_Path(File_Path);
    State.Loaded = false;
    Load_Playlist_File(State.File_Path, State.Items);
    State.Loaded = true;
    State.Changed = true;
}

extern "C" void GUI_Playlist_Add(std::string Name, std::string Title, std::string File_Path)
{
    GUI_Playlist_State &State = GUI_Playlists[Name];
    std::string Normalized_File = Normalize_GUI_Path(File_Path);
    if(Normalized_File.empty()) return;

    std::string Item_Title = Trim_Text(Title);
    if(Item_Title.empty())
    {
        Item_Title = Song_Name_From_File(Normalized_File);
    }

    State.Items.push_back({Item_Title, Normalized_File});
    State.Loaded = true;
    State.Changed = true;
    if(!State.File_Path.empty())
    {
        Save_Playlist_File(State.File_Path, State.Items);
    }
}

extern "C" void GUI_Playlist_Clear(std::string Name)
{
    GUI_Playlist_State &State = GUI_Playlists[Name];
    State.Items.clear();
    State.Loaded = true;
    State.Changed = true;
    if(!State.File_Path.empty())
    {
        Save_Playlist_File(State.File_Path, State.Items);
    }
}

extern "C" int GUI_Playlist_Item_Count(std::string Name)
{
    return static_cast<int>(GUI_Playlists[Name].Items.size());
}

extern "C" bool GUI_Playlist_Changed(std::string Name)
{
    bool Changed = GUI_Playlists[Name].Changed;
    GUI_Playlists[Name].Changed = false;
    return Changed;
}

extern "C" void GUI_Selectable(std::string Name, std::string Text, int Selected)
{
    if(GUI_Checkbox_Values.find(Name) == GUI_Checkbox_Values.end())
    {
        GUI_Checkbox_Values[Name] = Selected != 0;
    }
    GUI_Commands.push_back({"Selectable", Name, Text});
}

extern "C" int GUI_Selection_Value(std::string Name)
{
    return GUI_Selection_Values[Name];
}

extern "C" std::string GUI_Selection_Text(std::string Name)
{
    return GUI_Selection_Text_Values[Name];
}

extern "C" bool GUI_Selection_Changed(std::string Name)
{
    bool Changed = GUI_Selection_Changed_Values[Name];
    GUI_Selection_Changed_Values[Name] = false;
    return Changed;
}

extern "C" std::string GUI_File_Picker_Current(std::string Name)
{
    return GUI_File_Pickers[Name].Current;
}

extern "C" std::string GUI_File_Picker_Selected(std::string Name)
{
    return GUI_File_Pickers[Name].Selected;
}

extern "C" std::string GUI_File_Picker_Selected_Path(std::string Name)
{
    return GUI_File_Pickers[Name].Selected_Path;
}

extern "C" std::string GUI_File_Picker_Selected_Relative(std::string Name)
{
    return GUI_File_Pickers[Name].Selected_Relative;
}

extern "C" bool GUI_File_Picker_Selected_Is_Directory(std::string Name)
{
    return GUI_File_Pickers[Name].Selected_Is_Directory;
}

extern "C" bool GUI_File_Picker_Changed(std::string Name)
{
    bool Changed = GUI_File_Pickers[Name].Changed;
    GUI_File_Pickers[Name].Changed = false;
    return Changed;
}

extern "C" void GUI_Progress_Bar(std::string Name, float Fraction, std::string Text)
{
    GUI_Command Command;
    Command.Kind = "Progress_Bar";
    Command.Name = Name;
    Command.Text = Text;
    Command.Float_Value = Fraction;
    GUI_Commands.push_back(Command);
}

extern "C" void GUI_Tooltip(std::string Text)
{
    GUI_Commands.push_back({"Tooltip", "", Text});
}

extern "C" void GUI_Tree_Node(std::string Name)
{
    GUI_Commands.push_back({"Tree_Node", Name, Name});
}

extern "C" void GUI_Tree_End()
{
    GUI_Commands.push_back({"Tree_End"});
}

extern "C" void GUI_Tab_Bar_Begin(std::string Name)
{
    GUI_Commands.push_back({"Tab_Bar_Begin", Name, Name});
}

extern "C" void GUI_Tab_Bar_End()
{
    GUI_Commands.push_back({"Tab_Bar_End"});
}

extern "C" void GUI_Tab_Item_Begin(std::string Name)
{
    GUI_Commands.push_back({"Tab_Item_Begin", Name, Name});
}

extern "C" void GUI_Tab_Item_End()
{
    GUI_Commands.push_back({"Tab_Item_End"});
}

extern "C" void GUI_Menu_Bar_Begin()
{
    GUI_Commands.push_back({"Menu_Bar_Begin"});
}

extern "C" void GUI_Menu_Bar_End()
{
    GUI_Commands.push_back({"Menu_Bar_End"});
}

extern "C" void GUI_Menu_Begin(std::string Name)
{
    GUI_Commands.push_back({"Menu_Begin", Name, Name});
}

extern "C" void GUI_Menu_End()
{
    GUI_Commands.push_back({"Menu_End"});
}

extern "C" void GUI_Menu_Item(std::string Name, std::string Text)
{
    GUI_Commands.push_back({"Menu_Item", Name, Text});
}

extern "C" void Set_GUI_Function(std::string Name, std::string Function)
{
    GUI_Functions[Name] = Function;
}

extern "C" void Set_GUI_Visible(bool Visible)
{
    GUI_Visible = Visible;
}

extern "C" void Set_GUI_Docking(bool Enable)
{
    GUI_Docking_Enabled = Enable;
}

extern "C" void Toggle_GUI()
{
    GUI_Visible = !GUI_Visible;
}

extern "C" int GUI_Slider_Int_Value(std::string Name)
{
    return GUI_Slider_Values[Name];
}

extern "C" bool GUI_Slider_Int_Changed(std::string Name)
{
    bool Changed = GUI_Slider_Changed[Name];
    GUI_Slider_Changed[Name] = false;
    return Changed;
}

extern "C" bool GUI_Button_Clicked(std::string Name)
{
    bool Clicked = GUI_Clicked[Name];
    GUI_Clicked[Name] = false;
    return Clicked;
}

extern "C" void GUI_End()
{
}

extern "C" void Set_Function_Runner(void (*Run_Function)(std::string), void (*Run_Analog_Function)(std::string, int))
{
    Run_Function_Callback = Run_Function;
    Run_Analog_Function_Callback = Run_Analog_Function;
}

extern "C" void Debug(bool Enable)
{
    DEBUG = Enable;
}

extern "C" void Render()
{
    static std::uint64_t Cycle = 0;
    ++Cycle;
    const double Animation_Time = std::chrono::duration<double>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    for(auto &Item : Windows)
    {
        Window_State &State = Item.second;
        SDL_GL_MakeCurrent(State.Window, State.GL_Context);
        int Current_W = 0;
        int Current_H = 0;
        SDL_GL_GetDrawableSize(State.Window, &Current_W, &Current_H);
        if(Current_W <= 0 || Current_H <= 0)
        {
            SDL_GetWindowSize(State.Window, &Current_W, &Current_H);
        }
        if(Current_W > 0 && Current_H > 0)
        {
            State.Width = Current_W;
            State.Height = Current_H;
            if(!State.Custom_Viewport)
            {
                State.View_X = 0;
                State.View_Y = 0;
                State.View_W = Current_W;
                State.View_H = Current_H;
            }
        }

        const int Editor_Window_W=State.Width, Editor_Window_H=State.Height;
        const int Editor_View_X=State.View_X, Editor_View_Y=State.View_Y, Editor_View_W=State.View_W, Editor_View_H=State.View_H;
        if(GUI_Editor_Mode) {
            Ensure_Editor_Target(State);
            State.Width=1400; State.Height=800;
            State.View_X=0; State.View_Y=0; State.View_W=1400; State.View_H=800;
        }
#ifdef __ANDROID__
        Mobile_Begin_Target(State);
#endif
        glClearColor(State.Clear_Color.r / 255.0f, State.Clear_Color.g / 255.0f, State.Clear_Color.b / 255.0f, State.Clear_Color.a / 255.0f);
#ifdef __ANDROID__
        glClearDepthf(1.0f);
#else
        glClearDepth(1.0);
#endif
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDisable(GL_CULL_FACE);
        
        
        

        Set_Viewport_Projection(State);
        Set_Model_View(State);

        
        
        
        
        if(!GUI_Editor_Mode) Begin_ImGui_Frame(State);

        // Keep the previous name order for ties; explicit layers draw bottom to top.
        std::vector<Asset_State*> Ordered_Assets;
        Ordered_Assets.reserve(Assets.size());
        std::set<std::string> attached;for(const auto &item:Assets)for(const auto &attachment:item.second.Attachments)attached.insert(attachment.Asset);
        for(auto &Item : Assets) if(!attached.count(Item.first))Ordered_Assets.push_back(&Item.second);
        std::stable_sort(Ordered_Assets.begin(), Ordered_Assets.end(),
            [](const Asset_State *A, const Asset_State *B) { return A->Draw_Order < B->Draw_Order; });
        for(auto *Asset_Pointer : Ordered_Assets)
        {
            Asset_State &Asset = *Asset_Pointer;
            const Bananas::Animation_Frame *Frame = nullptr;
            if(Asset.Animation_Player) {
                if(!Asset.Pasted) continue;
                Asset.Animation_Player->Set_Render_Context(Animation_Time, Target_FPS, Cycle);
                Frame = Asset.Paste();
            }
            auto Texture_It = Textures.find(Frame ? Frame->Graphic : Asset.Texture);
            if(!Asset.Actor && Asset.Mesh.empty() && Texture_It != Textures.end() && Texture_It->second.Texture != 0)
            {
                auto Shader=Shaders.find(Asset.Shader);
                Renderer().Shader_File(Shader==Shaders.end()?"":Shader->second);
                Set_2D_Projection(State);
                Renderer().Lighting(false);
                glEnable(GL_BLEND);
                glDisable(GL_DEPTH_TEST);
                Renderer().Texturing(true);
                glBindTexture(GL_TEXTURE_2D, Texture_It->second.Texture);
                Renderer().Color(1.0f, 1.0f, 1.0f, 1.0f);
                float Width = Asset.Pixel_Rect ? float(Asset.Pixel_Width) : (Frame ? Frame->Width : Texture_It->second.Width) * Asset.Scale_X;
                float Height = Asset.Pixel_Rect ? float(Asset.Pixel_Height) : (Frame ? Frame->Height : Texture_It->second.Height) * Asset.Scale_Y;
                float X = Asset.X;
                float Y = Asset.Y;
                Renderer().Push();
                Renderer().Translate(X + Width * 0.5f, Y + Height * 0.5f, 0.0f);
                Renderer().Rotate(Asset.Roll, 0.0f, 0.0f, 1.0f);
                const float TW = static_cast<float>(Texture_It->second.Width);
                const float TH = static_cast<float>(Texture_It->second.Height);
                const float U0 = Frame ? Frame->X / TW : 0.0f;
                const float V0 = Frame ? Frame->Y / TH : 0.0f;
                const float U1 = Frame ? (Frame->X + Frame->Width) / TW : 1.0f;
                const float V1 = Frame ? (Frame->Y + Frame->Height) / TH : 1.0f;
                Renderer().Begin(Modern_OpenGL::Primitive::Quads);
                    Renderer().UV(U0, V0); Renderer().Vertex(-Width * 0.5f, -Height * 0.5f);
                    Renderer().UV(U1, V0); Renderer().Vertex(Width * 0.5f, -Height * 0.5f);
                    Renderer().UV(U1, V1); Renderer().Vertex(Width * 0.5f, Height * 0.5f);
                    Renderer().UV(U0, V1); Renderer().Vertex(-Width * 0.5f, Height * 0.5f);
                Renderer().End();
                Renderer().Pop();
                glEnable(GL_DEPTH_TEST);
                Set_Viewport_Projection(State);
                Set_Model_View(State);
            }
#ifdef __ANDROID__
            if(Android_Actor_Culled(State,Asset))continue;
#endif
            Draw_Mesh_Asset(State, Asset,true);
        }

#ifdef __ANDROID__
        Mobile_End_Target(State);
#endif
        Set_2D_Projection(State);
        glDisable(GL_DEPTH_TEST);
        Renderer().Lighting(false);
        Renderer().Texturing(false);

        Renderer().Shader_File("");
        glEnable(GL_BLEND);
        for(const auto &Rect_Item : Rect_Commands)
        {
            const Rect_Command &Command = Rect_Item.second;
            Renderer().Color(Command.Color.r / 255.0f, Command.Color.g / 255.0f, Command.Color.b / 255.0f, Command.Color.a / 255.0f);
            Renderer().Begin(Modern_OpenGL::Primitive::Quads);
                Renderer().Vertex(Command.X, Command.Y);
                Renderer().Vertex(Command.X + Command.W, Command.Y);
                Renderer().Vertex(Command.X + Command.W, Command.Y + Command.H);
                Renderer().Vertex(Command.X, Command.Y + Command.H);
            Renderer().End();
        }

        for(const Text_Command &Command : Text_Commands)
        {
            Draw_Text_Command(State, Command);
        }

        if(GUI_Editor_Mode) {
            Editor_Bind_FBO(GL_FRAMEBUFFER,0);
            State.Width=Editor_Window_W; State.Height=Editor_Window_H;
            State.View_X=Editor_View_X; State.View_Y=Editor_View_Y; State.View_W=Editor_View_W; State.View_H=Editor_View_H;
            glViewport(0,0,State.Width,State.Height);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            Begin_ImGui_Frame(State);
        }
        if(GUI_Visible && GUI_Input_Enabled())
        {
            Draw_GUI(State);
        }
        End_ImGui_Frame(State);
        SDL_GL_SwapWindow(State.Window);
    }

    Text_Commands.clear();
    Rect_Commands.clear();
}

extern "C" void Update()
{
    SDL_Event Event;
    std::vector<std::string> Windows_To_Delete;
    bool Close_All = false;

    while(SDL_PollEvent(&Event))
    {
        if(ImGui_Ready)
        {
            Apply_GUI_Input_Focus();
            if(GUI_Input_Enabled()) ImGui_ImplSDL2_ProcessEvent(&Event);
        }

        if(Event.type == SDL_QUIT)
        {
            Close_All = true;
        }
        else if(Event.type == SDL_KEYDOWN && !Event.key.repeat &&
                (Event.key.keysym.sym == SDLK_RETURN || Event.key.keysym.sym == SDLK_KP_ENTER) &&
                (Event.key.keysym.mod & KMOD_ALT))
        {
            // Handle the window shortcut independently of GUI/game input focus.
            for(auto &Item : Windows)
            {
                SDL_Window *Window = Item.second.Window;
                if(Window && SDL_GetWindowID(Window) == Event.key.windowID)
                {
                    Toggle_Fullscreen(Item.first);
                    break;
                }
            }
        }
        else if(Event.type == SDL_KEYDOWN && Event.key.keysym.sym == SDLK_ESCAPE &&
                std::string(SDL_GetHint("APPEAL_INPUT_FOCUS") ? SDL_GetHint("APPEAL_INPUT_FOCUS") : "Game") != "GUI")
        {
            Close_All = true;
        }
        else if(Event.type == SDL_WINDOWEVENT && Event.window.event == SDL_WINDOWEVENT_CLOSE)
        {
            Uint32 Window_ID = Event.window.windowID;
            for(auto &Item : Windows)
            {
                if(Item.second.Window != nullptr && SDL_GetWindowID(Item.second.Window) == Window_ID)
                {
                    Windows_To_Delete.push_back(Item.first);
                }
            }
        }
    }

    if(Close_All)
    {
        for(auto &Item : Windows)
        {
            Windows_To_Delete.push_back(Item.first);
        }
    }

    for(const std::string &Name : Windows_To_Delete)
    {
        Delete_Window(Name);
    }

    if(Target_FPS > 0)
    {
        SDL_Delay(1000 / Target_FPS);
    }
}

extern "C" void Wait_Until_Close(std::string Name)
{
    while(Window_Exists(Name))
    {
        Render();
        Update();
    }
}

extern "C" void GUI_Voxel_Viewport(std::string Name,std::string Cells,int Columns,int Rows,int Layers,int Slice,int Yaw,int Pitch,int Zoom)
{
    GUI_Command C;C.Kind="Voxel_Viewport";C.Name=Name;C.Value_Text=Cells;
    C.Min=std::clamp(Columns,1,256);C.Max=std::clamp(Rows,1,256);C.Value=std::clamp(Layers,1,256);
    C.Image_X=std::clamp(Slice,0,C.Value-1);C.Image_Y=Yaw;C.Image_W=std::clamp(Pitch,10,85);C.Image_H=std::clamp(Zoom,100,800);
    GUI_Commands.push_back(std::move(C));
}

extern "C" bool Capture_Frame(int *width,int *height,int *stride,const unsigned char **output) {
  static std::vector<unsigned char> pixels, row;
  if (!width || !height || !stride || !output || !SDL_GL_GetCurrentContext())
    return false;
  GLint viewport[4], pack = 4, buffer = 0;
  glGetIntegerv(GL_VIEWPORT, viewport);
  const int w = viewport[2], h = viewport[3];
  if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || int64_t(w) * h > 33554432)
    return false;
  pixels.resize(size_t(w) * h * 4);
  row.resize(size_t(w) * 4);
  glGetIntegerv(GL_PACK_ALIGNMENT, &pack);
  glGetIntegerv(GL_READ_BUFFER, &buffer);
  glPixelStorei(GL_PACK_ALIGNMENT, 1);
  GLint target = 0;
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &target);
  if (target == 0)
#ifdef __ANDROID__
    glReadBuffer(GL_BACK);
#else
    glReadBuffer(GL_FRONT);
#endif
  // Default framebuffer: last presented image. FBO: its selected color buffer.
  glReadPixels(viewport[0], viewport[1], w, h, GL_RGBA, GL_UNSIGNED_BYTE,
               pixels.data());
  glPixelStorei(GL_PACK_ALIGNMENT, pack);
  glReadBuffer(buffer);
  if(glGetError()!=GL_NO_ERROR)return false;
  for (int y = 0; y < h / 2; ++y) {
    auto a = pixels.data() + size_t(y) * w * 4;
    auto b = pixels.data() + size_t(h - 1 - y) * w * 4;
    std::copy(a, a + w * 4, row.data());
    std::copy(b, b + w * 4, a);
    std::copy(row.begin(), row.end(), b);
  }
  *width=w;*height=h;*stride=w*4;*output=pixels.data();
  return true;
}

static Bananas3D::Actor &Need_Actor(const std::string &name) {
  auto it = Assets.find(name);
  if (it == Assets.end() || !it->second.Actor)
    throw std::runtime_error("Unknown 3D actor: " + name);
  return *it->second.Actor;
}
extern "C" bool Load_Actor(std::string name, std::string file) {
  auto actor =
      std::make_shared<Bananas3D::Actor>(Normalize_Path(Mesh_Path + file));
  Asset_State asset;
  asset.File = file;
  asset.Actor = std::move(actor);
#ifdef __ANDROID__
  Android_Prepare_Actor_Bounds(asset);
#endif
  // Decode glTF base-color images with the existing SDL_image texture path.
  std::map<const cgltf_image*,std::string> imageKeys;
  for (size_t i = 0; i < asset.Actor->data->materials_count; ++i) {
    auto &material = asset.Actor->data->materials[i];
    auto texture = material.pbr_metallic_roughness.base_color_texture.texture;
    if (!texture || !texture->image)
      continue;
    auto image = texture->image;
    auto cached=imageKeys.find(image);
    if(cached!=imageKeys.end()){asset.Actor_Textures[int(i)]=cached->second;continue;}
    int textureW=0,textureH=0;
    GLuint id = 0;
    if (image->buffer_view) {
      auto bytes = cgltf_buffer_view_data(image->buffer_view);
      if (bytes && image->buffer_view->size <= size_t(INT_MAX)) {
        auto rw = SDL_RWFromConstMem(bytes, int(image->buffer_view->size));
        auto surface = rw ? IMG_Load_RW(rw, 1) : nullptr;
        if (surface) {
          id = Create_GL_Texture_From_Surface(surface,&textureW,&textureH);
          // Create_GL_Texture_From_Surface consumes the decoded surface.
        }
      }
    } else if (image->uri && std::string(image->uri).find("data:") != 0)
      id = Load_GL_Texture_File(
          (fs::path(Mesh_Path + file).parent_path() / image->uri).string(),&textureW,&textureH);
    if (id) {
      std::string key = "Actor." + name + "." + std::to_string(i);
      auto old = Textures.find(key);
      if (old != Textures.end())
        Destroy_Texture(old->second);
      Textures[key] = {"", id, textureW, textureH};
      imageKeys[image]=key;
      asset.Actor_Textures[int(i)] = key;
      asset.Actor_Owned_Textures.push_back(key);
    } else asset.Actor_Status += "Could not load base-color image for material " + std::to_string(i) + " in " + file + "\n";
  }
  // Existing actor stays usable if parsing failed above.
  auto old = Assets.find(name);
  if (old != Assets.end())
    for (auto &key : old->second.Actor_Owned_Textures)
      if (std::find(asset.Actor_Owned_Textures.begin(),
                    asset.Actor_Owned_Textures.end(),
                    key) == asset.Actor_Owned_Textures.end())
        Free_Texture(key);
  Assets[name] = std::move(asset);
  return true;
}
extern "C" bool Play_Actor_Clip(std::string name, std::string clip,
                                double blend) {
  Need_Actor(name).Play(clip, blend);
  return true;
}
extern "C" void Step_Actor(std::string name, double dt) {
  Need_Actor(name).Step(dt);
}
extern "C" void Seek_Actor(std::string name, double seconds) {
  if (!std::isfinite(seconds) || seconds < 0)
    throw std::runtime_error("Invalid actor seek");
  auto &a = Need_Actor(name);
  a.time = seconds;
  a.elapsed = a.fade;
  a.Evaluate();
}
extern "C" void Actor_Playback(std::string name, double speed, bool loop,
                               bool playing) {
  if (!std::isfinite(speed) || speed < 0)
    throw std::runtime_error("Invalid actor speed");
  auto &a = Need_Actor(name);
  a.speed = speed;
  a.loop = loop;
  a.playing = playing;
}
extern "C" std::string Actor_Info(std::string name, std::string field) {
  auto &a = Need_Actor(name);
  std::ostringstream out;
  if (field == "Clips")
    for (size_t i = 0; i < a.data->animations_count; ++i)
      out << a.ClipName(i) << "\n";
  else if (field == "Nodes")
    for (size_t i = 0; i < a.data->nodes_count; ++i)
      out << a.Name(a.data->nodes[i].name, i) << "\n";
  else if (field == "Time")
    out << a.time;
  else if (field == "Clip")
    out << (a.clip < 0 ? "" : a.ClipName(a.clip));
  else if (field == "Wardrobe")out<<a.wardrobe_selected;
  else if (field == "Wardrobe_Ready")out<<(a.wardrobe_ready?1:0);
  else if (field == "Wardrobe_Groups"){for(int g:a.wardrobe_groups)out<<g<<" ";}
  else if (field == "Wardrobe_Meshes"){int n=0;for(auto&p:a.primitives)if(p.wardrobe_group&&p.wardrobe_group==a.wardrobe_selected)++n;out<<n;}
  else if (field == "Wardrobe_Occluded_Triangles")out<<(a.wardrobe_ready?(a.wardrobe_original_indices.size()-a.primitives[a.wardrobe_underlayer].indices.size())/3:0);
  else if (field == "Diagnostics")
    out << Assets.at(name).Actor_Status;
  else if (field == "Model")
    out << Assets.at(name).File;
  else if (field == "Clip_Durations")
    for (size_t i = 0; i < a.data->animations_count; ++i)
      out << i << " " << std::quoted(a.ClipName(i)) << " " << a.Duration(i) << "\n";
  else if (field == "Materials")
    for (size_t i = 0; i < a.data->materials_count; ++i)
      out << i << " " << a.Name(a.data->materials[i].name, i) << "\n";
  return out.str();
}
extern "C" void Set_Actor_Morph(std::string name, std::string morph,
                                float weight) {
  auto &a = Need_Actor(name);
  if (!std::isfinite(weight) || weight < 0 || weight > 1)
    throw std::runtime_error("Morph weight must be 0..1");
  bool found = false;
  for (auto &p : a.primitives) {
    auto mesh = a.data->nodes[p.node].mesh;
    for (size_t i = 0; i < p.morphs.size(); ++i)
      if ((i < mesh->target_names_count ? a.Name(mesh->target_names[i], i)
                                        : std::to_string(i)) == morph)
        found = true;
  }
  if (!found)
    throw std::runtime_error("Unknown morph target");
  a.morph[morph] = weight;
}
extern "C" void Set_Actor_Proportion(std::string name, std::string node,
                                     float x, float y, float z) {
  auto &a = Need_Actor(name);
  for (float f : {x, y, z})
    if (!std::isfinite(f) || f < 0.1f || f > 4)
      throw std::runtime_error("Actor scale must be 0.1..4");
  a.proportions[a.Node(node)] = {x, y, z};
  a.Evaluate();
}
extern "C" void Actor_Material(std::string name, int slot, std::string texture,
                               float r, float g, float b) {
  auto &a = Need_Actor(name);
  if (slot < 0 || slot >= int(a.data->materials_count))
    throw std::runtime_error("Unknown actor material slot");
  for (float f : {r, g, b})
    if (!std::isfinite(f) || f < 0 || f > 1)
      throw std::runtime_error("Actor color must be 0..1");
  if (!texture.empty() && (!Textures.count(texture) || !Textures.at(texture).Texture))
    throw std::runtime_error("Load actor texture first");
  Assets[name].Actor_Textures[slot] = texture;
  Assets[name].Actor_Colors[slot] = {r, g, b, 1};
}
// A complete material set becomes visible together; a late invalid entry must
// not leave half a wardrobe applied. Textures remain caller-owned.
extern "C" bool Actor_Materials(std::string name, std::string description) {
  Need_Actor(name);
  auto &asset = Assets.at(name);
  auto textures = asset.Actor_Textures;
  auto colors = asset.Actor_Colors;
  try {
    std::istringstream input(description);
    std::string line;
    std::set<int> slots;
    while (std::getline(input, line)) {
      if (line.empty()) continue;
      std::istringstream row(line);
      int slot;
      std::string texture;
      float r,g,b;
      if (!(row >> slot >> std::quoted(texture) >> r >> g >> b))
        throw std::runtime_error("Invalid material set entry");
      row >> std::ws;
      if (!row.eof() || !slots.insert(slot).second)
        throw std::runtime_error("Duplicate slot or trailing material set data");
      Actor_Material(name,slot,texture,r,g,b);
    }
    if (slots.empty() || input.bad()) throw std::runtime_error("Empty/unreadable material set");
    asset.Actor_Status = "Material set applied.";
    return true;
  } catch (const std::exception &e) {
    asset.Actor_Textures.swap(textures);
    asset.Actor_Colors.swap(colors);
    asset.Actor_Status = e.what();
    return false;
  }
}
extern "C" bool Actor_Set_Wardrobe(std::string name,int group){return Need_Actor(name).Set_Wardrobe(group);}
extern "C" void Attach_Actor(std::string name, std::string child,
                             std::string node) {
  auto &a = Need_Actor(name);
  a.Node(node);
  auto it = Assets.find(child);
  if (child == name || it == Assets.end() || !it->second.Attachments.empty())
    throw std::runtime_error("Invalid attachment; nesting unsupported");
  for (auto &item : Assets)
    for (auto &attachment : item.second.Attachments)
      if (attachment.Asset == name || attachment.Asset == child)
        throw std::runtime_error("Asset already attached");
  Assets[name].Attachments.push_back({child, node});
}
static Bananas3D::Matrix Attachment_Rigid_Inverse(const Bananas3D::Matrix&m){
  using namespace Bananas3D;Matrix inv=Identity();
  for(int c=0;c<3;++c)for(int y=0;y<3;++y){float d=0;for(int z=0;z<3;++z)d+=m[c*4+z]*m[y*4+z];if(std::abs(d-(c==y?1.f:0.f))>.015f)throw std::runtime_error("Socket anchor must be rigid");inv[c*4+y]=m[y*4+c];}
  for(int y=0;y<3;++y)for(int c=0;c<3;++c)inv[12+y]-=inv[c*4+y]*m[12+c];
  return inv;
}
extern "C" bool Attach_Actor_At_Socket(std::string parent,std::string child,std::string bone,std::string anchor,float x,float y,float z,float qx,float qy,float qz,float qw){
  try{
    for(float v:{x,y,z,qx,qy,qz,qw})if(!std::isfinite(v))return false;
    auto&c=Need_Actor(child);auto inv=Attachment_Rigid_Inverse(c.world[c.Node(anchor)]);
    float q[4]={qx,qy,qz,qw};Bananas3D::Normalize(q);
    cgltf_node n{};n.has_rotation=1;n.has_translation=1;n.has_scale=1;n.scale[0]=n.scale[1]=n.scale[2]=1;
    std::copy_n(q,4,n.rotation);n.translation[0]=x;n.translation[1]=y;n.translation[2]=z;Bananas3D::Matrix local;cgltf_node_transform_local(&n,local.data());
    auto placement=Bananas3D::Multiply(local,inv);
    Attach_Actor(parent,child,bone);Assets.at(parent).Attachments.back().Local=placement;return true;
  }catch(...){return false;}
}
extern "C" void Detach_Actor(std::string name, std::string child) {
  Need_Actor(name);
  auto &v = Assets[name].Attachments;
  v.erase(std::remove_if(v.begin(), v.end(),
                         [&](auto &a) { return a.Asset == child; }),
          v.end());
}
extern "C" void GUI_Actor_Editor(std::string name) {
  Need_Actor(name);
  GUI_Command command;
  command.Kind = "Actor_Editor";
  command.Name = name;
  GUI_Commands.push_back(std::move(command));
}
extern "C" void Save_Actor_Profile(std::string name, std::string file);
extern "C" void Load_Actor_Profile(std::string name, std::string file);
void Draw_Actor_Editor(std::string name) {
  // Keep the old player alive while a model/profile replacement is queued.
  auto player = Assets.at(name).Actor;
  auto &a = *player;
  ImGui::PushID(name.c_str());
  ImGui::Text("Actor: %s", name.c_str());
  auto &asset = Assets.at(name);
  ImGui::TextWrapped("%s", asset.Actor_Status.c_str());
  if (ImGui::BeginCombo("Model", asset.File.c_str())) {
    std::string chosen;
    try {
      std::vector<std::string> models;
      for (const auto &entry : fs::recursive_directory_iterator(fs::u8path(Mesh_Path))) {
        const auto extension = entry.path().extension().string();
        if (entry.is_regular_file() && (extension == ".glb" || extension == ".gltf"))
          models.push_back(fs::relative(entry.path(),fs::u8path(Mesh_Path)).generic_string());
      }
      std::sort(models.begin(), models.end());
      for (const auto &model : models)
        if (ImGui::Selectable(model.c_str(), model == asset.File)) chosen = model;
    } catch (const std::exception &e) { asset.Actor_Status = e.what(); }
    ImGui::EndCombo();
    if (!chosen.empty()) {
      auto previous = asset;
      try {
        Load_Actor(name, chosen);
        auto &replacement = Assets.at(name);
        replacement.X=previous.X; replacement.Y=previous.Y; replacement.Z=previous.Z;
        replacement.Scale_X=previous.Scale_X; replacement.Scale_Y=previous.Scale_Y; replacement.Scale_Z=previous.Scale_Z;
        replacement.Yaw=previous.Yaw; replacement.Pitch=previous.Pitch; replacement.Roll=previous.Roll;
        replacement.Actor_Profile_Path=previous.Actor_Profile_Path;
        replacement.Actor_Status="Loaded " + chosen + "\n" + replacement.Actor_Status;
      } catch (const std::exception &e) { Assets.at(name).Actor_Status=e.what(); }
      ImGui::PopID(); return;
    }
  }
  if (!asset.Actor_Profile_Path[0]) {
    auto path = name + ".profile";
    std::copy_n(path.c_str(), std::min(path.size(), asset.Actor_Profile_Path.size()-1), asset.Actor_Profile_Path.data());
  }
  ImGui::InputText("Profile path", asset.Actor_Profile_Path.data(), asset.Actor_Profile_Path.size());
  const bool save = ImGui::Button("Save profile"); ImGui::SameLine();
  const bool load = ImGui::Button("Load profile");
  if (save || load) {
    const std::string path = asset.Actor_Profile_Path.data();
    try {
      if (save) Save_Actor_Profile(name,path); else Load_Actor_Profile(name,path);
      Assets.at(name).Actor_Status=(save ? "Saved " : "Loaded ") + fs::absolute(fs::u8path(path)).string();
    } catch (const std::exception &e) { Assets.at(name).Actor_Status=e.what(); }
    ImGui::PopID(); return;
  }
  for (size_t i = 0; i < a.data->animations_count; ++i) {
    auto clip = a.ClipName(i);
    if (ImGui::Button(clip.c_str()))
      a.Play(clip, 0.25);
  }
  ImGui::Checkbox("Playing", &a.playing);
  ImGui::Checkbox("Loop", &a.loop);
  float speed = float(a.speed);
  if (ImGui::SliderFloat("Speed", &speed, 0, 3))
    a.speed = speed;
  if (a.clip >= 0) {
    float time = float(a.time), duration = float(a.Duration(a.clip));
    if (ImGui::SliderFloat("Time", &time, 0, duration)) {
      a.time = time;
      a.elapsed = a.fade;
      a.Evaluate();
    }
  }
  std::set<std::string> shown;
  for (auto &p : a.primitives) {
    auto mesh = a.data->nodes[p.node].mesh;
    for (size_t i = 0; i < p.morphs.size(); ++i) {
      auto morph = i < mesh->target_names_count
                       ? a.Name(mesh->target_names[i], i)
                       : std::to_string(i);
      if (!shown.insert(morph).second)
        continue;
      float value = a.morph.count(morph) ? a.morph[morph] : 0;
      if (ImGui::SliderFloat(morph.c_str(), &value, 0, 1))
        a.morph[morph] = value;
    }
  }
  if (ImGui::TreeNode("Bone proportions")) {
    for (size_t i = 0; i < a.pose.size(); ++i) {
      auto node = a.Name(a.data->nodes[i].name, i);
      auto it = a.proportions.find(i);
      auto scale = it == a.proportions.end() ? std::array<float, 3>{1, 1, 1}
                                             : it->second;
      if (ImGui::SliderFloat3(node.c_str(), scale.data(), 0.5f, 1.5f)) {
        a.proportions[i] = scale;
        a.Evaluate();
      }
    }
    ImGui::TreePop();
  }
  if (ImGui::TreeNode("Materials")) {
    for (size_t i = 0; i < a.data->materials_count; ++i) {
      ImGui::PushID(int(i));
      auto &asset = Assets[name];
      auto it = asset.Actor_Colors.find(int(i));
      std::array<float, 4> color;
      std::copy_n(a.data->materials[i].pbr_metallic_roughness.base_color_factor, 4, color.data());
      if (it != asset.Actor_Colors.end())
        color = it->second;
      if (ImGui::ColorEdit3(a.Name(a.data->materials[i].name, i).c_str(),
                            color.data()))
        asset.Actor_Colors[int(i)] = color;
      auto selected = asset.Actor_Textures[int(i)];
      if (ImGui::BeginCombo("Texture", selected.c_str())) {
        if (ImGui::Selectable("Default", selected.empty()))
          asset.Actor_Textures[int(i)] = "";
        for (auto &texture : Textures)
          if (ImGui::Selectable(texture.first.c_str(),
                                selected == texture.first))
            asset.Actor_Textures[int(i)] = texture.first;
        ImGui::EndCombo();
      }
      ImGui::PopID();
    }
    ImGui::TreePop();
  }
  ImGui::PopID();
}

extern "C" void Save_Actor_Profile(std::string name, std::string file) {
  auto &a = Need_Actor(name);
  std::ofstream out(fs::u8path(file));
  if (!out)
    throw std::runtime_error("Cannot write actor profile");
  out << "Appeal_Actor_Profile 1 " << std::quoted(Assets[name].File) << "\n"
      << std::setprecision(9);
  for (auto &entry : a.morph)
    out << "Morph " << std::quoted(entry.first) << " " << entry.second << "\n";
  for (auto &entry : a.proportions)
    out << "Scale "
        << std::quoted(a.Name(a.data->nodes[entry.first].name, entry.first))
        << " " << entry.second[0] << " " << entry.second[1] << " "
        << entry.second[2] << "\n";
  std::set<int> slots;
  for (auto &e : Assets[name].Actor_Colors)
    slots.insert(e.first);
  for (auto &e : Assets[name].Actor_Textures)
    slots.insert(e.first);
  for (int slot : slots) {
    auto color = Assets[name].Actor_Colors.count(slot)
                     ? Assets[name].Actor_Colors[slot]
                     : std::array<float, 4>{1, 1, 1, 1};
    auto texture = Assets[name].Actor_Textures[slot];
    if(!Assets[name].Actor_Colors.count(slot))std::copy_n(a.data->materials[slot].pbr_metallic_roughness.base_color_factor,4,color.data());
    out << "Material " << slot << " " << std::quoted(texture) << " " << color[0]
        << " " << color[1] << " " << color[2] << "\n";
  }
  out.flush();
  if (!out)
    throw std::runtime_error("Actor profile write failed");
}
extern "C" void Load_Actor_Profile(std::string name, std::string file) {
  Need_Actor(name);
  auto original = Assets[name];
  auto copy = original;
  copy.Actor = std::make_shared<Bananas3D::Actor>(*original.Actor);
  std::ifstream in(fs::u8path(file));
  std::string magic, base;
  int version = 0;
  in >> magic >> version >> std::quoted(base);
  if (!in || magic != "Appeal_Actor_Profile" || version != 1 ||
      base != original.File)
    throw std::runtime_error("Invalid actor profile/base model mismatch");
  copy.Actor->morph.clear();
  copy.Actor->proportions.clear();
  copy.Actor_Colors.clear();
  copy.Actor_Textures.clear();
  copy.Actor->Evaluate();
  Assets[name] = copy;
  try {
    std::string tag;
    while (in >> tag) {
      std::string node;
      float x, y, z;
      if (tag == "Morph") {
        in >> std::quoted(node) >> x;
        if (!in)
          throw std::runtime_error("Invalid profile morph");
        Set_Actor_Morph(name, node, x);
      } else if (tag == "Scale") {
        in >> std::quoted(node) >> x >> y >> z;
        if (!in)
          throw std::runtime_error("Invalid profile scale");
        Set_Actor_Proportion(name, node, x, y, z);
      } else if (tag == "Material") {
        int slot;
        in >> slot >> std::quoted(node) >> x >> y >> z;
        if (!in)
          throw std::runtime_error("Invalid profile material");
        Actor_Material(name, slot, node, x, y, z);
      } else
        throw std::runtime_error("Unknown actor profile entry");
    }
    if (!in.eof())
      throw std::runtime_error("Profile read error");
  } catch (...) {
    Assets[name] = std::move(original);
    throw;
  }
}

#include "Character_Creator.h"
