#define NOMINMAX
#include <GL/glew.h>
#include <SFML/Window.hpp>
#include <SFML/System.hpp>
#include <iostream>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <string>
#include <iomanip>
#include <sstream>

// Laboratory 12. SFML 3, GLEW, C++17, OpenGL 3.3 compatibility.
// All vertex coordinates, RGB colors and UV coordinates are stored in VBOs.
struct Vertex {
    GLfloat x, y, z;
    GLfloat r, g, b;
    GLfloat u, v;
};

struct Mesh {
    GLuint VBO = 0;
    GLsizei count = 0;
    GLenum primitive = GL_TRIANGLES;
};

GLuint Program = 0;
GLuint textures[2] = {};
Mesh tetrahedron, cube, circle;

GLint UMode, UOffset, UScale, UAspect, UColorMix, UTextureMix;
int mode = 1;
float tx = 0.0f, ty = 0.0f, tz = 0.0f;
float scaleX = 1.0f, scaleY = 1.0f;
float colorMix = 0.5f, textureMix = 0.5f;

const char* VertexShaderSource = R"(
#version 330 core
layout(location = 0) in vec3 coord;
layout(location = 1) in vec3 vertexColor;
layout(location = 2) in vec2 texCoord;

uniform int uMode;
uniform vec3 uOffset;
uniform vec2 uScale;
uniform vec2 uAspect;

out vec3 vColor;
out vec2 vUV;

void main() {
    vColor = vertexColor;
    vUV = texCoord;

    if (uMode == 4) {
        // Independent scaling of the circle along X and Y.
        gl_Position = vec4(coord.xy * uScale * uAspect, 0.0, 1.0);
    } else {
        // Fixed rotations around Y (35 degrees) and X (25 degrees).
        // They make several faces visible simultaneously.
        float cy = cos(radians(35.0));
        float sy = sin(radians(35.0));
        float cx = cos(radians(25.0));
        float sx = sin(radians(25.0));
        vec3 p = vec3(cy * coord.x + sy * coord.z,
                      coord.y,
                     -sy * coord.x + cy * coord.z);
        p = vec3(p.x, cx * p.y - sx * p.z, sx * p.y + cx * p.z);

        // The tetrahedron moves along the world axes.
        if (uMode == 1)
            p += uOffset;

        // Perspective projection: movement along Z changes apparent size.
        float d = 3.0 - p.z;
        float n = 0.1;
        float f = 20.0;
        float clipZ = (f + n) / (f - n) * d - 2.0 * f * n / (f - n);
        gl_Position = vec4(p.xy * 2.0 * uAspect, clipZ, d);
    }
}
)";

const char* FragShaderSource = R"(
#version 330 core
in vec3 vColor;
in vec2 vUV;

uniform int uMode;
uniform float uColorMix;
uniform float uTextureMix;
uniform sampler2D texture1;
uniform sampler2D texture2;

out vec4 color;

void main() {
    if (uMode == 2) {
        vec4 t = texture(texture1, vUV);
        // 0: texture only; 1: texture multiplied by vertex color.
        color = mix(t, t * vec4(vColor, 1.0), uColorMix);
    } else if (uMode == 3) {
        vec4 t1 = texture(texture1, vUV);
        vec4 t2 = texture(texture2, vUV);
        color = mix(t1, t2, uTextureMix);
    } else {
        // Rasterization interpolates the vertex colors automatically.
        color = vec4(vColor, 1.0);
    }
}
)";

