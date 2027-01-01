// Surfaces that the graphics chip paints while a model loads, so that one shape can come in many finishes without a set of
// pictures for each. The rules of a finish are in render/paint.h. Give an ImageFile a Painting to use one.
#pragma once
#include <memory>
#include <vector>

#include "render/gpu_types.h"
#include "render/paint.h"
#include "scene/scene.h"

namespace ge {

// The shape a painting is made on.
struct PaintShape {
    std::vector<GpuVertex> vertices;
    std::vector<uint8_t> zones;  // One for each vertex, or empty.
    std::vector<uint32_t> indices;
};

// Everything needed to paint one surface. The result is three pictures, as Painted in render/paint.h says.
struct Painting {
    PaintRules rules = {};
    std::shared_ptr<const PaintShape> shape;
    std::shared_ptr<const ImageFile> marks;   // Red open, green edges, blue crevices.
    std::shared_ptr<const ImageFile> detail;  // Red and green the slope of engraved things, blue their depth.
    std::shared_ptr<const ImageFile> art;     // Null when the finish has none. Colours, or one height for engraving.
    int size = 2048;                          // Texels along each side of the pictures.
};

}  // namespace ge
