#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>

#include <cstddef>   // offsetof
#include <string>

#include <vector>
#include <cstdint>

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

    // ---- 단면 표시용 셰이더 ----
    // VBO 없이 gl_VertexID만으로 화면을 덮는 삼각형 하나를 만든다.
    // id 0 → (0,0), id 1 → (2,0), id 2 → (0,2)  ⇒ NDC (-1,-1), (3,-1), (-1,3)
    // 화면 밖으로 나간 부분은 클리핑되고, 보이는 영역의 uv는 정확히 0~1이 된다.
    const char* sliceVertexShaderSource =
        "#version 450 core\n"
        "out vec2 vUV;\n"
        "void main()\n"
        "{\n"
        "   vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
        "   vUV = p;\n"
        "   gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
        "}\0";

    const char* sliceFragmentShaderSource =
        "#version 450 core\n"
        "in vec2 vUV;\n"
        "layout (binding = 0)  uniform sampler3D uVolume;\n"   // 텍스처 유닛 0
        "layout (location = 0) uniform float uSliceZ;\n"       // 0~1, 단면 위치
        "layout (location = 0) out vec4 outColor;\n"
        "void main()\n"
        "{\n"
        "   float v = texture(uVolume, vec3(vUV, uSliceZ)).r;\n" // R16 → 0~1 정규화 값
        "   outColor = vec4(vec3(v * 20.0), 1.0);\n"             // 3000/65535*20 ≈ 0.92
        "}\0";

    // ---- 절차적 볼륨: 중심에 구가 있는 n^3 볼륨 ----
    std::vector<uint16_t> makeSphereVolume(int n, float radius, uint16_t inside)
    {
        std::vector<uint16_t> data(static_cast<size_t>(n) * n * n, 0);
        const float c = n * 0.5f;
        for (int z = 0; z < n; ++z)
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x) {
                    // 복셀 중심 좌표 기준으로 거리 계산
                    float dx = x + 0.5f - c, dy = y + 0.5f - c, dz = z + 0.5f - c;
                    if (dx * dx + dy * dy + dz * dz < radius * radius)
                        data[x + y * n + z * n * n] = inside;   // x가 가장 빠르게 변함
                }
        return data;
    }

    // ---- DSA로 3D 텍스처 생성 + 업로드 ----
    GLuint createVolumeTexture(const std::vector<uint16_t>& data, int w, int h, int d)
    {
        GLuint tex = 0;
        glCreateTextures(GL_TEXTURE_3D, 1, &tex);                  // 생성 시 타입 확정

        glTextureStorage3D(tex, 1, GL_R16, w, h, d);               // immutable: 레벨 1개, sized 포맷

        glPixelStorei(GL_UNPACK_ALIGNMENT, 2);                     // 16비트 데이터, 행 정렬 2바이트
        glTextureSubImage3D(tex, 0,                                // level 0
            0, 0, 0,                               // 오프셋 x, y, z
            w, h, d,                               // 크기
            GL_RED, GL_UNSIGNED_SHORT,             // CPU 데이터의 형식
            data.data());

        glTextureParameteri(tex, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(tex, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(tex, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTextureParameteri(tex, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        glTextureParameteri(tex, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_BORDER);
        const float border[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        glTextureParameterfv(tex, GL_TEXTURE_BORDER_COLOR, border); // 볼륨 밖 = 0
        return tex;
    }

    // ---- 업로드 검증: 복셀 하나를 GPU에서 다시 읽기 ----
    uint16_t readVoxel(GLuint tex, int x, int y, int z)
    {
        uint16_t v = 0xFFFF;                                       // 읽기 실패를 구분하려고 초기값을 다르게
        glPixelStorei(GL_PACK_ALIGNMENT, 2);                       // 읽을 때는 PACK 쪽 정렬
        glGetTextureSubImage(tex, 0, x, y, z, 1, 1, 1,
            GL_RED, GL_UNSIGNED_SHORT, sizeof(v), &v);
        return v;
    }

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

		const char* sType;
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

        const char* sSeverity;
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
        GLint major = 0, minor = 0, profileMask = 0, flags = 0, max3D = 0;
        glGetIntegerv(GL_MAJOR_VERSION, &major);
        glGetIntegerv(GL_MINOR_VERSION, &minor);
        glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profileMask);
        glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
        glGetIntegerv(GL_MAX_3D_TEXTURE_SIZE, &max3D);

        std::printf("GLFW     : %s\n", glfwGetVersionString());
        std::printf("Vendor   : %s\n", glString(GL_VENDOR));
        std::printf("Renderer : %s\n", glString(GL_RENDERER));
        std::printf("Version  : %s\n", glString(GL_VERSION));
        std::printf("GLSL     : %s\n", glString(GL_SHADING_LANGUAGE_VERSION));
        std::printf("Context  : %d.%d %s\n", major, minor,
            (profileMask & GL_CONTEXT_CORE_PROFILE_BIT) ? "core" : "compatibility");
        std::printf("Debug    : %s\n",
            (flags & GL_CONTEXT_FLAG_DEBUG_BIT) ? "on" : "off");
        std::printf("Max 3D   : %d\n", max3D);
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
    //glGenVertexArrays(1, &VAO);
    //glBindVertexArray(VAO);                     // 이후 attribute 설정이 이 VAO에 기록됨

    //glGenBuffers(1, &VBO);
    //glBindBuffer(GL_ARRAY_BUFFER, VBO);
    //glBufferData(GL_ARRAY_BUFFER, sizeof(kTriangle), kTriangle, GL_STATIC_DRAW);

    //// attribute 0: 위치 (float 2개)
    //glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, x)));
    //glEnableVertexAttribArray(0);

    //// attribute 1: 색 (float 3개)
    //glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, r)));
    //glEnableVertexAttribArray(1);

    //glBindVertexArray(0);

    glCreateVertexArrays(1, &VAO);
    glCreateBuffers(1, &VBO);

    glNamedBufferStorage(VBO, sizeof(kTriangle), kTriangle, 0);

    // 슬롯 0에 VBO 연결 (버퍼, 시작 오프셋, stride는 슬롯 단위로 지정)
    glVertexArrayVertexBuffer(VAO, /*binding*/0, VBO, 0, sizeof(Vertex));

    // 속성 0 (aPos): 모양 정의 → 슬롯 0에서 읽기
    glEnableVertexArrayAttrib(VAO, /*attrib*/0);
    glVertexArrayAttribFormat(VAO, 0, 2, GL_FLOAT, GL_FALSE, offsetof(Vertex, x));
    glVertexArrayAttribBinding(VAO, /*attrib*/0, /*binding*/0);

    // 속성 1 (aColor): 색상 정의 → 같은 슬롯 0에서 읽기
    glEnableVertexArrayAttrib(VAO, 1);
    glVertexArrayAttribFormat(VAO, 1, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, r));
    glVertexArrayAttribBinding(VAO, 1, 0);

    // ---- 3D 텍스처 ----
    constexpr int kVolSize = 64;
    std::vector<uint16_t> volume = makeSphereVolume(kVolSize, 20.0f, 3000);
    GLuint volumeTex = createVolumeTexture(volume, kVolSize, kVolSize, kVolSize);

    std::printf("Voxel(32,32,32) = %u (expected 3000)\n", readVoxel(volumeTex, 32, 32, 32));
    std::printf("Voxel( 0, 0, 0) = %u (expected 0)\n", readVoxel(volumeTex, 0, 0, 0));

    GLuint sliceProgram = createProgram(sliceVertexShaderSource, sliceFragmentShaderSource);
    GLuint emptyVAO = 0;
    glCreateVertexArrays(1, &emptyVAO);    // 속성은 없지만 core에서는 VAO 바인드가 필수
    float sliceZ = 0.5f;

    // Render Loop
    while (!glfwWindowShouldClose(window)) {    // 창을 닫으라는 지시 확인
        glfwPollEvents();   // 이벤트 발생 여부 확인, 창 상태 갱신, 콜백 호출
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)      // ESC 버튼을 눌렀을 경우 다음 프레임에서 창 종료
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        // 컬러 버퍼 Clear (배경 컬러 설정)
        glClearColor(0.10f, 0.12f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // 위/아래 화살표로 단면 위치 이동
        if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) sliceZ += 0.005f;
        if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) sliceZ -= 0.005f;
        sliceZ = sliceZ < 0.0f ? 0.0f : (sliceZ > 1.0f ? 1.0f : sliceZ);

        // 단면 먼저 (화면 전체)
        glUseProgram(sliceProgram);
        glProgramUniform1f(sliceProgram, 0, sliceZ);   // location 0, 바인드 없이 설정
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_3D, volumeTex);
        glBindVertexArray(emptyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glUseProgram(shaderProgram);
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // Front Buffer와 Back Buffer를 교체
        glfwSwapBuffers(window);
    }

    glDeleteVertexArrays(1, &emptyVAO);
    glDeleteProgram(sliceProgram);
    glDeleteTextures(1, &volumeTex);

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteProgram(shaderProgram);

    glfwDestroyWindow(window);
    glfwTerminate();    // GLFW가 할당한 리소스 모두 해제
    return EXIT_SUCCESS;
}