GLuint CompileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool InitShader() {
    GLuint vs = CompileShader(GL_VERTEX_SHADER, VertexShaderSource);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, FragShaderSource);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return false;
    }
    Program = glCreateProgram();
    glAttachShader(Program, vs);
    glAttachShader(Program, fs);
    glLinkProgram(Program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = GL_FALSE;
    glGetProgramiv(Program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096] = {};
        glGetProgramInfoLog(Program, sizeof(log), nullptr, log);
        std::cerr << log << '\n';
        return false;
    }
    UMode = glGetUniformLocation(Program, "uMode");
    UOffset = glGetUniformLocation(Program, "uOffset");
    UScale = glGetUniformLocation(Program, "uScale");
    UAspect = glGetUniformLocation(Program, "uAspect");
    UColorMix = glGetUniformLocation(Program, "uColorMix");
    UTextureMix = glGetUniformLocation(Program, "uTextureMix");

    glUseProgram(Program);
    // Samplers refer to texture units 0 and 1, not texture object IDs.
    glUniform1i(glGetUniformLocation(Program, "texture1"), 0);
    glUniform1i(glGetUniformLocation(Program, "texture2"), 1);
    glUseProgram(0);
    return true;
}

void UploadMesh(Mesh& mesh, const std::vector<Vertex>& vertices,
                GLenum primitive = GL_TRIANGLES) {
    mesh.count = static_cast<GLsizei>(vertices.size());
    mesh.primitive = primitive;
    glGenBuffers(1, &mesh.VBO);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.VBO);
    glBufferData(GL_ARRAY_BUFFER,
                 vertices.size() * sizeof(Vertex),
                 vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// Task 1: four triangular faces, four differently colored corners.
void InitTetrahedron() {
    const Vertex a = { 0.00f,  0.83f,  0.00f, 1, 0, 0, 0, 0};
    const Vertex b = {-0.78f, -0.28f,  0.45f, 0, 1, 0, 0, 0};
    const Vertex c = { 0.78f, -0.28f,  0.45f, 0, 0, 1, 0, 0};
    const Vertex d = { 0.00f, -0.28f, -0.90f, 1, 1, 0, 0, 0};
    UploadMesh(tetrahedron, {a,b,c, a,c,d, a,d,b, b,d,c});
}

// Tasks 2 and 3: 6 faces, 2 triangles per face, 36 vertices.
void InitCube() {
    const float h = 0.62f;
    const Vertex corners[8] = {
        {-h,-h,-h, 1.0f,0.2f,0.2f, 0,0},
        { h,-h,-h, 0.2f,1.0f,0.2f, 0,0},
        { h, h,-h, 0.2f,0.4f,1.0f, 0,0},
        {-h, h,-h, 1.0f,1.0f,0.2f, 0,0},
        {-h,-h, h, 1.0f,0.3f,1.0f, 0,0},
        { h,-h, h, 0.2f,1.0f,1.0f, 0,0},
        { h, h, h, 1.0f,0.6f,0.2f, 0,0},
        {-h, h, h, 0.7f,0.3f,1.0f, 0,0}
    };
    std::vector<Vertex> vertices;
    auto face = [&](int a, int b, int c, int d) {
        Vertex p = corners[a], q = corners[b], r = corners[c], s = corners[d];
        p.u = 0; p.v = 0;
        q.u = 1; q.v = 0;
        r.u = 1; r.v = 1;
        s.u = 0; s.v = 1;
        vertices.insert(vertices.end(), {p,q,r, p,r,s});
    };
    face(4,5,6,7); // front
    face(1,0,3,2); // back
    face(0,4,7,3); // left
    face(5,1,2,6); // right
    face(7,6,2,3); // top
    face(0,1,5,4); // bottom
    UploadMesh(cube, vertices);
}

// Hue in [0,1), Saturation = Value = 1.
std::array<float, 3> HueToRGB(float hue) {
    float h = (hue - std::floor(hue)) * 6.0f;
    int sector = static_cast<int>(h);
    float f = h - sector;
    switch (sector) {
        case 0: return {1, f, 0};
        case 1: return {1-f, 1, 0};
        case 2: return {0, 1, f};
        case 3: return {0, 1-f, 1};
        case 4: return {f, 0, 1};
        default: return {1, 0, 1-f};
    }
}

// Task 4: a triangle fan, white center and full Hue spectrum at the rim.
void InitCircle() {
    const int N = 180;
    const float pi = 3.14159265358979323846f;
    const float radius = 0.65f;
    std::vector<Vertex> vertices;
    vertices.push_back({0,0,0, 1,1,1, 0,0});
    for (int i = 0; i <= N; ++i) {
        float hue = static_cast<float>(i) / N;
        float angle = 2.0f * pi * hue;
        auto rgb = HueToRGB(hue);
        vertices.push_back({radius * std::cos(angle), radius * std::sin(angle), 0,
                            rgb[0], rgb[1], rgb[2], 0, 0});
    }
    UploadMesh(circle, vertices, GL_TRIANGLE_FAN);
}

void InitVBO() {
    InitTetrahedron();
    InitCube();
    InitCircle();
}

// Two independent 2D textures. No external image files are required.
void InitTextures() {
    const int N = 256;
    std::vector<unsigned char> pixels(N * N * 4);
    glGenTextures(2, textures);
    for (int t = 0; t < 2; ++t) {
        for (int y = 0; y < N; ++y) {
            for (int x = 0; x < N; ++x) {
                int i = (y * N + x) * 4;
                if (t == 0) {
                    bool light = ((x / 32 + y / 32) % 2 == 0);
                    pixels[i]     = light ? 245 : 70;
                    pixels[i + 1] = light ? 245 : 115;
                    pixels[i + 2] = light ? 230 : 190;
                } else {
                    int row = y / 32;
                    int bx = (x + (row % 2) * 32) % 64;
                    bool mortar = (bx < 3 || y % 32 < 3);
                    int shade = ((x / 64 + row) % 3) * 12;
                    pixels[i]     = mortar ? 230 : static_cast<unsigned char>(190 + shade);
                    pixels[i + 1] = mortar ? 220 : static_cast<unsigned char>(75 + shade);
                    pixels[i + 2] = mortar ? 205 : 40;
                }
                pixels[i + 3] = 255;
            }
        }
        glBindTexture(GL_TEXTURE_2D, textures[t]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, N, N, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool Init() {
    if (!InitShader()) return false;
    InitVBO();
    InitTextures();
    glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    return glGetError() == GL_NO_ERROR;
}

void Draw(unsigned int width, unsigned int height) {
    if (width == 0 || height == 0) return;
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(Program);

    // Values controlled by the keyboard are sent through uniforms.
    glUniform1i(UMode, mode);
    glUniform3f(UOffset, tx, ty, tz);
    glUniform2f(UScale, scaleX, scaleY);
    glUniform1f(UColorMix, colorMix);
    glUniform1f(UTextureMix, textureMix);
    float w = static_cast<float>(width), h = static_cast<float>(height);
    glUniform2f(UAspect, std::min(1.0f, h/w), std::min(1.0f, w/h));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textures[0]);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, textures[1]);

    const Mesh& mesh = mode == 1 ? tetrahedron : (mode == 4 ? circle : cube);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.VBO);

    // Interleaved VBO: x y z | r g b | u v.
    // Like lab 11, this uses the default compatibility context, without a VAO.
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, x)));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, r)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, u)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);

    if (mode == 4) glDisable(GL_DEPTH_TEST);
    else glEnable(GL_DEPTH_TEST);
    glDrawArrays(mesh.primitive, 0, mesh.count);
    glEnable(GL_DEPTH_TEST);

    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void Release() {
    glDeleteBuffers(1, &tetrahedron.VBO);
    glDeleteBuffers(1, &cube.VBO);
    glDeleteBuffers(1, &circle.VBO);
    glDeleteTextures(2, textures);
    glDeleteProgram(Program);
}

