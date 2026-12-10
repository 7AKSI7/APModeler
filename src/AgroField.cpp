#include "AgroField.hpp"
#include "AgroMath.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
constexpr float kRadToDeg = 180.0f / 3.14159265358979323846f;
} // namespace

CropParams getDefaultCropParams(CropType type) {
    switch (type) {
        case CropType::WinterWheat:
            return {CropType::WinterWheat, "Озимая пшеница", 0.45f, 1.25f, 0.85f, 13.5f, 14.0f, 3.0f, 14.0f};
        case CropType::SpringBarley:
            return {CropType::SpringBarley, "Яровой ячмень", 0.38f, 1.10f, 0.70f, 14.0f, 15.0f, 2.8f, 13.0f};
        case CropType::Oats:
            return {CropType::Oats, "Овёс", 0.32f, 1.40f, 0.95f, 14.5f, 16.5f, 3.2f, 15.0f};
    }
    return {CropType::WinterWheat, "Озимая пшеница", 0.45f, 1.25f, 0.85f, 13.5f, 14.0f, 3.0f, 14.0f};
}

AgroField::AgroField(int width, int height, float cell_size)
    : width_(width), height_(height), cell_size_(cell_size) {
    current_crop_ = getDefaultCropParams(CropType::WinterWheat);
    frost_strips.name = "Полосы вымерзания";
    weed_patches.name = "Локальные очаги сорняков";
    lodging_zones.name = "Полегание стеблей";
    resize(width, height);
}

void AgroField::resize(int width, int height) {
    width_ = std::max(10, width);
    height_ = std::max(10, height);
    grid_.resize(static_cast<size_t>(width_ * height_));
    frost_strips.resize(width_, height_, 0.0f);
    weed_patches.resize(width_, height_, 0.0f);
    lodging_zones.resize(width_, height_, 0.0f);
}

void AgroField::setCrop(CropType type) {
    current_crop_ = getDefaultCropParams(type);
}

bool AgroField::inBounds(int i, int j) const {
    return i >= 0 && i < width_ && j >= 0 && j < height_;
}

const CellStatic& AgroField::getStaticCell(int i, int j) const {
    return grid_[static_cast<size_t>(j * width_ + i)];
}

void AgroField::generate(const FieldConfig& cfg) {
    resize(width_, height_);

    const float field_w = static_cast<float>(width_) * cell_size_;
    const float field_h = static_cast<float>(height_) * cell_size_;
    const float hill_cx = field_w * 0.35f;
    const float hill_cy = field_h * 0.60f;
    const float effective_sigma = std::min(cfg.hill_sigma, std::min(field_w, field_h) * 0.35f);
    const float two_sigma_sq = 2.0f * std::max(5.0f, effective_sigma) * std::max(5.0f, effective_sigma);

    double elevation_sum = 0.0;

    for (int j = 0; j < height_; ++j) {
        for (int i = 0; i < width_; ++i) {
            float x = (static_cast<float>(i) + 0.5f) * cell_size_;
            float y = (static_cast<float>(j) + 0.5f) * cell_size_;

            // 1. Плавный рельеф (многомасштабный шум + локальный холм)
            float base_wave = cfg.relief_amplitude * AgroMath::fbm2D(x * 0.022f, y * 0.022f, cfg.seed, 3);
            float dx = x - hill_cx;
            float dy = y - hill_cy;
            float hill = cfg.hill_height * std::exp(-(dx * dx + dy * dy) / two_sigma_sq);
            float z = base_wave + hill;

            // 2. Экспоненциальное затухание плодородия у края поля + плавный шум
            float dist_to_edge = std::min({x, y, field_w - x, field_h - y});
            float edge_factor = std::exp(-dist_to_edge / std::max(1.0f, cfg.edge_decay_length));
            float edge_penalty = cfg.edge_drop * edge_factor;
            float fertility_noise = 0.10f * AgroMath::fbm2D(x * 0.03f, y * 0.03f, cfg.seed + 777u, 2);
            float smooth_k = AgroMath::clampf(1.0f - edge_penalty + fertility_noise, 0.45f, 1.25f);

            // 3. Перемешанные по всему полю сорняки (плавный фон + экспонента от края)
            float weed_mix_noise = 0.5f * (1.0f + AgroMath::fbm2D(x * 0.07f, y * 0.07f, cfg.seed + 555u, 3));
            float diffuse_weed = cfg.diffuse_weed_mass * (0.45f + 1.15f * weed_mix_noise) +
                                 cfg.edge_weed_boost * edge_factor;

            size_t idx = static_cast<size_t>(j * width_ + i);
            grid_[idx].elevation = z;
            grid_[idx].smooth_factor = smooth_k;
            grid_[idx].diffuse_weed_base = std::max(0.0f, diffuse_weed);
            elevation_sum += static_cast<double>(z);

            // 4. Локальные очаги сорняков и полегания (через порог плавного шума)
            float weed_n = AgroMath::fbm2D(x * 0.045f, y * 0.045f, cfg.seed + 303u, 2);
            weed_patches.mask[idx] = AgroMath::smoothstep(0.28f, 0.58f, weed_n);

            float lodg_n = AgroMath::fbm2D(x * 0.035f, y * 0.035f, cfg.seed + 909u, 2);
            lodging_zones.mask[idx] = AgroMath::smoothstep(0.35f, 0.65f, lodg_n);
        }
    }

    mean_elevation_ = static_cast<float>(elevation_sum / static_cast<double>(width_ * height_));
    computeSlopes();
    applyFrostStrips(cfg.normal_strip_m, cfg.frost_strip_m, cfg.strip_angle_deg, cfg.strip_transition_m);
}

