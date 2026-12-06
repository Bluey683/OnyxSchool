#include <switch.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>
#include <sys/stat.h>

namespace {
constexpr float kPi = 3.14159265358979323846f;
constexpr float kPlayerRadius = 0.30f;
constexpr float kHallEndZ = -18.0f;
constexpr float kRoomEndZ = -43.0f;

enum class Screen { Menu, Tutorial, Playing, Paused, DayEnd };
Screen screen = Screen::Menu;
bool running = true;
bool sdMounted = false;
bool tutorialDone = false;
bool doorOpen = false;
bool debugMode = false;
bool showOverlay = true;
float playerX = 0.0f;
float playerZ = 8.0f;
float yaw = 0.0f;
float jumpHeight = 0.0f;
float jumpVelocity = 0.0f;
float dayElapsed = 0.0f;
float fps = 0.0f;
float fpsAccumulator = 0.0f;
int fpsFrames = 0;
int tutorialStep = 0;
int roomsVisited = 0;
bool visited[20]{};
int framebufferWidth = 1280;
int framebufferHeight = 720;

EGLDisplay eglDisplay = EGL_NO_DISPLAY;
EGLContext eglContext = EGL_NO_CONTEXT;
EGLSurface eglSurface = EGL_NO_SURFACE;
GLuint shaderProgram = 0;
GLuint cubeVbo = 0;
GLuint sphereVbo = 0;
GLuint uiVbo = 0;
GLint positionLocation = -1;
GLint colorLocation = -1;
GLint mvpLocation = -1;
GLint tintLocation = -1;
GLsizei cubeVertexCount = 0;
GLsizei sphereVertexCount = 0;

struct Vec3 { float x, y, z; };
struct Mat4 { float v[16]{}; };
struct Vertex { float x, y, z, r, g, b, a; };

Mat4 identity() {
    Mat4 m{};
    m.v[0] = m.v[5] = m.v[10] = m.v[15] = 1.0f;
    return m;
}
Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k)
                r.v[c * 4 + row] += a.v[k * 4 + row] * b.v[c * 4 + k];
    return r;
}
Mat4 translate(float x, float y, float z) {
    Mat4 m = identity(); m.v[12] = x; m.v[13] = y; m.v[14] = z; return m;
}
Mat4 scale(float x, float y, float z) {
    Mat4 m = identity(); m.v[0] = x; m.v[5] = y; m.v[10] = z; return m;
}
Mat4 rotateY(float radians) {
    Mat4 m = identity();
    const float c = std::cos(radians), s = std::sin(radians);
    m.v[0] = c; m.v[2] = -s; m.v[8] = s; m.v[10] = c;
    return m;
}
Mat4 perspective(float fovy, float aspect, float nearZ, float farZ) {
    Mat4 m{};
    const float f = 1.0f / std::tan(fovy * 0.5f);
    m.v[0] = f / aspect; m.v[5] = f;
    m.v[10] = (farZ + nearZ) / (nearZ - farZ);
    m.v[11] = -1.0f;
    m.v[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
    return m;
}
Vec3 normalize(Vec3 v) {
    const float len = std::sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
    if (len < 0.00001f) return {0,0,0};
    return {v.x/len, v.y/len, v.z/len};
}
Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
float dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
Mat4 lookAt(Vec3 eye, Vec3 center, Vec3 up) {
    const Vec3 f = normalize({center.x-eye.x, center.y-eye.y, center.z-eye.z});
    const Vec3 s = normalize(cross(f, up));
    const Vec3 u = cross(s, f);
    Mat4 m = identity();
    m.v[0]=s.x; m.v[1]=u.x; m.v[2]=-f.x;
    m.v[4]=s.y; m.v[5]=u.y; m.v[6]=-f.y;
    m.v[8]=s.z; m.v[9]=u.z; m.v[10]=-f.z;
    m.v[12]=-dot(s,eye); m.v[13]=-dot(u,eye); m.v[14]=dot(f,eye);
    return m;
}

GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    if (!shader) return 0;
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok != GL_TRUE) {
        glDeleteShader(shader); return 0;
    }
    return shader;
}

