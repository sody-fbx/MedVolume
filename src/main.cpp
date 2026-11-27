#include <glad/glad.h>
#include <GLFW/glfw3.h>

int main()
{
    if (!glfwInit()) return 1;
    glfwTerminate();
    return 0;
}