void AgroField::computeSlopes() {
    for (int j = 0; j < height_; ++j) {
        int jm = std::max(0, j - 1);
        int jp = std::min(height_ - 1, j + 1);
        float dy = static_cast<float>(jp - jm) * cell_size_;

        for (int i = 0; i < width_; ++i) {
            int im = std::max(0, i - 1);
            int ip = std::min(width_ - 1, i + 1);
            float dx = static_cast<float>(ip - im) * cell_size_;

            float dz_dx = (getStaticCell(ip, j).elevation - getStaticCell(im, j).elevation) / dx;
            float dz_dy = (getStaticCell(i, jp).elevation - getStaticCell(i, jm).elevation) / dy;

            float grad = std::sqrt(dz_dx * dz_dx + dz_dy * dz_dy);
            grid_[static_cast<size_t>(j * width_ + i)].slope_deg = std::atan(grad) * kRadToDeg;
        }
    }
}

void AgroField::applyFrostStrips(float normal_width_m, float frost_width_m,
                                 float angle_deg, float transition_m) {
    float period = normal_width_m + frost_width_m;
    if (period <= 0.01f) return;

    float rad = angle_deg * kDegToRad;
    float cos_a = std::cos(rad);
    float sin_a = std::sin(rad);

    for (int j = 0; j < height_; ++j) {
        for (int i = 0; i < width_; ++i) {
            float x = (static_cast<float>(i) + 0.5f) * cell_size_;
            float y = (static_cast<float>(j) + 0.5f) * cell_size_;

            float u = x * cos_a + y * sin_a;
            float s = std::fmod(u, period);
            if (s < 0.0f) s += period;

            float enter = AgroMath::smoothstep(normal_width_m - transition_m * 0.5f,
                                               normal_width_m + transition_m * 0.5f, s);
            float exit = 1.0f - AgroMath::smoothstep(period - transition_m * 0.5f,
                                                     period + transition_m * 0.5f, s);

            frost_strips.mask[static_cast<size_t>(j * width_ + i)] = enter * exit;
        }
    }
}

void AgroField::toggleAnomalyCell(AnomalyLayer& layer, int i, int j) {
    if (inBounds(i, j)) {
        layer.toggleAt(i, j, width_);
    }
}

void AgroField::setAnomalyCell(AnomalyLayer& layer, int i, int j, float value) {
    if (inBounds(i, j)) {
        layer.setAt(i, j, width_, AgroMath::clampf(value, 0.0f, 1.0f));
    }
}

void AgroField::setAnomalyBrush(AnomalyLayer& layer, int center_i, int center_j,
                                int radius_cells, float value) {
    int r2 = radius_cells * radius_cells;
    for (int dj = -radius_cells; dj <= radius_cells; ++dj) {
        for (int di = -radius_cells; di <= radius_cells; ++di) {
            if (di * di + dj * dj <= r2) {
                setAnomalyCell(layer, center_i + di, center_j + dj, value);
            }
        }
    }
}

CellDynamic AgroField::evaluateCell(int i, int j) const {
    const CellStatic& st = getStaticCell(i, j);

    float m_frost = frost_strips.getAt(i, j, width_);
    float m_weed = weed_patches.getAt(i, j, width_);
    float m_lodg = lodging_zones.getAt(i, j, width_);

    float lowland_depth = std::max(0.0f, mean_elevation_ - st.elevation);

    // 1. Сорняки: фоновые перемешанные по полю + локальные очаги + разрастание на вымерзших полосах
    float diffuse_w = diffuse_weeds_enabled
                          ? (st.diffuse_weed_base * diffuse_weed_scale + 0.015f * lowland_depth)
                          : 0.0f;
    float patch_w = 0.20f * m_weed;
    float frost_w = 0.14f * m_frost;

    CellDynamic out;
    out.weed_mass = diffuse_w + patch_w + frost_w;

    // 2. Угнетение культуры при сильной засорённости (конкуренция за влагу и свет)
    float weed_competition = AgroMath::clampf(1.0f - 0.35f * out.weed_mass, 0.75f, 1.0f);

    float base_grain = current_crop_.nominal_grain_mass * st.smooth_factor * weed_competition;
    float base_straw = base_grain * current_crop_.straw_to_grain_ratio;

    const float frost_grain_drop = 0.65f;
    const float frost_straw_drop = 0.45f;

    out.grain_mass = base_grain * (1.0f - frost_grain_drop * m_frost);
    out.straw_mass = base_straw * (1.0f - frost_straw_drop * m_frost);
    out.total_mass = out.grain_mass + out.straw_mass + out.weed_mass;

    out.lodging = m_lodg;
    out.stem_height = current_crop_.nominal_height * st.smooth_factor *
                      (1.0f - 0.35f * m_frost) * (1.0f - 0.50f * m_lodg);

    // 3. Суточная динамика влажности + сырость в низинах и от зелёных сорняков
    float f_diurnal = AgroMath::diurnalMoistureFactor(time_of_day);

    out.straw_moisture = current_crop_.min_straw_moisture +
                         current_crop_.diurnal_straw_amp * f_diurnal +
                         1.4f * lowland_depth +
                         9.0f * out.weed_mass;

    out.grain_moisture = current_crop_.min_grain_moisture +
                         current_crop_.diurnal_grain_amp * f_diurnal +
                         0.55f * lowland_depth;

    return out;
}