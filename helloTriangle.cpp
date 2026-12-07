// ============================================================
// CAP4730 - Assignment 4  (builds on Assignment 3)
//
// Features:
//   1. Perspective projection controls (FOV, near, far)
//   2. Z-buffer visualisation
//   3. Gouraud shading
//   4. Phong shading
//   5. Texture mapping (procedural checkerboard)
//   6. Flat shading (bonus)
//   7. Grid floor overlay (new)
//
// Controls:
//   1/2/3/4/5   = colour / Gouraud / Phong / flat / texture mode
//   B           = toggle z-buffer overlay
//   [ / ]       = decrease / increase FOV by 5 deg
//   , / .       = decrease / increase near plane
//   K / L       = decrease / increase far plane
//   P           = print perspective & z-buffer stats
//   Arrow keys  = translate single object XY
//   W / S       = translate Z
//   A / D       = rotate Y
//   Q / E       = rotate X
//   Z / X       = scale up / down
//   R           = toggle auto-rotate
//   T           = toggle GPU / CPU transform (colour mode only)
//   O           = toggle orbit animation for the two side objects
//   ESC         = quit
// ============================================================

#include <GL/glew.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <numeric>
#include <algorithm>
#include <iomanip>
#include <cmath>
#include <cstring>

// ============================================================
// ~ Constants ~
// ============================================================

const unsigned int SCR_WIDTH  = 800;
const unsigned int SCR_HEIGHT = 600;

const glm::vec3 LIGHT_POS  (5.0f, 5.0f, 5.0f);
const glm::vec3 LIGHT_COLOR(1.0f, 1.0f, 1.0f);
const glm::vec3 VIEW_POS   (0.0f, 0.0f, 6.0f);

// ============================================================
// ~ Global State ~
// ============================================================

float g_fov  = 45.0f;
float g_near = 0.1f;
float g_far  = 100.0f;

glm::vec3 g_translation(0.0f);
glm::vec3 g_rotation(0.0f);
glm::vec3 g_scale(1.0f);
bool  g_useGpuTransform = true;
bool  g_autoRotate      = false;
float g_orbitAngle      = 0.0f;
bool  g_orbitAnim       = false;

enum RenderMode { MODE_COLOR=0, MODE_GOURAUD=1, MODE_PHONG=2, MODE_FLAT=3, MODE_TEXTURE=4 };
RenderMode g_renderMode = MODE_COLOR;

bool g_showZBuffer = false;

// ============================================================
// ~ Per-Frame Timing ~
// ============================================================

struct ModeMetrics {
    std::string name;
    std::vector<double> frameTimes;
    double totalTime  = 0.0;
    long   frameCount = 0;

    ModeMetrics(const std::string& n) : name(n) {}

    void record(double ms) {
        frameTimes.push_back(ms);
        totalTime += ms;
        ++frameCount;
        if (frameTimes.size() > 600) frameTimes.erase(frameTimes.begin());
    }

    void print() const {
        if (frameTimes.empty()) return;
        double avg = std::accumulate(frameTimes.begin(), frameTimes.end(), 0.0) / (double)frameTimes.size();
        double mn  = *std::min_element(frameTimes.begin(), frameTimes.end());
        double mx  = *std::max_element(frameTimes.begin(), frameTimes.end());
        std::cout << std::fixed << std::setprecision(3)
                  << "[" << name << "] frames=" << frameCount
                  << " avg=" << avg << " ms  min=" << mn
                  << " ms  max=" << mx << " ms  fps=" << (1000.0 / avg) << "\n";
    }
};

ModeMetrics g_gpuMetrics("GPU"), g_cpuMetrics("CPU");

// ============================================================
// ~ Scene Object ~
// ============================================================

struct SceneObject {
    unsigned int VAO = 0, VBO = 0, numVertices = 0;
    glm::vec3 worldPos, scale, tint{1.0f};
};

// ============================================================
// ~ Forward Declarations ~
// ============================================================

void framebuffer_size_callback(GLFWwindow*, int, int);
void processInput(GLFWwindow*);

// ============================================================
// ~ Shader Helpers ~
// ============================================================

static std::string loadTextFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) { std::cerr << "Cannot open: " << path << "\n"; return {}; }
    std::stringstream buf;
    buf << f.rdbuf();
    return buf.str();
}

static unsigned int compileShader(GLenum type, const char* src) {
    unsigned int id = glCreateShader(type);
    glShaderSource(id, 1, &src, NULL);
    glCompileShader(id);
    int ok; char log[512];
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(id, 512, NULL, log); std::cerr << log; }
    return id;
}

static unsigned int linkProgram(unsigned int vs, unsigned int fs) {
    unsigned int prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    int ok; char log[512];
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) { glGetProgramInfoLog(prog, 512, NULL, log); std::cerr << log; }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

// ============================================================
// ~ OBJ Loader ~
//   Vertex layout (stride 11):  pos(3) | normal(3) | uv(2) | color(3)
//   Quads are fan-triangulated.
//   Missing normals -> averaged face normals (smooth, good for Gouraud).
//   Missing UVs -> normalised XY position mapping.
// ============================================================

