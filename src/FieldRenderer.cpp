#include "FieldRenderer.hpp"
#include "AgroMath.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr float kStep120 = 2.09439510239319549231f;
constexpr float kStep90  = 1.57079632679489661923f;

Color lerpColor(Color a, Color b, float t) {
    t = AgroMath::clampf(t, 0.0f, 1.0f);
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        255
    };
}

Color heatRedYellowGreen(float t) {
    t = AgroMath::clampf(t, 0.0f, 1.0f);
    if (t < 0.5f) {
        return lerpColor({210, 55, 45, 255}, {235, 200, 50, 255}, t * 2.0f);
    }
    return lerpColor({235, 200, 50, 255}, {45, 175, 75, 255}, (t - 0.5f) * 2.0f);
}

Color heatMoisture(float t) {
    t = AgroMath::clampf(t, 0.0f, 1.0f);
    if (t < 0.5f) {
        return lerpColor({225, 195, 95, 255}, {65, 185, 205, 255}, t * 2.0f);
    }
    return lerpColor({65, 185, 205, 255}, {30, 75, 195, 255}, (t - 0.5f) * 2.0f);
}

// 1. Озимая пшеница: плотные прямостоячие стебли + утолщённый тяжелый колос сверху
void emitWheatTuft(float rx, float ry, float rz,
                   float tilt_x, float tilt_z,
                   float height, float cs, float yaw_offset,
                   float wet) {
    Color root_col = {138, 108, 44, 255};
    Color stem_col = lerpColor({234, 182, 54, 255}, {166, 136, 56, 255}, wet);
    Color ear_col  = lerpColor({252, 212, 76, 255}, {182, 152, 66, 255}, wet);

    float half_w = 0.055f * cs;
    float splay_r = 0.11f * cs;

    for (int k = 0; k < 3; ++k) {
        float a = yaw_offset + static_cast<float>(k) * kStep120;
        float dx = std::cos(a);
        float dz = std::sin(a);
        float px = -dz;
        float pz = dx;

        // Основной стебель
        float bx = rx + dx * 0.025f;
        float bz = rz + dz * 0.025f;
        float tx = rx + tilt_x + dx * splay_r;
        float ty = ry + height;
        float tz = rz + tilt_z + dz * splay_r;

        rlColor4ub(root_col.r, root_col.g, root_col.b, 255);
        rlVertex3f(bx - px * half_w, ry, bz - pz * half_w);
        rlVertex3f(bx + px * half_w, ry, bz + pz * half_w);
        rlColor4ub(stem_col.r, stem_col.g, stem_col.b, 255);
        rlVertex3f(tx, ty, tz);

        // Утолщённый колос в верхней трети стебля (веретенообразный флажок)
        float ear_base_x = rx + tilt_x * 0.65f + dx * (splay_r * 0.65f);
        float ear_base_y = ry + height * 0.66f;
        float ear_base_z = rz + tilt_z * 0.65f + dz * (splay_r * 0.65f);
        float ear_w = 0.095f * cs;

        rlColor4ub(stem_col.r, stem_col.g, stem_col.b, 255);
        rlVertex3f(ear_base_x - px * ear_w, ear_base_y, ear_base_z - pz * ear_w);
        rlVertex3f(ear_base_x + px * ear_w, ear_base_y, ear_base_z + pz * ear_w);
        rlColor4ub(ear_col.r, ear_col.g, ear_col.b, 255);
        rlVertex3f(tx + dx * 0.02f, ty + height * 0.06f, tz + dz * 0.02f);
    }
}

