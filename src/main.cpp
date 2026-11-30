#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>

#include <cstddef>   // offsetof
#include <string>

namespace {

    const char* vertexShaderSource =
        "#version 450 core\n"
        "layout (location = 0) in vec3 aPos;\n"
        "layout (location = 1) in vec3 aColor;\n"
        "\n"
        "out vec3 vColor;\n"
        "\n"
        "void main()\n"
        "{\n"
        "   vColor = aColor;\n"
        "   gl_Position = vec4(aPos.x, aPos.y, aPos.z, 1.0);\n"
        "}\0";

    const char* fragmentShaderSource =
        "#version 450 core\n"
        "in vec3 vColor;\n"
        "\n"
        "layout (location = 0) out vec4 outColor;\n"
        "\n"
        "void main()\n"
        "{\n"
        "   outColor = vec4(vColor, 1.0f);\n"
        "}\0";

    struct Vertex
    {
        float x, y;      // 위치 (NDC)
        float r, g, b;   // 색
    };

    const Vertex kTriangle[] = {
        {  0.0f,  0.5f,   1.0f, 0.0f, 0.0f },   // 위: 빨강
        { -0.5f, -0.5f,   0.0f, 1.0f, 0.0f },   // 왼쪽 아래: 초록
        {  0.5f, -0.5f,   0.0f, 0.0f, 1.0f },   // 오른쪽 아래: 파랑
    };

    // ---- 셰이더 컴파일/링크 ----
    GLuint compileShader(GLenum type, const char* source)
    {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            GLint length = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
            std::string log(length > 1 ? length : 1, '\0');
            glGetShaderInfoLog(shader, length, nullptr, log.data());
            std::fprintf(stderr, "[Shader] %s compile failed:\n%s\n",
                type == GL_VERTEX_SHADER ? "vertex" : "fragment", log.c_str());
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }

    GLuint createProgram(const char* vsSource, const char* fsSource)
    {
        GLuint vs = compileShader(GL_VERTEX_SHADER, vsSource);
        GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSource);
        if (!vs || !fs) {
            glDeleteShader(vs);   // 0이면 GL이 무시함
            glDeleteShader(fs);
            return 0;
        }