static bool loadObj(const std::string& path, std::vector<float>& out) {
    std::ifstream in(path);
    if (!in) { std::cerr << "Cannot open OBJ: " << path << "\n"; return false; }

    std::vector<glm::vec3> pos, norm;
    std::vector<glm::vec2> uv;

    struct FV   { int pi=-1, ti=-1, ni=-1; };
    struct Face { FV v[3]; };
    std::vector<Face> faces;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        std::string tag;
        iss >> tag;

        if (tag == "v") {
            float x, y, z;
            if (iss >> x >> y >> z) pos.emplace_back(x, y, z);
        }
        else if (tag == "vt") {
            float u, v2;
            if (iss >> u >> v2) uv.emplace_back(u, v2);
        }
        else if (tag == "vn") {
            float x, y, z;
            if (iss >> x >> y >> z) norm.emplace_back(x, y, z);
        }
        else if (tag == "f") {
            std::vector<FV> fvs;
            std::string tok;
            while (iss >> tok) {
                FV fv;
                size_t s1 = tok.find('/');
                if (s1 == std::string::npos) {
                    fv.pi = std::stoi(tok) - 1;
                } else {
                    fv.pi = std::stoi(tok.substr(0, s1)) - 1;
                    size_t s2 = tok.find('/', s1 + 1);
                    if (s2 == std::string::npos) {
                        std::string ts = tok.substr(s1 + 1);
                        if (!ts.empty()) fv.ti = std::stoi(ts) - 1;
                    } else {
                        std::string ts = tok.substr(s1 + 1, s2 - s1 - 1);
                        std::string ns = tok.substr(s2 + 1);
                        if (!ts.empty()) fv.ti = std::stoi(ts) - 1;
                        if (!ns.empty()) fv.ni = std::stoi(ns) - 1;
                    }
                }
                fvs.push_back(fv);
            }
            for (size_t i = 1; i + 1 < fvs.size(); ++i) {
                Face f;
                f.v[0] = fvs[0];
                f.v[1] = fvs[i];
                f.v[2] = fvs[i + 1];
                faces.push_back(f);
            }
        }
    }

    // Build smooth normals where OBJ provides none
    std::vector<glm::vec3> smooth(pos.size(), glm::vec3(0.f));
    for (auto& f : faces) {
        if (f.v[0].ni >= 0) continue;
        glm::vec3 n = glm::cross(pos[f.v[1].pi] - pos[f.v[0].pi],
                                  pos[f.v[2].pi] - pos[f.v[0].pi]);
        for (int k = 0; k < 3; ++k)
            if (f.v[k].pi >= 0 && f.v[k].pi < (int)pos.size())
                smooth[f.v[k].pi] += n;
    }
    for (auto& n : smooth)
        if (glm::length(n) > 1e-6f) n = glm::normalize(n);

    // Bounding box for UV fallback
    glm::vec3 bmin(1e9f), bmax(-1e9f);
    for (auto& p : pos) { bmin = glm::min(bmin, p); bmax = glm::max(bmax, p); }
    glm::vec3 br = bmax - bmin;
    if (br.x < 1e-6f) br.x = 1.f;
    if (br.y < 1e-6f) br.y = 1.f;

    out.reserve(out.size() + faces.size() * 3 * 11);
    for (auto& f : faces) {
        size_t base = out.size();
        bool bad = false;

        for (int k = 0; k < 3; ++k) {
            int pi = f.v[k].pi, ti = f.v[k].ti, ni = f.v[k].ni;
            if (pi < 0 || pi >= (int)pos.size()) { bad = true; break; }

            const glm::vec3& p  = pos[pi];
            glm::vec3  n   = (ni >= 0 && ni < (int)norm.size()) ? norm[ni] : smooth[pi];
            glm::vec2  uvC = (ti >= 0 && ti < (int)uv.size())
                             ? uv[ti]
                             : glm::vec2((p.x - bmin.x) / br.x, (p.y - bmin.y) / br.y);

            out.push_back(p.x);   out.push_back(p.y);   out.push_back(p.z);
            out.push_back(n.x);   out.push_back(n.y);   out.push_back(n.z);
            out.push_back(uvC.x); out.push_back(uvC.y);
            out.push_back(1.f);   out.push_back(1.f);   out.push_back(1.f);
        }

        if (bad) out.resize(base); // roll back partial face
    }

    std::cout << "OBJ: " << path << "  verts=" << out.size() / 11 << "\n";
    return !out.empty();
}

// ============================================================
// ~ VAO / VBO Setup ~
//   Stride 11: pos(0-2) | normal(3-5) | uv(6-7) | color(8-10)
// ============================================================

static void setupVAO(unsigned int VAO, unsigned int VBO,
                     std::vector<float>& verts, GLenum usage) {
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), usage);

    const GLsizei S = 11 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, S, (void*)0);                  glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, S, (void*)(3 * sizeof(float))); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, S, (void*)(6 * sizeof(float))); glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, S, (void*)(8 * sizeof(float))); glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