// 2. Яровой ячмень: светло-соломенный, поникающий (склонённый) колос + длинные ости
void emitBarleyTuft(float rx, float ry, float rz,
                    float tilt_x, float tilt_z,
                    float height, float cs, float yaw_offset,
                    float wet) {
    Color root_col = {148, 144, 84, 255};
    Color stem_col = lerpColor({236, 224, 134, 255}, {175, 168, 98, 255}, wet);
    Color awn_col  = lerpColor({252, 246, 188, 255}, {195, 190, 135, 255}, wet);

    float half_w = 0.055f * cs;
    float splay_r = 0.13f * cs;

    for (int k = 0; k < 3; ++k) {
        float a = yaw_offset + static_cast<float>(k) * kStep120;
        float dx = std::cos(a);
        float dz = std::sin(a);
        float px = -dz;
        float pz = dx;

        // Стебель до изгиба колоса
        float bx = rx + dx * 0.03f;
        float bz = rz + dz * 0.03f;
        float neck_x = rx + tilt_x * 0.8f + dx * splay_r;
        float neck_y = ry + height * 0.88f;
        float neck_z = rz + tilt_z * 0.8f + dz * splay_r;

        rlColor4ub(root_col.r, root_col.g, root_col.b, 255);
        rlVertex3f(bx - px * half_w, ry, bz - pz * half_w);
        rlVertex3f(bx + px * half_w, ry, bz + pz * half_w);
        rlColor4ub(stem_col.r, stem_col.g, stem_col.b, 255);
        rlVertex3f(neck_x, neck_y, neck_z);

        // Поникающий колос с длинными остями, свешивающийся в сторону
        float droop_x = neck_x + dx * (0.16f * cs) + tilt_x * 0.35f;
        float droop_y = neck_y - height * 0.14f;
        float droop_z = neck_z + dz * (0.16f * cs) + tilt_z * 0.35f;
        float head_w = 0.065f * cs;

        rlColor4ub(stem_col.r, stem_col.g, stem_col.b, 255);
        rlVertex3f(neck_x - px * head_w, neck_y, neck_z - pz * head_w);
        rlVertex3f(neck_x + px * head_w, neck_y, neck_z + pz * head_w);
        rlColor4ub(awn_col.r, awn_col.g, awn_col.b, 255);
        rlVertex3f(droop_x, droop_y, droop_z);
    }
}

// 3. Овёс: высокий стебель зеленовато-золотистого тона + широкая раскидистая метёлка
void emitOatsTuft(float rx, float ry, float rz,
                  float tilt_x, float tilt_z,
                  float height, float cs, float yaw_offset,
                  float wet) {
    Color root_col    = {106, 132, 62, 255};
    Color stem_col    = lerpColor({196, 214, 112, 255}, {142, 160, 78, 255}, wet);
    Color panicle_col = lerpColor({228, 238, 154, 255}, {168, 180, 102, 255}, wet);

    float half_w = 0.048f * cs;
    float splay_r = 0.09f * cs;

    // 1. Высокий стройный стебель (3 грани)
    for (int k = 0; k < 3; ++k) {
        float a = yaw_offset + static_cast<float>(k) * kStep120;
        float dx = std::cos(a);
        float dz = std::sin(a);
        float px = -dz;
        float pz = dx;

        float bx = rx + dx * 0.02f;
        float bz = rz + dz * 0.02f;
        float tx = rx + tilt_x + dx * splay_r;
        float ty = ry + height;
        float tz = rz + tilt_z + dz * splay_r;

        rlColor4ub(root_col.r, root_col.g, root_col.b, 255);
        rlVertex3f(bx - px * half_w, ry, bz - pz * half_w);
        rlVertex3f(bx + px * half_w, ry, bz + pz * half_w);
        rlColor4ub(stem_col.r, stem_col.g, stem_col.b, 255);
        rlVertex3f(tx, ty, tz);
    }

    // 2. Раскидистая метёлка из 4 широко разведённых веточек в верхней части
    float node_x = rx + tilt_x * 0.72f;
    float node_y = ry + height * 0.72f;
    float node_z = rz + tilt_z * 0.72f;
    float branch_w = 0.045f * cs;
    float spread = 0.24f * cs;

    for (int b = 0; b < 4; ++b) {
        float a = yaw_offset + 0.35f + static_cast<float>(b) * kStep90;
        float dx = std::cos(a);
        float dz = std::sin(a);
        float px = -dz;
        float pz = dx;

        float tip_x = node_x + tilt_x * 0.25f + dx * spread;
        float tip_y = node_y + height * ((b % 2 == 0) ? 0.24f : 0.16f);
        float tip_z = node_z + tilt_z * 0.25f + dz * spread;

        rlColor4ub(stem_col.r, stem_col.g, stem_col.b, 255);
        rlVertex3f(node_x - px * branch_w, node_y, node_z - pz * branch_w);
        rlVertex3f(node_x + px * branch_w, node_y, node_z + pz * branch_w);
        rlColor4ub(panicle_col.r, panicle_col.g, panicle_col.b, 255);
        rlVertex3f(tip_x, tip_y, tip_z);
    }
}

