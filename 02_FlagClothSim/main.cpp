#include<iostream>
#include<vector>
#include<glad/glad.h>
#include<GLFW/glfw3.h>
#include<glm/glm/glm.hpp>
#include<glm/glm/gtc/matrix_transform.hpp>
#include<glm/glm/gtc/type_ptr.hpp>
#include<cassert>
#include<algorithm>
#include<cstdio>

#include"ShaderClass.h"
#include"VAO.h"
#include"VBO.h"
#include"EBO.h"
#include"Texture.h"

#pragma region GlobalVariables
const int WIDTH = 800;    // starting size; the window can be resized freely
const int HEIGHT = 800;
int fbWidth = WIDTH;      // current framebuffer size, kept up to date by framebuffer_size_callback
int fbHeight = HEIGHT;
const int COLS = 40;   // grid size, used by BuildGrid and InitCloth
const int ROWS = 25;

bool wireframe = false;

struct Particle { glm::vec3 pos, prev; bool pinned; };   // prev = where it was last step (Verlet)
struct Link { int a, b; float rest; };                  // keeps particles a and b `rest` apart

#pragma endregion

#pragma region Functions
// Window resized / maximized / minimized: match the viewport to the new size.
// Minimized gives 0 x 0; skip glViewport then (the render loop pauses instead).
void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
	fbWidth = width;
	fbHeight = height;
	if (width > 0 && height > 0) glViewport(0, 0, width, height);
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (action != GLFW_PRESS) return;
	if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, true);
	// W = see the grid triangles
	if (key == GLFW_KEY_W)
	{
		wireframe = !wireframe;
		glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);
	}
}

void BuildGrid(int cols, int rows, float width, float height, std::vector<GLfloat>& vertices, std::vector<GLuint>& indices)
{

	float cellWidth = width / cols;
	float cellHeight = height / rows;

	// vertices: (cols+1) x (rows+1) points
	for (int j = 0; j <= rows; j++)        // bottom to top
	{
		for (int i = 0; i <= cols; i++)    // left to right
		{
			float u = (float)i / cols;          // 0 at left edge, 1 at right
			float v = (float)j / rows;          // 0 at bottom, 1 at top

			float x = -width / 2.0f + i * cellWidth;   // start at left edge, move right
			float y = -height / 2.0f + j * cellHeight;  // start at bottom, move up

			vertices.push_back(x);
			vertices.push_back(y);
			vertices.push_back(0.0f);   // z: flat for now
			vertices.push_back(u);
			vertices.push_back(v);
		}
	}

	// indices: 2 triangles per cell (cols x rows cells, so < not <=)
	for (int j = 0; j < rows; j++)
	{
		for (int i = 0; i < cols; i++)
		{
			GLuint bottomLeft = j * (cols + 1) + i;   // bottom-left
			GLuint bottomRight = bottomLeft + 1;               // bottom-right
			GLuint topLeft = bottomLeft + (cols + 1);      // top-left (one row up)
			GLuint topRight= topLeft + 1;               // top-right

			// triangle 1
			indices.push_back(bottomLeft);
			indices.push_back(bottomRight);
			indices.push_back(topRight);
			// triangle 2
			indices.push_back(bottomLeft);
			indices.push_back(topRight);
			indices.push_back(topLeft);
		}
	}
}

void InitCloth(const std::vector<GLfloat>& gridVerts, int cols, int rows, std::vector<Particle>& particles, std::vector<Link>& links)
{
	for (size_t k = 0; k < gridVerts.size(); k += 5)
	{
		glm::vec3 p(gridVerts[k], gridVerts[k + 1], gridVerts[k + 2]);   // starting position from the grid
		int idx = (int)(k / 5);
		int i = idx % (cols + 1);                    // column: 0 = left, cols = right
		int j = idx / (cols + 1);                    // row:    0 = bottom, rows = top
		bool corner = (j == rows) && (i == 0 || i == cols);
		particles.push_back({ p, p, corner });       // nailed at the top-left and top-right corners
	}

	auto addLink = [&](int a, int b)
	{
		links.push_back({ a, b, glm::length(particles[a].pos - particles[b].pos) });
	};

	for (int j = 0; j <= rows; j++)
	{
		for (int i = 0; i <= cols; i++)
		{
			int id = j * (cols + 1) + i;
			if (i < cols) addLink(id, id + 1);                 // right
			if (j < rows) addLink(id, id + cols + 1);          // up
			if (i < cols && j < rows)
			{
				addLink(id, id + cols + 2);                    // diagonal /
				addLink(id + 1, id + cols + 1);                // other diagonal
			}
		}
	}
}