static bool buildObject(SceneObject& obj, const std::string& path,
                        glm::vec3 wp, glm::vec3 sc, glm::vec3 tint = glm::vec3(1)) {
    std::vector<float> v;
    if (!loadObj(path, v)) return false;
    obj.worldPos    = wp;
    obj.scale       = sc;
    obj.tint        = tint;
    obj.numVertices = (unsigned int)v.size() / 11;
    glGenVertexArrays(1, &obj.VAO);
    glGenBuffers(1, &obj.VBO);
    setupVAO(obj.VAO, obj.VBO, v, GL_STATIC_DRAW);
    return true;
}

// ============================================================
// ~ Procedural Checkerboard Texture ~
// ============================================================

static unsigned int generateCheckerTexture() {
    const int SZ = 128, CELL = 16;
    std::vector<unsigned char> d(SZ * SZ * 3);
    for (int y = 0; y < SZ; ++y)
        for (int x = 0; x < SZ; ++x) {
            unsigned char c = ((x / CELL + y / CELL) % 2 == 0) ? 220 : 60;
            int i = (y * SZ + x) * 3;
            d[i] = d[i+1] = d[i+2] = c;
        }
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, SZ, SZ, 0, GL_RGB, GL_UNSIGNED_BYTE, d.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

// ============================================================
// ~ Grid Builder ~
//   Generates a flat XZ-plane grid of GL_LINES at y = -1.
//   halfSize controls extent; step controls spacing.
// ============================================================

static void buildGrid(unsigned int& gridVAO, unsigned int& gridVBO,
                      unsigned int& gridLineCount,
                      int halfSize = 10, float step = 1.0f) {
    std::vector<float> verts;
    for (int i = -halfSize; i <= halfSize; ++i) {
        float fi  = (float)i * step;
        float lim = (float)halfSize * step;
        // Lines along Z
        verts.insert(verts.end(), { fi, -1.0f, -lim,  fi, -1.0f,  lim });
        // Lines along X
        verts.insert(verts.end(), { -lim, -1.0f, fi,   lim, -1.0f, fi });
    }

    gridLineCount = (unsigned int)verts.size() / 3;

    glGenVertexArrays(1, &gridVAO);
    glGenBuffers(1, &gridVBO);
    glBindVertexArray(gridVAO);
    glBindBuffer(GL_ARRAY_BUFFER, gridVBO);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
}

// ============================================================
// ~ Shader Program Wrapper ~
// ============================================================

struct Prog {
    unsigned int id = 0;
    int uMVP=-1, uModel=-1, uNormalMat=-1;
    int uLightPos=-1, uLightColor=-1, uViewPos=-1;
    int uTint=-1, uTex=-1;
    int uNear=-1, uFar=-1, uDepth=-1;

    void use() const { glUseProgram(id); }

    void queryLocs() {
        auto g = [&](const char* n){ return glGetUniformLocation(id, n); };
        uMVP       = g("uMVP");
        uModel     = g("uModel");
        uNormalMat = g("uNormalMat");
        uLightPos  = g("uLightPos");  uLightColor = g("uLightColor");
        uViewPos   = g("uViewPos");   uTint       = g("uTint");
        uTex       = g("uTex");       uNear       = g("uNear");
        uFar       = g("uFar");       uDepth      = g("uDepth");
    }
};

// ============================================================
// ~ Draw Helper ~
// ============================================================

static void drawObj(const Prog& p, unsigned int VAO, unsigned int nVerts,
                    glm::mat4 mvp, glm::mat4 model, glm::vec3 tint,
                    unsigned int tex = 0) {
    p.use();
    if (p.uMVP       != -1) glUniformMatrix4fv(p.uMVP,  1, GL_FALSE, glm::value_ptr(mvp));
    if (p.uModel     != -1) glUniformMatrix4fv(p.uModel, 1, GL_FALSE, glm::value_ptr(model));
    if (p.uNormalMat != -1) {
        glm::mat3 nm = glm::transpose(glm::inverse(glm::mat3(model)));
        glUniformMatrix3fv(p.uNormalMat, 1, GL_FALSE, glm::value_ptr(nm));
    }
    if (p.uLightPos   != -1) glUniform3fv(p.uLightPos,   1, glm::value_ptr(LIGHT_POS));
    if (p.uLightColor != -1) glUniform3fv(p.uLightColor, 1, glm::value_ptr(LIGHT_COLOR));
    if (p.uViewPos    != -1) glUniform3fv(p.uViewPos,    1, glm::value_ptr(VIEW_POS));
    if (p.uTint       != -1) glUniform3fv(p.uTint,       1, glm::value_ptr(tint));
    if (p.uTex != -1 && tex != 0) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        glUniform1i(p.uTex, 0);
    }
    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLES, 0, nVerts);
    glBindVertexArray(0);
}

// ============================================================
// ~ main ~
// ============================================================

