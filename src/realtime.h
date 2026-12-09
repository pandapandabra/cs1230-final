#pragma once

// Defined before including GLEW to suppress deprecation messages on macOS
#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#endif
#include <GL/glew.h>
#include <glm/glm.hpp>

#include <unordered_map>
#include <QElapsedTimer>
#include <QOpenGLWidget>
#include <QTime>
#include <QTimer>
#include <unordered_map>
#include "utils/sceneparser.h"
#include "utils/scenedata.h"
#include "utils/flagcontroller.h"
#include <map>
#include <tuple>
#include <limits>


#include "shadow/shadowdata.h"

class Realtime : public QOpenGLWidget
{
public:
    Realtime(QWidget *parent = nullptr);
    void finish();                                      // Called on program exit
    void sceneChanged();
    void settingsChanged();
    void saveViewportImage(std::string filePath);
    void loadTreeDemo();

public slots:
    void tick(QTimerEvent* event);                      // Called once per tick of m_timer

protected:
    void initializeGL() override;                       // Called once at the start of the program
    void paintGL() override;                            // Called whenever the OpenGL context changes or by an update() request
    void resizeGL(int width, int height) override;      // Called when window size changes

private:

    // scene data
    GLuint m_shader = 0;
    RenderData m_renderData{};
    bool m_sceneLoaded = false;
    bool m_forestDemo = false;


    // mesh storage
    struct Mesh {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint instanceVbo = 0;
        GLsizei vertexCount = 0;
        bool transparent = false;
    };

    // Mesh cache: primitive type and tessellation parameters
    using MeshKey = std::tuple<int, int, int>;
    std::map<MeshKey, Mesh> m_meshes;

    bool m_geometryDirty = true;
    void createMesh(PrimitiveType type, int p1, int p2);
    void createAllMeshes();
    void deleteMeshes();
    void drawMesh(PrimitiveType type, const glm::mat4 &model);

    // level of detail
    bool m_previousLODEnabled = false;
    bool m_previousDistanceLODEnabled = false;
    size_t m_frameTriangles = 0;
    size_t m_lastReportedTriangles = std::numeric_limits<size_t>::max();
    int getLODParameter1() const;
    int getLODParameter2() const;
    float getDistanceLODFactor(const glm::mat4 &model) const;
    std::pair<int, int> getMeshParameters(const glm::mat4 &model) const;

    // forest instansing
    bool m_useInstancing = true;
    std::vector<glm::mat4> m_branchModels;
    std::vector<glm::mat4> m_leafModels;
    SceneMaterial m_branchMaterial{};
    SceneMaterial m_leafMaterial{};

    void drawInstancedMesh(PrimitiveType type, const std::vector<glm::mat4> &models);

    // color textures
    GLuint m_grassTexture=0;
    GLuint m_rockTexture=0;
    GLuint m_barkTexture=0;
    GLuint m_mudTexture=0;
    GLuint m_flagTexture=0;

    GLuint loadTexture(const QString &path);
    void setColorMap(PrimitiveType type);

    // normal maps
    GLuint m_barkNormalMap = 0;
    GLuint m_groundNormalMap = 0;

    bool m_useNormalMapping = true;
    GLuint createNormalMap(bool bark);

    // dynamic sun
    float m_timeOfDay = 10.f;
    bool m_sunAnimating = false;

    glm::vec3 m_sunDirection{0.f, 1.f, 0.f};
    float m_sunIntensity = 1.f;
    glm::vec3 m_sunColor{1.f};

    void updateSun();

    // sky rendering

    glm::vec3 m_skyColor{0.55f, 0.72f, 0.85f};
    GLuint m_skyShader = 0;
    GLuint m_skyVao = 0;
    GLuint m_skyVbo = 0;

    void drawSky();

    // animated clouds

    GLuint m_cloudTexture = 0;

    float m_cloudTime = 0.f;
    float m_cloudSpeed = 0.025f;
    bool m_cloudAnimating = true;

    GLuint createCloudTexture();


    // camera

    SceneCameraData m_cameraData{};
    glm::mat4 m_view{1.f};
    glm::mat4 m_projection{1.f};

    void updateViewMatrix();
    void updateProjectionMatrix();
    void rotateCamera(float deltaX, float deltaY);

    bool m_camPath = false;
    int m_pathSeg = 0;
    float m_pathU = 0.f;
    const float m_segTime = 3.f;
    std::vector<glm::vec3> m_pathPoints = {
        {12.f, 9.f, 22.f}, {6.f, 9.f, 10.f}, {-7.f, 2.f, 5.f},
        {-6.f, 8.f, -9.f},{-8.f, 13.f, -19.f}, {6.f, 11.f, -10.f}, {12.f, 10.f, -5.f}
    };

    glm::vec3 interpolate(const glm::vec3 &x, const glm::vec3 &y, float u) const;
    glm::vec3 tangentPoint(int i) const;
    glm::vec3 bezierPoint(int i, float u) const;
    void updateCameraPath(float deltaTime);


    // keyboard
    bool m_mouseDown = false;
    glm::vec2 m_prev_mouse_pos;
    std::unordered_map<Qt::Key, bool> m_keyMap;

    void focusOutEvent(QFocusEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;

    // animation timing
    int m_timer;

    QElapsedTimer m_elapsedTimer;
    void timerEvent(QTimerEvent *event) override;

    // performance stats
    QElapsedTimer m_statsTimer;
    int m_statsFrames = 0;
    double m_statsDrawMs = 0.0;

    // display scaling
    double m_devicePixelRatio;

    /* -----------Flag------------- */
    FlagController m_flag;

    /* -----------Shadow------------- */
    void makeShadowFBO();
    void makeShadowData();
    void renderShadowMaps();
    void renderGeometries(GLuint shader);
    void setShadowUniforms(GLuint shader) const;

    // shadow shader
    GLuint m_shadow_2D_shader;
    GLuint m_shadow_cube_shader;
    // shadow fbo for shadow mapping
    GLuint m_shadow_fbo;
    int m_shadow_layer_count = 0;
    GLuint m_shadow_texture_array;
    std::vector<ShadowData> m_shadow_data;
    
    /* -----------Custom FBO------------- */
    void makeSceneFBO();
    void renderScene();

    // Screen and FBO size
    int m_fbo_width;
    int m_fbo_height;
    int m_screen_width;
    int m_screen_height;
    // custom scene fbo for off-screen rendering
    GLuint m_scene_fbo;
    GLuint m_scene_fbo_color_texture;
    GLuint m_scene_fbo_depth_texture; // supporting depth buffer

    /* -----------Post-Processing------------- */
    void initFullScreenQuad();
    void renderFullScreenQuad();

    // post-processing shader
    GLuint m_post_processing_shader;
    // fullscreen vbo and vao to paint fullscreen
    GLuint m_fullscreen_vbo;
    GLuint m_fullscreen_vao;

    void loadStreetLampModel();
    void loadSpotLightModel();
};
