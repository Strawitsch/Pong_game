#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <cstdlib>
#include <ctime>

struct Vertex { float x, y; float r, g, b, a; };

static const Vertex quadVerts[] = {
    {-1.f, -1.f, 1,1,1,1},
    { 1.f, -1.f, 1,1,1,1},
    { 1.f,  1.f, 1,1,1,1},
    {-1.f, -1.f, 1,1,1,1},
    { 1.f,  1.f, 1,1,1,1},
    {-1.f,  1.f, 1,1,1,1},
};

static GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024]; glGetShaderInfoLog(s, 1024, nullptr, log);
        std::cerr << "Shader error: " << log << "\n";
    }
    return s;
}

static GLuint createProgram(const char* vsPath, const char* fsPath) {
    std::ifstream vf(vsPath), ff(fsPath);
    std::stringstream vs, fs;
    vs << vf.rdbuf(); fs << ff.rdbuf();
    std::string vsrc = vs.str(), fsrc = fs.str();
    std::cout << "VS size: " << vsrc.size() << ", FS size: " << fsrc.size() << "\n";
    GLuint v = compileShader(GL_VERTEX_SHADER, vsrc.c_str());
    GLuint f = compileShader(GL_FRAGMENT_SHADER, fsrc.c_str());
    GLuint p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

struct Paddle { float x, y, w, h, speed; };
struct Ball   { float x, y, vx, vy, size; };

enum class GameState { Playing, Paused, GameOver };

int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* win = glfwCreateWindow(800, 600, "Pong", nullptr, nullptr);
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "GLAD init failed\n"; return -1;
    }

    GLuint program = createProgram("shader.vert", "shader.frag");

    std::cout << "GL_VERSION: " << glGetString(GL_VERSION) << "\n";
    std::cout << "GL_RENDERER: " << glGetString(GL_RENDERER) << "\n";

    if (program == 0) {
        std::cerr << "Program is 0!\n";
        return -1;
    }

    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(2*sizeof(float)));
    glEnableVertexAttribArray(1);

    glfwShowWindow(win);
    glfwFocusWindow(win);

    int fbw, fbh;
    glfwGetFramebufferSize(win, &fbw, &fbh);
    std::cout << "Framebuffer: " << fbw << "x" << fbh << "\n";

    glm::mat4 proj = glm::ortho(0.f, 800.f, 0.f, 600.f);

    const float W = 800, H = 600;
    const int WIN_SCORE = 5;

    Paddle left, right;
    Ball ball;
    int scoreL = 0, scoreR = 0;
    GameState state = GameState::Playing;

    auto resetRound = [&](int direction) {
        ball = { W/2, H/2, 250.f * direction, 180.f * ((std::rand()%2) ? 1.f : -1.f), 12 };
    };

    auto resetGame = [&]() {
        left  = { 30,   H/2 - 50, 15, 100, 400 };
        right = { W-45, H/2 - 50, 15, 100, 400 };
        scoreL = scoreR = 0;
        state = GameState::Playing;
        resetRound((std::rand()%2) ? 1 : -1);
    };

    resetGame();
    std::srand((unsigned)std::time(nullptr));

    const float AI_SPEED_MULT = 0.85f;
    const float AI_DEADZONE   = 10.f;

    auto updateAI = [&](float dt) {
        float targetY = H/2 - right.h/2;
        if (ball.vx > 0) {
            float timeToReach = (right.x - (ball.x + ball.size)) / ball.vx;
            if (timeToReach > 0) {
                float predictedY = ball.y + ball.vy * timeToReach;
                float period = 2.f * (H - ball.size);
                float t = std::fmod(predictedY, period);
                if (t < 0) t += period;
                if (t > H - ball.size) t = period - t;
                predictedY = t;
                targetY = predictedY - right.h/2;
            }
        }
        float diff = targetY - right.y;
        if (std::abs(diff) > AI_DEADZONE) {
            float dir = (diff > 0) ? 1.f : -1.f;
            right.y += dir * right.speed * AI_SPEED_MULT * dt;
        }
        right.y = glm::clamp(right.y, 0.f, H - right.h);
    };

    float lastTime = (float)glfwGetTime();

    struct KeyState { bool space = false, r = false; };
    KeyState keys;

    glfwSetWindowUserPointer(win, &keys);
    glfwSetKeyCallback(win, [](GLFWwindow* w, int key, int, int action, int) {
        if (action != GLFW_PRESS) return;
        auto* k = (KeyState*)glfwGetWindowUserPointer(w);
        if (key == GLFW_KEY_SPACE) k->space = true;
        if (key == GLFW_KEY_R)     k->r = true;
    });

    GLint uProj  = glGetUniformLocation(program, "uProjection");
    GLint uOff   = glGetUniformLocation(program, "uOffset");
    GLint uScale = glGetUniformLocation(program, "uScale");

    std::cout << "uProj=" << uProj << " uOff=" << uOff << " uScale=" << uScale << "\n";

    auto drawRect = [&](float x, float y, float w, float h) {
        float cx = x + w/2, cy = y + h/2;
        glUniform2f(uOff, cx, cy);
        glUniform2f(uScale, w/2, h/2);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    };

    while (!glfwWindowShouldClose(win)) {
        float now = (float)glfwGetTime();
        float dt = now - lastTime;
        lastTime = now;
        if (dt > 0.05f) dt = 0.05f;

        glfwPollEvents();

        if (keys.space) {
            keys.space = false;
            if (state == GameState::Playing)      state = GameState::Paused;
            else if (state == GameState::Paused)  state = GameState::Playing;
            else if (state == GameState::GameOver) resetGame();
        }
        if (keys.r) {
            keys.r = false;
            resetGame();
        }

        if (glfwGetKey(win, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(win, 1);

        if (state == GameState::Playing) {
            if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS) left.y += left.speed * dt;
            if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS) left.y -= left.speed * dt;
            left.y = glm::clamp(left.y, 0.f, H - left.h);

            updateAI(dt);

            ball.x += ball.vx * dt;
            ball.y += ball.vy * dt;

            if (ball.y <= 0)              { ball.y = 0;              ball.vy = -ball.vy; }
            if (ball.y + ball.size >= H)  { ball.y = H - ball.size;  ball.vy = -ball.vy; }

            auto hitPaddle = [&](const Paddle& p) {
                return ball.x < p.x + p.w && ball.x + ball.size > p.x &&
                       ball.y < p.y + p.h && ball.y + ball.size > p.y;
            };
            if (hitPaddle(left) && ball.vx < 0) {
                ball.vx = -ball.vx * 1.05f;
                ball.x = left.x + left.w;
            }
            if (hitPaddle(right) && ball.vx > 0) {
                ball.vx = -ball.vx * 1.05f;
                ball.x = right.x - ball.size;
            }

            if (ball.x + ball.size < 0) {
                scoreR++;
                if (scoreR >= WIN_SCORE) state = GameState::GameOver;
                else resetRound(+1);
            }
            if (ball.x > W) {
                scoreL++;
                if (scoreL >= WIN_SCORE) state = GameState::GameOver;
                else resetRound(-1);
            }
        }

        glViewport(0, 0, (int)W, (int)H);
        glClearColor(0.05f, 0.05f, 0.08f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(program);
        glUniformMatrix4fv(uProj, 1, GL_FALSE, &proj[0][0]);
        glBindVertexArray(vao);

        for (int y = 0; y < H; y += 40)
            drawRect(W/2 - 2, y, 4, 20);

        drawRect(left.x, left.y, left.w, left.h);
        drawRect(right.x, right.y, right.w, right.h);
        drawRect(ball.x, ball.y, ball.size, ball.size);

        if (state == GameState::Paused) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDisable(GL_BLEND);
            drawRect(W/2 - 20, H/2 - 40, 12, 80);
            drawRect(W/2 + 8,  H/2 - 40, 12, 80);
        }

        if (state == GameState::GameOver) {
            drawRect(W/2 - 60, H/2 - 40, 120, 6);
            drawRect(W/2 - 60, H/2 + 34, 120, 6);
            drawRect(W/2 - 60, H/2 - 40, 6, 80);
            drawRect(W/2 + 54, H/2 - 40, 6, 80);
        }

        std::string title = "Pong  |  " + std::to_string(scoreL) + " : " + std::to_string(scoreR);
        if (state == GameState::Paused)   title += "  [PAUSED - Space]";
        if (state == GameState::GameOver) title += "  [GAME OVER - R]";
        glfwSetWindowTitle(win, title.c_str());

        glfwSwapBuffers(win);
    }

    glDeleteProgram(program);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glfwTerminate();
    return 0;
}