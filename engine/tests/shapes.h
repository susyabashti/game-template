// Things of every shape and size, for tests.
#pragma once
#include <string_view>
#include <vector>

#include "physics/solids.h"

namespace ge {

struct TestShape {
    const char* name;
    SolidShape shape;
};
inline const std::vector<TestShape>& test_shapes() {
    using K = SolidShape::Kind;
    static const std::vector<TestShape> all = {
        {"person", {K::kCylinder, {0.6f, 1.75f, 0.6f}}}, {"barrel", {K::kCylinder, {0.7f, 0.95f, 0.7f}}},  {"chair", {K::kBox, {0.46f, 0.9f, 0.48f}}},
        {"bottle", {K::kCylinder, {0.1f, 0.3f, 0.1f}}},  {"table", {K::kBox, {1.6f, 0.78f, 0.9f}}},        {"bell", {K::kCylinder, {0.12f, 0.2f, 0.12f}}},
        {"crate", {K::kBox, {0.62f, 0.3f, 0.42f}}},      {"chips", {K::kCylinder, {0.337f, 0.195f, 0.383f}}}, {"wheel", {K::kCylinder, {0.4f, 0.13f, 0.4f}}},
        {"capsule", {K::kCapsule, {0.3f, 0.9f, 0.3f}}},
    };
    return all;
}
inline std::vector<SolidShape> all_shapes() {
    std::vector<SolidShape> out;
    for (const TestShape& s : test_shapes()) out.push_back(s.shape);
    return out;
}
inline ShapeId find_shape(std::string_view name) {
    for (size_t i = 0; i < test_shapes().size(); ++i)
        if (name == test_shapes()[i].name) return ShapeId(i);
    return 0;
}

}  // namespace ge