// One physics step.
void StepCloth(std::vector<Particle>& particles, const std::vector<Link>& links,
	const std::vector<GLuint>& indices, float dt, glm::vec3 wind,
	int weightIdx, glm::vec3 weightDir,
	int grabIdx, glm::vec3 grabPos)          // grabIdx = -1: nothing grabbed
{
	std::vector<glm::vec3> accel(particles.size(), glm::vec3(0.0f, -9.8f, 0.0f));

	// wind pushes each triangle along its normal: faces turned into the wind get pushed hardest
	for (size_t k = 0; k < indices.size(); k += 3)
	{
		GLuint a = indices[k], b = indices[k + 1], c = indices[k + 2];
		glm::vec3 cr = glm::cross(particles[b].pos - particles[a].pos,
			particles[c].pos - particles[a].pos);
		float len = glm::length(cr);
		if (len < 1e-8f) continue;                 // folded flat: no direction to push
		glm::vec3 n = cr / len;
		glm::vec3 f = n * glm::dot(n, wind) * 1.2f;
		accel[a] += f; accel[b] += f; accel[c] += f;
	}

	// hover weight: push particles near the cursor away from the camera, strongest in the middle
	if (weightIdx >= 0)
	{
		glm::vec3 center = particles[weightIdx].pos;
		for (size_t k = 0; k < particles.size(); k++)
		{
			float d = glm::length(particles[k].pos - center);
			if (d >= 0.15f) continue;
			float t = d / 0.15f;                          // 0 at the center, 1 at the edge
			accel[k] += weightDir * 30.0f * (1.0f - t * t);
		}
	}

	// 1. move: velocity is just how far it moved last step (times 0.99 damping)
	for (size_t k = 0; k < particles.size(); k++)
	{
		Particle& p = particles[k];
		if (p.pinned) continue;
		glm::vec3 vel = (p.pos - p.prev) * 0.99f;
		p.prev = p.pos;
		p.pos += vel + accel[k] * dt * dt;
	}

	// grabbed particle sits exactly at the cursor; prev = pos so it doesn't build up speed
	if (grabIdx >= 0)
	{
		particles[grabIdx].pos = grabPos;
		particles[grabIdx].prev = grabPos;
	}

	// 2. pull stretched links back to their rest length
	for (int pass = 0; pass < 30; pass++)
		for (const Link& l : links)
		{
			Particle& a = particles[l.a];
			Particle& b = particles[l.b];
			glm::vec3 d = b.pos - a.pos;
			float len = glm::length(d);
			if (len <= l.rest) continue;               // cloth can fold, only stretch is fixed
			glm::vec3 fix = d * (len - l.rest) / len;
			bool aFixed = a.pinned || l.a == grabIdx;   // grabbed counts as pinned: neighbours do the moving
			bool bFixed = b.pinned || l.b == grabIdx;
			if (aFixed && bFixed) continue;               // both held: nothing can move
			if (aFixed)      b.pos -= fix;
			else if (bFixed) a.pos += fix;
			else { a.pos += fix * 0.5f; b.pos -= fix * 0.5f; }
		}
}

// Rebuild the GPU vertex data: pos + smooth normal + uv.
void FillRenderVerts(const std::vector<Particle>& particles, const std::vector<GLfloat>& gridVerts, const std::vector<GLuint>& indices, std::vector<GLfloat>& renderVerts)
{
	std::vector<glm::vec3> normals(particles.size(), glm::vec3(0.0f));
	for (size_t k = 0; k < indices.size(); k += 3)
	{
		GLuint a = indices[k], b = indices[k + 1], c = indices[k + 2];
		glm::vec3 n = glm::cross(particles[b].pos - particles[a].pos,
			particles[c].pos - particles[a].pos);
		normals[a] += n; normals[b] += n; normals[c] += n;   // bigger triangles count more
	}

	renderVerts.clear();
	for (size_t k = 0; k < particles.size(); k++)
	{
		glm::vec3 p = particles[k].pos;
		float len = glm::length(normals[k]);
		glm::vec3 n = len < 1e-8f ? glm::vec3(0.0f, 0.0f, 1.0f) : normals[k] / len;  // folded flat = no normal
		renderVerts.insert(renderVerts.end(),
			{ p.x, p.y, p.z, n.x, n.y, n.z, gridVerts[k * 5 + 3], gridVerts[k * 5 + 4] });
	}
}

