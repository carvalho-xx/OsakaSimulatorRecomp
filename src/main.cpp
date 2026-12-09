// OsakaSimulatorRecomp — Phase 0 minimal SDL2 + OpenGL 3.3 Core host
// Original entry points mapped in tsu_han.exe:
//   - App_Bootstrap        (VA 0x0045A850)
//   - App_System_Ctor      (VA 0x00459100)
//   - App_System_InitAll   (VA 0x00459310)
//   - App_System_FrameTick (VA 0x00459880)

#include "render/gl_loader.h"

#include <SDL.h>

#include <cstdio>
#include <cstring>

namespace {

constexpr const char* kAppTitle = "Osaka Simulator (Recomp - Phase 0)";
constexpr const char* kAppVersion = "0.1.0-phase0";
constexpr int kDefaultWidth = 640;
constexpr int kDefaultHeight = 640;

void print_usage(const char* argv0) {
    std::printf("Usage: %s [options]\n"
                "  --help        Show this help message\n"
                "  --version     Print build version and exit\n"
                "  --smoke-test  Create OpenGL 3.3 window, render 1 frame, and exit\n",
                argv0);
}

} // namespace

int main(int argc, char* argv[]) {
    bool smoke_test = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        if (std::strcmp(argv[i], "--version") == 0) {
            std::printf("osaka-sim %s\n", kAppVersion);
            return 0;
        }
        if (std::strcmp(argv[i], "--smoke-test") == 0) {
            smoke_test = true;
        } else {
            std::fprintf(stderr, "Unknown option: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "[error] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    SDL_Window* window = SDL_CreateWindow(
        kAppTitle,
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        kDefaultWidth,
        kDefaultHeight,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN);

    if (window == nullptr) {
        std::fprintf(stderr, "[error] SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    if (gl_context == nullptr) {
        std::fprintf(stderr, "[error] SDL_GL_CreateContext (OpenGL 3.3 Core) failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_GL_SetSwapInterval(1);

    osaka::gl::Functions gl_funcs{};
    if (!osaka::gl::load(gl_funcs)) {
        std::fprintf(stderr, "[error] Failed to load OpenGL 3.3 Core functions.\n");
        SDL_GL_DeleteContext(gl_context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    const auto* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const auto* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const auto* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const auto* glsl = reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION));

    std::printf("[osaka-sim] OpenGL initialized:\n"
                "  Vendor:   %s\n"
                "  Renderer: %s\n"
                "  Version:  %s\n"
                "  GLSL:     %s\n",
                vendor ? vendor : "(unknown)",
                renderer ? renderer : "(unknown)",
                version ? version : "(unknown)",
                glsl ? glsl : "(unknown)");

    // Validate VAO creation/deletion to confirm an active Core 3.3 pipeline.
    GLuint dummy_vao = 0;
    gl_funcs.GenVertexArrays(1, &dummy_vao);
    gl_funcs.BindVertexArray(dummy_vao);

    bool running = true;
    while (running) {
        SDL_Event ev{};
        while (SDL_PollEvent(&ev) != 0) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) {
                running = false;
            }
        }

        int drawable_w = 0;
        int drawable_h = 0;
        SDL_GL_GetDrawableSize(window, &drawable_w, &drawable_h);
        glViewport(0, 0, drawable_w, drawable_h);

        glClearColor(0.11f, 0.23f, 0.34f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        SDL_GL_SwapWindow(window);

        if (smoke_test) {
            running = false;
        }
    }

    gl_funcs.BindVertexArray(0);
    gl_funcs.DeleteVertexArrays(1, &dummy_vao);

    const GLenum gl_err = glGetError();
    if (gl_err != GL_NO_ERROR) {
        std::fprintf(stderr, "[warn] GL error at shutdown: 0x%04X\n", static_cast<unsigned>(gl_err));
    }

    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
