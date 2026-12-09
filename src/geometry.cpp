
#include "geometry.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <cmath>

namespace {

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};


// position, normal, UV
void addVertex(std::vector<float> &data, const Vertex &v) {

    data.push_back(v.position.x);
    data.push_back(v.position.y);
    data.push_back(v.position.z);

    data.push_back(v.normal.x);
    data.push_back(v.normal.y);
    data.push_back(v.normal.z);

    data.push_back(v.uv.x);
    data.push_back(v.uv.y);
}


Vertex makeVertex(glm::vec3 position, glm::vec3 normal, float u, float v) {
    return {
        position,
        glm::normalize(normal),
        glm::vec2(u, v)
    };
}

// triangle winding matches the vertex normals
void addTriangle(std::vector<float> &data, Vertex a, Vertex b, Vertex c) {
    glm::vec3 cross = glm::cross(b.position - a.position, c.position - a.position);
    glm::vec3 averageNormal = a.normal + b.normal + c.normal;

    if (glm::dot(cross, averageNormal) < 0.f) {
        std::swap(b, c);
    }
    addVertex(data, a);
    addVertex(data, b);
    addVertex(data, c);
}

void addQuad(std::vector<float> &data, const Vertex &a, const Vertex &b, const Vertex &c, const Vertex &d) {
    addTriangle(data, a, b, c);
    addTriangle(data, a, c, d);
}


// standard primitives


void makeCube(std::vector<float> &data, int p1) {

    const glm::vec3 normals[] = {
        { 1,  0,  0},
        {-1,  0,  0},
        { 0,  1,  0},
        { 0, -1,  0},
        { 0,  0,  1},
        { 0,  0, -1}
    };

    for (glm::vec3 normal : normals) {
        // local axes
        glm::vec3 helper = std::abs(normal.y) > 0.5f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
        glm::vec3 uAxis = glm::normalize(glm::cross(helper, normal));

        glm::vec3 vAxis = glm::cross(normal, uAxis);

        for (int i = 0; i < p1; i++) {
            for (int j = 0; j < p1; j++) {

                auto point = [&](int x, int y) {
                    float u = float(x) / p1;
                    float v = float(y) / p1;

                    glm::vec3 position = 0.5f * normal + (u - 0.5f) * uAxis + (v - 0.5f) * vAxis;
                    return makeVertex(position, normal, u, v);
                };

                addQuad(data, point(i, j), point(i + 1, j), point(i + 1, j + 1), point(i, j + 1));
            }
        }
    }
}

