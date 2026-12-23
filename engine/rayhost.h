#pragma once
#include "scene.h"
namespace ray {
struct F4 {
  float x, y, z, w;
};
using Buffer = std::vector<F4>;
J device();
J dxrDevice();
void dxr(const Buffer &, const Buffer &, const QVector<unsigned> &, unsigned *);
#ifdef __APPLE__
J metalDevice();
void metalTrace(const Buffer &, const Buffer &, const QVector<unsigned> &,
                unsigned *);
#else
inline J metalDevice() {
  throw std::runtime_error("Metal ray tracing requires macOS");
}
inline void metalTrace(const Buffer &, const Buffer &,
                       const QVector<unsigned> &, unsigned *) {
  metalDevice();
}
#endif
void execute(const Buffer &, const Buffer &, const Buffer &,
             const QVector<unsigned> &, unsigned *, size_t, int);
} // namespace ray
