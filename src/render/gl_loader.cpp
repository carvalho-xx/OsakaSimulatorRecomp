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
    ok &= load_proc(out_funcs.BufferSubData, "glBufferSubData");
    ok &= load_proc(out_funcs.DeleteBuffers, "glDeleteBuffers");

    ok &= load_proc(out_funcs.EnableVertexAttribArray, "glEnableVertexAttribArray");
    ok &= load_proc(out_funcs.VertexAttribPointer, "glVertexAttribPointer");
    ok &= load_proc(out_funcs.VertexAttribIPointer, "glVertexAttribIPointer");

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

    ok &= load_proc(out_funcs.GetUniformLocation, "glGetUniformLocation");
    ok &= load_proc(out_funcs.Uniform1i, "glUniform1i");
    ok &= load_proc(out_funcs.Uniform1f, "glUniform1f");
    ok &= load_proc(out_funcs.Uniform3fv, "glUniform3fv");
    ok &= load_proc(out_funcs.Uniform4fv, "glUniform4fv");
    ok &= load_proc(out_funcs.UniformMatrix4fv, "glUniformMatrix4fv");

    ok &= load_proc(out_funcs.ActiveTexture, "glActiveTexture");
    ok &= load_proc(out_funcs.GenerateMipmap, "glGenerateMipmap");
    return ok;
}

} // namespace osaka::gl
