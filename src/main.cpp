#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstdlib>

namespace {

    void glfwErrorCallback(int code, const char* description)
    {
        std::fprintf(stderr, "[GLFW] error %d: %s\n", code, description);
    }

    void framebufferSizeCallback(GLFWwindow* /*window*/, int width, int height)
    {
        glViewport(0, 0, width, height);   // 창 크기가 아닌 픽셀 단위 framebuffer 크기
    }

    GLFWwindow* createWindow(int width, int height, const char* title)
    {
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
        return glfwCreateWindow(width, height, title, nullptr, nullptr);
    }

    const char* glString(GLenum name)
    {
        const GLubyte* s = glGetString(name);
        return s ? reinterpret_cast<const char*>(s) : "(null)";
    }

    void logContextInfo()
    {
        GLint major = 0, minor = 0, profileMask = 0, flags = 0;
        glGetIntegerv(GL_MAJOR_VERSION, &major);
        glGetIntegerv(GL_MINOR_VERSION, &minor);
        glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profileMask);
        glGetIntegerv(GL_CONTEXT_FLAGS, &flags);

        std::printf("GLFW     : %s\n", glfwGetVersionString());
        std::printf("Vendor   : %s\n", glString(GL_VENDOR));
        std::printf("Renderer : %s\n", glString(GL_RENDERER));
        std::printf("Version  : %s\n", glString(GL_VERSION));
        std::printf("GLSL     : %s\n", glString(GL_SHADING_LANGUAGE_VERSION));
        std::printf("Context  : %d.%d %s\n", major, minor,
            (profileMask & GL_CONTEXT_CORE_PROFILE_BIT) ? "core" : "compatibility");
        std::printf("Debug    : %s\n",
            (flags & GL_CONTEXT_FLAG_DEBUG_BIT) ? "on" : "off");
    }

} // namespace

int main()
{
    // 에러 출력
    glfwSetErrorCallback(glfwErrorCallback);   // glfwInit 실패 원인도 받으려면 먼저 등록
    if (!glfwInit())
        return EXIT_FAILURE;

    // 창 생성
    GLFWwindow* window = createWindow(1280, 720, "MedVolume");
    if (!window) {                             // 4.5 미지원이면 여기서 실패
        glfwTerminate();
        return EXIT_FAILURE;
    }

    // GL Load
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::fprintf(stderr, "Failed to load OpenGL functions\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    glfwSwapInterval(1);
    logContextInfo();

    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    int fbWidth = 0, fbHeight = 0;
    glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
    glViewport(0, 0, fbWidth, fbHeight);

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glfwSwapBuffers(window);
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_SUCCESS;
}