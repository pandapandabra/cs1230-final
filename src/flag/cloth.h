#pragma once

#include <glm/glm.hpp>
#include <vector>

enum class SpringType { Structural, Shear, Bend };

struct SimParams {
    float kStructural = 90.f;
    float kShear = 37.5f;
    float kBend = 9.f;

    float kDamping = 0.02f;
    float drag = 0.01f;
    float particleMass = 0.002f;
    float windCoeff = 0.6f;

    float stiffness(SpringType t) const {
        switch (t) {
        case SpringType::Structural:
            return kStructural;
        case SpringType::Shear:
            return kShear;
        case SpringType::Bend:
            return kBend;
        }
        return 0.f;
    }
};

struct PoleCollider {
    glm::vec3 base;
    float radius;
    float height;
};

struct Environment {
    glm::vec3 gravity = glm::vec3(0.f, -9.8f, 0.f);
    glm::vec3 wind = glm::vec3(0.f);
    std::vector<PoleCollider> poles;
};



struct Particle {
    glm::vec3 pos;
    glm::vec3 prevPos;
    glm::vec3 force = glm::vec3(0.f);
    glm::vec3 restPos;
    bool pinned = false;
};

struct Spring {
    int a, b;
    float rest;
    SpringType type;
};

class Cloth {
public:
    Cloth(const glm::vec3 &origin, float width, float height,
          int rows, int cols);
    void step(float dt, const Environment &env);
    void reset();

    const std::vector<Particle> &particles() const { return m_particles; }
    const std::vector<int> &triangles() const { return m_triangles; }

    int rows() const { return m_rows; }
    int cols() const { return m_cols; }

private:
    // Building the grid.
    int idx(int r, int c) const { return r * m_cols + c; }
    bool isPinned(int r, int c) const;
    void addParticle(const glm::vec3 &p);
    void addSpring(int a, int b, SpringType type);
    void addTriangle(int a, int b, int c);

    // One step.
    void accumulateForces(float dt, const Environment &env);
    void applyWind(float dt, const Environment &env);
    void integrate(float dt);
    void satisfyCollisions(const Environment &env);

    glm::vec3 velocity(int i, float dt) const {
        return (m_particles[i].pos - m_particles[i].prevPos) / dt;
    }

    int m_rows, m_cols;

    std::vector<Particle> m_particles;
    std::vector<Spring> m_springs;
    std::vector<int> m_triangles;
    SimParams m_params;
};