int main() {
    // --- GLFW init ---
    if (!glfwInit()) { std::cerr << "GLFW init failed\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "viewGL", NULL, NULL);
    if (!window) { std::cerr << "Window creation failed\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(0);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) { std::cerr << "GLEW init failed\n"; glfwTerminate(); return -1; }
    glEnable(GL_DEPTH_TEST);

    // --------------------------------------------------------
    // ~ Shader Sources ~
    // --------------------------------------------------------

    // -- Colour GPU vertex --
    const char* colorGPUVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec2 aUV;
layout(location=3) in vec3 aColor;
uniform mat4 uMVP;
uniform vec3 uTint;
out vec3 vColor;
void main(){
    gl_Position = uMVP * vec4(aPos, 1.0);
    vColor = aColor * uTint;
})";

    // -- Colour CPU vertex (geometry already in clip space) --
    const char* colorCPUVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec2 aUV;
layout(location=3) in vec3 aColor;
uniform vec3 uTint;
out vec3 vColor;
void main(){
    gl_Position = vec4(aPos, 1.0);
    vColor = aColor * uTint;
})";

    // -- Gouraud vertex (lighting computed per-vertex) --
    const char* gouraudVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec2 aUV;
layout(location=3) in vec3 aColor;
uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform vec3 uViewPos;
uniform vec3 uTint;
out vec3 vColor;
void main(){
    gl_Position = uMVP * vec4(aPos, 1.0);
    vec3 fragPos = vec3(uModel * vec4(aPos, 1.0));
    vec3 norm    = normalize(uNormalMat * aNorm);
    vec3 lightDir = normalize(uLightPos - fragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 viewDir  = normalize(uViewPos - fragPos);
    vec3 reflDir  = reflect(-lightDir, norm);
    float spec    = pow(max(dot(viewDir, reflDir), 0.0), 32.0);
    vec3 ambient  = 0.15 * uLightColor;
    vec3 diffuse  = diff * uLightColor;
    vec3 specular = 0.5 * spec * uLightColor;
    vColor = (ambient + diffuse + specular) * aColor * uTint;
})";

    // -- Phong vertex (passes world-space data to fragment) --
    const char* phongVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec2 aUV;
layout(location=3) in vec3 aColor;
uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform vec3 uTint;
out vec3 vFragPos;
out vec3 vNorm;
out vec3 vColor;
void main(){
    gl_Position = uMVP * vec4(aPos, 1.0);
    vFragPos = vec3(uModel * vec4(aPos, 1.0));
    vNorm    = normalize(uNormalMat * aNorm);
    vColor   = aColor * uTint;
})";

    // -- Phong fragment (lighting computed per-pixel) --
    const char* phongFrag = R"(
#version 330 core
in vec3 vFragPos;
in vec3 vNorm;
in vec3 vColor;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform vec3 uViewPos;
out vec4 FragColor;
void main(){
    vec3 norm     = normalize(vNorm);
    vec3 lightDir = normalize(uLightPos - vFragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 viewDir  = normalize(uViewPos - vFragPos);
    vec3 reflDir  = reflect(-lightDir, norm);
    float spec    = pow(max(dot(viewDir, reflDir), 0.0), 32.0);
    vec3 ambient  = 0.15 * uLightColor;
    vec3 diffuse  = diff * uLightColor;
    vec3 specular = 0.5 * spec * uLightColor;
    FragColor = vec4((ambient + diffuse + specular) * vColor, 1.0);
})";

    // -- Flat vertex (passes position + color to flat fragment) --
    const char* flatVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec2 aUV;
layout(location=3) in vec3 aColor;
uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform vec3 uTint;
out vec3 vFragPos;
flat out vec3 vNorm;
out vec3 vColor;
void main(){
    gl_Position = uMVP * vec4(aPos, 1.0);
    vFragPos = vec3(uModel * vec4(aPos, 1.0));
    vNorm    = normalize(uNormalMat * aNorm);
    vColor   = aColor * uTint;
})";

    // -- Flat fragment --
    const char* flatFrag = R"(
#version 330 core
in vec3 vFragPos;
flat in vec3 vNorm;
in vec3 vColor;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform vec3 uViewPos;
out vec4 FragColor;
void main(){
    vec3 norm     = normalize(vNorm);
    vec3 lightDir = normalize(uLightPos - vFragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 viewDir  = normalize(uViewPos - vFragPos);
    vec3 reflDir  = reflect(-lightDir, norm);
    float spec    = pow(max(dot(viewDir, reflDir), 0.0), 32.0);
    vec3 ambient  = 0.15 * uLightColor;
    FragColor = vec4((ambient + diff * uLightColor + 0.5 * spec * uLightColor) * vColor, 1.0);
})";

    // -- Texture vertex --
    const char* texVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec2 aUV;
