#include "cloth.h"

Cloth::Cloth(const glm::vec3 &origin, float width, float height,
             int rows, int cols)
    : m_rows(rows < 3 ? 3 : rows), m_cols(cols < 3 ? 3 : cols)
{

    m_params.particleMass = 0.2f * width * height / float(m_rows * m_cols);

    float dx = width / float(m_cols - 1);
    float dy = height / float(m_rows - 1);

    // Particles
    for (int r = 0; r < m_rows; r++)
        for (int c = 0; c < m_cols; c++) {
            bool nudged = (r == m_rows - 1 && c == m_cols - 1);
            float z = nudged ? 0.0005f : 0.f;
            addParticle(origin + glm::vec3(c * dx, -r * dy, z), isPinned(r, c));
        }

    // Springs
    for (int r = 0; r < m_rows; r++) {
        for (int c = 0; c < m_cols; c++) {
            // Structural
            if (c + 1 < m_cols) addSpring(idx(r, c), idx(r, c + 1), SpringType::Structural);
            if (r + 1 < m_rows) addSpring(idx(r, c), idx(r + 1, c), SpringType::Structural);

            // Shear
            if (r + 1 < m_rows && c + 1 < m_cols) {
                addSpring(idx(r, c), idx(r + 1, c + 1), SpringType::Shear);
                addSpring(idx(r, c + 1), idx(r + 1, c), SpringType::Shear);
            }
            // Bend
            if (c + 2 < m_cols) addSpring(idx(r, c), idx(r, c + 2), SpringType::Bend);
            if (r + 2 < m_rows) addSpring(idx(r, c), idx(r + 2, c), SpringType::Bend);
        }
    }

    // Triangles
    for (int r = 0; r + 1 < m_rows; r++) {
        for (int c = 0; c + 1 < m_cols; c++) {
            int tl = idx(r, c), tr = idx(r, c + 1);
            int bl = idx(r + 1, c), br = idx(r + 1, c + 1);
            addTriangle(tl, bl, br);
            addTriangle(tl, br, tr);
        }
    }
}

void Cloth::addParticle(const glm::vec3 &p, bool pinned) {
    Particle q;
    q.pos = p;
    q.prevPos = p;
    q.restPos = p;
    q.pinned = pinned;
    m_particles.push_back(q);
}

void Cloth::addSpring(int a, int b, SpringType type) {
    float rest = glm::length(m_particles[a].pos - m_particles[b].pos);
    m_springs.push_back({a, b, rest, type});
}

void Cloth::addTriangle(int a, int b, int c) {
    m_triangles.push_back(a);
    m_triangles.push_back(b);
    m_triangles.push_back(c);
}

void Cloth::reset() {
    for (Particle &p : m_particles) {
        p.pos = p.restPos;
        p.prevPos = p.restPos;
        p.force = glm::vec3(0.f);
    }
}


void Cloth::step(float dt, const Environment &env) {
    accumulateForces(dt, env);
    integrate(dt);
    satisfyCollisions(env);

    for (Particle &p : m_particles) {
        if (!p.pinned) continue;
        p.prevPos = p.pos;
        p.pos = p.restPos;
    }
}

void Cloth::accumulateForces(float dt, const Environment &env) {
    const float m = m_params.particleMass;

    // Gravity
    for (Particle &p : m_particles) {
        p.force = m * env.gravity;
    }

    // Hooke's law
    for (const Spring &s : m_springs) {
        Particle &A = m_particles[s.a];
        Particle &B = m_particles[s.b];
        glm::vec3 L = A.pos - B.pos;
        float len = glm::length(L);
        if (len < 1e-6f) continue;
        glm::vec3 dir = L / len;

        float hooke = m_params.stiffness(s.type) * (len - s.rest);
        float damp = m_params.kDamping * glm::dot(velocity(s.a, dt) - velocity(s.b, dt), dir);

        glm::vec3 fA = -(hooke + damp) * dir;
        A.force += fA;
        B.force -= fA;
    }

    // Wind
    if (m_params.windCoeff > 0.f && glm::length(env.wind) > 0.f) {
        applyWind(dt, env);
    }
}

void Cloth::applyWind(float dt, const Environment &env) {
    for (size_t t = 0; t + 2 < m_triangles.size(); t += 3) {
        int a = m_triangles[t], b = m_triangles[t + 1], c = m_triangles[t + 2];
        glm::vec3 pa = m_particles[a].pos, pb = m_particles[b].pos, pc = m_particles[c].pos;

        glm::vec3 n = glm::cross(pb - pa, pc - pa);   // length = 2 x area
        float twiceArea = glm::length(n);
        if (twiceArea < 1e-9f) continue;
        glm::vec3 nHat = n / twiceArea;

        glm::vec3 v = (velocity(a, dt) + velocity(b, dt) + velocity(c, dt)) / 3.f;
        glm::vec3 rel = env.wind - v;

        glm::vec3 f = nHat * glm::dot(nHat, rel) * (0.5f * twiceArea) * m_params.windCoeff;
        m_particles[a].force += f / 3.f;
        m_particles[b].force += f / 3.f;
        m_particles[c].force += f / 3.f;
    }
}

// Verlet with damping
void Cloth::integrate(float dt) {
    const float invM = 1.f / m_params.particleMass;
    const float keep = 1.f - m_params.drag;

    for (Particle &p : m_particles) {
        if (p.pinned) continue;
        glm::vec3 accel = p.force * invM;
        glm::vec3 next = p.pos + (p.pos - p.prevPos) * keep + accel * (dt * dt);
        p.prevPos = p.pos;
        p.pos = next;
    }
}

// Collisions
void Cloth::satisfyCollisions(const Environment &env) {
    const float eps = 0.005f;

    for (Particle &p : m_particles) {
        if (p.pinned) continue;

        for (const PoleCollider &pole : env.poles) {
            if (p.pos.y < pole.base.y || p.pos.y > pole.base.y + pole.height) continue;
            glm::vec2 d(p.pos.x - pole.base.x, p.pos.z - pole.base.z);
            float dist = glm::length(d);
            float r = pole.radius + eps;
            if (dist < r && dist > 1e-6f) {
                d *= r / dist;
                p.pos.x = pole.base.x + d.x;
                p.pos.z = pole.base.z + d.y;
            }
        }
    }
}