void makeSphere(std::vector<float> &data, int p1, int p2) {

    const float PI = glm::pi<float>();

    for (int i = 0; i < p1; i++) {
        for (int j = 0; j < p2; j++) {
            // convert spherical to Cartesian coords
            auto point = [&](int lat, int lon) {

                float phi = PI * float(lat) / p1;
                float theta = 2.f * PI * float(lon) / p2;
                glm::vec3 normal(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
                glm::vec3 position = 0.5f * normal;
                float u = float(lon) / p2;
                float v = 1.f - float(lat) / p1;
                return makeVertex(position, normal, u, v);
            };

            addQuad(data, point(i, j), point(i + 1, j), point(i + 1, j + 1), point(i, j + 1));
        }
    }
}

void makeSide(std::vector<float> &data, int p1, int p2, bool cone) {

    const float PI = glm::pi<float>();
    for (int i = 0; i < p1; i++) {
        for (int j = 0; j < p2; j++) {

            auto point = [&](int row, int col) {
                float y = -0.5f + float(row) / p1;
                float theta = 2.f * PI * float(col) / p2;
                // decrease the radius with height
                float radius = cone ? 0.5f * (0.5f - y) : 0.5f;
                float x = radius * std::cos(theta);
                float z = radius * std::sin(theta);
                glm::vec3 normal(std::cos(theta), cone ? 0.5f : 0.f, std::sin(theta));
                float u = float(col) / p2;
                float v = float(row) / p1;
                return makeVertex(glm::vec3(x, y, z), normal, u, v);
            };

            addQuad(data, point(i, j), point(i + 1, j), point(i + 1, j + 1), point(i, j + 1));
        }
    }
}

// top/bottom
void makeCap(std::vector<float> &data, int p1, int p2, int side) {

    const float PI = glm::pi<float>();
    float y = 0.5f * side;
    glm::vec3 normal(0.f, float(side), 0.f);

    for (int i = 0; i < p1; i++) {
        for (int j = 0; j < p2; j++) {

            float r0 = 0.5f * float(i) / p1;
            float r1 = 0.5f * float(i + 1) / p1;

            auto point = [&](float radius, int col) {

                float theta = 2.f * PI * float(col) / p2;
                float x = radius * std::cos(theta);
                float z = radius * std::sin(theta);
                float u = x + 0.5f;
                float v = z + 0.5f;
                return makeVertex(glm::vec3(x, y, z), normal, u, v);
            };

            addQuad(data, point(r0, j), point(r1, j), point(r1, j + 1), point(r0, j + 1));
        }
    }
}

void makeGableRoof(std::vector<float> &data) {

    // front triangle
    glm::vec3 a(-0.5f, -0.5f, 0.5f);
    glm::vec3 b( 0.5f, -0.5f, 0.5f);
    glm::vec3 c( 0.0f,  0.5f, 0.5f);

    // back triangle
    glm::vec3 d(-0.5f, -0.5f, -0.5f);
    glm::vec3 e( 0.5f, -0.5f, -0.5f);
    glm::vec3 f( 0.0f,  0.5f, -0.5f);

    auto triangle = [&](glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, glm::vec3 normal) {
        addTriangle(data, makeVertex(p1, normal, 0.f, 0.f), makeVertex(p2, normal, 1.f, 0.f), makeVertex(p3, normal, 0.5f, 1.f));
    };

    auto quad = [&](glm::vec3 p1, glm::vec3 p2, glm::vec3 p3, glm::vec3 p4, glm::vec3 normal) {
        addQuad(data, makeVertex(p1, normal, 0.f, 0.f), makeVertex(p2, normal, 1.f, 0.f), makeVertex(p3, normal, 1.f, 1.f), makeVertex(p4, normal, 0.f, 1.f));
    };

    // front and back
    triangle(a, b, c, glm::vec3(0.f, 0.f, 1.f));
    triangle(d, e, f, glm::vec3(0.f, 0.f, -1.f));

    // sloped roof surfaces
    quad(a, c, f, d, glm::vec3(-2.f, 1.f, 0.f));
    quad(b, c, f, e, glm::vec3( 2.f, 1.f, 0.f));

    // bottom
    quad(a, b, e, d, glm::vec3(0.f, -1.f, 0.f));
}


//-----------FLOATING ISLAND-------------------
constexpr int islandSegments=48;
constexpr float islandPi=3.14159265f;

// irregular perimeter rim
glm::vec3 islandRimPoint(int i) {
    float angle=2.f*islandPi*i/islandSegments;
    float radius=0.5f*(1.f+0.04f*std::sin(5.f*angle) +0.03f*std::cos(9.f*angle));

    return glm::vec3(radius*std::cos(angle),0.f, radius*std::sin(angle));
}

// Island surface
void makeIslandTop(std::vector<float>&data) {
    glm::vec3 normal(0.f,1.f,0.f);
    glm::vec3 center(0.f);

    for(int i=0;i<islandSegments;i++) {
        glm::vec3 a=islandRimPoint(i);
        glm::vec3 b=islandRimPoint((i+1)%islandSegments);
        // planar uv mapping
        addTriangle(data, makeVertex(center,normal,0.5f,0.5f), makeVertex(b,normal,b.x+0.5f,b.z+0.5f), makeVertex(a,normal,a.x+0.5f,a.z+0.5f));
    }
}

// irregular perimeter rings that narrow toward the bottom
glm::vec3 islandRockPoint(int ring,int i) {
    const float widths[]={1.f,0.95f,0.72f,0.35f};
    const float heights[]={0.f,-2.f,-5.f,-9.f};

    glm::vec3 p=islandRimPoint(i%islandSegments);

    float angle=2.f*islandPi*i/islandSegments;
    // preserve the top rim
    float variation = ring==0 ? 1.f : 1.f+0.12f*std::sin(7.f*angle+ring);

    p.x*=widths[ring]*variation;
    p.z*=widths[ring]*variation;
    p.y=heights[ring];

    if(ring>0)
        p.y+=0.4f*std::sin(5.f*angle+ring);

    return p;
}

//
void makeIslandRock(std::vector<float>&data) {
    // flat normals
    auto emit=[&](glm::vec3 a,glm::vec3 b,glm::vec3 c, glm::vec2 uvA,glm::vec2 uvB,glm::vec2 uvC) {
        glm::vec3 n=glm::normalize(glm::cross(b-a,c-a));
        addTriangle(data, makeVertex(a,n,uvA.x,uvA.y), makeVertex(b,n,uvB.x,uvB.y), makeVertex(c,n,uvC.x,uvC.y));
    };

    // connect adjacent rock rings
    for(int ring=0;ring<3;ring++) {
        for(int i=0;i<islandSegments;i++) {
            glm::vec3 a=islandRockPoint(ring,i);
            glm::vec3 b=islandRockPoint(ring,i+1);
            glm::vec3 c=islandRockPoint(ring+1,i+1);
            glm::vec3 d=islandRockPoint(ring+1,i);


            // wrap UV around the island
            float u0=float(i)/islandSegments;
            float u1=float(i+1)/islandSegments;
            float v0=float(ring)/4.f;
            float v1=float(ring+1)/4.f;

            emit(a,b,c,{u0,v0},{u1,v0},{u1,v1});
            emit(a,c,d,{u0,v0},{u1,v1},{u0,v1});
        }
    }

    // offset tip to close the bottom part
    glm::vec3 tip(0.035f,-12.5f,-0.025f);

    for(int i=0;i<islandSegments;i++) {
        glm::vec3 a=islandRockPoint(3,i);
        glm::vec3 b=islandRockPoint(3,i+1);

        float u0=float(i)/islandSegments;
        float u1=float(i+1)/islandSegments;

        emit(a,b,tip,{u0,0.75f},{u1,0.75f}, {(u0+u1)*0.5f,1.f});
    }
}

void makeGrassTuft(std::vector<float> &data) {
    const int bladeCount = 5;
    for (int i = 0; i < bladeCount; i++) {

        float angle = i * 2.399963f;
        glm::vec3 direction(std::cos(angle), 0.f, std::sin(angle));
        glm::vec3 right(-direction.z, 0.f, direction.x);
        glm::vec3 base = direction * 0.08f;
        float width = 0.10f;
        float height = 0.55f + 0.08f * i;
        glm::vec3 a = base - right * width * 0.5f;
        glm::vec3 b = base + right * width * 0.5f;
        glm::vec3 tip = base + direction * 0.23f + glm::vec3(0.f, height, 0.f);
        glm::vec3 normal = glm::normalize(glm::cross(b - a, tip - a));

        // front face
        addTriangle(data, makeVertex(a, normal, 0.f, 0.f), makeVertex(b, normal, 1.f, 0.f), makeVertex(tip, normal, 0.5f, 1.f));

        // back face
        addTriangle(data, makeVertex(a, -normal, 0.f, 0.f), makeVertex(tip, -normal, 0.5f, 1.f), makeVertex(b, -normal, 1.f, 0.f));
    }
}
} // namespace




