#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WIDTH 512
#define HEIGHT 512

static uint8_t *read_file(const char *path, size_t *size) {
    FILE *file = fopen(path, "rb");
    if (!file) { fprintf(stderr, "missing %s\n", path); return NULL; }
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t *data = malloc((size_t)length);
    if (!data || fread(data, 1, (size_t)length, file) != (size_t)length) { fclose(file); free(data); return NULL; }
    fclose(file);
    *size = (size_t)length;
    return data;
}

static void perspective(float *m, float fovy, float aspect, float near, float far) {
    float f = 1.0f / tanf(fovy * 0.5f);
    memset(m, 0, 64);
    m[0] = f / aspect;
    m[5] = f;
    m[10] = (far + near) / (near - far);
    m[11] = -1.0f;
    m[14] = (2.0f * far * near) / (near - far);
}

static void look_at(float *m, const float *eye, const float *target) {
    float f[3] = { target[0] - eye[0], target[1] - eye[1], target[2] - eye[2] };
    float fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    f[0] /= fl; f[1] /= fl; f[2] /= fl;
    float up[3] = { 0, 1, 0 };
    float s[3] = { f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0] };
    float sl = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    s[0] /= sl; s[1] /= sl; s[2] /= sl;
    float u[3] = { s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0] };
    memset(m, 0, 64);
    m[0] = s[0]; m[4] = s[1]; m[8] = s[2];
    m[1] = u[0]; m[5] = u[1]; m[9] = u[2];
    m[2] = -f[0]; m[6] = -f[1]; m[10] = -f[2];
    m[12] = -(s[0] * eye[0] + s[1] * eye[1] + s[2] * eye[2]);
    m[13] = -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]);
    m[14] = f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2];
    m[15] = 1.0f;
}

static void mul(float *o, const float *a, const float *b) {
    float r[16];
    for (int c = 0; c < 4; c++) for (int r0 = 0; r0 < 4; r0++) {
        r[c * 4 + r0] = a[r0] * b[c * 4] + a[4 + r0] * b[c * 4 + 1] + a[8 + r0] * b[c * 4 + 2] + a[12 + r0] * b[c * 4 + 3];
    }
    memcpy(o, r, 64);
}

static GLuint compile(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "shader %s\n", log);
        return 0;
    }
    return shader;
}

static int upload_ktx(const char *path) {
    size_t size = 0;
    uint8_t *data = read_file(path, &size);
    if (!data || size < 64) return 0;
    uint32_t internal, width, height, levels, kv;
    memcpy(&internal, data + 28, 4);
    memcpy(&width, data + 36, 4);
    memcpy(&height, data + 40, 4);
    memcpy(&levels, data + 56, 4);
    memcpy(&kv, data + 60, 4);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, (GLint)levels - 1);
    size_t offset = 64 + kv;
    for (uint32_t level = 0; level < levels; level++) {
        uint32_t bytes;
        memcpy(&bytes, data + offset, 4);
        offset += 4;
        uint32_t mip_w = width >> level ? width >> level : 1;
        uint32_t mip_h = height >> level ? height >> level : 1;
        glCompressedTexImage2D(GL_TEXTURE_2D, (GLint)level, internal, (GLsizei)mip_w, (GLsizei)mip_h, 0, (GLsizei)bytes, data + offset);
        offset += bytes;
    }
    free(data);
    return (int)texture;
}