// Ray from the camera through the mouse cursor, in world space.
void CursorRay(GLFWwindow* window, const glm::mat4& view, const glm::mat4& proj,
	glm::vec3& origin, glm::vec3& dir)
{
	double mx, my;
	glfwGetCursorPos(window, &mx, &my);              // window coords, y goes DOWN
	int winW, winH;
	glfwGetWindowSize(window, &winW, &winH);         // scale to framebuffer pixels (high-DPI safe)
	float x = (float)mx * fbWidth / winW;
	float y = fbHeight - (float)my * fbHeight / winH;   // flip: GL's y goes UP

	glm::vec4 viewport(0.0f, 0.0f, (float)fbWidth, (float)fbHeight);
	glm::vec3 nearP = glm::unProject(glm::vec3(x, y, 0.0f), view, proj, viewport);  // on the near plane
	glm::vec3 farP = glm::unProject(glm::vec3(x, y, 1.0f), view, proj, viewport);  // on the far plane
	origin = nearP;
	dir = glm::normalize(farP - nearP);
}

// Particle under the cursor: within 0.08 of the ray, nearest to the camera. -1 = none.
int PickParticle(const std::vector<Particle>& particles, glm::vec3 origin, glm::vec3 dir,
	float& hitT)
{
	int best = -1;
	for (size_t k = 0; k < particles.size(); k++)
	{
		glm::vec3 toP = particles[k].pos - origin;
		float t = glm::dot(toP, dir);                // how far along the ray
		if (t <= 0.0f) continue;                     // behind the camera
		float dist = glm::length(toP - dir * t);     // how far off the ray
		if (dist < 0.08f && (best < 0 || t < hitT))  // smallest t = front layer wins
		{
			best = (int)k;
			hitT = t;
		}
	}
	return best;
}
#pragma endregion

int main()
{
#pragma region WindowCreation
	glfwInit();
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);


	GLFWwindow* window = glfwCreateWindow(WIDTH, HEIGHT, "Flag Cloth Sim", NULL, NULL);
	if (window == NULL)
	{
		std::cout << "Failed to create GLFW window" << std::endl;
		glfwTerminate();
		return -1;
	}
	glfwMakeContextCurrent(window);
	glfwSetKeyCallback(window, key_callback);
	glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
	gladLoadGL();
	glfwGetFramebufferSize(window, &fbWidth, &fbHeight);   // can differ from WIDTH x HEIGHT on high-DPI screens
	glViewport(0, 0, fbWidth, fbHeight);
	glEnable(GL_DEPTH_TEST);
#pragma endregion

#pragma region ShaderSetup
	Shader shaderProgram("Resources/Shaders/flag.vert", "Resources/Shaders/flag.frag");
#pragma endregion

#pragma region GridMesh
	std::vector<GLfloat> vertices;   // pos + uv
	std::vector<GLuint> indices;     // 2 triangles per cell
	std::vector<Particle> particles;      // one Particle per vertex
	std::vector<Link> links;             // one Link per edge
	std::vector<GLfloat> renderVerts;  // pos + normal + uv, rebuilt each frame
	BuildGrid(COLS, ROWS, 1.5f, 1.0f, vertices, indices);
	InitCloth(vertices, COLS, ROWS, particles, links);
	const float dt = 1.0f / 120.0f;

#ifndef NDEBUG
	// self-check: 2 s of sim with no wind; fails if the pole moves, links over-stretch, or NaN appears
	{
		std::vector<Particle> test = particles;
		for (int s = 0; s < 240; s++)
			StepCloth(test, links, indices, dt, glm::vec3(0.0f), -1, glm::vec3(0.0f), -1, glm::vec3(0.0f));
		for (size_t k = 0; k < test.size(); k++)
		{
			assert(!glm::any(glm::isnan(test[k].pos)));
			if (test[k].pinned) assert(test[k].pos == particles[k].pos);
		}
		for (const Link& l : links)
			assert(glm::length(test[l.a].pos - test[l.b].pos) / l.rest < 1.25f);
	}
#endif
    FillRenderVerts(particles, vertices, indices, renderVerts);   // first fill, so the VBO starts at full size
#pragma endregion

#pragma region FlagBuffers
	VAO VAO1;
	VAO1.Bind();
	VBO VBO1(renderVerts.data(), renderVerts.size() * sizeof(GLfloat));
	EBO EBO1(indices.data(), indices.size() * sizeof(GLuint));
	
	VAO1.LinkAttrib(VBO1, 0, 3, GL_FLOAT, 8 * sizeof(float), (void*)0);                   // pos
	VAO1.LinkAttrib(VBO1, 1, 3, GL_FLOAT, 8 * sizeof(float), (void*)(3 * sizeof(float))); // normal
	VAO1.LinkAttrib(VBO1, 2, 2, GL_FLOAT, 8 * sizeof(float), (void*)(6 * sizeof(float))); // uv

	VAO1.Unbind();
	VBO1.Unbind();
	EBO1.Unbind();
#pragma endregion

#pragma region TextureSetup
	GLuint flagTex = loadTexture("Resources/Textures/flag.jpg");
#pragma endregion

