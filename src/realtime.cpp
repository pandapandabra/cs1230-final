#include "realtime.h"

#include <QCoreApplication>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QFile>
#include <iostream>
#include "settings.h"
#include "geometry.h"
#include "utils/sceneparser.h"
#include "utils/shaderloader.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include "environment/lsystem.h"
#include <glm/gtc/matrix_transform.hpp>
#include <random>
#include <glm/gtc/constants.hpp>
#include <QImage>
#include <QDebug>

constexpr int MAX_LIGHTS = 8;

namespace {
glm::vec3 rotateVector(glm::vec3 v, glm::vec3 axis, float angle) {
    axis = glm::normalize(axis);
    float c = std::cos(angle);
    float s = std::sin(angle);
    return v * c + glm::cross(axis, v) * s + axis * glm::dot(axis, v) * (1.f - c);
}
}

// ================== Rendering the Scene!

Realtime::Realtime(QWidget *parent)
    : QOpenGLWidget(parent)
{
    m_prev_mouse_pos = glm::vec2(size().width()/2, size().height()/2);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);

    m_keyMap[Qt::Key_W]       = false;
    m_keyMap[Qt::Key_A]       = false;
    m_keyMap[Qt::Key_S]       = false;
    m_keyMap[Qt::Key_D]       = false;
    m_keyMap[Qt::Key_Control] = false;
    m_keyMap[Qt::Key_Space]   = false;

    // If you must use this function, do not edit anything above this
}

//----------------------------------------------------------------------------------------

void Realtime::initializeGL() {
    std::cout << "NEW BUILD TEST 123" << std::endl;
    std::cout << "Source file: " << __FILE__ << std::endl;
    m_devicePixelRatio = this->devicePixelRatio();

    m_timer = startTimer(1000/60);
    m_elapsedTimer.start();

    // get size of screen
    m_screen_width = static_cast<int>(size().width() * m_devicePixelRatio);
    m_screen_height = static_cast<int>(size().height() * m_devicePixelRatio);
    m_fbo_width = m_screen_width;
    m_fbo_height = m_screen_height;

    // Initializing GL.
    // GLEW (GL Extension Wrangler) provides access to OpenGL functions.
    glewExperimental = GL_TRUE;
    GLenum err = glewInit();
    if (err != GLEW_OK) {
        std::cerr << "Error while initializing GL: " << glewGetErrorString(err) << std::endl;
    }
    std::cout << "OpenGL version: " << glGetString(GL_VERSION) << std::endl;
    std::cout << "GLSL version: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << std::endl;

    // Allows OpenGL to draw objects appropriately on top of one another
    glEnable(GL_DEPTH_TEST);
    // Tells OpenGL to only draw the front face
    glEnable(GL_CULL_FACE);
    // Tells OpenGL how big the screen is
    glViewport(0, 0, m_screen_width, m_screen_height);

    // Students: anything requiring OpenGL calls when the program starts should be done here

    // background
    glClearColor(0.55f, 0.72f, 0.85f, 1.f);
    glFrontFace(GL_CCW);
    glCullFace(GL_BACK);
    m_shader = ShaderLoader::createShaderProgram(":/resources/shaders/default.vert", ":/resources/shaders/default.frag");
    m_barkNormalMap = createNormalMap(true);
    m_groundNormalMap = createNormalMap(false);
    std::cout << "Vertex exists: " << QFile::exists(":/resources/shaders/sky.vert") << std::endl;
    std::cout << "Fragment exists: " << QFile::exists(":/resources/shaders/sky.frag") << std::endl;

    m_skyShader = ShaderLoader::createShaderProgram(":/resources/shaders/sky.vert", ":/resources/shaders/sky.frag");

    GLint linked = GL_FALSE;
    if (m_skyShader != 0) {
        glGetProgramiv(m_skyShader, GL_LINK_STATUS, &linked);
    }

    std::cout << "Sky shader ID: " << m_skyShader << std::endl;
    std::cout << "Sky linked: " << linked << std::endl;

    if (m_skyShader != 0 && !linked) {
        char log[2048]{};
        glGetProgramInfoLog(m_skyShader, sizeof(log), nullptr, log);
        std::cerr << log << std::endl;
    }

    float skyVertices[] = {
        -1.f, -1.f,
        3.f, -1.f,
        -1.f, 3.f
    };

    glGenVertexArrays(1, &m_skyVao);
    glGenBuffers(1, &m_skyVbo);

    glBindVertexArray(m_skyVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_skyVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(skyVertices), skyVertices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    m_grassTexture=loadTexture(":/resources/textures/grass_color.jpg");
    m_rockTexture=loadTexture(":/resources/textures/rock_color.png");
    m_barkTexture=loadTexture(":/resources/textures/bark_color.jpg");
    m_mudTexture=loadTexture(":/resources/textures/mud_color.png");
    m_flagTexture = loadTexture(":/resources/textures/crest.png");
    m_cloudTexture = createCloudTexture();
    createAllMeshes();
    m_flag.init();
    m_flag.setTexture(m_flagTexture);

    // create shadow shader and FBO
    m_shadow_2D_shader = ShaderLoader::createShaderProgram(":/resources/shaders/shadow_2D.vert", ":/resources/shaders/shadow_2D.frag");
    m_shadow_cube_shader = ShaderLoader::createShaderProgram(":/resources/shaders/shadow_cube.vert", ":/resources/shaders/shadow_cube.frag");
    makeShadowFBO();

    // create scene FBO to accept
    makeSceneFBO();

    // create post-processing shader, fullscreen quad, vao and vbo
    m_post_processing_shader = ShaderLoader::createShaderProgram(":/resources/shaders/post_process.vert", ":/resources/shaders/post_process.frag");
    initFullScreenQuad();
}

void Realtime::finish() {
    killTimer(m_timer);
    this->makeCurrent();
    glDeleteTextures(1, &m_cloudTexture);
    glDeleteVertexArrays(1, &m_skyVao);
    glDeleteBuffers(1, &m_skyVbo);

    if (m_skyShader != 0) {
        glDeleteProgram(m_skyShader);
        m_skyShader = 0;
    }
    glDeleteTextures(1, &m_barkNormalMap);
    glDeleteTextures(1, &m_groundNormalMap);
    glDeleteTextures(1,&m_grassTexture);
    glDeleteTextures(1,&m_rockTexture);
    glDeleteTextures(1,&m_barkTexture);
    glDeleteTextures(1,&m_mudTexture);
    glDeleteTextures(1, &m_flagTexture);

    // Students: anything requiring OpenGL calls when the program exits should be done here
    m_flag.cleanup();
    deleteMeshes();

    if (m_shader != 0) {
        glDeleteProgram(m_shader);
        m_shader = 0;
    }

    // delete shadow shader, relate FBO and textures
    glDeleteProgram(m_shadow_2D_shader);
    glDeleteProgram(m_shadow_cube_shader);
    glDeleteTextures(1, &m_shadow_texture_array);
    glDeleteFramebuffers(1, &m_shadow_fbo);

    // delete scene related FBO and textures
    glDeleteTextures(1, &m_scene_fbo_color_texture);
    glDeleteTextures(1, &m_scene_fbo_depth_texture);
    glDeleteFramebuffers(1, &m_scene_fbo);

    // delete post-processing shader, relate data
    glDeleteProgram(m_post_processing_shader);
    glDeleteBuffers(1, &m_fullscreen_vbo);
    glDeleteVertexArrays(1, &m_fullscreen_vao);

    this->doneCurrent();
}

void Realtime::resizeGL(int w, int h) {
    // delete old texture, framebuffer
    glDeleteTextures(1, &m_scene_fbo_color_texture);
    glDeleteTextures(1, &m_scene_fbo_depth_texture);
    glDeleteFramebuffers(1, &m_scene_fbo);

    // get size of screen
    m_screen_width = static_cast<int>(size().width() * m_devicePixelRatio);
    m_screen_height = static_cast<int>(size().height() * m_devicePixelRatio);
    m_fbo_width = m_screen_width;
    m_fbo_height = m_screen_height;

    // generate new scene fbo
    makeSceneFBO();

    // Tells OpenGL how big the screen is
    glViewport(0, 0, static_cast<int>(w * m_devicePixelRatio), static_cast<int>(h * m_devicePixelRatio));

    if (m_sceneLoaded) {
        updateProjectionMatrix();
    }

    update();
}

void Realtime::paintGL() {
    if (m_geometryDirty) {
        createAllMeshes();
    }

    if (m_forestDemo) {
        glClearColor(m_skyColor.r, m_skyColor.g, m_skyColor.b, 1.f);
    } else {
        glClearColor(0.55f, 0.72f, 0.85f, 1.f);
    }

    // shadow pass
    renderShadowMaps();

    // scene pass
    renderScene();

    // post-processing pass
    renderFullScreenQuad();
}

void Realtime::renderScene() {
    // bind scene FBO, use custom FBO to store render result
    glBindFramebuffer(GL_FRAMEBUFFER, m_scene_fbo);

    // set view port
    glViewport(0, 0, m_fbo_width, m_fbo_height);

    // Cull back-facing triangles -> draw only front-facing triangles
    glCullFace(GL_BACK);

    //------Mariia's code------
    // clear before drawing the sky
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    if (!m_sceneLoaded) return;

    if (m_forestDemo) {
        drawSky();
    }

    glUseProgram(m_shader);

    auto loc = [&](const std::string &name) {
        return glGetUniformLocation(m_shader, name.c_str());
    };

    // pass render filter to shader for style rendering
    glUniform1i(loc("renderFilter"), static_cast<int>(settings.renderFilter));

    // camera and lighting uniforms
    glUniformMatrix4fv(loc("uView"), 1, GL_FALSE, glm::value_ptr(m_view));
    glUniformMatrix4fv(loc("uProjection"), 1, GL_FALSE, glm::value_ptr(m_projection));

    glm::vec3 cameraPos = glm::vec3(m_cameraData.pos);
    glUniform3fv(loc("uCameraPos"), 1, glm::value_ptr(cameraPos));
    glUniform1f(loc("uKa"), m_renderData.globalData.ka);
    glUniform1f(loc("uKd"), m_renderData.globalData.kd);
    glUniform1f(loc("uKs"), m_renderData.globalData.ks);

    int lightCount = std::min(8, static_cast<int>(m_renderData.lights.size()));
    glUniform1i(loc("uLightCount"), lightCount);

    for (int i = 0; i < lightCount; i++) {
        const SceneLightData &light = m_renderData.lights[i];
        std::string prefix = "uLights[" + std::to_string(i) + "].";

        int type = 0;
        if (light.type == LightType::LIGHT_DIRECTIONAL) type = 1;
        if (light.type == LightType::LIGHT_SPOT) type = 2;

        glUniform1i(loc(prefix + "type"), type);
        glUniform3fv(loc(prefix + "color"), 1, glm::value_ptr(light.color));
        glUniform3fv(loc(prefix + "pos"), 1, glm::value_ptr(light.pos));
        glUniform3fv(loc(prefix + "dir"), 1, glm::value_ptr(light.dir));
        glUniform3fv(loc(prefix + "function"), 1, glm::value_ptr(light.function));
        glUniform1f(loc(prefix + "angle"), light.angle);
        glUniform1f(loc(prefix + "penumbra"), light.penumbra);
    }

    // pass shadow maps to shader
    setShadowUniforms(m_shader);
    glUniform3fv(loc("uWind"), 1, glm::value_ptr(m_flag.treeWind()));

    if (!m_statsTimer.isValid()) {
        m_statsTimer.start();
    }

    QElapsedTimer drawTimer;
    drawTimer.start();
    int drawCalls = 0;

    // assign material uniforms at each draw
    auto setMaterial = [&](const SceneMaterial &material) {
        glUniform3fv(loc("uAmbient"), 1, glm::value_ptr(material.cAmbient));
        glUniform3fv(loc("uDiffuse"), 1, glm::value_ptr(material.cDiffuse));
        glUniform3fv(loc("uSpecular"), 1, glm::value_ptr(material.cSpecular));
        glUniform1f(loc("uShininess"), material.shininess);
        glUniform3fv(loc("uEmissive"), 1, glm::value_ptr(material.cEmissive));
    };

    float nightFactor = m_forestDemo ? 1.f - m_sunIntensity : 0.f;
    glUniform1f(loc("uNightFactor"), nightFactor);

    // select the procedural normal map by primitive
    auto setNormalMap = [&](PrimitiveType type) {
        GLuint texture = 0;
        float strength = 1.f;
        glm::vec2 repeat(1.f);

        if (type == PrimitiveType::PRIMITIVE_CYLINDER) {
            texture = m_barkNormalMap;
            strength = 0.8f;
            repeat = glm::vec2(1.f, 2.f);
        } else if (type==PrimitiveType::PRIMITIVE_ISLAND_TOP) {
            texture = m_groundNormalMap;
            strength = 0.35f;
            repeat = glm::vec2(6.f);
        }

        bool enabled = m_forestDemo && m_useNormalMapping && texture != 0;

        glUniform1i(loc("uUseNormalMap"), enabled);
        glUniform1f(loc("uNormalStrength"), strength);
        glUniform2fv(loc("uUVRepeat"), 1, glm::value_ptr(repeat));

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, enabled ? texture : 0);
        glUniform1i(loc("uNormalMap"), 0);
    };

    // batch tree branches and leaves (when possible)
    bool instancing = m_forestDemo && m_useInstancing && !settings.extraCredit2;
    glUniform1i(loc("uInstanced"), GL_FALSE);

    if(instancing) {
        glUniform1i(loc("uSway"), GL_TRUE);
        setMaterial(m_branchMaterial);
        setNormalMap(PrimitiveType::PRIMITIVE_CYLINDER);
        setColorMap(PrimitiveType::PRIMITIVE_CYLINDER);
        drawInstancedMesh(PrimitiveType::PRIMITIVE_CYLINDER,m_branchModels);

        setMaterial(m_leafMaterial);
        setNormalMap(PrimitiveType::PRIMITIVE_SPHERE);
        setColorMap(PrimitiveType::PRIMITIVE_SPHERE);
        drawInstancedMesh(PrimitiveType::PRIMITIVE_SPHERE,m_leafModels);

        if(!m_branchModels.empty()) drawCalls++;
        if(!m_leafModels.empty()) drawCalls++;
    }

    // draw remaining shapes
    for (const RenderShapeData &shape : m_renderData.shapes) {
        PrimitiveType type = shape.primitive.type;

        if (instancing && shape.treeInstance) {
            continue;
        }

        setMaterial(shape.primitive.material);
        setNormalMap(type);
        setColorMap(shape.primitive.type);
        glUniform1i(loc("uSway"), shape.treeInstance || shape.primitive.type == PrimitiveType::PRIMITIVE_GRASS);
        drawMesh(type, shape.ctm);
        drawCalls++;
    }

    glUniform1i(loc("uInstanced"), GL_FALSE);
    glUniform1i(loc("uUseNormalMap"), GL_FALSE);
    glUniform1i(loc("uUseColorMap"), GL_FALSE);
    glUniform1i(loc("uUseMudMap"), GL_FALSE);
    glUniform1i(loc("uSway"), GL_FALSE);

    //Flag and Pole draw
    SceneMaterial poleMaterial{};
    poleMaterial.cAmbient = poleMaterial.cDiffuse = glm::vec4(0.6f, 0.6f, 0.62f, 1.f);
    poleMaterial.cSpecular = glm::vec4(0.8f, 0.8f, 0.8f, 1.f);
    poleMaterial.shininess = 40.f;
    setMaterial(poleMaterial);
    drawMesh(PrimitiveType::PRIMITIVE_CYLINDER, m_flag.poleMatrix());

    SceneMaterial capMaterial = poleMaterial;
    capMaterial.cAmbient = capMaterial.cDiffuse = glm::vec4(0.8f, 0.7f, 0.3f, 1.f);
    capMaterial.shininess = 60.f;
    setMaterial(capMaterial);
    drawMesh(PrimitiveType::PRIMITIVE_SPHERE, m_flag.capMatrix());

    m_flag.draw(m_shader);
    drawCalls += 3;


    // time stats
    m_statsFrames++;
    m_statsDrawMs += drawTimer.nsecsElapsed() / 1000000.0;

    if (m_statsTimer.elapsed() >= 1000) {
        double fps = 1000.0 * m_statsFrames / m_statsTimer.elapsed();
        std::cout << "Instancing: " << (instancing ? "ON" : "OFF")
                  << " | FPS: " << fps
                  << " | Draw calls: " << drawCalls
                  << " | CPU draw time: " << m_statsDrawMs / m_statsFrames
                  << " ms" << std::endl;
        m_statsFrames = 0;
        m_statsDrawMs = 0.0;
        m_statsTimer.restart();
    }

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);

    glUseProgram(0);
    //------Mariia's code end------

    // unbind the FBO
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