bool initEgl() {
    eglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (eglDisplay == EGL_NO_DISPLAY || eglInitialize(eglDisplay, nullptr, nullptr) != EGL_TRUE) return false;
    if (eglBindAPI(EGL_OPENGL_ES_API) != EGL_TRUE) return false;
    const EGLint configAttributes[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE
    };
    EGLConfig config{}; EGLint count = 0;
    if (eglChooseConfig(eglDisplay, configAttributes, &config, 1, &count) != EGL_TRUE || count < 1) return false;
    eglSurface = eglCreateWindowSurface(eglDisplay, config, nwindowGetDefault(), nullptr);
    if (eglSurface == EGL_NO_SURFACE) return false;
    const EGLint contextAttributes[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    eglContext = eglCreateContext(eglDisplay, config, EGL_NO_CONTEXT, contextAttributes);
    if (eglContext == EGL_NO_CONTEXT) return false;
    if (eglMakeCurrent(eglDisplay, eglSurface, eglSurface, eglContext) != EGL_TRUE) return false;
    eglQuerySurface(eglDisplay, eglSurface, EGL_WIDTH, &framebufferWidth);
    eglQuerySurface(eglDisplay, eglSurface, EGL_HEIGHT, &framebufferHeight);
    framebufferWidth = std::max(640, framebufferWidth);
    framebufferHeight = std::max(360, framebufferHeight);
    eglSwapInterval(eglDisplay, 1);
    return true;
}

bool initShaders() {
    static const char* vertexSource =
        "attribute vec3 aPosition;\n"
        "attribute vec4 aColor;\n"
        "uniform mat4 uMvp;\n"
        "uniform vec4 uTint;\n"
        "varying vec4 vColor;\n"
        "void main(){ gl_Position=uMvp*vec4(aPosition,1.0); vColor=aColor*uTint; }\n";
    static const char* fragmentSource =
        "precision mediump float;\n"
        "varying vec4 vColor;\n"
        "void main(){ gl_FragColor=vColor; }\n";
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    if (!vs || !fs) return false;
    shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vs); glAttachShader(shaderProgram, fs);
    glBindAttribLocation(shaderProgram, 0, "aPosition");
    glBindAttribLocation(shaderProgram, 1, "aColor");
    glLinkProgram(shaderProgram);
    glDeleteShader(vs); glDeleteShader(fs);
    GLint linked = GL_FALSE; glGetProgramiv(shaderProgram, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) return false;
    positionLocation = 0; colorLocation = 1;
    mvpLocation = glGetUniformLocation(shaderProgram, "uMvp");
    tintLocation = glGetUniformLocation(shaderProgram, "uTint");
    glGenBuffers(1, &uiVbo);
    return mvpLocation >= 0 && tintLocation >= 0;
}

void addQuad(std::vector<Vertex>& out, Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
    const Vertex va{a.x,a.y,a.z,1,1,1,1}, vb{b.x,b.y,b.z,1,1,1,1};
    const Vertex vc{c.x,c.y,c.z,1,1,1,1}, vd{d.x,d.y,d.z,1,1,1,1};
    out.insert(out.end(), {va,vb,vc,va,vc,vd});
}
void createMeshes() {
    std::vector<Vertex> cube;
    const float n=-0.5f, p=0.5f;
    addQuad(cube,{n,n,p},{p,n,p},{p,p,p},{n,p,p});
    addQuad(cube,{p,n,n},{n,n,n},{n,p,n},{p,p,n});
    addQuad(cube,{n,n,n},{n,n,p},{n,p,p},{n,p,n});
    addQuad(cube,{p,n,p},{p,n,n},{p,p,n},{p,p,p});
    addQuad(cube,{n,p,p},{p,p,p},{p,p,n},{n,p,n});
    addQuad(cube,{n,n,n},{p,n,n},{p,n,p},{n,n,p});
    cubeVertexCount = static_cast<GLsizei>(cube.size());
    glGenBuffers(1,&cubeVbo); glBindBuffer(GL_ARRAY_BUFFER,cubeVbo);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(cube.size()*sizeof(Vertex)),cube.data(),GL_STATIC_DRAW);

    std::vector<Vertex> sphere;
    constexpr int stacks=12, slices=18;
    for(int y=0;y<stacks;++y) {
        const float v0=float(y)/stacks, v1=float(y+1)/stacks;
        const float phi0=v0*kPi, phi1=v1*kPi;
        for(int x=0;x<slices;++x) {
            const float u0=float(x)/slices, u1=float(x+1)/slices;
            const float th0=u0*2*kPi, th1=u1*2*kPi;
            auto point=[](float phi,float theta)->Vec3 {
                return {0.5f*std::sin(phi)*std::cos(theta),0.5f*std::cos(phi),0.5f*std::sin(phi)*std::sin(theta)};
            };
            addQuad(sphere,point(phi0,th0),point(phi1,th0),point(phi1,th1),point(phi0,th1));
        }
    }
    sphereVertexCount=static_cast<GLsizei>(sphere.size());
    glGenBuffers(1,&sphereVbo); glBindBuffer(GL_ARRAY_BUFFER,sphereVbo);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(sphere.size()*sizeof(Vertex)),sphere.data(),GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER,0);
}

