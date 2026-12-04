# OpenGL Shader Projects

Small, self-contained OpenGL + GLSL projects written in C++ while learning modern OpenGL
(GLFW, glad, glm, stb_image, GLSL 330 core). Each one focuses on one technique.

## 01 · Waving Flag

![Waving Flag](media/01_waving_flag.gif)

A textured grid mesh, generated in C++ and drawn with an index buffer, waved entirely in the vertex shader
with `sin()` over time. The wave's slope shades the folds, so the flag looks lit without any lighting.

**Controls:** `W` toggle wireframe · `Esc` quit

## 02 · Flag Cloth Sim

![Flag Cloth Sim](media/02_flag_cloth_sim.gif)

The same flag turned into an interactive cloth. It hangs from its two top corners and billows in a gusting wind.

- **Simulation (CPU):** every grid vertex is a Verlet particle. Links to its neighbours and diagonals only resist
  stretching, so the cloth can fold. 30 relaxation passes per step, fixed 1/120 s timestep.
- **Rendering:** normals are recomputed every frame and the vertex buffer is re-uploaded with `glBufferSubData`.
  Perspective camera, depth testing, ambient + diffuse + specular lighting on both sides of the cloth.
- **Mouse:** `glm::unProject` casts a ray from the cursor to find the particle under it. Hovering acts as a weight
  that dents the cloth (with a soft shadow), and dragging pulls the grabbed point along.

**Controls:** hover to dent · left-drag to grab and stretch · `W` toggle wireframe · `Esc` quit.
The window is resizable, and the title bar shows FPS and frame time.

## Coming next

Flashlight reveal (mouse-driven light mask), scene transitions (texture blending and noise dissolve),
a sprite sheet animator, and click ripples (UV distortion), followed by 3D, lighting and model-loading projects.

## Build & run

1. Open `Shader Personal Projects.sln` in Visual Studio 2022.
2. Right-click a project → **Set as Startup Project**, configuration **Release | x64**.
3. Run (F5). All libraries are bundled in `dependencies/`, so nothing else needs installing.

Use **Release** for 02: the unoptimized Debug build can't keep up with the cloth simulation (~3 FPS).

## Layout

```
dependencies/   GLFW (static, vc2022), glad, glm, stb_image — shared by every project
Common_Lib/     static library: Shader, VAO, VBO, EBO, texture loading
NN_ProjectName/ one Visual Studio project per idea
  main.cpp
  Resources/Shaders/   .vert / .frag
  Resources/Textures/
media/          GIFs used in this README
```

## Credits

- `Common_Lib`'s `Shader`, `VAO`, `VBO` and `EBO` classes are adapted from
  [Victor Gordan's OpenGL course](https://www.youtube.com/watch?v=45MIykWJ-C4).
- Bundled third-party libraries, each under its own license:

| Library | Use | License |
|---------|-----|---------|
| [GLFW](https://www.glfw.org/) | window, input, OpenGL context | zlib/libpng |
| [glad](https://glad.dav1d.de/) | OpenGL function loader (generated) | generated code public domain; `khrplatform.h` © Khronos Group, MIT-style |
| [GLM](https://github.com/g-truc/glm) | vector/matrix math | MIT |
| [stb_image](https://github.com/nothings/stb) | image loading | public domain or MIT |