//--------------- level of detail -----------------

int Realtime::getLODParameter1() const {
    float factor = 1.f;
    if (settings.extraCredit1 && m_sceneLoaded) {
        size_t count = m_renderData.shapes.size();

        if (count >= 100) factor = 0.5f;
        else if (count >= 30) factor = 0.75f;
    }

    return std::max(1, static_cast<int>(settings.shapeParameter1 * factor));
}


int Realtime::getLODParameter2() const {
    float factor = 1.f;

    if (settings.extraCredit1 && m_sceneLoaded) {
        size_t count = m_renderData.shapes.size();

        if (count >= 100) factor = 0.5f;
        else if (count >= 30) factor = 0.75f;
    }
    return std::max(3, static_cast<int>(settings.shapeParameter2 * factor));
}


float Realtime::getDistanceLODFactor(const glm::mat4 &model) const {
    if (!settings.extraCredit2 || !m_sceneLoaded) return 1.f;

    glm::vec3 objectPos = glm::vec3(model * glm::vec4(0.f, 0.f, 0.f, 1.f));
    glm::vec3 cameraPos = glm::vec3(m_cameraData.pos);
    float distance = glm::length(objectPos - cameraPos);

    if (distance < 8.f) return 1.f;
    if (distance < 20.f) return 0.65f;
    return 0.35f;
}

std::pair<int, int> Realtime::getMeshParameters(const glm::mat4 &model) const {
    float factor = getDistanceLODFactor(model);
    int p1 = std::max(1, static_cast<int>(getLODParameter1() * factor));
    int p2 = std::max(3, static_cast<int>(getLODParameter2() * factor));
    return {p1, p2};
}


//--------------- Mesh creation and rendering

void Realtime::createMesh(PrimitiveType type, int p1, int p2) {

    std::vector<float> vertices = makeGeometry(type, p1, p2);

    if (vertices.empty()) {
        return;
    }

    Mesh mesh;

    if (type == PrimitiveType::PRIMITIVE_GLASS) {
        mesh.transparent = true;
    }

    mesh.vertexCount = static_cast<GLsizei>(vertices.size() / 8);

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);

    glBindVertexArray(mesh.vao);

    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);

    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    // vertex layout (pos, nor, uv)
    GLsizei stride = 8 * sizeof(float);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void *)(6 * sizeof(float)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    MeshKey key = {static_cast<int>(type), p1, p2};
    m_meshes[key] = mesh;
}

void Realtime::deleteMeshes() {
    for (auto &[key, mesh] : m_meshes) {
        if (mesh.vbo != 0) glDeleteBuffers(1, &mesh.vbo);
        if (mesh.vao != 0) glDeleteVertexArrays(1, &mesh.vao);
        if (mesh.instanceVbo != 0) {
            glDeleteBuffers(1, &mesh.instanceVbo);
        }
    }
    m_meshes.clear();
}

