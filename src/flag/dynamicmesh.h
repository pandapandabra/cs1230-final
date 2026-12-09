#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <vector>

#include "cloth.h"

class DynamicMesh {
public:
    void init(const Cloth &cloth);

    // Recompute normals from the current positions
    void update(const Cloth &cloth);

    void draw() const;
    void cleanup();

private:
    GLuint m_vao = 0, m_vbo = 0, m_ebo = 0;
    GLsizei m_indexCount = 0;
    std::vector<float> m_vertexData;
    std::vector<glm::vec3> m_normals;
};