Mat4 viewProjection{};
void drawMesh(GLuint vbo, GLsizei count, const Mat4& model, float r, float g, float b) {
    const Mat4 mvp=multiply(viewProjection,model);
    glUniformMatrix4fv(mvpLocation,1,GL_FALSE,mvp.v);
    glUniform4f(tintLocation,r,g,b,1.0f);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glEnableVertexAttribArray(static_cast<GLuint>(positionLocation));
    glEnableVertexAttribArray(static_cast<GLuint>(colorLocation));
    glVertexAttribPointer(static_cast<GLuint>(positionLocation),3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(0));
    glVertexAttribPointer(static_cast<GLuint>(colorLocation),4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(3*sizeof(float)));
    glDrawArrays(GL_TRIANGLES,0,count);
}
void box(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b,float rot=0.0f) {
    Mat4 model=multiply(translate(x,y,z),multiply(rotateY(rot),scale(sx,sy,sz)));
    drawMesh(cubeVbo,cubeVertexCount,model,r,g,b);
}
void ellipsoid(float x,float y,float z,float sx,float sy,float sz,float r,float g,float b) {
    drawMesh(sphereVbo,sphereVertexCount,multiply(translate(x,y,z),scale(sx,sy,sz)),r,g,b);
}

void drawDesk(float x,float z) {
    box(x,0.92f,z,1.75f,0.18f,1.05f,0.48f,0.29f,0.16f);
    for(float dx : {-0.72f,0.72f}) for(float dz : {-0.38f,0.38f})
        box(x+dx,0.46f,z+dz,0.12f,0.92f,0.12f,0.30f,0.20f,0.12f);
    box(x,0.48f,z+1.05f,0.82f,0.12f,0.78f,0.18f,0.22f,0.31f);
    box(x,0.91f,z+1.42f,0.82f,0.95f,0.12f,0.19f,0.24f,0.34f);
}
void drawStudent(float x,float z,float shirtR,float shirtG,float shirtB) {
    // Rounded low-poly student fallback mesh: ellipsoids instead of block heads/limbs.
    ellipsoid(x,1.02f,z,0.72f,0.92f,0.40f,shirtR,shirtG,shirtB);
    ellipsoid(x,2.03f,z,0.58f,0.62f,0.58f,0.82f,0.64f,0.49f);
    ellipsoid(x,2.09f,z-0.04f,0.62f,0.28f,0.61f,0.20f,0.13f,0.09f);
    ellipsoid(x-0.48f,1.14f,z,0.23f,0.64f,0.24f,shirtR*0.88f,shirtG*0.88f,shirtB*0.88f);
    ellipsoid(x+0.48f,1.14f,z,0.23f,0.64f,0.24f,shirtR*0.88f,shirtG*0.88f,shirtB*0.88f);
    ellipsoid(x-0.20f,0.30f,z,0.22f,0.48f,0.23f,0.12f,0.14f,0.19f);
    ellipsoid(x+0.20f,0.30f,z,0.22f,0.48f,0.23f,0.12f,0.14f,0.19f);
    ellipsoid(x-0.13f,2.05f,z-0.53f,0.055f,0.07f,0.04f,0.05f,0.05f,0.05f);
    ellipsoid(x+0.13f,2.05f,z-0.53f,0.055f,0.07f,0.04f,0.05f,0.05f,0.05f);
}