layout(location=3) in vec3 aColor;
uniform mat4 uMVP;
uniform mat4 uModel;
uniform mat3 uNormalMat;
uniform vec3 uTint;
out vec3 vFragPos;
out vec3 vNorm;
out vec2 vUV;
out vec3 vColor;
void main(){
    gl_Position = uMVP * vec4(aPos, 1.0);
    vFragPos = vec3(uModel * vec4(aPos, 1.0));
    vNorm    = normalize(uNormalMat * aNorm);
    vUV      = aUV;
    vColor   = aColor * uTint;
})";

    // -- Texture fragment --
    const char* texFrag = R"(
#version 330 core
in vec3 vFragPos;
in vec3 vNorm;
in vec2 vUV;
in vec3 vColor;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform vec3 uViewPos;
uniform sampler2D uTex;
out vec4 FragColor;
void main(){
    vec3 norm     = normalize(vNorm);
    vec3 lightDir = normalize(uLightPos - vFragPos);
    float diff    = max(dot(norm, lightDir), 0.0);
    vec3 viewDir  = normalize(uViewPos - vFragPos);
    vec3 reflDir  = reflect(-lightDir, norm);
    float spec    = pow(max(dot(viewDir, reflDir), 0.0), 32.0);
    vec3 texColor = texture(uTex, vUV).rgb;
    vec3 ambient  = 0.15 * uLightColor * texColor;
    vec3 diffuse  = diff * uLightColor * texColor;
    vec3 specular = 0.5 * spec * uLightColor;
    FragColor     = vec4((ambient + diffuse + specular) * vColor, 1.0);
})";

    // -- Shared colour fragment (used by color, Gouraud) --
    const char* colorFrag = R"(
#version 330 core
in vec3 vColor;
out vec4 FragColor;
void main(){ FragColor = vec4(vColor, 1.0); })";

    // -- Z-buffer visualisation shaders --
    const char* zbufVert = R"(
#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
out vec2 vUV;
void main(){ gl_Position = vec4(aPos, 0.0, 1.0); vUV = aUV; })";

    const char* zbufFrag = R"(
#version 330 core
in vec2 vUV;
uniform sampler2D uDepth;
uniform float uNear;
uniform float uFar;
out vec4 FragColor;
void main(){
    float d = texture(uDepth, vUV).r;
    float z = (2.0 * uNear) / (uFar + uNear - d * (uFar - uNear));
    FragColor = vec4(vec3(z), 1.0);
})";

    // -- Grid shaders --
    const char* gridVert = R"(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 uVP;
void main(){ gl_Position = uVP * vec4(aPos, 1.0); })";

    const char* gridFrag = R"(
