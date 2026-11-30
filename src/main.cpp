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

    glEnable(0xFFFF);
    // Render Loop
    while (!glfwWindowShouldClose(window)) {    // 창을 닫으라는 지시 확인
        glfwPollEvents();   // 이벤트 발생 여부 확인, 창 상태 갱신, 콜백 호출
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)      // ESC 버튼을 눌렀을 경우 다음 프레임에서 창 종료
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        // 컬러 버퍼 Clear (배경 컬러 설정)
        glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // Front Buffer와 Back Buffer를 교체
        glfwSwapBuffers(window);
    }

    glfwDestroyWindow(window);
    glfwTerminate();    // GLFW가 할당한 리소스 모두 해제
    return EXIT_SUCCESS;
}