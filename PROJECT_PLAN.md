# Shader Personal Projects — Roadmap

Scope: only what's covered by
- the OpenGL course (freeCodeCamp / Victor Gordan, https://www.youtube.com/watch?v=45MIykWJ-C4)
- college CG classes (mouse → NDC, line renderer, circles/rects, flags, key toggles, textures)

Each tier unlocks when the matching chapter is done in `Computer graphics class/OpenGL(self)`.
Advanced ideas (framebuffers, post-processing, shadows, compute, raymarching…) come **after** the course is finished.

Stack: GLFW + glad + glm + stb_image, GLSL `#version 330 core` — same as the class solution.
Layout: one VS project per idea in this solution. Reuse `ShaderClass`, `VAO`, `VBO`, `EBO` from OpenGL(self) — copy them into a shared `Common_Lib/` static library; don't rewrite them.

---

## Tier 0 — available now
*(Window, Triangle, Index Buffer, Organizing, Shaders, Textures + college classes)*

| # | Project | What it is | Uses | New GLSL bits |
|---|---------|-----------|------|---------------|
| 1 | **Waving Flag** | Your college flag, but as a subdivided grid mesh that waves in the vertex shader, textured with a flag image. | Grid mesh generated in C++ + EBO, `time` uniform, texture | `sin()` in vertex shader |
| 2 | **Flag Cloth Sim** | #1's flag turned into a cloth simulator: still waves in the wind, but you can play with it. Hovering acts as a weight that pushes a dent into it; left-drag grabs and stretches it. See details below. | CPU Verlet particles on #1's grid, `glBufferSubData`, mouse ray picking | Normals + ambient/diffuse/specular lighting |
| 3 | **Flashlight Reveal** | Dark screen; a soft circle of light follows the mouse and reveals a hidden image. Make it a mini "find the hidden object" game (press key when found). | Your mouse → NDC code as a `vec2 mouse` uniform, texture | `distance()`, `smoothstep()` |
| 4 | **Scene Transitions** | Two textures; keys trigger game-style transitions: fade, wipe, circle iris, noise dissolve. | 2 texture units (`tex0`, `tex1`), `progress` uniform driven by time | `mix()`, `step()`, sampling a noise texture |
| 5 | **Sprite Sheet Animator** | Load a sprite sheet, play a flipbook animation, arrow keys switch rows (idle/run/jump), +/- changes speed. | UV offset/scale uniforms, `GL_NEAREST` filtering, alpha blending | `floor()`, `fract()` |
| 6 | **Click Ripples** | Click anywhere on an image → water ripples spread from that point and fade out. Up to 8 ripples at once. | Mouse click → uniform array of (pos, startTime) | UV distortion with `sin(dist * k - time)` |

**Start with #1** — it builds directly on your flag classwork and is a good first GIF for the portfolio. #2 grows out of it.

### #2 Flag Cloth Sim
Still a waving flag, and you can also play with it. Its own project (`02_FlagClothSim`), so #1 stays as the simple shader version.
- **Sim (CPU):** each grid vertex is a Verlet particle. Links join neighbours and diagonals and only resist stretching (so the cloth can fold), with 30 relaxation passes per step. The left column is pinned to the pole. Gravity and a changing wind force replace the shader `sin()` wave. Fixed 1/120 s timestep.
- **Rendering:** vertex = pos + normal + uv. Normals are recomputed on the CPU every frame and the vertex buffer is re-uploaded with `glBufferSubData`. Fixed angled perspective camera (`glm::lookAt` + `glm::perspective`), depth test on, ambient + diffuse + specular lighting, both sides of the cloth lit. Resizable window; FPS in the title bar.
- **Mouse:** `glm::unProject` makes a ray from the cursor, and the particle closest to it is the one under the cursor. Hovering pushes nearby particles away from the camera (a dent, with a soft dark spot at the cursor). Left-drag moves the grabbed particle across a camera-facing plane.
- **Left out until needed:** bending links, tearing, self-collision.
- This pulls in camera and lighting ideas from Tiers 1–2 early, all still from the course and college work.

---

## Tier 1 — after "Going 3D" + "Camera"
*(model/view/projection matrices, depth test, WASD + mouse camera)*

| # | Project | What it is |
|---|---------|-----------|
| 7 | **Mini Solar System** | Sun, planets, moons orbiting via parent→child matrix multiplication. Keys speed up/slow down time, number keys snap camera to a planet. Sphere mesh generated in C++ (extends your circle code). |
| 8 | **Heightmap Terrain** | Grid mesh whose vertex shader reads a grayscale heightmap texture to raise vertices; color by height (water → grass → rock → snow). Fly over it with the camera. |
| 9 | **Wobbly Blob** | Sphere whose vertices wobble with layered `sin()` over time; mouse distance pushes the surface in. Good "playful" piece. |

---

## Tier 2 — after "Lighting", "Specular Maps", "Types of Light"

| # | Project | What it is |
|---|---------|-----------|
| 10 | **Horror Corridor** | A small corridor made of textured cubes (diffuse + specular maps). Spotlight attached to the camera = flashlight; F toggles it, flickering point light at the end. Most "game-like" piece in the list. |
| 11 | **Day/Night Terrain** | Upgrade #8: rotating directional light as the sun, ambient + clear color shift from dawn → noon → dusk → night. |
| 12 | **Toon Shader** | Same scene, lighting quantized into 2–4 bands + rim light. Key toggles Phong ↔ Toon side by side. Short project with a clear before/after, which works well in a portfolio. |

---

## Tier 3 — after "Mesh Class" + "Model Loading"

| # | Project | What it is |
|---|---------|-----------|
| 13 | **Hologram / Dissolve FX** | Load a glTF model; effects on keys: hologram (scanlines + edge glow + flicker), noise dissolve with glowing edge, toon. |
| 14 | **Shader Showcase (capstone)** | One app: orbit camera around a loaded model, number keys switch shading mode — Flat, Phong, Toon, Normals view, UV view, Hologram, Dissolve. Pulls together Tiers 0–3 and works as the main portfolio piece. |


