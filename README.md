# Appeal_SDL2_Modern_OpenGL_Graphics

SDL2 Graphics plugin using OpenGL **3.3 core**, GLSL shaders, per-context VAOs, vertex/index buffers, and Dear ImGui's OpenGL 3 backend. It is a separate local Git project copied from the legacy plugin, with the same Appeal Graphics command and Video texture APIs.

Shader configuration follows Billy's `Archive/SDL2_GL_Test`: separate vertex/fragment files, explicit attribute bindings before linking, cached uniform locations, `u_MVP`, and `u_Texture`. Compilation and linking report the driver logs and release failed objects. Modern entry points are resolved with SDL_GL_GetProcAddress, so GLEW is not required.

Use `Add_Dynamic_Module Graphics Appeal_SDL2_Modern_OpenGL_Graphics` before creating windows. Run `Appeal.exe Examples/Graphics/Modern_OpenGL` for a rotating lit cube, animated sprite, and GUI. Normal setup currently selects the renamed legacy plugin for compatibility.

See [OpenGL backends and shader configuration](../Docs/OpenGL_Backends.md) for attributes, uniforms, lifecycle, builds, and validation. Built-in shaders keep default rendering self-contained; editable equivalents live in Resources/Examples/Getting_Started/Graphics/Shaders/Modern_OpenGL.

Build with `make -f Makefile` in this directory. The copied `.deps` SDK contains SDL2, SDL2_image, SDL2_ttf, and Dear ImGui. On Linux install the SDL2 development packages and place the docking branch of Dear ImGui under `.deps/imgui`. No graphics calls require a compatibility profile. Build products and SDKs are ignored by Git; no commit or remote has been created for this new project.

Sprite-sheet APIs, GUI/editor commands, camera transforms, mesh import, video texture uploads, and Input focus behavior retain the shared Graphics API. ImGui input focus comes from SDL's APPEAL_INPUT_FOCUS hint, as in the legacy plugin.
