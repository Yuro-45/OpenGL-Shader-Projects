#include<iostream>
#include<vector>
#include<glad/glad.h>
#include<GLFW/glfw3.h>
#include<glm/glm/glm.hpp>
#include<glm/glm/gtc/matrix_transform.hpp>
#include<glm/glm/gtc/type_ptr.hpp>

#include"ShaderClass.h"
#include"VAO.h"
#include"VBO.h"
#include"EBO.h"
#include"Texture.h"

const int WIDTH = 800;
const int HEIGHT = 800;

bool wireframe = false;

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





int main()
{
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
	gladLoadGL();
	glViewport(0, 0, WIDTH, HEIGHT);
	glEnable(GL_DEPTH_TEST);

	Shader shaderProgram("Resources/Shaders/flag.vert", "Resources/Shaders/flag.frag");

	std::vector<GLfloat> vertices;
	std::vector<GLuint> indices;
	BuildGrid(40, 25, 1.5f, 1.0f, vertices, indices);
	std::vector<GLfloat> renderVerts;   //for rendering: pos + normal + uv
	for (size_t k = 0; k < vertices.size(); k += 5)
	{
		// pos
		renderVerts.push_back(vertices[k]); renderVerts.push_back(vertices[k + 1]); renderVerts.push_back(vertices[k + 2]);
		// normal: flat cloth faces +z for now (Task 2 computes real ones)
		renderVerts.push_back(0.0f); renderVerts.push_back(0.0f); renderVerts.push_back(1.0f);
		// uv
		renderVerts.push_back(vertices[k + 3]); renderVerts.push_back(vertices[k + 4]);
	}
	std::cout << "vertices: " << vertices.size() << "  indices: " << indices.size() << std::endl;

	VAO VAO1;
	VAO1.Bind();
	//VBO VBO1(vertices.data(), vertices.size() * sizeof(GLfloat));
	VBO VBO1(renderVerts.data(), renderVerts.size() * sizeof(GLfloat));
	EBO EBO1(indices.data(), indices.size() * sizeof(GLuint));
	
	VAO1.LinkAttrib(VBO1, 0, 3, GL_FLOAT, 8 * sizeof(float), (void*)0);                   // pos
	VAO1.LinkAttrib(VBO1, 1, 3, GL_FLOAT, 8 * sizeof(float), (void*)(3 * sizeof(float))); // normal
	VAO1.LinkAttrib(VBO1, 2, 2, GL_FLOAT, 8 * sizeof(float), (void*)(6 * sizeof(float))); // uv

	VAO1.Unbind();
	VBO1.Unbind();
	EBO1.Unbind();

	GLuint flagTex = loadTexture("Resources/Textures/flag.jpg");
	shaderProgram.Activate();
	glm::vec3 camPos(0.4f, 0.2f, 2.2f);
	glm::vec3 lightPos(1.5f, 1.5f, 2.0f);
	glm::mat4 view = glm::lookAt(camPos, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	glm::mat4 proj = glm::perspective(glm::radians(45.0f), (float)WIDTH / HEIGHT, 0.1f, 100.0f);

	GLint camMatrixLoc = glGetUniformLocation(shaderProgram.ID, "camMatrix");
	GLint camPosLoc = glGetUniformLocation(shaderProgram.ID, "camPos");
	GLint lightPosLoc = glGetUniformLocation(shaderProgram.ID, "lightPos");


	while (!glfwWindowShouldClose(window))
	{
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

	VAO1.Delete();
	VBO1.Delete();
	EBO1.Delete();
	glDeleteTextures(1, &flagTex);
	shaderProgram.Delete();
	glfwDestroyWindow(window);
	glfwTerminate();
	return 0;

}
