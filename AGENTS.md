# AGENTS.md — Frontline 1944 Development Rules

All contributors and AI coding agents working on **Frontline 1944** must follow these rules strictly:

1. **Keep code simple, readable, and beginner-friendly** — this is a university Computer Graphics final project that must be easy to understand and explain during the project discussion.
2. **Avoid unnecessary abstraction**, complicated design patterns, and advanced C++ features.
3. **Add useful comments** explaining important OpenGL and 3D math concepts (VAOs, VBOs, shaders, MVP matrices, depth testing, etc.).
4. **Implement only the requested phase.** Do not jump ahead or add features from future phases.
5. **Use meaningful variable and function names.**
6. **Do not introduce unnecessary dependencies.** Stick to the approved stack (C++17, OpenGL 3.3 Core, GLFW, GLAD, GLM, ENet, Assimp, stb_image, miniaudio).
7. **Do not hardcode machine-specific paths** in tracked project files (use `VCPKG_ROOT` or CMake arguments instead).
8. **Build and test after every meaningful change.**
9. **Do not automatically commit or push** changes without explicit user approval.
10. **Always provide a suitable Git commit message** after each completed change.
11. **Use original or appropriately licensed assets only.**
12. **Never claim that a test passed unless it was actually performed.** Clearly separate automated verification from tests that must be verified manually.

## Technical Constraints

- **Language & API:** C++17, OpenGL 3.3 Core Profile.
- **Portability:** Maintain Windows 11 (MSVC + vcpkg) and future Fedora Linux (GCC/Clang + system/vcpkg) compatibility. Keep platform-specific CMake settings separate from game logic.
- **Shader & Asset Paths:** Keep shader files under `shaders/` and assets under `assets/` using relative paths.