#pragma region CameraAndLight
	shaderProgram.Activate();
	glm::vec3 camPos(0.4f, 0.2f, 2.2f);
	glm::vec3 lightPos(1.5f, 1.5f, 2.0f);
	glm::mat4 view = glm::lookAt(camPos, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));

	GLint camMatrixLoc = glGetUniformLocation(shaderProgram.ID, "camMatrix");
	GLint camPosLoc = glGetUniformLocation(shaderProgram.ID, "camPos");
	GLint lightPosLoc = glGetUniformLocation(shaderProgram.ID, "lightPos");
	GLint hoverPosLoc = glGetUniformLocation(shaderProgram.ID, "hoverPos");
	GLint hoverRadiusLoc = glGetUniformLocation(shaderProgram.ID, "hoverRadius");
#pragma endregion

	float lastTime = (float)glfwGetTime();
	float acc = 0.0f;   // time not yet simulated
	int grabbed = -1;        // particle held by the mouse, -1 = none
	float grabT = 0.0f;      // its distance along the cursor ray when grabbed
	bool wasDown = false;    // left button state last frame, to catch the moment it's pressed
	float fpsTimer = 0.0f;   // FPS counter: frames counted over ~0.5 s, shown in the title bar
	int fpsFrames = 0;

#pragma region RenderLoop
	while (!glfwWindowShouldClose(window))
	{
		// minimized: nothing to draw, so sleep until something happens (restore, close)
		if (fbWidth == 0 || fbHeight == 0)
		{
			glfwWaitEvents();
			continue;
		}
		// aspect follows the window, so the flag never stretches
		glm::mat4 proj = glm::perspective(glm::radians(45.0f), (float)fbWidth / fbHeight, 0.1f, 100.0f);

		float now = (float)glfwGetTime();
		glm::vec3 rayOrigin, rayDir;
		CursorRay(window, view, proj, rayOrigin, rayDir);
		float hitT = 0.0f;
		int hover = PickParticle(particles, rayOrigin, rayDir, hitT);

		bool down = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
		if (down && !wasDown && hover >= 0 && !particles[hover].pinned)   // just pressed, on the cloth, not the pole
		{
			grabbed = hover;
			grabT = hitT;
		}
		if (!down) grabbed = -1;                       // released
		wasDown = down;

		glm::vec3 grabPos = rayOrigin + rayDir * grabT;   // where the cursor is, at the grab distance
		int weight = grabbed >= 0 ? -1 : hover;            // no dent while dragging
		acc += std::min(now - lastTime, 0.05f);   // cap: a stall (window drag) doesn't explode the sim
		lastTime = now;
		fpsFrames++;
		if (now - fpsTimer >= 0.5f)
		{
			float fps = fpsFrames / (now - fpsTimer);
			char title[64];
			snprintf(title, sizeof(title), "Flag Cloth Sim | %.0f FPS | %.2f ms", fps, 1000.0f / fps);
			glfwSetWindowTitle(window, title);
			fpsTimer = now;
			fpsFrames = 0;
		}
		while (acc >= dt)
		{
			glm::vec3 wind(0.0f, 0.0f, 3.0f + 2.0f * sin(now * 0.7f));   // blows through the cloth (towards the camera)
			StepCloth(particles, links, indices, dt, wind, weight, rayDir, grabbed, grabPos);
			acc -= dt;
		}
		FillRenderVerts(particles, vertices, indices, renderVerts);
		VBO1.Bind();
		glBufferSubData(GL_ARRAY_BUFFER, 0, renderVerts.size() * sizeof(GLfloat), renderVerts.data());

		glClearColor(0.0f, 0.0f, 0.0f, 0.0f );
		glClear(GL_COLOR_BUFFER_BIT);

		shaderProgram.Activate();

		glUniformMatrix4fv(camMatrixLoc, 1, GL_FALSE, glm::value_ptr(proj * view));
		glUniform3fv(camPosLoc, 1, glm::value_ptr(camPos));
		glUniform3fv(lightPosLoc, 1, glm::value_ptr(lightPos));

		glm::vec3 hoverPos = weight >= 0 ? particles[weight].pos : glm::vec3(0.0f);
		glUniform3fv(hoverPosLoc, 1, glm::value_ptr(hoverPos));
		glUniform1f(hoverRadiusLoc, weight >= 0 ? 0.15f : 0.0f);   // 0 = no spot

		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, flagTex);

		VAO1.Bind();
		glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}
#pragma endregion

#pragma region Cleanup
	VAO1.Delete();
	VBO1.Delete();
	EBO1.Delete();
	glDeleteTextures(1, &flagTex);
	shaderProgram.Delete();
	glfwDestroyWindow(window);
	glfwTerminate();
#pragma endregion
	return 0;
}