void drawWorld() {
    const Vec3 eye{playerX,1.64f+jumpHeight,playerZ};
    const Vec3 direction{std::sin(yaw),-0.035f,-std::cos(yaw)};
    const Vec3 target{eye.x+direction.x,eye.y+direction.y,eye.z+direction.z};
    viewProjection=multiply(perspective(68.0f*kPi/180.0f,float(framebufferWidth)/float(framebufferHeight),0.08f,100.0f),lookAt(eye,target,{0,1,0}));
    glUseProgram(shaderProgram);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDisable(GL_CULL_FACE);
    glClearColor(0.055f,0.075f,0.10f,1.0f);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

    // School corridor and classroom floor.
    box(0,-0.18f,-14.0f,12.0f,0.35f,60.0f,0.36f,0.37f,0.38f);
    box(0,-0.18f,-31.0f,22.0f,0.35f,30.0f,0.40f,0.40f,0.38f);
    box(-6.0f,2.30f,-3.0f,0.32f,4.6f,30.0f,0.63f,0.66f,0.68f);
    box( 6.0f,2.30f,-3.0f,0.32f,4.6f,30.0f,0.56f,0.60f,0.64f);
    box(-11.0f,2.30f,-30.0f,0.32f,4.6f,28.0f,0.61f,0.64f,0.66f);
    box( 11.0f,2.30f,-30.0f,0.32f,4.6f,28.0f,0.56f,0.59f,0.62f);
    box(0,4.75f,-4.0f,12.0f,0.30f,28.0f,0.27f,0.30f,0.35f);
    box(0,4.75f,-30.0f,22.0f,0.30f,28.0f,0.30f,0.33f,0.37f);

    // Corridor baseboards, wall doors and ceiling lights.
    for(int i=0;i<5;++i) {
        const float z=-2.0f-float(i)*5.0f;
        box(-5.78f,0.20f,z,0.12f,0.32f,1.65f,0.31f,0.20f,0.14f);
        box( 5.78f,0.20f,z,0.12f,0.32f,1.65f,0.31f,0.20f,0.14f);
        box(-5.78f,1.75f,z,0.18f,2.95f,1.58f,0.34f,0.22f,0.15f);
        box( 5.78f,1.75f,z,0.18f,2.95f,1.58f,0.34f,0.22f,0.15f);
        box(-5.64f,1.72f,z-0.55f,0.07f,0.18f,0.07f,0.82f,0.68f,0.27f);
        box( 5.64f,1.72f,z-0.55f,0.07f,0.18f,0.07f,0.82f,0.68f,0.27f);
        box(0,4.54f,z,2.0f,0.08f,0.42f,0.83f,0.82f,0.67f);
    }

    // Far classroom wall with a working central door.
    box(-5.2f,2.2f,kHallEndZ,13.6f,4.4f,0.30f,0.55f,0.59f,0.62f);
    box( 5.2f,2.2f,kHallEndZ,13.6f,4.4f,0.30f,0.55f,0.59f,0.62f);
    box(0,4.45f,kHallEndZ,2.8f,0.35f,0.30f,0.55f,0.59f,0.62f);
    const float doorRot=doorOpen?1.45f:0.0f;
    const float doorX=doorOpen?1.18f:0.0f;
    box(doorX,1.42f,kHallEndZ-0.04f,2.45f,2.84f,0.18f,0.31f,0.17f,0.12f,doorRot);
    box(doorX+0.75f,1.35f,kHallEndZ-0.16f,0.10f,0.20f,0.10f,0.86f,0.70f,0.28f,doorRot);

    // Classroom desks, chairs and student characters.
    const float deskX[6]={-8.0f,-4.0f,0.0f,4.0f,8.0f,-8.0f};
    const float deskZ[6]={-25.0f,-25.0f,-25.0f,-25.0f,-25.0f,-34.0f};
    for(int i=0;i<5;++i) drawDesk(deskX[i],deskZ[i]);
    drawDesk(-4.0f,-34.0f); drawDesk(0.0f,-34.0f); drawDesk(4.0f,-34.0f); drawDesk(8.0f,-34.0f);
    drawStudent(-9.0f,-28.0f,0.14f,0.29f,0.52f);
    drawStudent( 9.0f,-31.0f,0.50f,0.17f,0.20f);
    drawStudent( 0.0f,-39.0f,0.20f,0.42f,0.25f);

    // 20 3D exploration markers; activated markers change from gold to green.
    for(int i=0;i<20;++i) {
        const int col=i%5, row=i/5;
        const float x=-8.0f+float(col)*4.0f;
        const float z=-22.0f-float(row)*4.3f;
        const float pulse=visited[i]?0.35f:0.55f;
        box(x,0.55f,z,0.42f,0.42f,0.42f,visited[i]?0.18f:pulse,visited[i]?0.78f:0.52f,visited[i]?0.30f:0.12f);
    }

    if(debugMode) {
        // Bright wireframe-like collision bounds made from thin 3D boxes.
        box(-6.0f,2.3f,-3.0f,0.06f,4.7f,30.0f,1.0f,0.08f,0.08f);
        box( 6.0f,2.3f,-3.0f,0.06f,4.7f,30.0f,1.0f,0.08f,0.08f);
        for(int i=0;i<5;++i) {
            const float x=deskX[i], z=deskZ[i];
            box(x,0.9f,z,1.95f,1.95f,1.25f,1.0f,0.1f,0.1f);
        }
    }
}