#version 330 core
out vec4 FragColor;
uniform vec3 uGridColor;
void main(){ FragColor = vec4(uGridColor, 0.5); })";

    // --------------------------------------------------------
    // ~ Compile & Link Programs ~
    // --------------------------------------------------------

    auto make = [&](const char* vs, const char* fs) -> Prog {
        Prog p;
        p.id = linkProgram(compileShader(GL_VERTEX_SHADER, vs),
                           compileShader(GL_FRAGMENT_SHADER, fs));
        p.queryLocs();
        return p;
    };

    Prog colorGPU = make(colorGPUVert, colorFrag);
    Prog colorCPU = make(colorCPUVert, colorFrag);
    Prog gouraud  = make(gouraudVert,  colorFrag);
    Prog phong    = make(phongVert,    phongFrag);
    Prog flatProg = make(flatVert,     flatFrag);
    Prog texProg  = make(texVert,      texFrag);
    Prog zbufProg = make(zbufVert,     zbufFrag);

    unsigned int gridProgID = linkProgram(compileShader(GL_VERTEX_SHADER,   gridVert),
                                          compileShader(GL_FRAGMENT_SHADER, gridFrag));
    int uGridVP    = glGetUniformLocation(gridProgID, "uVP");
    int uGridColor = glGetUniformLocation(gridProgID, "uGridColor");

    // --------------------------------------------------------
    // ~ Scene Objects ~
    // --------------------------------------------------------

    // Centre object (dynamic buffer for CPU transform path)
    std::vector<float> origVerts;
    if (!loadObj("assets/teapot.obj", origVerts)) {
        float fb[] = {
            -0.5f,-0.5f,0, 0,0,1, 0.5f,0.5f, 1,0,0,
             0.5f,-0.5f,0, 0,0,1, 0.5f,0.5f, 0,1,0,
             0.0f, 0.5f,0, 0,0,1, 0.5f,0.5f, 0,0,1
        };
        origVerts.assign(std::begin(fb), std::end(fb));
    }
    std::vector<float> xfmVerts  = origVerts;
    unsigned int       numVerts  = (unsigned int)origVerts.size() / 11;

    unsigned int mainVAO, mainVBO;
    glGenVertexArrays(1, &mainVAO);
    glGenBuffers(1, &mainVBO);
    setupVAO(mainVAO, mainVBO, origVerts, GL_DYNAMIC_DRAW);

    // Two orbit objects
    SceneObject obj1, obj2;
    if (!buildObject(obj1, "assets/cow.obj",
                     glm::vec3(-3.f, 0.f, 0.f), glm::vec3(0.6f), glm::vec3(1.f, 0.55f, 0.15f)))
        { std::cerr << "obj1 failed\n"; return -1; }
    if (!buildObject(obj2, "assets/pig.obj",
                     glm::vec3( 3.f, 0.f, 0.f), glm::vec3(0.4f), glm::vec3(0.2f, 0.75f, 1.f)))
        { std::cerr << "obj2 failed\n"; return -1; }

    // --------------------------------------------------------
    // ~ Textures ~
    // --------------------------------------------------------

    unsigned int checkerTex = generateCheckerTexture();

    // --------------------------------------------------------
    // ~ Z-Buffer Overlay Resources ~
    // --------------------------------------------------------

    unsigned int depthTex;
    glGenTextures(1, &depthTex);
    glBindTexture(GL_TEXTURE_2D, depthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    float quadV[] = {
        -1,-1,0,0,  1,-1,1,0,  -1,1,0,1,
        -1, 1,0,1,  1,-1,1,0,   1,1,1,1
    };
    unsigned int quadVAO, quadVBO;
    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);
    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadV), quadV, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4*sizeof(float), (void*)0);               glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4*sizeof(float), (void*)(2*sizeof(float))); glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    std::vector<float> depthPixels(SCR_WIDTH * SCR_HEIGHT);

    // --------------------------------------------------------
    // ~ Grid ~
    // --------------------------------------------------------

    unsigned int gridVAO, gridVBO, gridLineCount;
    buildGrid(gridVAO, gridVBO, gridLineCount, 10, 1.0f);

    // --------------------------------------------------------
    // ~ Controls Summary ~
    // --------------------------------------------------------

    std::cout << "\n=== CAP4730 HW4 Controls ===\n"
              << "  1/2/3/4/5   = colour / Gouraud / Phong / flat / texture\n"
              << "  B           = z-buffer overlay     P = print perspective stats\n"
              << "  [ / ]       = FOV                  , / . = near     K / L = far\n"
              << "  Arrows/W/S  = translate XYZ        A/D/Q/E = rotate Y/X\n"
              << "  Z / X       = scale                R = auto-rotate  T = CPU/GPU\n"
              << "  O           = orbit anim           ESC = quit\n\n";

    double lastPrint = glfwGetTime();

    // ============================================================
    // ~ Render Loop ~
    // ============================================================

    while (!glfwWindowShouldClose(window)) {
        double t0 = glfwGetTime();
        processInput(window);

        if (g_autoRotate) g_rotation.y += 0.01f;
        if (g_orbitAnim)  g_orbitAngle  += 0.01f;

        glClearColor(0.1f, 0.1f, 0.15f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 view = glm::lookAt(VIEW_POS, glm::vec3(0), glm::vec3(0,1,0));
        glm::mat4 proj = glm::perspective(glm::radians(g_fov),
                                          (float)SCR_WIDTH / (float)SCR_HEIGHT,
                                          g_near, g_far);

        // -- Select active shader program --
        const Prog* sp = &colorGPU;
        switch (g_renderMode) {
            case MODE_GOURAUD: sp = &gouraud;  break;
            case MODE_PHONG:   sp = &phong;    break;
            case MODE_FLAT:    sp = &flatProg; break;
            case MODE_TEXTURE: sp = &texProg;  break;
            default: sp = g_useGpuTransform ? &colorGPU : &colorCPU; break;
        }

        // -- Centre object model matrix --
        glm::mat4 model(1.f);
        model = glm::translate(model, g_translation);
        model = glm::rotate(model, g_rotation.y, glm::vec3(0,1,0));
        model = glm::rotate(model, g_rotation.x, glm::vec3(1,0,0));
        model = glm::scale(model, g_scale);
        glm::mat4 mvp = proj * view * model;

        if (g_renderMode == MODE_COLOR && !g_useGpuTransform) {
            // CPU transform path: transform every vertex on the CPU and re-upload
            xfmVerts = origVerts;
            for (size_t i = 0; i < xfmVerts.size(); i += 11) {
                glm::vec4 clip = mvp * glm::vec4(origVerts[i], origVerts[i+1], origVerts[i+2], 1.f);
                float invW = 1.f / clip.w;
                xfmVerts[i]   = clip.x * invW;
                xfmVerts[i+1] = clip.y * invW;
                xfmVerts[i+2] = clip.z * invW;
            }
            glBindBuffer(GL_ARRAY_BUFFER, mainVBO);
            glBufferData(GL_ARRAY_BUFFER, xfmVerts.size()*sizeof(float), xfmVerts.data(), GL_DYNAMIC_DRAW);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            drawObj(*sp, mainVAO, numVerts, glm::mat4(1.f), glm::mat4(1.f), glm::vec3(1.f));
        } else {
            drawObj(*sp, mainVAO, numVerts, mvp, model, glm::vec3(1.f), checkerTex);
        }

        // -- Orbit objects --
        glm::vec3 axis = glm::normalize(obj2.worldPos - obj1.worldPos);
        for (SceneObject* o : { &obj1, &obj2 }) {
            glm::mat4 m(1.f);
            m = glm::translate(m, o->worldPos);
            m = glm::rotate(m, g_orbitAngle, axis);
            m = glm::scale(m, o->scale);
            drawObj(*sp, o->VAO, o->numVertices, proj*view*m, m, o->tint, checkerTex);
        }

        // -- Grid (skip during z-buffer overlay) --
        if (!g_showZBuffer) {
            glm::mat4 vp = proj * view;
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(gridProgID);
            if (uGridVP    != -1) glUniformMatrix4fv(uGridVP, 1, GL_FALSE, glm::value_ptr(vp));
            if (uGridColor != -1) glUniform3f(uGridColor, 0.6f, 0.6f, 0.6f);
            glBindVertexArray(gridVAO);
            glDrawArrays(GL_LINES, 0, gridLineCount);
            glBindVertexArray(0);
            glDisable(GL_BLEND);
        }

        // -- Z-buffer overlay --
        if (g_showZBuffer) {
            glReadPixels(0, 0, SCR_WIDTH, SCR_HEIGHT, GL_DEPTH_COMPONENT, GL_FLOAT, depthPixels.data());
            glBindTexture(GL_TEXTURE_2D, depthTex);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, SCR_WIDTH, SCR_HEIGHT, GL_RED, GL_FLOAT, depthPixels.data());
            glBindTexture(GL_TEXTURE_2D, 0);
            glDisable(GL_DEPTH_TEST);
            zbufProg.use();
            if (zbufProg.uNear  != -1) glUniform1f(zbufProg.uNear,  g_near);
            if (zbufProg.uFar   != -1) glUniform1f(zbufProg.uFar,   g_far);
            if (zbufProg.uDepth != -1) {
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, depthTex);
                glUniform1i(zbufProg.uDepth, 0);
            }
            glBindVertexArray(quadVAO);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glEnable(GL_DEPTH_TEST);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();

        // -- Frame timing --
        double ms = (glfwGetTime() - t0) * 1000.0;
        if (g_renderMode == MODE_COLOR && !g_useGpuTransform) g_cpuMetrics.record(ms);
        else                                                   g_gpuMetrics.record(ms);

        if (glfwGetTime() - lastPrint >= 3.0) {
            const char* mn[] = { "Colour","Gouraud","Phong","Flat","Texture" };
            std::cout << "-- Mode:" << mn[g_renderMode]
                      << (g_autoRotate ? " [AUTO-ROT]" : "")
                      << (g_orbitAnim  ? " [ORBIT]"    : "") << "\n";
            g_gpuMetrics.print();
            g_cpuMetrics.print();
            std::cout << "FOV=" << g_fov << " near=" << g_near << " far=" << g_far << "\n";
            lastPrint = glfwGetTime();
        }
    }

    // ============================================================
    // ~ Final Metrics ~
    // ============================================================

    std::cout << "\nFINAL METRICS\n";
    g_gpuMetrics.print();
    g_cpuMetrics.print();
    if (g_gpuMetrics.frameCount > 0 && g_cpuMetrics.frameCount > 0) {
        double ga = g_gpuMetrics.totalTime / g_gpuMetrics.frameCount;
        double ca = g_cpuMetrics.totalTime / g_cpuMetrics.frameCount;
        std::cout << std::fixed << std::setprecision(2)
                  << "CPU is " << (ca / ga) << "x slower than GPU on "
                  << numVerts << " vertices\n";
    }

    // ============================================================
    // ~ Cleanup ~
    // ============================================================

    glDeleteVertexArrays(1, &mainVAO);  glDeleteBuffers(1, &mainVBO);
    glDeleteVertexArrays(1, &obj1.VAO); glDeleteBuffers(1, &obj1.VBO);
    glDeleteVertexArrays(1, &obj2.VAO); glDeleteBuffers(1, &obj2.VBO);
    glDeleteVertexArrays(1, &quadVAO);  glDeleteBuffers(1, &quadVBO);
    glDeleteVertexArrays(1, &gridVAO);  glDeleteBuffers(1, &gridVBO);
    glDeleteTextures(1, &checkerTex);
    glDeleteTextures(1, &depthTex);
    glDeleteProgram(colorGPU.id); glDeleteProgram(colorCPU.id);
    glDeleteProgram(gouraud.id);  glDeleteProgram(phong.id);
    glDeleteProgram(flatProg.id); glDeleteProgram(texProg.id);
    glDeleteProgram(zbufProg.id); glDeleteProgram(gridProgID);
    glfwTerminate();
    return 0;
}