void Realtime::createAllMeshes() {
    // rebuild lazily on next draw
    deleteMeshes();
    m_geometryDirty = false;
}

void Realtime::drawMesh(PrimitiveType type, const glm::mat4 &model) {
    auto [p1, p2] = getMeshParameters(model);
    MeshKey key = {static_cast<int>(type), p1, p2};

    if (m_meshes.find(key) == m_meshes.end()) {
        createMesh(type, p1, p2);
    }

    auto it = m_meshes.find(key);
    if (it == m_meshes.end()) return;

    const Mesh &mesh = it->second;

    GLint modelLoc = glGetUniformLocation(m_shader, "uModel");
    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));

    glBindVertexArray(mesh.vao);
    glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
    glBindVertexArray(0);
}

void Realtime::drawInstancedMesh(PrimitiveType type, const std::vector<glm::mat4> &models) {
    if (models.empty()) {
        return;
    }

    int p1 = getLODParameter1();
    int p2 = getLODParameter2();

    MeshKey key = {static_cast<int>(type), p1, p2};

    if (m_meshes.find(key) == m_meshes.end()) {
        createMesh(type, p1, p2);
    }

    auto it = m_meshes.find(key);
    if (it == m_meshes.end()) {
        return;
    }

    Mesh &mesh = it->second;
    glBindVertexArray(mesh.vao);

    // upload the model matrices once per cached mesh
    if (mesh.instanceVbo == 0) {
        glGenBuffers(1, &mesh.instanceVbo);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.instanceVbo);
        glBufferData(GL_ARRAY_BUFFER, models.size() * sizeof(glm::mat4), models.data(), GL_STATIC_DRAW);

        for (int i = 0; i < 4; i++) {
            GLuint location = 3 + i;
            glEnableVertexAttribArray(location);
            glVertexAttribPointer(location, 4, GL_FLOAT, GL_FALSE, sizeof(glm::mat4), reinterpret_cast<void *>(i * sizeof(glm::vec4)));
            glVertexAttribDivisor(location, 1);
        }
    }

    glUniform1i(glGetUniformLocation(m_shader, "uInstanced"),GL_TRUE);
    glDrawArraysInstanced(GL_TRIANGLES, 0, mesh.vertexCount, static_cast<GLsizei>(models.size()));
    glUniform1i(glGetUniformLocation(m_shader, "uInstanced"), GL_FALSE);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}


//------------------Materials and Textures-----------------------------

GLuint Realtime::loadTexture(const QString &path) {
    QImage image(path);
    if(image.isNull()) {
        qWarning()<<"Failed to load texture:"<<path;
        return 0;
    }

    image=image.convertToFormat(QImage::Format_RGBA8888).flipped();

    GLuint texture;
    glGenTextures(1,&texture);
    glBindTexture(GL_TEXTURE_2D,texture);

    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8, image.width(),image.height(),0, GL_RGBA,GL_UNSIGNED_BYTE,image.constBits());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);

    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D,0);

    qDebug()<<"Loaded texture:"<<path;

    return texture;
}

GLuint Realtime::createNormalMap(bool bark) {
    const int size = 256;
    const float pi = glm::pi<float>();
    const float step = 1.f / size;

    std::vector<unsigned char> pixels(size * size * 3);

    auto height = [&](float u, float v) {
        if (bark) {
            return 0.6f * std::sin(2.f * pi * 12.f * u + std::sin(2.f * pi * 3.f * v)) + 0.3f * std::sin(2.f * pi * 24.f * u) + 0.1f * std::cos(2.f * pi * 5.f * v);
        }
        return 0.35f * std::sin(2.f * pi * (7.f * u + 9.f * v)) * std::cos(2.f * pi * (11.f * u - 5.f * v)) + 0.25f * std::sin(2.f * pi * (13.f * u - 17.f * v))
                                                                                                                  * std::cos(2.f * pi * (19.f * u + 23.f * v)) + 0.15f * std::sin(2.f * pi * (31.f * u + 29.f * v)) * std::cos(2.f * pi * (27.f * u - 33.f * v));
    };

    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float u = float(x) / size;
            float v = float(y) / size;
            // estimate the surface slope with central difference
            float dx = (height(u + step, v) - height(u - step, v)) / (2.f * step);
            float dy = (height(u, v + step) - height(u, v - step)) / (2.f * step);
            float strength = bark ? 0.025f : 0.012f;
            glm::vec3 normal = glm::normalize(glm::vec3(-dx * strength, -dy * strength, 1.f));
            glm::vec3 encoded = normal * 0.5f + 0.5f;
            int index = (y * size + x) * 3;
            pixels[index] = static_cast<unsigned char>(encoded.x * 255.f);
            pixels[index + 1] = static_cast<unsigned char>(encoded.y * 255.f);
            pixels[index + 2] = static_cast<unsigned char>(encoded.z * 255.f);
        }
    }

    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, size, size, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    return texture;
}

void Realtime::setColorMap(PrimitiveType type) {
    GLuint texture=0;
    glm::vec2 repeat(1.f);

    if(type==PrimitiveType::PRIMITIVE_ISLAND_TOP) {
        texture=m_grassTexture;
        repeat=glm::vec2(20.f,20.f);
    }
    else if(type==PrimitiveType::PRIMITIVE_ISLAND_ROCK) {
        texture=m_rockTexture;
        repeat=glm::vec2(16.f,4.f);
    }
    else if(type==PrimitiveType::PRIMITIVE_CYLINDER) {
        texture=m_barkTexture;
        repeat=glm::vec2(2.f,2.f);
    }

    glUniform1i(glGetUniformLocation(m_shader,"uUseColorMap"),texture!=0);
    glUniform2f(glGetUniformLocation(m_shader,"uColorRepeat"),repeat.x,repeat.y);

    // color map unit 5, mud map unit 6
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D,texture);
    glUniform1i(glGetUniformLocation(m_shader,"uColorMap"),5);
    bool useMud=type==PrimitiveType::PRIMITIVE_ISLAND_TOP&&m_mudTexture!=0;

    glUniform1i(glGetUniformLocation(m_shader,"uUseMudMap"),useMud);

    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D,useMud?m_mudTexture:0);
    glUniform1i(glGetUniformLocation(m_shader,"uMudMap"),6);

    glActiveTexture(GL_TEXTURE0);
}



// Scene and forest