std::vector<float> makeGeometry(PrimitiveType type, int param1, int param2) {
    std::vector<float> data;
    param1 = std::max(param1, 1);
    param2 = std::max(param2, 3);

    switch (type) {

    case PrimitiveType::PRIMITIVE_CUBE:
        makeCube(data, param1);
        break;

    case PrimitiveType::PRIMITIVE_SPHERE:
        makeSphere(data, std::max(param1, 2), param2);
        break;

    case PrimitiveType::PRIMITIVE_CONE:
        makeSide(data, param1, param2, true);
        makeCap(data, param1, param2, -1);
        break;

    case PrimitiveType::PRIMITIVE_CYLINDER:
        makeSide(data, param1, param2, false);
        makeCap(data, param1, param2, 1);
        makeCap(data, param1, param2, -1);
        break;

    case PrimitiveType::PRIMITIVE_ISLAND_TOP:
        makeIslandTop(data);
        break;

    case PrimitiveType::PRIMITIVE_ISLAND_ROCK:
        makeIslandRock(data);
        break;

    case PrimitiveType::PRIMITIVE_GABLE_ROOF:
        makeGableRoof(data);
        break;

    case PrimitiveType::PRIMITIVE_GRASS:
        makeGrassTuft(data);
        break;

    case PrimitiveType::PRIMITIVE_GLASS:
        makeCube(data, param1);
        break;

    default:
        break;
    }

    return data;
}