std::array<uint8_t,7> glyph(char c) {
    static const std::array<std::array<uint8_t,7>,36> glyphs = {{
        {{14,17,19,21,25,17,14}},{{4,12,4,4,4,4,14}},{{14,17,1,2,4,8,31}},{{30,1,1,14,1,1,30}},
        {{2,6,10,18,31,2,2}},{{31,16,16,30,1,1,30}},{{6,8,16,30,17,17,14}},{{31,1,2,4,8,8,8}},
        {{14,17,17,14,17,17,14}},{{14,17,17,15,1,2,12}},{{14,17,17,31,17,17,17}},{{30,17,17,30,17,17,30}},
        {{14,17,16,16,16,17,14}},{{30,17,17,17,17,17,30}},{{31,16,16,30,16,16,31}},{{31,16,16,30,16,16,16}},
        {{14,17,16,23,17,17,15}},{{17,17,17,31,17,17,17}},{{14,4,4,4,4,4,14}},{{7,2,2,2,2,18,12}},
        {{17,18,20,24,20,18,17}},{{16,16,16,16,16,16,31}},{{17,27,21,21,17,17,17}},{{17,25,21,19,17,17,17}},
        {{14,17,17,17,17,17,14}},{{30,17,17,30,16,16,16}},{{14,17,17,17,21,18,13}},{{30,17,17,30,20,18,17}},
        {{15,16,16,14,1,1,30}},{{31,4,4,4,4,4,4}},{{17,17,17,17,17,17,14}},{{17,17,17,17,17,10,4}},
        {{17,17,17,21,21,21,10}},{{17,17,10,4,10,17,17}},{{17,17,10,4,4,4,4}},{{31,1,2,4,8,16,31}}
    }};
    static const std::array<std::array<uint8_t,7>,10> digits = {{
        {{14,17,19,21,25,17,14}},{{4,12,4,4,4,4,14}},{{14,17,1,2,4,8,31}},{{30,1,1,14,1,1,30}},
        {{2,6,10,18,31,2,2}},{{31,16,16,30,1,1,30}},{{6,8,16,30,17,17,14}},{{31,1,2,4,8,8,8}},
        {{14,17,17,14,17,17,14}},{{14,17,17,15,1,2,12}}
    }};
    if(c>='a'&&c<='z') c=char(c-'a'+'A');
    if(c>='A'&&c<='Z') return glyphs[static_cast<size_t>(c-'A')];
    if(c>='0'&&c<='9') return digits[static_cast<size_t>(c-'0')];
    switch(c) {
        case ':': return {{0,4,4,0,4,4,0}};
        case '/': return {{1,2,2,4,8,8,16}};
        case '-': return {{0,0,0,31,0,0,0}};
        case '.': return {{0,0,0,0,0,12,12}};
        case '!': return {{4,4,4,4,4,0,4}};
        case '?': return {{14,17,1,2,4,0,4}};
        case '+': return {{0,4,4,31,4,4,0}};
        case '_': return {{0,0,0,0,0,0,31}};
        default: return {{0,0,0,0,0,0,0}};
    }
}
std::vector<Vertex> uiVertices;
void uiRect(float x,float y,float w,float h,float r,float g,float b,float a=0.94f) {
    const float sx=float(framebufferWidth)/1280.0f, sy=float(framebufferHeight)/720.0f;
    x*=sx; y*=sy; w*=sx; h*=sy;
    const float l=2.0f*x/framebufferWidth-1.0f, rr=2.0f*(x+w)/framebufferWidth-1.0f;
    const float t=1.0f-2.0f*y/framebufferHeight, bb=1.0f-2.0f*(y+h)/framebufferHeight;
    const Vertex a0{l,bb,0,r,g,b,a}, a1{rr,bb,0,r,g,b,a}, a2{rr,t,0,r,g,b,a}, a3{l,t,0,r,g,b,a};
    uiVertices.insert(uiVertices.end(),{a0,a1,a2,a0,a2,a3});
}
void uiText(float x,float y,const std::string& str,int scalePx=2,float r=0.92f,float g=0.94f,float b=0.98f) {
    const float sx=float(framebufferWidth)/1280.0f, sy=float(framebufferHeight)/720.0f;
    int origin=static_cast<int>(x);
    for(char c:str) {
        if(c=='\n') { y+=9.0f*scalePx/sy; x=float(origin); continue; }
        const auto rows=glyph(c);
        for(int row=0;row<7;++row) for(int col=0;col<5;++col)
            if(rows[row]&(1u<<(4-col))) uiRect(x+col*scalePx/sx,y+row*scalePx/sy,scalePx/sx,scalePx/sy,r,g,b,1.0f);
        x+=6.0f*scalePx/sx;
    }
}
void flushUi() {
    if(uiVertices.empty()) return;
    glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(shaderProgram); const Mat4 id=identity();
    glUniformMatrix4fv(mvpLocation,1,GL_FALSE,id.v); glUniform4f(tintLocation,1,1,1,1);
    glBindBuffer(GL_ARRAY_BUFFER,uiVbo);
    glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(uiVertices.size()*sizeof(Vertex)),uiVertices.data(),GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(static_cast<GLuint>(positionLocation)); glEnableVertexAttribArray(static_cast<GLuint>(colorLocation));
    glVertexAttribPointer(static_cast<GLuint>(positionLocation),3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(0));
    glVertexAttribPointer(static_cast<GLuint>(colorLocation),4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<const void*>(3*sizeof(float)));
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(uiVertices.size()));
    glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); uiVertices.clear();
}
void panel(float x,float y,float w,float h) { uiRect(x,y,w,h,0.035f,0.055f,0.085f,0.90f); uiRect(x,y,w,2,0.30f,0.48f,0.62f,1); }
void drawUi() {
    uiVertices.clear();
    if(screen==Screen::Menu) {
        uiRect(0,0,1280,720,0.025f,0.04f,0.065f,1);
        panel(105,95,1070,530);
        uiText(165,150,"ONYX SCHOOL",5,0.96f,0.82f,0.48f);
        uiText(170,215,"NINTENDO SWITCH 3D EDITION",2);
        uiText(185,300,"A - START GAME",3);
        uiText(185,350,"X - START TUTORIAL",3);
        uiText(185,400,"Y - SKIP TUTORIAL",3);
        uiText(185,500,"LEFT STICK MOVE  RIGHT STICK LOOK",2,0.65f,0.78f,0.88f);
        uiText(185,535,"A INTERACT  B JUMP  PLUS PAUSE  MINUS DEBUG",2,0.65f,0.78f,0.88f);
    } else {
        panel(18,18,525,82);
        const int minute=std::min(359,static_cast<int>(dayElapsed));
        char clock[24]{}; std::snprintf(clock,sizeof(clock),"%02d:%02d",6+minute/60,minute%60);
        uiText(34,32,std::string("ONYX SCHOOL  ")+clock,2,0.96f,0.82f,0.48f);
        if(!doorOpen) uiText(34,62,"MISSION: OPEN THE CLASSROOM DOOR",1);
        else uiText(34,62,"EXPLORE SCHOOL: "+std::to_string(roomsVisited)+"/20",1);
        if(showOverlay) {
            panel(1015,18,245,82);
            char fpsText[32]{}; std::snprintf(fpsText,sizeof(fpsText),"FPS: %.0f",fps);
            uiText(1030,32,fpsText,2,0.50f,0.90f,0.65f);
            uiText(1030,61,"GPU TEGRA X1",1);
            uiText(1030,78,"RAM SHARED",1);
        }
        panel(18,624,600,76);
        uiText(32,640,"LEFT STICK MOVE  RIGHT STICK LOOK",1);
        uiText(32,660,"A INTERACT  B JUMP  PLUS PAUSE  MINUS DEBUG",1);
        if(screen==Screen::Tutorial) {
            panel(260,185,760,330); uiText(295,220,"TUTORIAL",3,0.96f,0.82f,0.48f);
            const char* steps[4]={"MOVE WITH THE LEFT STICK","LOOK WITH THE RIGHT STICK","PRESS A TO OPEN THE DOOR","EXPLORE THE 20 SCHOOL MARKERS"};
            uiText(300,285,steps[std::min(3,tutorialStep)],2);
            uiText(300,390,"PRESS A TO CONTINUE OR Y TO SKIP",1,0.65f,0.82f,0.95f);
        } else if(screen==Screen::Paused) {
            panel(390,245,500,220); uiText(485,285,"PAUSED",4,0.96f,0.82f,0.48f);
            uiText(455,365,"PLUS TO RESUME  B TO MENU",2);
        } else if(screen==Screen::DayEnd) {
            panel(340,220,600,270); uiText(440,265,"DAY COMPLETE",3,0.96f,0.82f,0.48f);
            uiText(430,345,"EXPLORED "+std::to_string(roomsVisited)+" OF 20",2);
            uiText(410,410,"A RESTART  B RETURN TO MENU",1);
        }
        if(debugMode) {
            panel(835,525,425,175); uiText(855,543,"DEBUG MODE",2,1.0f,0.72f,0.36f);
            char pos[64]{}; std::snprintf(pos,sizeof(pos),"PLAYER X %.1f Z %.1f",playerX,playerZ);
            uiText(855,575,pos,1); uiText(855,596,"GRAVITY ENABLED",1);
            uiText(855,617,doorOpen?"DOOR OPEN":"DOOR CLOSED",1);
            uiText(855,638,"COLLISION: WALLS + DESKS",1);
        }
    }
    flushUi();
}