// Зелёные пучки перемешанных и очаговых сорняков (широколистные раскидистые розетки)
void emitWeedTuft(float rx, float ry, float rz,
                  float tilt_x, float tilt_z,
                  float height, float cs, float yaw_offset) {
    Color weed_root = {44, 92, 34, 255};
    Color weed_tip  = {86, 178, 64, 255};

    float half_w = 0.085f * cs;
    float splay_r = 0.21f * cs;

    for (int k = 0; k < 3; ++k) {
        float a = yaw_offset + static_cast<float>(k) * kStep120;
        float dx = std::cos(a);
        float dz = std::sin(a);
        float px = -dz;
        float pz = dx;

        float bx = rx + dx * 0.03f;
        float bz = rz + dz * 0.03f;
        float tx = rx + tilt_x + dx * splay_r;
        float ty = ry + height;
        float tz = rz + tilt_z + dz * splay_r;

        rlColor4ub(weed_root.r, weed_root.g, weed_root.b, 255);
        rlVertex3f(bx - px * half_w, ry, bz - pz * half_w);
        rlVertex3f(bx + px * half_w, ry, bz + pz * half_w);
        rlColor4ub(weed_tip.r, weed_tip.g, weed_tip.b, 255);
        rlVertex3f(tx, ty, tz);
    }
}

} // namespace

FieldRenderer::FieldRenderer() = default;

FieldRenderer::~FieldRenderer() {
    unloadMeshIfNeeded();
}

void FieldRenderer::unloadMeshIfNeeded() {
    if (mesh_uploaded_) {
        UnloadMesh(terrain_mesh_);
        terrain_mesh_ = Mesh{};
        mesh_uploaded_ = false;
    }
}

