// particle_renderer.hpp - Draws particles as depth-tested screen billboards.
#pragma once

#include <vector>

#include "core/thread_pool.hpp"
#include "render/framebuffer.hpp"
#include "render/material.hpp"
#include "scene/particles.hpp"

namespace tr {

// Particles are projected once and then blended in parallel by horizontal
// bands of the screen. Every band walks the particles in the same order, so
// the result is identical for any thread count.
void drawParticles(const std::vector<Particle>& particles, const FrameUniforms& u, Framebuffer& fb,
                   ThreadPool& pool);

}  // namespace tr