void KeyboardControl(float dt) {
    using Key = sf::Keyboard::Key;
    auto pressed = [](Key key) { return sf::Keyboard::isKeyPressed(key); };
    float move = 0.9f * dt;
    float change = 0.65f * dt;
    if (mode == 1) {
        if (pressed(Key::Left))  tx -= move;
        if (pressed(Key::Right)) tx += move;
        if (pressed(Key::Down))  ty -= move;
        if (pressed(Key::Up))    ty += move;
        if (pressed(Key::Q))     tz -= move;
        if (pressed(Key::E))     tz += move;
        // Keep the entire object in front of the camera.
        tz = std::clamp(tz, -2.0f, 1.2f);
    } else if (mode == 2) {
        if (pressed(Key::Left))  colorMix -= change;
        if (pressed(Key::Right)) colorMix += change;
        colorMix = std::clamp(colorMix, 0.0f, 1.0f);
    } else if (mode == 3) {
        if (pressed(Key::Left))  textureMix -= change;
        if (pressed(Key::Right)) textureMix += change;
        textureMix = std::clamp(textureMix, 0.0f, 1.0f);
    } else if (mode == 4) {
        if (pressed(Key::Left))  scaleX -= change;
        if (pressed(Key::Right)) scaleX += change;
        if (pressed(Key::Down))  scaleY -= change;
        if (pressed(Key::Up))    scaleY += change;
        scaleX = std::clamp(scaleX, 0.15f, 1.5f);
        scaleY = std::clamp(scaleY, 0.15f, 1.5f);
    }
}

