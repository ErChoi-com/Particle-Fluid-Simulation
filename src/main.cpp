// particle fluid simulation

#include <stdio.h>
#include <iostream> // helps to use console
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <windows.h>

const char *vertexShaderSource = "#version 330 core\n"
    "layout(location = 0) in vec3 aPos;\n"
    "void main()\n"
    "{\n"
    "    gl_Position = vec4(aPos.x, aPos.y, aPos.z, 1.0);\n"
    "}\0";


void display() {
    glClear(GL_COLOR_BUFFER_BIT);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
    // Changes the rendering area whenever the window is changed
}

void processInput(GLFWwindow *window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, true);
        // if the escape key is pressed then the window closes
    }
}

// draw each particle in simulation
class Object {
    GLuint VBO, VAO;
    int vertexCount;
    glm::vec3 position =  glm::vec3(200, 100, 300);
    glm::vec3 velocity = glm::vec3(0,0,0);
    glm::vec3 acceleration = glm::vec3(0,0,0);
    glm::vec3 color = glm::vec3(0,0,0);

    float mass;
    float radius;

    Object(glm::vec3 position, float mass, float radius, glm::vec3 color) {
        this->mass = mass;
        this->radius = radius;
        this->position = position;
        this->color = color;

    }


}

int main() {
    

}

/*
glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);  // essentially makes version 3.3
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE); // for no compatability errors, for above version 3.3

    GLFWwindow* window = glfwCreateWindow(800, 600, "Cloth Simulation", NULL, NULL);
    if (!window) {
        std::cout << "The window could not be made." << std::endl;
        glfwTerminate();
        return -1; //ended with error

    }
    glfwMakeContextCurrent(window); //current context attach tuah window

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glViewport(0, 0, 800, 600); //sets the viewport to the size of the window, viewport and window are diff
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    while (!glfwWindowShouldClose(window)) {
        // how it works
        /*input  |
                 |
                \/      */ /*
        processInput(window);

        //the process for rendering here
        float triangleVertices[] = {
        -0.5f, -0.5f, 0.0f,
        0.5f, -0.5f, 0.0f,
        0.0f, 0.5f, 0.0f
        };

        unsigned int VBO;
        glGenBuffers(1, &VBO);

        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(triangleVertices), triangleVertices, GL_STATIC_DRAW);
        /* buffer type, size of data, data to send, how graphics manage data */

        // check and call events then swap the buffers
        // glClearColor(0.2f, 0.3f, 0.3f, 1.0f) cites a specific color 
        // rgb + alpha values
        // glClear(GL_COLOR_BUFFER_BIT) takes the color buffer from above and 
/*
        glfwPollEvents();
        glfwSwapBuffers(window); //swap the current frame's buffer color info with next frame's color info
         //check if events such as keyboard or mouse is being triggered
    }

    Sleep(3000);
    glfwTerminate(); //terminates the GLFW library
    return 0; //ended unsuccessfully
    */