void Realtime::loadTreeDemo() {
    m_renderData = {};

    // Global lighting coefficients
    m_renderData.globalData.ka = 0.4f;
    m_renderData.globalData.kd = 0.8f;
    m_renderData.globalData.ks = 0.2f;

    // Camera
    m_cameraData.pos = glm::vec4(12.f, 9.f, 22.f, 1.f);
    m_cameraData.look = glm::vec4(-12.f, -6.f, -22.f, 0.f);
    m_cameraData.up = glm::vec4(0.f, 1.f, 0.f, 0.f);
    m_cameraData.heightAngle = glm::radians(45.f);

    // Directional sunlight
    SceneLightData sun{};
    sun.id = 0;
    sun.type = LightType::LIGHT_DIRECTIONAL;
    sun.color = glm::vec4(1.f, 0.95f, 0.85f, 1.f);
    sun.dir = glm::vec4(-1.f, -2.f, -1.f, 0.f);

    m_renderData.lights.push_back(sun);

    // Helper function for adding geometry
    auto addShape = [&](PrimitiveType type, const glm::mat4 &model, const glm::vec3 &color, bool treeInstance = false) {

    RenderShapeData shape{};
    shape.primitive.type = type;
    shape.primitive.material.clear();
    shape.primitive.material.cAmbient = glm::vec4(color, 1.f);
    shape.primitive.material.cDiffuse = glm::vec4(color, 1.f);
    shape.primitive.material.cSpecular = glm::vec4(0.1f, 0.1f, 0.1f, 1.f);
    shape.primitive.material.shininess = 16.f;
    shape.ctm = model;
    shape.treeInstance = treeInstance;
    m_renderData.shapes.push_back(shape);
    };

    // Generate procedural tree
    std::mt19937 rng(12345);

    std::uniform_real_distribution<float> offset(-0.8f, 0.8f);
    std::uniform_real_distribution<float> scaleDist(0.75f, 1.35f);
    std::uniform_real_distribution<float> rotation(0.f, 360.f);
    std::uniform_real_distribution<float> angleDist(25.f, 45.f);

    std::vector<glm::vec3> treePositions;

    // Generate a 7 x 7 forest grid
    for (int x = -3; x <= 3; x++) {
        for (int z = -3; z <= 3; z++) {

            glm::vec3 position(x * 5.f + offset(rng), 0.f, z * 5.f + offset(rng));
            float distance=glm::length(position);

            if (distance<7.f||distance>17.f) {
                continue;
            }

            treePositions.push_back(position);

            environment::LSystemConfig config;
            config.iterations = 3;
            //config.angleDegrees = 32.f;
            config.angleDegrees = angleDist(rng);
            environment::TreeGeometry tree = environment::generateTree(config);

            // Position, rotate and scale each tree
            glm::mat4 transform = glm::translate(glm::mat4(1.f), position);
            transform = glm::rotate(transform, glm::radians(rotation(rng)), glm::vec3(0.f, 1.f, 0.f));
            transform = glm::scale(transform, glm::vec3(scaleDist(rng)));

            for (const auto &model : tree.branches) {
                addShape(PrimitiveType::PRIMITIVE_CYLINDER, transform * model, glm::vec3(0.38f, 0.22f, 0.10f), true);
            }

            for (const auto &model : tree.leaves) {
                addShape(PrimitiveType::PRIMITIVE_SPHERE, transform * model, glm::vec3(0.22f, 0.55f, 0.18f), true);
            }
        }
    }


    // rocks

    std::mt19937 rockRng(42);

    std::uniform_real_distribution<float> rockAngle(0.f, 2.f * glm::pi<float>());
    std::uniform_real_distribution<float> rockDistance(8.5f, 17.f);
    std::uniform_real_distribution<float> rockSize(0.5f, 1.8f);
    std::uniform_real_distribution<float> rockHeight(0.4f, 0.75f);
    std::uniform_real_distribution<float> rockColorVariation(-0.06f, 0.06f);
    std::vector<glm::vec3> rockPositions;

    int rocksPlaced = 0;

    for (int attempt = 0; attempt < 200 && rocksPlaced < 18; attempt++) {
        float angle = rockAngle(rockRng);
        float radius = rockDistance(rockRng);

        glm::vec3 position(radius * std::cos(angle), 0.f, radius * std::sin(angle));
        bool occupied = false;

        for (const auto &treePosition : treePositions) {
            if (glm::distance(position, treePosition) < 1.1f) {
                occupied = true;
                break;
            }
        }

        for (const auto &rockPosition : rockPositions) {
            if (glm::distance(position, rockPosition) < 1.4f) {
                occupied = true;
                break;
            }
        }

        if (occupied) {
            continue;
        }

        float size = rockSize(rockRng);
        float height = size * rockHeight(rockRng);
        rockPositions.push_back(position);

        glm::mat4 model = glm::translate(glm::mat4(1.f), position + glm::vec3(0.f, height * 0.15f, 0.f));
        model = glm::rotate(model, angle, glm::vec3(0.f, 1.f, 0.f));
        model = glm::scale(model, glm::vec3(size, height, size * 0.8f));
        float variation = rockColorVariation(rockRng);
        glm::vec3 color = glm::vec3(0.42f, 0.40f, 0.36f) + glm::vec3(variation);
        addShape(PrimitiveType::PRIMITIVE_SPHERE, model, color);
        rocksPlaced++;
    }

    // cabin
    glm::vec3 cabinPosition(-4.2f, 0.f, 1.5f);
    glm::vec3 woodColor(0.48f, 0.29f, 0.15f);
    glm::vec3 darkWood(0.22f, 0.13f, 0.07f);
    glm::vec3 roofColor(0.19f, 0.23f, 0.22f);
    glm::vec3 trimColor(0.77f, 0.69f, 0.52f);
    glm::vec3 windowColor(0.12f, 0.19f, 0.25f);

    auto cabinPart = [&](PrimitiveType type, glm::vec3 position, glm::vec3 dimensions, glm::vec3 color) {
        glm::mat4 model = glm::translate(glm::mat4(1.f), + position);
        model = glm::scale(model, dimensions);
        addShape(type, model, color);
    };

    // main body
    cabinPart(PrimitiveType::PRIMITIVE_CUBE, {0.f, 1.25f, 0.f}, {3.8f, 2.5f, 3.2f}, woodColor);
    // roof
    cabinPart(PrimitiveType::PRIMITIVE_GABLE_ROOF, {0.f, 3.175f, 0.f}, {4.3f, 1.35f, 3.7f}, roofColor);
    // foundation
    cabinPart(PrimitiveType::PRIMITIVE_CUBE, {0.f, 0.12f, 0.f}, {4.f, 0.24f, 3.4f}, darkWood);
    // front door
    cabinPart(PrimitiveType::PRIMITIVE_CUBE, {0.f, 0.95f, 1.63f}, {0.8f, 1.9f, 0.12f}, darkWood);
    // door handle
    cabinPart(PrimitiveType::PRIMITIVE_SPHERE, {0.27f, 0.95f, 1.73f}, {0.09f, 0.09f, 0.09f}, {0.7f, 0.55f, 0.2f});
    // chimney
    cabinPart(PrimitiveType::PRIMITIVE_CUBE, {1.1f, 3.55f, -0.65f}, {0.48f, 1.4f, 0.48f}, {0.35f, 0.22f, 0.18f});
    // front porch step
    cabinPart(PrimitiveType::PRIMITIVE_CUBE, {0.f, 0.1f, 1.95f}, {1.5f, 0.2f, 0.7f}, darkWood);
    for (float x : {-1.2f, 1.2f}) {
        // window frame
        cabinPart(PrimitiveType::PRIMITIVE_CUBE, {x, 1.45f, 1.63f}, {0.85f, 0.9f, 0.12f}, trimColor);
        // window glass
        cabinPart(PrimitiveType::PRIMITIVE_CUBE, {x, 1.45f, 1.71f}, {0.68f, 0.73f, 0.06f}, windowColor);
        m_renderData.shapes.back()
            .primitive.material.cEmissive = glm::vec4(1.f, 0.65f, 0.18f, 1.f);
        // vertical window divider
        cabinPart(PrimitiveType::PRIMITIVE_CUBE, {x, 1.45f, 1.76f}, {0.055f, 0.75f, 0.04f}, trimColor);
        // horizontal window divider
        cabinPart(PrimitiveType::PRIMITIVE_CUBE, {x, 1.45f, 1.76f}, {0.7f, 0.055f, 0.04f}, trimColor);
    }

    // cabin lights

    for (float x : {-1.2f, 1.2f}) {
        SceneLightData windowLight{};
        windowLight.id = static_cast<int>(m_renderData.lights.size());
        windowLight.type = LightType::LIGHT_DIRECTIONAL;
        windowLight.pos = glm::vec4(cabinPosition + glm::vec3(x, 1.45f, 2.05f), 1.f);
        windowLight.color = glm::vec4(0.f, 0.f, 0.f, 1.f);
        windowLight.function = glm::vec3(1.f, 0.22f, 0.35f);
        m_renderData.lights.push_back(windowLight);
    }

    // grass
    std::mt19937 grassRng(101);
    std::uniform_real_distribution<float> grassAngle(0.f, 2.f * glm::pi<float>());
    std::uniform_real_distribution<float> grassRadius(7.5f, 17.5f);
    std::uniform_real_distribution<float> grassScale(0.4f, 0.9f);
    std::uniform_real_distribution<float> grassColor(0.f, 0.15f);

    int grassPlaced = 0;

    for (int attempt = 0; attempt < 200 && grassPlaced < 60; attempt++) {

        float angle = grassAngle(grassRng);
        float radius = grassRadius(grassRng);
        glm::vec3 position(radius * std::cos(angle), 0.f, radius * std::sin(angle));
        bool occupied = false;

        for (const auto &rockPosition : rockPositions) {
            if (glm::distance(position, rockPosition) < 0.8f) {
                occupied = true;
                break;
            }
        }

        if (occupied) {
            continue;
        }

        float scale = grassScale(grassRng);
        glm::mat4 model = glm::translate(glm::mat4(1.f), position);
        model = glm::rotate(model, angle, glm::vec3(0.f, 1.f, 0.f));
        model = glm::scale(model, glm::vec3(scale));
        glm::vec3 color(0.20f, 0.38f + grassColor(grassRng), 0.10f);
        addShape(PrimitiveType::PRIMITIVE_GRASS, model, color);

        grassPlaced++;
    }

    // Ground
    glm::mat4 ground = glm::translate(glm::mat4(1.f), glm::vec3(0.f, -0.1f, 0.f));
    ground = glm::scale(glm::mat4(1.f), glm::vec3(42.f,1.f,42.f));
    addShape(PrimitiveType::PRIMITIVE_ISLAND_TOP, ground, glm::vec3(0.32f, 0.43f, 0.22f));
    addShape(PrimitiveType::PRIMITIVE_ISLAND_ROCK,ground,glm::vec3(0.38f,0.34f,0.30f));
    m_forestDemo = true;
    m_branchModels.clear();
    m_leafModels.clear();

    // more light
    loadStreetLampModel();
    loadSpotLightModel();

    for (const RenderShapeData &shape : m_renderData.shapes) {

        if (!shape.treeInstance) {
            continue;
        }

        if (shape.primitive.type == PrimitiveType::PRIMITIVE_CYLINDER) {
            m_branchModels.push_back(shape.ctm);
            m_branchMaterial = shape.primitive.material;
        } else if (shape.primitive.type == PrimitiveType::PRIMITIVE_SPHERE) {
            m_leafModels.push_back(shape.ctm);
            m_leafMaterial = shape.primitive.material;
        }
    }

    std::cout << "Branch instances: "
              << m_branchModels.size() << std::endl;

    std::cout << "Leaf instances: "
              << m_leafModels.size() << std::endl;


    m_sceneLoaded = true;
    m_flag.reset();
    m_geometryDirty = true;
    updateSun();

    updateViewMatrix();
    updateProjectionMatrix();
    update();
}