std::string Title() {
    std::ostringstream s;
    s << std::fixed << std::setprecision(2) << "Lab 12 | 1-4 | ";
    switch (mode) {
        case 1: s << "Tetrahedron | Arrows: X/Y, Q/E: Z"; break;
        case 2: s << "Texture + color | Left/Right: " << colorMix; break;
        case 3: s << "Two textures | Left/Right: " << textureMix; break;
        case 4: s << "HSV circle | Left/Right: X=" << scaleX
                  << " | Down/Up: Y=" << scaleY; break;
    }
    return s.str();
}

int main() {
    sf::ContextSettings settings;
    settings.depthBits = 24;
    settings.majorVersion = 3;
    settings.minorVersion = 3;
    settings.attributeFlags = sf::ContextSettings::Default;

    sf::Window window(sf::VideoMode({900u, 700u}), "Lab 12",
                      sf::Style::Default, sf::State::Windowed, settings);
    window.setActive(true);
    window.setVerticalSyncEnabled(true);
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "GLEW initialization failed\n";
        return 1;
    }
    // Some GLEW versions leave a harmless error after initialization.
    while (glGetError() != GL_NO_ERROR) {}
    GLint profile = 0;
    glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
    if (!(profile & GL_CONTEXT_COMPATIBILITY_PROFILE_BIT)) {
        std::cerr << "OpenGL 3.3 compatibility context is required (no VAO).\n";
        return 1;
    }
    if (!Init()) {
        std::cerr << "OpenGL initialization failed\n";
        Release();
        return 1;
    }

    auto size = window.getSize();
    glViewport(0, 0, size.x, size.y);
    sf::Clock clock;
    bool running = true;
    std::string lastTitle;
    while (running && window.isOpen()) {
        while (const auto event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) running = false;
            if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                size = resized->size;
                glViewport(0, 0, size.x, size.y);
            }
            if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
                using Key = sf::Keyboard::Key;
                if (key->code == Key::Escape) running = false;
                if (key->code == Key::Num1) mode = 1;
                if (key->code == Key::Num2) mode = 2;
                if (key->code == Key::Num3) mode = 3;
                if (key->code == Key::Num4) mode = 4;
            }
        }
        if (!running) break;
        float dt = std::min(clock.restart().asSeconds(), 0.05f);
        if (window.hasFocus()) KeyboardControl(dt);
        std::string title = Title();
        if (title != lastTitle) {
            window.setTitle(title);
            lastTitle = title;
        }
        Draw(size.x, size.y);
        window.display();
    }
    // Free resources before closing the OpenGL context.
    Release();
    window.close();
    return 0;
}
