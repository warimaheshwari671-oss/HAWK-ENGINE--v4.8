// scene.h - fly camera, scene tree, and the demo scene for Hawk Engine.
#pragma once

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "geometry.h"
#include "hawk_math.h"

namespace hawk {

// Fly camera. Yaw turns around the Y axis; pitch tilts up and down.
struct Camera {
    Vec3 position{0.0f, 3.0f, -16.0f};
    float yaw = 0.0f;
    float pitch = -0.12f;

    Vec3 Forward() const {
        return {std::cos(pitch) * std::sin(yaw), std::sin(pitch), std::cos(pitch) * std::cos(yaw)};
    }

    Vec3 Right() const { return Normalize(Cross(Vec3{0.0f, 1.0f, 0.0f}, Forward())); }

    Mat4 View() const { return LookAtLH(position, position + Forward(), Vec3{0.0f, 1.0f, 0.0f}); }
};

// One object to draw this frame.
struct DrawItem {
    MeshKind mesh;
    Mat4 world;
    Vec3 color;
};

// A node in the scene tree. Children inherit the parent's transform, like Godot's Node3D.
class Node {
public:
    std::string name;
    bool hasMesh = false;
    MeshKind mesh = MeshKind::Cube;
    Vec3 color{1.0f, 1.0f, 1.0f};
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 rotation{0.0f, 0.0f, 0.0f};  // radians around X, Y, and Z
    Vec3 scale{1.0f, 1.0f, 1.0f};

    Node* AddChild(std::unique_ptr<Node> child) {
        children_.push_back(std::move(child));
        return children_.back().get();
    }

    // Appends a DrawItem for this node (if it has a mesh) and for all of its children.
    void Collect(const Mat4& parentWorld, std::vector<DrawItem>& out) const {
        const Mat4 world = Multiply(LocalMatrix(), parentWorld);
        if (hasMesh) out.push_back(DrawItem{mesh, world, color});
        for (const auto& child : children_) child->Collect(world, out);
    }

private:
    Mat4 LocalMatrix() const {
        Mat4 m = Scale(scale);
        m = Multiply(m, RotateX(rotation.x));
        m = Multiply(m, RotateY(rotation.y));
        m = Multiply(m, RotateZ(rotation.z));
        return Multiply(m, Translate(position));
    }

    std::vector<std::unique_ptr<Node>> children_;
};

// Builds the demo scene. spinnerOut receives the node that main() animates.
inline std::unique_ptr<Node> BuildDemoScene(Node*& spinnerOut) {
    auto root = std::make_unique<Node>();
    root->name = "root";

    auto ground = std::make_unique<Node>();
    ground->name = "ground";
    ground->hasMesh = true;
    ground->mesh = MeshKind::Plane;
    ground->scale = Vec3{60.0f, 1.0f, 60.0f};
    ground->color = Vec3{0.06f, 0.07f, 0.09f};
    root->AddChild(std::move(ground));

    auto spinnerOwned = std::make_unique<Node>();
    spinnerOwned->name = "spinner";
    spinnerOwned->position = Vec3{0.0f, 2.0f, 0.0f};
    Node* spinner = root->AddChild(std::move(spinnerOwned));

    // Children of the spinner turn with it.
    auto core = std::make_unique<Node>();
    core->name = "core";
    core->hasMesh = true;
    core->mesh = MeshKind::Cube;
    core->scale = Vec3{1.6f, 1.6f, 1.6f};
    core->color = Vec3{0.30f, 0.52f, 0.95f};
    spinner->AddChild(std::move(core));

    auto orb = std::make_unique<Node>();
    orb->name = "orb";
    orb->hasMesh = true;
    orb->mesh = MeshKind::Sphere;
    orb->position = Vec3{3.0f, 0.0f, 0.0f};
    orb->scale = Vec3{0.7f, 0.7f, 0.7f};
    orb->color = Vec3{1.0f, 0.72f, 0.35f};
    spinner->AddChild(std::move(orb));

    for (int i = 0; i < 8; ++i) {
        const float angle = 2.0f * kPi * static_cast<float>(i) / 8.0f;
        const float height = 3.0f + static_cast<float>(i % 3) * 1.5f;
        auto pillar = std::make_unique<Node>();
        pillar->name = "pillar";
        pillar->hasMesh = true;
        pillar->mesh = MeshKind::Cube;
        pillar->position = Vec3{std::cos(angle) * 9.0f, height * 0.5f, std::sin(angle) * 9.0f};
        pillar->scale = Vec3{1.2f, height, 1.2f};
        pillar->color = Vec3{0.10f, 0.12f, 0.16f};
        root->AddChild(std::move(pillar));
    }

    spinnerOut = spinner;
    return root;
}

}  // namespace hawk
