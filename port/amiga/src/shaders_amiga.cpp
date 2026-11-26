// AmiWargus: no OpenGL shaders on the Amiga. Replaces src/video/shaders.cpp.
// That file also has a global std::regex, whose constructor never returns with this
// toolchain's libstdc++ on libnix (the program hung before main(), 26.11.2026).
// The Lua functions GetShaderNames / GetShader / SetShader are not registered;
// the Wargus scripts check for them before use.

#include "shaders.h"

bool LoadShaderExtensions()
{
	return false;
}

bool RenderWithShader(SDL_Renderer *, SDL_Window *, SDL_Texture *)
{
	return false;
}