void saveProgress() {
    if(!sdMounted) return;
    (void)mkdir("sdmc:/switch",0777); (void)mkdir("sdmc:/switch/OnyxSchool",0777);
    std::ofstream f("sdmc:/switch/OnyxSchool/progress.txt");
    if(f) f << "tutorial=" << (tutorialDone?1:0) << "\nvisited=" << roomsVisited << "\nday=1\n";
}
void loadProgress() {
    if(!sdMounted) return;
    std::ifstream f("sdmc:/switch/OnyxSchool/progress.txt"); std::string line;
    while(std::getline(f,line)) {
        if(line.rfind("tutorial=",0)==0) tutorialDone=line.substr(9)=="1";
        else if(line.rfind("visited=",0)==0) {
            // Avoid std::stoi/try-catch: devkitA64 builds with -fno-exceptions.
            const char* value=line.c_str()+8;
            char* end=nullptr;
            const long parsed=std::strtol(value,&end,10);
            if(end!=value && *end=='\\0') roomsVisited=static_cast<int>(std::max(0L,std::min(20L,parsed)));
        }
    }
}
void startGame() {
    screen=Screen::Playing; playerX=0; playerZ=8; yaw=0; jumpHeight=0; jumpVelocity=0; dayElapsed=0;
    doorOpen=false; roomsVisited=0; std::fill(visited,visited+20,false);
}