void Realtime::loadStreetLampModel() {
    // ---------------- Street Lamp ----------------

    glm::vec3 lampPosition(-3.5f, 0.f, 3.f);
    float lampScale = 0.4f;

    glm::vec3 metalColor(0.08f, 0.08f, 0.09f);
    glm::vec3 darkMetalColor(0.09f, 0.09f, 0.10f);
    glm::vec3 glassColor(0.9f, 0.84f, 0.68f);

    auto lampPart = [&](PrimitiveType type,
                        glm::vec3 position,
                        glm::vec3 dimensions,
                        glm::vec3 diffuse,
                        glm::vec3 specular,
                        float shininess,
                        glm::vec3 axis = glm::vec3(0.f, 1.f, 0.f),
                        float angle = 0.f) {

        glm::mat4 model = glm::translate(glm::mat4(1.f), lampPosition);
        model = glm::scale(model, glm::vec3(lampScale));
        model = glm::translate(model, position);
        model = glm::rotate(model, glm::radians(angle), glm::normalize(axis));
        model = glm::scale(model, dimensions);

        RenderShapeData shape{};
        shape.primitive.type = type;
        shape.primitive.material.clear();
        shape.primitive.material.cDiffuse = glm::vec4(diffuse, 1.f);
        shape.primitive.material.cSpecular = glm::vec4(specular, 1.f);
        shape.primitive.material.shininess = shininess;
        shape.ctm = model;
        shape.treeInstance = false;

        if (type == PrimitiveType::PRIMITIVE_GLASS) {
            shape.primitive.material.cEmissive =
                glm::vec4(1.f, 0.85f, 0.62f, 1.f);
        }

        m_renderData.shapes.push_back(shape);
    };

    // Specular coefficients
    glm::vec3 metalSpecular(0.35f);
    glm::vec3 poleSpecular(0.4f);
    glm::vec3 glassSpecular(0.25f);

    // ---------------- Base ----------------

    // Simplified base
    lampPart(PrimitiveType::PRIMITIVE_CYLINDER,
             {0.f, 0.15f, 0.f},
             {0.85f, 0.30f, 0.85f},
             metalColor, metalSpecular, 30.f);

    // ---------------- Pole ----------------

    // Main pole
    lampPart(PrimitiveType::PRIMITIVE_CYLINDER,
             {0.f, 2.95f, 0.f},
             {0.22f, 5.30f, 0.22f},
             darkMetalColor, poleSpecular, 35.f);

    // Lantern bottom
    lampPart(PrimitiveType::PRIMITIVE_CYLINDER,
             {0.f, 5.60f, 0.f},
             {0.50f, 0.08f, 0.50f},
             metalColor, metalSpecular, 30.f);

    // ---------------- Glass panels ----------------

    lampPart(PrimitiveType::PRIMITIVE_GLASS,
             {0.f, 5.945f, 0.18f},
             {0.38f, 0.65f, 0.02f},
             glassColor, glassSpecular, 20.f);

    lampPart(PrimitiveType::PRIMITIVE_GLASS,
             {0.f, 5.945f, -0.18f},
             {0.38f, 0.65f, 0.02f},
             glassColor, glassSpecular, 20.f);

    lampPart(PrimitiveType::PRIMITIVE_GLASS,
             {0.18f, 5.945f, 0.f},
             {0.02f, 0.65f, 0.38f},
             glassColor, glassSpecular, 20.f);

    lampPart(PrimitiveType::PRIMITIVE_GLASS,
             {-0.18f, 5.945f, 0.f},
             {0.02f, 0.65f, 0.38f},
             glassColor, glassSpecular, 20.f);

    // ---------------- Lantern frame ----------------

    for (float x : {-0.19f, 0.19f}) {
        for (float z : {-0.19f, 0.19f}) {
            lampPart(PrimitiveType::PRIMITIVE_GLASS,
                     {x, 5.945f, z},
                     {0.035f, 0.65f, 0.035f},
                     metalColor, metalSpecular, 30.f);
        }
    }

    // ---------------- Lantern roof ----------------

    // Roof base
    lampPart(PrimitiveType::PRIMITIVE_CYLINDER,
             {0.f, 6.30f, 0.f},
             {0.80f, 0.10f, 0.80f},
             metalColor, metalSpecular, 30.f);

    // Roof
    lampPart(PrimitiveType::PRIMITIVE_CONE,
             {0.f, 6.48f, 0.f},
             {0.80f, 0.30f, 0.80f},
             metalColor, metalSpecular, 30.f);

    // Roof decoration
    lampPart(PrimitiveType::PRIMITIVE_SPHERE,
             {0.f, 6.69f, 0.f},
             {0.12f, 0.14f, 0.12f},
             metalColor, poleSpecular, 35.f);

    // ---------------- Street Lamp Light ----------------

    SceneLightData lampLight{};
    lampLight.id = static_cast<int>(m_renderData.lights.size());
    lampLight.type = LightType::LIGHT_POINT;
    lampLight.pos = glm::vec4(
        lampPosition + lampScale * glm::vec3(0.f, 5.945f, 0.f),
        1.f
    );
    lampLight.color = glm::vec4(1.f, 0.85f, 0.62f, 1.f);
    lampLight.function = glm::vec3(
        0.35f, 0.015f, 0.004f
    );
    m_renderData.lights.push_back(lampLight);
}

void Realtime::loadSpotLightModel() {
    // ---------------- Spotlight Position ----------------
    glm::mat4 poleModel = m_flag.poleMatrix();

    // Get the world-space center of the flagpole
    glm::vec3 poleCenter = glm::vec3(poleModel * glm::vec4(0.f, 0.f, 0.f, 1.f));

    // Get the world-space top of the flagpole
    glm::vec3 poleTop = glm::vec3(poleModel * glm::vec4(0.f, 0.5f, 0.f, 1.f));

    // Approximate the center of the flag
    glm::vec3 targetPosition = poleTop + glm::vec3(0.5f, -0.4f, 0.f);

    // Place the spotlight on the ground
    glm::vec3 spotPosition(
        poleCenter.x + 3.f,
        0.25f,
        poleCenter.z + 3.f
    );
    glm::vec3 direction = glm::normalize(targetPosition - spotPosition);

    // ---------------- Materials ----------------

    glm::vec3 metalColor(0.12f, 0.12f, 0.14f);
    glm::vec3 lightColor(1.f, 1.f, 1.f);

    auto addSpotPart = [&](PrimitiveType type,
                           const glm::mat4 &model,
                           glm::vec3 color,
                           glm::vec3 emissive = glm::vec3(0.f)) {
        RenderShapeData shape{};
        shape.primitive.type = type;
        shape.primitive.material.clear();
        shape.primitive.material.cAmbient = glm::vec4(color, 1.f);
        shape.primitive.material.cDiffuse = glm::vec4(color, 1.f);
        shape.primitive.material.cSpecular = glm::vec4(0.3f, 0.3f, 0.3f, 1.f);
        shape.primitive.material.shininess = 32.f;
        shape.primitive.material.cEmissive = glm::vec4(emissive, 1.f);
        shape.ctm = model;
        shape.treeInstance = false;

        m_renderData.shapes.push_back(shape);
    };

    // ---------------- Base ----------------

    glm::mat4 baseModel = glm::translate(
        glm::mat4(1.f),
        glm::vec3(spotPosition.x, 0.06f, spotPosition.z)
    );

    baseModel = glm::scale(baseModel, glm::vec3(0.45f, 0.12f, 0.45f));

    addSpotPart(
        PrimitiveType::PRIMITIVE_CYLINDER,
        baseModel,
        metalColor
    );

    // ---------------- Orientation ----------------

    // Rotate the cylinder's local Y axis toward the flag
    glm::vec3 up(0.f, 1.f, 0.f);
    glm::vec3 axis = glm::cross(up, direction);
    float angle = std::acos(glm::clamp(glm::dot(up, direction), -1.f, 1.f));
    glm::mat4 rotation(1.f);
    if (glm::length(axis) > 0.0001f) {
        rotation = glm::rotate(
            rotation, angle, glm::normalize(axis)
        );
    }

    // ---------------- Spotlight Body ----------------

    glm::mat4 bodyModel = glm::translate(glm::mat4(1.f), spotPosition);
    bodyModel = bodyModel * rotation;
    bodyModel = glm::scale(bodyModel, glm::vec3(0.28f, 0.4f, 0.28f));

    addSpotPart(
        PrimitiveType::PRIMITIVE_CYLINDER,
        bodyModel,
        metalColor
    );

    // ---------------- Emissive Lens ----------------

    glm::vec3 lensPosition = spotPosition + direction * 0.205f;
    glm::mat4 lensModel = glm::translate(glm::mat4(1.f), lensPosition);
    lensModel = lensModel * rotation;
    lensModel = glm::scale(lensModel, glm::vec3(0.26f, 0.02f, 0.26f));

    addSpotPart(
        PrimitiveType::PRIMITIVE_CYLINDER,
        lensModel,
        lightColor,
        lightColor * 0.8f
    );

    // ---------------- Spotlight Source ----------------

    SceneLightData spotLight{};
    spotLight.id = static_cast<int>(m_renderData.lights.size());
    spotLight.type = LightType::LIGHT_SPOT;
    // Place the light slightly outside the lens
    spotLight.pos = glm::vec4(
        lensPosition + direction * 0.025f,
        1.f
    );
    spotLight.dir = glm::vec4(direction, 0.f);
    spotLight.color = glm::vec4(
        lightColor * 2.0f, 1.f
    );
    spotLight.function = glm::vec3(1.f, 0.01f, 0.002f);
    spotLight.angle = glm::radians(25.f);
    spotLight.penumbra = glm::radians(10.f);

    m_renderData.lights.push_back(spotLight);
}

void Realtime::sceneChanged() {
    m_renderData = {};
    m_sceneLoaded = false;
    m_forestDemo = false;
    m_geometryDirty = true;

    if (settings.sceneFilePath.empty()) {
        update();
        return;
    }

    if (!SceneParser::parse(settings.sceneFilePath, m_renderData)) {
        std::cerr << "Failed to parse scene: " << settings.sceneFilePath << std::endl;
        update();
        return;
    }

    m_sceneLoaded = true;
    m_cameraData = m_renderData.cameraData;
    updateViewMatrix();
    updateProjectionMatrix();

    // create new shadow FBO
    makeShadowFBO();

    update();
}

void Realtime::settingsChanged() {
    static int previousP1 = settings.shapeParameter1;
    static int previousP2 = settings.shapeParameter2;

    bool changed = settings.shapeParameter1 != previousP1 || settings.shapeParameter2 != previousP2 ||
        settings.extraCredit1 != m_previousLODEnabled || settings.extraCredit2 != m_previousDistanceLODEnabled;

    if (changed) m_geometryDirty = true;

    previousP1 = settings.shapeParameter1;
    previousP2 = settings.shapeParameter2;
    m_previousLODEnabled = settings.extraCredit1;
    m_previousDistanceLODEnabled = settings.extraCredit2;

    if (m_sceneLoaded) updateProjectionMatrix();
    update();
}