int main(void) {
    size_t vert_size = 0, index_size = 0, json_size = 0;
    uint8_t *vertices = read_file("vertices.bin", &vert_size);
    uint8_t *indices = read_file("indices.bin", &index_size);
    uint8_t *json = read_file("draw.json", &json_size);
    if (!vertices || !indices || !json) return 1;
    float eye[3] = {0}, target[3] = {0};
    sscanf(strchr(strstr((char *)json, "\"eye\""), '['), "[%f, %f, %f]", &eye[0], &eye[1], &eye[2]);
    sscanf(strchr(strstr((char *)json, "\"target\""), '['), "[%f, %f, %f]", &target[0], &target[1], &target[2]);

    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, NULL, NULL)) { fprintf(stderr, "egl init failed\n"); return 2; }
    EGLint config_attr[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_NONE
    };
    EGLConfig config;
    EGLint config_count = 0;
    if (!eglChooseConfig(display, config_attr, &config, 1, &config_count) || config_count < 1) { fprintf(stderr, "egl config failed\n"); return 2; }
    EGLint surface_attr[] = { EGL_WIDTH, WIDTH, EGL_HEIGHT, HEIGHT, EGL_NONE };
    EGLSurface surface = eglCreatePbufferSurface(display, config, surface_attr);
    EGLint context_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    EGLContext context = eglCreateContext(display, config, EGL_NO_CONTEXT, context_attr);
    if (surface == EGL_NO_SURFACE || context == EGL_NO_CONTEXT || !eglMakeCurrent(display, surface, surface, context)) {
        fprintf(stderr, "egl context failed\n");
        return 2;
    }

    GLuint vs = compile(GL_VERTEX_SHADER,
        "#version 300 es\n"
        "layout(location=0) in vec3 p; layout(location=1) in vec3 n; layout(location=2) in vec2 uv;\n"
        "uniform mat4 mvp; out vec2 vUv; out vec3 vN;\n"
        "void main(){ vUv=uv; vN=n; gl_Position=mvp*vec4(p,1.0); }\n");
    GLuint fs = compile(GL_FRAGMENT_SHADER,
        "#version 300 es\n"
        "precision highp float;\n"
        "uniform sampler2D tex; uniform float sceneGain;\n"
        "in vec2 vUv; in vec3 vN; out vec4 color;\n"
        "vec3 aces(vec3 x){ x*=sceneGain; return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0); }\n"
        "void main(){\n"
        "  vec3 c=texture(tex,vUv).rgb;\n"
        "  vec3 N=normalize(vN); float ndl=max(0.0,dot(N, normalize(vec3(-0.58,0.48,-0.65))));\n"
        "  c*=mix(0.94,1.08,ndl);\n"
        "  c=pow(aces(c*1.12), vec3(0.4545));\n"
        "  color=vec4(c,1.0);\n"
        "}\n");
    if (!vs || !fs) return 2;
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) { fprintf(stderr, "link failed\n"); return 2; }

    GLuint vao, buffers[2], depth, color, fbo;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(2, buffers);
    glBindBuffer(GL_ARRAY_BUFFER, buffers[0]);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)vert_size, vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 76, (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 76, (void *)12);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 76, (void *)36);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffers[1]);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)index_size, indices, GL_STATIC_DRAW);

    glGenTextures(1, &color);
    glBindTexture(GL_TEXTURE_2D, color);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, WIDTH, HEIGHT);
    glGenRenderbuffers(1, &depth);
    glBindRenderbuffer(GL_RENDERBUFFER, depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, WIDTH, HEIGHT);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { fprintf(stderr, "fbo incomplete\n"); return 2; }

    if (!upload_ktx("tex0.ktx")) return 2;
    float proj[16], view[16], mvp[16];
    perspective(proj, 1.0f, 1.0f, 0.05f, 40.0f);
    look_at(view, eye, target);
    mul(mvp, proj, view);

    glViewport(0, 0, WIDTH, HEIGHT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    glClearColor(0.45f, 0.62f, 0.78f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(program);
    glUniformMatrix4fv(glGetUniformLocation(program, "mvp"), 1, GL_FALSE, mvp);
    glUniform1i(glGetUniformLocation(program, "tex"), 0);
    glUniform1f(glGetUniformLocation(program, "sceneGain"), 0.62f);
    glDrawElements(GL_TRIANGLES, (GLsizei)(index_size / 2), GL_UNSIGNED_SHORT, 0);

    uint8_t *pixels = malloc(WIDTH * HEIGHT * 4);
    glReadPixels(0, 0, WIDTH, HEIGHT, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    FILE *out = fopen("gles.rgba", "wb");
    fwrite(pixels, 1, WIDTH * HEIGHT * 4, out);
    fclose(out);
    uint32_t lit = 0;
    for (uint32_t i = 0; i < WIDTH * HEIGHT; i++) {
        if (pixels[i * 4] != 115 || pixels[i * 4 + 1] != 158 || pixels[i * 4 + 2] != 199) lit++;
    }
    printf("gles draw vertices %u indices %u lit %u err %d\n", (unsigned)(vert_size / 76), (unsigned)(index_size / 2), lit, glGetError());
    free(pixels);
    return lit ? 0 : 3;
}
