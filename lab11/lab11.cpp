#include <GL/glew.h>
#include <SFML/Window.hpp>
#include <iostream>
#include <cmath>
#include <cstddef>
#include <stdexcept>

// Каждая вершина содержит координаты и цвет RGB.
struct Vertex
{
    GLfloat x, y;
    GLfloat r, g, b;
};

// Вершинный шейдер: положение и цвет вершины.
const char* VertexShaderSource = R"(
#version 330 core
layout(location = 0) in vec2 coord;
layout(location = 1) in vec3 vertexColor;
out vec3 vColor;

void main()
{
    gl_Position = vec4(coord, 0.0, 1.0);
    vColor = vertexColor;
}
)";

// Задание 2: цвет задан константой в шейдере.
const char* ConstantFragmentSource = R"(
#version 330 core
out vec4 color;
void main()
{
    color = vec4(0.16, 0.80, 0.40, 1.0);
}
)";

// Задание 3: цвет передаётся из C++ через uniform.
const char* UniformFragmentSource = R"(
#version 330 core
uniform vec3 uColor;
out vec4 color;
void main()
{
    color = vec4(uColor, 1.0);
}
)";

// Задание 4: получаем интерполированный цвет вершины.
const char* GradientFragmentSource = R"(
#version 330 core
in vec3 vColor;
out vec4 color;
void main()
{
    color = vec4(vColor, 1.0);
}
)";

GLuint Program[3] = { 0, 0, 0 };
GLuint VBO = 0;
GLint UniformColor = -1;
int mode = 0;

// Компиляция одного шейдера и проверка ошибок.
GLuint CompileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[4096] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        glDeleteShader(shader);
        throw std::runtime_error(log);
    }
    return shader;
}

// Собираем вершинный и фрагментный шейдеры в программу.
GLuint CreateProgram(const char* fragmentSource)
{
    GLuint vShader = CompileShader(GL_VERTEX_SHADER, VertexShaderSource);
    GLuint fShader;
    try
    {
        fShader = CompileShader(GL_FRAGMENT_SHADER, fragmentSource);
    }
    catch (...)
    {
        glDeleteShader(vShader);
        throw;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vShader);
    glAttachShader(program, fShader);
    glLinkProgram(program);

    glDeleteShader(vShader);
    glDeleteShader(fShader);

    GLint ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[4096] = {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        glDeleteProgram(program);
        throw std::runtime_error(log);
    }
    return program;
}

void InitShader()
{
    Program[0] = CreateProgram(ConstantFragmentSource);
    Program[1] = CreateProgram(UniformFragmentSource);
    Program[2] = CreateProgram(GradientFragmentSource);
    UniformColor = glGetUniformLocation(Program[1], "uColor");
    if (UniformColor == -1)
        throw std::runtime_error("Uniform uColor not found");
}