//-----------------Sun and sky------------------------------
void Realtime::updateSun() {
    if (!m_forestDemo || m_renderData.lights.empty()) return;

    float angle = (m_timeOfDay - 6.f) / 24.f * 2.f * glm::pi<float>();

    m_sunDirection = glm::normalize(glm::vec3(std::cos(angle), std::sin(angle), -0.35f));

    float elevation = m_sunDirection.y;
    float daylight = glm::smoothstep(-0.15f, 0.5f, elevation);

    glm::vec3 warmColor(1.f, 0.45f, 0.15f);
    glm::vec3 dayColor(1.f, 0.98f, 0.9f);

    m_sunColor = glm::mix(warmColor, dayColor, daylight);
    m_sunIntensity = glm::smoothstep(-0.08f, 0.2f, elevation);

    // light travels opposide the directoin toward the sun
    SceneLightData &sun = m_renderData.lights[0];

    // moonlight params
    glm::vec3 moonColor(0.55f, 0.65f, 1.f);
    float moonIntensity = 0.22f;

    float moonVisibility = glm::smoothstep(0.02f, 0.35f, -elevation);

    if (elevation >= 0.f) {
        // sunlight
        sun.dir = glm::vec4(-m_sunDirection, 0.f);
        sun.color = glm::vec4(m_sunColor * m_sunIntensity, 1.f);
    } else {
        // moonlight
        sun.dir = glm::vec4(m_sunDirection, 0.f);
        sun.color = glm::vec4(moonColor * moonIntensity * moonVisibility, 1.f);
    }



    // window lights
    float nightFactor = 1.f - m_sunIntensity;
    glm::vec3 warmLight(1.f, 0.58f, 0.19f);
    for (SceneLightData &light : m_renderData.lights) {
        if (light.id != 0) {
            light.color = glm::vec4(warmLight * nightFactor * 1.6f, 1.f);
        }
    }


    glm::vec3 nightSky(0.025f, 0.035f, 0.09f);
    glm::vec3 sunsetSky(0.95f, 0.48f, 0.25f);
    glm::vec3 daySky(0.55f, 0.72f, 0.85f);

    float twilight = std::exp(-6.f * std::abs(elevation));

    m_skyColor = glm::mix(nightSky, daySky, daylight);
    m_skyColor = glm::mix(m_skyColor, sunsetSky, twilight);

    m_renderData.globalData.ka = 0.12f + 0.28f * daylight;
}

GLuint Realtime::createCloudTexture() {
    const int size = 512;
    const float pi = glm::pi<float>();
    std::vector<unsigned char> pixels(size * size);

    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float u = float(x) / size;
            float v = float(y) / size;

            float noise = 0.f;
            float amplitude = 0.5f;
            float frequency = 2.f;

            // combine several noise frequencies
            for (int i = 0; i < 6; i++) {
                float a = 2.f * pi * frequency * u;
                float b = 2.f * pi * frequency * v;
                noise += amplitude * std::sin(a + std::cos(b) + i * 1.7f) * std::cos(b + std::sin(a) + i * 2.3f);
                amplitude *= 0.5f;
                frequency *= 2.f;
            }

            float density = glm::smoothstep(0.05f, 0.4f, noise);
            pixels[y * size + x] = static_cast<unsigned char>(density * 255.f);
        }
    }


    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, size, size, 0, GL_RED, GL_UNSIGNED_BYTE, pixels.data());

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);

    return texture;
}

void Realtime::drawSky() {
    static bool reported = false;
    if (!reported) {
        std::cout << "drawSky called" << std::endl;
        std::cout << "Sky shader: " << m_skyShader << std::endl;
        std::cout << "Sky VAO: " << m_skyVao << std::endl;
        std::cout << "Sky VBO: " << m_skyVbo << std::endl;
        std::cout << "Cloud texture: " << m_cloudTexture << std::endl;
        reported = true;
    }

    if (m_skyShader == 0 || m_skyVao == 0) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_FALSE);

    glUseProgram(m_skyShader);

    auto loc = [&](const char *name) {
        return glGetUniformLocation(m_skyShader, name);
    };


    // recover world-space sky directions in the shader
    glm::mat4 invProjection = glm::inverse(m_projection);
    glm::mat4 invView = glm::inverse(m_view);

    glUniformMatrix4fv(loc("uInvProjection"), 1, GL_FALSE, glm::value_ptr(invProjection));
    glUniformMatrix4fv(loc("uInvView"), 1, GL_FALSE, glm::value_ptr(invView));

    glUniform3fv(loc("uSkyColor"), 1, glm::value_ptr(m_skyColor));
    glUniform3fv(loc("uSunDirection"), 1, glm::value_ptr(m_sunDirection));
    glUniform3fv(loc("uSunColor"), 1, glm::value_ptr(m_sunColor));

    glUniform1f(loc("uSunIntensity"), m_sunIntensity);
    glUniform1f(loc("uCloudTime"), m_cloudTime);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_cloudTexture);
    glUniform1i(loc("uCloudTexture"), 0);

    glBindVertexArray(m_skyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);

    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

//---------------Shadow------------------

void Realtime::makeShadowFBO() {
    constexpr float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };

    // delete old shadow fbo and texture
    glDeleteTextures(1, &m_shadow_texture_array);
    glDeleteFramebuffers(1, &m_shadow_fbo);

    // rebuild shadow data
    makeShadowData();

    // generate and bind sampler 2D textures
    glGenTextures(1, &m_shadow_texture_array);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_shadow_texture_array);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, SHADOW_WIDTH, SHADOW_HEIGHT, m_shadow_layer_count, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, borderColor);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

    // generate and bind shadow FBO
    glGenFramebuffers(1, &m_shadow_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_shadow_fbo);

    // Disable color output
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);

    // unbind the FBO
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Realtime::makeShadowData() {
    m_shadow_data.clear();

    // count number of layer for lights' shadow, 6 for point light, otherwise 1 layer
    const int lightNum = std::min(MAX_LIGHTS, static_cast<int>(m_renderData.lights.size()));
    m_shadow_layer_count = 0;
    for (int i = 0; i < lightNum; ++i) {
        const auto& lightData = m_renderData.lights[i];
        // get new shadow data
        auto shadowData = createShadowData(lightData, m_shadow_layer_count);
        m_shadow_data.push_back(shadowData);
        // advance layer count
        m_shadow_layer_count += lightData.type == LightType::LIGHT_POINT ? 6 : 1;
    }
}

void Realtime::renderShadowMaps() {
    // rebuild shadow data
    makeShadowData();

    // bind shadow maps FBO
    glBindFramebuffer(GL_FRAMEBUFFER, m_shadow_fbo);

    // set view port
    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);

    // Cull front-facing triangles -> draw only back-facing triangles
    glCullFace(GL_FRONT);

    // Configure depth state
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);

    // render each shadow maps
    for (const auto&[isPointLight, baseLayer, lightSpaceMatrices, farPlaneDistance, lightPos] : m_shadow_data) {
        if (isPointLight) {
            // activate the point light shadow shader
            glUseProgram(m_shadow_cube_shader);

            // pass light position to shader
            glUniform3fv(glGetUniformLocation(m_shadow_cube_shader, "lightPos"), 1, &lightPos[0]);

            // pass far plane to shader
            glUniform1f(glGetUniformLocation(m_shadow_cube_shader, "farPlane"), farPlaneDistance);

            for (int i = 0; i < 6; ++i) {
                // attach current face layer
                glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, m_shadow_texture_array, 0, baseLayer+i);

                // clear current shadow texture
                glClear(GL_DEPTH_BUFFER_BIT);

                // pass light space matrix to shader
                auto lightSpaceMatrix = lightSpaceMatrices.at(i);
                glUniformMatrix4fv(glGetUniformLocation(m_shadow_cube_shader, "lightSpaceMatrix"), 1, GL_FALSE, &lightSpaceMatrix[0][0]);

                // render geometries using shadow shader
                renderGeometries(m_shadow_cube_shader);
            }
        } else {
            // activate the shadow shader
            glUseProgram(m_shadow_2D_shader);

            // attach current layer
            glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, m_shadow_texture_array, 0, baseLayer);

            // clear current shadow texture
            glClear(GL_DEPTH_BUFFER_BIT);

            // pass light space matrix to shader
            auto lightSpaceMatrix = lightSpaceMatrices.at(0);
            glUniformMatrix4fv(glGetUniformLocation(m_shadow_2D_shader, "lightSpaceMatrix"), 1, GL_FALSE, &lightSpaceMatrix[0][0]);

            glm::vec3 wind = m_flag.treeWind();
            glUniform3fv(glGetUniformLocation(m_shadow_2D_shader, "uWind"), 1, &wind[0]);

            // render geometries using shadow shader
            renderGeometries(m_shadow_2D_shader);
        }
    }

    // deactivate the shader program by passing 0 into glUseProgram
    glUseProgram(0);

    // unbind the FBO
    glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
}

void Realtime::renderGeometries(const GLuint shader) {
    // get location of modelMatrix in shader
    const GLint modelLocation = glGetUniformLocation(shader, "modelMatrix");
    const GLint modelInverseTransposeLocation = glGetUniformLocation(shader, "modelInverseTransposeMatrix");

    for (const RenderShapeData &shape : m_renderData.shapes) {
        // prepare mash
        auto [p1, p2] = getMeshParameters(shape.ctm);
        MeshKey key = {static_cast<int>(shape.primitive.type), p1, p2};

        if (m_meshes.find(key) == m_meshes.end()) {
            createMesh(shape.primitive.type, p1, p2);
        }

        auto it = m_meshes.find(key);
        if (it == m_meshes.end()) return;

        const Mesh &mesh = it->second;

        // do not render shadow of transparent object
        if (mesh.transparent) {
            continue;
        }

        // bind vertex data
        glBindVertexArray(mesh.vao);

        // pass in model matrix as a uniform into the shader program
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, &shape.ctm[0][0]);
        glm::mat4 modelInverseTranspose = glm::transpose(glm::inverse(shape.ctm));
        glUniformMatrix4fv(modelInverseTransposeLocation, 1, GL_FALSE, &modelInverseTranspose[0][0]);

        PrimitiveType type = shape.primitive.type;
        glUniform1i(glGetUniformLocation(shader, "uSway"), shape.treeInstance || shape.primitive.type == PrimitiveType::PRIMITIVE_GRASS);

        // draw geometry
        glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
    }

    // unbind vertex data
    glBindVertexArray(0);
    glUniform1i(glGetUniformLocation(shader, "uSway"), GL_FALSE);



    auto drawFlagShape = [&](PrimitiveType type, const glm::mat4 &model) {
        auto [p1, p2] = getMeshParameters(model);
        MeshKey key = {static_cast<int>(type), p1, p2};
        if (m_meshes.find(key) == m_meshes.end()) createMesh(type, p1, p2);
        auto it = m_meshes.find(key);
        if (it == m_meshes.end()) return;
        glBindVertexArray(it->second.vao);
        glUniformMatrix4fv(modelLocation, 1, GL_FALSE, &model[0][0]);
        glm::mat4 invT = glm::transpose(glm::inverse(model));
        glUniformMatrix4fv(modelInverseTransposeLocation, 1, GL_FALSE, &invT[0][0]);
        glDrawArrays(GL_TRIANGLES, 0, it->second.vertexCount);
    };

    drawFlagShape(PrimitiveType::PRIMITIVE_CYLINDER, m_flag.poleMatrix());
    drawFlagShape(PrimitiveType::PRIMITIVE_SPHERE, m_flag.capMatrix());
    m_flag.drawDepth(modelLocation, modelInverseTransposeLocation);
}

