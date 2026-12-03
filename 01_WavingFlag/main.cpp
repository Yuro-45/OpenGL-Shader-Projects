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
		glm::vec3 p(gridVerts[k], gridVerts[k + 1], gridVerts[k + 2]);
		int i = (int)(k / 5) % (cols + 1);           // column index
		particles.push_back({ p, p, i == 0 });       // left column is nailed to the pole
	}

	auto addLink = [&](int a, int b)
		{
			links.push_back({ a, b, glm::length(particles[a].pos - particles[b].pos) });
		};
	for (int j = 0; j <= rows; j++)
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

// One physics step. weightIdx / weightDir are unused until Task 4.
void StepCloth(std::vector<Particle>& particles, const std::vector<Link>& links,
	const std::vector<GLuint>& indices, float dt, glm::vec3 wind,
	int weightIdx, glm::vec3 weightDir)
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

	// 1. move: velocity is just how far it moved last step (times 0.99 damping)
	for (size_t k = 0; k < particles.size(); k++)
	{
		Particle& p = particles[k];
		if (p.pinned) continue;
		glm::vec3 vel = (p.pos - p.prev) * 0.99f;
		p.prev = p.pos;
		p.pos += vel + accel[k] * dt * dt;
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
			if (a.pinned)      b.pos -= fix;
			else if (b.pinned) a.pos += fix;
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

#pragma endregion

int main()
{
#pragma region WindowCreation
	glfwInit();
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);


	GLFWwindow* window = glfwCreateWindow(WIDTH, HEIGHT, "Waving Flag", NULL, NULL);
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
			StepCloth(test, links, indices, dt, glm::vec3(0.0f), -1, glm::vec3(0.0f));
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
#pragma endregion

	float lastTime = (float)glfwGetTime();
	float acc = 0.0f;   // time not yet simulated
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
		acc += std::min(now - lastTime, 0.05f);   // cap: a stall (window drag) doesn't explode the sim
		lastTime = now;
		fpsFrames++;
		if (now - fpsTimer >= 0.5f)
		{
			float fps = fpsFrames / (now - fpsTimer);
			char title[64];
			snprintf(title, sizeof(title), "Waving Flag | %.0f FPS | %.2f ms", fps, 1000.0f / fps);
			glfwSetWindowTitle(window, title);
			fpsTimer = now;
			fpsFrames = 0;
		}
		while (acc >= dt)
		{
			glm::vec3 wind(6.0f + 3.0f * sin(now * 0.7f), 0.0f, 1.5f * sin(now * 1.9f));   // gusts
			StepCloth(particles, links, indices, dt, wind, -1, glm::vec3(0.0f));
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