// Задание 1: создаём три фигуры.
void InitVBO()
{
    // В окне 900 x 600 один шаг по X занимает больше пикселей,
    // чем по Y. Множитель 600/900 сохраняет пропорции фигур.
    const float k = 600.0f / 900.0f;
    const float pi = 3.14159265358979323846f;

    // Четырёхугольник: 4 вершины, GL_TRIANGLE_STRIP.
    Vertex vertices[20] =
    {
        // x, y,                    r, g, b
        {-0.65f - 0.34f * k, -0.34f, 1, 0, 0}, // нижняя левая
        {-0.65f - 0.34f * k,  0.34f, 1, 1, 0}, // верхняя левая
        {-0.65f + 0.34f * k, -0.34f, 0, 0, 1}, // нижняя правая
        {-0.65f + 0.34f * k,  0.34f, 0, 1, 0}, // верхняя правая

        // Веер: 7 вершин, GL_TRIANGLE_FAN.
        {0, -0.25f, 1, 1, 1} // общая вершина всех треугольников
    };

    // Шесть вершин на дуге веера (пять треугольников).
    const float fanColors[6][3] =
    {
        {1, 0, 0}, {1, 0.6f, 0}, {1, 1, 0},
        {0, 1, 0}, {0, 1, 1}, {0, 0, 1}
    };
    for (int i = 0; i < 6; ++i)
    {
        float angle = (160.0f - 28.0f * i) * pi / 180.0f;
        vertices[5 + i] = Vertex{
            0.54f * k * std::cos(angle),
            -0.25f + 0.54f * std::sin(angle),
            fanColors[i][0], fanColors[i][1], fanColors[i][2]
        };
    }

    // Правильный пятиугольник: 5 точек на окружности.
    // Угол между соседними вершинами равен 360 / 5 = 72 градуса.
    Vertex pentagon[5];
    const float pentColors[5][3] =
    {
        {1, 0, 0}, {1, 1, 0}, {0, 1, 0},
        {0, 0, 1}, {1, 0, 1}
    };
    for (int i = 0; i < 5; ++i)
    {
        float angle = (90.0f - 72.0f * i) * pi / 180.0f;
        pentagon[i] = Vertex{
            0.65f + 0.38f * k * std::cos(angle),
            0.38f * std::sin(angle),
            pentColors[i][0], pentColors[i][1], pentColors[i][2]
        };
    }

    // Разбиваем пятиугольник на три треугольника.
    // 9 записей, но только 5 разных геометрических вершин.
    const int indices[9] = { 0, 1, 2, 0, 2, 3, 0, 3, 4 };
    for (int i = 0; i < 9; ++i)
        vertices[11 + i] = pentagon[indices[i]];

    // Загружаем все 20 вершин в один VBO.
    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Draw()
{
    // Выбираем программу в зависимости от способа закрашивания.
    glUseProgram(Program[mode]);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    // Атрибут 0: две координаты x, y.
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE,
        sizeof(Vertex), reinterpret_cast<const void*>(offsetof(Vertex, x)));

    // Атрибут 1: три компоненты цвета r, g, b.
    // Он нужен только для градиентного закрашивания.
    if (mode == 2)
    {
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE,
            sizeof(Vertex), reinterpret_cast<const void*>(offsetof(Vertex, r)));
    }

    // Четырёхугольник (вершины 0–3).
    if (mode == 1) glUniform3f(UniformColor, 0.95f, 0.30f, 0.30f);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    // Веер (вершины 4–10).
    if (mode == 1) glUniform3f(UniformColor, 0.27f, 0.55f, 0.97f);
    glDrawArrays(GL_TRIANGLE_FAN, 4, 7);

    // Правильный пятиугольник (вершины 11–19).
    if (mode == 1) glUniform3f(UniformColor, 0.94f, 0.72f, 0.23f);
    glDrawArrays(GL_TRIANGLES, 11, 9);

    if (mode == 2) glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
}

// Сохраняем пропорции при изменении размера окна.
void Resize(unsigned int width, unsigned int height)
{
    if (width == 0 || height == 0) return;
    int w = static_cast<int>(width);
    int h = static_cast<int>(height);
    if (w / 1.5f > h) w = static_cast<int>(h * 1.5f);
    else h = static_cast<int>(w / 1.5f);
    glViewport((static_cast<int>(width) - w) / 2,
        (static_cast<int>(height) - h) / 2, w, h);
}

void Release()
{
    glUseProgram(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDeleteBuffers(1, &VBO);
    for (int i = 0; i < 3; ++i)
        if (Program[i] != 0) glDeleteProgram(Program[i]);
}

int main()
{
    // SFML 3.x. Запрашиваем контекст OpenGL 3.3 compatibility,
    // поскольку используем VBO без VAO, как в лабораторной 10.
    sf::ContextSettings settings{};
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    sf::Window window(sf::VideoMode({ 900u, 600u }), "Lab 11 | 1: Constant",
        sf::Style::Default, sf::State::Windowed, settings);
    window.setActive(true);
    window.setVerticalSyncEnabled(true);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 / GLEW initialization failed\n";
        return 1;
    }
    GLint profile = 0;
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    if (!(profile & GL_CONTEXT_COMPATIBILITY_PROFILE_BIT))
    {
        std::cerr << "A compatibility context is required for VBO without VAO.\n";
        return 1;
    }

    try
    {
        InitShader();
        InitVBO();
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        Release();
        return 1;
    }

    glClearColor(0.08f, 0.09f, 0.12f, 1.0f);
    Resize(window.getSize().x, window.getSize().y);
    std::cout << "1 - Constant, 2 - Uniform, 3 - Gradient, Esc - Exit\n";
    const char* titles[3] = {
        "Lab 11 | 1: Constant", "Lab 11 | 2: Uniform", "Lab 11 | 3: Gradient"
    };

    // Не закрываем контекст до освобождения ресурсов OpenGL.
    bool running = true;
    while (running && window.isOpen())
    {
        while (const auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>()) running = false;
            else if (const auto* resized = event->getIf<sf::Event::Resized>())
                Resize(resized->size.x, resized->size.y);
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                if (key->code == sf::Keyboard::Key::Escape) running = false;
                else if (key->code == sf::Keyboard::Key::Num1) mode = 0;
                else if (key->code == sf::Keyboard::Key::Num2) mode = 1;
                else if (key->code == sf::Keyboard::Key::Num3) mode = 2;
                window.setTitle(titles[mode]);
            }
        }
        if (!running) break;
        glClear(GL_COLOR_BUFFER_BIT);
        Draw();
        window.display();
    }

    Release();
    window.close();
    return 0;
}