bool collides(float x,float z) {
    if(z>10.0f || z<kRoomEndZ+1.0f) return true;
    const float sideLimit=(z>kHallEndZ-0.3f)?5.35f:10.3f;
    if(x < -sideLimit+kPlayerRadius || x > sideLimit-kPlayerRadius) return true;
    // The far wall blocks the whole doorway when closed; after opening, only the central opening is passable.
    if(z<kHallEndZ-0.10f && z>kHallEndZ-1.6f) {
        if(x < -1.60f+kPlayerRadius || x > 1.60f-kPlayerRadius) return true;
        if(!doorOpen) return true;
    }
    if(z<kHallEndZ-2.0f) {
        const float deskPositions[9][2]={{-8,-25},{-4,-25},{0,-25},{4,-25},{8,-25},{-4,-34},{0,-34},{4,-34},{8,-34}};
        for(const auto& d:deskPositions)
            if(std::fabs(x-d[0])<1.10f && std::fabs(z-d[1])<0.82f) return true;
    }
    return false;
}
void movePlayer(float dx,float dz) {
    const float nx=playerX+dx; if(!collides(nx,playerZ)) playerX=nx;
    const float nz=playerZ+dz; if(!collides(playerX,nz)) playerZ=nz;
}
void interact() {
    if(screen==Screen::Menu) { startGame(); return; }
    if(screen==Screen::Tutorial) { if(++tutorialStep>=4){tutorialDone=true;screen=Screen::Playing;saveProgress();} return; }
    if(screen!=Screen::Playing) return;
    if(std::fabs(playerZ-kHallEndZ)<3.3f && std::fabs(playerX)<2.4f) { doorOpen=true; return; }
}
void jump() { if(screen==Screen::Playing && jumpHeight<=0.001f) jumpVelocity=5.2f; }
void update(float dt,float moveX,float moveY,float lookX) {
    yaw += lookX*2.2f*dt;
    const float length=std::sqrt(moveX*moveX+moveY*moveY);
    if(length>1.0f) { moveX/=length; moveY/=length; }
    const float speed=4.2f;
    const float dx=(std::cos(yaw)*moveX+std::sin(yaw)*moveY)*speed*dt;
    const float dz=(std::sin(yaw)*moveX-std::cos(yaw)*moveY)*speed*dt;
    movePlayer(dx,dz);
    if(jumpVelocity!=0.0f || jumpHeight>0.0f) {
        jumpHeight+=jumpVelocity*dt; jumpVelocity-=12.5f*dt;
        if(jumpHeight<=0.0f){jumpHeight=0.0f;jumpVelocity=0.0f;}
    }
    dayElapsed+=dt;
    if(doorOpen) {
        for(int i=0;i<20;++i) {
            const int col=i%5,row=i/5;
            const float tx=-8.0f+float(col)*4.0f, tz=-22.0f-float(row)*4.3f;
            if(!visited[i] && std::fabs(playerX-tx)<1.45f && std::fabs(playerZ-tz)<1.45f) {
                visited[i]=true; roomsVisited++; saveProgress();
            }
        }
    }
    if(dayElapsed>=360.0f) { screen=Screen::DayEnd; saveProgress(); }
}
void deinitEgl() {
    if(eglDisplay!=EGL_NO_DISPLAY) {
        eglMakeCurrent(eglDisplay,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
        if(shaderProgram) glDeleteProgram(shaderProgram);
        if(cubeVbo) glDeleteBuffers(1,&cubeVbo);
        if(sphereVbo) glDeleteBuffers(1,&sphereVbo);
        if(uiVbo) glDeleteBuffers(1,&uiVbo);
        if(eglContext!=EGL_NO_CONTEXT) eglDestroyContext(eglDisplay,eglContext);
        if(eglSurface!=EGL_NO_SURFACE) eglDestroySurface(eglDisplay,eglSurface);
        eglTerminate(eglDisplay);
    }
}
} // namespace