void Realtime::setShadowUniforms(const GLuint shader) const {
    constexpr int SHADOW_2D_UNIT = 7;

    // bind and pass simpler 2D textures
    glActiveTexture(GL_TEXTURE0 + SHADOW_2D_UNIT);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_shadow_texture_array);
    glUniform1i(glGetUniformLocation(shader, "shadowMaps"), SHADOW_2D_UNIT);

    // pass enable shadow boolean
    glUniform1i(glGetUniformLocation(shader, "enableShadow"), settings.enableShadows);

    // get base layer mapping
    std::array<GLint, MAX_LIGHTS> baseLayers{};
    baseLayers.fill(-1);

    // fill with exist shadow maps, and pass light space matrix
    for (auto i = 0; i < m_shadow_data.size(); i++) {
        const auto data = m_shadow_data[i];

        // set base layer
        baseLayers[i] = data.baseLayer;

        if (data.isPointLight) {
            // pass light pos
            const GLint lightPosLocation = glGetUniformLocation(shader, ("lightPos[" + std::to_string(i) + "]").c_str());
            glUniform3fv(lightPosLocation, 1, &data.lightPos[0]);

            // pass far plane
            const GLint farPlaneLocation = glGetUniformLocation(shader, ("farPlane[" + std::to_string(i) + "]").c_str());
            glUniform1f(farPlaneLocation, data.farPlaneDistance);
        } else {
            // pass light space matrix
            const GLint matrixLocation = glGetUniformLocation(shader, ("lightSpaceMatrices[" + std::to_string(i) + "]").c_str());
            auto lightSpaceMatrix = m_shadow_data[i].lightSpaceMatrices.at(0);
            glUniformMatrix4fv(matrixLocation, 1, GL_FALSE, &lightSpaceMatrix[0][0]);
        }
    }

    // pass shadow base layer mapping
    glUniform1iv(glGetUniformLocation(shader, "shadowBaseLayers[0]"), MAX_LIGHTS, baseLayers.data());

    // deactivate texture
    glActiveTexture(GL_TEXTURE0);
}

//---------------Filters------------------