        GLuint program = glCreateProgram();
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);

        // 링크 후에는 셰이더 객체가 필요 없음 (프로그램이 지워질 때 함께 해제됨)
        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint ok = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            GLint length = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
            std::string log(length > 1 ? length : 1, '\0');
            glGetProgramInfoLog(program, length, nullptr, log.data());
            std::fprintf(stderr, "[Shader] link failed:\n%s\n", log.c_str());
            glDeleteProgram(program);
            return 0;
        }
        return program;
    }

    void glfwErrorCallback(int code, const char* description)
    {
        std::fprintf(stderr, "[GLFW] error %d: %s\n", code, description);
    }

    void framebufferSizeCallback(GLFWwindow* /*window*/, int width, int height)
    {
        glViewport(0, 0, width, height);   // 창 크기가 아닌 픽셀 단위 framebuffer 크기
    }

    void APIENTRY onGlDebugCallback(GLenum source, GLenum type, GLuint id,
                                  GLenum severity, GLsizei /*length*/,
                                  const GLchar* message, const void* /*userParam*/)
    {
        const char* sSource;
        switch (source)
		{
            case GL_DEBUG_SOURCE_API:             sSource = "API";          break;
		    case GL_DEBUG_SOURCE_WINDOW_SYSTEM:   sSource = "WINDOW";       break;
		    case GL_DEBUG_SOURCE_SHADER_COMPILER: sSource = "SHADER";       break;
		    case GL_DEBUG_SOURCE_THIRD_PARTY:     sSource = "THIRD_PARTY";  break;
		    case GL_DEBUG_SOURCE_APPLICATION:     sSource = "APP";          break;
		    case GL_DEBUG_SOURCE_OTHER:           sSource = "OTHER";        break;
			default:                              sSource = "UNKNOWN";
		}

		char* sType;
		switch (type) {
		    case GL_DEBUG_TYPE_ERROR:                   sType = "ERROR";                break;
		    case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:     sType = "DEPRECATED_BEHAVIOR";  break;
		    case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:      sType = "UNDEFINED_BEHAVIOR";   break;
		    case GL_DEBUG_TYPE_PORTABILITY:             sType = "PORTABILITY";          break;
		    case GL_DEBUG_TYPE_PERFORMANCE:             sType = "PERFORMANCE";          break;
		    case GL_DEBUG_TYPE_MARKER:                  sType = "MARKER";               break;
            case GL_DEBUG_TYPE_PUSH_GROUP:              sType = "PUSH_GROUP";           break;
            case GL_DEBUG_TYPE_POP_GROUP:               sType = "POP_GROUP";            break;
            case GL_DEBUG_TYPE_OTHER:                   sType = "OTHER";                break;
		    default:                                    sType = "UNKNOWN";
		}

        char* sSeverity;
        switch (severity) {
            case GL_DEBUG_SEVERITY_HIGH:            sSeverity = "HIGH";         break;
            case GL_DEBUG_SEVERITY_MEDIUM:          sSeverity = "MEDIUM";       break;
            case GL_DEBUG_SEVERITY_LOW:             sSeverity = "LOW";          break;
            case GL_DEBUG_SEVERITY_NOTIFICATION:    sSeverity = "NOTIFICATION"; break;
            default:                                sSeverity = "UNKNOWN";      break;
        }

        std::fprintf(stderr, "[GL][%s][%s][%s] id = %u: %s\n", sSeverity, sSource, sType, id, message);
	}

    GLFWwindow* createWindow(int width, int height, const char* title)
    {
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
        //glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);      // Mac OS Xcode에서 사용 시 있어야 동작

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
    // GLFW 초기화 & 에러 출력 콜백 설정
    glfwSetErrorCallback(glfwErrorCallback);   // glfwInit 실패 원인도 받으려면 먼저 등록
    if (!glfwInit())
        return EXIT_FAILURE;

    // 창 오브젝트 생성
    GLFWwindow* window = createWindow(1280, 720, "MedVolume");
    if (!window) {                             // 4.5 미지원이면 여기서 실패
        glfwTerminate();
        return EXIT_FAILURE;
    }
    // window 컨텍스트를 현재 스레드의 주 컨텍스트로 설정
    glfwMakeContextCurrent(window);

    // GLAD 초기화(함수 포인터 채우기)
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::fprintf(stderr, "Failed to load OpenGL functions\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    // VSync(수직 동기화) On :현재 컨텍스트의 버퍼를 바꾸기 전에 모니터 화면 갱신을 몇번 기다릴지 설정
    // 0 : 제한 없음, 티어링 가능성 높음, GPU를 100% 사용
    // 1 : 모니터 주사율로 프레임 제한, 티어링 없음
    // 2 : 모니터 주사율의 절반
    glfwSwapInterval(1);
    logContextInfo();

    // 디버그 콜백 설정
    GLint flags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    if (flags & GL_CONTEXT_FLAG_DEBUG_BIT)
    {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(onGlDebugCallback, nullptr);
        glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
    }

    // 창 크기 변경 처리 (뷰포트 설정)
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    int fbWidth = 0, fbHeight = 0;
    glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
    glViewport(0, 0, fbWidth, fbHeight);

    GLuint shaderProgram = createProgram(vertexShaderSource, fragmentShaderSource);
    if (!shaderProgram) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    GLuint VAO = 0, VBO = 0;
    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);                     // 이후 attribute 설정이 이 VAO에 기록됨

    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kTriangle), kTriangle, GL_STATIC_DRAW);

    // attribute 0: 위치 (float 2개)
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, x)));
    glEnableVertexAttribArray(0);

    // attribute 1: 색 (float 3개)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, r)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    // Render Loop
    while (!glfwWindowShouldClose(window)) {    // 창을 닫으라는 지시 확인
        glfwPollEvents();   // 이벤트 발생 여부 확인, 창 상태 갱신, 콜백 호출
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)      // ESC 버튼을 눌렀을 경우 다음 프레임에서 창 종료
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        // 컬러 버퍼 Clear (배경 컬러 설정)
        glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(shaderProgram);
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // Front Buffer와 Back Buffer를 교체
        glfwSwapBuffers(window);
    }

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteProgram(shaderProgram);

    glfwDestroyWindow(window);
    glfwTerminate();    // GLFW가 할당한 리소스 모두 해제
    return EXIT_SUCCESS;
}