int main(int, char**) {
    sdMounted = R_SUCCEEDED(fsdevMountSdmc());
    loadProgress();
    if(!initEgl()) { deinitEgl(); if(sdMounted) fsdevUnmountDevice("sdmc"); return 1; }
    if(!initShaders()) { deinitEgl(); if(sdMounted) fsdevUnmountDevice("sdmc"); return 2; }
    createMeshes();
    glViewport(0,0,framebufferWidth,framebufferHeight);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL);
    padConfigureInput(1,HidNpadStyleSet_NpadStandard);
    PadState pad; padInitializeDefault(&pad);
    double previous=double(armTicksToNs(armGetSystemTick()))/1.0e9;

    while(running && appletMainLoop()) {
        padUpdate(&pad);
        const u64 down=padGetButtonsDown(&pad);
        const double now=double(armTicksToNs(armGetSystemTick()))/1.0e9;
        const float dt=std::clamp(static_cast<float>(now-previous),0.001f,0.05f); previous=now;
        fpsAccumulator+=dt; ++fpsFrames;
        if(fpsAccumulator>=0.5f) { fps=float(fpsFrames)/fpsAccumulator; fpsFrames=0; fpsAccumulator=0; }

        if(down&HidNpadButton_Plus) {
            if(screen==Screen::Playing) screen=Screen::Paused;
            else if(screen==Screen::Paused) screen=Screen::Playing;
            else if(screen==Screen::Menu) running=false;
        }
        if(down&HidNpadButton_Minus) debugMode=!debugMode;
        if(down&HidNpadButton_A) {
            if(screen==Screen::Menu) startGame();
            else if(screen==Screen::Playing) interact();
            else if(screen==Screen::Tutorial) { if(++tutorialStep>=4){tutorialDone=true;screen=Screen::Playing;saveProgress();} }
            else if(screen==Screen::DayEnd) startGame();
        }
        if(down&HidNpadButton_B) {
            if(screen==Screen::Playing) jump();
            else if(screen==Screen::Paused || screen==Screen::DayEnd) screen=Screen::Menu;
        }
        if(down&HidNpadButton_X && screen==Screen::Menu) { tutorialStep=0; screen=Screen::Tutorial; }
        if(down&HidNpadButton_Y) {
            if(screen==Screen::Menu || screen==Screen::Tutorial) { tutorialDone=true; startGame(); saveProgress(); }
        }
        if(down&HidNpadButton_R) showOverlay=!showOverlay;

        if(screen==Screen::Playing) {
            const HidAnalogStickState left=padGetStickPos(&pad,0);
            const HidAnalogStickState right=padGetStickPos(&pad,1);
            const float lx=std::clamp(float(left.x)/32767.0f,-1.0f,1.0f);
            const float ly=std::clamp(float(left.y)/32767.0f,-1.0f,1.0f);
            const float rx=std::clamp(float(right.x)/32767.0f,-1.0f,1.0f);
            update(dt,lx,ly,rx);
        }

        drawWorld();
        drawUi();
        eglSwapBuffers(eglDisplay,eglSurface);
    }
    saveProgress();
    deinitEgl();
    if(sdMounted) fsdevUnmountDevice("sdmc");
    return 0;
}