// ============================================================
// ~ Input Processing ~
// ============================================================

void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    const float moveSpeed  = 0.02f;
    const float rotSpeed   = 0.02f;
    const float scaleStep  = 0.01f;
    const float fovStep    = 5.0f;
    const float planeStep  = 0.01f;

    // Translation
    if (glfwGetKey(window, GLFW_KEY_LEFT)  == GLFW_PRESS) g_translation.x -= moveSpeed;
    if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) g_translation.x += moveSpeed;
    if (glfwGetKey(window, GLFW_KEY_UP)    == GLFW_PRESS) g_translation.y += moveSpeed;
    if (glfwGetKey(window, GLFW_KEY_DOWN)  == GLFW_PRESS) g_translation.y -= moveSpeed;
    if (glfwGetKey(window, GLFW_KEY_W)     == GLFW_PRESS) g_translation.z += moveSpeed;
    if (glfwGetKey(window, GLFW_KEY_S)     == GLFW_PRESS) g_translation.z -= moveSpeed;

    // Rotation
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) g_rotation.y -= rotSpeed;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) g_rotation.y += rotSpeed;
    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) g_rotation.x -= rotSpeed;
    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) g_rotation.x += rotSpeed;

    // Scale
    if (glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS) g_scale *= (1.f + scaleStep);
    if (glfwGetKey(window, GLFW_KEY_X) == GLFW_PRESS) g_scale *= (1.f - scaleStep);

    // Perspective controls
    { static bool wL=false, wR=false;
      bool nL=(glfwGetKey(window,GLFW_KEY_LEFT_BRACKET) ==GLFW_PRESS);
      bool nR=(glfwGetKey(window,GLFW_KEY_RIGHT_BRACKET)==GLFW_PRESS);
      if(nL&&!wL){g_fov=glm::clamp(g_fov-fovStep,5.f,170.f); std::cout<<">>> fov="<<g_fov<<"\n";}
      if(nR&&!wR){g_fov=glm::clamp(g_fov+fovStep,5.f,170.f); std::cout<<">>> fov="<<g_fov<<"\n";}
      wL=nL; wR=nR; }

    { static bool wC=false, wP=false;
      bool nC=(glfwGetKey(window,GLFW_KEY_COMMA )  ==GLFW_PRESS);
      bool nP=(glfwGetKey(window,GLFW_KEY_PERIOD)  ==GLFW_PRESS);
      if(nC&&!wC){g_near=std::max(0.01f,g_near-planeStep); std::cout<<">>> near="<<g_near<<"\n";}
      if(nP&&!wP){g_near=std::min(g_far-0.01f,g_near+planeStep); std::cout<<">>> near="<<g_near<<"\n";}
      wC=nC; wP=nP; }

    { static bool wK=false, wL=false;
      bool nK=(glfwGetKey(window,GLFW_KEY_K)==GLFW_PRESS);
      bool nL=(glfwGetKey(window,GLFW_KEY_L)==GLFW_PRESS);
      if(nK&&!wK){g_far=std::max(g_near+0.1f,g_far-1.f); std::cout<<">>> far="<<g_far<<"\n";}
      if(nL&&!wL){g_far+=1.f; std::cout<<">>> far="<<g_far<<"\n";}
      wK=nK; wL=nL; }

    { static bool wP=false;
      bool nP=(glfwGetKey(window,GLFW_KEY_P)==GLFW_PRESS);
      if(nP&&!wP) std::cout<<">>> FOV="<<g_fov<<" near="<<g_near<<" far="<<g_far<<"\n";
      wP=nP; }

    // Toggle keys
