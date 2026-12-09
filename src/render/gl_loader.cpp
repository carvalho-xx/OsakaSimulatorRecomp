#include "render/gl_loader.h"

#include <SDL.h>

#include <cstdio>

namespace osaka::gl {

namespace {

template <typename FnPtr>
bool load_proc(FnPtr& target, const char* name) {
    void* addr = SDL_GL_GetProcAddress(name);
    if (addr == nullptr) {
        std::fprintf(stderr, "[gl_loader] Missing OpenGL 3.3 symbol: %s\n", name);
        return false;
    }
    target = reinterpret_cast<FnPtr>(addr);
    return true;
}

} // namespace

bool load(Functions& out_funcs) {
    bool ok = true;
    ok &= load_proc(out_funcs.GenVertexArrays, "glGenVertexArrays");
    ok &= load_proc(out_funcs.BindVertexArray, "glBindVertexArray");
    ok &= load_proc(out_funcs.DeleteVertexArrays, "glDeleteVertexArrays");

    ok &= load_proc(out_funcs.GenBuffers, "glGenBuffers");
    ok &= load_proc(out_funcs.BindBuffer, "glBindBuffer");
    ok &= load_proc(out_funcs.BufferData, "glBufferData");
    ok &= load_proc(out_funcs.DeleteBuffers, "glDeleteBuffers");

    ok &= load_proc(out_funcs.CreateShader, "glCreateShader");
    ok &= load_proc(out_funcs.ShaderSource, "glShaderSource");
    ok &= load_proc(out_funcs.CompileShader, "glCompileShader");
    ok &= load_proc(out_funcs.GetShaderiv, "glGetShaderiv");
    ok &= load_proc(out_funcs.GetShaderInfoLog, "glGetShaderInfoLog");
    ok &= load_proc(out_funcs.DeleteShader, "glDeleteShader");

    ok &= load_proc(out_funcs.CreateProgram, "glCreateProgram");
    ok &= load_proc(out_funcs.AttachShader, "glAttachShader");
    ok &= load_proc(out_funcs.LinkProgram, "glLinkProgram");
    ok &= load_proc(out_funcs.GetProgramiv, "glGetProgramiv");
    ok &= load_proc(out_funcs.GetProgramInfoLog, "glGetProgramInfoLog");
    ok &= load_proc(out_funcs.UseProgram, "glUseProgram");
    ok &= load_proc(out_funcs.DeleteProgram, "glDeleteProgram");
    return ok;
}

} // namespace osaka::gl