void FieldRenderer::rebuildGeometry(const AgroField& field) {
    unloadMeshIfNeeded();

    const int w = field.getWidth();
    const int h = field.getHeight();
    const float cs = field.getCellSize();

    cached_w_ = w;
    cached_h_ = h;

    const int vx_count = w + 1;
    const int vz_count = h + 1;
    const int total_verts = vx_count * vz_count;
    const int total_tris = w * h * 2;

    terrain_mesh_.vertexCount = total_verts;
    terrain_mesh_.triangleCount = total_tris;

    terrain_mesh_.vertices = static_cast<float*>(MemAlloc(total_verts * 3 * sizeof(float)));
    terrain_mesh_.normals = static_cast<float*>(MemAlloc(total_verts * 3 * sizeof(float)));
    terrain_mesh_.colors = static_cast<unsigned char*>(MemAlloc(total_verts * 4 * sizeof(unsigned char)));
    terrain_mesh_.indices = static_cast<unsigned short*>(MemAlloc(total_tris * 3 * sizeof(unsigned short)));

    for (int j = 0; j <= h; ++j) {
        for (int i = 0; i <= w; ++i) {
            float sum_z = 0.0f;
            int cnt = 0;
            for (int dj = -1; dj <= 0; ++dj) {
                for (int di = -1; di <= 0; ++di) {
                    int ci = i + di;
                    int cj = j + dj;
                    if (field.inBounds(ci, cj)) {
                        sum_z += field.getStaticCell(ci, cj).elevation;
                        ++cnt;
                    }
                }
            }
            float elev = (cnt > 0) ? (sum_z / static_cast<float>(cnt)) : 0.0f;
            int v_idx = j * vx_count + i;

            terrain_mesh_.vertices[v_idx * 3 + 0] = static_cast<float>(i) * cs;
            terrain_mesh_.vertices[v_idx * 3 + 1] = elev;
            terrain_mesh_.vertices[v_idx * 3 + 2] = static_cast<float>(j) * cs;

            terrain_mesh_.normals[v_idx * 3 + 0] = 0.0f;
            terrain_mesh_.normals[v_idx * 3 + 1] = 1.0f;
            terrain_mesh_.normals[v_idx * 3 + 2] = 0.0f;

            terrain_mesh_.colors[v_idx * 4 + 0] = 180;
            terrain_mesh_.colors[v_idx * 4 + 1] = 160;
            terrain_mesh_.colors[v_idx * 4 + 2] = 80;
            terrain_mesh_.colors[v_idx * 4 + 3] = 255;
        }
    }

    int idx_ptr = 0;
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            unsigned short v00 = static_cast<unsigned short>(j * vx_count + i);
            unsigned short v10 = static_cast<unsigned short>(j * vx_count + (i + 1));
            unsigned short v01 = static_cast<unsigned short>((j + 1) * vx_count + i);
            unsigned short v11 = static_cast<unsigned short>((j + 1) * vx_count + (i + 1));

            terrain_mesh_.indices[idx_ptr++] = v00;
            terrain_mesh_.indices[idx_ptr++] = v01;
            terrain_mesh_.indices[idx_ptr++] = v10;

            terrain_mesh_.indices[idx_ptr++] = v10;
            terrain_mesh_.indices[idx_ptr++] = v01;
            terrain_mesh_.indices[idx_ptr++] = v11;
        }
    }

    for (int j = 0; j <= h; ++j) {
        int jm = std::max(0, j - 1);
        int jp = std::min(h, j + 1);
        for (int i = 0; i <= w; ++i) {
            int im = std::max(0, i - 1);
            int ip = std::min(w, i + 1);

            float hl = terrain_mesh_.vertices[(j * vx_count + im) * 3 + 1];
            float hr = terrain_mesh_.vertices[(j * vx_count + ip) * 3 + 1];
            float hd = terrain_mesh_.vertices[(jm * vx_count + i) * 3 + 1];
            float hu = terrain_mesh_.vertices[(jp * vx_count + i) * 3 + 1];

            Vector3 n = Vector3Normalize({hl - hr, 2.0f * cs, hd - hu});
            int v_idx = j * vx_count + i;
            terrain_mesh_.normals[v_idx * 3 + 0] = n.x;
            terrain_mesh_.normals[v_idx * 3 + 1] = n.y;
            terrain_mesh_.normals[v_idx * 3 + 2] = n.z;
        }
    }

    UploadMesh(&terrain_mesh_, true);
    mesh_uploaded_ = true;
}

Color FieldRenderer::computeCellColor(const AgroField& field, int i, int j, VisMode mode) const {
    const int w = field.getWidth();
    CellDynamic dyn = field.evaluateCell(i, j);
    float m_frost = field.frost_strips.getAt(i, j, w);
    float m_weed = field.weed_patches.getAt(i, j, w);
    float m_lodg = field.lodging_zones.getAt(i, j, w);

    switch (mode) {
        case VisMode::Realistic: {
            Color base = {178, 144, 64, 255}; // Озимая пшеница
            if (field.getCrop().type == CropType::SpringBarley) {
                base = {192, 178, 96, 255};   // Яровой ячмень (светло-соломенный)
            } else if (field.getCrop().type == CropType::Oats) {
                base = {152, 168, 76, 255};   // Овёс (зеленовато-золотистый)
            }

            base = lerpColor(base, {102, 84, 60, 255}, m_frost * 0.85f);
            base = lerpColor(base, {74, 136, 56, 255}, AgroMath::clampf(dyn.weed_mass * 2.0f, 0.0f, 0.72f));
            float wet = AgroMath::clampf((dyn.straw_moisture - 14.0f) / 18.0f, 0.0f, 1.0f);
            base = lerpColor(base, {72, 62, 44, 255}, wet * 0.35f);
            return base;
        }
        case VisMode::GrainYield: {
            float t = (dyn.grain_mass - 0.10f) / 0.45f;
            return heatRedYellowGreen(t);
        }
        case VisMode::StrawMoisture: {
            float t = (dyn.straw_moisture - 13.0f) / 18.0f;
            return heatMoisture(t);
        }
        case VisMode::GrainMoisture: {
            float t = (dyn.grain_moisture - 13.0f) / 6.0f;
            return heatMoisture(t);
        }
        case VisMode::AnomalyMasks: {
            Color c = {145, 155, 140, 255};
            if (m_frost > 0.05f) c = lerpColor(c, {55, 165, 235, 255}, m_frost);
            if (m_weed > 0.05f)  c = lerpColor(c, {60, 195, 75, 255}, m_weed * 0.8f);
            if (m_lodg > 0.05f)  c = lerpColor(c, {225, 85, 55, 255}, m_lodg * 0.8f);
            return c;
        }
    }
    return WHITE;
}

