# Phase 1 graphics walkthrough

The cube is one unit wide. Its model matrix moves its center to `y = 1`, leaving half a unit of space between its bottom and the ground at `y = 0`. The camera stays in one place so the front, right, and top faces are visible.

## From vertex data to a frame

1. **Create a context.** GLFW opens the window and makes its OpenGL context current. GLAD then loads the OpenGL functions supplied by the graphics driver.
2. **Upload the geometry.** Each vertex stores three position coordinates and three color components. A vertex buffer object (VBO) stores these numbers on the GPU. A vertex array object (VAO) records which buffer to use and how to read those two attributes. The ground uses two triangles and the cube uses twelve.
3. **Position the vertices.** The vertex shader applies the GLM matrices in model, view, then projection order. The model matrix places a mesh in the world. The view matrix expresses the world relative to the camera. The perspective projection makes distant objects appear smaller.
4. **Color the visible surfaces.** The fragment shader outputs a color for each fragment of a triangle. Depth testing keeps the closest visible surface at each pixel. Clearing the color and depth buffers starts a fresh frame.
5. **Present and handle input.** GLFW swaps the completed frame onto the screen and processes events. A resize updates the viewport in framebuffer pixels. The next frame uses the new width divided by height for its projection, keeping the cube in proportion. Escape requests a normal shutdown, and the program releases its GPU resources while the context is still current.

## Repeating the visual checks

| Action | Expected result |
| --- | --- |
| Launch the Release executable | A window titled **Frontline 1944** opens at 1280 × 720. The console identifies the OpenGL version and renderer. |
| Inspect the scene | A khaki-topped cube, two differently colored sides, a flat olive ground plane, and a dark sky are visible. |
| Resize from a wide to a nearly square window | The view covers the whole client area. The cube stays centered horizontally and keeps its proportions. |
| Minimize and restore | The same scene reappears. |
| Press Escape | The window closes and the process exits normally. |

## Verification on Windows

MSVC 2022 built both Release and Debug for `x64-windows` without compiler or linker warnings. A fresh Release build with the Ninja generator also succeeded. A shader-only rebuild updated the deployed GLSL file and preserved the executable's hash and timestamp.

The Release window reported OpenGL 3.3.0 on a GeForce RTX 5060 Ti. An automated window test launched it from a directory without shaders and found the sky, ground, and three visible cube faces in the captured pixels. It verified the cube's proportions after a resize to 800 × 600, checked the scene after minimize and restore, and sent Escape to the window. The process exited with code 0. Fedora execution still needs verification on a Linux machine.