void Realtime::makeSceneFBO() {
    // generate and bind texture for color attachment
    glGenTextures(1, &m_scene_fbo_color_texture);
    glBindTexture(GL_TEXTURE_2D, m_scene_fbo_color_texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, m_fbo_width, m_fbo_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    // generate and bind texture for depth attachment
    glGenTextures(1, &m_scene_fbo_depth_texture);
    glBindTexture(GL_TEXTURE_2D, m_scene_fbo_depth_texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, m_fbo_width, m_fbo_height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);

    // generate and bind an FBO
    glGenFramebuffers(1, &m_scene_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_scene_fbo);

    // add color texture as color attachment to FBO
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_scene_fbo_color_texture, 0);
    // add depth texture as depth attachment to FBO
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_scene_fbo_depth_texture, 0);

    // check framebuffer completeness
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        qWarning("Scene FBO is incomplete");
    }

    // unbind the FBO
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Realtime::initFullScreenQuad() {
    const std::vector fullscreen_quad_data =
    {   // POSITIONS           // TEXTURE COORDINATES
        -1.0f,  1.0f, 0.0f,     0.0f, 1.0f,
        -1.0f, -1.0f, 0.0f,     0.0f, 0.0f,
         1.0f, -1.0f, 0.0f,     1.0f, 0.0f,
         1.0f,  1.0f, 0.0f,     1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f,     0.0f, 1.0f,
         1.0f, -1.0f, 0.0f,     1.0f, 0.0f,
    };

    // generate and bind vbo for fullscreen quad
    glGenBuffers(1, &m_fullscreen_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_fullscreen_vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sizeof(float) * fullscreen_quad_data.size()), fullscreen_quad_data.data(), GL_STATIC_DRAW);

    // generate and bind vao for fullscreen quad
    glGenVertexArrays(1, &m_fullscreen_vao);
    glBindVertexArray(m_fullscreen_vao);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(GLfloat), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(GLfloat), reinterpret_cast<void *>(3 * sizeof(GLfloat)));

    // unbind the fullscreen quad's VBO and VAO
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void Realtime::renderFullScreenQuad() {
    // bind to widget's default FBO
    glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());

    // set view port
    glViewport(0, 0, m_screen_width, m_screen_height);

    // clear screen color and depth before painting
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // activate texture shader
    glUseProgram(m_post_processing_shader);

    // bind and pass color texture to shader
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_scene_fbo_color_texture);
    glUniform1i(glGetUniformLocation(m_post_processing_shader, "colorTexture"), 0);

    // bind and pass depth texture to shader
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_scene_fbo_depth_texture);
    glUniform1i(glGetUniformLocation(m_post_processing_shader, "depthTexture"), 1);

    // pass render filter to shader
    glUniform1i(glGetUniformLocation(m_post_processing_shader, "renderFilter"), static_cast<int>(settings.renderFilter));

    // pass near and fear plane
    glUniform1f(glGetUniformLocation(m_post_processing_shader, "nearPlane"), settings.nearPlane);
    glUniform1f(glGetUniformLocation(m_post_processing_shader, "farPlane"), settings.farPlane);

    // bind fullscreen data and draw texture on it
    glBindVertexArray(m_fullscreen_vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    // unbind fullscreen data
    glBindVertexArray(0);
    // deactivate texture shader
    glUseProgram(0);

    // unbind the FBO
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// Camera matrices

void Realtime::updateViewMatrix() {
    glm::vec3 position = glm::vec3(m_cameraData.pos);
    glm::vec3 look = glm::vec3(m_cameraData.look);
    glm::vec3 up = glm::vec3(m_cameraData.up);

    if (glm::length(look) < 1e-6f) {
        look = glm::vec3(0.f, 0.f, -1.f);
    }

    if (glm::length(up) < 1e-6f) {
        up = glm::vec3(0.f, 1.f, 0.f);
    }

    // orthonormal camera basis
    glm::vec3 forward = glm::normalize(look);
    glm::vec3 right = glm::cross(forward, up);

    if (glm::length(right) < 1e-6f) {
        glm::vec3 fallbackUp = std::abs(forward.y) < 0.99f ? glm::vec3(0.f, 1.f, 0.f) : glm::vec3(1.f, 0.f, 0.f);
        right = glm::cross(forward, fallbackUp);
    }

    right = glm::normalize(right);
    glm::vec3 cameraUp = glm::normalize(glm::cross(right, forward));
    glm::vec3 backward = -forward;
    glm::mat4 view(1.f);

    view[0][0] = right.x;
    view[1][0] = right.y;
    view[2][0] = right.z;

    view[0][1] = cameraUp.x;
    view[1][1] = cameraUp.y;
    view[2][1] = cameraUp.z;

    view[0][2] = backward.x;
    view[1][2] = backward.y;
    view[2][2] = backward.z;

    view[3][0] = -glm::dot(right, position);
    view[3][1] = -glm::dot(cameraUp, position);
    view[3][2] = -glm::dot(backward, position);

    m_view = view;
}

void Realtime::updateProjectionMatrix() {

    float aspect = static_cast<float>(std::max(width(), 1)) / static_cast<float>(std::max(height(), 1));
    float fovY = m_cameraData.heightAngle;

    if (!std::isfinite(fovY) || fovY <= 0.f || fovY >= glm::pi<float>()) {
        fovY = glm::radians(60.f);
    }

    float nearPlane = std::max(settings.nearPlane, 0.001f);
    float farPlane = std::max(settings.farPlane, nearPlane + 0.001f);
    float scaleY = 1.f / std::tan(fovY / 2.f);

    float scaleX = scaleY / aspect;

    // perspective projection from FOV and clipping planes
    glm::mat4 projection(0.f);

    projection[0][0] = scaleX;
    projection[1][1] = scaleY;

    projection[2][2] = -(farPlane + nearPlane) / (farPlane - nearPlane);

    projection[2][3] = -1.f;
    projection[3][2] = -(2.f * farPlane * nearPlane) / (farPlane - nearPlane);
    m_projection = projection;
}

void Realtime::rotateCamera(float deltaX, float deltaY) {
    if (!m_sceneLoaded) return;

    const float sensitivity = 0.005f;

    glm::vec3 look = glm::normalize(glm::vec3(m_cameraData.look));
    glm::vec3 up = glm::normalize(glm::vec3(m_cameraData.up));

    float yaw = -deltaX * sensitivity;
    float pitch = -deltaY * sensitivity;

    glm::vec3 worldUp(0.f, 1.f, 0.f);

    look = rotateVector(look, worldUp, yaw);
    up = rotateVector(up, worldUp, yaw);

    glm::vec3 right = glm::normalize(glm::cross(look, up));

    look = rotateVector(look, right, pitch);
    up = rotateVector(up, right, pitch);

    m_cameraData.look = glm::vec4(glm::normalize(look), 0.f);
    m_cameraData.up = glm::vec4(glm::normalize(up), 0.f);

    updateViewMatrix();
}


// Input and animation

void Realtime::keyPressEvent(QKeyEvent *event) {
    switch (event->key()) {
        case Qt::Key_Up:    m_flag.adjustWind(0.5f, 0.f);  return;
        case Qt::Key_Down:  m_flag.adjustWind(-0.5f, 0.f); return;
        case Qt::Key_Left:  m_flag.adjustWind(0.f, -15.f); return;
        case Qt::Key_Right: m_flag.adjustWind(0.f, 15.f);  return;
        case Qt::Key_R: if (!event->isAutoRepeat()) m_flag.reset(); return;
        case Qt::Key_P:
            if (!event->isAutoRepeat()) {
                m_camPath = !m_camPath;
                m_pathSeg = 0;
                m_pathU = 0.f;
            }
            return;
        default: break;
    }

    if (m_forestDemo && !event->isAutoRepeat()) {
        if (event->key() == Qt::Key_C) {
            m_cloudAnimating = !m_cloudAnimating;
            std::cout << "Cloud animation: " << (m_cloudAnimating ? "ON" : "OFF") << std::endl;
            return;
        }

        if (event->key() == Qt::Key_Plus || event->key() == Qt::Key_Equal) {
            m_cloudSpeed = std::min(m_cloudSpeed + 0.01f, 0.2f);
            std::cout << "Cloud speed: " << m_cloudSpeed << std::endl;
            return;
        }

        if (event->key() == Qt::Key_Minus) {
            m_cloudSpeed = std::max(m_cloudSpeed - 0.01f, 0.f);
            std::cout << "Cloud speed: " << m_cloudSpeed << std::endl;
            return;
        }
    }

    if (m_forestDemo && !event->isAutoRepeat()) {
        switch (event->key()) {
        case Qt::Key_T:
            m_sunAnimating = !m_sunAnimating;
            break;
        case Qt::Key_1:
            m_timeOfDay = 6.5f;
            break;
        case Qt::Key_2:
            m_timeOfDay = 12.f;
            break;
        case Qt::Key_3:
            m_timeOfDay = 17.5f;
            break;
        case Qt::Key_4:
            m_timeOfDay = 0.f;
            break;
        default:
            break;
        }
        updateSun();
    }

    if (event->key() == Qt::Key_N) {
        if (!event->isAutoRepeat()) {
            m_useNormalMapping = !m_useNormalMapping;
            std::cout << "Normal mapping: "
                      << (m_useNormalMapping ? "ON" : "OFF") << std::endl;
            update();
        }
        return;
    }

    if (event->key() == Qt::Key_I) {
        if (!event->isAutoRepeat()) {
            m_useInstancing = !m_useInstancing;
            m_statsFrames = 0;
            m_statsDrawMs = 0.0;
            m_statsTimer.start();
            std::cout << "Instancing: " << (m_useInstancing ? "ON" : "OFF") << std::endl;
            update();
        }
        return;
    }

    m_keyMap[Qt::Key(event->key())] = true;
}

void Realtime::keyReleaseEvent(QKeyEvent *event) {
    m_keyMap[Qt::Key(event->key())] = false;
}

void Realtime::mousePressEvent(QMouseEvent *event) {
    if (event->buttons().testFlag(Qt::LeftButton)) {
        m_mouseDown = true;
        m_prev_mouse_pos = glm::vec2(event->position().x(), event->position().y());
    }
}

void Realtime::mouseReleaseEvent(QMouseEvent *event) {
    if (!event->buttons().testFlag(Qt::LeftButton)) {
        m_mouseDown = false;
    }
}

void Realtime::mouseMoveEvent(QMouseEvent *event) {
    if (!m_mouseDown) return;

    glm::vec2 current(event->position().x(), event->position().y());
    glm::vec2 delta = current - m_prev_mouse_pos;
    m_prev_mouse_pos = current;

    rotateCamera(delta.x, delta.y);
    update();
}

void Realtime::focusOutEvent(QFocusEvent *event) {
    for (auto &[key, pressed] : m_keyMap) {
        pressed = false;
    }
    m_mouseDown = false;
    QOpenGLWidget::focusOutEvent(event);
}

glm::vec3 Realtime::interpolate(const glm::vec3 &x, const glm::vec3 &y, float u) const {
    return x+u * (y - x);
}

glm::vec3 Realtime::tangentPoint(int i) const {
    glm::vec3 R = interpolate(m_pathPoints[i - 1], m_pathPoints[i], 2.f);
    return interpolate(R, m_pathPoints[i + 1], 0.5f);
}

glm::vec3 Realtime::bezierPoint(int i, float u) const {
    int n = static_cast<int>(m_pathPoints.size()) -1 ;
    const glm::vec3 &K0 = m_pathPoints[i];
    const glm::vec3 &K1 = m_pathPoints[(i + 1) % n];

    glm::vec3 C1 = (i == 0) ? K0 : interpolate(K0, tangentPoint(i), 1.f / 3.f);
    glm::vec3 C2 = (i + 1 == n) ? K1 : interpolate(K1, tangentPoint(i + 1),-1.f / 3.f);

    glm::vec3 a = interpolate(K0, C1, u);
    glm::vec3 b = interpolate(C1, C2, u);
    glm::vec3 c = interpolate(C2, K1, u);
    glm::vec3 d = interpolate(a, b, u);
    glm::vec3 e = interpolate(b, c, u);
    return interpolate(d, e, u);
}

void Realtime::updateCameraPath(float deltaTime) {
    int segments = static_cast<int>(m_pathPoints.size()) - 1;

    m_pathU += deltaTime / m_segTime;
    if (m_pathU >= 1.f) {
        if (m_pathSeg + 1 < segments) {
            m_pathU -= 1.f;
            m_pathSeg++;
        } else{
            m_pathU = 1.f;
            m_camPath= false;
        }
    }
    glm::vec3 pos = bezierPoint(m_pathSeg, m_pathU);
    glm::vec3 target = m_flag.poleBase() + glm::vec3(0.f, 5.f, 0.f);

    m_cameraData.pos = glm::vec4(pos, 1.f);
    m_cameraData.look = glm::vec4(glm::normalize(target - pos), 0.f);
    m_cameraData.up = glm::vec4(0.f, 1.f, 0.f, 0.f);
    updateViewMatrix();
}

void Realtime::timerEvent(QTimerEvent *event) {
    if (event->timerId() != m_timer || !m_sceneLoaded) return;

    // use elapsed seconds for frame-independent animation
    float deltaTime = m_elapsedTimer.elapsed() * 0.001f;
    m_elapsedTimer.restart();
    m_flag.update();

    if (m_forestDemo && m_cloudAnimating) {
        m_cloudTime = std::fmod(m_cloudTime + deltaTime * m_cloudSpeed, 10.f);
    }

    if (m_forestDemo && m_sunAnimating) {
        m_timeOfDay = std::fmod(m_timeOfDay + deltaTime * 2.f, 24.f);
        updateSun();
    }

    glm::vec3 look = glm::normalize(glm::vec3(m_cameraData.look));
    glm::vec3 up = glm::normalize(glm::vec3(m_cameraData.up));
    glm::vec3 right = glm::normalize(glm::cross(look, up));
    glm::vec3 movement(0.f);

    if (m_keyMap[Qt::Key_W]) movement += look;
    if (m_keyMap[Qt::Key_S]) movement -= look;
    if (m_keyMap[Qt::Key_A]) movement -= right;
    if (m_keyMap[Qt::Key_D]) movement += right;
    if (m_keyMap[Qt::Key_Space]) movement += glm::vec3(0.f, 1.f, 0.f);
    if (m_keyMap[Qt::Key_Control]) movement -= glm::vec3(0.f, 1.f, 0.f);
    if (m_camPath) updateCameraPath(deltaTime);

    if (glm::length(movement) > 0.f) {
        movement = glm::normalize(movement) * 5.f * deltaTime;
        m_cameraData.pos += glm::vec4(movement, 0.f);
        updateViewMatrix();
    }

    update();
}


// DO NOT EDIT
void Realtime::saveViewportImage(std::string filePath) {
    // Make sure we have the right context and everything has been drawn
    makeCurrent();

    GLint viewport[4];
    glGetIntegerv(GL_VIEWPORT, viewport);
    int fixedWidth = viewport[2];
    int fixedHeight = viewport[3];

    // Create Frame Buffer
    GLuint fbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    // Create a color attachment texture
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, fixedWidth, fixedHeight, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);

    // Optional: Create a depth buffer if your rendering uses depth testing
    GLuint rbo;
    glGenRenderbuffers(1, &rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, fixedWidth, fixedHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbo);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "Error: Framebuffer is not complete!" << std::endl;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return;
    }

    // Render to the FBO
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, fixedWidth, fixedHeight);

    // Clear and render your scene here
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    paintGL();

    // Read pixels from framebuffer
    std::vector<unsigned char> pixels(fixedWidth * fixedHeight * 3);
    glReadPixels(0, 0, fixedWidth, fixedHeight, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    // Unbind the framebuffer to return to default rendering to the screen
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Convert to QImage
    QImage image(pixels.data(), fixedWidth, fixedHeight, QImage::Format_RGB888);
    QImage flippedImage = image.flipped(); // Flip the image vertically

    // Save to file using Qt
    QString qFilePath = QString::fromStdString(filePath);
    if (!flippedImage.save(qFilePath)) {
        std::cerr << "Failed to save image to " << filePath << std::endl;
    }

    // Clean up
    glDeleteTextures(1, &texture);
    glDeleteRenderbuffers(1, &rbo);
    glDeleteFramebuffers(1, &fbo);
}
