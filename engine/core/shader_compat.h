// Lets one header be read by the C++ compiler and by the GPU shader compiler.
#pragma once
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define GE_FN static inline
#define GE_SHARED_BEGIN
#define GE_SHARED_END
#define GE_IN constant  // For a large value that is only read, as in `GE_IN GpuFrame& frame`.
#define GE_THREAD thread  // For a value that a function fills in, as in `GE_THREAD float& twist`.
// At least 16 bits, for colours and other numbers that need no more. Graphics chips work on twice as many at once.
typedef half mediump;
typedef half3 mediump3;
typedef half4 mediump4;
// Four numbers of 16 bits in a buffer.
typedef half4 packed_half4x16;
static inline half4 unpack_half4(half4 v) { return v; }
#else
#include <cstdint>

#include "core/math.h"
#define GE_FN inline
#define GE_SHARED_BEGIN namespace ge {
#define GE_SHARED_END }
#define GE_IN const
#define GE_THREAD
namespace ge {
using uint = unsigned int;
using mediump = float;
using mediump3 = float3;
using mediump4 = float4;
// Four numbers of 16 bits in a buffer. render/pack.h fills and reads them.
struct alignas(8) packed_half4x16 {
    uint16_t x = 0, y = 0, z = 0, w = 0;
};
}  // namespace ge
#endif
