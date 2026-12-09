#include "AgroMath.hpp"
#include <algorithm>
#include <cmath>

namespace AgroMath {

namespace {
constexpr float kPi = 3.14159265358979323846f;

float hash2D(int ix, int iy, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(ix) * 374761393u +
                 static_cast<uint32_t>(iy) * 668265263u +
                 seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    return static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}
} // namespace

float clampf(float val, float min_val, float max_val) {
    return std::max(min_val, std::min(val, max_val));
}

float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

float smoothstep(float edge0, float edge1, float x) {
    if (std::abs(edge1 - edge0) < 1e-6f) {
        return (x >= edge1) ? 1.0f : 0.0f;
    }
    float t = clampf((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float valueNoise2D(float x, float y, uint32_t seed) {
    int x0 = static_cast<int>(std::floor(x));
    int y0 = static_cast<int>(std::floor(y));
    int x1 = x0 + 1;
    int y1 = y0 + 1;

    float tx = x - static_cast<float>(x0);
    float ty = y - static_cast<float>(y0);

    // Квинтик-сглаживание для отсутствия изломов на границах сетки
    float u = tx * tx * tx * (tx * (tx * 6.0f - 15.0f) + 10.0f);
    float v = ty * ty * ty * (ty * (ty * 6.0f - 15.0f) + 10.0f);

    float n00 = hash2D(x0, y0, seed);
    float n10 = hash2D(x1, y0, seed);
    float n01 = hash2D(x0, y1, seed);
    float n11 = hash2D(x1, y1, seed);

    float nx0 = lerpf(n00, n10, u);
    float nx1 = lerpf(n01, n11, u);
    return lerpf(nx0, nx1, v) * 2.0f - 1.0f; // диапазон [-1..1]
}

float fbm2D(float x, float y, uint32_t seed, int octaves) {
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    float norm = 0.0f;

    for (int o = 0; o < octaves; ++o) {
        sum += amp * valueNoise2D(x * freq, y * freq, seed + static_cast<uint32_t>(o * 101));
        norm += amp;
        amp *= 0.5f;
        freq *= 2.0f;
    }
    return (norm > 0.0f) ? (sum / norm) : 0.0f;
}

float diurnalMoistureFactor(float time_of_day) {
    float t = std::fmod(time_of_day, 24.0f);
    if (t < 0.0f) t += 24.0f;

    // Плавный суточный ход температуры/влажности воздуха (пик сырости около 04:00)
    float base_cycle = 0.5f * (1.0f + std::cos(2.0f * kPi * (t - 4.0f) / 24.0f));

    // Утренняя роса: накопление до 06:00 и экспоненциальное высыхание после восхода
    const float t_sunrise = 6.0f;
    const float tau_dry = 3.5f; // постоянная времени высыхания (ч)
    float dew = 0.0f;

    if (t <= t_sunrise) {
        float dt = (t - t_sunrise) / 2.2f;
        dew = std::exp(-0.5f * dt * dt);
    } else {
        dew = std::exp(-(t - t_sunrise) / tau_dry);
    }

    return AgroMath::clampf(0.35f * base_cycle + 0.65f * dew, 0.0f, 1.0f);
}

} // namespace AgroMath