void FieldRenderer::updateColors(const AgroField& field, VisMode mode) {
    if (!mesh_uploaded_) return;

    const int w = field.getWidth();
    const int h = field.getHeight();
    const int vx_count = w + 1;

    std::vector<Color> cell_colors(static_cast<size_t>(w * h));
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            cell_colors[static_cast<size_t>(j * w + i)] = computeCellColor(field, i, j, mode);
        }
    }

    for (int j = 0; j <= h; ++j) {
        for (int i = 0; i <= w; ++i) {
            int r = 0, g = 0, b = 0, cnt = 0;
            for (int dj = -1; dj <= 0; ++dj) {
                for (int di = -1; di <= 0; ++di) {
                    int ci = i + di;
                    int cj = j + dj;
                    if (field.inBounds(ci, cj)) {
                        Color c = cell_colors[static_cast<size_t>(cj * w + ci)];
                        r += c.r;
                        g += c.g;
                        b += c.b;
                        ++cnt;
                    }
                }
            }
            int v_idx = j * vx_count + i;
            terrain_mesh_.colors[v_idx * 4 + 0] = static_cast<unsigned char>(r / cnt);
            terrain_mesh_.colors[v_idx * 4 + 1] = static_cast<unsigned char>(g / cnt);
            terrain_mesh_.colors[v_idx * 4 + 2] = static_cast<unsigned char>(b / cnt);
            terrain_mesh_.colors[v_idx * 4 + 3] = 255;
        }
    }

    UpdateMeshBuffer(terrain_mesh_, 3, terrain_mesh_.colors,
                     terrain_mesh_.vertexCount * 4 * sizeof(unsigned char), 0);
}

void FieldRenderer::drawCropStalks(const AgroField& field) const {
    const int w = field.getWidth();
    const int h = field.getHeight();
    const float cs = field.getCellSize();
    const CropType crop_type = field.getCrop().type;

    const float sub_offsets[3][2] = {
        {-0.24f, -0.20f},
        { 0.25f, -0.15f},
        { 0.00f,  0.24f}
    };

    rlDisableBackfaceCulling();
    rlBegin(RL_TRIANGLES);

    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const CellStatic& st = field.getStaticCell(i, j);
            CellDynamic dyn = field.evaluateCell(i, j);

            float density = AgroMath::clampf((dyn.grain_mass + dyn.straw_mass) / 0.85f, 0.15f, 1.0f);
            float cx = (static_cast<float>(i) + 0.5f) * cs;
            float cz = (static_cast<float>(j) + 0.5f) * cs;
            float base_y = st.elevation;

            float cell_yaw = static_cast<float>((i * 73 + j * 137) % 360) * DEG2RAD;

            int crop_tufts = (density < 0.35f) ? 1 : ((density < 0.68f) ? 2 : 3);
            float stalk_h = dyn.stem_height * 1.25f * (1.0f - 0.45f * dyn.lodging);
            float tilt_x = dyn.lodging * dyn.stem_height * 0.70f;
            float tilt_z = tilt_x * 0.35f;
            float wet = AgroMath::clampf((dyn.straw_moisture - 14.0f) / 16.0f, 0.0f, 1.0f);

            for (int t = 0; t < crop_tufts; ++t) {
                float ox = cx + sub_offsets[t][0] * cs;
                float oz = cz + sub_offsets[t][1] * cs;
                float tuft_yaw = cell_yaw + static_cast<float>(t) * 0.75f;

                if (crop_type == CropType::WinterWheat) {
                    emitWheatTuft(ox, base_y, oz, tilt_x, tilt_z, stalk_h, cs, tuft_yaw, wet);
                } else if (crop_type == CropType::SpringBarley) {
                    emitBarleyTuft(ox, base_y, oz, tilt_x, tilt_z, stalk_h, cs, tuft_yaw, wet);
                } else {
                    emitOatsTuft(ox, base_y, oz, tilt_x, tilt_z, stalk_h, cs, tuft_yaw, wet);
                }
            }

            // Перемешанные и очаговые сорняки среди колосьев
            if (dyn.weed_mass > 0.035f) {
                int weed_tufts = (dyn.weed_mass > 0.16f) ? 2 : 1;
                float weed_h = std::min(stalk_h * 0.90f, 0.35f + dyn.weed_mass * 2.1f);

                for (int wt = 0; wt < weed_tufts; ++wt) {
                    float wox = cx + ((wt == 0) ? -0.14f : 0.18f) * cs;
                    float woz = cz + ((wt == 0) ?  0.16f : -0.22f) * cs;
                    emitWeedTuft(wox, base_y, woz,
                                 tilt_x * 0.5f, tilt_z * 0.5f,
                                 weed_h, cs, cell_yaw + 0.55f + static_cast<float>(wt) * 1.2f);
                }
            }
        }
    }

    rlEnd();
    rlEnableBackfaceCulling();
}