#define TOGGLE(key, var, on, off) \
    { static bool w=false; bool n=(glfwGetKey(window,key)==GLFW_PRESS); \
      if(n&&!w){ var=!var; std::cout<<">>> "<<(var?on:off)<<"\n"; } w=n; }
    TOGGLE(GLFW_KEY_R, g_autoRotate, "Auto-rotate ON",       "Auto-rotate OFF")
    TOGGLE(GLFW_KEY_O, g_orbitAnim,  "Orbit ON",             "Orbit OFF")
    TOGGLE(GLFW_KEY_B, g_showZBuffer,"Z-buffer overlay ON",  "Z-buffer overlay OFF")
#undef TOGGLE

    { static bool w=false; bool n=(glfwGetKey(window,GLFW_KEY_T)==GLFW_PRESS);
      if(n&&!w){ g_useGpuTransform=!g_useGpuTransform;
                 std::cout<<">>> "<<(g_useGpuTransform?"GPU":"CPU")<<" transform\n"; } w=n; }

    // Render mode 1-5
    { static bool w[5]={};
      const int        ks[5]={ GLFW_KEY_1,GLFW_KEY_2,GLFW_KEY_3,GLFW_KEY_4,GLFW_KEY_5 };
      const char*      ns[5]={ "Colour","Gouraud","Phong","Flat","Texture" };
      for(int i=0;i<5;++i){
          bool n=(glfwGetKey(window,ks[i])==GLFW_PRESS);
          if(n&&!w[i]){ g_renderMode=(RenderMode)i; std::cout<<">>> Mode: "<<ns[i]<<"\n"; }
          w[i]=n;
      }
    }
}

// ============================================================
// ~ Framebuffer Resize Callback ~
// ============================================================

void framebuffer_size_callback(GLFWwindow*, int width, int height) {
    glViewport(0, 0, width, height);
}
