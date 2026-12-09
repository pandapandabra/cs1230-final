#include "dynamicmesh.h"

void DynamicMesh::init(const Cloth &clo) {
    cleanup();

    const std::vector<int> &tri = clo.triangles();
    std::vector<GLuint> indices(tri.begin(), tri.end());
    m_indexCount = GLsizei(indices.size());

    m_vertexData.assign(clo.particles().size() * 8, 0.f);
    m_normals.assign(clo.particles().size(), glm::vec3(0.f));

    for (size_t i = 0; i < clo.particles().size(); i++) {
        int r = int(i) / clo.cols();
        int c = int(i) % clo.cols();
        m_vertexData[8 * i + 6] = float(c) / float(clo.cols() - 1);
        m_vertexData[8 * i + 7] = 1.f - float(r) / float(clo.rows() - 1);
    }

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glGenBuffers(1, &m_ebo);

    glBindVertexArray(m_vao);

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_vertexData.size() * sizeof(float),
                 m_vertexData.data(), GL_DYNAMIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint),
                 indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), reinterpret_cast<void *>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                          reinterpret_cast<void *>(3 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                          reinterpret_cast<void *>(6* sizeof(float)));


    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    update(clo);
}

void DynamicMesh::update(const Cloth &clo) {
    const std::vector<Particle> &ps = clo.particles();
    const std::vector<int> &tri = clo.triangles();

    std::fill(m_normals.begin(), m_normals.end(), glm::vec3(0.f));
    for (size_t t = 0; t + 2 < tri.size(); t += 3) {
        int a = tri[t];
        int b = tri[t + 1];
        int c = tri[t + 2];
        glm::vec3 n = glm::cross(ps[b].pos - ps[a].pos, ps[c].pos - ps[a].pos);
        m_normals[a] += n;
        m_normals[b] += n;
        m_normals[c] += n;
    }

    for (size_t i = 0; i < ps.size(); i++) {
        glm::vec3 n = m_normals[i];
        float len = glm::length(n);
        n = len > 1e-12f ? n / len : glm::vec3(0.f, 0.f, 1.f);

        m_vertexData[8 * i + 0] = ps[i].pos.x;
        m_vertexData[8 * i + 1] = ps[i].pos.y;
        m_vertexData[8 * i + 2] = ps[i].pos.z;
        m_vertexData[8 * i + 3] = n.x;
        m_vertexData[8 * i + 4] = n.y;
        m_vertexData[8 * i + 5] = n.z;
    }

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, m_vertexData.size() * sizeof(float), m_vertexData.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void DynamicMesh::draw() const {
    if (!m_vao) return;
    glBindVertexArray(m_vao);
    glDrawElements(GL_TRIANGLES, m_indexCount, GL_UNSIGNED_INT, reinterpret_cast<void *>(0));
    glBindVertexArray(0);
}

void DynamicMesh::cleanup() {
    if (m_ebo) glDeleteBuffers(1, &m_ebo);
    if (m_vbo) glDeleteBuffers(1, &m_vbo);
    if (m_vao) glDeleteVertexArrays(1, &m_vao);
    m_vao = m_vbo = m_ebo = 0;
    m_indexCount = 0;
}