void FieldRenderer::drawSwathLine(const AgroField& field, int row_y) const {
    if (row_y < 0 || row_y >= field.getHeight()) return;

    const int w = field.getWidth();
    const float cs = field.getCellSize();
    float z = (static_cast<float>(row_y) + 0.5f) * cs;

    for (int i = 0; i < w - 1; ++i) {
        float x0 = (static_cast<float>(i) + 0.5f) * cs;
        float x1 = (static_cast<float>(i + 1) + 0.5f) * cs;
        float y0 = field.getStaticCell(i, row_y).elevation + 0.22f;
        float y1 = field.getStaticCell(i + 1, row_y).elevation + 0.22f;

        DrawLine3D({x0, y0, z}, {x1, y1, z}, {255, 65, 55, 255});
    }
}

void FieldRenderer::drawBrushHighlight(const AgroField& field, int ci, int cj, int radius) const {
    if (!field.inBounds(ci, cj)) return;

    const float cs = field.getCellSize();
    int r2 = radius * radius;

    for (int dj = -radius; dj <= radius; ++dj) {
        for (int di = -radius; di <= radius; ++di) {
            if (di * di + dj * dj > r2) continue;
            int i = ci + di;
            int j = cj + dj;
            if (!field.inBounds(i, j)) continue;

            float y = field.getStaticCell(i, j).elevation + 0.08f;
            float x0 = static_cast<float>(i) * cs;
            float x1 = x0 + cs;
            float z0 = static_cast<float>(j) * cs;
            float z1 = z0 + cs;

            Color c = (di == 0 && dj == 0) ? YELLOW : Color{255, 255, 255, 200};
            DrawLine3D({x0, y, z0}, {x1, y, z0}, c);
            DrawLine3D({x1, y, z0}, {x1, y, z1}, c);
            DrawLine3D({x1, y, z1}, {x0, y, z1}, c);
            DrawLine3D({x0, y, z1}, {x0, y, z0}, c);
        }
    }
}

void FieldRenderer::draw(const AgroField& field, bool show_stalks,
                         int swath_row_y, int hover_i, int hover_j, int brush_radius) const {
    if (!mesh_uploaded_) return;

    static Material default_mat = LoadMaterialDefault();
    DrawMesh(terrain_mesh_, default_mat, MatrixIdentity());

    if (show_stalks) {
        drawCropStalks(field);
    }

    drawSwathLine(field, swath_row_y);
    drawBrushHighlight(field, hover_i, hover_j, brush_radius);
}

bool FieldRenderer::pickCell(const AgroField& field, Ray mouse_ray, int& out_i, int& out_j) const {
    if (!mesh_uploaded_) return false;

    RayCollision hit = GetRayCollisionMesh(mouse_ray, terrain_mesh_, MatrixIdentity());
    if (!hit.hit) return false;

    const float cs = field.getCellSize();
    int i = static_cast<int>(std::floor(hit.point.x / cs));
    int j = static_cast<int>(std::floor(hit.point.z / cs));

    if (!field.inBounds(i, j)) return false;

    out_i = i;
    out_j = j;
    return true;
}