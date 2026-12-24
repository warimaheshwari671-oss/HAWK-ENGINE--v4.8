// geometry.h - procedural meshes for Hawk Engine: cube, plane, and sphere.
#pragma once

#include <cstdint>
#include <vector>

#include "hawk_math.h"

namespace hawk {

enum class MeshKind : int { Cube = 0, Plane = 1, Sphere = 2 };

struct Vertex {
    Vec3 position;
    Vec3 normal;
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};

// Unit cube centered on the origin. Each face has its own vertices so the lighting stays sharp.
inline MeshData MakeCube() {
    const Vec3 normals[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    const Vec3 tangents[6] = {{0, 0, 1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}};
    const Vec3 bitangents[6] = {{0, 1, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};
    const float corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};

    MeshData mesh;
    for (int face = 0; face < 6; ++face) {
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        for (const auto& corner : corners) {
            const Vec3 p = normals[face] * 0.5f + tangents[face] * (0.5f * corner[0]) +
                           bitangents[face] * (0.5f * corner[1]);
            mesh.vertices.push_back(Vertex{p, normals[face]});
        }
        mesh.indices.insert(mesh.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
    return mesh;
}

// Flat square on the XZ plane, facing up (+Y), spanning -0.5 to 0.5.
inline MeshData MakePlane() {
    const Vec3 up{0.0f, 1.0f, 0.0f};
    MeshData mesh;
    mesh.vertices = {
        Vertex{{-0.5f, 0.0f, -0.5f}, up},
        Vertex{{0.5f, 0.0f, -0.5f}, up},
        Vertex{{0.5f, 0.0f, 0.5f}, up},
        Vertex{{-0.5f, 0.0f, 0.5f}, up},
    };
    mesh.indices = {0, 1, 2, 0, 2, 3};
    return mesh;
}

// UV sphere with radius 0.5, centered on the origin.
inline MeshData MakeSphere(int slices = 24, int stacks = 16) {
    MeshData mesh;
    for (int i = 0; i <= stacks; ++i) {
        const float theta = kPi * static_cast<float>(i) / static_cast<float>(stacks);
        for (int j = 0; j <= slices; ++j) {
            const float phi = 2.0f * kPi * static_cast<float>(j) / static_cast<float>(slices);
            const Vec3 n{std::sin(theta) * std::cos(phi), std::cos(theta), std::sin(theta) * std::sin(phi)};
            mesh.vertices.push_back(Vertex{n * 0.5f, n});
        }
    }
    const uint32_t ring = static_cast<uint32_t>(slices + 1);
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            const uint32_t a = static_cast<uint32_t>(i) * ring + static_cast<uint32_t>(j);
            const uint32_t b = a + ring;
            mesh.indices.insert(mesh.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    return mesh;
}

inline MeshData MakeMesh(MeshKind kind) {
    switch (kind) {
        case MeshKind::Plane:
            return MakePlane();
        case MeshKind::Sphere:
            return MakeSphere();
        case MeshKind::Cube:
        default:
            return MakeCube();
    }
}

}  // namespace hawk
